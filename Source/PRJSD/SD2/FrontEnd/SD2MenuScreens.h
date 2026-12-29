// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/FrontEnd/SD2MenuCommon.h"
#include "SD2/Core/SD2Rng.h"
#include "SD2MenuScreens.generated.h"

/**
 *  The EXE/0001 menus before the character select (RE/menu_screens_findings.md):
 *    MAIN MENU and EXHIBITION, the "drum" menus (FUN_800ab264 / FUN_800ab528 / FUN_800ab9e8): one item in big font 0
 *      in the middle, the neighbours rolling in from above / below 22 px a frame, after-images, up / down arrows;
 *    the SPECIAL wheel (FUN_800ad9b0 / FUN_800adc18, items FUN_800ae078 / FUN_800ae2d8): ten orbs on a ring, the chosen
 *      one in the middle with its name typed in;
 *    the list menus (FUN_800abffc / FUN_800ac6f4 / FUN_800acf0c): the manager list (NO MANAGER / WITH MANAGER) and the
 *      player list (1P vs COM / 1P vs 2P / COM vs COM);
 *    the vertical screen-name header with its falling letters (FUN_800a9ed8 / FUN_800aa108 / FUN_800aa134);
 *    the screen flow (FUN_800a9a70 + the main loop's MAIN MENU state): the way through the menu assets, the cursor kept
 *      per menu (0x800F70C0), Triangle back to the menu before (0x800F70F4).
 *  What the menus offer comes from the menu assets (USD2MatchMenu, from USD2GameData::MainMenu on) and the match types they
 *  lead to. Each screen is plain logic that emits the PS1 primitives of each 60 Hz menu frame, like the matchup screens.
 */

/** a line of a drum or wheel menu */
struct FSD2FlowItem
{
	int32 Flags = 0;            // 1: name shown as "???" (locked), 4: not available (drawn 0x202020, Cross = sound 0x5C)
	FString Name;
	FString Header;             // drum: the new name along the side when it is chosen (empty: it stays)
	bool bOwnScreen = false;    // drum: it leads out of the menus (OPTIONS), the star closes behind it
	UTexture2D* Label = nullptr;   // wheel: its picture
	FIntPoint Place = FIntPoint::ZeroValue;   // wheel: its ball
};

/** a line of a list menu */
struct FSD2ListItem
{
	int32 Flags = 0;            // 1, 4: as above. 8: when it is chosen its screen has something to ask first (FSD2ListMenu::EPhase::Asks)
	FString Name;
};

/** a line of the player list */
struct FSD2ModeItem
{
	int32 Flags = 0;
	FString Label1, Label2;
};

/** the falling-letter header (FUN_800a9ed8): letters drop from above, faster and faster, onto the name growing up the left
 *  side; Busy while a letter is falling */
class PRJSD_API FSD2MenuHeaderObj : public FSD2MenuObject
{
public:
	FString Full, Shown;
	int32 Count = 0;            // +0x1C letters placed
	int32 FallY = 0;            // +0x28
	int32 Speed = 0;            // +0x2C
	int32 Frame = 0;            // +0x0C
	TCHAR Falling = 0;          // +0x10
	/** letters, place and colour when it isn't the name of a menu (USD2FrontEndData::Background) */
	const FSD2MenuTextLook* Own = nullptr;
	FSD2MenuHeaderObj() { Prio = 7; }
	void Start(const FSD2MenuBackgroundLook& Look, const FString& S);
	bool Busy() const { return Falling != 0; }
	virtual void Update(FSD2MenuWorld& Wd) override;
	virtual void Draw(FSD2MenuWorld& Wd) override;
};

/** an after-image of an entry of the drum (FUN_800a9118 / FUN_800a9204): its brightness goes by its age */
class PRJSD_API FSD2MenuGhostText : public FSD2MenuObject
{
public:
	FString S;
	int32 X = 0, Y = 0;
	int32 Level = 0;            // +0x10: how bright the entry was
	int32 Age = 0;
	FSD2MenuGhostText() { Prio = 7; }
	virtual void Update(FSD2MenuWorld& Wd) override;
	virtual void Draw(FSD2MenuWorld& Wd) override;
};

