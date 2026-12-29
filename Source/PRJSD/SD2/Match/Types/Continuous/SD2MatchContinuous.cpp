// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
//
// The match loop's continuous modes (rule CB): IRON MAN (BF + CB), the TIME LIMIT TITLE's falls (CA + CB) and SLOBBER
// KNOCKER (CB + CC) - FUN_800199CC's CB / CC branches, FUN_800180D8, LAB_8001A3A4, FUN_80019734 (the next opponent),
// FUN_800166C0's CC set-up. The bookkeeping itself is FSD2ContinuousMatch (SD2ContinuousMatch.h, unit-tested);
// RE/ironman_slobberknocker_findings.md.

#include "SD2/Match/SD2MatchGameMode.h"
#include "SD2/Match/Types/Continuous/SD2ContinuousFeatures.h"
#include "SD2/Wrestler/SD2Wrestler.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2RosterData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Match/SD2MatchSetup.h"

void ASD2MatchGameMode::PrepareContinuousMatch()
{
	Continuous = FSD2ContinuousMatch();
	Continuous.OnSound = [this](int32 Id, int32 Volume) { PlayMatchSound(Id, Volume); };
	Referee.Continuous = &Continuous;
	const USD2SlobberFeature* Slobber = FindFeature<USD2SlobberFeature>();
	if (!Slobber || !FindEntrant(0))
	{
		return;
	}
	// FUN_800166C0 under CC: the CPU difficulty (0x80080E5C), nobody sent yet, setup slot 1 = the template 0x80080A84 with its
	// character = FUN_800165BC(slot 0's)
	CpuDifficulty = Slobber->Difficulty;
	Entrants.SetNum(FSD2ContinuousMatch::OpponentSlot + 1);
	FSD2MatchEntrant& Foe = Entrants[FSD2ContinuousMatch::OpponentSlot];
	Foe = FSD2MatchEntrant();
	const USD2WrestlerData* First = DrawOpponent();
	Foe.Wrestler = const_cast<USD2WrestlerData*>(First);
	Foe.Team = FSD2ContinuousMatch::OpponentTeam;
	Foe.StartStock = Slobber->StartSpecials;
	Foe.MaxStock = Slobber->MaxSpecials;
	UE_LOG(LogTemp, Display, TEXT("SD2: slobber knocker: the first opponent is %s"), *GetNameSafe(First));
}

const USD2WrestlerData* ASD2MatchGameMode::DrawOpponent()
{
	// FUN_800166A0 -> FUN_800165BC(the player's character): out of everybody the select screen could show
	const USD2RosterData* Roster = USD2GameData::GetRoster();
	const USD2WrestlerData* Player = FindEntrant(0) ? FindEntrant(0)->Wrestler.LoadSynchronous() : nullptr;
	TArray<int32> Numbers;
	if (Roster)
	{
		for (const FSD2RosterEntry& E : Roster->Wrestlers)
		{
			if (E.Wrestler && !E.bHidden && E.Wrestler->IsPlayable())
			{
				Numbers.Add(E.Wrestler->Number);
			}
		}
	}
	const int32 Id = FSD2ContinuousMatch::PickOpponent(AiShared.Rng, Continuous.Sent, Player ? Player->Number : -1, Numbers);
	return Id >= 0 ? Roster->FindByNumber(Id) : Player;
}

void ASD2MatchGameMode::ScoreFall()
{
	const ESD2MatchResult R = Referee.Result;
	const int32 By = Referee.Winner;
	Continuous.ScoreFall(Referee, FightersBySlot(), Rules);
	UE_LOG(LogTemp, Display, TEXT("SD2: fall (result %d) for %d: falls %d %d %d %d, clock %d"), (int32)R, By, Continuous.Falls[0], Continuous.Falls[1],
		Continuous.Falls[2], Continuous.Falls[3], Referee.Clock);
}

void ASD2MatchGameMode::ReplaceOpponent()
{
	const USD2SlobberFeature* Slobber = FindFeature<USD2SlobberFeature>();
	const USD2WrestlerData* Next = Slobber ? DrawOpponent() : nullptr;
	if (Next)
	{
		BringIn(FSD2ContinuousMatch::OpponentSlot, Next, Slobber->Arrival, Slobber->StartSpecials, Slobber->MaxSpecials);
	}
}

FString ASD2MatchGameMode::GetContinuousState() const
{
	return FString::Printf(TEXT("falls %d %d %d %d msg %d kind %d loading %d phase %d result %d winner %d clock %d rules bf %d cb %d cc %d"),
		Continuous.Falls[0], Continuous.Falls[1], Continuous.Falls[2], Continuous.Falls[3], Continuous.Msg, (int32)Continuous.Kind,
		Continuous.Loading, Ending.IsMatchOn() ? 0 : Ending.IsWinnersScreen() ? 2 : 1, (int32)Referee.Result, Referee.Winner, Referee.Clock, Rules.bFallsScore ? 1 : 0,
		Rules.bContinuous ? 1 : 0, Rules.bSlobber ? 1 : 0);
}
