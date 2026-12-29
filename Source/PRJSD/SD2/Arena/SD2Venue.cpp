// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Arena/SD2Venue.h"
#include "SD2/Arena/SD2ArenaData.h"
#include "SD2/Arena/SD2LastPicture.h"
#include "SD2/Data/SD2CrowdData.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Effects/SD2Effects.h"
#include "SD2/Entrance/SD2EntranceLights.h"
#include "SD2/Arena/SD2ModelLight.h"
#include "SD2/Core/SD2LightingSettings.h"
#include "SD2/Core/SD2Math.h"
#include "SD2/Core/SD2PsxCanvas.h"
#include "SD2/Arena/SD2RingSim.h"
#include "Components/StaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Misc/App.h"
#include "Slate/WidgetRenderer.h"

namespace
{
	UStaticMesh* LoadMesh(const TSoftObjectPtr<UStaticMesh>& Mesh)
	{
		return Mesh.IsNull() ? nullptr : Mesh.LoadSynchronous();
	}

	constexpr int32 MaxSemiParts = 4;

	/** the PS1's light and colour numbers as brightnesses: 4096 (a lamp's), 128 << 4 (a back colour's) = twice / once the texture */
	FLinearColor FromLcm(const int32 Lcm[3])
	{
		return FLinearColor(Lcm[0], Lcm[1], Lcm[2]) * (2.0f / 4096.0f);
	}

	/** a camera's flash on the models: white (0x800 in the light matrix), To = PS1, 4096 = as strong as any other light; none without a direction */
	FSD2ModelLamp FlashFrom(const FVector& To)
	{
		return { To.IsZero() ? FLinearColor::Black : FLinearColor::White, SD2::PsxDirToWorld(To) / 4096.0 };
	}
}

ASD2Venue::ASD2Venue()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	auto MakeMesh = [this](const TCHAR* Name)
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(Root);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		return C;
	};
	Venue = MakeMesh(TEXT("Venue"));
	VenueFloor = MakeMesh(TEXT("VenueFloor"));
	// the stage model's records sit at a fixed far OT depth on the PS1 (FUN_80063930), so the exit arrows (OT 0x753 /
	// (sz >> 4) - 100) always draw over them: their custom depth tells M_SD2_ExitArrow* what is venue (SD2Backstage.h)
	Venue->SetRenderCustomDepth(true);
	VenueFloor->SetRenderCustomDepth(true);
	Barricade = MakeMesh(TEXT("Barricade"));
	Barricade->SetRenderCustomDepth(true);
	VenueCrown = MakeMesh(TEXT("VenueCrown"));
	VenueFlares = MakeMesh(TEXT("VenueFlares"));
	SemiParts.Add(VenueCrown);
	SemiParts.Add(VenueFlares);
	for (int32 i = 2; i < MaxSemiParts; ++i)
	{
		SemiParts.Add(MakeMesh(*FString::Printf(TEXT("VenueSemi%d"), i)));
	}
	for (int32 p = 0; p < 3; ++p)
	{
		AnimatedPoses.Add(MakeMesh(*FString::Printf(TEXT("Animated%d"), p)));
	}
	for (int32 g = 0; g < 3; ++g)
	{
		for (int32 p = 0; p < 3; ++p)
		{
			Crowd.Add(MakeMesh(*FString::Printf(TEXT("Crowd%d_%d"), g, p)));
		}
	}
	for (int32 e = 0; e < 12; ++e)
	{
		for (int32 h = 0; h < 3; ++h)
		{
			Signs.Add(MakeMesh(*FString::Printf(TEXT("Sign%02X_%d"), 0x96 + e, h)));
		}
	}
	Titantron = MakeMesh(TEXT("Titantron"));
	for (int32 r = 0; r < 2; ++r)
	{
		Breakable.Add(MakeMesh(*FString::Printf(TEXT("Breakable%d"), r)));
	}
	for (int32 i = 0; i < 16; ++i)
	{
		TVs.Add(MakeMesh(*FString::Printf(TEXT("TV%02d"), i)));
	}

	// PS1 draw order of the translucent stage parts (RE/arena_findings.md, GP0 capture): the video quads (OT 0x7F9)
	// first, the crown (fixed-order record 5) over them, the flares (depth-sorted record 23) after, the flash stars
	// last. All are depth-tested against the opaque venue, which stands in for the rest of the painter's order.
	Titantron->SetTranslucentSortPriority(0);
	for (int32 i = 0; i < SemiParts.Num(); ++i)
	{
		SemiParts[i]->SetTranslucentSortPriority(1 + i);
	}

	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcess"));
	PostProcess->SetupAttachment(Root);
	PostProcess->bUnbound = true;
	FPostProcessSettings& S = PostProcess->Settings;
	// a fixed exposure of 1 (a manual one is 1 / 1.2 at bias 0): every picture shows as it was painted
	S.bOverride_AutoExposureMethod = true;
	S.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	S.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	S.AutoExposureApplyPhysicalCameraExposure = false;
	S.bOverride_AutoExposureBias = true;
	S.AutoExposureBias = FMath::Log2(1.2f);
	S.bOverride_BloomIntensity = true;
	S.bOverride_MotionBlurAmount = true;
	S.MotionBlurAmount = 0.0f;
	S.bOverride_VignetteIntensity = true;
	S.VignetteIntensity = 0.0f;
	S.bOverride_DynamicGlobalIlluminationMethod = true;
	S.bOverride_ReflectionMethod = true;
}

