// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2Unlocks.generated.h"

/** What the seasons have brought into the game. It belongs to the save, not to a season. */
USTRUCT()
struct PRJSD_API FSD2Unlocks
{
	GENERATED_BODY()

	/** wrestlers who are locked at the start of a new game (FSD2RosterEntry::bUnlocked), by their numbers */
	UPROPERTY(SaveGame)
	TArray<int32> Wrestlers;

	/** everything else (USD2SeasonData::Extras) */
	UPROPERTY(SaveGame)
	TArray<FName> Extras;

	bool Has(FName Extra) const { return Extras.Contains(Extra); }
	bool operator==(const FSD2Unlocks& O) const { return Wrestlers == O.Wrestlers && Extras == O.Extras; }
};
