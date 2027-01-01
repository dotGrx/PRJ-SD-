// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/FrontEnd/SD2Bracket.h"
#include "SD2/FrontEnd/SD2MenuCommon.h"
#include "SD2/FrontEnd/SD2RulesScreen.h"
#include "SD2/Match/SD2MatchSetup.h"
#include "SD2Matchup.generated.h"

struct FSD2SkippedMatchRules;
struct FSD2SkippedRumbleRules;
struct FSD2Rng;

/**
 *  The screens between the character select and the match (EXE/0001, RE/matchup_screen_findings.md). What they offer comes
 *  from the match type (USD2MatchTypeData), the arenas and mats from the arena catalog:
 *    TITLE SELECT (FUN_800af664 / FUN_800afbe4), only when the picks hold or contend for titles (FUN_800aebc4);
 *    the VS / matchup screen (FUN_800b78a4 / FUN_800b7db4): both portraits, VS, the title on the line and the
 *    MATCH / RULES 1 / RULES 2 bubbles, with the RULES 1 (FUN_800bd754 / FUN_800bdc30) and RULES 2 (FUN_800befa4 /
 *    FUN_800bf650) screens.
 *  The logic below follows the game frame by frame (60 Hz menu frames) and emits the PS1 primitives of each frame.
 */

/** one place of the matchup (setup slot 0x80096314 + 0xC * i); CharId -1: nobody is there */
struct FSD2MuEntrant
{
	int32 CharId = -1;
	FString Name;                // VS name (FUN_800b6d10)
	int32 Control = 0;           // +0: 0 = pad, 1 = COM
	ESD2MatchRole Role = ESD2MatchRole::Wrestler;   // +1: a referee or a manager does not count for the titles
	int32 Team = 0;              // +2
	int32 Player = 0;            // +3: the pad / player index
	int32 TitleFlags = 0;        // +11: bit t - 1 = he holds title t on the line
	/** his picture; none: that of the wrestler with this number in the roster */
	TSoftObjectPtr<UTexture2D> Portrait;

	bool IsWrestler() const { return CharId >= 0 && Role == ESD2MatchRole::Wrestler; }
};

/**
 *  TITLE SELECT: a row for every title (and DECISION), the titles at stake can be chosen; Cross toggles a title onto the line,
 *  DECISION goes on to the VS screen with the chosen titles, Triangle back to the character select. Every player whose man
 *  holds a title at stake has a cursor of his own.
 */
class PRJSD_API FSD2TitleSelect
{
public:
	enum class EPhase : uint8 { Intro, Main, Outro, Finished };
	static constexpr int32 NumPlayers = 4;

	/** a title, the empty row under them (it has none), or DECISION (the last one) */
	struct FRow
	{
		const USD2TitleData* Title = nullptr;
		FString Name;
		/** it is for the other kind of match: singles or tag teams */
		bool bUnavailable = false;
		/** beside it a ball of every player who has chosen it */
		TSharedPtr<FSD2MenuSprite> Balls[NumPlayers];
	};

	EPhase Phase = EPhase::Finished;
	int32 PhaseFrame = 0;
	int32 N = 0;                             // +0x278: how far the rows are open (FSD2MenuRowsLook::GetHeight)
	bool bDecided = false;                   // left with DECISION (else Triangle)
	TArray<FRow> Rows;
	TArray<uint8> State[NumPlayers];         // per player and row: 0 not available, 1 available, 2 chosen
	int32 Cursor[NumPlayers] = {};
	bool bPlayer[NumPlayers] = {};
	uint8 TitleMask = 0;                     // 0x8009611A: bit t-1 = title t on the line
	uint8 EntrantTitles[NumPlayers] = {};    // setup +7: titles at stake that the wrestler holds
	TArray<ESD2MenuSound> Sounds;
	FSD2MenuWorld World;
	FSD2MenuPad Pads[NumPlayers];

	/** FUN_800aebc4: the titles the screen offers for a match of this type (mask of 1 << title), -1 = no TITLE SELECT */
	static int32 ComputeMask(const FSD2Rankings& Save, const TArray<FSD2MuEntrant>& E, const USD2MatchTypeData& Type);

