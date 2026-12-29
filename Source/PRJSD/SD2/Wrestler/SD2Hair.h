// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Motion/SD2MotionPlayer.h"

struct FSD2Fighter;
struct FSD2HairData;

/**
 *  Long hair (RE/hair_findings.md): the hair itself sits on the head and does not move, two joints below it swing (bones Hair1 / Hair2). Every
 *  game frame, after the skeleton (FUN_8003D178), the end of each joint is pulled down, held back by where the joint was the frame before, and
 *  thrown up by how fast the head turns and rises or falls; the joint then points there, as far as it can turn (FSD2HairRules, the costume's
 *  FSD2HairData). An end that would go through the floor is laid on it.
 *  In whole numbers, as the game reckons it: the test group "hair" runs it beside the game's own code. Nothing in the match reads it.
 */
struct FSD2HairSim
{
	/** a joint in the world, like the wrestler's own bones: its matrix (4.12, his size in it) and its place */
	struct FFrame
	{
		FSD2Mat3 R;
		FIntVector T = FIntVector::ZeroValue;
	};

	bool bActive = false;

	// ---- the costume's hair
	FFrame Root;                                   // the hair on the head
	int32 Limit = -0x400;                          // how far up the first joint swings
	FIntVector Joints[3];                          // where each joint hangs from the one before; the last one's x is how long both are

	// ---- state
	FFrame World[3];                               // the hair and its two joints
	FFrame HeadBefore;
	bool bPrevValid = false;
	int32 Twist[3] = {}, Swing[3] = {};            // how the joints 1 and 2 are turned

	/** the costume's hair (bSwings off = none) */
	void Setup(const FSD2HairData& Data);
	/** Forget the motion history (a camera cut / a teleport): the next step starts at rest */
	void Reset() { bPrevValid = false; }
	/** One game frame, on the head as the fighter's pose has it now */
	void Step(const FSD2Fighter& F);
	void Step(const FFrame& Head);
	/** Local rotation of hair bone Bone (1 or 2) relative to its parent, PS1 4.12 row-major (for FSD2BonePose) */
	void LocalRotation(int32 Bone, int32 Out[9]) const;
};
