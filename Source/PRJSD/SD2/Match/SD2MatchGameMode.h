// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Engine/StreamableManager.h"
#include "SD2/Arena/SD2Arena.h"
#include "SD2/Match/SD2CrowdSigns.h"
#include "SD2/Match/SD2Match.h"
#include "SD2/Match/SD2MatchEnding.h"
#include "SD2/Match/SD2MatchSetup.h"
#include "SD2/Match/Types/Continuous/SD2ContinuousMatch.h"
#include "SD2/Core/SD2SceneGate.h"
#include "SD2/AI/SD2CpuController.h"
#include "SD2/Arena/SD2Backstage.h"
#include "SD2/HUD/SD2PauseMenu.h"
#include "SD2/Input/SD2Pads.h"
#include "SD2/Wrestler/SD2ObjectPass.h"
#include "SD2MatchGameMode.generated.h"

class ASD2Wrestler;
class ASD2MatchCamera;
class ASD2Venue;
class ASD2PropActor;
class USD2ArenaData;
class USD2EntranceShow;
class USD2ItemData;
class USD2MatchFeature;
class USD2WrestlerData;
class USoundBase;

/**
 *  A match, from the entrances to the winner's pose: puts the wrestlers, the arena and the match type's items into the level,
 *  steps everything at the game's 30 Hz and ends the match. What is special about a kind of match is not in here: the match
 *  type (USD2MatchTypeData) has the rules and the features (USD2MatchFeature), and this class calls them.
 */
UCLASS()
class ASD2MatchGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:

	ASD2MatchGameMode();

	virtual void StartPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Game logic rate (fixed step; the presentation interpolates between steps) */
	UPROPERTY(EditAnywhere, Category="SD2|Timing", meta=(ClampMin=1))
	float TickRate = 30.0f;

	/** Longest real frame the clock accepts (s): a longer stall is not made up */
	UPROPERTY(EditAnywhere, Category="SD2|Timing", meta=(ClampMin=0.01))
	float MaxFrameSeconds = 0.1f;

	/** Most game steps run in one rendered frame; any backlog beyond is dropped, never replayed fast */
	UPROPERTY(EditAnywhere, Category="SD2|Timing", meta=(ClampMin=1))
	int32 MaxStepsPerFrame = 3;

	/** Pause the match while the game window is in the background (alt-tab) */
	UPROPERTY(EditAnywhere, Category="SD2|Timing")
	bool bPauseWhenUnfocused = true;

	/** The glTF import faces the wrestlers along local +Y; turn them to the game's facing 0 (PS1 -Z) */
	UPROPERTY(EditAnywhere, Category="SD2")
	float MeshYawOffset = 90.0f;

	UPROPERTY(EditAnywhere, Category="SD2")
	bool bCameraDebug = false;

	/** draw the SmackDown! 2 HUD */
	UPROPERTY(EditAnywhere, Category="SD2")
	bool bShowHud = true;

	/** the music bus (XA): entrance music, the in-match GAME track, the victory theme (BGM option ~ unity at default) */
	UPROPERTY(EditAnywhere, Category="SD2|Audio", meta=(ClampMin=0))
	float MusicVolume = 1.0f;

	/** the track that plays (0x80080903): 1 = the first of the sound bank's MatchMusic. The match starts with its setup's */
	int32 GameTrack = 0;

	UPROPERTY(EditAnywhere, Category="SD2")
	bool bConstrainTo4By3 = false;

	/** the entrances before the bell */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SD2|Presentation")
	TObjectPtr<USD2EntranceShow> EntranceShow;

	/** how well the CPUs play (0x80080E5C, 0..2: row 8 * difficulty of the AI's roll table): the OPTIONS' DIFFICULTY, or what
	 *  the match type says */
	int32 CpuDifficulty = 1;

	/** the computer drives every wrestler, whatever the match setup says; also -SD2CpuVsCpu on the command line */
	UPROPERTY(EditAnywhere, Category="SD2|CPU")
	bool bCpuVsCpu = false;