FVector ASD2Venue::PsxToLocal(const FVector& P) const
{
	// the imported meshes' frame (like ASD2Ring): PS1 (x, y, z) -> (x, -z, -(y - mat)) cm
	return FVector(P.X, -P.Z, -(P.Y - SD2::MatY)) * SD2::UnitToCm;
}

void ASD2Venue::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Root->SetRelativeRotation(FRotator(0.0f, MeshYawOffset, 0.0f));

	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	if (!ArenaData && Catalog)
	{
		ArenaData = Catalog->LoadArena(0);
	}
	const USD2ArenaData* D = ArenaData;
	if (!D)
	{
		UE_LOG(LogTemp, Error, TEXT("SD2: there is no arena data, so no arena"));
	}
	auto MeshAt = [](const TArray<TSoftObjectPtr<UStaticMesh>>& List, int32 i) -> UStaticMesh*
	{
		return List.IsValidIndex(i) ? LoadMesh(List[i]) : nullptr;
	};
	Venue->SetStaticMesh(D ? LoadMesh(D->Venue) : nullptr);
	VenueFloor->SetStaticMesh(D ? LoadMesh(D->VenueFloor) : nullptr);
	Barricade->SetStaticMesh(D ? LoadMesh(bBarricadeStraight ? D->BarricadeStraight : D->Barricade) : nullptr);
	for (int32 i = 0; i < SemiParts.Num(); ++i)
	{
		const bool bHas = D && D->SemiParts.IsValidIndex(i);
		SemiParts[i]->SetStaticMesh(bHas ? LoadMesh(D->SemiParts[i].Mesh) : nullptr);
		// the PS1 order among the translucent parts (the titantron video is 0, the flash stars after all of them)
		SemiParts[i]->SetTranslucentSortPriority(bHas ? D->SemiParts[i].SortPriority : 1 + i);
	}
	for (int32 k = 0; k < Crowd.Num(); ++k)
	{
		Crowd[k]->SetStaticMesh(D ? MeshAt(D->Crowd, k) : nullptr);
	}
	for (int32 p = 0; p < AnimatedPoses.Num(); ++p)
	{
		AnimatedPoses[p]->SetStaticMesh(D ? MeshAt(D->AnimatedPoses, p) : nullptr);
	}

	for (int32 k = 0; k < Signs.Num(); ++k)
	{
		Signs[k]->SetStaticMesh(D ? MeshAt(D->Signs, k) : nullptr);  // (what is on them: SetSigns)
	}
	Titantron->SetStaticMesh(D ? LoadMesh(D->Titantron) : nullptr);

	// EMD 0x50, the weak wall: record 0 intact, record 1 broken
	for (int32 r = 0; r < Breakable.Num(); ++r)
	{
		Breakable[r]->SetStaticMesh(D ? MeshAt(D->BreakablePoses, r) : nullptr);
	}
	SetBreakableBroken(bBreakableBroken);

	// the TV sets show the match too (FUN_8002334C shrinks the frame to 48 x 32 texels for them), unlit like the titantron
	TVTimer.Reset();
	for (int32 i = 0; i < TVs.Num(); ++i)
	{
		UStaticMesh* M = D ? MeshAt(D->TvScreens, i) : nullptr;
		TVs[i]->SetStaticMesh(M);
		TVs[i]->SetVisibility(false);
		TVTimer.Add(D && D->TvTimerInit.IsValidIndex(i) ? D->TvTimerInit[i] : 0);
	}
	ApplyVariants();

	// no filmic tone mapper: every colour is shown as it is, like the PS1 does
	if (Catalog)
	{
		FPostProcessSettings& S = PostProcess->Settings;
		S.BloomIntensity = Catalog->Bloom;
		S.DynamicGlobalIlluminationMethod = Catalog->bLightBounces ? EDynamicGlobalIlluminationMethod::Lumen : EDynamicGlobalIlluminationMethod::None;
		S.ReflectionMethod = Catalog->bLightBounces ? EReflectionMethod::Lumen : EReflectionMethod::None;
		S.WeightedBlendables.Array.Reset();
		if (UMaterialInterface* Blend = Catalog->Materials.SeeThrough.LoadSynchronous())
		{
			S.AddBlendable(Blend, 1.0f);
		}
		if (UMaterialInterface* Tonemap = Catalog->Materials.Tonemap.LoadSynchronous())
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Tonemap, this);
			MID->SetScalarParameterValue(TEXT("Gain"), Catalog->Brightness);
			MID->SetVectorParameterValue(TEXT("Behind"), FLinearColor(Catalog->Behind));
			S.AddBlendable(MID, 1.0f);
		}
	}

	HangLights();
	ApplyLights(0);
	ShowCrowd();
}

