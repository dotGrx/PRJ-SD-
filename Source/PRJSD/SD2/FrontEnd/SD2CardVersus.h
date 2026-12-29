// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/FrontEnd/SD2Matchup.h"

class FSD2SeasonRules;
class FSD2SeasonShow;
class USD2TournamentData;
struct FSD2SeasonVersusLook;

/**
 *  The VS screen of a match on a card (0x800d27ac): its rules can be looked at, then the match is held or one turns back; of a match that is skipped it
 *  shows who wins. The season's cards and those of a created P.P.V. have it.
 */
class PRJSD_API FSD2CardVersus
{
public:
	/** the next match of the card. Tournament: how gauges run down. false: there is no such screen for this kind of match */
	bool Begin(const FSD2MenuArt& Art, const FSD2SeasonVersusLook& Look, const TSoftObjectPtr<USD2TournamentData>& Tournament, const FSD2SeasonRules& Rules,
		const FSD2SeasonShow& Show, const FSD2MenuPad& Pad, FSD2MenuBackground& Bg);
	/** its prompts stand where this one has them (null: the front end's) */
	void UseBackground(const FSD2MenuBackgroundLook* Look) { Vs.World.OwnBackground = Vs.Rules.World.OwnBackground = Look; }
	/** one menu frame; false: nothing was drawn, the picture stays */
	bool Tick(uint16 Held, FSD2SeasonShow& Show, FSD2MenuBackground& Bg, FSD2MenuCanvas& C, TArray<ESD2MenuSound>& Sounds);
	bool IsOver() const { return Vs.Phase == FSD2VsScreen::EPhase::Finished; }
	/** when it is over: somebody has turned back */
	bool GoesBack() const { return Vs.Result == FSD2VsScreen::EResult::Back; }
	const FSD2MenuPad& GetPad() const { return Vs.Pad; }
	FString DebugState() const { return Vs.DebugState(); }

private:
	FSD2VsScreen Vs;
};