/** a SPECIAL wheel item (FUN_800ae078, update FUN_800ae2d8; positions are floats like SD2's soft-float code) */
class PRJSD_API FSD2WheelItem : public FSD2MenuObject
{
public:
	const FSD2WheelLook* Look = nullptr;
	int32 Flags = 0;
	FString Name;
	float CurX = 0.0f, CurY = 0.0f, TgtX = 0.0f, TgtY = 0.0f;   // +0x20 / +0x24 / +0x28 / +0x2C
	FIntPoint Ring = FIntPoint::ZeroValue;
	int32 Frame = 0;            // +0x0C
	int32 Delay = 0;            // +0x34
	int32 Bob = 0;              // +0x38
	int32 FadeSpeed = 0;        // +0x3C
	int32 Level = 0;            // +0x40
	int32 Typed = 0;            // +0x44
	TSharedPtr<FSD2MenuSprite> Glow, Orb, Label;
	FSD2WheelItem() { Prio = 6; }
	bool AtTarget() const { return CurX == TgtX && CurY == TgtY; }
	bool GoesToTheMiddle() const { return TgtX == float(Look->Middle.X) && TgtY == float(Look->Middle.Y); }
	void Select();
	void Deselect();
	void FlyOut();
	virtual void Update(FSD2MenuWorld& Wd) override;

private:
	void SetTarget(FIntPoint To) { TgtX = float(To.X); TgtY = float(To.Y); Bob = Typed = 0; }
	void PutBall(int32 X, int32 Y);
};

/** the first-open transition (FUN_800a5cdc -> FUN_800c6900 / draw FUN_800c662c): black triangles (each split 3 times into 64)
 *  whose inner tips move out from the centre while the star turns; the menu shows through the growing hole. The first time a
 *  menu opens after EXE/0001 loads (boot, back from a match). Closing (EXE/0010 FUN_800b08f0) they come together again, still turning
 *  the same way, and then all is black. */
class PRJSD_API FSD2MenuIris : public FSD2MenuObject
{
public:
	int32 T = 0;
	bool bCloses = false;
	FSD2MenuIris() { Prio = 7; }
	virtual void Update(FSD2MenuWorld& Wd) override { ++T; }
	virtual void Draw(FSD2MenuWorld& Wd) override;
};

/** the common state of the EXE/0001 screens: background, header, pad, sounds, the random byte table */
struct PRJSD_API FSD2MenuContext
{
	const FSD2MenuArt* Art = nullptr;
	FSD2MenuBackground* Bg = nullptr;
	FSD2MenuWorld World;
	FSD2MenuPad Pad;
	FSD2MenuShot Shot;
	TArray<ESD2MenuSound> Sounds;
	FSD2Rng* Rng = nullptr;             // the front end's random numbers (0x8010A4A4 / 0x8010DAB8), the game mode has them
	uint16 UnderlineCount = 0;          // uRam8010d708
	/** entries that lead to nothing playable are drawn and refused like SD2's unavailable ones (flag 4); this lifts it, for
	 *  comparisons with the real game */
	bool bAllAvailable = false;
	/** sRam8010d57c: the first-open transition has run since EXE/0001 loaded */
	bool bTransitionDone = false;
	/** what the lists and the ball over their titles look like; null = as in the front end (the season has its own) */
	const FSD2ListLook* ListLook = nullptr;
	const FSD2MenuShotLook* ShotLook = nullptr;

	const FSD2MenusLook& Menus() const { return (*Art)->Menus; }
	const FSD2ListLook& Lists() const { return ListLook ? *ListLook : Menus().List; }
	uint8 Rand() { return Rng ? Rng->Next() : 0; }
	void Play(ESD2MenuSound Id) { Sounds.Add(Id); }
	/** FUN_800aac88: the ball that shoots through the heading, and its sound */
	void Shoot();
	/** FUN_800aadd8: the pulsing underline under the cursor row (counter uRam8010d708) */
	void Underline(FSD2MenuCanvas& C, int32 Y);
	/** the same on a screen with rows of its own; Speed: how far it pulses in a frame */
	void Underline(FSD2MenuCanvas& C, const FSD2MenuBarLook& Look, int32 Speed, int32 Y);
	/** what an entry is called on the screen */
	FString NameOf(int32 Flags, const FString& Name) const { return (Flags & 1) ? Menus().Locked : Name; }
};