void ASD2Venue::SetBreakableBroken(bool bBroken)
{
	bBreakableBroken = bBroken;
	if (Breakable.Num() == 2)
	{
		const bool bHasBroken = Breakable[1]->GetStaticMesh() != nullptr;
		Breakable[0]->SetVisibility(!(bBroken && bHasBroken));
		Breakable[1]->SetVisibility(bBroken && bHasBroken);
	}
}

void ASD2Venue::SetSigns(int32 Place, UTexture2D* Picture)
{
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	UMaterialInterface* Unlit = Catalog && Picture ? Catalog->Materials.Unlit.LoadSynchronous() : nullptr;
	bSigns[Place & 3] = Unlit != nullptr;
	if (Unlit)
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Unlit, this);
		MID->SetTextureParameterValue(TEXT("Tex"), Picture);
		for (int32 k = 0; k < Signs.Num(); ++k)
		{
			if (((k / 3) & 3) == Place)
			{
				Signs[k]->SetMaterial(0, MID);
			}
		}
	}
	ShowCrowd();
}

void ASD2Venue::ApplyVariants()
{
	// FUN_80034454: file 5 only with the unlock bit clear, files 10 + k only for the home arena k: the imported meshes
	// carry the default pictures; those of a variant replace them in a dynamic instance of the slot's material
	TMap<FName, UTexture2D*> Swap;
	for (const FSD2ArenaVariant& V : ArenaData ? ArenaData->Variants : TArray<FSD2ArenaVariant>())
	{
		if ((V.bWhenUnlocked && bUnlocked) || (!V.OnlyFromHome.IsNull() && V.OnlyFromHome == HomeArena))
		{
			for (const TPair<FName, TSoftObjectPtr<UTexture2D>>& P : V.Pictures)
			{
				Swap.Add(P.Key, P.Value.LoadSynchronous());
			}
		}
	}
	if (Swap.Num() == 0)
	{
		return;
	}
	TArray<UStaticMeshComponent*> Comps;
	GetComponents<UStaticMeshComponent>(Comps);
	for (UStaticMeshComponent* C : Comps)
	{
		if (!C || !C->GetStaticMesh())
		{
			continue;
		}
		for (int32 i = 0; i < C->GetNumMaterials(); ++i)
		{
			UMaterialInterface* M = C->GetMaterial(i);
			UTexture* T = nullptr;
			if (!M || !M->GetTextureParameterValue(FHashedMaterialParameterInfo(TEXT("Tex")), T) || !T)
			{
				continue;
			}
			if (UTexture2D** New = Swap.Find(T->GetFName()))
			{
				UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(M, this);
				MID->SetTextureParameterValue(TEXT("Tex"), *New);
				C->SetMaterial(i, MID);
			}
		}
	}
}

