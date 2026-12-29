// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/FrontEnd/SD2MenuCommon.h"
#include "SD2/FrontEnd/SD2SeasonPages.h"

struct FSD2ManagerPair;
struct FSD2PairLook;
struct FSD2Stable;
struct FSD2StableLook;
struct FSD2StableNameLook;
struct FSD2TeamChoiceLook;
struct FSD2TeamListLook;

/** How far something is on its way from below to its place, and from there down again (EXE/0009 0x800b3ca8). Everything has a way of its own: at the very bottom all of it
 *  is at one height. */
struct PRJSD_API FSD2TeamSlide
{
	int32 From = 0, To = 0;
	int32 T = 0, Frames = 0;
	enum class EWay : uint8 { Stands, Comes, Leaves } Way = EWay::Stands;

	/** where something is now that belongs to this height */
	int32 Of(int32 Y) const;
};

/** Rows that go through a window one by one (0x800b1b40, 0x800b1cac; the pairs: 0x800c1bf4). */
class PRJSD_API FSD2TeamList
{
public:
	virtual ~FSD2TeamList() = default;

	/** its rows, and the one it begins with */
	void Begin(const FSD2TeamListLook& InLook, int32 InNum, int32 First);
	/** it has the buttons now, or no longer: its arrows are only there while it has them */
	virtual void Take(bool bInHas);
	bool HasButtons() const { return bHas; }
	/** the row that is chosen */
	int32 GetIndex() const { return Top + Row; }
	/** a button: to the next row (1) or to the one before (-1) */
	virtual void Go(int32 By, TArray<ESD2MenuSound>& Sounds);
	/** every frame, when the buttons are through */
	virtual void Update(FSD2MenuWorld& Wd);
	/** who draws a row: which one, and where */
	using FDrawRow = TFunctionRef<void(int32 Item, FIntPoint At)>;
	void Draw(FSD2MenuCanvas& C, const FSD2TeamSlide& Slide, FDrawRow DrawRow) const;
	FString DebugState() const;

protected:
	const FSD2TeamListLook* Look = nullptr;
	int32 Num = 0;
	/** the first row in the window, and the one that is still seen there while it moves */
	int32 Top = 0, Seen = 0;
	/** the chosen one, from the first row in the window on */
	int32 Row = 0;
	bool bHas = true;
	/** so long the buttons still do nothing */
	int32 Rest = 0;

	int32 Shown() const;
	void Roll(int32 By, TArray<ESD2MenuSound>& Sounds);
	/** the rows as they are now, without the window */
	void DrawRows(const FSD2TeamSlide& Slide, FDrawRow DrawRow) const;
	void DrawArrows(FSD2MenuCanvas& C, const FSD2TeamSlide& Slide) const;

private:
	FSD2MenuArrows Arrows;
	/** which way it moves, and for how long already (INDEX_NONE: it stands) */
	int32 Way = 0, T = INDEX_NONE;
	/** how far its rows are from their places */
	int32 Offset = 0;

	void SetArrows();
};

/** A list out of which something is taken: a ball goes from row to row, and at the edge the rows go through the window (0x800b1f84, 0x800b2170, 0x800b2620). */
class PRJSD_API FSD2TeamChoice : public FSD2TeamList
{
public:
	void Begin(const FSD2TeamChoiceLook& InLook, int32 InNum, int32 First);
	virtual void Go(int32 By, TArray<ESD2MenuSound>& Sounds) override;
	/** round the ends, as BREAK UP does it (0x800b7940): the ball is there at once, and nothing is heard */
	void GoRound(int32 By);
	virtual void Update(FSD2MenuWorld& Wd) override;
	/** Light: how bright this row is (128 = as it is) */
	using FDrawChoice = TFunctionRef<void(int32 Item, FIntPoint At, int32 Light)>;
	void Draw(FSD2MenuCanvas& C, const FSD2TeamSlide& Slide, FDrawChoice DrawRow) const;

private:
	const FSD2TeamChoiceLook* Choice = nullptr;
	/** its glow and its line */
	uint8 Pulse = 0;
	/** the ball: where its row is, seen from the first one, and from where it is on its way there */
	int32 BallY = 0, BallFrom = 0, BallT = INDEX_NONE;
	/** the ball hangs in the middle of its glow (it does until it goes somewhere on its own) */
	bool bHangs = true;

	int32 RowY() const;
	void MoveBall();
};

namespace SD2TeamDraw
{
	/** a colour that is only so bright (0x800b5fc8) */
	PRJSD_API FColor Lit(const FColor& Colour, int32 Light);
	/** a text or a picture whose place is counted from At */
	PRJSD_API void Text(FSD2MenuCanvas& C, const FSD2MenuTextLook& Look, const FString& S, FIntPoint At, const FColor& Colour);
	PRJSD_API void Picture(FSD2MenuCanvas& C, const FSD2MenuPictureLook& Look, FIntPoint At);
	/** a stable's name between its lines, both of them */
	PRJSD_API void StableName(FSD2MenuCanvas& C, const FSD2StableNameLook& Look, const FString& First, const FString& Second, const FColor& Colour, FIntPoint At, const FSD2TeamSlide* Slide = nullptr);
	/** 0x800b52a4: a stable with all it has; bAlways: also when it has nobody yet. Only its number: its place is free */
	PRJSD_API void Stable(FSD2MenuCanvas& C, const FSD2StableLook& Look, const FSD2Stable& Stable, int32 Index, FIntPoint At, bool bAlways, bool bIsKnown = true);
	/** 0x800c134c: a pair; bWith: also when there is no manager yet */
	PRJSD_API void Pair(FSD2MenuCanvas& C, const FSD2PairLook& Look, const FSD2ManagerPair& Pair, int32 Index, FIntPoint At, bool bWith, int32 Light = 128);
}
