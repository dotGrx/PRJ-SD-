// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/FrontEnd/SD2MenuCommon.h"

struct FSD2MenuStripLook;

/**
 *  Rows one above the other, one of them in the middle of the screen, and how the buttons go through them (0x800d06a0, 0x800d1bc0; AUDIENCE RANKING: EXE/0003
 *  0x800c8d10, 0x800c8ee4). What stands in them is the business of whoever has them.
 */
class PRJSD_API FSD2RowList
{
public:
	virtual ~FSD2RowList() = default;
	virtual int32 GetNum() const = 0;
	virtual int32 HeightOf(int32 InRow) const = 0;

	/** the row in the middle, or on its way there */
	int32 Row = 0;
	/** where the uppermost row begins on the screen */
	int32 Top = 0;
	/** 1 = on the way to the row below, -1 = to the one above, 0 = it stands still; and where the buttons want to go then */
	int32 Moving = 0;
	int32 Wanted = 0;

	int32 TopOf(int32 InRow) const;
	/** where a row begins when it stands in the middle */
	int32 RestOf(int32 InRow) const { return Middle - (HeightOf(InRow) >> 1); }
	/** this row stands in the middle */
	void Stand(int32 InRow);
	/** 0x800d1924: a step towards a row; true when it is in the middle */
	bool ScrollTo(int32 InRow, int32 Way, int32 Speed);
	/** the way to a row that is not in the middle */
	int32 WayTo(int32 InRow) const { return TopOf(InRow) > RestOf(InRow) ? 1 : -1; }
	/** up and down with the buttons */
	void Press(const FSD2MenuPad& Pad, TArray<ESD2MenuSound>& Sounds);
	/** the rows go on, before they are drawn */
	void Move(TArray<ESD2MenuSound>& Sounds);

protected:
	/** the middle of the screen, and how far the rows go in a frame */
	int32 Middle = 0;
	int32 Speed = 1;

	/** where the uppermost row is when this one stands in the middle */
	int32 TopFor(int32 InRow) const { return Top - TopOf(InRow) + RestOf(InRow); }
};

/** What goes up beside such rows, copy after copy. */
struct PRJSD_API FSD2MenuStrip
{
	void Begin(const FSD2MenuStripLook& Look);
	/** a frame; DrawAt draws a copy from this height on */
	void Move(const FSD2MenuStripLook& Look, TFunctionRef<void(int32)> DrawAt);

private:
	TArray<int32> Places;
};
