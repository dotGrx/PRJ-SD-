// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Core/SD2Math.h"

/** Camera parameter vector as stored by the game: rotation (12-bit angles) + view-space translation */
struct FSD2CameraVector
{
	int16 Rx = 0;
	int16 Ry = 0;
	int16 Rz = 0;
	int16 Tz = 0;
	int16 Tx = 0;
	int16 Ty = 0;
};

/** One wrestler as seen by the match camera */
struct FSD2CameraSubject
{
	/** World position of the root bone (bone 0 / Hips), PS1 units */
	FIntVector Root = FIntVector::ZeroValue;

	/** Ground position (wrestler +0x14A..), PS1 units; Y is the floor height */
	FIntVector Ground = FIntVector::ZeroValue;

	/** Wrestler is outside the ring (wrestler +0xA5 == 1) */
	bool bOutsideRing = false;

	/** C7 and he is up the ladder (0x640..0x64B but 0x641 / 0x648): the prize's point is framed after his
	 *  (FUN_80022058, RE/ladder_tlc_findings.md) */
	bool bPrizePoint = false;
};

/**
 *  1:1 port of the in-match camera of WWF SmackDown! 2 (FUN_80022058, ticked once per 30 Hz game frame).
 *
 *  Each tick the camera starts from its target parameters, aims slightly toward the wrestlers' average X,
 *  then runs its refinement passes: every wrestler root is projected with the GTE, grown by a disc, and the
 *  screen-space bounding box is pushed toward the middle and zoomed until it fits. The target only moves past
 *  a dead zone, and the current camera eases toward it. Its numbers: FSD2CameraFraming in DA_SD2_Camera.
 */
class FSD2MatchCameraSolver
{
public:

	/** Reset to the initial parameters (DAT_80080F64) */
	void Reset();

	/** Run one 30 Hz camera tick */
	void Tick(const TArray<FSD2CameraSubject>& Subjects);

	/** Restore a saved/captured solver state */
	void SetState(const FSD2CameraVector& InCurrent, const FSD2CameraVector& InTarget, int16 InFrameCount)
	{
		Current = InCurrent;
		Target = InTarget;
		FrameCount = InFrameCount;
		bStarted = true;
	}

	/** Current camera parameters (what is rendered) */
	const FSD2CameraVector& GetCurrent() const { return Current; }

	/** Target camera parameters */
	const FSD2CameraVector& GetTarget() const { return Target; }

	/** 0 = it has not looked at anybody yet */
	int32 GetFrameCount() const { return FrameCount; }

	/** View matrix for the current parameters, without the 0.922 vertical squash (FUN_80024E94) */
	SD2::FFixedMatrix GetViewMatrix() const;

	/** Builds an Unreal camera transform from a PS1 view matrix */
	static FTransform ViewMatrixToWorld(const SD2::FFixedMatrix& View);

	/** how far it looks down while nobody is outside (12-bit angle; the arena's CameraPitch) */
	int16 Pitch = 0x100;

	/** Virtual screen width in PS1 pixels at the original 240-line height: 320 = original 4:3, 427 = 16:9 */
	int32 ScreenWidth = 320;

	/** Wrestlers outside don't raise the camera (over the top rope, DAT_800808B8) */
	bool bIgnoreOutsideRing = false;

private:

	FSD2CameraVector Current;
	FSD2CameraVector Target;
	int16 FrameCount = 0;
	bool bStarted = false;
};
