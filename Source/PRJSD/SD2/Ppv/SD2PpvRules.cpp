// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Ppv/SD2PpvRules.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Core/SD2Rng.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/Data/SD2PpvData.h"
#include "SD2/Data/SD2SeasonData.h"
#include "SD2/Data/SD2TitleData.h"
#include "SD2/Match/SD2MatchSetup.h"
#include "SD2/Season/SD2SeasonRules.h"

FSD2CardMatch FSD2PpvMatchRecord::Get(const USD2SeasonData& Season) const
{
	FSD2CardMatch Out = Match;
	Out.Kind = Season.FindMatch(Kind);
	return Out;
}

int32 FSD2PpvState::GetAverage() const
{
	int32 Sum = 0;
	for (const int32 Rating : Ratings)
	{
		Sum += Rating;
	}
	return Sum / FSD2SeasonCard::NumMatches;
}

void FSD2PpvRecords::Begin(const USD2PpvData& Data, const USD2SeasonData& Season)
{
	Shows.Reset();
	Matches.Reset();
	for (int32 i = 0; i < Data.Kept; ++i)
	{
		Shows.Add({ Data.Name, Data.FirstRating });
	}
	for (const FSD2PpvFirstMatch& M : Data.FirstMatches)
	{
		FSD2PpvMatchRecord& R = Matches.AddDefaulted_GetRef();
		R.Show = Data.Name;
		R.Rating = M.Rating;
		R.Number = M.Number;
		R.Kind = M.Kind;
		R.Match.Kind = Season.FindMatch(M.Kind);
		R.Match.Title = FSD2SeasonRules::NumberOf(M.Title);
		R.Match.Men[0].Man = FSD2SeasonRules::NumberOf(M.Winner);
		R.Match.Men[0].Result = ESD2CardResult::Won;
		R.Match.Men[1].Man = FSD2SeasonRules::NumberOf(M.Loser);
		R.Match.Men[1].Result = ESD2CardResult::Lost;
		R.Match.Men[1].Side = 1;
	}
}

void FSD2PpvRecords::Enter(const FSD2PpvState& Ppv, const FSD2SeasonCard& Card, const USD2PpvData& Data, const USD2SeasonData& Season)
{
	// before the first one that is worse; whoever comes last is forgotten. One that is worse than all of them is not among them (SD2 stops there: P16)
	auto Put = [&Data](auto& List, auto&& Record)
	{
		const int32 Place = List.IndexOfByPredicate([&Record](const auto& R) { return R.Rating < Record.Rating; });
		if (Place != INDEX_NONE)
		{
			List.Insert(MoveTemp(Record), Place);
			List.SetNum(FMath::Min(List.Num(), Data.Kept));
		}
	};
	Put(Shows, FSD2PpvShowRecord{ Ppv.Name, Ppv.GetAverage() });
	for (int32 i = 0; i < FSD2SeasonCard::NumMatches; ++i)
	{
		const FSD2CardMatch& Match = Card.Matches[i];
		FSD2PpvMatchRecord R;
		R.Show = Ppv.Name;
		R.Rating = Ppv.Ratings[i];
		R.Number = i;
		R.Kind = Season.Matches.IsValidIndex(Match.Kind) ? Season.Matches[Match.Kind].Name : NAME_None;
		R.Match = Match;
		Put(Matches, MoveTemp(R));
	}
}

TArray<int32> FSD2PpvRecords::GetMatchesAmong(const FSD2PpvState& Ppv) const
{
	// (rating, which of its matches it is)
	TArray<FIntPoint> Best;
	for (const FSD2PpvMatchRecord& R : Matches)
	{
		Best.Add(FIntPoint(R.Rating, INDEX_NONE));
	}
	for (int32 i = 0; i < FSD2SeasonCard::NumMatches; ++i)
	{
		const int32 Place = Best.IndexOfByPredicate([&Ppv, i](const FIntPoint& B) { return B.X < Ppv.Ratings[i]; });
		if (Place != INDEX_NONE)
		{
			Best.Insert(FIntPoint(Ppv.Ratings[i], i), Place);
			Best.Pop();
		}
	}
	TArray<int32> Out;
	for (const FIntPoint& B : Best)
	{
		if (B.Y != INDEX_NONE)
		{
			Out.Add(B.Y);
		}
	}
	return Out;
}

