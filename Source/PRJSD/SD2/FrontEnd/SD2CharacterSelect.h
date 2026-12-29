// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/FrontEnd/SD2MenuCommon.h"
#include "SD2CharacterSelect.generated.h"

class USD2WrestlerData;
struct FSD2Rankings;
struct FSD2SelectLook;
struct FSD2SelectPanel;

/** one entry of the select list (DA_SD2_Roster in its order; SD2: table 0x800F79DC, alphabetical) */
struct FSD2CsEntry
{
	const USD2WrestlerData* Wrestler = nullptr;
	int32 CharId = -1;           // his number (SD2's character id = CHAR/nnnn)
	FString Name;                // list / panel name (the game's own string)
	FString Special;             // SPECIAL MOVE name
	int32 Feet = 0, Inches = 0, Lbs = 0;   // 0 = no data (":::")
	bool bChampion = false;      // he holds a title: drawn in the panel colour
	bool bListed = false;        // in the list: SD2 hides locked characters and the two it cut
	bool bPlayable = false;      // he has a body and a moveset: can be confirmed
};

/** a place of the match on the select screen (setup slot 0x80096314 + 0xC i) */
struct FSD2CsPlace
{
	static constexpr int32 Computer = 4;
	static constexpr int32 Nobody = -1;

	int32 Pad = Nobody;          // +3: the player who has it (0..3), Computer, or Nobody: the place stays empty
	int32 Team = 0;              // +2
	int32 CharId = -1;           // +4: his last pick, -1 = none yet: the place's first pick
	int32 Start = 0, Max = 2;    // +6 / +5: the specials of that pick
};

/** what the match type asks of the screen */
struct FSD2CsRules
{
	ESD2SelectStep Step = ESD2SelectStep::Specials;
	/** every Step but Specials: what everybody starts with and can store */
	int32 Start = 0, Max = 2;
	/** EntryNumber: the numbers there are */
	int32 NumEntries = 30;
	/** only these wrestlers can be picked, the others are not even listed (the TIME LIMIT TITLE: the title's ranking list);
	 *  empty = everybody */
	TArray<int32> Only;
	/** these are not listed either: they are in other matches of the same show */
	TArray<int32> Away;
	/** one of the picks must be him (the title's champion), else a message comes up and the last pick is taken back */
	int32 MustInclude = -1;
	/** who starts on a last pick that is no longer in the list goes on from there to the next one; else on the first pick of the place */
	bool bOnFromTheLastPick = false;
	/** nor can somebody be picked whom another panel has under another name of his (USD2WrestlerData::Relations) */
	bool bOnePersonOnce = false;
};

/** one player panel (EXE/0001 FUN_800b10ac object, 0xA4 bytes) */
struct FSD2CsPanel
{
	/** +0x70 */
	enum EState : int32 { Empty, List, StartRow, MaxRow, Entry, Decided, Done };

	int32 Slot = 0;              // +0x80: the place it is for
	bool bUsed = false;          // there is a panel for this place
	int32 State = Empty;
	int32 Index = 0;             // +0x88: list index
	int32 Home = 0;              // the list index of the place's character when the screen opened (setup +4)
	int32 Start = 0, Max = 2;    // +0x8C / +0x90: stored specials at the bell / max stock, 0..5
	/** START / MAX of the last time the panel was done: what the match and the next select screen get (setup +6 / +5) */
	bool bStored = false;
	int32 StoredStart = 0, StoredMax = 0;
	int32 EntryNumber = -1;      // +0x9C / 0x800F731C: the number he comes in with, 0 = drawn; -1 = the panel was not used yet
	int32 Lock = 0;              // +0x94: input lock-out frames
	int32 Decision = 0;          // +0x98: DECISION! timer
	int32 DecisionOff = 0;       // DECISION! slide offset this frame
	bool bDecision = false;      // DECISION! visible (states 5, 6)
	int32 Frame = 0;             // +0x0C: frame counter (arrow pulse)
	int32 X = 0, Y = 0;          // +0x10 / +0x14: panel origin
	bool bActive = false;        // +0x78
	bool bDim = false;           // labels in the dim colour, portrait 0x404040 (DECISION! timer 5 on)
	int32 Next = -1, Prev = -1;  // +0x64 / +0x68: the panels its player fills one after the other
	int32 Pad = 0;               // +0x74: the pad driving it
	int32 Tag = 4;               // +0x7C: its tag (setup +3: 0..3 = 1P..4P, 4 = COM)
	uint16 Latch = 0;            // +0x1A: Cross / Triangle held last frame
	uint16 LastPressed = 0;      // +0x18: the pressed word of its last update (the screen's cancel test reads it)
};

