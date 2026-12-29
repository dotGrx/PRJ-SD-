// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Motion/SD2AnimInstance.h"
#include "SD2/Motion/SD2MotionPlayer.h"
#include "SD2/Core/SD2Math.h"
#include "Animation/AnimationPoseData.h"
#include "BonePose.h"

namespace
{
	const TCHAR* BoneNames[FSD2BonePose::NumBones] =
	{
		TEXT("Hips"), TEXT("Waist"), TEXT("Chest"), TEXT("Neck"), TEXT("Head"),
		TEXT("L_Clavicle"), TEXT("L_UpperArm"), TEXT("L_UpperArmTwist"), TEXT("L_Forearm"), TEXT("L_ForearmTwist1"),
		TEXT("L_ForearmTwist2"), TEXT("L_Hand"),
		TEXT("R_Clavicle"), TEXT("R_UpperArm"), TEXT("R_UpperArmTwist"), TEXT("R_Forearm"), TEXT("R_ForearmTwist1"),
		TEXT("R_ForearmTwist2"), TEXT("R_Hand"),
		TEXT("L_Thigh"), TEXT("L_ThighTwist"), TEXT("L_Shin"), TEXT("L_ShinTwist"), TEXT("L_Foot"), TEXT("L_Toe"),
		TEXT("R_Thigh"), TEXT("R_ThighTwist"), TEXT("R_Shin"), TEXT("R_ShinTwist"), TEXT("R_Foot"), TEXT("R_Toe"),
	};
}

const TCHAR* SD2BoneName(int32 Bone)
{
	return Bone >= 0 && Bone < FSD2BonePose::NumBones ? BoneNames[Bone] : TEXT("");
}

FVector FSD2BonePose::ToUnrealVector(const FVector& P)
{
	return FVector(P.X, -P.Z, -P.Y) * SD2::UnitToCm;
}

FQuat FSD2BonePose::ToUnrealRotation(const int32 L[9])
{
	// column-vector rotation in PS1 space -> R = P L P^T, P = [[1,0,0],[0,0,-1],[0,-1,0]]
	double R[3][3];
	R[0][0] = L[0];  R[0][1] = -L[2]; R[0][2] = -L[1];
	R[1][0] = -L[6]; R[1][1] = L[8];  R[1][2] = L[7];
	R[2][0] = -L[3]; R[2][1] = L[5];  R[2][2] = L[4];

	// orthonormalise (the 4.12 matrices carry rounding)
	FVector X(R[0][0], R[1][0], R[2][0]);
	FVector Y(R[0][1], R[1][1], R[2][1]);
	X.Normalize();
	FVector Z = FVector::CrossProduct(X, Y).GetSafeNormal();
	Y = FVector::CrossProduct(Z, X);

	// Unreal matrices are row-vector: the rows are the images of the basis vectors
	FMatrix M = FMatrix::Identity;
	M.SetAxes(&X, &Y, &Z);
	FQuat Q(M);
	Q.Normalize();
	return Q;
}

void FSD2BonePose::FromMotionPose(const FSD2MotionPose& Pose, const FIntVector& HipsOffset)
{
	FromLocals(Pose.Locals, FVector(Pose.Root), HipsOffset);
}

void FSD2BonePose::FromLocals(const FSD2Mat3* Locals, const FVector& Root, const FIntVector& HipsOffset)
{
	for (int32 b = 0; b < NumBones; ++b)
	{
		Rotation[b] = ToUnrealRotation(Locals[b].M);
	}
	HipsTranslation = ToUnrealVector(FVector(HipsOffset) + Root);
	bValid = true;
}

void FSD2AnimInstanceProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);

	const USD2AnimInstance* Instance = CastChecked<USD2AnimInstance>(InAnimInstance);
	Previous = Instance->Previous;
	Current = Instance->Current;
	Alpha = Instance->Alpha;
	HipsOverride = Instance->HipsOverride;
	bHipsOverride = Instance->bHipsOverride;
	TransitionSerial = Instance->TransitionSerial;
	CutSerial = Instance->CutSerial;
	TransitionSeconds = Instance->TransitionSeconds;
	bTransitionEaseOut = Instance->bTransitionEaseOut;
	SmoothingHalfLife = Instance->SmoothingHalfLife;
	DeltaTime = DeltaSeconds;
}

