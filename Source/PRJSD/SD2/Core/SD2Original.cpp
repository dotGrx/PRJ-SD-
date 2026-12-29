// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Core/SD2Original.h"
#include "SD2/Data/SD2GameData.h"
#include "HAL/IConsoleManager.h"

static bool bSD2OriginalFaults = false;
static FAutoConsoleVariableRef CVarSD2OriginalFaults(TEXT("sd2.OriginalFaults"), bSD2OriginalFaults,
	TEXT("1: SmackDown! 2's own mistakes are back (RE/original_bugs.md), to compare with the original"));

bool SD2::HasOriginalFaults()
{
	return bSD2OriginalFaults;
}

SD2::FOriginalScope::FOriginalScope(bool bOriginal)
{
	bHadFaults = bSD2OriginalFaults;
	bHadLocks = !USD2GameData::IsEverythingUnlocked();
	Set(bOriginal, bOriginal);
}

SD2::FOriginalScope::~FOriginalScope()
{
	Set(bHadFaults, bHadLocks);
}

void SD2::FOriginalScope::Set(bool bFaults, bool bLocks)
{
	bSD2OriginalFaults = bFaults;
	if (USD2GameData* Game = const_cast<USD2GameData*>(USD2GameData::Get()))
	{
		Game->bEverythingUnlocked = !bLocks;
	}
}
