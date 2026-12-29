// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2Rankings.generated.h"

class USD2TitleData;
class USD2TitleLibrary;
enum class ESD2MatchResult : uint8;

/** A man in a ranking, by his number (USD2WrestlerData::Number). */
USTRUCT()
struct PRJSD_API FSD2RankedMan
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	int32 Man = -1;

	/** he is at home in another ranking: he has won this title as the champion of that one */
	UPROPERTY(SaveGame)
	bool bGuest = false;

	/** wins that have not brought him up a place yet */
	UPROPERTY(SaveGame)
	int32 Wins = 0;

	bool operator==(const FSD2RankedMan& O) const { return Man == O.Man && bGuest == O.bGuest && Wins == O.Wins; }
};

/** The ranking of a title: the champion, the first contender, and so on. */
USTRUCT()
struct PRJSD_API FSD2RankingTable
{
	GENERATED_BODY()

	/** USD2TitleData::Number; 0 = the men who are not ranked for any title */
	UPROPERTY(SaveGame)
	int32 Title = 0;

	UPROPERTY(SaveGame)
	TArray<FSD2RankedMan> Ranked;

	int32 PlaceOf(int32 Man) const { return Ranked.IndexOfByPredicate([Man](const FSD2RankedMan& M) { return M.Man == Man; }); }
	bool operator==(const FSD2RankingTable& O) const { return Title == O.Title && Ranked == O.Ranked; }
};

/** Two men who are ranked as a team. */
USTRUCT()
struct PRJSD_API FSD2RankedTeam
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	int32 First = -1;

	UPROPERTY(SaveGame)
	int32 Second = -1;

	UPROPERTY(SaveGame)
	int32 Wins = 0;

	bool Has(int32 Man) const { return First == Man || Second == Man; }
	bool operator==(const FSD2RankedTeam& O) const { return First == O.First && Second == O.Second && Wins == O.Wins; }
};

/** How long somebody was the champion. */
USTRUCT()
struct PRJSD_API FSD2TitleReign
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	int32 First = -1;

	/** his partner, where the title is one for teams */
	UPROPERTY(SaveGame)
	int32 Second = -1;

	UPROPERTY(SaveGame)
	int32 Defences = 0;

	bool operator==(const FSD2TitleReign& O) const { return First == O.First && Second == O.Second && Defences == O.Defences; }
};

/** The champions of a title so far (BELT RECORDS). */
USTRUCT()
struct PRJSD_API FSD2TitleHistory
{
	GENERATED_BODY()

	/** SD2 remembers the last ten of them, and counts to two digits */
	static constexpr int32 MostReigns = 10;
	static constexpr int32 MostCounted = 99;

	UPROPERTY(SaveGame)
	int32 Title = 0;

	/** the last ones, today's champion at the end */
	UPROPERTY(SaveGame)
	TArray<FSD2TitleReign> Reigns;

	/** how many there have been */
	UPROPERTY(SaveGame)
	int32 Count = 0;

	/** FUN_800c81e0 (season program) */
	void NewChampion(int32 First, int32 Second = -1);
	/** FUN_800c83b8 */
	void Defended();

	bool operator==(const FSD2TitleHistory& O) const { return Title == O.Title && Reigns == O.Reigns && Count == O.Count; }
};

/** A match as the rankings see it. */
struct PRJSD_API FSD2RankedMatch
{
	struct FMan
	{
		int32 Man = -1;
		int32 Side = 0;
		/** he wrestles: no referee, nobody at the ringside */
		bool bWrestles = true;
		/** the titles he brings along (bit number - 1) */
		int32 Titles = 0;
	};
	TArray<FMan, TInlineAllocator<4>> Men;
	/** the place of the man who won it */
	int32 Winner = INDEX_NONE;
	/** the titles that were at stake (bit number - 1) */
	int32 Titles = 0;
	ESD2MatchResult Result = ESD2MatchResult(0);
	/** (USD2MatchTypeData::bCountsForRankings) */
	bool bCounts = true;
};

/**
 *  Who holds which title and who comes after him, by the wrestlers' numbers. A new game begins with the rankings of the data
 *  (USD2TitleLibrary); every match changes them, those of the season and all others alike (SD2: 0x80093d48 and the helper object of
 *  FUN_800ccf30; the title's history 0x80093c0c).
 */
USTRUCT()
struct PRJSD_API FSD2Rankings
{
	GENERATED_BODY()

	/** FirstRank of somebody who is in no ranking */
	static constexpr int32 NotRanked = 20;

	/** the titles for one man, from the most to the least important */
	UPROPERTY(SaveGame)
	TArray<FSD2RankingTable> Tables;

	/** the men who are in none of them (SD2's "title 0") */
	UPROPERTY(SaveGame)
	FSD2RankingTable Unranked;

	/** the ranked tag teams, the champions first */
	UPROPERTY(SaveGame)
	TArray<FSD2RankedTeam> TagTeams;

	UPROPERTY(SaveGame)
	TArray<FSD2TitleHistory> Histories;

	/** the data they come from (none: nothing is loaded yet) */
	const USD2TitleLibrary* Titles = nullptr;

	/** the rankings of a new game (front end FUN_800c15e4, the first champions FUN_800c62bc) */
	void Load();
	/** the rankings that were saved. A title that was not known then has those of a new game */
	void GoOnFrom(const FSD2Rankings& Saved);

