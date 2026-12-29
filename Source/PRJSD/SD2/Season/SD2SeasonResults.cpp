// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Season/SD2SeasonRules.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/Data/SD2SoundData.h"
#include "SD2/Match/SD2Rankings.h"
#include "SD2/Match/Types/RunIns/SD2RunInFeature.h"

namespace
{
	/** SD2 adds and compares these in a byte */
	int32 InByte(int32 X)
	{
		return X & 0xFF;
	}
}

void FSD2SeasonRules::Load(int32 Match)
{
	if (Match < 0 || Match >= FSD2SeasonCard::NumMatches)
	{
		return;
	}
	const FSD2CardMatch& M = Card.Matches[Match];
	Card.Winner = Card.Loser = Nobody;
	int32 AlsoLost = Nobody;
	for (const FSD2CardMan& X : M.Men)
	{
		switch (X.Result)
		{
		case ESD2CardResult::Won:		Card.Winner = At(X.Man);	break;
		case ESD2CardResult::Lost:		Card.Loser = At(X.Man);		break;
		case ESD2CardResult::AlsoLost:	AlsoLost = At(X.Man);		break;
		default:						break;
		}
	}
	if (Card.Loser == Nobody)
	{
		Card.Loser = AlsoLost != Nobody ? AlsoLost : At(M.Men[Card.LosersPlace % FSD2CardMatch::NumPlaces].Man);
	}
}

int32 FSD2SeasonRules::WonOrLost(int32 Man) const
{
	for (const FSD2CardMatch& Match : Card.Matches)
	{
		for (const FSD2CardMan& M : Match.Men)
		{
			if (At(M.Man) == At(Man) && M.Result != ESD2CardResult::None && M.Result != ESD2CardResult::Draw)
			{
				return M.Result == ESD2CardResult::Won ? 1 : -1;
			}
		}
	}
	return 0;
}

void FSD2SeasonRules::SwapWinner(int32 Apart)
{
	if (FSD2CardMatch* Match = Card.Now())
	{
		int32 Won = INDEX_NONE, Lost = INDEX_NONE;
		for (int32 p = 0; p < FSD2CardMatch::NumPlaces; ++p)
		{
			Won = Match->Men[p].Result == ESD2CardResult::Won ? p : Won;
			Lost = Match->Men[p].Result == ESD2CardResult::Lost ? p : Lost;
		}
		if (Won != INDEX_NONE)
		{
			Lost = Lost != INDEX_NONE ? Lost : ~Won & Apart;
			Swap(Match->Men[Won].Result, Match->Men[Lost].Result);
		}
	}
	Swap(Card.WinnersPlace, Card.LosersPlace);
	Load(Card.Match);
}

void FSD2SeasonRules::SetUp()
{
	Card.Music = RandomTracks > 0 ? Rng.Next() % RandomTracks + 1 : 0;
}

// ---------------------------------------------------------------------------------------------- nobody wants to see it

int32 FSD2SeasonRules::StrengthOf(int32 Man)
{
	int32 Worth = 0;
	for (int32 Title = 1; Title < Data.Strength.Titles.Num(); ++Title)
	{
		Worth += Rankings.RankOf(Title, Man) == 0 ? Data.Strength.Titles[Title] : 0;
	}
	int32 Title = 0;
	const int32 First = Rankings.FirstRank(Man, Title);
	if (!SD2::HasOriginalFaults())                                         // R6
	{
		const int32 Place = State.Pool.IndexOfByPredicate([Man](const FSD2SeasonStanding& S) { return S.Man == Man; });
		return Data.Strength.Everybody - (Place != INDEX_NONE ? Place : State.Pool.Num()) + Worth + FSD2Rankings::NotRanked - First + Rng.Next() % Data.Strength.Luck;
	}
	const int32 InPool = State.Pool.IsValidIndex(Man) ? State.Pool[Man].Man : 0;
	// (somebody who is ranked is some 240 points stronger than one who is not: that comes from the byte as well)
	return InByte(Data.Strength.Everybody - InPool) + InByte(Worth) + InByte(First - FSD2Rankings::NotRanked) + Rng.Next() % Data.Strength.Luck;
}