void SD2Ppv::BeginState(FSD2SeasonState& State, const FSD2SeasonState& Season, FSD2SeasonRules& Rules, const USD2PpvData& Data)
{
	State = FSD2SeasonState();
	State.Show = Data.Show;
	State.Year = Season.Year;
	for (int32 i = 0; i < Rules.Created.Num(); ++i)
	{
		if (Rules.Created[i].bExists)
		{
			State.Created.Add(i);
		}
	}
	State.KingOfTheRing = Season.KingOfTheRing;
	State.RumbleWinner = Season.RumbleWinner;
	State.Pool = Season.Pool;
	if (State.Pool.IsEmpty())
	{
		Rules.MakePool();
	}
}

/** the worth of the first step that is high enough; of the last one if none is */
static int32 WorthOf(const TArray<FSD2PpvStep>& Steps, int32 Number)
{
	const FSD2PpvStep* Step = Steps.FindByPredicate([Number](const FSD2PpvStep& S) { return Number <= S.UpTo; });
	return Step ? Step->Worth : Steps.IsEmpty() ? 0 : Steps.Last().Worth;
}

static int32 Draw(const FSD2PpvLuck& Luck, FSD2Rng& Rng)
{
	return Luck.Least + Rng.Next() % FMath::Max(1, Luck.Below - Luck.Least);
}

/** 0x800c5b9c: what a man has done in the match */
static int32 RateDeeds(const FSD2PpvAction& Action, const FSD2MatchDeeds& Deeds, int32 Minutes)
{
	const FSD2PpvLength* Length = Action.Lengths.FindByPredicate([Minutes](const FSD2PpvLength& L) { return Minutes <= L.UpTo; });
	const int32 Won = SD2::HasOriginalFaults() ? Deeds.BeatenWithASpecial : Deeds.WonWithASpecial;      // P15
	return (Length || !Action.Lengths.IsEmpty() ? WorthOf(Length ? Length->Hits : Action.Lengths.Last().Hits, Deeds.HitsTaken) : 0)
		+ WorthOf(Action.Things, Deeds.ThingsPickedUp) + Deeds.PinsLetGo * Action.PinLetGo
		+ FMath::Min(Deeds.SpecialsUsed, Action.MostSpecials) * Action.Special + Won * Action.WonWithASpecial;
}

int32 SD2Ppv::Rate(const USD2PpvData& Data, const USD2SeasonData& Season, const FSD2CardMatch& Match, const FSD2MatchOutcome* Held, FSD2Rng& Rng)
{
	const FSD2SeasonMatchKind* Kind = Season.Matches.IsValidIndex(Match.Kind) ? &Season.Matches[Match.Kind] : nullptr;
	const int32 Class = Kind ? Data.Classes.IndexOfByPredicate([Kind](const FSD2PpvMatchClass& C) { return C.Matches.Contains(Kind->Match); }) : INDEX_NONE;
	int32 Rating = 0, Stars = 0;
	for (int32 p = 0; p < FSD2CardMatch::NumPlaces; ++p)
	{
		const int32 Man = Match.Men[p].Man;
		if (!Match.Men[p].IsSomebody() || Man == FSD2SeasonRules::EmptyPlace)
		{
			continue;
		}
		const FSD2PpvMan* Known = Data.Men.FindByPredicate([Man](const FSD2PpvMan& M) { return FSD2SeasonRules::NumberOf(M.Wrestler) == Man; });
		const FSD2PpvMan& He = Known ? *Known : Data.Others;
		Rating += He.Draws.IsValidIndex(Class) ? He.Draws[Class] : 0;
		Rating += Held && Held->Deeds.IsValidIndex(p) ? FMath::Max(0, RateDeeds(Data.Action, Held->Deeds[p], Held->Minutes)) : 0;
		Stars += He.Stars;
	}
	const FSD2PpvLuck* Luck = Data.Luck.FindByPredicate([Stars, &Data](const FSD2PpvLuck& L) { return &L == &Data.Luck.Last() || Stars < (&L + 1)->Stars; });
	Rating += Luck ? Draw(*Luck, Rng) : 0;
	int32 NumTitles = 0;
	for (const FSD2PpvTitle& T : Data.Titles)
	{
		const int32 Number = FSD2SeasonRules::NumberOf(T.Title);
		if (Number > 0 && Match.GetTitles() >> (Number - 1) & 1)
		{
			Rating += NumTitles++ == 0 ? T.Worth : Data.OtherTitle;
		}
	}
	Rating += Held ? 0 : Draw(Data.Skipped, Rng);
	return FMath::Min(Rating, Data.BestRating);
}