void ASD2Venue::UpdateTVs()
{
	// FUN_80035808: per TV, t = --timer; t >= 0: drawn (opaque, 0x505050 or 0x606060 by the random bit,
	// front faces only); t < 0: re-armed to RND() / 2 + 30 when t < -60 or t == -(RND() & 0x3F) (RND only drawn then)
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	const FSD2ScreenRules S = Catalog ? Catalog->Screens : FSD2ScreenRules();
	for (int32 i = 0; i < TVs.Num() && i < TVTimer.Num(); ++i)
	{
		if (!TVs[i]->GetStaticMesh())
		{
			continue;
		}
		const int32 T = --TVTimer[i];
		if (T < 0)
		{
			TVs[i]->SetVisibility(false);
			if (T < -S.OffAtMost || T == -(Rand() % FMath::Max(1, S.OffDrawnBelow)))
			{
				TVTimer[i] = S.OnAtLeast + Rand() * (S.OnAtMost - S.OnAtLeast + 1) / 256;
			}
		}
		else
		{
			TVs[i]->SetVisibility(true);
			if (TVMaterials.IsValidIndex(i) && TVMaterials[i])
			{
				TVMaterials[i]->SetScalarParameterValue(TEXT("Brightness"), (Rand() & 1) ? S.Bright : S.Dark);
			}
		}
	}
}

void ASD2Venue::BeginPlay()
{
	Super::BeginPlay();

	Random.Initialize(0x5D2);
	Counter = 0;

	// the last picture of the match, for the titantron and the TV sets; an arena without any has none
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	const bool bTVs = TVs.ContainsByPredicate([](const UStaticMeshComponent* TV) { return TV->GetStaticMesh() != nullptr; });
	if (Titantron->GetStaticMesh() || bTVs)
	{
		// (of SD2's own shape: which part of it a screen shows is counted in that)
		const int32 Lines = FMath::Clamp(Catalog ? Catalog->Screens.Lines : FSD2ScreenRules().Lines, 16, 4320);
		const FIntPoint Size(Lines * 4 / 3, Lines);
		SeenLast = FSD2LastPicture::MakePicture(this, Size, false);
		LivePicture = FSD2LastPicture::MakePicture(this, Size, true);
		LastPicture = FSceneViewExtensions::NewExtension<FSD2LastPicture>(GetWorld());
		LastPicture->CopyInto(SeenLast);
	}
	auto Show = [this](UStaticMeshComponent* Screen, bool bBig) -> UMaterialInstanceDynamic*
	{
		UMaterialInstanceDynamic* Look = Screen->GetStaticMesh() ? MakeScreen(this, LivePicture, bBig) : nullptr;
		if (Look)
		{
			Screen->SetMaterial(0, Look);
		}
		return Look;
	};
	TitantronMaterial = Show(Titantron, true);
	TVMaterials.Reset();
	for (UStaticMeshComponent* TV : TVs)
	{
		TVMaterials.Add(Show(TV, false));
	}

	// the stars of the cameras in the crowd, after the translucent parts
	USD2EffectsSubsystem* Effects = GetWorld()->GetSubsystem<USD2EffectsSubsystem>();
	const USD2CrowdData* People = USD2GameData::GetCrowd();
	if (Effects && People && ArenaData && ArenaData->bFlashes)
	{
		FlashStars = Effects->Keep(People->Stars, FVector::ZeroVector, Root);
	}
	if (FlashStars)
	{
		FlashStars->SetTranslucentSortPriority(MaxSemiParts + 1);
	}
}

int32 ASD2Venue::Rand()
{
	return Random.RandRange(0, 255);
}

const TArray<FSD2ArenaLight>& ASD2Venue::Lights() const
{
	static const TArray<FSD2ArenaLight> None;
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	return ArenaData && ArenaData->Lights.Num() ? ArenaData->Lights : Catalog ? Catalog->Lights : None;
}

