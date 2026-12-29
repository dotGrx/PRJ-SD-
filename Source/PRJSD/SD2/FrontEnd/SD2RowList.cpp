// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2RowList.h"
#include "SD2/Data/SD2SeasonScreensData.h"
#include "SD2/Wrestler/SD2Locomotion.h"

int32 FSD2RowList::TopOf(int32 InRow) const
{
	int32 Y = Top;
	for (int32 r = 0; r < InRow; ++r)
	{
		Y += HeightOf(r);
	}
	return Y;
}

void FSD2RowList::Stand(int32 InRow)
{
	Row = InRow;
	Top = TopFor(InRow);
	Moving = 0;
}

bool FSD2RowList::ScrollTo(int32 InRow, int32 Way, int32 InSpeed)
{
	Top -= Way * InSpeed;
	if (Way * (TopOf(InRow) - RestOf(InRow)) > 0)
	{
		return false;
	}
	Top = TopFor(InRow);
	return true;
}

void FSD2RowList::Press(const FSD2MenuPad& Pad, TArray<ESD2MenuSound>& Sounds)
{
	const uint16 Pressed = Pad.EdgeRepeat();
	Wanted = Pad.Held & SD2Pad::Up ? -1 : Pad.Held & SD2Pad::Down ? 1 : 0;
	for (const int32 Way : { 1, -1 })
	{
		const int32 Following = Row + Way;
		if (Moving == 0 && (Pressed & (Way > 0 ? SD2Pad::Down : SD2Pad::Up)) && Following >= 0 && Following < GetNum())
		{
			Row = Following;
			Moving = Way;
			Sounds.Add(ESD2MenuSound::Move);
		}
	}
}

void FSD2RowList::Move(TArray<ESD2MenuSound>& Sounds)
{
	// the way down comes first: whoever turns round there is on the way up in the same frame
	for (const int32 Way : { 1, -1 })
	{
		auto IsBeforeIt = [this, Way] { return Way * (TopOf(Row) - RestOf(Row)) > 0; };
		if (Moving != Way || !IsBeforeIt())
		{
			continue;
		}
		Top -= Way * Speed;
		if (IsBeforeIt())
		{
			continue;
		}
		const int32 Following = Row + Wanted;
		if (Wanted != 0 && Following >= 0 && Following < GetNum())
		{
			Row = Following;
			Moving = Wanted;
			Sounds.Add(ESD2MenuSound::Move);
			continue;
		}
		// it stops here. (Not quite in the middle when somebody turns round at the end of the list)
		Moving = 0;
		Top = Wanted == -Way ? Top : TopFor(Row);
	}
}

void FSD2MenuStrip::Begin(const FSD2MenuStripLook& Look)
{
	Places.Reset();
	for (int32 i = 0; i < Look.Copies; ++i)
	{
		Places.Add(Look.From - i * Look.Apart);
	}
}

void FSD2MenuStrip::Move(const FSD2MenuStripLook& Look, TFunctionRef<void(int32)> DrawAt)
{
	for (int32 i = 0; i < Places.Num(); ++i)
	{
		int32& Y = Places[i];
		Y += Look.Speed;
		Y = Y > Look.To ? Look.Again : Y;
		if (Y > Look.LeadsFrom)
		{
			Places[(i + 1) % Places.Num()] = Y - Look.Apart;
		}
		DrawAt(Y);
	}
}
