// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Effects/SD2Indicators.h"
#include "SD2/Arena/SD2Prop.h"
#include "SD2/Arena/SD2RingSim.h"
#include "SD2/Core/SD2Math.h"
#include "SD2/Core/SD2SceneGate.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2HudData.h"
#include "SD2/Data/SD2StateMotions.h"
#include "SD2/Wrestler/SD2Wrestler.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

/** the square in the data is a metre wide */
static constexpr double SquareCm = 100.0;

ASD2Indicators::ASD2Indicators()
{
	PrimaryActorTick.bCanEverTick = false;                       // stepped and placed by the match
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ASD2Indicators::BeginPlay()
{
	Super::BeginPlay();
	// one of each is there before the bell, unseen: nothing has to be loaded or compiled when a player switches them on
	Take(Rings, 0, true);
	Take(Arrows, 0, false);
}

float ASD2Indicators::RingYaw(int32 TargetAngle)
{
	// an angle of the game points to (-sin, -cos) of its (x, z), which are Unreal's (Y, X)
	return FRotator::NormalizeAxis(TargetAngle * 360.0f / 4096.0f + 180.0f);
}

bool ASD2Indicators::HasArrow(const FSD2Prop& Thing)
{
	return !Thing.bEmptySlot && Thing.Rules.bHasArrow && Thing.Runner.Id == SD2::Motions().Things.Rests;
}

FVector ASD2Indicators::ArrowAt(const FSD2Prop& Thing, const FSD2IndicatorLook& Look)
{
	return FVector(Thing.X, Thing.Y - Look.ArrowHeight, Thing.Z);
}

void ASD2Indicators::FMark::Go(const AActor* Whose, const FVector& To, float ToYaw, bool bCut)
{
	const bool bGoesOn = bShown && Of == Whose && !bCut;
	Was = bGoesOn ? Is : To;
	WasYaw = bGoesOn ? Yaw : ToYaw;
	Is = To;
	Yaw = ToYaw;
	Of = Whose;
	bShown = true;
}

ASD2Indicators::FMark& ASD2Indicators::Take(TArray<FMark>& From, int32 Index, bool bRing)
{
	while (From.Num() <= Index)
	{
		FMark& M = From.AddDefaulted_GetRef();
		const USD2HudData* Hud = USD2GameData::GetHud();
		if (!Hud)
		{
			continue;
		}
		const FSD2IndicatorLook& Look = Hud->Indicator;
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetupAttachment(RootComponent);
		C->SetStaticMesh(Look.Square.LoadSynchronous());
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->bReceivesDecals = false;
		C->bAffectDynamicIndirectLighting = false;
		C->bAffectDistanceFieldLighting = false;
		C->SetVisibility(false);
		UMaterialInterface* Base = (bRing ? Look.RingMaterial : Look.ArrowMaterial).LoadSynchronous();
		FSD2SceneGate::Precompile(Base);
		if (UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Base, this))
		{
			C->SetMaterial(0, Material);
			auto Number = [Material](const TCHAR* Name, double Value) { Material->SetScalarParameterValue(Name, float(Value)); };
			if (bRing)
			{
				const double Reach = FMath::Max(Look.RingOutside, Look.HeadTip);
				Number(TEXT("Reach"), Reach);
				Number(TEXT("Inner"), Look.RingInside);
				Number(TEXT("Outer"), Look.RingOutside);
				Number(TEXT("Gap"), Look.RingGap);
				Number(TEXT("Tip"), Look.HeadTip);
				Number(TEXT("Notch"), Look.HeadNotch);
				Number(TEXT("WingForward"), Look.HeadWing.X);
				Number(TEXT("WingAside"), Look.HeadWing.Y);
				C->SetRelativeScale3D(FVector(2.0 * Reach * SD2::UnitToCm / SquareCm));
			}
			else
			{
				Number(TEXT("Width"), Look.ArrowSize.X);
				Number(TEXT("Height"), Look.ArrowSize.Y);
				Number(TEXT("Lines"), USD2HudData::Height);
				Number(TEXT("NotNearer"), Look.ArrowNotNearer * SD2::UnitToCm);
				Material->SetVectorParameterValue(TEXT("Tip"), Look.ArrowTip.ReinterpretAsLinear());
				Material->SetVectorParameterValue(TEXT("Edge"), Look.ArrowEdge.ReinterpretAsLinear());
				C->SetBoundsScale(4.0f);                         // (it is as big on the screen however far away it is)
			}
		}
		C->RegisterComponent();
		Squares.Add(C);
		M.Square = C;
	}
	return From[Index];
}