/**
 *  SmackDown! 2's character select, as plain logic: one Tick per 60 Hz menu frame with the PS1 pad words. A panel per
 *  wrestler: one or two big ones (EXE/0001 FUN_800b3f68 / FUN_800b4388), three or four compact ones in a 2 x 2 grid
 *  (FUN_800b5148 / FUN_800b558c; with a place nobody has FUN_800b5f00 / FUN_800b622c). Every player goes through his own
 *  panel (list -> START -> MAX -> DECISION!, or what the match type asks instead), then through the COM panels of his team,
 *  player 1 through the COM panels that are left; Triangle steps back. RE/character_select_findings.md.
 *  The list is the roster asset; an entry without a body or a moveset can be browsed but not confirmed. The season chooses its
 *  players with it too (EXE/0002 Choose12_* 0x800b959c, Choose34_* 0x800ba168: the same code with a look of its own).
 */
class PRJSD_API FSD2CharSelect
{
public:
	enum class EPhase : uint8 { Intro, Main, Outro, Finished };
	enum class EResult : uint8 { None, Done, Cancelled };

	TArray<FSD2CsEntry> Entries;
	/** whom each place starts on without an earlier pick (the roster's first picks), and the same while the second one of them
	 *  can't be chosen (FUN_800b10ac: with Stone Cold locked everybody after him moves up) */
	TArray<int32> FirstPicks, FirstPicksWithoutSecond;
	/** the panels by place */
	FSD2CsPanel Panels[4];
	int32 NumPanels = 0;
	/** three or four wrestlers: the compact panels */
	bool IsMulti() const { return NumPanels >= 3; }
	const FSD2CsRules& GetRules() const { return Rules; }
	EPhase Phase = EPhase::Intro;
	EResult Result = EResult::None;
	int32 PhaseFrame = 0;

	/** the message that has the screen to itself (null: there is none) */
	const FSD2MenuBox* GetBox() const { return bBox ? &Box : nullptr; }
	/** where the panels stand, how they come in, how long DECISION! takes, and their pictures */
	const FSD2SelectLook* Look = nullptr;
	/** the menu background goes on here, without its globe; the columns slide in anew */
	FSD2MenuBackground Bg;

	/** debug: treat every listed entry as ported (draws exactly like SD2, for comparisons with the real game) */
	bool bAllAvailable = false;
	bool Available(const FSD2CsEntry& E) const { return bAllAvailable || E.bPlayable; }

	/** sounds requested during the last Tick */
	TArray<ESD2MenuSound> Sounds;

	/** once: the look and the list, which is the roster asset in its order; false: the game has no roster */
	bool Load(const FSD2MenuArt& InArt, const FSD2SelectLook& InLook);
	/** the header the menus chose (FUN_800b47d0): the match type's name, who plays, and the match type's picture (DAT_8010d738) */
	void SetHeader(const FString& Title, const FString& WhoPlays, UTexture2D* Picture);
	/** start (or restart) the screen for these places */
	void Begin(const TArray<FSD2CsPlace>& Places, const FSD2CsRules& InRules, const FSD2Rankings& Rankings);

	/** one menu frame, a pad word per player */
	void Tick(TConstArrayView<uint16> Held);
	/** what it shows: the background, the panels, the header */
	void Draw(FSD2MenuCanvas& C) const;
	/** the pads of a frame in which another screen is up */
	void WatchPads(TConstArrayView<uint16> Held);

