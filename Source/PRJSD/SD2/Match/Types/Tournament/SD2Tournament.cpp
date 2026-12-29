// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Match/Types/Tournament/SD2Tournament.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Core/SD2Rng.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/Data/SD2RosterData.h"
#include "SD2/Data/SD2TitleData.h"
#include "SD2/Data/SD2TournamentData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Match/SD2MatchSetup.h"
#include "SD2/Match/SD2Rankings.h"
#include "SD2/Match/Types/Tournament/SD2TournamentFeature.h"

const USD2TournamentFeature* FSD2Tournament::GetFeature() const
{
	return Type ? Type->FindFeature<USD2TournamentFeature>() : nullptr;
}

const USD2TournamentData* FSD2Tournament::GetData() const
{
	const USD2TournamentFeature* Feature = GetFeature();
	return Feature ? Feature->Tournament.Get() : nullptr;
}

void FSD2Tournament::Draw(const USD2MatchTypeData& InType, TConstArrayView<FSD2MatchEntrant> Players, FSD2Rng& Rng, const FSD2Rankings& Rankings)
{
	const USD2RosterData* Roster = USD2GameData::GetRoster();
	Draw(InType, Players, Rng, [Roster, &Rankings](const USD2WrestlerData& W) { return Roster->CanBePicked(&W) && Rankings.IsRanked(W.Number); });
}

void FSD2Tournament::Draw(const USD2MatchTypeData& InType, TConstArrayView<FSD2MatchEntrant> Players, FSD2Rng& Rng,
	TFunctionRef<bool(const USD2WrestlerData&)> MayTakePart)
{
	Reset();
	Type = &InType;
	const USD2TournamentFeature* Feature = GetFeature();
	const USD2TournamentData* Data = GetData();
	const USD2RosterData* Roster = USD2GameData::GetRoster();
	const int32 NumNumbers = Roster ? Roster->GetNumNumbers() : 0;
	if (!Data || NumNumbers == 0 || Feature->Matches.IsEmpty())
	{
		UE_LOG(LogTemp, Error, TEXT("SD2: %s can't be drawn, it has no tree or no matches"), *InType.GetName());
		Reset();
		return;
	}
	int32 Place = Rng.Next();
	// every number a wrestler can have; without a man where nobody has it, he may not take part or is a player's
	TArray<const USD2WrestlerData*> Free;
	for (int32 n = 0; n < NumNumbers; ++n)
	{
		const USD2WrestlerData* W = Roster->FindByNumber(Roster->GetNumber(n));
		const bool bPlayers = Players.ContainsByPredicate([W](const FSD2MatchEntrant& P) { return P.PadSlot >= 0 && P.Wrestler.Get() == W; });
		Free.Add(W && !bPlayers && MayTakePart(*W) ? W : nullptr);
	}
	auto PickOne = [&]() -> const USD2WrestlerData*
	{
		for (int32 Try = 0; Try < NumNumbers; ++Try)
		{
			int32 n = Rng.Next();
			while (n >= NumNumbers)
			{
				n = Rng.Next();
			}
			if (Free[n])
			{
				const USD2WrestlerData* W = Free[n];
				Free[n] = nullptr;
				return W;
			}
		}
		return Roster->FindByNumber(Roster->GetNumber(0));           // (after that many tries SD2 takes the first one, again if need be)
	};
	const int32 NumMen = Data->NumMen();
	for (int32 k = 0; k < NumMen; ++k)
	{
		Place = (Place * 13 + 17) & (NumMen - 1);                    // (comes by every place once)
		FSD2TournamentMan& M = Men.AddDefaulted_GetRef();
		if (Players.IsValidIndex(Place) && Players[Place].PadSlot >= 0 && Players[Place].IsFilled())
		{
			M.Wrestler = Players[Place].Wrestler.LoadSynchronous();
			M.Pad = Players[Place].PadSlot;
		}
		else
		{
			M.Wrestler = PickOne();
		}
	}
	for (int32 k = 0; k < NumMen; ++k)
	{
		// (one more than there are matches is drawn)
		const int32 Kind = Feature->Matches.Num() > 1 ? Rng.Next() % Feature->Matches.Num() : 0;
		if (k < NumMen - 1)
		{
			Kinds.Add(Feature->Matches[Kind]);
		}
	}
}

FIntPoint FSD2Tournament::GetPair() const
{
	const int32 Match = Winners.Num(), FirstRound = Men.Num() / 2;
	if (IsOver())
	{
		return FIntPoint(-1, -1);
	}
	const int32 Upper = 2 * (Match < FirstRound ? Match : Match - FirstRound);
	return Match < FirstRound ? FIntPoint(Upper, Upper + 1) : FIntPoint(Winners[Upper], Winners[Upper + 1]);
}

int32 FSD2Tournament::GetWins(int32 Man) const
{
	int32 n = 0;
	for (const int32 W : Winners)
	{
		n += W == Man ? 1 : 0;
	}
	return n;
}

bool FSD2Tournament::IsPlayersMatch() const
{
	const FIntPoint Pair = GetPair();
	return Men.IsValidIndex(Pair.X) && Men.IsValidIndex(Pair.Y) && (Men[Pair.X].Pad >= 0 || Men[Pair.Y].Pad >= 0);
}