/** MAIN MENU / EXHIBITION */
class PRJSD_API FSD2DrumMenu
{
public:
	/** Leaving: out of the menus, behind the closing star */
	enum class EPhase : uint8 { Transition, Intro, Main, Outro, Leaving, Finished };
	EPhase Phase = EPhase::Finished;
	int32 PhaseFrame = 0;
	TArray<FSD2FlowItem> Items;
	bool bMain = false;                 // the first menu: no Triangle, X prompt only
	int32 Cursor = 0;                    // +0x1C
	int32 Dir = 0;                       // +0x10 (+1 Up, -1 Down)
	int32 Offset = 0;                    // +0x14 (frames into the roll)
	int32 N = 0;                         // +0x18 (intro / outro slide: frames from the middle)
	int32 Frame = 0;                     // +0x24
	int32 Result = 0;                    // SD2Pad::Cross or Triangle
	FString BackHeader;                  // the name along the side when Triangle leaves (empty: it stays)
	FString NextHeader;                  // the header the outro spells (empty: none)
	TOptional<FColor> ArrowColour;       // other arrows than those of the look
	TSharedPtr<FSD2MenuHeaderObj> HeaderObj;
	TSharedPtr<FSD2MenuIris> Iris;

	void Begin(FSD2MenuContext& Ctx, const TArray<FSD2FlowItem>& InItems, bool bMainMenu, const FString& BgHeader, int32 InCursor);
	void Tick(FSD2MenuContext& Ctx, FSD2MenuCanvas& C);
	FString DebugState() const;

private:
	TSharedPtr<FSD2MenuSprite> Up, Down;
	FColor GetArrowColour(const FSD2MenuContext& Ctx) const;
	void Draw(FSD2MenuContext& Ctx, FSD2MenuCanvas& C);
	void Leave(FSD2MenuContext& Ctx);
};

/** a list menu or the player list; the season's first menu and its ENTER PLAYERS, too */
class PRJSD_API FSD2ListMenu
{
public:
	/** Asks: it is away while whoever has the list asks something, then it leaves (Leave) or is there again (Stay) */
	enum class EPhase : uint8 { Intro, Main, Outro, Finished, Asks };
	EPhase Phase = EPhase::Finished;
	int32 PhaseFrame = 0;
	TArray<FSD2ListItem> Items;          // a menu's lines
	TArray<FSD2ModeItem> Modes;          // the player list's lines
	bool bModes = false;                 // +0x3C: it is the player list
	int32 Cursor = 0;                    // +0x4C
	int32 N = 0;                         // +0x48
	int32 Frame = 0;                     // +0x54
	int32 Result = 0;
	int32 Count = 0;                     // +0x50
	FString TypeName;                    // the header, empty = none
	UTexture2D* Picture = nullptr;       // DAT_8010d738: the player list's picture
	int32 LabelRef = 0;                  // the line of the player list whose first label sets the second column
	bool bNoWayBack = false;             // Triangle is refused
	FString FallingName;                 // its letters fall down the left side while the lines come in, and these wait for the last one
	FString Note;                        // stands beside the lines while they are in their places
	const FSD2MenuTextLook* NoteLook = nullptr;

	void Begin(FSD2MenuContext& Ctx, const FString& SideHeader, int32 InCursor);
	void Tick(FSD2MenuContext& Ctx, FSD2MenuCanvas& C);
	/** the question is answered: it goes away after so many more frames; or it waits for the buttons again */
	void Leave(int32 After);
	void Stay();
	int32 Flags(int32 i) const { return bModes ? (Modes.IsValidIndex(i) ? Modes[i].Flags : 0) : (Items.IsValidIndex(i) ? Items[i].Flags : 0); }
	FString DebugState() const;

private:
	TArray<TSharedPtr<FSD2MenuSprite>> Bullets;
	TSharedPtr<FSD2MenuSprite> Glow, Sprite;
	TSharedPtr<FSD2MenuHeaderObj> Letters;
	void Show(bool bVisible);
	void Frame1(FSD2MenuContext& Ctx, FSD2MenuCanvas& C);
	void Go(FSD2MenuContext& Ctx, int32 By);
};