int32 FSD2SeasonRules::Stronger(int32 PlaceA, int32 PlaceB)
{
	const int32 A = StrengthOf(Card.Now()->Men[PlaceA].Man);
	const int32 B = StrengthOf(Card.Now()->Men[PlaceB].Man);
	return B > A ? PlaceB : PlaceA;
}

int32 FSD2SeasonRules::Weaker(int32 PlaceA, int32 PlaceB)
{
	const int32 A = StrengthOf(Card.Now()->Men[PlaceA].Man);
	const int32 B = StrengthOf(Card.Now()->Men[PlaceB].Man);
	return B < A ? PlaceB : PlaceA;
}

int32 FSD2SeasonRules::OneAgainst(int32 Alone, TConstArrayView<int32> Others)
{
	const int32 One = StrengthOf(Card.Now()->Men[Alone].Man);
	int32 All = 0;
	for (int32 i = 0; i < Others.Num(); ++i)
	{
		const int32 Strength = StrengthOf(Card.Now()->Men[Others[i]].Man);
		// two count half each; of three the first one counts in full
		All += Others.Num() == 2 || i == 0 ? Strength : Strength >> 1;
	}
	All = Others.Num() == 2 ? (All >> 1) + Data.Strength.AgainstTwo : All + Data.Strength.AgainstThree;
	if (InByte(One) >= InByte(All))
	{
		return Alone;
	}
	int32 Best = Others[0];
	for (int32 i = 1; i < Others.Num(); ++i)
	{
		Best = Stronger(Best, Others[i]);
	}
	return Best;
}