bool FSD2AnimInstanceProxy::Evaluate(FPoseContext& Output)
{
	Output.ResetToRefPose();
	if (!Current.bValid)
	{
		return true;
	}

	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	const FReferenceSkeleton& Ref = Bones.GetReferenceSkeleton();
	const bool bBlend = Previous.bValid && Alpha < 1.0f;

	// the game pose for this render frame (local rotations, hips translation)
	FQuat Game[FSD2BonePose::NumBones];
	FVector GameHips;
	for (int32 b = 0; b < FSD2BonePose::NumBones; ++b)
	{
		Game[b] = bBlend ? FQuat::Slerp(Previous.Rotation[b], Current.Rotation[b], Alpha).GetNormalized() : Current.Rotation[b];
	}
	GameHips = bBlend ? FMath::Lerp(Previous.HipsTranslation, Current.HipsTranslation, Alpha) : Current.HipsTranslation;
	if (bHipsOverride)
	{
		Game[0] = HipsOverride.GetRotation().GetNormalized();
		GameHips = HipsOverride.GetTranslation();
	}

	// a cut: forget what was shown (no offset to fade, no smoothing toward the old pose)
	if (CutSerial != HandledCut)
	{
		HandledCut = CutSerial;
		HandledSerial = TransitionSerial;
		bHaveShown = false;
		TransitionElapsed = TransitionSeconds;
	}
	// inertialization: on a new motion, what was shown becomes an offset on top of the new pose ...
	if (TransitionSerial != HandledSerial)
	{
		HandledSerial = TransitionSerial;
		if (bHaveShown && TransitionSeconds > 0.0f)
		{
			for (int32 b = 0; b < FSD2BonePose::NumBones; ++b)
			{
				Offset[b] = (Shown[b] * Game[b].Inverse()).GetNormalized();
			}
			HipsOffset = ShownHips - GameHips;
			if (bHipsOverride)
			{
				// the wrestler blends the hips in world space (with its own fading offset)
				Offset[0] = FQuat::Identity;
				HipsOffset = FVector::ZeroVector;
			}
			TransitionElapsed = 0.0f;
		}
	}
	else
	{
		TransitionElapsed += DeltaTime;
	}
	// ... that eases out (smootherstep), so the move starts from the old pose without a snap
	float W = 0.0f;
	if (TransitionSeconds > 0.0f && TransitionElapsed < TransitionSeconds && bHaveShown)
	{
		const float X = FMath::Clamp(TransitionElapsed / TransitionSeconds, 0.0f, 1.0f);
		W = SD2TransitionWeight(X, bTransitionEaseOut);
	}
	// light exponential smoothing of joint rotations: softens the one-frame key snaps of the PS1 data
	const float Follow = (SmoothingHalfLife > 0.0f && bHaveShown) ? 1.0f - FMath::Pow(2.0f, -DeltaTime / SmoothingHalfLife) : 1.0f;
	for (int32 b = 0; b < FSD2BonePose::NumBones; ++b)
	{
		const FQuat Target = W > 0.0f ? (FQuat::Slerp(FQuat::Identity, Offset[b], W) * Game[b]).GetNormalized() : Game[b];
		Shown[b] = (b == 0 && bHipsOverride) || Follow >= 1.0f ? Target : FQuat::Slerp(Shown[b], Target, Follow).GetNormalized();
	}
	ShownHips = GameHips + HipsOffset * W;
	bHaveShown = true;

	for (int32 b = 0; b < FSD2BonePose::NumBones; ++b)
	{
		const int32 MeshIndex = Ref.FindBoneIndex(FName(BoneNames[b]));
		if (MeshIndex == INDEX_NONE)
		{
			continue;
		}
		const FCompactPoseBoneIndex Compact = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
		if (Compact == INDEX_NONE)
		{
			continue;
		}
		FTransform& T = Output.Pose[Compact];
		T.SetRotation(Shown[b]);
		if (b == 0)
		{
			T.SetTranslation(ShownHips);
		}
	}
	// the hair strands (Hair0 stays at its bind on the head): blended between the game frames like the joints
	if (Current.bHair)
	{
		static const FName HairBones[2] = { FName(TEXT("Hair1")), FName(TEXT("Hair2")) };
		for (int32 k = 0; k < 2; ++k)
		{
			const int32 MeshIndex = Ref.FindBoneIndex(HairBones[k]);
			const FCompactPoseBoneIndex Compact = MeshIndex == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE)
				: Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
			if (Compact == INDEX_NONE)
			{
				continue;
			}
			Output.Pose[Compact].SetRotation(bBlend && Previous.bHair
				? FQuat::Slerp(Previous.HairRotation[k], Current.HairRotation[k], Alpha).GetNormalized() : Current.HairRotation[k]);
		}
	}
	return true;
}

void USD2AnimInstance::RequestTransition(float Seconds, bool bEaseOut)
{
	// the new motion is shown at its target pose straight away; the fading offset covers the change
	Previous = Current;
	TransitionSeconds = Seconds;
	bTransitionEaseOut = bEaseOut;
	++TransitionSerial;
}

void USD2AnimInstance::Cut()
{
	Previous = Current;
	Alpha = 1.0f;
	++CutSerial;
}

FAnimInstanceProxy* USD2AnimInstance::CreateAnimInstanceProxy()
{
	return new FSD2AnimInstanceProxy(this);
}

void USD2AnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete InProxy;
}

void USD2AnimInstance::PushPose(const FSD2BonePose& Pose)
{
	Previous = Current.bValid ? Current : Pose;
	Current = Pose;
	Alpha = 0.0f;
}
