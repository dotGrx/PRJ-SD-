// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Wrestler/SD2Hair.h"
#include "SD2/Core/SD2Math.h"
#include "SD2/Data/SD2FightRules.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Wrestler/SD2Locomotion.h"

namespace
{
	using FFrame = FSD2HairSim::FFrame;
	using FPose = FSD2MotionPose;
	constexpr int32 HeadBone = 4;

	/** the game's vectors have 16 bits */
	FIntVector Short(const FIntVector& V)
	{
		return FIntVector((int16)V.X, (int16)V.Y, (int16)V.Z);
	}

	/** a point of a frame, in the world */
	FIntVector Out(const FFrame& F, const FIntVector& P)
	{
		return Short(F.T + FPose::MulDir(F.R, P));
	}

	/** a joint's own turn: Rx(0) * Ry(twist) * Rz(swing) (FUN_80023EA4) */
	FSD2Mat3 JointTurn(int32 Twist, int32 Swing)
	{
		const SD2::FFixedMatrix M = SD2::RotMatrixXYZ(0, (int16)Twist, (int16)Swing);
		FSD2Mat3 O;
		for (int32 i = 0; i < 9; ++i)
		{
			O.M[i] = M.R[i / 3][i % 3];
		}
		return O;
	}

	/** an angle as -0x800..0x7FF */
	int32 Wrap(int32 A)
	{
		const int32 U = (A + 0x2000) & 0xFFF;
		return U > 0x7FF ? U - 0x1000 : U;
	}
}

void FSD2HairSim::Setup(const FSD2HairData& Data)
{
	bActive = Data.bSwings && Data.Joints.Num() >= UE_ARRAY_COUNT(Joints);
	bPrevValid = false;
	for (int32 i = 0; i < UE_ARRAY_COUNT(Joints); ++i)
	{
		Twist[i] = Swing[i] = 0;
		Joints[i] = bActive ? Data.Joints[i] : FIntVector::ZeroValue;
	}
	Root.R = FPose::TurnZYX(Data.RootRotation);
	Root.T = Data.Root;
	Limit = Data.SwingLimit;
}

void FSD2HairSim::Step(const FSD2Fighter& F)
{
	FFrame Head;
	Head.R = F.BoneR[HeadBone];
	Head.T = FIntVector(FMath::RoundToInt32(F.BoneT[HeadBone].X), FMath::RoundToInt32(F.BoneT[HeadBone].Y), FMath::RoundToInt32(F.BoneT[HeadBone].Z));
	Step(Head);
}

void FSD2HairSim::Step(const FFrame& Head)
{
	if (!bActive)
	{
		return;
	}
	const FSD2HairRules& Rule = SD2::Fight().Hair;

	// how fast the head turns: how far its forward axis (10000 long, DAT_8008C000) has moved since the frame before (FUN_8003CF64)
	if (!bPrevValid)
	{
		HeadBefore = Head;
	}
	const FIntVector Moved = FPose::MulDir(FPose::Mul(FPose::Transposed(Head.R), HeadBefore.R), FIntVector(0, 0, 10000));
	const int32 Speed = FMath::Max(SD2::Sqrt(Moved.X * Moved.X + Moved.Y * Moved.Y) >> 7, 2);
	HeadBefore = Head;

	const FFrame Before[3] = { World[0], World[1], World[2] };
	World[0].R = FPose::Mul(Head.R, Root.R);
	World[0].T = Out(Head, Root.T);

	const FIntVector Along(Joints[2].X, 0, 0);                      // both joints are as long as the second one hangs from the first
	bool bAtLimit = false;
	for (int32 i = 1; i < 3; ++i)
	{
		const FFrame& Parent = World[i - 1];                        // (DAT_8008C008)
		const FFrame& Was = bPrevValid ? Before[i] : Parent;
		const FSD2Mat3 Into = FPose::Transposed(Parent.R);

		// what pulls at its end, seen from the joint above (FUN_8003CD44)
		const int32 Up = Speed * -5 / 4 - SD2::Sqrt(FMath::Abs(Parent.T.Y - Was.T.Y));
		const FIntVector Pull = FPose::MulDir(Into, FIntVector(0, Rule.Falls, 0)) + FPose::MulDir(Into, FIntVector(0, (int16)Up, 0))
			+ FPose::MulDir(Into, Short(Out(Was, Joints[i]) - Out(Parent, Joints[i])));

		FFrame Joint;                                               // where it hangs, not turned yet
		Joint.R = Parent.R;
		Joint.T = Out(Parent, Joints[i]);
		FIntVector End = Short(FPose::MulDir(JointTurn(Twist[i], Swing[i]), Along) + Pull);
		FIntVector At = Out(Joint, End);
		if (At.Y < 1)
		{
			Twist[i] = FMath::Clamp(Wrap(FSD2Locomotion::RAtan2(-End.Z, End.X)), -Rule.Twists, Rule.Twists);
			Swing[i] = FMath::Clamp(Wrap(FSD2Locomotion::RAtan2(End.Y, End.X)), -Rule.Swings, Rule.Swings);
			if (i == 1 && Swing[i] > Limit)
			{
				bAtLimit = true;
				Swing[i] = Limit;
			}
			else if (i == 2 && bAtLimit)
			{
				Swing[i] = FMath::Min(Swing[i], Rule.SwingsAtTheLimit);
			}
		}
		else
		{
			// the end would be under the floor: it is laid on it, three times over, because a joint that is turned ends elsewhere
			for (int32 Pass = 0; Pass < 3; ++Pass)
			{
				At.Y = 0;
				End = FPose::MulDir(Into, Short(At - Joint.T));
				Swing[i] = FMath::Min(Wrap(FSD2Locomotion::RAtan2(End.Y, End.X)), Rule.SwingsOnTheFloor);
				if (i == 1)
				{
					Swing[i] = FMath::Min(Swing[i], Limit);
				}
				Twist[i] = FMath::Clamp(Wrap(FSD2Locomotion::RAtan2(-End.Z, End.X)), -Rule.Twists, Rule.Twists);
				End = FPose::MulDir(JointTurn(Twist[i], Swing[i]), Along);
				At = Out(Joint, End);
			}
		}
		World[i].R = FPose::Mul(Parent.R, JointTurn(Twist[i], Swing[i]));
		World[i].T = Joint.T;
	}
	bPrevValid = true;
}

void FSD2HairSim::LocalRotation(int32 Bone, int32 Out[9]) const
{
	const int32 i = FMath::Clamp(Bone, 0, 2);
	const FSD2Mat3 R = JointTurn(Twist[i], Swing[i]);
	FMemory::Memcpy(Out, R.M, sizeof(R.M));
}
