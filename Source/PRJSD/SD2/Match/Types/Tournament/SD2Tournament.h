// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2Tournament.generated.h"

class USD2MatchTypeData;
class USD2TournamentData;
class USD2TournamentFeature;
class USD2WrestlerData;
struct FSD2MatchEntrant;
struct FSD2MatchRuleSetup;
struct FSD2Rankings;
struct FSD2Rng;

/** Somebody in a tournament. */
USTRUCT()
struct PRJSD_API FSD2TournamentMan
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<const USD2WrestlerData> Wrestler;

	/** the pad that drives him, -1 = the computer */
	UPROPERTY()
	int32 Pad = -1;

	UPROPERTY()
	bool bOut = false;
};

/**
 *  A tournament while it is played (SD2: the block 0x800962E4, RE/kotr_findings.md): who is in it, who has won so far, what
 *  comes next. The match set-up keeps it from match to match, the front end draws it (FSD2BracketScreen). How many men there are
 *  and which kinds of match comes from the match type's USD2TournamentFeature.
 */
USTRUCT()
struct PRJSD_API FSD2Tournament
{
	GENERATED_BODY()

	/** the match type it was chosen as; null: there is none */
	UPROPERTY()
	TObjectPtr<const USD2MatchTypeData> Type;

	/** from the top of the tree to the bottom */
	UPROPERTY()
	TArray<FSD2TournamentMan> Men;

	/** the winners of the matches so far, by their place in Men */
	UPROPERTY()
	TArray<int32> Winners;

	/** what kind of match each one is */
	UPROPERTY()
	TArray<TObjectPtr<const USD2MatchTypeData>> Kinds;

	/** the next match was started: how it ends counts (+0) */
	UPROPERTY()
	bool bStarted = false;

	/** the last one was skipped: the menu opens on SKIP again (0x8010D8F8) */
	UPROPERTY()
	bool bSkipped = false;

	bool IsRunning() const { return Men.Num() > 0; }
	/** FUN_800BAFA0 */
	void Reset() { *this = FSD2Tournament(); }

	/** FUN_800BAFE0: a new one. The players' men come from the places of the match set-up, the rest are drawn among the wrestlers
	 *  who may take part */
	void Draw(const USD2MatchTypeData& InType, TConstArrayView<FSD2MatchEntrant> Players, FSD2Rng& Rng, TFunctionRef<bool(const USD2WrestlerData&)> MayTakePart);
	/** the same with everybody the game has to offer who is in one of the rankings */
	void Draw(const USD2MatchTypeData& InType, TConstArrayView<FSD2MatchEntrant> Players, FSD2Rng& Rng, const FSD2Rankings& Rankings);

	const USD2TournamentFeature* GetFeature() const;
	const USD2TournamentData* GetData() const;
	/** all matches are over, one man is left */
	bool IsOver() const { return Winners.Num() >= Men.Num() - 1; }
	/** the two men of the next match by their places in Men, the upper one first; -1, -1 when it is over */
	FIntPoint GetPair() const;
	int32 GetWins(int32 Man) const;
	/** a player has one of the two men who are next (FUN_800BB6AC) */
	bool IsPlayersMatch() const;

	/** FUN_800BB3AC: the places of the next match, the upper man first */
	TArray<FSD2MatchEntrant> MakeEntrants() const;
	/** the next match's rules: as the options have them for its kind, but it goes on until somebody wins it */
	FSD2MatchRuleSetup MakeRules() const;
	/** FUN_800BB84C: nobody plays the next match. The place of its winner, 0 = the upper man */
	int32 DecideByPoints(const FSD2Rankings& Rankings, FSD2Rng& Rng) const;
	/** FUN_800BB724: a man's points for that */
	int32 GetPoints(int32 Man, const FSD2Rankings& Rankings, FSD2Rng& Rng) const;

	/** FUN_800BB2A8: the match is over, by the places of its winner and its loser in it; who has won and who is out, by their
	 *  places in Men */
	FIntPoint Book(int32 WinnersPlace, int32 LosersPlace);

	FString Describe() const;
};
