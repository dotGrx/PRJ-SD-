// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"

/**
 *  The HARDCORE match (rule byte C5; RE/hardcore_findings.md): the wrestlers' own weapons are the match type's feature
 *  (USD2HardcoreFeature), the random ones the item library's list (USD2ItemLibrary::PickRandom). This is the rule for a new
 *  one from under the ring (FUN_80041E10, R1 while carrying anything but a ladder): on the floor (A5 1) with the stick toward
 *  the ring at the apron (FUN_8003FB70 side, FUN_8003F9C4 test) FUN_80017278(W+0x33E, W) replaces the carried weapon, 0x5E4
 *  picks the new one up, facing = side * 0x400 + 0x400.
 */
namespace SD2Hardcore
{
	/** FUN_8003FB70: the side of the ring he is on (W+0x580) from his anchor: 0 -z, 1 -x, 2 +z, 3 +x (|z| >= |x| -> z) */
	PRJSD_API int32 ApronSide(int32 X, int32 Z);

	/** FUN_8003F9C4: the stick (W+0x334: 0..7, -1 none) points into the ring from that side and he is within 0x1004 of the
	 *  centre along that axis */
	PRJSD_API bool StickTowardRing(int32 Dir, int32 Side, int32 X, int32 Z);
}
