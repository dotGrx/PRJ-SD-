// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SD2/Core/SD2Rng.h"
#include "SD2/Wrestler/SD2PlayerController.h"
#include "SD2/FrontEnd/SD2Matchup.h"
#include "SD2FrontEnd.generated.h"

class USD2CharacterSelectWidget;
class USD2FrontEndData;
class USD2MatchSetupSubsystem;
class USD2MatchupWidget;
class USD2MenuFlowWidget;
class USD2MovieWidget;
class USD2OptionsWidget;
class USD2PpvWidget;
class USD2TeamsWidget;
class USD2ProgramWidget;
class USD2SeasonWidget;
enum class ESD2MenuScreen : uint8;
enum class ESD2PpvScreen : uint8;
enum class ESD2SeasonScreen : uint8;
class USD2TitleWidget;
class UAudioComponent;
class USoundBase;

/** A player of the front end: the pad mapping is the match's (ASD2PlayerController). */
UCLASS()
class PRJSD_API ASD2FrontEndPlayerController : public ASD2PlayerController
{
	GENERATED_BODY()

public:

	ASD2FrontEndPlayerController();

	virtual void BeginPlay() override;
};

/**
 *  The SmackDown! 2 front end: the title "PRESS START" (EXE/0006, RE/menu_screens_findings.md), then EXE/0001: the menus of
 *  DA_SD2_Game (MAIN MENU > EXHIBITION > a match type > its player list) > the character select > TITLE SELECT (when the
 *  picks hold or contend for titles) > the VS screen with MATCH, RULES 1 and RULES 2 (RE/matchup_screen_findings.md), all at
 *  the menu's 60 Hz. What each screen offers comes from the match type (USD2MatchTypeData). MATCH hands the picks, the type
 *  and its rules to USD2MatchSetupSubsystem and opens the match level; Triangle steps back screen by screen. After the match
 *  SD2 shows the save prompt and goes to the MAIN MENU (cursor on EXHIBITION): the port goes to the MAIN MENU (no memory
 *  card, no save prompt). Entries that cannot be played are shown like SD2's own unavailable ones (dimmed, Cross refused).
 *  A tournament (FUN_800A58EC): its tree comes after the character select, and again after each of its matches, whether it was
 *  played or skipped, until it is left with EXIT.
 *  MAIN MENU > OPTIONS is a program of its own in SD2 (EXE/0010) with a song of its own; behind its EXIT the front end starts anew. So is
 *  SEASON (EXE/0002, RE/season_screens_findings.md), whose way also leads through matches.
 *  What the screens look and sound like is DA_SD2_FrontEnd (USD2FrontEndData).
 */
