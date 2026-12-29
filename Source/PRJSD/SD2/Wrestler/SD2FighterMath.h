// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Wrestler/SD2Locomotion.h"
#include "SD2/Core/SD2Math.h"

/** What the parts of the wrestler code (SD2Fighter.cpp, SD2FighterContacts.cpp) share */
namespace SD2Fight
{
	inline int16 WrapAngle(int32 A) { return (int16)(A & 0xFFF); }

	/** a point as the game has it, in whole units */
	inline FIntVector Whole(const FVector& P)
	{
		return FIntVector(FMath::FloorToInt32(P.X), FMath::FloorToInt32(P.Y), FMath::FloorToInt32(P.Z));
	}

	/** FUN_8001E7BC / FUN_8001E814: angle of a point around a wrestler, 0 = straight ahead, 0x800 = behind */
	inline int32 RelativeAngle(int32 Facing, const FVector& From, const FVector& To)
	{
		const int32 A = FSD2Locomotion::RAtan2(FMath::RoundToInt(To.Z - From.Z), FMath::RoundToInt(To.X - From.X));
		return (-Facing - A + 0x1C00) & 0xFFF;
	}

	inline FVector Transform(const FSD2Mat3& R, const FVector& T, const FIntVector& P)
	{
		return FSD2MotionPose::MulPoint(R, T, P);
	}

	/** Ry(facing) * (x, 0, z) (FUN_80023B18 + FUN_80066788) */
	inline void RotateXZ(int32 Facing, int32 X, int32 Z, int32& OutX, int32& OutZ)
	{
		int32 S, C;
		SD2::SinCos(Facing, S, C);
		OutX = (C * X + S * Z) >> 12;
		OutZ = (-S * X + C * Z) >> 12;
	}

	/** FUN_8001C568 / FUN_8001C0C8: an attack volume against a hurt volume, boxes (|d| <= r1 + r2 on every axis). The victim's parts in
	 *  order, each against the attacker's parts in order: the FIRST part touched is the hit (-1 none); the contact is the midpoint of the
	 *  two points (a part with one point: that point) */
	int32 FirstPartTouched(const TArray<FSD2Sphere>& Hurt, const TArray<FSD2Sphere>& Atk, FVector& OutContact);

	/** the reaction table's counter class (byte 4 of @0x800888D0): 0 standing, 1 down (rolls away 0xE0), 2 out of the casket 0x676,
	 *  3 off the table 0x624; 255 the plain 0x329, -1 not in the table (the plain one too) */
	int32 ReactionRevClass(int32 R);

	/** a stretch of frames as the fight rules have it: the first and the last */
	inline bool During(const TArray<int32>& Frames, int32 Frame) { return Frame >= SD2::Pick(Frames, 0) && Frame <= SD2::Pick(Frames, 1); }

	/** one of a list at random, the draw the game makes for its lists (rand % n) */
	int32 PickOne(FSD2Fighter& F, const TArray<int32>& List, int32 N);
}