	void Begin(const FSD2MenuArt& InArt, const FSD2Rankings& InSave, const TArray<FSD2MuEntrant>& E, int32 Mask);
	/** one menu frame, a pad word per player; false when nothing was drawn (the console keeps showing the previous frame) */
	bool Tick(TConstArrayView<uint16> Held, FSD2MenuBackground& Bg, FSD2MenuCanvas& C);
	FString DebugState() const;

private:
	const FSD2TitleSelectLook* Look = nullptr;
	const FSD2Rankings* Save = nullptr;
	TArray<FSD2MuEntrant> Entrants;
	TSharedPtr<FSD2MenuSprite> Marker[NumPlayers];
	FSD2MenuShot Shot;
	uint32 PlayerColour[NumPlayers] = {};

	bool IsDecision(int32 Row) const { return Row == Rows.Num() - 1; }
	void Frame(FSD2MenuBackground& Bg, FSD2MenuCanvas& C);
	void DrawRows(FSD2MenuCanvas& C);
	void Go(int32 Player, int32 By);
	void Input();
	void Decide();
};

/** A match nobody plays, for the VS screen: how its gauges run down, and who has won already. */
struct FSD2SkippedMatch
{
	const FSD2SkippedMatchRules* Rules = nullptr;
	FSD2Rng* Rng = nullptr;
	/** the place of its winner; of a Royal Rumble his number */
	int32 Winner = -1;
	/** bit t - 1 = title t is at stake */
	uint8 TitleMask = 0;
	/** it is over when so many have nothing left */
	int32 MustLose = 1;
	/** Cross ends it only in the first frames after WINNER has lit up (if it does not end the gauges: FSD2VsLook::bCrossEndsGauges) */
	int32 CrossFrames = MAX_int32;
	/** a Royal Rumble: whoever has nothing left makes room for the next of these */
	const FSD2SkippedRumbleRules* Rumble = nullptr;
	TArray<FSD2MuEntrant> Followers;
};

/**
 *  The VS / matchup screen: portraits slide in, VS, the title on the line, the MATCH / RULES 1 / RULES 2 bubbles
 *  (Left / Right, Cross); RULES 1 / 2 open their screens; MATCH starts the match; Triangle goes back.
 *  For a match that is skipped there is no menu: a gauge under each man runs down until the loser has none left (FUN_800b8824),
 *  or until Cross.
 */
class PRJSD_API FSD2VsScreen
{
public:
	enum class EPhase : uint8 { Idle, Hold, Intro, MenuIn, Main, Out, Rules, Gauges, Winner, Finished };
	enum class EResult : uint8 { None, Match, Back, Skipped };

	EPhase Phase = EPhase::Finished;
	EResult Result = EResult::None;
	int32 PhaseFrame = 0;
	int32 HoldFrames = 0;
	FSD2BallMenu Menu;                       // MATCH, RULES 1, RULES 2
	bool bPortraitsHidden = false;           // DAT_8010d898
	/** the season's: the prompts are only there while the menu takes buttons, they fade in and out */
	bool bPromptsOnlyWithTheMenu = false;
	FSD2MenuLetters Letters;
	/** its menu comes and leaves without a sound */
	bool bSilentMenu = false;
	/** where the menu's sounds go */
	TArray<ESD2MenuSound>& OfTheMenu() { Unheard.Reset(); return bSilentMenu ? Unheard : Sounds; }
	TArray<ESD2MenuSound> Unheard;
	int32 RulesKind = 0;                     // the page of the open RULES screen, until the menu is back; 0 = none
	TArray<ESD2MenuSound> Sounds;
	FSD2MenuWorld World;
	FSD2MenuPad Pad;
	FSD2RulesScreen Rules;
	FSD2MatchRuleSetup RuleSetup;

	void Begin(const FSD2MenuArt& InArt, const TArray<FSD2MuEntrant>& E, uint8 TitleMask, const FSD2MatchRuleSetup& InRules, FSD2MenuBackground& Bg);
	/** the same for a match that is skipped */
	void BeginSkipped(const FSD2MenuArt& InArt, const TArray<FSD2MuEntrant>& E, const FSD2SkippedMatch& Match, const FSD2MatchRuleSetup& InRules, FSD2MenuBackground& Bg);
	bool Tick(uint16 Held, FSD2MenuBackground& Bg, FSD2MenuCanvas& C);
	FString DebugState() const;

	/** the first item of the menu (table 0x800F7E30); behind it the pages of rules */
	static constexpr int32 ItemMatch = 0;

private:
	const FSD2MenuArt* Art = nullptr;
	const FSD2VsLook* Look = nullptr;
	TArray<FSD2MuEntrant> Entrants;
	FString Title, Subtitle, TitleLine;
	FColor TitleLineColour = FColor::White;
	FSD2SkippedMatch Skipped;
	bool IsSkipped() const { return Skipped.Rules != nullptr; }

