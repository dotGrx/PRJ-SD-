// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/FrontEnd/SD2SeasonPages.h"
#include "SD2/FrontEnd/SD2SeasonScreens.h"

struct FSD2TitleHistory;

/**
 *  BELT RECORDS (EXE/0004 0x800a3974): a page for every title with its belt and whoever has it (TitlesPage_run 0x800b1ef0), and the list of its
 *  champions (RecordsPage_run 0x800b2294). A column of balls leads to both.
 */
class PRJSD_API FSD2BeltRecords : public FSD2SeasonScreen
{
public:
	explicit FSD2BeltRecords(FSD2SeasonContext& InCtx);
	virtual bool Tick(FSD2MenuCanvas& C) override;
	virtual FString DebugState() const override;

private:
	enum class EPage : uint8 { Titles, Records };
	enum class EPhase : uint8 { Opens, Waits, Closes };
	const FSD2BeltRecordsLook& Look;
	EPage Page = EPage::Titles;
	EPhase Phase = EPhase::Opens;
	int32 PhaseFrame = 0;
	TSharedPtr<FSD2MenuHeaderObj> Heading;
	FSD2BallMenu Menu;
	/** the titles are being turned over, not the balls */
	bool bTurnsTitles = false;
	/** out of BELT RECORDS, not to the other page */
	bool bLeaves = false;

	/** which title, and the one that can still be seen */
	int32 Title = 0, Shown = 0;
	/** how far the page is from its place; its arrows go up and down with it, but not to the side */
	TSharedPtr<FSD2MenuPlaced> At;
	FSD2MenuArrows Arrows, MoreArrows;
	FSD2MenuLineFade Lines;
	/** for so long it can't be turned */
	int32 Pause = 0;

	/** RECORDS: so far the rows have been moved up, how far they can be, and the step they are at */
	int32 Scroll = 0, MaxScroll = 0, ScrollFrom = 0, ScrollTo = 0, ScrollFrame = INDEX_NONE;

	const FSD2TitleHistory* GetHistory(int32 Which) const;
	bool IsForTeams(int32 Which) const;
	void Open(EPage Which);
	void Turn(int32 By);
	void ShowTitle();
	void Move(int32 By);
	void UpdateScroll();
	void InputTitles();
	void InputRecords();
	void Leave();
	void DrawTitle(FSD2MenuCanvas& C) const;
	void DrawRecords(FSD2MenuCanvas& C) const;
	void Centred(FSD2MenuCanvas& C, const FSD2MenuTextLook& Where, const FString& Text, FIntPoint By) const;
};
