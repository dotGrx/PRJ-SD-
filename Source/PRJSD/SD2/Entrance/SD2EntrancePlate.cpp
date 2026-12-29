// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
//
// The name plate of an entrance (EXE/0000: FUN_800B3A7C and FUN_800B3D68 move it, FUN_800B37F8 draws it, FUN_800B3200 writes on it).

#include "SD2/Entrance/SD2EntrancePlanner.h"
#include "SD2/Core/SD2PsxCanvas.h"
#include "SD2/Data/SD2FontData.h"
#include "Engine/Texture2D.h"

namespace
{
	/** FUN_800B41C0: from one value to another in so many frames */
	int32 OnTheWay(int32 From, int32 To, int32 Frame, int32 Frames)
	{
		return Frame >= Frames ? To : From + (((To - From) * Frame * 256 / Frames) >> 8);
	}
}

void FSD2EntrancePlate::Draw(const FSD2NamePlateLook& Look, int32 Ticks, TArray<FSD2PsxPrim>& Out) const
{
	constexpr int32 Full = 0x1000, TheText = 5, ThePlate = 10;             // how much of it is unfolded; how deep it lies
	const int32 Away = Ticks - Look.Frames;                                // since it began to fold up
	if (Ticks < 1 || Away > Look.UnfoldFrames)
	{
		return;
	}
	const int32 Down = Look.Corner.Y + Look.Rise;
	const int32 Y = Away < 0 ? OnTheWay(Down, Look.Corner.Y, Ticks - 1, Look.UnfoldFrames) : OnTheWay(Look.Corner.Y, Down, Away, Look.UnfoldFrames);
	const int32 Open = Away < 0 ? OnTheWay(1, Full, Ticks - 1, Look.UnfoldFrames) : OnTheWay(Full, 1, Away, Look.UnfoldFrames);
	int32 X = Look.Corner.X;
	for (UTexture2D* Part : { Look.End.Get(), Look.Bar.Get() })
	{
		const FIntPoint Size = Part ? Part->GetImportedSize() : FIntPoint::ZeroValue;
		USD2PsxCanvasWidget::AddQuad(Out, Part, X, Y, Size.X, (Size.Y * Open) >> 12, 0, 0, Size.X, Size.Y, FColor(128, 128, 128), ESD2PsxBlend::Opaque, ThePlate);
		X += Size.X;
	}
	if (Ticks <= Look.UnfoldFrames || Away >= 0 || !Look.NameFont || !Look.SmallFont)
	{
		return;
	}
	const int32 Middle = Look.Corner.X + Look.Middle;
	auto Write = [&](const USD2FontData* Font, const FString& Text, int32 At, int32 Line)
	{
		return USD2PsxCanvasWidget::AddText(Out, Font, Text, At, Look.Corner.Y + Line, Look.TextColour, ESD2PsxBlend::Additive, TheText);
	};
	Write(Look.SmallFont, Title, Middle - Look.SmallFont->WidthOf(Title) / 2, Look.TitleLine);
	Write(Look.NameFont, First, Middle - Look.NameFont->WidthOf(First) / 2 + Offset.X, Look.FirstLine);
	const USD2FontData* Font = bSmallSecond ? Look.SmallFont.Get() : Look.NameFont.Get();
	const int32 Width = Font->WidthOf(Second);
	const int32 Before = Font->WidthOf(SecondPrefix) + (!bSmallSecond && !SecondPrefix.IsEmpty() && Width <= Look.WidestWithGap ? Look.Gap : 0);
	const int32 At = Middle - (Before + Width) / 2 + Offset.Y;
	Write(Font, SecondPrefix, At, Look.SecondLine);
	Write(Font, Second, At + Before, Look.SecondLine);
}