TArray<FSD2MatchEntrant> FSD2Tournament::MakeEntrants() const
{
	TArray<FSD2MatchEntrant> Out;
	const FIntPoint Pair = GetPair();
	if (!Men.IsValidIndex(Pair.X) || !Men.IsValidIndex(Pair.Y))
	{
		return Out;
	}
	// as many places as such a match has, only the first two are taken
	const USD2LineUpData* LineUp = Kinds[Winners.Num()]->LineUp;
	const FSD2LineUp* Line = LineUp && LineUp->Lines.Num() > 0 ? &LineUp->Lines[0] : nullptr;
	Out.SetNum(FMath::Max(2, Line ? Line->Seats.Num() : 0));
	for (int32 i = 0; i < Out.Num(); ++i)
	{
		FSD2MatchEntrant& E = Out[i];
		E.StartStock = Type->StartSpecials;
		E.MaxStock = Type->MaxSpecials;
		E.Team = i < 2 ? i : Line->Seats[i].Team;
		if (i < 2)
		{
			const FSD2TournamentMan& M = Men[i == 0 ? Pair.X : Pair.Y];
			E.Wrestler = const_cast<USD2WrestlerData*>(M.Wrestler.Get());
			E.PadSlot = M.Pad;
		}
	}
	return Out;
}

FSD2MatchRuleSetup FSD2Tournament::MakeRules() const
{
	const USD2MatchTypeData* Kind = Kinds.IsValidIndex(Winners.Num()) ? Kinds[Winners.Num()].Get() : nullptr;
	FSD2MatchRuleSetup R = FSD2MatchRuleSetup::For(Kind);
	R.AskForAWinner();
	return R;
}

int32 FSD2Tournament::GetPoints(int32 Man, const FSD2Rankings& Rankings, FSD2Rng& Rng) const
{
	const USD2TournamentData* Data = GetData();
	const USD2WrestlerData* W = Men.IsValidIndex(Man) ? Men[Man].Wrestler.Get() : nullptr;
	if (!Data || !W)
	{
		return 0;
	}
	const FSD2SkippedMatchRules& S = Data->Skipped;
	const FSD2WrestlerWorth* Own = S.Wrestlers.FindByPredicate([W](const FSD2WrestlerWorth& X) { return X.Wrestler.Get() == W; });
	const bool bOriginal = SD2::HasOriginalFaults();                       // R5
	int32 Points = !Own ? S.OtherWrestlers : bOriginal ? Own->OriginalPoints : Own->Points;
	for (const FSD2TitleWorth& T : S.Titles)
	{
		Points += T.Title && Rankings.Champion(T.Title->Number) == W->Number ? T.Points : 0;
	}
	int32 Title = 0;
	const int32 Rank = Rankings.FirstRank(W->Number, Title);
	Points += Rank >= FSD2Rankings::NotRanked ? 0 : bOriginal ? S.OriginalRanked + Rank : FMath::Max(S.Ranked - Rank, 0);
	return Points + Rng.Next() % FMath::Max(1, S.Luck);
}

int32 FSD2Tournament::DecideByPoints(const FSD2Rankings& Rankings, FSD2Rng& Rng) const
{
	const FIntPoint Pair = GetPair();
	const int32 Upper = GetPoints(Pair.X, Rankings, Rng);
	const int32 Lower = GetPoints(Pair.Y, Rankings, Rng);
	return Upper < Lower ? 1 : 0;
}

FIntPoint FSD2Tournament::Book(int32 WinnersPlace, int32 LosersPlace)
{
	const FIntPoint Pair = GetPair();
	bStarted = false;
	const bool bKnown = WinnersPlace == 0 || WinnersPlace == 1;
	if (Pair.X < 0 || (!bKnown && LosersPlace != 0 && LosersPlace != 1))
	{
		return FIntPoint(-1, -1);
	}
	// (whoever did it for him: the winner is the one of the two who has not lost)
	const bool bLower = bKnown ? WinnersPlace == 1 : LosersPlace == 0;
	const FIntPoint News = bLower ? FIntPoint(Pair.Y, Pair.X) : Pair;
	Winners.Add(News.X);
	Men[News.Y].bOut = true;
	return News;
}

FString FSD2Tournament::Describe() const
{
	if (!IsRunning())
	{
		return TEXT("no tournament");
	}
	const FIntPoint Pair = GetPair();
	return FString::Printf(TEXT("%s: %s | %d of %d matches (%s) | next %d-%d %s"), *GetNameSafe(Type),
		*FString::JoinBy(Men, TEXT(", "), [](const FSD2TournamentMan& M)
		{
			return FString::Printf(TEXT("%s%s%s"), M.Wrestler ? *M.Wrestler->DisplayName : TEXT("-"), M.Pad >= 0 ? *FString::Printf(TEXT(" (%dP)"), M.Pad + 1) : TEXT(""),
				M.bOut ? TEXT(" out") : TEXT(""));
		}),
		Winners.Num(), Men.Num() - 1, *FString::JoinBy(Winners, TEXT(" "), [](int32 W) { return FString::FromInt(W); }), Pair.X, Pair.Y,
		Kinds.IsValidIndex(Winners.Num()) ? *GetNameSafe(Kinds[Winners.Num()]) : TEXT("over"));
}
