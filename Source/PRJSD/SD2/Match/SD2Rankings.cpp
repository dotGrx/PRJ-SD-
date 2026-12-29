// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Match/SD2Rankings.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2MatchEndData.h"
#include "SD2/Data/SD2RosterData.h"
#include "SD2/Data/SD2TitleData.h"
#include "SD2/Data/SD2WrestlerData.h"

namespace
{
	int32 NumberOf(const TSoftObjectPtr<USD2WrestlerData>& W)
	{
		const USD2WrestlerData* D = W.LoadSynchronous();
		return D ? D->Number : -1;
	}

	const USD2WrestlerData* ByNumber(int32 Char)
	{
		const USD2RosterData* Roster = USD2GameData::GetRoster();
		return Roster ? Roster->FindByNumber(Char) : nullptr;
	}

	bool Has(int32 TitleMask, int32 Title)
	{
		return ((TitleMask >> (Title - 1)) & 1) != 0;
	}
}

// ---------------------------------------------------------------------------------------------- the champions so far

void FSD2TitleHistory::NewChampion(int32 First, int32 Second)
{
	Count = FMath::Min(Count + 1, MostCounted);
	FSD2TitleReign& R = Reigns.AddDefaulted_GetRef();
	R.First = First;
	R.Second = Second;
	if (Reigns.Num() > MostReigns)
	{
		Reigns.RemoveAt(0);
	}
}

void FSD2TitleHistory::Defended()
{
	if (Reigns.Num() > 0)
	{
		Reigns.Last().Defences = FMath::Min(Reigns.Last().Defences + 1, MostCounted);
	}
}

// ---------------------------------------------------------------------------------------------- a new game

void FSD2Rankings::Load()
{
	Tables.Reset();
	TagTeams.Reset();
	Histories.Reset();
	Unranked = FSD2RankingTable();
	Titles = USD2GameData::GetTitles();
	if (!Titles)
	{
		return;
	}
	auto Fill = [](FSD2RankingTable& Table, const TArray<TSoftObjectPtr<USD2WrestlerData>>& Men)
	{
		for (const TSoftObjectPtr<USD2WrestlerData>& W : Men)
		{
			Table.Ranked.AddDefaulted_GetRef().Man = NumberOf(W);
		}
	};
	for (const TObjectPtr<USD2TitleData>& T : Titles->Titles)
	{
		FSD2TitleHistory& History = HistoryOf(T->Number);
		if (T->IsForTeams())
		{
			for (const FSD2RankedPair& P : T->TeamRanking)
			{
				FSD2RankedTeam& Team = TagTeams.AddDefaulted_GetRef();
				Team.First = NumberOf(P.First);
				Team.Second = NumberOf(P.Second);
			}
			if (TagTeams.Num() > 0)
			{
				History.NewChampion(TagTeams[0].First, TagTeams[0].Second);
			}
			continue;
		}
		FSD2RankingTable& Table = Tables.AddDefaulted_GetRef();
		Table.Title = T->Number;
		Fill(Table, T->Ranking);
		if (Table.Ranked.Num() > 0)
		{
			History.NewChampion(Table.Ranked[0].Man);
		}
	}
	Fill(Unranked, Titles->Unranked);
	// who is there from the start and not only once a season has brought him: he comes in the way he would have then
	const USD2RosterData* Roster = USD2GameData::IsEverythingUnlocked() ? USD2GameData::GetRoster() : nullptr;
	for (const FSD2RosterEntry& E : Roster ? Roster->Wrestlers : TArray<FSD2RosterEntry>())
	{
		if (E.Wrestler && !E.bUnlocked && !E.bHidden && E.Wrestler->Relations.OtherNames.IsEmpty())
		{
			Add(E.Wrestler->Number);
		}
	}
}

void FSD2Rankings::GoOnFrom(const FSD2Rankings& Saved)
{
	Load();
	for (FSD2RankingTable& Table : Tables)
	{
		if (const FSD2RankingTable* Was = Saved.Find(Table.Title))
		{
			Table = *Was;
		}
	}
	Unranked = Saved.Unranked;
	TagTeams = Saved.TagTeams;
	for (const FSD2TitleHistory& History : Saved.Histories)
	{
		HistoryOf(History.Title) = History;
	}
}

// ---------------------------------------------------------------------------------------------- asking

const FSD2RankingTable* FSD2Rankings::Find(int32 Title) const
{
	return Title == 0 ? &Unranked : Tables.FindByPredicate([Title](const FSD2RankingTable& X) { return X.Title == Title; });
}