protected:

	/** the pads as the match reads them; whose is whose stands in the fighters (PadIndex). PadOfPlace: which one each place has */
	FSD2MatchPads Pads;
	TArray<int32> PadOfPlace;
	/** the head of a game frame: the pads are read */
	void PollPads();
	/** no game frame is run (black, NOW LOADING): what is pressed meanwhile is lost, as nobody reads the pads */
	void ForgetPads();
	/** somebody drives this man: his place's pad, and whether a player has it */
	void GivePad(struct FSD2Fighter& Fighter, bool bPlayer);

	/** the wrestlers of the match in the order of their places, without gaps (a place can be empty: WrestlerInSlot) */
	UPROPERTY(Transient)
	TArray<TObjectPtr<ASD2Wrestler>> SpawnedWrestlers;

	UPROPERTY(Transient)
	TObjectPtr<ASD2Venue> Venue;

	/** the match area the wrestlers collide with (from the level's boundary volumes) */
	FSD2Arena Arena;

public:
	/** the match being played: its type and what the players chose, who takes part (by place, SD2's setup slots 0x80096314)
	 *  and this match's own copies of the type's features */
	UPROPERTY(Transient)
	FSD2MatchRuleSetup MatchSetup;
	UPROPERTY(Transient)
	TArray<FSD2MatchEntrant> Entrants;
	UPROPERTY(Transient)
	TArray<TObjectPtr<USD2MatchFeature>> Features;

	/** the feature of a class, null if this match does not have it */
	template <class T>
	T* FindFeature() const
	{
		for (const TObjectPtr<USD2MatchFeature>& F : Features)
		{
			if (T* Found = Cast<T>(F.Get()))
			{
				return Found;
			}
		}
		return nullptr;
	}

	/** who has a place, null if it is empty */
	const FSD2MatchEntrant* FindEntrant(int32 Slot) const { return Entrants.IsValidIndex(Slot) && Entrants[Slot].IsFilled() ? &Entrants[Slot] : nullptr; }
	ASD2Wrestler* WrestlerInSlot(int32 Slot) const;
	/** 0x80080658: the wrestlers by place, null where one is empty */
	TArray<struct FSD2Fighter*> FightersBySlot() const;

	/** the stage shown now has a ring (0x80080900 < 3) */
	bool HasRing() const;
	/** its data asset */
	const USD2ArenaData* GetArenaData() const { return ArenaData; }

	/** RAND(): everybody in the match draws from the same numbers */
	FSD2Rng& GetRng() { return AiShared.Rng; }

	/** the pads as this game frame reads them, and which one each place has (setup +3) */
	const FSD2MatchPads& GetPads() const { return Pads; }
	TArray<int32>& GetPadOfPlace() { return PadOfPlace; }

	/** how many game frames the match has been on where it is now, this one too. (SD2 counts the first ten backwards, gp+0xE4: until then nobody
	 *  runs in and the pause menu does not open) */
	int32 GetFramesHere() const { return FramesHere; }

	/** the pause menu; and what is to be shown of it between its last two frames */
	const FSD2PauseMenu& GetPauseMenu() const { return PauseMenu; }
	float GetPauseAlpha() const;

	/** somebody new comes into the running match and takes a place there; his music plays (SD2MatchArrivals.cpp) */
	void BringIn(int32 Slot, const USD2WrestlerData* Who, const struct FSD2Arrival& Arrival, int32 StartSpecials, int32 MaxSpecials);
	/** who comes in next, null if nobody does: he is loaded while the match goes on */
	void LoadAhead(const USD2WrestlerData* Who);
	/** the music fades out; the match's track starts anew so many game frames later */
	void FadeMusic(int32 StaysOff);
	/** a sound of the match itself (a number of the sound bank; 100 = as it was recorded) */
	void PlayMatchSound(int32 Id, int32 Volume);
	class USD2SoundSubsystem* GetSounds() const;

	/** puts an item into the match (FUN_800172A4). Slot: its place among the match's eight, what is there already goes; -1: the first
	 *  free one */
	ASD2PropActor* SpawnItem(const USD2ItemData* Item, FIntPoint Spot, int32 Slot = INDEX_NONE);
	void AddItem(ASD2PropActor* Item, int32 Slot = INDEX_NONE);
	void RemoveItem(ASD2PropActor* Item);
	/** every thing of the match, in the order they were made */
	const TArray<FSD2Prop*>& GetThings() const { return PropLogic; }
	/** the thing in a place (0x80080668), null if it is empty */
	FSD2Prop* ThingInSlot(int32 Slot) const;
	/** a new thing in the running match: it falls from there. Slot -1: the first free one of the match's four; false: there is none */
	bool MakeThing(int32 Type, const FVector& At, int32 Slot = INDEX_NONE);
	/** a car drives through on the free place Slot (FUN_80032888); false: the last one is still there */
	bool SendCar(int32 Type, const FVector& At, int32 Slot);

	/** connects a wrestler with the match: the arena, the rules, the items, the ring, the referee, the other wrestlers and
	 *  the match's features. Once more after somebody else took his place (ASD2Wrestler::Setup makes the fighter anew) */
	void WireWrestler(ASD2Wrestler& Wrestler);

	/** match rules and the referee (pin count, kick-outs, the result) */
	FSD2MatchRules Rules;
	FSD2Referee Referee;
	/** the order of a game frame, and what the game remembers of it from one to the next */
	FSD2ObjectPass ObjectPass;
	/** IRON MAN / TIME LIMIT TITLE / SLOBBER KNOCKER (rule CB): falls / wins, the in-match fall message, CC's next-opponent
	 *  countdown (SD2ContinuousMatch.h, SD2MatchContinuous.cpp; RE/ironman_slobberknocker_findings.md) */
	FSD2ContinuousMatch Continuous;
	/** how the match ends: the message, the winners' screen */
	FSD2MatchEnding Ending;

	/** probes: the bell clock (0x8008BD90) */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugSetMatchClock(int32 Frames) { Referee.Clock = Frames; }
	/** probes: "<entrance, curtain, stage, pause, match, message, winners, over> frame n clock c result r winner w" */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	FString GetFlowState() const;
	/** probes: what this match has taken from its setup and from the OPTIONS */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	FString GetSetupState() const;
	/** probes: who is in the match: "place name pad p (player) role r side s stock n/m titles t, ..." */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	FString GetMenState() const;
	/** probes: the next man who stands against the one at this place is pinned by him now (ASD2Wrestler::DebugDecide). His place, -1 = there is none left */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	int32 DebugBeatNext(int32 Winner);
	/** probes: "falls a b c d msg m kind k loading l phase p result r winner w clock c" */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	FString GetContinuousState() const;

	/** the AI's game globals (the shared LCG every fighter and CPU draws from, the match tick, rules, referee) */
	FSD2AiShared AiShared;

	/** one AI controller (Blackboard + Behavior Tree over SD2's AI) per wrestler, in slot order */
	UPROPERTY(Transient)
	TArray<TObjectPtr<class ASD2AIController>> CpuControllers;

	const TArray<TObjectPtr<ASD2Wrestler>>& GetWrestlers() const { return SpawnedWrestlers; }

	/** an entrance is on screen: the HUD shows only its name plate and the fade */
	bool IsInEntrance() const;
	/** black over the whole screen, 0..1 (after each entrance and at the end of the match; 1 while the next scene is not ready) */
	float GetScreenFade() const;

	UPROPERTY(Transient)
	TObjectPtr<class USD2HudWidget> Hud;

	/** the match's items (0x80080668), its own first, then the stage's or the level's: stepped after the wrestlers */
	UPROPERTY(Transient)
	TArray<TObjectPtr<ASD2PropActor>> PropActors;
	bool bMenAreThere = false;             // the stage and its own things are up, what is made now comes after the men
	TArray<struct FSD2Prop*> PropLogic;
	/** what men have thrown off in their finishers and is still on its way */
	UPROPERTY(Transient)
	TArray<TObjectPtr<class ASD2ThrownOffActor>> ThrownOff;
	void TickThrownOff();

	// ---- the stage (0x80080900; RE/arena_findings.md 10 / 11): built from its USD2ArenaData
	/** the stage shown now (0x80080900) and the MATS ring skin */
	int32 CurrentStage = 0;
	int32 CurrentMat = 0;
	/** DAT_80080E47 (= 0x80080901 at the load): the home arena / show type; picks STG files 10 / 11 (texture variants) and
	 *  the stage the match returns to at the end */
	int32 HomeArena = 0;
	/** the locked arenas can be reached (DAT_80093886 & 1, set in SD2's SEASON; here USD2ArenaCatalog::IsUnlocked): the 1ST BASEMENT's
	 *  exit to RESTAURANT 2 is open and looks like it */
	bool bUnlocked = false;
	/** DAT_80080E4C: the arenas whose weak wall is broken through in this match */
	TSet<int32> BrokenWalls;
	/** the weak wall of the area they are in breaks (FUN_80033510): its look, the way through it */
	void BreakWall();
	/** the signs the crowd holds up */
	UPROPERTY(Transient)
	FSD2CrowdSigns CrowdSigns;
	/** builds the stage from its data asset as StartPlay does: boundary / obstacle volumes -> Arena, the stage's placed
	 *  props (registered in PropActors / PropLogic), the ring shown or hidden (+ its look), the venue;
	 *  rewires the fighters' Arena / Props. Call TearDownStage first when a stage is already up */
	void BuildStage(int32 Stage, int32 Mat, bool bWaitForLoad = true);
	/** destroys what the stage built (venue, its placed props, its volumes); wrestlers, referee, camera, HUD, the ring sim
	 *  and the match's own items stay */
	void TearDownStage();
	/** the DINER jukebox (spawner 0x11, SD2StageObjects): the next GAME track (5 -> 1), restarted */
	void StageNextMusic();

	// ---- backstage exits (C0 = Rules.bExits; SD2Backstage.h/.cpp, RE/arena_findings.md 11.5)
	/** FUN_800341D0: the current stage's exit triggers (none without C0): with the stage, and again when its weak wall breaks */
	void BuildExits();
	/** DAT_80080E40 / E38 / E3C: change to Dest after this game frame, the wrestlers around ArrivePsx (x, y, z) */
	void RequestStageChange(int32 Dest, FIntVector ArrivePsx);
	/** FUN_80017A40 itself (no fade): tear down, build Dest, place the wrestlers around PendingArrive, A5 = its floor.
	 *  bWaitForLoad: finish the editor's compiles / texture streaming before returning (else the caller waits for SceneGate) */
	void ChangeStage(int32 Dest, bool bWaitForLoad = true);
	/** match start in an area without a ring: they stand on its floor, two men where the arena wants them */
	void ApplyStageStart();
	const TArray<FSD2ExitTrigger>& GetExitTriggers() const { return ExitTriggers; }
	TArray<FSD2ExitTrigger> ExitTriggers;
	int32 PendingStage = -1;                 // DAT_80080E40 (-1 = none)
	FIntVector PendingArrive = FIntVector::ZeroValue;
	/** least vblanks the NOW LOADING screen stays up after the fade's 30 + 2. The PS1 reads the stage from the CD there: the
	 *  recomp shows the new stage 356..376 vblanks after the push (RE/work/backstage/C/change_s0, change_s3) = 334 here. The
	 *  port streams every stage an exit leads to while the match plays (PreloadExitStages), so by default the box stays
	 *  only until the new stage is built and drawn (presentation; no game frame runs meanwhile either way) */
	UPROPERTY(EditAnywhere, Category="SD2|Timing", meta=(ClampMin=0))
	int32 StageLoadVblanks = 0;
	/** longest the NOW LOADING screen waits for a stage's streaming / shaders before it goes on regardless (s) */
	UPROPERTY(EditAnywhere, Category="SD2|Timing", meta=(ClampMin=0.5))
	float StageLoadTimeout = 8.0f;
	/** async loads (UAssetManager's FStreamableManager) of every asset of the current stage, the home arena and each stage
	 *  an exit leads to; started when the exits are built, others released. A change waits for its stage's load */
	void PreloadExitStages();
	void PreloadStage(int32 Stage);
	bool IsStagePreloaded(int32 Stage) const;
	TMap<int32, TSharedPtr<FStreamableHandle>> StagePreloads;
	/** testing: the stage changes so far (dest stages) */
	TArray<int32> StageChangeLog;
	/** Testing: "stage S pending P changing C | trigger (x, z) side -> dest arrive (x, y, z) armed both any | ..." */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	FString DebugExitState() const;
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	int32 GetCurrentStage() const { return CurrentStage; }
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	bool IsChangingStage() const { return StageChangeVblank >= 0 || PendingStage >= 0; }
	/** Testing: a stage's breakable wall broken (DAT_80080E4C bit) and the exits rebuilt (FUN_80033510's tail) */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugBreakWall(int32 Stage) { BrokenWalls.Add(Stage); BuildExits(); }
	/** Testing: what trigger i writes when it fires (the recomp capture's DAT_80080E40 / E38 / E3C poke) */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugFireExit(int32 i) { if (ExitTriggers.IsValidIndex(i)) { RequestStageChange(ExitTriggers[i].Dest, ExitTriggers[i].Arrive); } }
