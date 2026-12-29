// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2CardVersus.h"
#include "Algo/Count.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/Data/SD2SeasonData.h"
#include "SD2/Data/SD2SeasonScreensData.h"
#include "SD2/Data/SD2TournamentData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Match/SD2MatchSetup.h"
#include "SD2/Season/SD2SeasonRules.h"
#include "SD2/Season/SD2SeasonShow.h"

static FSD2MuEntrant Introduce(const USD2WrestlerData* W)
{
	FSD2MuEntrant E;
	if (W)
	{
		E.CharId = W->Number;
		E.Name = W->bOnlyInStories ? W->DisplayName.ToUpper() : W->DisplayName;   // (0x80101824: the same names again in capitals)
		E.Portrait = W->Portrait;
	}
	return E;
}

bool FSD2CardVersus::Begin(const FSD2MenuArt& Art, const FSD2SeasonVersusLook& Look, const TSoftObjectPtr<USD2TournamentData>& Tournament,
	const FSD2SeasonRules& Rules, const FSD2SeasonShow& Show, const FSD2MenuPad& Pad, FSD2MenuBackground& Bg)
{
	const FSD2CardMatch* Match = Rules.Card.Now();
	const FSD2SeasonMatchKind* Kind = Match ? Rules.KindOf(*Match) : nullptr;
	const FSD2MatchRuleSetup MatchRules = Show.MakeRules();
	if (!Kind || !MatchRules.Type || Look.WithoutScreen.Contains(Kind->Match))
	{
		return false;
	}
	Art.Load(Kind->Match);                                                  // (it is kept while its screen is there)
	TArray<FSD2MuEntrant> Men;
	for (const FSD2MatchEntrant& Place : Show.MakeEntrants())
	{
		FSD2MuEntrant E = Introduce(Place.Wrestler.Get());
		E.Control = Place.PadSlot < 0 ? 1 : 0;
		E.Player = FMath::Max(0, Place.PadSlot);
		E.Role = Place.Role;
		E.Team = Place.Team;
		E.TitleFlags = Place.TitleFlags;
		Men.Add(E);
	}
	Bg.Prompts = ESD2MenuPrompts::None;
	Vs.Pad = Pad;
	Vs.bPromptsOnlyWithTheMenu = true;
	Vs.bSilentMenu = !Look.bMenuIsHeard;
	Vs.Letters.Instead = &Look.Letters;
	Vs.Rules.bLookOnly = true;
	Vs.Rules.LookOnlyColour = Look.RulesNameColour;
	const USD2TournamentData* Gauges = Art.Load(Tournament);
	if (!Show.IsSkipped() || !Gauges)
	{
		Vs.Begin(Art, Men, MatchRules.TitleMask, MatchRules, Bg);
		return true;
	}
	FSD2SkippedMatch Skipped;
	Skipped.Rules = &Gauges->Skipped;
	Skipped.Rng = &Rules.Rng;
	Skipped.Winner = Rules.Card.WinnersPlace;
	Skipped.TitleMask = MatchRules.TitleMask;
	Skipped.CrossFrames = Look.CrossFrames;
	if (Look.UntilOneIsLeft.Contains(Kind->Match))
	{
		Skipped.MustLose = FMath::Max(1, int32(Algo::CountIf(Men, [](const FSD2MuEntrant& E) { return E.IsWrestler(); })) - 1);
	}
	if (Kind->Layout == ESD2CardLayout::Rumble)
	{
		Skipped.Rumble = &Look.Rumble;
		for (const int32 Man : Rules.Card.Rumble)
		{
			Skipped.Followers.Add(Introduce(Rules.Data.FindPerson(Man)));
		}
	}
	Vs.BeginSkipped(Art, Men, Skipped, MatchRules, Bg);
	return true;
}

bool FSD2CardVersus::Tick(uint16 Held, FSD2SeasonShow& Show, FSD2MenuBackground& Bg, FSD2MenuCanvas& C, TArray<ESD2MenuSound>& Sounds)
{
	if (Vs.Phase == FSD2VsScreen::EPhase::Gauges && Vs.PhaseFrame == 0)
	{
		Show.BeginGauges();
	}
	const bool bDrew = Vs.Tick(Held, Bg, C);
	Sounds.Append(Vs.Sounds);
	return bDrew;
}
