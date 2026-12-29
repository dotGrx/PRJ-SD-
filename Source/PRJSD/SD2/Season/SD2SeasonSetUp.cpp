// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Season/SD2SeasonShow.h"
#include "SD2/Arena/SD2ArenaData.h"
#include "SD2/Core/SD2SceneGate.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/Data/SD2SeasonData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Match/SD2MatchSetup.h"
#include "SD2/Match/Types/RunIns/SD2RunInFeature.h"
#include "Algo/Transform.h"

void FSD2SeasonShow::SetUp(USD2MatchSetupSubsystem& Setup) const
{
	const bool bFight = Step == ESD2ShowStep::Fight;
	Setup.Entrants = bFight ? MakeFighters() : MakeEntrants();
	Setup.Rules = bFight ? MakeFightRules() : MakeRules();
	Setup.Rumble.Reset();
	const USD2MatchTypeData* Type = Setup.Rules.Type;
	const FSD2CardMatch* Match = Rules.Card.Now();
	const FSD2SeasonMatchKind* Kind = Match && !bFight ? Rules.KindOf(*Match) : nullptr;
	if (Kind && Kind->Layout == ESD2CardLayout::Rumble)
	{
		// FUN_800c166c: the four at the places, then the others one after the other
		Setup.Rumble.Type = Type;
		Setup.Rumble.PlayersMen.SetNum(SD2::NumPads);
		TArray<int32> Order;
		Algo::Transform(Match->Men, Order, &FSD2CardMan::Man);
		Order.Append(Rules.Card.Rumble);
		for (const int32 Man : Order)
		{
			const USD2WrestlerData* W = Rules.Data.FindPerson(Man);
			Setup.Rumble.Order.Add(W);
			if (const int32 Pad = Rules.State.PlayerOf(Man); Setup.Rumble.PlayersMen.IsValidIndex(Pad))
			{
				Setup.Rumble.PlayersMen[Pad] = W;
			}
		}
	}
	const USD2RunInFeature* Friends = Type && !bFight ? Type->FindFeature<USD2RunInFeature>() : nullptr;
	if (Friends)
	{
		Friends->Invite(Setup.Entrants, [this](int32 i) { return Rules.Data.FindPerson(Rules.Card.Helpers[i]); });
	}
	Setup.Rules.bRunIns = false;                                           // (they have been drawn already)
}

void FSD2SeasonShow::Hold(const UObject& From, USD2MatchSetupSubsystem& Setup) const
{
	Setup.ForgetLastMatch();
	Setup.bReturnToFrontEnd = true;
	SetUp(Setup);
	UE_LOG(LogTemp, Log, TEXT("SD2 season: match %s with %s"), *Setup.Rules.Describe(),
		*FString::JoinBy(Setup.Entrants, TEXT(", "), [](const FSD2MatchEntrant& E) { return FString::Printf(TEXT("%s pad %d role %d team %d stock %d/%d titles %d"),
			*E.Wrestler.GetAssetName(), E.PadSlot, int32(E.Role), E.Team, E.StartStock, E.MaxStock, E.TitleFlags); }));
	FSD2SceneGate::Leave(From, USD2GameData::Get()->MatchLevel.ToString());
}

FSD2MatchOutcome FSD2SeasonShow::TakeOutcome(USD2MatchSetupSubsystem& Setup) const
{
	FSD2MatchOutcome How = Setup.Outcome;
	Setup.ForgetLastMatch();
	Setup.bReturnToFrontEnd = false;
	// (a match nobody has won leaves these two as they were, 0x800963b0 and b1)
	const USD2WrestlerData* Best = Setup.Rumble.IsFor(Setup.Rules.Type) ? How.WinningMan.LoadSynchronous() : nullptr;
	How.Winner = Best ? Best->Number : How.Winner >= 0 ? How.Winner : Rules.Card.WinnersPlace;
	How.Loser = How.Loser >= 0 ? How.Loser : Rules.Card.LosersPlace;
	Setup.Rumble.Reset();
	UE_LOG(LogTemp, Log, TEXT("SD2 season: it is over: %s, winner %d, loser %d"), *UEnum::GetValueAsString(How.Result), How.Winner, How.Loser);
	return How;
}

