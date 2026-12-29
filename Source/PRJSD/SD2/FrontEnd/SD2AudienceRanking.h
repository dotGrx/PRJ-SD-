// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/FrontEnd/SD2PpvScreens.h"
#include "SD2/FrontEnd/SD2RowList.h"
#include "SD2/FrontEnd/SD2SeasonPages.h"
#include "SD2/Season/SD2SeasonState.h"

class FSD2MenuHeaderObj;
struct FSD2AudienceRankingLook;
struct FSD2AudienceRowLook;

/** The rows of one of its lists, the best one on top: P.P.V.s, or matches that look like those of a card. */
class PRJSD_API FSD2AudienceList : public FSD2RowList
{
public:
	/** they come from above */
	void Begin(const FSD2PpvContext& Ctx, bool bInMatches);
	virtual int32 GetNum() const override { return Rows.Num(); }
	virtual int32 HeightOf(int32 InRow) const override { return Rows[InRow].Height; }
	void Draw(FSD2MenuCanvas& C) const;
	const FSD2AudienceRowLook& GetRowLook() const;

private:
	struct FRow
	{
		FString Show;
		int32 Rating = 0;
		int32 Height = 0;
		/** a match: which one of its card */
		int32 Number = 0;
		FSD2CardMatch Match;
	};
	TArray<FRow> Rows;
	bool bMatches = false;
	const FSD2MenuArt* Art = nullptr;
	const FSD2AudienceRankingLook* Look = nullptr;
	const USD2SeasonData* Data = nullptr;
};

/** AUDIENCE RANKING (audrank, 0x800c8060 .. 0x800cab00): a menu, and beside it the ten best P.P.V.s or the ten best matches. */
class PRJSD_API FSD2AudienceRanking : public FSD2PpvScreen
{
public:
	explicit FSD2AudienceRanking(FSD2PpvContext& InCtx);
	virtual bool Tick(FSD2MenuCanvas& C) override;
	virtual FString DebugState() const override;

private:
	enum class EPhase : uint8
	{
		/** its name falls in, the buttons don't count */
		NameFalls,
		Waits,
		/** the rows come from above while the name falls anew, the buttons go through them, they leave */
		RowsCome, List, RowsLeave,
		/** the last frame before the menu leaves */
		Decided, MenuCloses
	};
	EPhase Phase = EPhase::NameFalls;
	int32 PhaseFrame = 0;

	FSD2BallMenu Menu;
	FSD2AudienceList Rows;
	FSD2MenuStrip Strip;
	FSD2MenuArrows Arrows;
	/** the row the arrows know of */
	int32 LastRow = 0;
	TSharedPtr<FSD2MenuHeaderObj> Name;
	/** its prompts have been faded in */
	bool bHasPrompts = false;

	const FSD2AudienceRankingLook& Look() const;
	void Go(EPhase NewPhase) { Phase = NewPhase; PhaseFrame = 0; }
	/** a list is there, or on its way */
	bool HasRows() const { return Phase == EPhase::RowsCome || Phase == EPhase::List || Phase == EPhase::RowsLeave; }
	void DropName(bool bOfAList);
	void DrawName(FSD2MenuCanvas& C) const;
	void DrawRows(FSD2MenuCanvas& C);
	void MenuInput();
	void ListInput();
};
