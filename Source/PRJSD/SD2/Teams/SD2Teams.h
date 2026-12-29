// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2TeamData.h"
#include "SD2Teams.generated.h"

/**
 *  Who belongs together in a game: its stables and who is whose manager. A new game begins with those of the data (USD2TeamLibrary), CREATE A STABLE and CREATE A
 *  MANAGER change them. Entrances, friends who run in and the season all go by them (SD2: 0x80093888, 0x80093bf8). The game's own are USD2MatchSetupSubsystem's.
 */
USTRUCT()
struct PRJSD_API FSD2Teams
{
	GENERATED_BODY()

	/** by their places, NO.1 first. A place can be free */
	UPROPERTY(SaveGame)
	TArray<FSD2Stable> Stables;

	UPROPERTY(SaveGame)
	TArray<FSD2ManagerPair> Pairs;

	/** the ready-made stables that have come into the game (0x80093d24), also those that are no longer among the stables */
	UPROPERTY(SaveGame)
	TArray<TSoftObjectPtr<USD2TeamData>> Known;

	/** as a new game has them. Whoever is locked: Learn */
	void Begin();
	/** as they were saved; the places are those the game has now */
	void GoOnFrom(const FSD2Teams& Saved);
	/** FUN_800cca1c: a ready-made stable that waits for somebody gets a place when he is there */
	void Learn(TFunctionRef<bool(const USD2WrestlerData&)> IsUnlocked);
	/** by what is unlocked in this game */
	void Learn();

	bool Knows(const USD2TeamData* Team) const { return Known.Contains(TSoftObjectPtr<USD2TeamData>(const_cast<USD2TeamData*>(Team))); }

	/** FUN_800B5498, FUN_800C1B30: the first stable that has every one of them, null if there is none */
	const FSD2Stable* Find(TConstArrayView<const USD2WrestlerData*> Men) const;
	bool AreTogether(const USD2WrestlerData* A, const USD2WrestlerData* B) const { return Find({ A, B }) != nullptr; }

	/** FUN_800ccd2c: somebody's manager, and whose manager somebody is; null: he has none, he is nobody's */
	const USD2WrestlerData* ManagerOf(const USD2WrestlerData* Man) const;
	const USD2WrestlerData* ManOf(const USD2WrestlerData* Manager) const;

	/** the first free place, INDEX_NONE = there is none */
	int32 FreeStable() const { return Stables.IndexOfByPredicate([](const FSD2Stable& S) { return !S.IsThere(); }); }
	int32 FreePair() const { return Pairs.IndexOfByPredicate([](const FSD2ManagerPair& P) { return !P.IsThere(); }); }

	bool operator==(const FSD2Teams& O) const { return Stables == O.Stables && Pairs == O.Pairs && Known == O.Known; }
};
