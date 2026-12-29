// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Story/SD2SceneWidget.h"
#include "SD2/Data/SD2FontData.h"
#include "SD2/Data/SD2HudData.h"
#include "SD2/Data/SD2StoryData.h"
#include "SD2/Story/SD2SceneBox.h"

namespace
{
	/** nearer = drawn later */
	enum EDepth : int32 { DepthBox = 40, DepthFrame = 30, DepthText = 20, DepthBar = 10, DepthEdges = 5 };
}

USD2SceneWidget::USD2SceneWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	ScreenSize = FVector2D(USD2HudData::Width, USD2HudData::Height);
	bOverTheGame = true;
}

void USD2SceneWidget::Show(const USD2StoryData* InLook, const FSD2SceneBox* InBox, int32 InPad)
{
	Look = InLook;
	Box = InBox;
	Pad = InPad;
	Bar.Reset();
	Random.Initialize(int32(FPlatformTime::Cycles()));
}

void USD2SceneWidget::GameFrame()
{
	if (!Look || !Box)
	{
		return;
	}
	// 800cd054: the bar's lines are drawn, then they go on
	const FSD2SceneTextLook& T = Look->Text;
	const FSD2SceneQuestionLook& Q = Look->Question;
	const int32 Top = T.Middle.Y - T.HalfSize.Y;
	if (!Box->bAsks || Box->State != FSD2SceneBox::EState::Open)
	{
		Bar.Reset();
		return;
	}
	if (Bar.Num() == 0)
	{
		Bar.Init(Top + Q.BarStarts, Q.BarLines);
	}
	else
	{
		for (int32 i = Bar.Num() - 1; i > 0; --i)
		{
			const int32 Way = Bar[i - 1] - Bar[i];
			Bar[i] += FMath::Abs(Way) == 1 ? Way : Way / 2;
		}
		Bar[0] = Top + T.FirstLine.Y + T.LineHeight * Box->Chosen + Q.BarBelow;
	}
	Sparks.SetNum(Q.Sparks);
	for (int32& X : Sparks)
	{
		X = Random.RandRange(0, FMath::Max(0, 2 * T.HalfSize.X - Q.BarLeft - Q.BarRight));
	}
}

void USD2SceneWidget::DrawBox(TArray<FSD2PsxPrim>& Out, const FBox2f& B) const
{
	// 800cd3ec: a line with cut corners, whose colours go over into each other, a black one inside it, and the filling
	const FSD2SceneTextLook& T = Look->Text;
	const float X0 = B.Min.X, X1 = B.Max.X, Y0 = B.Min.Y, Y1 = B.Max.Y;
	AddLine(Out, { { { X0 + 1, Y0 - 2 }, T.FrameLeft }, { { X1 - 1, Y0 - 2 }, T.FrameRight }, { { X1 + 1, Y0 }, T.FrameRest }, { { X1 + 1, Y1 }, T.FrameRest },
		{ { X1 - 1, Y1 + 2 }, T.FrameRest }, { { X0 + 1, Y1 + 2 }, T.FrameLeft }, { { X0 - 1, Y1 }, T.FrameRest } }, DepthFrame);
	AddLine(Out, { { { X0 - 1, Y1 }, T.FrameRest }, { { X0 - 1, Y0 }, T.FrameRest }, { { X0 + 1, Y0 - 2 }, T.FrameRest } }, DepthFrame);
	AddLine(Out, { { { X0, Y0 - 1 }, FColor::Black }, { { X1, Y0 - 1 }, FColor::Black }, { { X1, Y1 + 1 }, FColor::Black }, { { X0, Y1 + 1 }, FColor::Black },
		{ { X0, Y0 - 1 }, FColor::Black } }, DepthFrame + 1);
	AddRect(Out, X0, Y0, X1 - X0 + 1, Y1 - Y0 + 1, T.Fill, ESD2PsxBlend::Opaque, DepthBox);
}

