// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"

/** PS1 pad word as the game stores it (wrestler +0x33A held / +0x33C pressed) */
namespace SD2Pad
{
	constexpr uint16 L2 = 0x0001;
	constexpr uint16 R2 = 0x0002;
	constexpr uint16 L1 = 0x0004;
	constexpr uint16 R1 = 0x0008;
	constexpr uint16 Triangle = 0x0010;
	constexpr uint16 Circle = 0x0020;
	constexpr uint16 Cross = 0x0040;
	constexpr uint16 Square = 0x0080;
	constexpr uint16 Select = 0x0100;
	constexpr uint16 Start = 0x0800;
	constexpr uint16 Up = 0x1000;
	constexpr uint16 Right = 0x2000;
	constexpr uint16 Down = 0x4000;
	constexpr uint16 Left = 0x8000;
}

/**
 *  Where a wrestler stands and which way he looks, and the game's angle functions. PS1 world units; the facing is 12-bit with
 *  forward = (-sin, -cos) on (x, z).
 */
struct FSD2Locomotion
{
	/** Ground position (wrestler +0x14C x, +0x14A z) */
	int32 X = 0;
	int32 Z = 0;

	/** Body facing (+0x146), as the game stores it (not always within 0..0xFFF) */
	int16 Facing = 0;

	/** Run lock / queued stop (+0x1FD) */
	uint8 RunLock = 0;

	/** 8-way direction 0..7 (0 = down/-z, 2 = left, 4 = up/+z, 6 = right) or -1 (FUN_800512FC) */
	static int32 PadDirection(uint16 Held);

	/** Step `Current` toward `Target` by at most `MaxStep` (FUN_80027478) */
	static int16 TurnToward(int16 Current, int32 Target, int32 MaxStep);

	/** Angle that faces from (x,z) toward (tx,tz): -0x400 - ratan2(dz, dx) (FUN_8003EF80) */
	static int16 AngleToward(int32 X, int32 Z, int32 TX, int32 TZ);

	/** Game ratan2 (FUN_80066D48), 12-bit */
	static int32 RAtan2(int32 Y, int32 X);
};