	// ------------------------------------------------------------------------------------------------ asking (Title 0 = Unranked)

	const FSD2RankingTable* Find(int32 Title) const;
	FSD2RankingTable* Find(int32 Title) { return const_cast<FSD2RankingTable*>(static_cast<const FSD2Rankings*>(this)->Find(Title)); }
	FSD2TitleHistory& HistoryOf(int32 Title);
	/** the number of the title for teams, 0 = there is none */
	int32 TeamTitle() const;

	/** FUN_800c21f0 / 800cd244: rank of a character in title T's table, -1 = not ranked */
	int32 RankOf(int32 Title, int32 Char) const;
	/** FUN_800c2378 / 800cd3cc: rank in the first table that lists him (and that table's title), NotRanked = none */
	int32 FirstRank(int32 Char, int32& OutTitle) const;
	/** FUN_800cd4b4: his place in the ranking he is at home in (OutTitle 0 = unranked), -1 = the rankings do not know him */
	int32 HomeRank(int32 Char, int32& OutTitle) const;
	/** FUN_800c4088: he is in one of the rankings */
	bool IsRanked(int32 Char) const { int32 Title = 0; return FirstRank(Char, Title) < NotRanked; }
	/** he is a champion for the character select (FUN_800b32e4): the first of the first ranking he is in, or one of the tag champions */
	bool IsChampion(int32 Char) const { int32 Title = 0; return FirstRank(Char, Title) == 0 || (TagTeams.Num() > 0 && TagTeams[0].Has(Char)); }
	/** FUN_800c214c / 800cd1a0 (save, t, place, 0): who has a place in title T's table, the champion for example; -1 = nobody */
	int32 ManAt(int32 Title, int32 Place) const;
	int32 Champion(int32 Title) const { return ManAt(Title, 0); }
	/** FUN_800cd484 */
	int32 NumRanked(int32 Title) const { const FSD2RankingTable* T = Find(Title); return T ? T->Ranked.Num() : 0; }
	/** FUN_800cd2b0: both are in the ranking of the same title, or in none */
	bool AreInOneTable(int32 A, int32 B) const;
	/** the characters in title T's table, the champion first */
	TArray<int32> RankingOf(int32 Title) const;
	/** FUN_800c250c / 800cd560: rank of a pair in either order, -1 = not ranked */
	int32 TagRank(int32 A, int32 B) const;
	/** the titles of a kind, 1 << number each */
	uint32 MaskOf(TFunctionRef<bool(const USD2TitleData&)> Kind) const;
	/** what somebody is for the titles; whoever is not in the roster is a man */
	bool IsMan(int32 Char) const;
	/** (Chyna, who fights for the men's titles, is neither) */
	bool IsWomanAmongWomen(int32 Char) const;
	bool IsLight(int32 Char) const;

	// ------------------------------------------------------------------------------------------------ changing

	/** FUN_800cdfc4: a match is over */
	void AfterMatch(const FSD2RankedMatch& Match);
	/** FUN_800cd890: a wrestler has come into the game: he goes into the first ranking that has a place for him. Where a man has several
	 *  names (FSD2Relations::SamePersonAs) the new one takes the places of the others */
	void Add(int32 Char);
	/** RE-ENTER (EXE/0005 0x800b3464): somebody leaves his ranking and becomes the last one of another (0 = of those who are in none), what he is and his wins with him */
	void ReEnter(int32 From, int32 Place, int32 To);
	/** that ranking has no place left */
	bool IsFull(int32 Title) const;

private:

	struct FStanding
	{
		int32 Man = -1;
		int32 Title = 0;
		int32 Place = -1;
		/** the titles he brings along (bit number - 1) */
		int32 Titles = 0;
	};
	using FStandings = TArray<FStanding, TInlineAllocator<4>>;

	/** FUN_800cde34, FUN_800cdf04: somebody climbs to a place, the ones between go down one. His wins begin again */
	void Move(int32 Title, int32 From, int32 To);
	void MoveTeam(int32 From, int32 To);
	/** FUN_800cecf0: they are all of one ranking. A champion counts for the ranking of the others if he holds that title too */
	bool AreOfOneTitle(FStandings& Winners, FStandings& Losers) const;
	/** half of FUN_800ce638, FUN_800cebec: a win more; some of them bring him up a place */
	void CountWin(const FStanding& S);
	/** where he is now: the one who was counted before him may have gone past him */
	FStanding StandingNow(const FStanding& S) const;
	/** FUN_800ce350: a title was at stake among the men of its ranking */
	void AfterTitleMatch(int32 AtStake, const FStandings& Winners, const FStandings& Losers);
	/** FUN_800ce638: no title, but all are of one ranking */
	void AfterPlainMatch(const FStandings& Winners, const FStandings& Losers, int32 WinnersPlace);
	/** FUN_800ce860: champions of different titles wrestled for them */
	void AfterChampionsMatch(int32 AtStake, const FStanding& Winner, const FStandings& Losers);
	/** ...and one of the beaten ones does not hold these any more */
	void LoseTitles(const FStanding& Loser);
	/** a title for one man was at stake: whoever has got the decision has it now, or somebody of his side has kept it */
	void AfterMatchForTitles(int32 AtStake, FStandings Winners, FStandings Losers, int32 WinnersPlace);
	/** FUN_800ce250, FUN_800ce1d4: two teams */
	void AfterTeamMatch(bool bAtStake, const FStandings& Winners, const FStandings& Losers);
};