	/** the place of a wrestler in the list, listed or not; -1 = he has none */
	int32 IndexOfChar(int32 CharId) const;
	const FSD2CsEntry* EntryOf(const FSD2CsPanel& P) const { return P.bUsed && Entries.IsValidIndex(P.Index) ? &Entries[P.Index] : nullptr; }
	/** he is in the list of this match */
	bool Listed(int32 Index) const;
	/** FUN_800b1b74 == 0: the cursor may stop here (listed and not held by another panel) */
	bool Selectable(int32 Index, int32 Slot) const;
	/** the rows of a panel's list (FUN_800b32e4, FUN_800b4dbc): entry index per row. Before = rows in front of the cursor's, -1:
	 *  the first row is the entry behind the cursor */
	TArray<int32> ListRows(const FSD2CsPanel& P, int32 Before, int32 Rows) const;
	FString DebugState() const;

private:
	/** (it keeps the pictures) */
	const FSD2MenuArt* Art = nullptr;
	FString HeaderTitle, HeaderPlayers;
	UTexture2D* HeaderPicture = nullptr;
	FSD2CsRules Rules;
	FSD2MenuPad Pads[4];
	int32 CurIndex[4] = { -1, -1, -1, -1 };   // 0x800F730C: list index held by each slot (-1 = none)
	/** the panel whose Triangle on its list leaves the screen (the first of player 1 with no previous panel) */
	int32 CancelPanel = 0;
	FSD2MenuBox Box;
	bool bBox = false;

	void Chain(const TArray<FSD2CsPlace>& Places);
	void Activate(FSD2CsPanel& P, int32 Pad);
	void UpdatePanel(FSD2CsPanel& P);
	void UpdatePanels();
	/** the message was read: the last panel of player 1 is taken back */
	void TakeBackLast();
	void Step(FSD2CsPanel& P, int32 Dir);
	void NextEntry(FSD2CsPanel& P, int32 Dir);
	/** DECISION! is taken back: to what was asked last */
	void TakeBack(FSD2CsPanel& P);
	bool HasMustInclude() const;
	void DrawPanel(FSD2MenuCanvas& C, const FSD2CsPanel& P, const FSD2SelectPanel& Panel) const;
	void DrawHeader(FSD2MenuCanvas& C, const FSD2SelectPanel& Panel) const;
	int32 Wrap(int32 I) const { const int32 N = FMath::Max(1, Entries.Num()); return ((I % N) + N) % N; }
};

/**
 *  The character select screen widget: runs FSD2CharSelect (GameFrame, 60 Hz) and shows it on the front end's 640 x 480
 *  interlaced screen; pictures, places and colours are USD2FrontEndData's (FSD2SelectLook).
 */
UCLASS()
class PRJSD_API USD2CharacterSelectWidget : public USD2MenuScreenWidget
{
	GENERATED_BODY()

public:

	USD2CharacterSelectWidget(const FObjectInitializer& ObjectInitializer);

	/** start the screen */
	void Begin(const TArray<FSD2CsPlace>& Places, const FSD2CsRules& Rules, const FSD2Rankings& Rankings);

	/** one 60 Hz menu frame, a PS1 pad word per player */
	void GameFrame(TConstArrayView<uint16> Pads);

	const FSD2CharSelect& GetModel() const { return Model; }
	FSD2CharSelect& GetMutableModel() { return Model; }

	void DebugAllAvailable(bool bAll) { Model.bAllAvailable = bAll; }
	/** the match type's name, the two labels that say who plays, and the match type's picture */
	void SetHeader(const FString& Title, const FString& Label1, const FString& Label2, const TSoftObjectPtr<UTexture2D>& Picture);

	virtual FString DumpPrims() const override;

protected:

	virtual void BuildPrims(TArray<FSD2PsxPrim>& Out) const override;

private:

	void PlaySounds();

	FSD2CharSelect Model;
};
