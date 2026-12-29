// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Season/SD2SeasonShow.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Data/SD2GameData.h"
#include "Algo/AnyOf.h"

bool FSD2SeasonShow::IsNoMatch() const
{
	const FSD2CardMatch* Match = Rules.Card.Now();
	const FSD2SeasonMatchKind* Kind = Match ? Rules.KindOf(*Match) : nullptr;
	return !Kind || !Kind->IsMatch();
}

bool FSD2SeasonShow::PlayersAreInMatch() const
{
	const FSD2CardMatch* Match = Rules.Card.Now();
	const FSD2SeasonMatchKind* Kind = Match ? Rules.KindOf(*Match) : nullptr;
	if (Kind && Kind->Layout == ESD2CardLayout::Rumble && Rules.Card.Rumble.ContainsByPredicate([this](int32 Man) { return Rules.State.IsPlayers(Man); }))
	{
		return true;
	}
	return Match && Algo::AnyOf(Match->Men, [](const FSD2CardMan& M) { return M.Player >= 0 && M.Role != ESD2MatchRole::ComesLater; });
}

void FSD2SeasonShow::Begin(int32 Connected)
{
	// FUN_800af364: a player without a pad is out of the season; only the first one always stays
	for (int32 n = 1; n < FSD2SeasonState::MaxPlayers; ++n)
	{
		if (!(Connected >> n & 1))
		{
			Rules.State.Players[n] = FSD2SeasonRules::Nobody;
		}
	}
	Rules.StartShow();
	Rules.DealMissingRoles();                                              // (SD2 looks for a scene before the show; there is none)
	BeginCard();
}

void FSD2SeasonShow::BeginCard()
{
	Rules.Card.Match = 0;
	Resume(true);
}

void FSD2SeasonShow::BreakOff()
{
	Step = ESD2ShowStep::None;
}

void FSD2SeasonShow::Resume(bool bInNew)
{
	bNew = bInNew;
	bSkipped = bAfterScene = bAsksAgain = false;
	Step = ESD2ShowStep::Card;
}

bool FSD2SeasonShow::PlayScene(ESD2SeasonMoment InMoment)
{
	if (bAlone || !Rules.FindScene(InMoment, Rules.Card.Match))
	{
		return false;
	}
	const FSD2StagingRow* Staging = Rules.GetStaging();
	bCreditsFollow |= Staging && Staging->bCreditsFollow && Rules.State.Year == FSD2SeasonState::FirstYear;
	if (USD2GameData::IsEverythingUnlocked() && Rules.GetScene()->bTellsOfUnlocks)
	{
		return false;                                                      // (what it changes, End does)
	}
	Moment = InMoment;
	Step = ESD2ShowStep::Scene;
	return true;
}

void FSD2SeasonShow::Announce()
{
	// FUN_800d5e90: held in the arena of the show, or in a room nobody knows yet
	const FSD2ShowKind* Show = Rules.GetShow();
	const FSD2CardMatch* Match = Rules.Card.Now();
	const FSD2SeasonMatchKind* Kind = Match ? Rules.KindOf(*Match) : nullptr;
	Arena = Kind && Kind->bInARoom ? INDEX_NONE : Show ? Show->Arena : 0;
	Step = ESD2ShowStep::Versus;
}

void FSD2SeasonShow::Choose(bool bSkip)
{
	if (Step != ESD2ShowStep::Card || IsAtTheEnd())
	{
		return;
	}
	bSkipped = bSkip;
	bNew = bAfterScene = bAsksAgain = false;
	Rules.SetUp();
	if (bSkipped)
	{
		Rules.Decide();
	}
	if ((!Rules.Card.bSceneShown || IsNoMatch()) && PlayScene(ESD2SeasonMoment::BeforeMatch))
	{
		return;
	}
	if (IsNoMatch() && !bSkipped)
	{
		// the scene that should decide is missing. (SD2 begins a match now that is none.) It goes on as if it had been skipped
		bSkipped = true;
		Rules.Decide();
	}
	Announce();
}

void FSD2SeasonShow::SceneIsOver(int32 Answer)
{
	if (Step != ESD2ShowStep::Scene)
	{
		return;
	}
	Rules.State.Answer = Answer > 0 ? Answer : Rules.State.Answer;
	const FSD2StagingRow* Staging = Rules.GetStaging();
	if (Staging && Staging->Fight != ESD2SceneFight::None)
	{
		const FSD2ShowKind* Show = Rules.GetShow();
		Arena = Staging->Fight == ESD2SceneFight::OnTheSpot && Staging->FightArena >= 0 ? Staging->FightArena : Show ? Show->Arena : 0;
		Step = ESD2ShowStep::Fight;
		return;
	}
	GoOn();
}