FSD2TitleHistory& FSD2Rankings::HistoryOf(int32 Title)
{
	if (FSD2TitleHistory* Found = Histories.FindByPredicate([Title](const FSD2TitleHistory& H) { return H.Title == Title; }))
	{
		return *Found;
	}
	FSD2TitleHistory& New = Histories.AddDefaulted_GetRef();
	New.Title = Title;
	return New;
}

int32 FSD2Rankings::TeamTitle() const
{
	const TObjectPtr<USD2TitleData>* T = Titles ? Titles->Titles.FindByPredicate([](const TObjectPtr<USD2TitleData>& X) { return X && X->IsForTeams(); }) : nullptr;
	return T ? (*T)->Number : 0;
}

int32 FSD2Rankings::TagRank(int32 A, int32 B) const
{
	return TagTeams.IndexOfByPredicate([A, B](const FSD2RankedTeam& T) { return (T.First == A && T.Second == B) || (T.First == B && T.Second == A); });
}

TArray<int32> FSD2Rankings::RankingOf(int32 Title) const
{
	TArray<int32> Men;
	if (const FSD2RankingTable* T = Find(Title))
	{
		Algo::Transform(T->Ranked, Men, [](const FSD2RankedMan& M) { return M.Man; });
	}
	return Men;
}

int32 FSD2Rankings::RankOf(int32 Title, int32 Char) const
{
	const FSD2RankingTable* T = Find(Title);
	return T ? T->PlaceOf(Char) : INDEX_NONE;
}

int32 FSD2Rankings::FirstRank(int32 Char, int32& OutTitle) const
{
	OutTitle = 0;
	for (const FSD2RankingTable& T : Tables)
	{
		const int32 I = T.PlaceOf(Char);
		if (I != INDEX_NONE)
		{
			OutTitle = T.Title;
			return I;
		}
	}
	return NotRanked;
}

int32 FSD2Rankings::HomeRank(int32 Char, int32& OutTitle) const
{
	auto Home = [Char](const FSD2RankingTable& T)
	{
		return T.Ranked.IndexOfByPredicate([Char](const FSD2RankedMan& M) { return M.Man == Char && !M.bGuest; });
	};
	for (const FSD2RankingTable& T : Tables)
	{
		const int32 Place = Home(T);
		if (Place != INDEX_NONE)
		{
			OutTitle = T.Title;
			return Place;
		}
	}
	const int32 Place = Home(Unranked);
	OutTitle = Place == INDEX_NONE ? -1 : 0;
	return Place;
}

int32 FSD2Rankings::ManAt(int32 Title, int32 Place) const
{
	const FSD2RankingTable* T = Find(Title);
	return T && T->Ranked.IsValidIndex(Place) ? T->Ranked[Place].Man : -1;
}

bool FSD2Rankings::AreInOneTable(int32 A, int32 B) const
{
	auto Both = [A, B](const FSD2RankingTable& T) { return T.PlaceOf(A) != INDEX_NONE && T.PlaceOf(B) != INDEX_NONE; };
	return A != B && (Tables.ContainsByPredicate(Both) || Both(Unranked));
}

uint32 FSD2Rankings::MaskOf(TFunctionRef<bool(const USD2TitleData&)> Kind) const
{
	uint32 Mask = 0;
	for (const TObjectPtr<USD2TitleData>& T : Titles ? Titles->Titles : TArray<TObjectPtr<USD2TitleData>>())
	{
		Mask |= Kind(*T) ? 1u << T->Number : 0;
	}
	return Mask;
}

bool FSD2Rankings::IsMan(int32 Char) const
{
	const USD2WrestlerData* W = ByNumber(Char);
	return !W || !W->bFemale;
}

bool FSD2Rankings::IsWomanAmongWomen(int32 Char) const
{
	const USD2WrestlerData* W = ByNumber(Char);
	return W && W->bFemale && !W->bAmongTheMen;
}

bool FSD2Rankings::IsLight(int32 Char) const
{
	const USD2WrestlerData* W = ByNumber(Char);
	return W && W->bLightHeavyweight;
}

// ---------------------------------------------------------------------------------------------- who comes and goes

bool FSD2Rankings::IsFull(int32 Title) const
{
	return Titles && NumRanked(Title) >= Titles->Places;
}

