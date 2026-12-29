// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Match/Types/Hardcore/SD2Hardcore.h"
#include "SD2/Arena/SD2ArenaTypes.h"

namespace SD2Hardcore
{
	int32 ApronSide(int32 X, int32 Z)
	{
		if (FMath::Abs(Z) < FMath::Abs(X))
		{
			return X < 0 ? 1 : 3;
		}
		return Z < 0 ? 0 : 2;
	}

	bool StickTowardRing(int32 Dir, int32 Side, int32 X, int32 Z)
	{
		// W+0x334 is an unsigned 16-bit compare: -1 (no stick) passes none of the ranges
		if (Dir < 0)
		{
			return false;
		}
		const int32 Near = SD2::Places().ReachesInFrom;
		bool bOk = false;
		if ((Dir < 2 || Dir == 7) && Side == 2 && Z < Near) bOk = true;
		if (Dir >= 1 && Dir <= 3 && Side == 3 && X < Near) bOk = true;
		if (Dir >= 3 && Dir <= 5 && Side == 0 && Z > -Near) bOk = true;
		if (Dir >= 5 && Dir <= 7 && Side == 1 && X > -Near) bOk = true;
		return bOk;
	}
}