void FSD2SeasonShow::FightIsOver(ESD2MatchResult Result, int32 Winner, int32 Loser)
{
	if (Step != ESD2ShowStep::Fight)
	{
		return;
	}
	Rules.Card.Result = Result;
	Rules.Card.WinnersPlace = Winner;
	Rules.Card.LosersPlace = Loser;
	GoOn();
}

void FSD2SeasonShow::GoOn()
{
	const FSD2StagingRow* Staging = Rules.GetStaging();
	const bool bRanked = Staging && Staging->Fight == ESD2SceneFight::InTheRing;
	if (Moment == ESD2SeasonMoment::EndOfShow && PlayScene(ESD2SeasonMoment::AfterShow))
	{
		return;                                                            // (what the first of the two would have changed is lost)
	}
	if (Moment >= ESD2SeasonMoment::EndOfShow)
	{
		End();
		return;
	}
	Rules.Load(Rules.Card.Match);
	Rules.RunScene();
	if (bRanked)
	{
		Rules.AfterFight();
	}
	if (Moment == ESD2SeasonMoment::BeforeMatch)
	{
		Rules.SetUp();
	}
	if (Moment == ESD2SeasonMoment::AfterMatch || IsNoMatch())
	{
		Finish();
		return;
	}
	if (bSkipped)
	{
		Rules.Decide();                                                    // (once more: somebody else can win now)
	}
	bAfterScene = true;
	Announce();
}

void FSD2SeasonShow::BeginGauges()
{
	if (Step == ESD2ShowStep::Versus && bSkipped)
	{
		Rules.DrawHelpers();                                               // 0x800befec: friends are drawn here too, though nobody will see them
	}
}

void FSD2SeasonShow::VersusIsOver(bool bBack)
{
	if (Step != ESD2ShowStep::Versus)
	{
		return;
	}
	if (!bSkipped)
	{
		Rules.Card.bSceneShown = bBack;
		bAsksAgain = bBack;
		Step = bBack ? ESD2ShowStep::Card : ESD2ShowStep::Match;
		if (!bBack)
		{
			Rules.DrawHelpers();                                           // 0x800befec
		}
		if (!bBack && Arena == INDEX_NONE)
		{
			Arena = Rules.DrawRoom();                                      // the bell (FUN_800d5f08)
		}
		return;
	}
	if (!SD2::HasOriginalFaults() || bAlone)
	{
		HasResult();                                                       // R7
		return;
	}
	Rules.PutResult();
	if (!IsNoMatch())
	{
		Rules.AfterMatch(Rules.Card.Match);
	}
	if (PlayScene(ESD2SeasonMoment::AfterMatch))
	{
		return;
	}
	if (bAfterScene)
	{
		Finish();                                                          // (SD2 counts a skipped match twice if it has a scene)
		return;
	}
	Rules.PutResult();
	NextMatch();
}

void FSD2SeasonShow::HasResult()
{
	Rules.PutResult();
	if (!PlayScene(ESD2SeasonMoment::AfterMatch))
	{
		Rules.Load(Rules.Card.Match);
		Finish();
	}
}

void FSD2SeasonShow::MatchIsOver(ESD2MatchResult Result, int32 Winner, int32 Loser)
{
	if (Step != ESD2ShowStep::Match)
	{
		return;
	}
	if (Result == ESD2MatchResult::None)
	{
		Rules.Card.bSceneShown = true;
		Step = ESD2ShowStep::Card;
		return;
	}
	Rules.Card.Result = Result;
	Rules.Card.WinnersPlace = Winner;
	Rules.Card.LosersPlace = Loser;
	HasResult();
}

void FSD2SeasonShow::Finish()
{
	Rules.PutResult();
	if (!bAlone)
	{
		Rules.AfterMatch(Rules.Card.Match);
	}
	NextMatch();
}

void FSD2SeasonShow::NextMatch()
{
	++Rules.Card.Match;
	bAsksAgain = false;
	Step = ESD2ShowStep::Card;
}

void FSD2SeasonShow::Leave()
{
	if (Step != ESD2ShowStep::Card || !IsAtTheEnd())
	{
		return;
	}
	Rules.AfterShow();
	if (bAlone)
	{
		Step = ESD2ShowStep::None;
		return;
	}
	if (SD2::HasOriginalFaults())
	{
		// S9: the scenes that follow do not know any more who has won (two of event 92 wait for it in vain)
		Rules.Card.Clear();
	}
	if (!PlayScene(ESD2SeasonMoment::EndOfShow) && !PlayScene(ESD2SeasonMoment::AfterShow))
	{
		End();
	}
}

void FSD2SeasonShow::End()
{
	Rules.RunScene();
	Rules.Card.Clear();
	Rules.NextShow();
	Step = ESD2ShowStep::None;
}