void FSD2Rankings::ReEnter(int32 From, int32 Place, int32 To)
{
	FSD2RankingTable* Old = Find(From);
	FSD2RankingTable* New = Find(To);
	if (Old && New && Old != New && Old->Ranked.IsValidIndex(Place) && !IsFull(To))
	{
		New->Ranked.Add(Old->Ranked[Place]);
		Old->Ranked.RemoveAt(Place);
	}
}

void FSD2Rankings::Add(int32 Char)
{
	auto Is = [Char](const TSoftObjectPtr<USD2WrestlerData>& W) { return NumberOf(W) == Char; };
	if (!Titles || Titles->NeverRanked.ContainsByPredicate(Is))
	{
		return;
	}
	const USD2WrestlerData* W = ByNumber(Char);
	const TConstArrayView<TSoftObjectPtr<USD2WrestlerData>> Names = W ? W->Relations.OtherNames : TConstArrayView<TSoftObjectPtr<USD2WrestlerData>>();
	if (Names.Num() > 0)
	{
		auto Rename = [&](int32& Man)
		{
			if (Names.ContainsByPredicate([Man](const TSoftObjectPtr<USD2WrestlerData>& N) { return NumberOf(N) == Man; }))
			{
				Man = Char;
			}
		};
		auto RenameAll = [&](FSD2RankingTable& T) { for (FSD2RankedMan& M : T.Ranked) { Rename(M.Man); } };
		for (FSD2RankingTable& T : Tables)
		{
			RenameAll(T);
		}
		RenameAll(Unranked);
		for (FSD2RankedTeam& T : TagTeams)
		{
			Rename(T.First);
			Rename(T.Second);
		}
		return;
	}
	int32 Title = 0;
	if (HomeRank(Char, Title) != INDEX_NONE)
	{
		return;
	}
	const FSD2RankingEntry* Own = Titles->Entries.FindByPredicate([&Is](const FSD2RankingEntry& E) { return Is(E.Wrestler); });
	for (const TObjectPtr<USD2TitleData>& T : Own ? Own->Rankings : Titles->EntryOfOthers)
	{
		FSD2RankingTable* Table = Find(T ? T->Number : 0);
		if (Table && Table->Ranked.Num() < Titles->Places)
		{
			Table->Ranked.AddDefaulted_GetRef().Man = Char;
			return;
		}
	}
}

// ---------------------------------------------------------------------------------------------- after a match

void FSD2Rankings::Move(int32 Title, int32 From, int32 To)
{
	FSD2RankingTable* T = Title != 0 ? Find(Title) : nullptr;       // (nobody climbs among the unranked)
	if (T && From > 0 && To >= 0 && To <= From && T->Ranked.IsValidIndex(From) && To < Titles->Places - 1)
	{
		FSD2RankedMan Man = T->Ranked[From];
		Man.Wins = 0;
		T->Ranked.RemoveAt(From);
		T->Ranked.Insert(Man, To);
	}
}

void FSD2Rankings::MoveTeam(int32 From, int32 To)
{
	if (From > 0 && To >= 0 && To <= From && TagTeams.IsValidIndex(From) && To < Titles->Places - 1)
	{
		FSD2RankedTeam Team = TagTeams[From];
		Team.Wins = 0;
		TagTeams.RemoveAt(From);
		TagTeams.Insert(Team, To);
	}
}

void FSD2Rankings::CountWin(const FStanding& S)
{
	FSD2RankingTable* T = S.Title != 0 ? Find(S.Title) : nullptr;
	if (T && S.Place > 1 && T->Ranked.IsValidIndex(S.Place) && ++T->Ranked[S.Place].Wins == Titles->WinsToMoveUp)
	{
		Move(S.Title, S.Place, S.Place - 1);
	}
}

FSD2Rankings::FStanding FSD2Rankings::StandingNow(const FStanding& S) const
{
	FStanding Now = S;
	if (!SD2::HasOriginalFaults())                          // R3
	{
		const FSD2RankingTable* T = Find(S.Title);
		Now.Place = T ? T->PlaceOf(S.Man) : S.Place;
	}
	return Now;
}

bool FSD2Rankings::AreOfOneTitle(FStandings& Winners, FStandings& Losers) const
{
	TArray<FStanding*, TInlineAllocator<4>> All;
	for (FStandings* Side : { &Winners, &Losers })
	{
		for (FStanding& S : *Side)
		{
			All.Add(&S);
		}
	}
	FStanding* Champion = nullptr;
	int32 Others = -1;
	for (FStanding* S : All)
	{
		if (S->Place != 0)
		{
			Others = S->Title;
		}
		else if (Champion)
		{
			return false;
		}
		else
		{
			Champion = S;
		}
	}
	if (Champion)
	{
		if (Others < 0 || ManAt(Others, 0) != Champion->Man)
		{
			return false;
		}
		Champion->Title = Others;
	}
	return !All.ContainsByPredicate([&All](const FStanding* S) { return S->Title != All[0]->Title; });
}