void FSD2SeasonRules::Decide()
{
	FSD2CardMatch* Match = Card.Now();
	const FSD2SeasonMatchKind* Kind = Match ? KindOf(*Match) : nullptr;
	if (!Kind)
	{
		return;
	}
	auto WeakestOf = [this](TConstArrayView<int32> Places)
	{
		int32 Last = Places[0];
		for (int32 i = 1; i < Places.Num(); ++i)
		{
			Last = Weaker(Last, Places[i]);
		}
		return Last;
	};
	auto WeakestBut = [this, &WeakestOf](int32 Winner, int32 Num)
	{
		TArray<int32, TInlineAllocator<4>> Others;
		for (int32 p = 0; p < Num; ++p)
		{
			if (p != Winner)
			{
				Others.Add(p);
			}
		}
		return WeakestOf(Others);
	};
	auto BestOfFour = [this]
	{
		const int32 A = Stronger(0, 1);
		const int32 B = Stronger(2, 3);
		return Stronger(A, B);
	};
	// the people of the stories (mystery opponents, for example) are not beaten
	int32 OfStory = INDEX_NONE;
	int32 OfStoryAlone = INDEX_NONE;
	for (int32 p = FSD2CardMatch::NumPlaces - 1; p >= 0; --p)
	{
		const FSD2CardMan& M = Match->Men[p];
		if (M.IsSomebody() && M.Man != EmptyPlace && IndexOf(M.Man) == INDEX_NONE)
		{
			OfStory = p;
			OfStoryAlone = p < 2 && OfStoryAlone == INDEX_NONE ? p : OfStoryAlone;
		}
	}

	int32 Winner = 0, Loser = 0;
	switch (Kind->Layout)
	{
	case ESD2CardLayout::WithManagers:
	{
		const int32 One = StrengthOf(Match->Men[0].Man);
		const int32 Other = StrengthOf(Match->Men[2].Man);
		Winner = InByte(One) < InByte(Other) ? 2 : 0;
		Loser = 2 - Winner;
		break;
	}
	case ESD2CardLayout::TwoTeams:
		if (OfStory != INDEX_NONE)
		{
			Winner = (Rng.Next() & 1) + (OfStory == 0 ? 0 : 2);
		}
		else
		{
			int32 S[FSD2CardMatch::NumPlaces];
			for (int32 p = 0; p < FSD2CardMatch::NumPlaces; ++p)
			{
				S[p] = StrengthOf(Match->Men[p].Man);
			}
			const bool bSecond = InByte((S[0] + S[1]) >> 1) < InByte((S[2] + S[3]) >> 1);
			Winner = bSecond ? Stronger(2, 3) : Stronger(0, 1);
		}
		Loser = Winner < 2 ? Weaker(2, 3) : Weaker(0, 1);
		break;
	case ESD2CardLayout::OneOnTwo:
	{
		const int32 Alone = Match->Men[0].Side == Match->Men[1].Side ? 2 : 0;
		const int32 Two[] = { Alone == 0 ? 2 : 0, Alone == 0 ? 3 : 1 };
		Winner = OneAgainst(Alone, Two);
		Loser = Winner == Alone ? WeakestOf(Two) : Alone;
		break;
	}
	case ESD2CardLayout::OneOnThree:
	{
		const int32 Alone = Match->Men[0].Side == Match->Men[1].Side ? 3 : 0;
		const int32 Three[] = { Alone == 0 ? 1 : 0, Alone == 0 ? 2 : 1, Alone == 0 ? 3 : 2 };
		Winner = OneAgainst(Alone, Three);
		Loser = Winner == Alone ? WeakestOf(Three) : Alone;
		break;
	}
	case ESD2CardLayout::ThreeMen:
		Winner = Stronger(0, 1);
		Winner = Stronger(Winner, 2);
		Loser = WeakestBut(Winner, 3);
		break;
	case ESD2CardLayout::FourMen:
		Winner = BestOfFour();
		Loser = WeakestBut(Winner, FSD2CardMatch::NumPlaces);
		break;
	case ESD2CardLayout::Rumble:
	{
		// the weakest of the four in the ring goes, the next one comes in. (SD2 leaves the first one of those outside)
		int32 Before[FSD2CardMatch::NumPlaces];
		for (int32 p = 0; p < FSD2CardMatch::NumPlaces; ++p)
		{
			Before[p] = Match->Men[p].Man;
		}
		for (int32 i = 1; i < Card.Rumble.Num(); ++i)
		{
			const int32 A = Weaker(0, 1);
			const int32 B = Weaker(2, 3);
			Match->Men[Weaker(A, B)].Man = Card.Rumble[i];
		}
		Winner = Match->Men[BestOfFour()].Man;
		for (int32 p = 0; p < FSD2CardMatch::NumPlaces; ++p)
		{
			Match->Men[p].Man = Before[p];
		}
		break;
	}
	default:
		Winner = OfStoryAlone != INDEX_NONE ? OfStoryAlone : Stronger(0, 1);
		Loser = Winner == 0 ? 1 : 0;
		break;
	}
	Card.Result = Match->Result = ESD2MatchResult::Pinfall;
	Card.WinnersPlace = Winner;
	Card.LosersPlace = Loser;
}

// ---------------------------------------------------------------------------------------------- it is over

