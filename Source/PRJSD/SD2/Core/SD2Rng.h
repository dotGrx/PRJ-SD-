// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"

/**
 *  The game's two random sources, shared by everything in a match (one object per match so a CPU-vs-CPU match
 *  draws from one stream like the game):
 *  - the LCG 0x80091528 (FUN_8007C12C: x = x * 0x41C64E6D + 0x3039, (x >> 16) & 0x7FFF): the CPU profile rolls;
 *  - RAND() = table 0x800850F0[u8 index 0x8008BE20++]: coin flips, waits, reactions, camera, crowd...
 *  Power-on state: LCG 0, index as left by the boot (the demos start a match at index ~34).
 */
struct PRJSD_API FSD2Rng
{
	uint32 Lcg = 0;                  // 0x80091528
	uint8 Index = 0;                 // 0x8008BE20

	/** test counters: LCG draws / table draws since the last reset */
	int32 LcgDraws = 0;
	int32 TableDraws = 0;
	int32 SparkDraws = 0;            // of the table's, those for sparks

	static const uint8 Table[256];   // 0x800850F0

	/** One of the game's programs starts (menus, entrances, match): the index is never set back, so the numbers go on from anywhere. True:
	 *  from where -SD2RandIndex= says, for comparisons */
	bool Begin();

	/** FUN_8007C12C */
	int32 Rand()
	{
		++LcgDraws;
		Lcg = Lcg * 0x41C64E6Du + 0x3039u;
		return (int32)((Lcg >> 16) & 0x7FFF);
	}

	/** RAND(): one table byte */
	uint8 Next()
	{
		++TableDraws;
		return Table[Index++];
	}

	/** FUN_80024FD4 */
	int32 Coin() { return Next() & 1; }
	/** FUN_80024FFC */
	int32 Mod3() { return Next() % 3; }
	/** FUN_80025040 */
	int32 Quarter() { return Next() & 3; }
};