void ASD2Venue::HangLights()
{
	const TArray<FSD2ArenaLight>& Lamps = Lights();
	while (RigLights.Num() < Lamps.Num())
	{
		UDirectionalLightComponent* L = NewObject<UDirectionalLightComponent>(this, NAME_None, RF_Transient);
		L->SetupAttachment(Root);
		L->SetAtmosphereSunLight(false);
		L->ForwardShadingPriority = 100 - RigLights.Num();       // the engine wants one lamp for forward shading and never two alike
		L->RegisterComponent();
		RigLights.Add(L);
	}
	for (int32 i = 0; i < RigLights.Num(); ++i)
	{
		UDirectionalLightComponent* L = RigLights[i];
		L->SetVisibility(i < Lamps.Num());
		if (i < Lamps.Num())
		{
			// -X is the camera's side, -Y its left
			const FSD2ArenaLight& Lamp = Lamps[i];
			const double Side = FMath::DegreesToRadians((double)Lamp.Side), Height = FMath::DegreesToRadians((double)Lamp.Height);
			const FVector ToLamp(-FMath::Cos(Side) * FMath::Cos(Height), -FMath::Sin(Side) * FMath::Cos(Height), FMath::Sin(Height));
			L->SetWorldRotation((-ToLamp).Rotation());
			L->SetCastShadows(Lamp.bShadows);
			L->SetLightSourceAngle(Lamp.Softness);
		}
	}
	if (USD2ModelLight* Models = USD2ModelLight::Get(this))
	{
		for (int32 i = Lamps.Num(); i < USD2ModelLight::MaxLamps; ++i)
		{
			Models->SetLamp(i, FSD2ModelLamp());                 // (those of the arena before)
		}
		const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
		Models->SetThinner(Catalog ? Catalog->ThinnerInShadows : 0.0f);
	}
}

void ASD2Venue::Shine(int32 Light, const FLinearColor& Colour)
{
	// a Lambert surface in Unreal gives back lux / pi: so many times pi is once the picture
	const FSD2ArenaLight& Lamp = Lights()[Light];
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	const FLinearColor Gives = Colour * ((ArenaData ? ArenaData->ColourOf(Lamp.Part).Strength : 1.0f) * Lamp.Share * (Catalog ? Catalog->LampStrength : 1.0f));
	const float Max = FMath::Max3(Gives.R, Gives.G, Gives.B);
	const bool bOn = Max > 0.0f;
	RigLights[Light]->SetVisibility(bOn);
	if (bOn)
	{
		RigLights[Light]->SetLightColor(FLinearColor(FMath::Max(0.0f, Gives.R) / Max, FMath::Max(0.0f, Gives.G) / Max, FMath::Max(0.0f, Gives.B) / Max));
		RigLights[Light]->SetIntensity(Max * UE_PI);
	}
	if (USD2ModelLight* Models = USD2ModelLight::Get(this))
	{
		Models->SetLamp(Light, { bOn ? Gives : FLinearColor::Black, -RigLights[Light]->GetForwardVector() });
	}
}

void ASD2Venue::ShineAs(const FLinearColor& Front, const FLinearColor& Back, const FLinearColor& Fill, const FLinearColor& Ambient)
{
	auto Of = [&](ESD2LightPart Part) -> const FLinearColor& { return Part == ESD2LightPart::Fill ? Fill : Part == ESD2LightPart::KeyBack ? Back : Front; };
	const TArray<FSD2ArenaLight>& Lamps = Lights();
	for (int32 i = 0; i < Lamps.Num() && i < RigLights.Num(); ++i)
	{
		Shine(i, Of(Lamps[i].Part));
	}
	if (USD2ModelLight* Models = USD2ModelLight::Get(this))
	{
		auto Own = [&](ESD2LightPart Part)
		{
			const FSD2ArenaLightColour& L = ArenaData->ColourOf(Part);
			return FSD2ModelLamp{ Of(Part), L.From.GetSafeNormal() * L.Strength };
		};
		Models->SetKeys(Own(ESD2LightPart::KeyFront), Own(ESD2LightPart::KeyBack), Own(ESD2LightPart::Fill), Ambient * USD2LightingSettings::Get()->GetAmbientScale());
	}
}