protected:
	void TickExits();
	/** the fade / NOW LOADING / change in progress; true while it holds the match */
	bool TickStageChange(float DeltaSeconds);
	int32 StageChangeVblank = -1;
	float StageChangeClock = 0.0f;
	/** the new stage is built (behind the box) */
	bool bStageChangeBuilt = false;
	/** the change is the end-of-match return to the home arena (no C0 needed, the GAME track stays off) */
	bool bHomeReturn = false;
	UPROPERTY(Transient)
	TArray<TObjectPtr<class ASD2ExitArrow>> ExitArrows;
	UPROPERTY(Transient)
	TObjectPtr<class USD2StageLoadWidget> LoadWidget;
public:
	/** Testing: TearDownStage + BuildStage(Stage, CurrentMat) now (the venue swap only: no wrestler moves) */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugRebuildStage(int32 Stage) { TearDownStage(); BuildStage(Stage, CurrentMat); }
	ASD2Venue* GetVenue() const { return Venue; }
	const FSD2Arena& GetArena() const { return Arena; }
protected:

	UPROPERTY(Transient)
	TObjectPtr<ASD2MatchCamera> MatchCamera;

	UPROPERTY(Transient)
	TObjectPtr<class ASD2Ring> Ring;

	/** the option PLAYER'S INDICATOR */
	UPROPERTY(Transient)
	TObjectPtr<class ASD2Indicators> Indicators;

	/** the actors BuildStage spawned (props, boundary / obstacle volumes), destroyed by TearDownStage */
	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> StageActors;
	/** the area's objects, null if it has none */
	UPROPERTY(Transient)
	TObjectPtr<class ASD2StageObjectsActor> StageObjects;
	void BuildStageArea(const class USD2ArenaData* Data);
	void BuildStageProps(const class USD2ArenaData* Data);
	void WireThing(FSD2Prop& Thing);
	void BuildStageLook(const class USD2ArenaData* Data, int32 Mat);
	void ShowSigns();
	/** end of BuildStage: the editor's async texture / shader / mesh compiles of the new stage finished, textures streamed
	 *  (bWait), or only asked for (the stage change waits for them behind NOW LOADING) */
	void FinishStageLoad(bool bWait = true);
	/** assets the match first uses mid-play (exit arrows, stage effects, crowd beds, the GAME track, victory themes): loaded
	 *  behind the curtain and held, so no frame of the match loads a package (each one was a visible hitch) */
	void PreloadMatchAssets();
	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> MatchAssets;

	// ---- the match start, in this order
	void SeedRandom();
	/** the subsystem's choice (or the default match) -> MatchSetup, Entrants, Rules, Features */
	void ReadMatchSetup();
	void SpawnWrestlers();
	/** the arena, the match's items, the ring; the wrestlers are wired to them */
	void BuildMatchStage();
	/** the camera, the players, the HUD, the crowd */
	void StartPresentation();
	/** the current stage (0x80080900) is told to everything that asks for it */
	void SetCurrentStage(int32 Stage, const USD2ArenaData* Data);
	UPROPERTY(Transient)
	TObjectPtr<const USD2ArenaData> ArenaData;

	float Accumulator = 0.0f;
	bool bHeadlessRun = false;

	/** everything that is seen of the match, so far between its last two game frames */
	void Present(float Alpha);

	// ---- the pause menu (FUN_80015470; SD2MatchPause.cpp)
	FSD2PauseMenu PauseMenu;
	int32 FramesHere = 0;
	/** the frame the menu has come up in goes on: its head is done */
	bool bFrameGoesOn = false;
	UPROPERTY(Transient)
	TObjectPtr<USD2PauseWidget> PauseWidget;
	/** at the head of a game frame, behind the pads and those who run in: does somebody want it now? Then everything holds still */
	bool OpenPauseMenu();
	/** instead of the match, as long as the menu is there */
	void TickPauseMenu(float DeltaSeconds);
	void ClosePauseMenu();
	/** what the men know of the options (DA_SD2_Game, OPTIONS and pause menu) */
	void TakeOptions();

	/** a package loaded synchronously while the match plays (a hitch): logged so it can be preloaded instead */
	void OnSyncLoadPackage(const FString& PackageName);
	FDelegateHandle SyncLoadHandle;

	// ---- the end of the match (FUN_800199CC; USD2MatchEndData)
	/** behind the objects of every game frame: the next opponent, the message over a match that goes on, the decision */
	void TickMatchFlow();
	/** nobody goes on after this decision (LAB_8001A280) */
	void EndMatch();
	/** the head of every game frame: what is over makes room for the next thing. False: no game frame now */
	bool StepEnding();
	/** LAB_8001A3A4: what the match counts as after its message; who poses, if anybody */
	void FinishMessage();
	void BeginWinnerScreen();
	/** FUN_800171BC: everything goes quiet and black, then the menus */
	void LeaveMatch();
	void TickLeaving(float DeltaSeconds);
	float LeaveTime = 0.0f;
	FSD2DecisionBell Bell;
	/** what is newly pressed on pad 1 in this game frame */
	uint16 GetPressedOnFirstPad() const;

	// ---- the entrances (EXE/0000, before the match is on), then the bell
	/** who comes out with whom is decided by FSD2EntrancePlanner, USD2EntranceShow plays it */
	void StartEntrances();
	/** what is newly pressed on pad 1 and on every player's pad, read now */
	uint16 PollPlayersPads();
	/** the match program starts (FUN_800199CC): the CPUs, the features, the bell once the arena can be shown */
	void StartMatchAfterEntrances(bool bHadEntrances);
	/** black before the bell, until the arena is ready (the match loads on a black screen) */
	bool bBellCurtain = false;
	float CurtainTime = 0.0f;
	void TickBellCurtain(float DeltaSeconds, bool bPaused);
	/** a scene begins: its first game frame comes now, nothing is seen of how it was made */
	void ShowFirstFrame();
	/** when a scene that has just been built can be shown: the arena before the bell, a new stage behind NOW LOADING */
	FSD2SceneGate SceneGate;

	// ---- match audio: the GAME track, the crowd, the victory theme
	FSD2Crowd Crowd;
	bool bAudioPaused = false;
	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> GameMusic;
	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> VictoryMusic;
	/** the music of the man who has just come in, in place of the match's */
	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> EntrantMusic;
	/** game frames the match's track still stays off after a fade */
	int32 MusicRest = 0;
	/** the match's track (GameTrack) from its start */
	void StartGameMusic();
	/** of whatever plays */
	void SetMusicVolume(float Volume);
	TSharedPtr<FStreamableHandle> NextManLoad;

	// ---- CB / CC (SD2MatchContinuous.cpp)
	/** StartPlay, after the rules: the referee hook; CC: the opponent slot's character (FUN_800166C0 -> FUN_800165BC), the
	 *  CPU difficulty of the match type */
	void PrepareContinuousMatch();
	/** FUN_800165BC: CC's next opponent, anybody of the roster who was not in yet; null when there is nobody */
	const USD2WrestlerData* DrawOpponent();
	/** the referee's decision is one more fall and the match goes on */
	void ScoreFall();
	/** CC: the next opponent takes slot 1 */
	void ReplaceOpponent();
	/** the bell and the GAME track (FUN_800199CC match start) */
	void StartMatchAudio();
	/** every match frame: the crowd and its noise; the GAME track restarts if it stopped */
	void TickMatchAudio();
	void TickCrowd();
	void PauseAudio(bool bPause);
	/** FUN_800186A0: the winner's theme plays once in place of the GAME track */
	void PlayVictoryTheme(const ASD2Wrestler* Winner);
	/** track 1, 2, ... of the sound bank's music */
	static USoundBase* LoadMatchMusic(int32 Track);

	/** every wrestler gets an AI controller (FUN_8005278C), a player's too: it waits until the player does not drive him */
	void SetupCpus();
};
