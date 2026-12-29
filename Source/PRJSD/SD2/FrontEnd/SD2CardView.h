// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2SeasonScreensData.h"
#include "SD2/FrontEnd/SD2RowList.h"

class FSD2SeasonRules;
class USD2SeasonData;
struct FSD2CardMatch;
struct FSD2SeasonCard;
struct FSD2SeasonMatchKind;
enum class ESD2CardResult : uint8;

/** a picture that is turned to the left, read from the bottom to the top (FUN_800debf0) */
PRJSD_API void DrawOnItsSide(FSD2MenuCanvas& C, UTexture2D* Picture, const FSD2SidePictureLook& Look);
PRJSD_API void DrawOnItsSide(FSD2MenuCanvas& C, UTexture2D* Picture, int32 X, int32 Y, FIntPoint Size, const FColor& Colour, int32 Depth);

/** What there is to say about a match in a row of a card. */
struct FSD2CardRow
{
	const FSD2CardMatch* Match = nullptr;
	/** its place on the card */
	int32 Number = 0;
	/** whose men they are, and how it went for them */
	bool bShowsPlayers = false;
	bool bShowsResult = false;
	/** a Royal Rumble: whose men are named, and who they are (X = the player, Y = the man) */
	TArray<FIntPoint> InRumble;
};

/** the lines above and below a row, from here on and after so many frames in which they light up; Less: so much shorter */
PRJSD_API void DrawCardLines(FSD2MenuCanvas& C, const FSD2CardLinesLook& Look, const FColor& Colour, int32 Y, int32 RowHeight, int32 Lit, int32 Less = 0);

/** Draws matches as the cards do: their number, what kind they are, what is at stake, the men and how it went. */
class PRJSD_API FSD2CardRowPainter
{
public:
	FSD2CardRowPainter(const FSD2MenuArt& InArt, const FSD2CardRowsLook& InLook, const USD2SeasonData& InData) : Art(InArt), Look(InLook), Data(InData) {}

	/** how high its row is; 0: there is no match */
	int32 HeightOf(const FSD2CardRow& Row) const;
	void Draw(FSD2MenuCanvas& C, const FSD2CardRow& Row, int32 Y, const FSD2CardColours& Colours) const;

private:
	const FSD2MenuArt& Art;
	const FSD2CardRowsLook& Look;
	const USD2SeasonData& Data;

	const FSD2SeasonMatchKind* KindOf(const FSD2CardRow& Row) const;
	const FSD2CardRowLayout* LayoutOf(const FSD2CardRow& Row) const;
	/** a name, beside it whose man he is (-1 = nobody's) and how it went for him */
	void DrawMan(FSD2MenuCanvas& C, const FSD2CardColours& Colours, int32 Man, const FColor& Colour, int32 Y, int32 Player, ESD2CardResult Result) const;
};

/**
 *  The matches of a show one above the other, the last one on top (0x800d1bc0; those of a created P.P.V. 0x800ae7d4): where the rows are, how the buttons go
 *  through them, the two lines round the row one is looking at, the text that goes up beside them and the arrows. What is done with the matches is the
 *  business of the screens that have such a card.
 */
class PRJSD_API FSD2CardView : public FSD2RowList
{
public:
	/** what goes on: which rows are bright, and whether there are lines and arrows */
	enum class EMode : uint8
	{
		/** the row in the middle is looked at */
		Stands,
		/** the buttons go through the rows */
		List,
		/** a new card comes from below */
		Rolls,
		/** on the way to the next match */
		GoesOn
	};
	EMode Mode = EMode::Stands;

	/** the row that was in the middle before. (Row 0 is the last match of the card) */
	int32 LastRow = 0;
	/** for so many frames the lines have shrunk */
	int32 Shrunk = 0;

	/** the look's, but whoever has the card can change them */
	FSD2CardColours Bright, Dark;
	FColor LineColour = FColor::White;
	FColor ArrowColour = FColor::White;

	/** OwnRows: the matches look like this, everything else is the card's */
	void Begin(const FSD2MenuArt& InArt, const FSD2SeasonCardLook& InLook, const FSD2SeasonRules& InRules, const FSD2CardRowsLook* OwnRows = nullptr);

	/** a match of the card <-> its row */
	static int32 MatchOf(int32 InRow);
	/** this row stands in the middle */
	void Stand(int32 InRow);
	/** 0x800d06a0: up and down with the buttons; true: Triangle or Cross ends it */
	bool ListInput(const FSD2MenuPad& Pad, TArray<ESD2MenuSound>& Sounds);

	/** only the rows */
	void DrawRows(FSD2MenuCanvas& C) const;
	/** one row somewhere else, bright */
	void DrawRow(FSD2MenuCanvas& C, int32 InRow, int32 Y) const;
	virtual int32 GetNum() const override;
	virtual int32 HeightOf(int32 InRow) const override { return Painter().HeightOf(Describe(InRow)); }
	/** what goes up beside the rows begins anew */
	void BeginStrip();
	/** the rows and everything that moves by itself. Strip: draws what goes up beside them, from this height on; none: nothing does */
	void Draw(FSD2MenuCanvas& C, const TFunction<void(int32)>& DrawStripAt, TArray<ESD2MenuSound>& Sounds);

private:
	const FSD2MenuArt* Art = nullptr;
	const FSD2SeasonCardLook* Look = nullptr;
	const FSD2CardRowsLook* Rows = nullptr;
	const FSD2SeasonRules* Rules = nullptr;
	/** for how many frames the lines have been there */
	int32 LinesLit = 0;
	FSD2MenuStrip Strip;
	uint8 ArrowCount = 0;
	int32 UpJump = 0;
	int32 DownJump = 0;

	const FSD2SeasonCard& Card() const;
	FSD2CardRowPainter Painter() const;
	FSD2CardRow Describe(int32 InRow) const;
	/** the players' men in the Royal Rumble */
	TArray<FIntPoint> PlayersInRumble(const FSD2CardMatch& Match) const;
	bool IsBright(int32 InRow) const;
	void DrawLines(FSD2MenuCanvas& C);
	void DrawArrows(FSD2MenuCanvas& C);
};
