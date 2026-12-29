// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SD2/Match/SD2MatchView.h"
#include "SD2MatchCamera.generated.h"

class UCameraComponent;
class ASD2Wrestler;
struct FSD2Fighter;

/**
 *  The SmackDown! 2 camera in the world: the view that FSD2MatchView works out 30 times a second, in between for high frame rates, with the
 *  original projection (H = 320 on a 320-wide screen: 53.13 deg horizontal FOV at 4:3). The game mode (or the entrance show) steps and places it.
 */
UCLASS()
class ASD2MatchCamera : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* Camera;

public:

	ASD2MatchCamera();

	/** Wrestlers the camera frames (the game's 4-slot wrestler list) */
	UPROPERTY(EditAnywhere, Category="SD2 Camera")
	TArray<TObjectPtr<ASD2Wrestler>> Wrestlers;

	/** Blend between the last two 30 Hz camera states for high frame rates (state math stays exact) */
	UPROPERTY(EditAnywhere, Category="SD2 Camera")
	bool bInterpolate = true;

	/** Original 4:3 frame (bit-exact with the PS1). Off: same follow logic, framing and vertical FOV
	 *  widened to the viewport aspect so wrestlers use the full 16:9 width */
	UPROPERTY(EditAnywhere, Category="SD2 Camera")
	bool bConstrainTo4By3 = false;

	/** how far it looks down while nobody is outside (the arena's CameraPitch) */
	UPROPERTY(EditAnywhere, Category="SD2 Camera", meta=(Units="Degrees"))
	float Pitch = 22.5f;

	/** Print solver state on screen */
	UPROPERTY(EditAnywhere, Category="SD2 Camera")
	bool bDebug = false;

	/** The match camera looks anew at the men, from the game's initial parameters; its first view is there at once */
	UFUNCTION(BlueprintCallable, Category="SD2 Camera")
	void ResetCamera();

	/** The winners' screen: cut to a slow orbit of the ring (what is seen when a pose has no camera of its own) */
	UFUNCTION(BlueprintCallable, Category="SD2 Camera")
	void StartWinnerOrbit() { View.StartWinnerOrbit(); }

	/** a motion of one of the men starts: its cameras (FSD2MatchView::OnMotionStart) */
	void OnMotionStart(const FSD2Fighter* Mover, int32 Id, int32 Var, int32 Shot) { View.OnMotionStart(Mover, Id, Var, Shot); }

	/** entrances: one motion camera at a time, and the last view held once it is gone (no match camera underneath) */
	void SetForEntrances(bool bOn) { View.bEntrances = bOn; }

	/** the entrance backdrop (post-process material showing the movie behind the 3D); null removes it */
	void SetBackdrop(class UMaterialInterface* Material);

	/** something else than a match works out what it shows (a scene of the season): this is its view now. bCut: another picture, nothing slides */
	void Show(const SD2::FFixedMatrix& InView, bool bCut);

	/** a material the finished picture goes through */
	void AddToPicture(class UMaterialInterface* Material);

	/** the match camera's turn in a game frame: the men's own steps are done, the referee's comes next */
	void LookAtTheMen();

	/** the cameras of the men's motions, and with them the frame's view: after the referee, before anybody is pushed */
	void GameFrame();

	/** Place the view between the last two camera ticks */
	void Present(float Alpha) { ApplyView(bInterpolate ? FMath::Clamp(Alpha, 0.0f, 1.0f) : 1.0f); }

	/** the last camera tick was a cut: the view is shown as it is, nothing is blended in from the old one */
	bool WasCut() const { return View.WasCut(); }

	const FSD2MatchView& GetView() const { return View; }

	/** the match camera in the game's numbers (rx ry rz z x y): what it shows -> where it wants to be (0 = it has not looked yet) */
	UFUNCTION(BlueprintCallable, Category="SD2 Camera")
	FString GetDebugState() const;

protected:

	void ApplyView(float Alpha);

	/** Viewport aspect ratio (16:9 when unknown) */
	float GetViewAspect() const;

	/** the men it looks at, the arena's pitch and the width of the picture, as they are now */
	TArray<const FSD2Fighter*, TInlineAllocator<4>> TakeAim();

	/** the logic's view, placed in the world; a cut shows it as it is */
	void TakeView();

	FSD2MatchView View;
	FTransform PrevView;
	FTransform CurrView;
	/** a cut not yet shown: the frame that shows it tells the renderer (camera cut: no temporal AA / Lumen history or
	 *  motion blur carried over from the old shot, which otherwise dissolves it into the new one over several frames) */
	bool bCutToShow = false;
};