/** a wheel menu (SPECIAL) */
class PRJSD_API FSD2SpecialWheel
{
public:
	enum class EPhase : uint8 { Intro, Main, Outro, Finished };
	EPhase Phase = EPhase::Finished;
	int32 PhaseFrame = 0;
	TArray<FSD2FlowItem> Items;
	FString Title;
	TArray<TSharedPtr<FSD2WheelItem>> Objs;
	int32 Cursor = 0;                    // +0x34
	int32 Result = 0;

	void Begin(FSD2MenuContext& Ctx, const TArray<FSD2FlowItem>& InItems, int32 InCursor);
	void Tick(FSD2MenuContext& Ctx, FSD2MenuCanvas& C);
	FString DebugState() const;

private:
	void Go(int32 To);
};

/** the SLOBBER KNOCKER records screen (screen 0x17: ctor FUN_800ad32c, run FUN_800ad4d4, frame FUN_800ad474 = header
 *  FUN_800ad6c4 + rows FUN_800ad794): the best results "1st 20: Stone Cold", rows closing in / drifting apart like the list
 *  menus; Cross on to the one-panel character select (0xE), Triangle back to the wheel */
class PRJSD_API FSD2RecordsScreen
{
public:
	enum class EPhase : uint8 { Intro, Main, Outro, Finished };
	EPhase Phase = EPhase::Finished;
	int32 PhaseFrame = 0;
	int32 N = 0;                         // +0x10
	int32 Frame = 0;                     // +0x1C
	int32 Result = 0;
	FString TypeName;                    // the header
	TArray<FSD2MatchRecord> Records;     // the save's 0x80093863
	TArray<FString> Names;               // who that was (FUN_800b6d10)

	void Begin(FSD2MenuContext& Ctx, const FString& SideHeader);
	void Tick(FSD2MenuContext& Ctx, FSD2MenuCanvas& C);
	FString DebugState() const;

private:
	void Frame1(FSD2MenuContext& Ctx, FSD2MenuCanvas& C);
};

/**
 *  The way through the menus (FUN_800a9a70 and the main loop's MAIN MENU state 7): from the game's main menu (a menu asset)
 *  through its entries to a match type, that type's player list (or its records) and on to the character select, which the
 *  front-end game mode runs, as it does the screens that are no menus (OPTIONS). Path holds the screens passed; Triangle goes back
 *  along it.
 */
class PRJSD_API FSD2MenuFlow
{
public:
	/** Closes: the star closes over a part of the menus, Closed: it is left (BeginPart) */
	enum class EScreen : uint8 { None, Drum, List, Wheel, Players, Records, CharSelect, Own, Closes, Closed };

	/** a screen on the way: a menu, the player list / records / character select of a match type, or a screen of its own */
	struct FStep
	{
		EScreen Screen = EScreen::None;
		const USD2MatchMenu* Menu = nullptr;
		const USD2MatchTypeData* Match = nullptr;
		ESD2MenuScreen Own = ESD2MenuScreen::None;
	};

	/** what the menus chose */
	struct FChoice
	{
		const USD2MatchTypeData* Match = nullptr;
		FString Header;                  // the name over the player list and the character select
		int32 Line = 0;                  // the line of the match type's line-up
		FString Label1, Label2;          // its two labels
		const FSD2LineUp* GetLine() const { return Match && Match->LineUp && Match->LineUp->Lines.IsValidIndex(Line) ? &Match->LineUp->Lines[Line] : nullptr; }
	};

