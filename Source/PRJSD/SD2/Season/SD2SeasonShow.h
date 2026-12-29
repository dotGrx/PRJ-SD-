// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Match/SD2Rankings.h"
#include "SD2/Season/SD2SeasonRules.h"

class USD2MatchSetupSubsystem;
class USD2MatchTypeData;
struct FSD2MatchEntrant;
struct FSD2MatchOutcome;
struct FSD2MatchRuleSetup;

/** What is on the screen on the way through a show. */
enum class ESD2ShowStep : uint8
{
	/** no show is on */
	None,
	/** the card: the players look at it, choose to see the next match or to skip it, or leave when all are over */
	Card,
	/** a scene is played (FSD2SeasonRules::Scene) */
	Scene,
	/** the first two people of the scene fight (FSD2StagingRow::Fight) */
	Fight,
	/** the men of the next match; if it is skipped, how it ends (Card.Result and the places after it) */
	Versus,
	/** the next match of the card is held */
	Match
};

/**
 *  The way through a show of the season, from its card to the next show: which screen comes after which, when a scene is looked for, and
 *  when a match counts. Whoever shows the screens says when each of them is over. SD2: the main loop FUN_800a984c and the card's screen
 *  FUN_800cfc8c, FUN_800d0938, FUN_800d0b44.
 */
class PRJSD_API FSD2SeasonShow
{
public:

	/** bInAlone: a show without a season round it (CREATE A P.P.V.): no scenes, nobody moves up or down in the pool, no show after it */
	explicit FSD2SeasonShow(FSD2SeasonRules& InRules, bool bInAlone = false) : Rules(InRules), bAlone(bInAlone) {}

	/** alone: its card is complete, the show begins */
	void BeginCard();

	/** alone: it is broken off */
	void BreakOff();

	/** the next show of the season begins. Bit n = the pad of player n + 1 is there */
	void Begin(int32 Connected = ~0);
	/** Card: the next match is chosen, or skipped */
	void Choose(bool bSkip);
	/** Card: all matches are over, the show ends */
	void Leave();
	/** Scene: it is over. Answer: what a player has said (1 to 3), 0 = nobody was asked */
	void SceneIsOver(int32 Answer = 0);
	/** Fight: how it ended, None = it was broken off; the places of the winner and the loser */
	void FightIsOver(ESD2MatchResult Result, int32 Winner, int32 Loser);
	/** Versus: the men of a skipped match stand there, their gauges begin to run down */
	void BeginGauges();
	/** Versus: it is over. bBack: back to the card (not when the match is skipped) */
	void VersusIsOver(bool bBack = false);
	/** Match: how it ended, None = it was broken off. The places of the winner and the loser; of a Royal Rumble the winner's number */
	void MatchIsOver(ESD2MatchResult Result, int32 Winner, int32 Loser);

	/** the card is there as it was left (tests, probes) */
	void Resume(bool bInNew);

	ESD2ShowStep GetStep() const { return Step; }
	/** Card: nothing has been chosen on it yet, the show has only just begun */
	bool IsNew() const { return bNew; }
	/** Card: a match has just been held or skipped, the one before the next. (Not when it was broken off or somebody has turned back) */
	bool HasHeldMatch() const { return !bNew && !Rules.Card.bSceneShown && Rules.Card.Match > 0; }
	bool IsSkipped() const { return bSkipped; }
	/** the film with the credits comes next (FSD2StagingRow::bCreditsFollow) */
	bool DoCreditsFollow() const { return bCreditsFollow; }
	void CreditsAreShown() { bCreditsFollow = false; }
	/** when the scene that is played comes */
	ESD2SeasonMoment GetMoment() const { return Moment; }
	/** the players were at the next match already: the card asks at once whether they want to see it */
	bool AsksAgain() const { return bAsksAgain; }
	/** all matches are over */
	bool IsAtTheEnd() const { return Rules.Card.Match >= FSD2SeasonCard::NumMatches; }
	/** FUN_800d154c: somebody plays in the next match. (Whoever comes in later does not count) */
	bool PlayersAreInMatch() const;

	/** where the match is held that begins now, by its place in the list of arenas: the show's arena, or a room drawn for a match without a ring */
	int32 GetArena() const { return Arena; }

	// ------------------------------------------------------------------------------------------------ the match itself (SD2SeasonSetUp.cpp)

	/** Match, Fight: everything the match level has to know of what is held now */
	void SetUp(USD2MatchSetupSubsystem& Setup) const;

	/** on to the match level, which holds it */
	void Hold(const UObject& From, USD2MatchSetupSubsystem& Setup) const;

	/** ...and when it is over: how it ended. The winner and the loser are what MatchIsOver and FightIsOver want */
	FSD2MatchOutcome TakeOutcome(USD2MatchSetupSubsystem& Setup) const;
	/** the next match of the card as the match set-up wants it: who stands at its four places (FUN_800d4fa4) */
	TArray<FSD2MatchEntrant> MakeEntrants() const;
	/** and its rules: as the OPTIONS have them for this kind of match, in the arena of the show and with its mat (FUN_800cb28c) */
	FSD2MatchRuleSetup MakeRules() const;

private:

	FSD2SeasonRules& Rules;
	const bool bAlone;
	/** the same for a fight: the first two people of the scene (EXE/0011 FUN_800cb420, FUN_800cb5bc) */
	TArray<FSD2MatchEntrant> MakeFighters() const;
	FSD2MatchRuleSetup MakeFightRules() const;
	/** the kind of fight the scene leads to; null: to none */
	const USD2MatchTypeData* GetFight() const;
	/** the titles it is about (bit number - 1) */
	int32 GetFightTitles() const;
	/** what every match of a show has from it: its arena, its mat, its music */
	void PutShow(FSD2MatchRuleSetup& R) const;
	ESD2ShowStep Step = ESD2ShowStep::None;
	ESD2SeasonMoment Moment = ESD2SeasonMoment::BeforeMatch;
	bool bNew = false;
	bool bSkipped = false;
	/** a scene has been played before the match */
	bool bAfterScene = false;
	bool bAsksAgain = false;
	bool bCreditsFollow = false;
	int32 Arena = 0;                                                       // INDEX_NONE: some room, drawn at the bell

	/** the scene, and the fight if there was one, are over: what they change, and what is next */
	void GoOn();
	/** the VS screen */
	void Announce();
	/** nobody wrestles: a scene decides */
	bool IsNoMatch() const;
	bool PlayScene(ESD2SeasonMoment InMoment);
	/** the match counts, and the next one is up */
	void Finish();
	/** the match is over: its scene, or on with the show */
	void HasResult();
	void NextMatch();
	/** the last scenes are over: on to the next show */
	void End();
};
