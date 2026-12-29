// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Match/SD2MatchCamera.h"
#include "SD2/Core/SD2Math.h"
#include "SD2/Wrestler/SD2Wrestler.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Materials/Material.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"

namespace
{
	/** Horizontal FOV of the GTE projection: 2 * atan(160 / H) */
	double OriginalHFovDegrees()
	{
		return FMath::RadiansToDegrees(2.0 * FMath::Atan((double)SD2::ScreenOffsetX / SD2::ProjH));
	}
}

ASD2MatchCamera::ASD2MatchCamera()
{
	PrimaryActorTick.bCanEverTick = false;                       // stepped and placed by the game mode's clock

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	RootComponent = Camera;
}

TArray<const FSD2Fighter*, TInlineAllocator<4>> ASD2MatchCamera::TakeAim()
{
	View.Solver.Pitch = (int16)FMath::RoundToInt(Pitch * 4096.0f / 360.0f);
	View.Solver.ScreenWidth = bConstrainTo4By3 ? 320 : FMath::RoundToInt(240.0f * GetViewAspect());
	TArray<const FSD2Fighter*, TInlineAllocator<4>> Men;
	for (const ASD2Wrestler* W : Wrestlers)
	{
		if (W)
		{
			Men.Add(&W->Fighter);
		}
	}
	return Men;
}

void ASD2MatchCamera::TakeView()
{
	const FTransform Now = FSD2MatchCameraSolver::ViewMatrixToWorld(View.Get());
	PrevView = View.WasCut() ? Now : CurrView;
	CurrView = Now;
	bCutToShow |= View.WasCut();
}

void ASD2MatchCamera::Show(const SD2::FFixedMatrix& InView, bool bCut)
{
	const FTransform Now = FSD2MatchCameraSolver::ViewMatrixToWorld(InView);
	PrevView = bCut ? Now : CurrView;
	CurrView = Now;
	bCutToShow |= bCut;
}

void ASD2MatchCamera::AddToPicture(UMaterialInterface* Material)
{
	if (Material)
	{
		Camera->PostProcessSettings.WeightedBlendables.Array.Add(FWeightedBlendable(1.0f, Material));
	}
}

void ASD2MatchCamera::ResetCamera()
{
	View.Reset(TakeAim());
	TakeView();
}

void ASD2MatchCamera::LookAtTheMen()
{
	View.TickMatchCamera(TakeAim());
}

void ASD2MatchCamera::GameFrame()
{
	View.TickMotionCameras();
	TakeView();
}

void ASD2MatchCamera::SetBackdrop(UMaterialInterface* Material)
{
	TArray<FWeightedBlendable>& B = Camera->PostProcessSettings.WeightedBlendables.Array;
	// match on the base material: the game mode adds a dynamic instance (named MID_M_EntranceBackdrop_N), so a name
	// test never removed it and the backdrop stayed on after the bell, painting the (closed, black) movie over every
	// pixel without opaque depth: the stage's translucent crown, flares and titantron video (arena_findings §9)
	B.RemoveAll([](const FWeightedBlendable& W)
	{
		UMaterialInterface* M = Cast<UMaterialInterface>(W.Object);
		UMaterial* Base = M ? M->GetBaseMaterial() : nullptr;
		return Base && Base->GetName() == TEXT("M_EntranceBackdrop");
	});
	if (Material)
	{
		B.Add(FWeightedBlendable(1.0f, Material));
	}
	View.DropMotionCameras();
}

FString ASD2MatchCamera::GetDebugState() const
{
	const FSD2CameraVector& C = View.Solver.GetCurrent();
	const FSD2CameraVector& T = View.Solver.GetTarget();
	return FString::Printf(TEXT("%d %d %d %d %d %d -> %d %d %d %d %d %d (%d)%s"), C.Rx, C.Ry, C.Rz, C.Tz, C.Tx, C.Ty, T.Rx, T.Ry, T.Rz, T.Tz, T.Tx, T.Ty, View.Solver.GetFrameCount(),
		View.ShowsAMove() ? TEXT(" a move's own camera") : TEXT(""));
}

void ASD2MatchCamera::ApplyView(float Alpha)
{
	FTransform Now;
	Now.Blend(PrevView, CurrView, Alpha);
	SetActorTransform(Now);
	if (bDebug && GEngine)
	{
		GEngine->AddOnScreenDebugMessage((uint64)GetUniqueID(), 0.0f, FColor::Yellow, GetDebugState());
	}
	if (bCutToShow && GetWorld())
	{
		// this frame shows the cut: the renderer must not reproject the old shot's history into it
		bCutToShow = false;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* PC = It->Get();
			if (PC && PC->PlayerCameraManager && PC->GetViewTarget() == this)
			{
				PC->PlayerCameraManager->SetGameCameraCutThisFrame();
			}
		}
	}

	const double HFov = OriginalHFovDegrees();
	Camera->SetConstraintAspectRatio(bConstrainTo4By3);
	Camera->SetAspectRatio(4.0f / 3.0f);
	if (bConstrainTo4By3)
	{
		Camera->SetFieldOfView(HFov);
	}
	else
	{
		// keep the original vertical extent and widen horizontally for the viewport aspect
		const float Aspect = GetViewAspect();
		const double HalfV = FMath::Atan(FMath::Tan(FMath::DegreesToRadians(HFov * 0.5)) * 3.0 / 4.0);
		Camera->SetFieldOfView(FMath::RadiansToDegrees(2.0 * FMath::Atan(FMath::Tan(HalfV) * Aspect)));
	}
}

float ASD2MatchCamera::GetViewAspect() const
{
	if (GEngine && GEngine->GameViewport)
	{
		FVector2D Size;
		GEngine->GameViewport->GetViewportSize(Size);
		if (Size.X > 0.0 && Size.Y > 0.0)
		{
			return FMath::Clamp(Size.X / Size.Y, 4.0f / 3.0f, 3.0f);
		}
	}
	return 16.0f / 9.0f;
}