	FSD2MenuContext Ctx;
	EScreen Screen = EScreen::None;
	TArray<FStep> Path;
	FChoice Choice;
	/** the cursor of each menu, kept when it is left with Cross (0x800F70C0); all player lists share one (key null) */
	TMap<const UObject*, int32> Cursors;
	/** the pads that are plugged in, bit n = pad n. FUN_800ac50c: a line of the player list that needs one that is not there can't
	 *  be chosen */
	int32 ConnectedPads = 1;
	/** frames where the console loads the next screen's art and draws nothing (FSD2MenuPauses) */
	int32 HoldFrames = 0;
	FSD2DrumMenu Drum;
	FSD2ListMenu List;
	FSD2SpecialWheel Wheel;
	FSD2RecordsScreen Records;
	/** a menu where something else than the main menu lets a match be made (CREATE A P.P.V.): nothing lies before it */
	struct FPart
	{
		const USD2MatchMenu* Menu = nullptr;
		/** along the side of all of its screens, instead of the menu's own title */
		FString Name;
		FColor ArrowColour = FColor::White;
	};
	/** whether a match can be made now; without it: always. One that can't is dark, and so is a menu where none can */
	TFunction<bool(const USD2MatchTypeData&)> CanBeMade;
	/** the best results of a match type as they are now (USD2MatchSetupSubsystem has them); without it those of a new game */
	TFunction<TArray<FSD2MatchRecord>(const USD2MatchTypeData&)> RecordsOf;
	/** something of the main menu has been chosen: its number, for the next BeginMainMenu */
	TFunction<void(int32)> OnMainMenuChoice;

	void Init(const FSD2MenuArt& Art, FSD2MenuBackground& Bg);
	/** the main loop's state 7: the main menu from its start (after boot, after a match) */
	/** Cursor: the entry it opens on */
	void BeginMainMenu(int32 Cursor = 0);
	/** only a part of the menus, from its first menu */
	void BeginPart(const FPart& InPart);
	/** the part is left: a match has been made, or not (Triangle on its first menu). The star closes, then the screen is Closed */
	void ClosePart();
	/** back to the screen before, its cursor kept (Triangle, also out of the character select) */
	void Back();
	/** straight to the character select of a match, on the way the menus lead there (probes); false: no menu leads to it */
	bool GoToSelect(const USD2MatchTypeData* Match, int32 Line = 0);
	/** to the drum menu a match was chosen from, every cursor where it was but the player list's (a tournament is left) */
	bool GoToDrumOf(const USD2MatchTypeData* Match);
	/** one menu frame; the canvas gets the frame's primitives */
	void Tick(uint16 Held, FSD2MenuCanvas& C);
	FString DebugState() const;
	/** "mainmenu", "exhibition" (a later drum), "manager" (a list), "special" (a wheel), "players", "records", "charselect", "options" */
	FString StageName() const;

private:
	/** Menu = null: these are the whole menus */
	FPart Part;
	TSharedPtr<FSD2MenuIris> Iris;
	int32 IrisFrames = 0;

	void Open(const FStep& Step);
	bool LeadsToAMatch(const FSD2MatchMenuEntry& Entry) const;
	void Choose(const FSD2MatchMenuEntry& Entry);
	void ChooseLine(int32 Line);
	/** the menus that lead from the main menu to a match, empty: none do */
	static TArray<FStep> FindWay(const USD2MatchTypeData* Match);
	/** start the screen at the end of the path */
	void Begin();
	int32 FlagsOf(const USD2MatchMenu& Menu, const FSD2MatchMenuEntry& Entry) const;
	/** the title of the last drum on the way: the name along the side */
	FString SideHeader() const;
	static EScreen ScreenOf(const USD2MatchMenu& Menu);
	int32 LoadingFrames(EScreen From, EScreen To) const;
};

/** the widget of the menus before the character select (runs FSD2MenuFlow at 60 Hz, draws with the front-end art) */
UCLASS()
class PRJSD_API USD2MenuFlowWidget : public USD2MenuScreenWidget
{
	GENERATED_BODY()

public:

	USD2MenuFlowWidget(const FObjectInitializer& ObjectInitializer);

	void Init();
	void GameFrame(uint16 Pad);
	FSD2MenuFlow& GetFlow() { return Flow; }
	const FSD2MenuFlow& GetFlow() const { return Flow; }
	FSD2MenuBackground& GetBackground() { return Bg; }
	void DebugAllAvailable(bool bAll) { Flow.Ctx.bAllAvailable = bAll; }

private:

	FSD2MenuFlow Flow;
	FSD2MenuBackground Bg;
	bool bInit = false;
};
