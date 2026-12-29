// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Match/Types/RunIns/SD2RunInFeature.h"
#include "SD2/Arena/SD2ArenaData.h"
#include "SD2/Arena/SD2Backstage.h"
#include "SD2/Core/SD2Math.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Core/SD2Rng.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2RosterData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Match/SD2MatchGameMode.h"
#include "SD2/Match/SD2MatchSetup.h"
#include "SD2/Teams/SD2Teams.h"
#include "SD2/Wrestler/SD2Wrestler.h"

// RE/interference_findings.md

int32 USD2RunInFeature::WeightOf(const USD2WrestlerData& Helper, const USD2WrestlerData& For, const USD2RosterData& Roster, const FSD2Teams& Teams) const
{
	// FUN_800B948C, one candidate
	using FMan = TSoftObjectPtr<USD2WrestlerData>;
	const FMan Him(const_cast<USD2WrestlerData*>(&Helper));
	const FSD2Relations& Own = For.Relations;
	const FSD2Relations& His = Helper.Relations;
	const bool bSamePerson = His.SamePersonAs.ContainsByPredicate([&Roster](const FMan& M) { return Roster.CanBePicked(M.LoadSynchronous()); });
	if (&Helper == &For || !Helper.IsPlayable() || !Roster.CanBePicked(&Helper) || His.RunsIn == ESD2RunsIn::Never || bSamePerson)
	{
		return 0;
	}
	int32 W = Teams.AreTogether(&For, &Helper) ? Weights.Team : 0;
	W += Own.bFriendOfAll || Own.Friends.Contains(Him) ? Weights.Friend : 0;
	W += Own.bEnemyOfAll || Own.Enemies.Contains(Him) ? Weights.Enemy : 0;
	W += His.RunsIn == ESD2RunsIn::Gladly ? Weights.Keen : His.RunsIn == ESD2RunsIn::Seldom ? Weights.Reluctant : 0;
	W += Teams.ManagerOf(&For) == &Helper ? Weights.Manager : 0;
	return FMath::Max(0, W);
}

bool USD2RunInFeature::DoesAnybodyCome() const
{
	return !bNobodyInTheOriginal || !SD2::HasOriginalFaults();
}

const USD2WrestlerData* USD2RunInFeature::DrawHelper(const USD2WrestlerData& For, const USD2RosterData& Roster, const FSD2Teams& Teams, TFunctionRef<int32(int32)> Rand,
	TConstArrayView<const USD2WrestlerData*> Busy) const
{
	// FUN_800B9268. The front end has a table of numbers from 0 to 255 for its draws; rand() is the library's, 15 bits
	TArray<int32> Chances, Helpers;
	for (int32 i = 0; i < Roster.Wrestlers.Num(); ++i)
	{
		const USD2WrestlerData* W = Roster.Wrestlers[i].Wrestler;
		Chances.Add(W && !Busy.Contains(W) ? WeightOf(*W, For, Roster, Teams) : 0);
		if (Chances[i] > 0)
		{
			Helpers.Add(i);
		}
	}
	if (Helpers.Num() == 0)
	{
		return nullptr;
	}
	if (Helpers.Num() <= SameChanceUpTo)
	{
		return Roster.Wrestlers[Helpers[Helpers.Num() > 1 ? Rand(0x100) % Helpers.Num() : 0]].Wrestler;
	}
	for (int32 Try = 0; Try < MostTries; ++Try)
	{
		const int32 i = Rand(0x8000) % Chances.Num();
		if ((Rand(0x100) + Rand(0x8000)) % 100 < Chances[i])
		{
			return Roster.Wrestlers[i].Wrestler;
		}
	}
	return nullptr;
}

void USD2RunInFeature::CompleteLineUp(ASD2MatchGameMode& Match)
{
	const USD2RosterData* Roster = USD2GameData::GetRoster();
	if (Match.MatchSetup.bRunIns && Roster && DoesAnybodyCome())
	{
		Invite(Match.Entrants, *Roster, USD2MatchSetupSubsystem::TeamsOf(Match), [](int32 n) { return FMath::RandHelper(n); });
	}
}

void USD2RunInFeature::Invite(TArray<FSD2MatchEntrant>& Men, const USD2RosterData& Roster, const FSD2Teams& Teams, TFunctionRef<int32(int32)> Rand) const
{
	Invite(Men, [&](int32 i)
	{
		const USD2WrestlerData* For = Men[i].Wrestler.LoadSynchronous();
		TArray<const USD2WrestlerData*> Busy;                            // (SD2 can draw the opponent, or the other one's helper: then nobody comes)
		for (const FSD2MatchEntrant& E : Men)
		{
			if (E.IsFilled() && !SD2::HasOriginalFaults())
			{
				Busy.Add(E.Wrestler.LoadSynchronous());
			}
		}
		return For ? DrawHelper(*For, Roster, Teams, Rand, Busy) : nullptr;
	});
}

