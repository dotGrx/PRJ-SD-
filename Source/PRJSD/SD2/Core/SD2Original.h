// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"

namespace SD2
{
	/**
	 *  sd2.OriginalFaults: off in the game, which plays without the original's mistakes. The tests and the probes that lay it beside recordings of the
	 *  real game turn it on. Every place that asks has its number in RE/original_bugs.md.
	 */
	PRJSD_API bool HasOriginalFaults();

	/** as long as it lives the game is like the original (its mistakes, its locks), or like the port plays; then as it was */
	struct PRJSD_API FOriginalScope
	{
		explicit FOriginalScope(bool bOriginal);
		~FOriginalScope();

	private:

		void Set(bool bFaults, bool bLocks);
		bool bHadFaults = false;
		bool bHadLocks = false;
	};
}