void FSD2Rankings::AfterMatch(const FSD2RankedMatch& Match)
{
	const bool bTitle = Match.Titles != 0;
	if (!Titles || !Match.bCounts || !SD2::IsWon(Match.Result) || !Match.Men.IsValidIndex(Match.Winner) || (bTitle && !SD2::TakesATitle(Match.Result)))
	{
		return;                                             // (no title changes hands by a count-out or a disqualification)
	}
	// FUN_800cdc28: the two sides
	FStandings Winners, Losers;
	int32 WinnersPlace = INDEX_NONE;
	const FSD2RankedMatch::FMan& Won = Match.Men[Match.Winner];
	for (const FSD2RankedMatch::FMan& M : Match.Men)
	{
		if (!M.bWrestles || M.Man < 0)
		{
			continue;
		}
		FStanding S;
		S.Man = M.Man;
		S.Place = HomeRank(M.Man, S.Title);
		if (S.Place == INDEX_NONE)
		{
			return;                                         // somebody the rankings do not know: they stay as they are
		}
		const bool bHisSide = M.Side == Won.Side;
		S.Titles = M.Titles;
		if (bHisSide && M.Man == Won.Man)
		{
			WinnersPlace = Winners.Num();
		}
		(bHisSide ? Winners : Losers).Add(S);
	}
	const bool bOneIsAlone = Winners.Num() == 1 || Losers.Num() == 1;
	const int32 TeamTitleBit = TeamTitle() > 0 ? 1 << (TeamTitle() - 1) : 0;
	const int32 ForOneMan = Match.Titles & ~TeamTitleBit;
	if (Winners.Num() == 2 && Losers.Num() == 2 && (ForOneMan == 0 || SD2::HasOriginalFaults()))      // R1
	{
		AfterTeamMatch(bTitle, Winners, Losers);
	}
	else if (ForOneMan != 0 && !SD2::HasOriginalFaults())
	{
		AfterMatchForTitles(ForOneMan, Winners, Losers, WinnersPlace);
	}
	else if (Winners.Num() > 0 && Losers.Num() > 0 && bOneIsAlone)
	{
		const bool bOneTitle = AreOfOneTitle(Winners, Losers);         // FUN_800cee34
		if (bTitle)
		{
			if (bOneTitle)
			{
				AfterTitleMatch(Match.Titles, Winners, Losers);
			}
			else
			{
				Winners[0].Titles = Winners.Last().Titles;
				Losers[0].Titles = Losers.Last().Titles;
				AfterChampionsMatch(Match.Titles, Winners[0], Losers);
			}
		}
		else if (bOneTitle)
		{
			AfterPlainMatch(Winners, Losers, WinnersPlace);
		}
		else
		{
			for (const FStanding& S : Winners)
			{
				CountWin(StandingNow(S));
			}
		}
	}
}