	/** a man (FUN_800b6e78): his portrait, frame lines, his name and what is behind it */
	struct FPortrait
	{
		int32 Slot = 0;
		const FSD2VsPlace* Place = nullptr;
		int32 Outside = 0;                   // +0x34: how far he still is from his place
		FString Name;
		TSharedPtr<FSD2MenuSprite> Quad;     // none: nobody stands there
		/** +0x4C: what he is there for (the referee's shirt, the manager's sign), sliding with the portrait */
		TSharedPtr<FSD2MenuSprite> Sign;
		int32 SignX = 0;
		/** +0x50: the gauge under the portrait, and how much is left of it (+0x30): below 0 it is not there */
		TSharedPtr<FSD2MenuSprite> Gauge;
		int32 Left = -1;
		bool bLost = false;                  // his picture is dark
		bool bNew = false;                   // he has just taken another man's place: his picture is still to come
	};
	class FPortraitObj;
	TArray<FPortrait> Portraits;             // one for every place of the arrangement
	TSharedPtr<FSD2MenuSprite> VsSprite;
	TSharedPtr<FSD2MenuSprite> WinnerSprite;     // over the winner's gauge

	void Build();
	int32 ToGo = 0;                              // a skipped Royal Rumble: so many are still to be thrown out
	bool bToTheEnd = false;                      // somebody doesn't want to see how the gauges run down

	/** Cross leads on at any time */
	bool CanEndGauges() const;
	/** all the hits that are still missing at once: true when it is over */
	bool RunGaugesDown();

	/** FUN_800b8824's loop: somebody may be hit; true when enough gauges are empty */
	bool HitGauges();
	/** the same for a Royal Rumble (0x800bdcf4): true when only its winner is left */
	bool HitRumble();
	void ShowWinner();
	void Frame(FSD2MenuBackground& Bg, FSD2MenuCanvas& C);
	void DrawPortrait(const FPortrait& P, FSD2MenuCanvas& C) const;
	void UpdatePortrait(FPortrait& P);
};

/**
 *  The widget of the screens after the character select: runs the title select or the VS screen (GameFrame, 60 Hz)
 *  and draws them.
 */
UCLASS()
class PRJSD_API USD2MatchupWidget : public USD2MenuScreenWidget
{
	GENERATED_BODY()

public:

	enum class EScreen : uint8 { None, TitleSelect, Vs, Bracket };

	USD2MatchupWidget(const FObjectInitializer& ObjectInitializer);

	/** TITLE SELECT with the titles in Mask (FSD2TitleSelect::ComputeMask) */
	void BeginTitleSelect(const TArray<FSD2MuEntrant>& E, int32 Mask);
	/** the VS screen */
	void BeginVs(const TArray<FSD2MuEntrant>& E, uint8 TitleMask, const FSD2MatchRuleSetup& Rules, bool bLookOnly = false);
	/** the VS screen of a match nobody plays */
	void BeginSkipped(const TArray<FSD2MuEntrant>& E, const FSD2SkippedMatch& Match, const FSD2MatchRuleSetup& Rules);
	/** a tournament's tree (FSD2BracketScreen::Begin) */
	void BeginBracket(const FSD2Tournament& Tournament, FIntPoint News, bool bNew);
	void GameFrame(TConstArrayView<uint16> Pads);

	EScreen GetScreen() const { return Screen; }
	const FSD2TitleSelect& GetTitleSelect() const { return TitleSelect; }
	const FSD2VsScreen& GetVs() const { return Vs; }
	const FSD2BracketScreen& GetBracket() const { return Bracket; }
	FSD2MenuBackground& GetBackground() { return Bg; }
	FString DebugState() const;

private:

	EScreen Screen = EScreen::None;
	FSD2TitleSelect TitleSelect;
	FSD2VsScreen Vs;
	FSD2BracketScreen Bracket;
	FSD2MenuBackground Bg;

	void PlaySounds(const TArray<ESD2MenuSound>& S);
	/** the men's portraits, while the screen before still stands */
	void LoadPortraits(const TArray<FSD2MuEntrant>& E) const;
	USD2MatchSetupSubsystem* GetSetup() const;
	/** pad 1 as the screen before saw it last: what is still held is no new press on the next one */
	FSD2MenuPad GetPad() const;
};
