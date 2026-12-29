// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Season/SD2SeasonState.h"
#include "SD2PpvRules.generated.h"

class FSD2SeasonRules;
class USD2PpvData;
class USD2SeasonData;
struct FSD2MatchOutcome;
struct FSD2Rng;

/** One of the best P.P.V.s. Ratings are in tenths of a percent. */
USTRUCT()
struct PRJSD_API FSD2PpvShowRecord
{
	GENERATED_BODY()

	UPROPERTY()
	FString Name;

	UPROPERTY()
	int32 Rating = 0;
};

/** One of the best matches. */
USTRUCT()
struct PRJSD_API FSD2PpvMatchRecord
{
	GENERATED_BODY()

	/** of the P.P.V. it was on */
	UPROPERTY()
	FString Show;

	UPROPERTY()
	int32 Rating = 0;

	/** its place on the card */
	UPROPERTY()
	int32 Number = 0;

	/** by its name (USD2SeasonData::Matches): places can change */
	UPROPERTY()
	FName Kind;

	UPROPERTY()
	FSD2CardMatch Match;

	/** the match with its kind where it is now */
	FSD2CardMatch Get(const USD2SeasonData& Season) const;
};

/** A P.P.V. that is over, or on: what it is called and what the audience thought of its matches so far. */
USTRUCT()
struct PRJSD_API FSD2PpvState
{
	GENERATED_BODY()

	UPROPERTY()
	FString Name;

	UPROPERTY()
	int32 Ratings[FSD2SeasonCard::NumMatches] = {};

	int32 GetAverage() const;
};

/** AUDIENCE RANKING: the best P.P.V.s and the best matches, the best one first. */
USTRUCT()
struct PRJSD_API FSD2PpvRecords
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FSD2PpvShowRecord> Shows;

	UPROPERTY()
	TArray<FSD2PpvMatchRecord> Matches;

	/** as a new game has them */
	void Begin(const USD2PpvData& Data, const USD2SeasonData& Season);

	/** 0x800ad510: a P.P.V. is over */
	void Enter(const FSD2PpvState& Ppv, const FSD2SeasonCard& Card, const USD2PpvData& Data, const USD2SeasonData& Season);

	/** it would be among the best ones */
	bool IsAmongTheShows(int32 Rating) const { return Shows.ContainsByPredicate([Rating](const FSD2PpvShowRecord& R) { return R.Rating < Rating; }); }
	/** 0x800c611c: which matches of a P.P.V. will be among the best ones when all of its matches are in */
	TArray<int32> GetMatchesAmong(const FSD2PpvState& Ppv) const;
};

namespace SD2Ppv
{
	/** who there is to draw a card from: the season's men in the order they stand in there, or a new game's; without its players and its stories */
	PRJSD_API void BeginState(FSD2SeasonState& State, const FSD2SeasonState& Season, FSD2SeasonRules& Rules, const USD2PpvData& Data);

	/** 0x800c5698: what the audience thinks of a match. Held: how it went; null: it was skipped */
	PRJSD_API int32 Rate(const USD2PpvData& Data, const USD2SeasonData& Season, const FSD2CardMatch& Match, const FSD2MatchOutcome* Held, FSD2Rng& Rng);
}