void FSD2Rankings::AfterMatchForTitles(int32 AtStake, FStandings Winners, FStandings Losers, int32 WinnersPlace)
{
	if (!Winners.IsValidIndex(WinnersPlace) || Losers.Num() == 0)
	{
		return;
	}
	// who holds what is at stake; a champion who is not here at all has lost it as well
	auto Holds = [this, AtStake](int32 Man)
	{
		int32 Mask = 0;
		for (const FSD2RankingTable& T : Tables)
		{
			Mask |= Has(AtStake, T.Title) && ManAt(T.Title, 0) == Man ? 1 << (T.Title - 1) : 0;
		}
		return Mask;
	};
	for (FStandings* Side : { &Winners, &Losers })
	{
		for (FStanding& S : *Side)
		{
			S.Titles = Holds(S.Man);
		}
	}
	for (const FSD2RankingTable& T : Tables)
	{
		FStanding Champion;
		Champion.Man = Has(AtStake, T.Title) ? ManAt(T.Title, 0) : -1;
		auto IsHe = [&Champion](const FStanding& S) { return S.Man == Champion.Man; };
		if (Champion.Man >= 0 && !Winners.ContainsByPredicate(IsHe) && !Losers.ContainsByPredicate(IsHe))
		{
			Champion.Place = HomeRank(Champion.Man, Champion.Title);
			Champion.Titles = Holds(Champion.Man);
			Losers.Add(Champion);
		}
	}
	// what the winning side brought along it keeps, whoever of them has got the decision
	for (const FSD2RankingTable& T : Tables)
	{
		if (Winners.ContainsByPredicate([&T](const FStanding& S) { return Has(S.Titles, T.Title); }))
		{
			HistoryOf(T.Title).Defended();
			AtStake &= ~(1 << (T.Title - 1));
		}
	}
	if (AtStake == 0)
	{
		return;
	}
	const FStanding Winner = Winners[WinnersPlace];
	FStandings Alone;
	Alone.Add(Winner);
	Losers.StableSort([](const FStanding& A, const FStanding& B) { return A.Titles != 0 && B.Titles == 0; });
	FStandings SameLosers = Losers;
	if (FMath::CountBits(uint32(AtStake)) == 1 && AreOfOneTitle(Alone, SameLosers) && Has(AtStake, Alone[0].Title))
	{
		AfterTitleMatch(AtStake, Alone, SameLosers);
	}
	else
	{
		AfterChampionsMatch(AtStake, Winner, Losers);
	}
}

void FSD2Rankings::AfterTeamMatch(bool bAtStake, const FStandings& Winners, const FStandings& Losers)
{
	const int32 Rank = TagRank(Winners[0].Man, Winners[1].Man);
	const int32 Beaten = TagRank(Losers[0].Man, Losers[1].Man);
	auto IsRanked = [&](int32 Place)
	{
		TagTeams.SetNum(FMath::Min(TagTeams.Num(), Titles->Places - 1));
		FSD2RankedTeam New;
		New.First = Winners[0].Man;
		New.Second = Winners[1].Man;
		TagTeams.Insert(New, FMath::Min(Place, TagTeams.Num()));
	};
	if (bAtStake)
	{
		FSD2TitleHistory& History = HistoryOf(TeamTitle());
		if (Rank == 0)
		{
			History.Defended();
		}
		else if (Rank > 0)
		{
			History.NewChampion(TagTeams[Rank].First, TagTeams[Rank].Second);
			MoveTeam(Rank, Beaten);
		}
		else if (!SD2::HasOriginalFaults())                 // R2 (SD2 writes nonsense into the title's history)
		{
			History.NewChampion(Winners[0].Man, Winners[1].Man);
			IsRanked(0);
		}
		return;
	}
	if (Rank == INDEX_NONE)
	{
		IsRanked(Titles->Places);
	}
	else if (Rank > 1)
	{
		if (Beaten > 0 && Beaten <= Rank)
		{
			MoveTeam(Rank, Beaten);
		}
		else if (++TagTeams[Rank].Wins >= Titles->TeamWinsToMoveUp)
		{
			MoveTeam(Rank, Rank - 1);
		}
	}
}

void FSD2Rankings::AfterPlainMatch(const FStandings& Winners, const FStandings& Losers, int32 WinnersPlace)
{
	int32 Best = NotRanked;                                 // the best man they have beaten, the champion aside
	for (const FStanding& S : Losers)
	{
		Best = S.Place != 0 ? FMath::Min(Best, S.Place) : Best;
	}
	for (int32 i = 0; i < Winners.Num(); ++i)
	{
		const FStanding S = StandingNow(Winners[i]);
		if (i == WinnersPlace && Best < S.Place && S.Title != 0)
		{
			Move(S.Title, S.Place, Best);
		}
		else
		{
			CountWin(S);
		}
	}
}

void FSD2Rankings::AfterTitleMatch(int32 AtStake, const FStandings& Winners, const FStandings& Losers)
{
	FSD2TitleHistory& History = HistoryOf(FMath::CountTrailingZeros(uint32(AtStake)) + 1);
	const FStanding& Winner = Winners[0];
	if (Winner.Place == 0)
	{
		History.Defended();
		return;
	}
	History.NewChampion(Winner.Man);
	const FStanding* Old = Losers.FindByPredicate([](const FStanding& S) { return S.Place == 0; });
	// does the old champion hold another title?
	FSD2RankingTable* Other = Old ? Tables.FindByPredicate([Old](const FSD2RankingTable& T) { return T.Title != Old->Title && T.Ranked.Num() > 0 && T.Ranked[0].Man == Old->Man; }) : nullptr;
	if (!Other)
	{
		Move(Winner.Title, Winner.Place, 0);                // no: he is the first contender now
		return;
	}
	// yes: he leaves this ranking and is at home in that one from now on
	FSD2RankingTable* Table = Find(Winner.Title);
	if (!Table->Ranked[0].bGuest)
	{
		Other->Ranked[0].bGuest = false;
	}
	Table->Ranked.RemoveAt(0);
	for (FSD2RankedMan& M : Table->Ranked)
	{
		M.Wins = 0;
	}
	if (Winner.Place > 1)
	{
		Move(Winner.Title, Winner.Place - 1, 0);
	}
}