UCLASS()
class PRJSD_API ASD2FrontEndGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:

	ASD2FrontEndGameMode();

	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, Category="SD2")
	TSubclassOf<USD2CharacterSelectWidget> SelectWidgetClass;

	UPROPERTY(EditAnywhere, Category="SD2")
	TSubclassOf<USD2MatchupWidget> MatchupWidgetClass;

	UPROPERTY(EditAnywhere, Category="SD2")
	TSubclassOf<USD2MenuFlowWidget> MenuWidgetClass;

	UPROPERTY(EditAnywhere, Category="SD2")
	TSubclassOf<USD2TitleWidget> TitleWidgetClass;

	UPROPERTY(EditAnywhere, Category="SD2")
	TSubclassOf<USD2OptionsWidget> OptionsWidgetClass;

	UPROPERTY(EditAnywhere, Category="SD2")
	TSubclassOf<USD2SeasonWidget> SeasonWidgetClass;

	UPROPERTY(EditAnywhere, Category="SD2")
	TSubclassOf<USD2PpvWidget> PpvWidgetClass;

	UPROPERTY(EditAnywhere, Category="SD2")
	TSubclassOf<USD2TeamsWidget> TeamsWidgetClass;

	UFUNCTION(BlueprintPure, Category="SD2")
	FString GetDebugState() const;

	/** tests / probes: start the select screen again (intro included) */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugRestart() { BeginSelect(); }

	/** tests / probes: go to a stage now: "title", "mainmenu", "select" (the character select of the game's default match),
	 *  "bracket" (while a tournament runs), "options", "season" or "season:<ESD2SeasonScreen>", "ppv" or "ppv:<ESD2PpvScreen>", or
	 *  "own:<ESD2MenuScreen>" as the main menu opens it */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugGoTo(const FString& Where);

	/** the menus' state (the way there, the match chosen, the cursor) */
	UFUNCTION(BlueprintPure, Category="SD2|Debug")
	FString GetMenuState() const;

	/** pin the title's per-frame randomness (vblank counter) for comparisons */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugTitleVBlank(int32 VBlank);

	/** tests / probes: stop the 60 Hz clock (-SD2ManualStep: from the first frame on); DebugStep then runs exact menu frames */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugSetManualStep(bool bManual) { bManualStep = bManual; }

	/** run Frames menu frames now with this word on pad 1 (manual stepping); the other pads hold what USD2PadSubsystem::SetDebugPad
	 *  put on them */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugStep(int32 Frames, int32 Pad);

	/** pin the menu background to a captured frame: column brightness (0..0x7F) and the y of texture row 0; Tint < 0 frees it */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugFreezeBackground(int32 Tint, int32 TopY);

	/** draw / allow every listed character as if ported (pixel comparisons with the real game) */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugAllAvailable(bool bAll);

	/** the current matchup frame's primitives as JSON lines (pixel / position comparisons with the GP0 captures) */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	FString DebugMatchupPrims() const;

	/** what the screen that is up draws now (USD2PsxCanvasWidget::DescribePrims), or only how many lines that is and their checksum */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	FString DebugPrims(bool bText) const;

	/** the screen now: "pressstart", "mainmenu", "exhibition", "manager", "special", "players", "select", "hold",
	 *  "title" (TITLE SELECT), "vs", "rules1", "rules2", "bracket", "options", "season", "ppv", "film", "leaving" */
	UFUNCTION(BlueprintPure, Category="SD2|Debug")
	FString GetStage() const;