ASD2Venue* ASD2Venue::Build(UWorld& World, const USD2ArenaData* Arena, int32 Home, bool bUnlocked, bool bBarricadeStraight, bool bBroken, FSD2RingSim* Ring)
{
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	ASD2Venue* V = World.SpawnActorDeferred<ASD2Venue>(StaticClass(), FTransform::Identity, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	V->ArenaData = Arena;
	V->bUnlocked = bUnlocked;
	V->HomeArena = Catalog && Catalog->HasArena(Home) ? Catalog->Arenas[Home] : nullptr;
	V->bBarricadeStraight = bBarricadeStraight;
	V->bBreakableBroken = bBroken;
	V->FinishSpawning(FTransform::Identity);
	V->Ring = Ring;
	return V;
}

void ASD2Venue::ApplyLights(int32 Delta)
{
	if (ArenaData)
	{
		// the flicker goes into every number of the colour matrix alike
		const float Add = Delta * 2.0f / 4096.0f;
		const FLinearColor More(Add, Add, Add, 0.0f);
		ShineAs(ArenaData->KeyFront.Colour + More, ArenaData->KeyBack.Colour + More, ArenaData->Fill.Colour + More,
			OtherAmbient ? *OtherAmbient * (255 * 16 * 2.0f / 4096.0f) : ArenaData->Ambient);
	}
}

void ASD2Venue::ApplyEntranceLights(const FSD2EntranceLights& L)
{
	if (!ArenaData)
	{
		return;
	}
	const int32 Back[3] = { L.Ambient[0] << 4, L.Ambient[1] << 4, L.Ambient[2] << 4 };
	const FLinearColor Key = FromLcm(L.Key);
	ShineAs(Key, Key, ArenaData->Fill.Colour, FromLcm(Back));
	if (USD2ModelLight* Models = USD2ModelLight::Get(this))
	{
		Models->SetFlash(FlashFrom(L.bFlash ? L.FlashDir : FVector::ZeroVector));
		TArray<FSD2Glow> Glows;
		for (const FSD2EntranceLights::FPoint& P : L.Lit)
		{
			Glows.Add({ P.Pos, FColor((uint8)P.Rgb[0], (uint8)P.Rgb[1], (uint8)P.Rgb[2]) });
		}
		Models->SetGlows(this, Glows);
	}
}

void ASD2Venue::EndEntranceLights()
{
	if (USD2ModelLight* Models = USD2ModelLight::Get(this))
	{
		Models->SetFlash(FSD2ModelLamp());
		Models->SetGlows(this, {});
	}
	ApplyLights(0);
}

void ASD2Venue::ShowCrowd()
{
	// FUN_80035808: the counter picks each group's pose; signs follow their group (heights h = pose)
	const USD2CrowdData* People = USD2GameData::GetCrowd();
	int32 Pose[3];
	for (int32 g = 0; g < 3; ++g)
	{
		Pose[g] = People ? People->PoseOf(g, Counter) : 0;
	}
	// (an area without a ring has other things that move in the crowd's place, with two poses)
	const bool bTwoPoses = ArenaData && !ArenaData->bHasRing;
	auto Shown = [&](int32 Group) { return bTwoPoses && Pose[Group] == 2 ? 0 : Pose[Group]; };
	for (int32 k = 0; k < Crowd.Num(); ++k)
	{
		Crowd[k]->SetVisibility(k % 3 == Shown(k / 3));
	}
	for (int32 k = 0; k < Signs.Num(); ++k)
	{
		const int32 Set = k / 3;
		Signs[k]->SetVisibility(bSigns[Set & 3] && k % 3 == Shown(Set / 4));
	}
	// EMD 0x6E gets seq[(c / 6) & 3], like group 0x64
	for (int32 p = 0; p < AnimatedPoses.Num(); ++p)
	{
		AnimatedPoses[p]->SetVisibility(p == Pose[0]);
	}
}

void ASD2Venue::UpdateFlashes()
{
	auto Stars = [this](int32 Pairs)
	{
		if (FlashStars)
		{
			FlashStars->SetVariableFloat(TEXT("User.Rate"), Pairs * SD2::FrameRate);
		}
	};
	USD2ModelLight* Models = USD2ModelLight::Get(this);
	if (Models)
	{
		Models->SetFlash(FSD2ModelLamp());
	}
	if (Ring)
	{
		Ring->LightYaw = -1;
	}
	const USD2CrowdData* People = USD2GameData::GetCrowd();
	if (!Ring || Ring->FlashTimer <= 0 || !ArenaData || !ArenaData->bFlashes || !People || !People->Flashes.IsValidIndex(Ring->FlashLevel))
	{
		Stars(0);
		return;
	}
	const FSD2FlashStrength& Strength = People->Flashes[Ring->FlashLevel];
	const bool bLast = --Ring->FlashTimer <= People->LastFrames;
	Stars(bLast ? Strength.LastStars : Strength.Stars);          // FUN_8002C2A8: 12288 out, each for one frame
	if (Rand() % FMath::Max(1, bLast ? Strength.LastLightOneIn : Strength.LightOneIn) == 0)
	{
		// a one-frame light on the wrestlers from a random direction (0x8008BEDC = RND << 4): light 3 points at
		// Ry(yaw) (0, ((yaw & 0x3F) - 32) * 10 - 1800, -8192); the apron shows it too
		const int32 Yaw = (Rand() << 4) & 0xFFF;
		int32 S, C;
		SD2::SinCos(Yaw, S, C);
		const FVector ToLight(-8192.0 * S / 4096.0, ((Yaw & 0x3F) - 32) * 10 - 1800, -8192.0 * C / 4096.0);
		if (Models)
		{
			Models->SetFlash(FlashFrom(ToLight));
		}
		Ring->LightYaw = Yaw;
	}
}

void ASD2Venue::EndPlay(const EEndPlayReason::Type Why)
{
	if (LastPicture)
	{
		LastPicture->CopyInto(nullptr);
		LastPicture.Reset();
	}
	if (HudPainter)
	{
		BeginCleanup(HudPainter);
		HudPainter = nullptr;
	}
	Super::EndPlay(Why);
}

UTextureRenderTarget2D* ASD2Venue::FindLivePicture(const UWorld* World)
{
	for (TActorIterator<ASD2Venue> It(World); It; ++It)
	{
		if (It->LivePicture)
		{
			return It->LivePicture;
		}
	}
	return nullptr;
}

UMaterialInstanceDynamic* ASD2Venue::MakeScreen(UObject* Owner, UTextureRenderTarget2D* Picture, bool bBig)
{
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	UMaterialInterface* Base = Catalog ? Catalog->Materials.Screens.LoadSynchronous() : nullptr;
	UMaterialInstanceDynamic* Screen = Base ? UMaterialInstanceDynamic::Create(Base, Owner) : nullptr;
	if (Screen)
	{
		const FSD2ScreenRules& S = Catalog->Screens;
		Screen->SetTextureParameterValue(TEXT("Tex"), Picture);
		Screen->SetScalarParameterValue(TEXT("Brightness"), S.Bright);
		Screen->SetScalarParameterValue(TEXT("Behind"), bBig ? S.Behind : -S.InFront);
	}
	return Screen;
}

void ASD2Venue::UpdateLivePicture(const USD2PsxCanvasWidget* Hud)
{
	if (!LivePicture)
	{
		return;
	}
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	const FSD2ScreenRules S = Catalog ? Catalog->Screens : FSD2ScreenRules();
	if (FApp::CanEverRender())
	{
		FSD2LastPicture::Copy(*SeenLast, *LivePicture);
		if (Hud && S.bShowTheHud)
		{
			// (their picture is the whole frame, with everything that is drawn over it)
			if (!HudInPicture)
			{
				HudInPicture = CreateWidget<USD2PsxCanvasCopy>(GetWorld(), USD2PsxCanvasCopy::StaticClass());
				HudPainter = new FWidgetRenderer(true, false);
			}
			HudInPicture->Show(*Hud);
			HudPainter->DrawWidget(LivePicture, HudInPicture->TakeWidget(), FVector2D(LivePicture->SizeX, LivePicture->SizeY), 0.0f);
		}
		LivePicture->UpdateResourceImmediate(false);         // the smaller sizes of it
	}
	if (TitantronMaterial)
	{
		TitantronMaterial->SetScalarParameterValue(TEXT("Brightness"), (Rand() & 1) ? S.Bright : S.Dark);
	}
}

void ASD2Venue::GameFrame(const USD2PsxCanvasWidget* Hud)
{
	++Counter;
	ShowCrowd();

	// light flicker: (cos a + cos b + cos c + sin d) / 64 on every light colour
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	for (int32 k = 0; k < 4; ++k)
	{
		Waver[k] = (Waver[k] + (Catalog && Catalog->Flicker.IsValidIndex(k) ? Catalog->Flicker[k] : 0)) & 0xFFF;
	}
	if (bFlicker)
	{
		int32 S, Ca, Cb, Cc, Sd, Tmp;
		SD2::SinCos(Waver[0], Tmp, Ca);
		SD2::SinCos(Waver[1], Tmp, Cb);
		SD2::SinCos(Waver[2], Tmp, Cc);
		SD2::SinCos(Waver[3], Sd, Tmp);
		S = HeldFlicker.Get((Ca + Cb + Cc + Sd) / 64);
		ApplyLights(S);
		if (Ring)
		{
			Ring->Flicker = S;                           // 0x8008BED8: the ring's apron skirt reads it too
		}
	}
	else if (Ring)
	{
		Ring->Flicker = 0;
	}
	UpdateFlashes();
	UpdateLivePicture(Hud);
	UpdateTVs();
}