void FSD2Rankings::LoseTitles(const FStanding& Loser)
{
	// a title he keeps: that of his own ranking if he can
	FSD2RankingTable* Keeps = nullptr;
	bool bLeavesHome = false;
	for (FSD2RankingTable& T : Tables)
	{
		if (T.Ranked.Num() == 0 || T.Ranked[0].Man != Loser.Man)
		{
			continue;
		}
		const bool bLost = Has(Loser.Titles, T.Title);
		if (T.Ranked[0].bGuest)
		{
			Keeps = !bLost && !Keeps ? &T : Keeps;
		}
		else if (bLost)
		{
			bLeavesHome = true;
		}
		else
		{
			Keeps = &T;
		}
	}
	if (Keeps)
	{
		if (bLeavesHome)
		{
			Keeps->Ranked[0].bGuest = false;
		}
		return;
	}
	FSD2RankingTable* Home = Find(Loser.Title);
	if (!Home || Home->Ranked.Num() == 0 || (Home->Ranked[0].Man != Loser.Man && !SD2::HasOriginalFaults()))
	{
		return;                                             // R4: SD2 lists its champion twice when somebody else of this ranking has lost
	}
	// none: he is the first contender of his ranking. Where that has no place for one more, the last one goes into another
	if (Home->Ranked.Num() >= Titles->Places)
	{
		FSD2RankedMan Last = Home->Ranked.Pop();
		Last.Wins = 0;
		for (const TObjectPtr<USD2TitleData>& T : Titles->EntryOfOthers)
		{
			FSD2RankingTable* Table = T ? Find(T->Number) : nullptr;
			if (Table && Table->Ranked.Num() < Titles->Places)
			{
				Table->Ranked.Add(Last);
				break;
			}
		}
	}
	Home->Ranked.Insert(FSD2RankedMan(Home->Ranked[0]), 0);
}

void FSD2Rankings::AfterChampionsMatch(int32 AtStake, const FStanding& Winner, const FStandings& Losers)
{
	for (const FStanding& Loser : Losers)
	{
		if (SD2::HasOriginalFaults())
		{
			LoseTitles(Loser);                              // (only of the first one)
			break;
		}
		if ((Loser.Titles & AtStake) != 0)
		{
			LoseTitles(Loser);
		}
	}
	const int32 Won = AtStake & ~Winner.Titles;
	const bool bHasHome = (Winner.Place == 0 && Winner.Title != 0) || SD2::HasOriginalFaults();
	if (Won != 0 && !bHasHome)
	{
		// he was no champion yet: he leaves his ranking for that of his title
		if (FSD2RankingTable* Left = Find(Winner.Title))
		{
			Left->Ranked.RemoveAll([&Winner](const FSD2RankedMan& M) { return M.Man == Winner.Man; });
		}
	}
	for (FSD2RankingTable& T : Tables)
	{
		if (!Has(AtStake, T.Title))
		{
			continue;
		}
		if (Has(Winner.Titles, T.Title))
		{
			HistoryOf(T.Title).Defended();
			continue;
		}
		if (bHasHome)
		{
			const FSD2RankingTable* His = Find(Winner.Title);   // (he is the champion there)
			if (T.Ranked.Num() > 0 && His && His->Ranked.Num() > 0)
			{
				const FSD2RankedMan Champion = His->Ranked[0];
				T.Ranked[0] = Champion;
				T.Ranked[0].bGuest = true;
			}
		}
		else if (T.Ranked.Num() > 0)
		{
			T.Ranked[0] = FSD2RankedMan();
			T.Ranked[0].Man = Winner.Man;
			T.Ranked[0].bGuest = Won != 0 && FMath::CountTrailingZeros(uint32(Won)) + 1 != T.Title;     // (of several titles the first one is his home)
		}
		HistoryOf(T.Title).NewChampion(Winner.Man);
	}
}