void ASD2Indicators::GameFrame(TConstArrayView<TObjectPtr<ASD2Wrestler>> Men, TConstArrayView<TObjectPtr<ASD2PropActor>> Things, const FSD2RingSim* Ring, bool bOn)
{
	const USD2HudData* Hud = USD2GameData::GetHud();
	const FSD2IndicatorLook* Look = bOn && Hud ? &Hud->Indicator : nullptr;
	int32 Num = 0;
	for (const ASD2Wrestler* W : Men)
	{
		if (!Look || !IsValid(W) || !(W->Fighter.Flags & SD2Flags::Solid))
		{
			continue;
		}
		const FSD2Fighter& F = W->Fighter;
		FVector Floor = F.Drawn.Floor;
		if (Ring && F.Location == SD2Location::Ring)
		{
			Floor.Y += FMath::Min(Ring->MatOffset, 0);           // (SD2 draws it over the mat, however high that bounces)
		}
		FMark& M = Take(Rings, Num++, true);
		M.Go(W, SD2::PsxToWorld(Floor) - SD2::PsxToWorld(FVector(F.Drawn.Base)), RingYaw(F.TargetAngle), W->WasCut());
		const FIntPoint Whose(F.Index, F.TargetSlot);
		UStaticMeshComponent* Square = M.Square.Get();
		if (UMaterialInstanceDynamic* Material = Square && M.Colours != Whose ? Cast<UMaterialInstanceDynamic>(Square->GetMaterial(0)) : nullptr)
		{
			M.Colours = Whose;
			auto Colour = [&](const TCHAR* Inside, const TCHAR* Outside, int32 Place)
			{
				if (Look->Rings.IsValidIndex(Place))
				{
					Material->SetVectorParameterValue(Inside, Look->Rings[Place].Inside.ReinterpretAsLinear());
					Material->SetVectorParameterValue(Outside, Look->Rings[Place].Outside.ReinterpretAsLinear());
				}
			};
			Colour(TEXT("Inside"), TEXT("Outside"), F.Index);
			Colour(TEXT("HeadInside"), TEXT("HeadOutside"), F.TargetSlot);
		}
	}
	for (; Num < Rings.Num(); ++Num)
	{
		Rings[Num].bShown = false;
	}
	Num = 0;
	for (ASD2PropActor* P : Things)
	{
		if (const FSD2Prop* L = Look && IsValid(P) ? P->GetLogic() : nullptr; L && HasArrow(*L))
		{
			Take(Arrows, Num++, false).Go(P, SD2::PsxToWorld(ArrowAt(*L, *Look)) - SD2::PsxToWorld(L->MeshPlace()), 0.0f, P->WasCut());
		}
	}
	for (; Num < Arrows.Num(); ++Num)
	{
		Arrows[Num].bShown = false;
	}
}

void ASD2Indicators::Present(float Alpha)
{
	auto Place = [Alpha](const FMark& M, TFunctionRef<FVector(const AActor&)> Where)
	{
		UStaticMeshComponent* Square = M.Square.Get();
		const AActor* Of = M.bShown ? M.Of.Get() : nullptr;
		if (Square && Of)
		{
			Square->SetWorldLocationAndRotation(Where(*Of) + FMath::Lerp(M.Was, M.Is, double(Alpha)),
				FRotator(0.0f, M.WasYaw + FMath::FindDeltaAngleDegrees(M.WasYaw, M.Yaw) * Alpha, 0.0f));
		}
		if (Square && Square->GetVisibleFlag() != (Of != nullptr))
		{
			Square->SetVisibility(Of != nullptr);
		}
	};
	for (const FMark& M : Rings)
	{
		Place(M, [](const AActor& Of) { return Of.GetActorLocation(); });
	}
	for (const FMark& M : Arrows)
	{
		Place(M, [](const AActor& Of) { return CastChecked<ASD2PropActor>(&Of)->GetShownPlace(); });
	}
}

FString ASD2Indicators::GetDebugState() const
{
	auto Count = [](const TArray<FMark>& Of)
	{
		int32 N = 0;
		for (const FMark& M : Of)
		{
			N += M.Square.IsValid() && M.Square->IsVisible() ? 1 : 0;
		}
		return N;
	};
	return FString::Printf(TEXT("%d rings %d arrows"), Count(Rings), Count(Arrows));
}