void FSD2SeasonRules::PutResult()
{
	Card.bSceneShown = false;
	FSD2CardMatch* Match = Card.Now();
	const FSD2SeasonMatchKind* Kind = Match ? KindOf(*Match) : nullptr;
	if (!Kind)
	{
		return;
	}
	const bool bDraw = SD2::IsDraw(Card.Result);
	Match->Result = Card.Result;
	for (FSD2CardMan& M : Match->Men)
	{
		M.Result = bDraw ? ESD2CardResult::Draw : ESD2CardResult::None;
	}
	if (bDraw)
	{
		return;
	}
	if (Kind->Layout == ESD2CardLayout::Rumble)
	{
		Match->Men[0].Man = Card.WinnersPlace;
		Match->Men[0].Result = ESD2CardResult::Won;
		return;
	}
	const bool bMoreThanTwo = Kind->Layout == ESD2CardLayout::ThreeMen || Kind->Layout == ESD2CardLayout::FourMen;
	FSD2CardMan& Loser = Match->Men[Card.LosersPlace % FSD2CardMatch::NumPlaces];
	FSD2CardMan& Winner = Match->Men[Card.WinnersPlace % FSD2CardMatch::NumPlaces];
	Loser.Result = bMoreThanTwo ? ESD2CardResult::AlsoLost : ESD2CardResult::Lost;
	Winner.Result = ESD2CardResult::Won;
	if (Kind->Name == Data.TournamentMatch)
	{
		constexpr int32 FirstRound = 4;
		const int32 Next = FirstRound + Card.Match / 2;
		if (Next < FirstRound * 2 - 1)
		{
			FSD2CardMan& Place = Card.Matches[Next].Men[Card.Match % 2];
			Place.Man = Winner.Man;
			Place.Player = Winner.Player;
		}
	}
}

void FSD2SeasonRules::AfterMatch(int32 Match)
{
	Load(Match);
	const FSD2ShowKind* Show = GetShow();
	const USD2SeasonEventData* Event = GetEvent();
	if (!Show || Match < 0 || Match >= FSD2SeasonCard::NumMatches)
	{
		return;
	}
	const int32 Winner = Card.Winner == EmptyPlace ? Nobody : Card.Winner;
	constexpr int32 Final = 6;
	if (Show->Special == ESD2ShowSpecial::KingOfTheRing && Match == Final)
	{
		State.KingOfTheRing = Winner;
	}
	if (Show->Special == ESD2ShowSpecial::RoyalRumble && Match == FSD2SeasonCard::NumMatches - 1)
	{
		State.RumbleWinner = Winner;
	}
	for (int32 i = 0; Event && i < Event->Matches.Num(); ++i)
	{
		if (Event->Matches[i].Match == Match)
		{
			for (const FSD2SeasonCommand& C : Event->Matches[i].After)
			{
				Run(C);
			}
		}
	}
	const FSD2CardMatch& M = Card.Matches[Match];
	const FSD2SeasonMatchKind* Kind = KindOf(M);
	if (!Kind || !Kind->IsMatch())
	{
		return;
	}
	for (const FSD2CardMan& X : M.Men)
	{
		int32 Title = 0;
		const bool bWon = X.Result == ESD2CardResult::Won;
		if (bWon || X.Result == ESD2CardResult::Lost || X.Result == ESD2CardResult::AlsoLost)
		{
			// a title counts for more: for whoever defends it, and for a champion who loses
			const bool bChampion = M.Title != 0 && Rankings.FirstRank(X.Man, Title) == 0;
			MoveInPool(X.Man, bWon ? (bChampion ? 3 : M.Title != 0 ? 2 : 1) : bChampion ? -3 : -1);
		}
	}
}

void FSD2SeasonRules::AfterFight()
{
	if (Card.Result != ESD2MatchResult::Pinfall && Card.Result != ESD2MatchResult::KnockOut)
	{
		return;
	}
	const int32 Title = NumberOf(Data.RingFightTitle);
	FSD2RankedMatch Ranked;
	Ranked.Titles = Title > 0 ? 1 << (Title - 1) : 0;
	Ranked.Winner = Card.WinnersPlace;
	Ranked.Result = Card.Result;
	Ranked.bCounts = true;
	for (int32 p = 0; p < 2; ++p)
	{
		Ranked.Men.Add({ Scene.People[p], p, true, p == 0 ? Ranked.Titles : 0 });
	}
	Rankings.AfterMatch(Ranked);
}