void USD2SceneWidget::DrawText(TArray<FSD2PsxPrim>& Out, const FBox2f& Inside) const
{
	// 800cd96c: letter by letter; only what is inside the box
	const FSD2SceneTextLook& T = Look->Text;
	const FSD2SceneQuestionLook& Q = Look->Question;
	const USD2FontData* Font = T.Font;
	if (!Font)
	{
		return;
	}
	const FIntPoint Corner = T.Middle - T.HalfSize;
	const int32 First = Out.Num();
	bool bName = false;
	for (int32 i = 0; i < Box->Lines.Num(); ++i)
	{
		const FString& Line = Box->Lines[i];
		int32 X = Corner.X + (Box->bAsks ? Q.AnswersX : i == 0 ? T.FirstLine.X : T.OtherLinesX);
		const int32 Y = Corner.Y + T.FirstLine.Y + Box->Scroll + T.LineHeight * i;
		for (int32 At = 0; At < Line.Len();)
		{
			if (Line[At] == SD2SceneText::NameBegins || Line[At] == SD2SceneText::NameEnds)
			{
				bName = Line[At++] == SD2SceneText::NameBegins;
			}
			else if (const FSD2FontLetter* L = Font->Next(Line, At))
			{
				AddSprite(Out, Font->Picture, X, Y, L->Corner.X, L->Corner.Y, L->Size.X, L->Size.Y, bName ? T.NameColour : T.Colour, ESD2PsxBlend::Opaque, DepthText);
				X += Font->StepOf(*L);
			}
		}
	}
	CutOff(Out, First, Inside);
}

void USD2SceneWidget::DrawBar(TArray<FSD2PsxPrim>& Out) const
{
	// 800cd054, 800cd6b8: who is asked, and the bar under the answer it is on
	const FSD2SceneTextLook& T = Look->Text;
	const FSD2SceneQuestionLook& Q = Look->Question;
	const FIntPoint Corner = T.Middle - T.HalfSize;
	AddText(Out, Q.PlayerFont, FString::Format(*Q.Player, { Pad + 1 }), Corner.X + Q.PlayerPlace.X, Corner.Y + Q.PlayerPlace.Y + T.LineHeight * Box->Chosen,
		FColor(128, 128, 128), ESD2PsxBlend::Opaque, DepthText);
	if (Bar.Num() == 0)
	{
		return;
	}
	const float X0 = Corner.X + Q.BarLeft, X1 = T.Middle.X + T.HalfSize.X - Q.BarRight;
	const FColor Colour = Q.PlayerColours.IsValidIndex(Pad) ? Q.PlayerColours[Pad] : FColor::White;
	for (const int32 X : Sparks)
	{
		AddRect(Out, X0 + X, Bar[0], 1, 1, Q.SparkColour, ESD2PsxBlend::Opaque, DepthBar);
	}
	for (const int32 Y : Bar)
	{
		AddRect(Out, X0, Y, X1 - X0 + 1, 1, Colour, ESD2PsxBlend::Opaque, DepthBar + 1);
	}
}

void USD2SceneWidget::BuildPrims(TArray<FSD2PsxPrim>& Out) const
{
	if (!Look)
	{
		return;
	}
	// the text box lies over the bars
	const float Height = float(ScreenSize.Y);
	for (const FBox2f& Edge : { FBox2f({ 0.0f, 0.0f }, { 0.0f, float(Look->Bars.X) }), FBox2f({ 0.0f, Height - Look->Bars.Y }, { 0.0f, Height }) })
	{
		if (FSD2PsxPrim* P = AddRect(Out, 0, Edge.Min.Y, float(ScreenSize.X), Edge.Max.Y - Edge.Min.Y, FColor::Black, ESD2PsxBlend::Opaque, DepthBox + 1))
		{
			P->Anchor = 0.0f;
			P->Widen = 1.0f;
		}
	}
	if (!Box || Box->Shown.X < 0)
	{
		return;
	}
	const FVector2f Middle(Look->Text.Middle), Half(Box->Shown);
	const FBox2f Inside(Middle - Half, Middle + Half);
	DrawText(Out, FBox2f(Inside.Min, Inside.Max + FVector2f(1.0f, 1.0f)));
	if (Box->bAsks && Box->State == FSD2SceneBox::EState::Open)
	{
		DrawBar(Out);
	}
	DrawBox(Out, Inside);
}

int32 USD2SceneWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	return PaintBlack(Curtain, AllottedGeometry, OutDrawElements, LayerId);
}