TArray<FSD2MatchEntrant> FSD2SeasonShow::MakeEntrants() const
{
	TArray<FSD2MatchEntrant> Out;
	const FSD2CardMatch* Match = Rules.Card.Now();
	const FSD2SeasonMatchKind* Kind = Match ? Rules.KindOf(*Match) : nullptr;
	if (!Kind)
	{
		return Out;
	}
	Out.SetNum(FSD2CardMatch::NumPlaces);
	for (int32 p = 0; p < Out.Num(); ++p)
	{
		const FSD2CardMan& M = Match->Men[p];
		FSD2MatchEntrant& E = Out[p];
		E.Team = M.Side;
		E.Role = M.Role;
		E.StartStock = M.StartStock;
		E.MaxStock = M.MaxStock;
		if (M.IsSomebody())
		{
			E.Wrestler = const_cast<USD2WrestlerData*>(Rules.Data.FindPerson(M.Man));
			E.PadSlot = M.Player;
			E.TitleFlags = M.Titles;
			E.Hurt = M.Hurt;
		}
	}
	return Out;
}

FSD2MatchRuleSetup FSD2SeasonShow::MakeRules() const
{
	const FSD2CardMatch* Match = Rules.Card.Now();
	const FSD2SeasonMatchKind* Kind = Match ? Rules.KindOf(*Match) : nullptr;
	FSD2MatchRuleSetup R = FSD2MatchRuleSetup::For(Kind ? Kind->Match.LoadSynchronous() : nullptr);
	if (Kind && Kind->Name == Rules.Data.TournamentMatch)
	{
		R.AskForAWinner();
	}
	PutShow(R);
	R.TitleMask = Match ? Match->GetTitles() : 0;
	return R;
}

void FSD2SeasonShow::PutShow(FSD2MatchRuleSetup& R) const
{
	const FSD2ShowKind* Kept = Rules.GetShow();
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	R.Arena = Arena != INDEX_NONE ? Arena : Catalog ? Catalog->Arenas.Num() : 0;      // (behind the last one: RANDOM)
	R.HomeArena = Kept ? Kept->Arena : R.HomeArena;
	R.Mat = Kept ? Kept->Mat : R.Mat;
	R.MusicTrack = Rules.Card.Music > 0 ? Rules.Card.Music : R.MusicTrack;
}

const USD2MatchTypeData* FSD2SeasonShow::GetFight() const
{
	const FSD2StagingRow* Staging = Rules.GetStaging();
	return !Staging || Staging->Fight == ESD2SceneFight::None ? nullptr
		: Staging->Fight == ESD2SceneFight::InTheRing ? Rules.Data.RingFight.LoadSynchronous() : Rules.Data.SpotFight.LoadSynchronous();
}

int32 FSD2SeasonShow::GetFightTitles() const
{
	const FSD2StagingRow* Staging = Rules.GetStaging();
	const int32 Title = Staging && Staging->Fight == ESD2SceneFight::InTheRing ? FSD2SeasonRules::NumberOf(Rules.Data.RingFightTitle) : 0;
	return Title > 0 ? 1 << (Title - 1) : 0;
}

TArray<FSD2MatchEntrant> FSD2SeasonShow::MakeFighters() const
{
	TArray<FSD2MatchEntrant> Out;
	const USD2MatchTypeData* Type = GetFight();
	for (int32 i = 0; Type && i < 2; ++i)
	{
		const int32 Man = Rules.Scene.People[i];                           // (dressed as in the scene. He is a player's only as himself)
		FSD2MatchEntrant& E = Out.AddDefaulted_GetRef();
		E.Wrestler = const_cast<USD2WrestlerData*>(Rules.Data.FindPerson(Man));
		E.PadSlot = Rules.State.PlayerOf(Man);
		E.Team = i;
		E.StartStock = Type->StartSpecials;
		E.MaxStock = Type->MaxSpecials;
		E.TitleFlags = i == 0 ? GetFightTitles() : 0;
	}
	return Out;
}

FSD2MatchRuleSetup FSD2SeasonShow::MakeFightRules() const
{
	// it begins right behind the scene, with nothing chosen: its rules are its own, the rest is as for the match that was set up before the scene
	FSD2MatchRuleSetup R = FSD2MatchRuleSetup::For(GetFight());
	PutShow(R);
	R.bEntrances = false;
	R.TitleMask = GetFightTitles();
	return R;
}
