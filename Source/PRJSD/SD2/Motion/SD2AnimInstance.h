// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "SD2AnimInstance.generated.h"

struct FSD2Mat3;
struct FSD2MotionPose;

/** How much of the transition offset is left at X (0..1) through the blend. Locomotion eases in and out
 *  (smootherstep); actions decay at once (ease-out cubic), or the old pose would hang still for the first
 *  frames of a strike and read as a freeze. */
inline float SD2TransitionWeight(float X, bool bEaseOut)
{
	const float L = 1.0f - X;
	return bEaseOut ? L * L * L : 1.0f - X * X * X * (X * (X * 6.0f - 15.0f) + 10.0f);
}

/** Local bone rotations of one game frame, already in the imported mesh's (Unreal) space */
struct FSD2BonePose
{
	static constexpr int32 NumBones = 31;
	FQuat Rotation[NumBones];
	FVector HipsTranslation = FVector::ZeroVector;
	bool bValid = false;
	/** the long hair's strands (bones "Hair1" / "Hair2", FSD2HairSim), local rotations; only when bHair */
	FQuat HairRotation[2] = { FQuat::Identity, FQuat::Identity };
	bool bHair = false;

	/** Converts a decoded PS1 pose: R_ue = P L P^T with P = PS1 (x, y, z) -> Unreal mesh (x, -z, -y) */
	void FromMotionPose(const FSD2MotionPose& Pose, const FIntVector& HipsOffset);
	/** the same from the bones' local rotations and the pelvis' place from the anchor */
	void FromLocals(const FSD2Mat3* Locals, const FVector& Root, const FIntVector& HipsOffset);

	static FQuat ToUnrealRotation(const int32 M[9]);
	static FVector ToUnrealVector(const FVector& Psx);
};

/** Bone names of the exported skeleton (EMD bone id -> name) */
const TCHAR* SD2BoneName(int32 Bone);

struct FSD2AnimInstanceProxy : public FAnimInstanceProxy
{
	FSD2AnimInstanceProxy() = default;
	FSD2AnimInstanceProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	FSD2BonePose Previous;
	FSD2BonePose Current;
	float Alpha = 1.0f;
	FTransform HipsOverride;
	bool bHipsOverride = false;

	// inertialized transitions: the pose on screen when a new motion starts becomes an offset that fades
	int32 TransitionSerial = 0;
	int32 HandledSerial = 0;
	int32 CutSerial = 0;
	int32 HandledCut = 0;
	float TransitionSeconds = 0.0f;
	float TransitionElapsed = 0.0f;
	bool bTransitionEaseOut = false;
	float SmoothingHalfLife = 0.0f;
	float DeltaTime = 0.0f;
	FQuat Offset[FSD2BonePose::NumBones];
	FVector HipsOffset = FVector::ZeroVector;
	FQuat Shown[FSD2BonePose::NumBones];
	FVector ShownHips = FVector::ZeroVector;
	bool bHaveShown = false;
};

/**
 *  Shows the pose the SmackDown! 2 motion runner computes each 30 Hz game frame, blending between
 *  the last two game frames for smooth high frame rates. Motion changes are inertialized: the PS1
 *  snaps to a new motion's first key (often within one 30 Hz frame); here the previous pose fades
 *  into the new motion over a short, eased transition while the game state stays exact.
 */
UCLASS(Transient)
class USD2AnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:

	/** Push the pose of a new game frame */
	void PushPose(const FSD2BonePose& Pose);

	/** 0..1 position between the previous and current game frame */
	void SetAlpha(float InAlpha) { Alpha = InAlpha; }

	/** Hips local transform for this render frame (blended in world space by the wrestler) */
	void SetHipsOverride(const FTransform& Local) { HipsOverride = Local; bHipsOverride = true; }

	const FSD2BonePose& GetCurrentPose() const { return Current; }

	/** A new motion started this game frame: fade from what is on screen into it over Seconds */
	void RequestTransition(float Seconds, bool bEaseOut = false);

	/** A camera cut (a new entrance shot, the match start): the current pose is shown exactly, nothing fades or smooths
	 *  in from before */
	void Cut();

	/** Joint rotation smoothing half-life in seconds (0 = off) */
	float SmoothingHalfLife = 0.025f;

protected:

	int32 TransitionSerial = 0;
	float TransitionSeconds = 0.0f;
	bool bTransitionEaseOut = false;
	int32 CutSerial = 0;

	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

	friend struct FSD2AnimInstanceProxy;

	FSD2BonePose Previous;
	FSD2BonePose Current;
	float Alpha = 1.0f;
	FTransform HipsOverride;
	bool bHipsOverride = false;
};