void USD2RunInFeature::Invite(TArray<FSD2MatchEntrant>& Men, TFunctionRef<const USD2WrestlerData*(int32)> HelperOf) const
{
	// FUN_800B975C, the season's 0x800befec: a helper for the man on the first place waits on the third, one for the second on the fourth. A draw that hits
	// somebody who is in the match already is no draw: that wrestler gets nobody. In a season a story can have put somebody there before
	constexpr int32 Pair = 2;
	if (Men.Num() < Pair)
	{
		return;
	}
	const TArray<FSD2MatchEntrant> Two(Men.GetData(), Pair);
	const USD2WrestlerData* First = nullptr;
	Men.SetNum(FMath::Max(Men.Num(), 2 * Pair));
	for (int32 i = 0; i < Pair; ++i)
	{
		const USD2WrestlerData* Helper = HelperOf(i);
		FSD2MatchEntrant& Place = Men[Pair + i];
		const bool bThereAlready = Helper == First || Men.ContainsByPredicate([Helper](const FSD2MatchEntrant& E) { return E.Wrestler.Get() == Helper; });
		if (Helper && !bThereAlready && !Place.IsFilled())
		{
			Place = FSD2MatchEntrant();
			Place.Wrestler = const_cast<USD2WrestlerData*>(Helper);
			Place.Role = ESD2MatchRole::ComesLater;
			Place.Team = Two[i].Team;
			Place.StartStock = StartSpecials;
			Place.MaxStock = MaxSpecials;
		}
		First = Helper ? Helper : First;
	}
}

void USD2RunInFeature::Hide(FSD2Fighter& Man)
{
	Man.BaseFlags &= ~SD2Flags::Solid;
	Man.DropPose();
}

void USD2RunInFeature::WrestlerReady(ASD2MatchGameMode& Match, ASD2Wrestler& Wrestler)
{
	if (Wrestler.Fighter.ControlType == ESD2MatchRole::ComesLater)
	{
		Hide(Wrestler.Fighter);
	}
}

void USD2RunInFeature::DrawTimes(const TArray<FSD2Fighter*>& Men, FSD2Rng& Rng) const
{
	// FUN_800166C0: the second one's time counts from the first one's
	int32 At = 0;
	bool bFirst = true;
	for (FSD2Fighter* F : Men)
	{
		if (F && F->ControlType == ESD2MatchRole::ComesLater)
		{
			At += (bFirst ? FirstAfter : SecondAfter) + (Rng.Next() - 128) * Spread;
			bFirst = false;
			F->ArrivesIn = At;
		}
	}
}

void USD2RunInFeature::BeforeTheBell(ASD2MatchGameMode& Match)
{
	DrawTimes(Match.FightersBySlot(), Match.GetRng());
}

void USD2RunInFeature::Tick(const TArray<FSD2Fighter*>& Men, const FSD2AisleEnd* From) const
{
	// FUN_80018BAC
	for (FSD2Fighter* F : Men)
	{
		if (F && From && F->ArrivesIn > 0 && --F->ArrivesIn == 0)
		{
			Arrival.Start(*F, *From);
			F->TargetFirstEnemy();
		}
	}
}

void USD2RunInFeature::TickBackstage(const TArray<FSD2Fighter*>& Men, const USD2ArenaData& Arena, const TArray<FSD2ExitTrigger>& Doors) const
{
	// (not SD2's: it has helpers only where nobody leaves the arena)
	for (FSD2Fighter* F : Men)
	{
		if (!F || F->ArrivesIn <= 0 || --F->ArrivesIn != 0)
		{
			continue;
		}
		// through the door that is farthest from the man he comes for
		F->TargetFirstEnemy();
		const FSD2ExitTrigger* Door = &Doors[0];
		int32 Farthest = -1;
		for (const FSD2ExitTrigger& T : Doors)
		{
			const int32 Far = F->Opponent ? SD2::Dist(T.X, T.Z, F->Opponent->Loco.X, F->Opponent->Loco.Z) : 0;
			Door = Far > Farthest ? &T : Door;
			Farthest = FMath::Max(Farthest, Far);
		}
		Arrival.StartAtADoor(*F, FIntVector(Door->X, 0, Door->Z), ((Door->Side << 10) + 0x800) & 0xFFF, Arena.ComesInAt());
	}
}

void USD2RunInFeature::MatchFrame(ASD2MatchGameMode& Match)
{
	if (Match.GetFramesHere() > NotCounted)
	{
		const USD2ArenaData* Arena = Match.GetArenaData();
		const TArray<FSD2Fighter*> Men = Match.FightersBySlot();
		if (Arena && !Arena->bHasAisle && Match.GetExitTriggers().Num() > 0)
		{
			TickBackstage(Men, *Arena, Match.GetExitTriggers());
			return;
		}
		Tick(Men, Arena && Arena->bHasAisle ? &Arena->AisleEnd : nullptr);
	}
}
