// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/FrontEnd/SD2SeasonPages.h"
#include "SD2/FrontEnd/SD2SeasonScreens.h"
#include "SD2/Match/SD2Rankings.h"

/**
 *  RANKINGS (EXE/0005 0x800a4084): a page for every title with its champion and the men behind him, one for those without a ranking and one for the
 *  teams. RE-ENTER takes a man out of a ranking and puts him at the end of another one. All of it happens in a copy that only counts with SAVE & EXIT.
 */
class PRJSD_API FSD2RankingsScreen : public FSD2SeasonScreen
{
public:
	explicit FSD2RankingsScreen(FSD2SeasonContext& InCtx);
	virtual bool Tick(FSD2MenuCanvas& C) override;
	virtual FString DebugState() const override;

private:
	/** who has the buttons */
	enum class EPhase : uint8 { Opens, Menu, Lists, Leaves };
	/** what the lists are for */
	enum class EMode : uint8 { Titles, ReEnter, Carries };

	/** a ranking on the screen */
	struct FPage
	{
		/** which one, none: there is no page */
		int32 Which = INDEX_NONE;
		/** how far it is to the side, where it goes to, and in how many frames */
		int32 X = 0, To = 0, Frames = 0;
		bool bMoves = false;
		/** its rows are drawn where it was a frame before, and not at all in its first one */
		int32 RowsX = 0;
		bool bHasRows = false;
		/** the first row that can be seen, which way they move, and for how long already */
		int32 Top = 0, Way = 0, Moved = INDEX_NONE;

		void Slide(int32 From, int32 InTo, int32 InFrames);
		void Step();
	};

	const FSD2RankingsLook& Look;
	FSD2Rankings Edited;
	EPhase Phase = EPhase::Opens;
	EMode Mode = EMode::Titles;
	int32 PhaseFrame = 0;
	/** what pulses here goes by it */
	int32 Count = 0;
	/** the title of each page; 0 = the men without a ranking */
	TArray<int32> Titles;
	FPage Page, Before;
	/** how bright the frame is */
	int32 Light = 0;

	TSharedPtr<FSD2MenuSprite> Prompts[2];
	FSD2BallMenu Menu;
	bool bHasMenu = false;
	FSD2MenuArrows Arrows, MoreArrows;

	/** RE-ENTER: the row the cursor is on, whether it can be seen, and what it leaves behind */
	int32 Cursor = 0;
	bool bShowsCursor = false;
	struct FImage
	{
		int32 Y = 0;
		int32 Level = 0;
	};
	TArray<FImage> Images[2];
	/** who has been taken, and out of which page */
	FSD2RankedMan Taken;
	int32 TakenFrom = INDEX_NONE, TakenPlace = 0;

	FSD2MenuBox Box;
	/** the window has closed: what it was about goes on */
	bool bAnswered = false, bAsks = false;

	bool IsOthers(int32 Which) const { return Titles[Which] == 0; }
	bool IsForTeams(int32 Which) const { return Titles[Which] == Edited.TeamTitle(); }
	const FSD2RankingsPageLook& LookOf(int32 Which) const { return IsForTeams(Which) ? Look.Teams : Look.Men; }
	int32 LengthOf(int32 Which) const { return IsForTeams(Which) ? Edited.TagTeams.Num() : Edited.NumRanked(Titles[Which]); }
	bool HasChanged() const;
	/** a page or its rows are on their way */
	bool IsBusy() const { return Page.bMoves || Before.bMoves || Page.Moved != INDEX_NONE; }

	/** the page before or after this one, none: there is no other */
	int32 PageBeside(int32 Way) const;
	bool Turn(int32 Way, int32 Which);
	bool Turn(int32 Way) { return Turn(Way, PageBeside(Way)); }
	bool CanScroll(int32 Way) const { return Way < 0 ? Page.Top > 0 : Page.Top + Look.Shown < LengthOf(Page.Which); }
	void Scroll(int32 Way);
	void MoveCursor(int32 Way);
	/** the title and what his refusal says; none: he can be taken, or put here */
	const FSD2MenuMessage* WhyNotTake() const;
	const FSD2MenuMessage* WhyNotPut() const;
	void Take();
	void Put();
	void ToTheMenu();
	void Leave(bool bSave);
	void Say(const FSD2MenuMessage& Message) { bAsks = false; Box.Open(Look.Window, Message, Ctx.Sounds); }

	/** the program's own frame: what comes and goes, and the buttons */
	void Run();
	void InputMenu();
	void InputLists();

	/** up and down once in PulseFrames */
	int32 Wave(int32 Most) const;
	void DrawPage(FSD2MenuCanvas& C, FPage& P, bool bNamed) const;
	void DrawRows(FSD2MenuCanvas& C, const FPage& P) const;
	void DrawFrame(FSD2MenuCanvas& C) const;
	void DrawCursor(FSD2MenuCanvas& C);
	static void Shine(FSD2MenuCanvas& C, const FSD2MenuTwinLineLook& Line, int32 Down, const FColor& Colour);
};