void FSD2SeasonRules::AfterShow()
{
	int32 Winner = INDEX_NONE;
	for (const FSD2CardMatch& Match : Card.Matches)
	{
		const bool bOwnWinner = !SD2::HasOriginalFaults();                 // S9
		const FSD2SeasonMatchKind* Kind = KindOf(Match);
		Winner = bOwnWinner ? INDEX_NONE : Winner;
		FSD2RankedMatch Ranked;
		int32 NumMen = 0;
		for (int32 p = 0; p < FSD2CardMatch::NumPlaces; ++p)
		{
			const FSD2CardMan& M = Match.Men[p];
			if (bOwnWinner && Kind && Kind->Layout == ESD2CardLayout::TwoMen && p >= 2)
			{
				continue;                                                  // a story's guest: he has not wrestled
			}
			Ranked.Men.Add({ M.Man, M.Side, M.Role == ESD2MatchRole::Wrestler, M.Titles });
			NumMen += M.Man >= 0 && M.Role == ESD2MatchRole::Wrestler;
			// (a match nobody has won gets the place of the winner before)
			Winner = M.Result == ESD2CardResult::Won ? p : Winner;
		}
		if (Match.Men[0].Result != ESD2CardResult::Draw)
		{
			const USD2MatchTypeData* Type = Kind ? Kind->Match.LoadSynchronous() : nullptr;
			Ranked.Winner = Winner;
			Ranked.Titles = Match.GetTitles();
			Ranked.Result = Match.Result;
			// (FUN_800cee34: not one with more men than it should have: a story's guests in a match of the King of the Ring)
			Ranked.bCounts = Type && Type->bCountsForRankings && NumMen == Data.NumWrestlers(Kind->Layout);
			Rankings.AfterMatch(Ranked);
		}
	}
}

void FSD2SeasonRules::TakeOptions()
{
	const USD2SoundBank* Sounds = USD2GameData::GetSounds();
	RandomTracks = USD2GameData::GetOptions().MatchMusic > 0 || !Sounds ? 0 : Sounds->MatchMusic.Num();
	bRunIns = USD2GameData::GetOptions().bRunIns;
}

void FSD2SeasonRules::DrawHelpers()
{
	const FSD2CardMatch* Match = Card.Now();
	const FSD2SeasonMatchKind* Kind = Match ? KindOf(*Match) : nullptr;
	const USD2MatchTypeData* Type = Kind ? Kind->Match.LoadSynchronous() : nullptr;
	const ESD2RuleOption Option = Type ? Type->Options.RunIns : ESD2RuleOption::AlwaysOff;
	const USD2RunInFeature* Friends = Type ? Type->FindFeature<USD2RunInFeature>() : nullptr;
	const bool bCome = Friends && Friends->DoesAnybodyCome() && (Option == ESD2RuleOption::AlwaysOn || (Option == ESD2RuleOption::PlayersChoice && bRunIns));
	for (int32 i = 0; i < UE_ARRAY_COUNT(Card.Helpers); ++i)
	{
		TArray<int32> Busy;                                                // (SD2 can draw one who is in the match: then nobody comes)
		for (int32 p = 0; Match && p < UE_ARRAY_COUNT(Match->Men) && !SD2::HasOriginalFaults(); ++p)
		{
			Busy.Add(Match->Men[p].Man);
		}
		for (int32 k = 0; k < i && !SD2::HasOriginalFaults(); ++k)
		{
			Busy.Add(Card.Helpers[k]);
		}
		Card.Helpers[i] = bCome ? PickHelper(Match->Men[i].Man, Busy) : Nobody;
	}
}

int32 FSD2SeasonRules::DrawRoom()
{
	const FSD2SeasonRoom* Room = nullptr;
	for (int32 i = 0; i < Data.RoomTries && Data.Rooms.Num() > 0; ++i)
	{
		Room = &OneOf(Data.Rooms);
		if (Room->Arena >= 0)
		{
			return IsOpen(Room->Needs) ? Room->Arena : Room->Until;
		}
	}
	Rng.Next();                                                            // (one more that nobody looks at)
	return Data.Rooms.IsValidIndex(Data.SpareRoom) ? Data.Rooms[Data.SpareRoom].Arena : 0;
}
