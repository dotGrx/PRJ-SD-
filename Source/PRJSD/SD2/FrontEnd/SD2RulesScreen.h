// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/FrontEnd/SD2MenuCommon.h"
#include "SD2/Match/SD2MatchSetup.h"

/**
 *  A page of rows with values, value pop-ups, DEFAULT and DECISION (FSD2RulesPage): RULES 1 and RULES 2 of the next match behind the VS
 *  screen (EXE/0001, RE/matchup_screen_findings.md 4), and the same two and OPTIONS behind the OPTIONS menu, where they set the options of
 *  the game (EXE/0010, RE/options_findings.md 3 to 5). VIDEO and SAVE DATA are pages of the port that work like these.
 */
class PRJSD_API FSD2RulesScreen
{
public:
	enum class EPhase : uint8 { Intro, Main, Outro, Finished };

	struct FRow
	{
		const FSD2RulesRow* Data = nullptr;
		/** what can be chosen, and what is */
		TArray<FString> Names;
		int32 Value = 0;                     // +6 + 8 * row
		TSharedPtr<FSD2MenuSprite> Ball;

		/** an arena or a mat: it has a picture in place of the pop-up */
		bool IsVenue() const { return Data->Rule == ESD2RulesRow::Arena || Data->Rule == ESD2RulesRow::Mat; }
		/** the value whose number fits; none does: the one it has */
		int32 Find(TFunctionRef<bool(int32)> Fits) const;
	};

	/** which page of the match's rules: 1, 2 */
	int32 Kind = 1;
	EPhase Phase = EPhase::Finished;
	int32 PhaseFrame = 0;
	int32 N = 0;                             // +0x7C: how far the rows are open
	int32 Frame9C = 0;                       // +0x9C: frame counter (cursor glow)
	TArray<FRow> Rows;
	int32 Cursor = 0;                        // +0x80
	bool bPopup = false;                     // +0x74
	int32 PopupValue = 0;                    // +0x84
	int32 Grow = 0;                          // +0x98: for so many frames it has grown
	bool bSaved = false;                     // left with DECISION
	const FSD2RulesRow* Chosen = nullptr;    // the row it was left with that leads out (EXIT; Triangle = EXIT)
	bool bOptionsChanged = false;            // GetOptions has become different in this frame
	TArray<ESD2MenuSound> Sounds;
	FSD2MenuWorld World;
	FSD2MenuPad Pad;
	/** the rules of a tournament's match can only be looked at (FUN_800b81dc's kind 2): no cursor, no DEFAULT, no DECISION */
	bool bLookOnly = false;
	/** ... in the season with every name in this colour */
	TOptional<FColor> LookOnlyColour;

	/** the rules of a match */
	void Begin(const FSD2MenuArt& InArt, int32 InKind, FSD2MatchRuleSetup& Rules);
	/** the options of the game, with the cursor on a row */
	void Begin(const FSD2MenuArt& InArt, const FSD2RulesLook& InLook, const FSD2RulesPage& InPage, const FSD2GameOptions& InOptions, int32 FirstRow = 0);
	/** the options as they are now: with everything after DECISION, before that with what counts at once */
	const FSD2GameOptions& GetOptions() const { return Options; }
	virtual bool Tick(uint16 Held, FSD2MenuBackground& Bg, FSD2MenuCanvas& C);
	virtual FString DebugState() const;
	virtual ~FSD2RulesScreen() = default;

protected:
	const FSD2MenuArt* Art = nullptr;
	const FSD2RulesLook* Look = nullptr;
	const FSD2RulesPage* Page = nullptr;
	/** the match's rules; none: the options of the game */
	FSD2MatchRuleSetup* R = nullptr;
	FSD2GameOptions Options, OptionsBefore;
	FSD2MenuShot Shot;
	TSharedPtr<FSD2MenuSprite> Glow, ArrowUp, ArrowDown;
	int32 Before = 0;                        // the value a pop-up was opened with
	int32 PopupTop = 0;                      // the first value a pop-up shows (they all fit in SD2's)
	int32 UnderlineCount = 0;                // underline object byte +0x2C
	int32 ArrowCount = 0;                    // arrows object colour counter
	bool bUnderline = false;
	int32 UnderlineY = 0;
	int32 ArrowBounce[2] = {};               // frames into the up / down arrow bounce

	void Start(const FSD2MenuArt& InArt, const FSD2RulesLook& InLook, const FSD2RulesPage& InPage);
	void Show();
	void LoadRows();
	/** the row's own names for its values, if they are not in the data */
	virtual void NameValues(FRow& Row) {}
	virtual FString GetValueName(const FRow& Row) const { return Row.Names.IsValidIndex(Row.Value) ? Row.Names[Row.Value] : FString(); }
	/** a value was chosen in the pop-up of a row */
	virtual void Changed(const FRow& Row);
	virtual void Defaults();
	/** DECISION; false: the page doesn't close yet */
	virtual bool Save();
	/** the value of a row goes into the options of the game */
	void Keep(const FRow& Row);
	void Frame(FSD2MenuBackground& Bg, FSD2MenuCanvas& C);
	void DrawTitleAndRows(FSD2MenuCanvas& C);
	void DrawRows(FSD2MenuCanvas& C);
	void DrawPopup(FSD2MenuCanvas& C, const FRow& Row, int32 LineY);
	void DrawPreview(FSD2MenuCanvas& C);
	void Input(FSD2MenuBackground& Bg);
	/** the page closes */
	void Leave(FSD2MenuBackground& Bg);
	/** the buttons that move the cursor; false: none of them was pressed */
	bool Navigate(uint16 P);
	/** the ball of the cursor's row */
	void Light(bool bOn);
	void UpdateUnderlineAndArrows();
	/** what the match type says about a row: the players' choice or always the same (0x800A2D08 / 0x800A2DE0) */
	ESD2RuleOption ByType(const FRow& Row) const;
	/** the cursor passes over a row that can't be changed in this match */
	virtual bool IsFixed(int32 Row) const;
	/** the place in the catalog of the one arena the match is always held in, -1 = the players choose */
	int32 OnlyArena() const;
	/** the MATCH LENGTH value for so many minutes; no limit in a match that needs an end = the length it then has */
	int32 LengthIndex(const FRow& Row, int32 Minutes) const;
	/** the value of the open pop-up can be chosen in this match */
	bool CanBeChosen(int32 V) const;
	int32 NextValue(int32 V, int32 Step) const;
	/** how many values the pop-up of a row shows at once */
	int32 GetShown(const FRow& Row) const { return Page->PopupMost > 0 ? FMath::Min(Page->PopupMost, Row.Names.Num()) : Row.Names.Num(); }
	/** the picture for the value of ARENAS / MATS */
	UTexture2D* PreviewPicture() const;
};