private:

	/** DA_SD2_Game's front end */
	UPROPERTY(Transient)
	TObjectPtr<const USD2FrontEndData> Look;

	UPROPERTY(Transient)
	TObjectPtr<USD2CharacterSelectWidget> Select;

	UPROPERTY(Transient)
	TObjectPtr<USD2MatchupWidget> Matchup;

	UPROPERTY(Transient)
	TObjectPtr<USD2MenuFlowWidget> Menus;

	UPROPERTY(Transient)
	TObjectPtr<USD2TitleWidget> Title;

	UPROPERTY(Transient)
	TObjectPtr<USD2OptionsWidget> Options;

	UPROPERTY(Transient)
	TObjectPtr<USD2SeasonWidget> Season;

	UPROPERTY(Transient)
	TObjectPtr<USD2PpvWidget> Ppv;

	UPROPERTY(Transient)
	TObjectPtr<USD2TeamsWidget> Teams;

	/** the one of them that is up (EStage::Program) */
	UPROPERTY(Transient)
	TObjectPtr<USD2ProgramWidget> Program;

	/** the credits, when a season has come to its first WRESTLEMANIA's end */
	UPROPERTY(Transient)
	TObjectPtr<USD2MovieWidget> Film;
	FString AfterFilm;
	uint16 FilmPads[SD2::NumPads] = {};
	/** the film is shown, and where the front end goes on behind it (DebugGoTo) */
	void BeginFilm(const FString& Then);

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> TitleAudio;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Music;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> Song;

	/**
	 *  This song from now on, from its beginning; if it is on already it goes on. The menus' one (C2.PAC SND/VABm SEQ 200) begins when
	 *  EXE/0001 starts (FUN_800d4c2c(200, 0, 1)) and is heard on every screen up to the match, the one of the OPTIONS (SEQ 201) when
	 *  EXE/0010 starts. Both go round by themselves (RE/frontend_music_findings.md). None: silence, once the last one has faded for so long
	 */
	void PlaySong(USoundBase* NewSong, float FadeSeconds = 0.0f);
	UFUNCTION()
	void OnSongEnds();

	double Accumulator = 0.0;
	bool bLeaving = false;
	bool bManualStep = false;

	enum class EStage : uint8 { Title, Menus, Select, Hold, Matchup, Options, Program, Film, Leaving };
	EStage Stage = EStage::Select;

	void BeginTitle();
	void BeginMenus(bool bMainMenu);
	void BeginOptions();
	/** a screen that is no menu on the way to a match */
	void BeginOwnScreen(ESD2MenuScreen Which);
	/** Home: where its lists lead back to (BELT RECORDS and RANKINGS are chosen in the main menu, too) */
	void BeginSeason(ESD2SeasonScreen First, ESD2SeasonScreen Home);
	void BeginPpv(ESD2PpvScreen First);
	/** CREATE A STABLE, or CREATE A MANAGER */
	void BeginTeams(bool bManagers);
	/** a match for a created P.P.V. is made in the menus of the exhibition */
	bool bMakesForPpv = false;
	void BeginMaker();
	/** its men and its titles are settled: onto the card with it. Last: the background of the screen that was up */
	void MatchIsMade(const FSD2MenuBackground& Last);
	/** the menus are there anew, behind an opening star */
	void LoadMenus();
	/** FUN_800abffc: such a match can be made now, as a match of the exhibition or for the P.P.V. */
	bool CanBeMade(const USD2MatchTypeData& Type) const;
	/** who is in other matches of the P.P.V. a match is made for */
	TArray<int32> GetAway() const;
	/** EStage::Program: this one is up now. bHasBegun: false when the game doesn't have it, then the main menu comes */
	void ShowProgram(USD2ProgramWidget* Which, bool bHasBegun);
	/** a program of its own is left: the main menu, and how far the pulse of its background is */
	void BackToTheMainMenu();
	void ShowOnly(UUserWidget* W);
	/** the menus chose a match and who plays: its header, then the select screen */
	void EnterSelect();
	USD2MatchSetupSubsystem* GetSetup() const;

	UFUNCTION()
	void OnTitleMusicFinished();
	/** frames where the console uploads the next screen's art and draws nothing (the picture stays) */
	int32 HoldFrames = 0;
	TFunction<void()> AfterHold;
	TArray<FSD2MuEntrant> Entrants;
	int32 TitleOffer = -1;               // FUN_800aebc4: the titles TITLE SELECT offers, -1 = no TITLE SELECT
	uint8 ForcedTitles = 0;              // the titles on the line without TITLE SELECT (ESD2TitleStakes::Always)
	FSD2MatchRuleSetup RuleSetup;
	/** whatever is drawn by chance on these screens. SD2 adds its frame counter to the index after every frame (FUN_800A4AEC), so
	 *  the numbers depend on when the buttons are pressed */
	FSD2Rng Rng;
	uint32 FrameCounter = 0;
	/** how many frames of the menus, the character select and the matchup have drawn something, for tests */
	int32 Drawn = 0;
	/** they start anywhere (FSD2Rng::Begin) */
	void SeedNumbers();

	/** the menus again: the background goes on as the screen before left it */
	void ReturnToMenus(const FSD2MenuBackground& Last);
	/** FUN_800B0644 / FUN_800B05A0: what the screens after the character select know about the men of the match set-up */
	void ListEntrants();
	/** the players' men are chosen: the rest of the tournament is drawn */
	void BeginTournament();
	/** the tournament's tree; when a match of it is over it is booked first */
	void BeginBracket(bool bNew = false);
	void OnBracketDone();
	/** the VS screen of its next match */
	void BeginTournamentMatch(bool bSkip);

	void BeginSelect(bool bContinueBackground = false);
	/** the wrestlers under the cursors go into the match set-up, whether the select screen was finished or left */
	void KeepPicks();
	/** the titles the men hold are settled after them */
	void KeepTitles();
	void OnSelectDone();
	/** FUN_800B0644: who plays is settled. The rest of a tournament or a rumble is drawn, then comes TITLE SELECT, the VS screen or the
	 *  match itself; bLoads: behind the frames the select screen takes to leave */
	void OnMenChosen(bool bLoads);
	/** out of the VS screen again */
	void LeaveMatchup();
	void ShowSelect(bool bSelect);
	void Hold(int32 Frames, TFunction<void()> Then);
	void StartMatch();
	/** one 60 Hz menu frame with a pad word per player: every screen listens to pad 1, the character select and TITLE SELECT to
	 *  all of them. False when the screen has handed over (match started) */
	bool MenuFrame(TConstArrayView<uint16> Pads);
	bool RunFrame(TConstArrayView<uint16> Pads);
};
