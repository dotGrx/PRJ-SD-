// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2PpvGraph.h"
#include "SD2/Data/SD2PpvScreensData.h"
#include "SD2/FrontEnd/SD2CardView.h"
#include "SD2/Ppv/SD2PpvSubsystem.h"
#include "SD2/Season/SD2SeasonRules.h"
#include "SD2/Wrestler/SD2Locomotion.h"

using namespace SD2Menu;

namespace
{
	constexpr int32 NumMatches = FSD2SeasonCard::NumMatches;
}

void FSD2PpvGraph::Begin(const FSD2PpvGraphLook& InLook, const FSD2CardLinesLook& InLines, const FSD2CardView& InView, const USD2PpvSubsystem& InPpv)
{
	// 0x800c5d04
	*this = FSD2PpvGraph();
	Look = &InLook;
	Lines = &InLines;
	View = &InView;
	Ppv = &InPpv;
	bIsRecord = Ppv->Records.IsAmongTheShows(Ppv->Ppv.GetAverage());
	Records = Ppv->Records.GetMatchesAmong(Ppv->Ppv);
	Arrows.Start(Look->Arrows);
	Arrows.bBack = Arrows.bOn = false;
}

int32 FSD2PpvGraph::RatingOf(int32 InMatch) const
{
	return InMatch >= 0 ? Ppv->Ppv.Ratings[InMatch] : 0;
}

int32 FSD2PpvGraph::AverageOf(int32 Num) const
{
	int32 Sum = 0;
	for (int32 i = 0; i < Num; ++i)
	{
		Sum += RatingOf(i);
	}
	return Num > 0 ? Sum / Num : 0;
}

int32 FSD2PpvGraph::HeightOf(int32 Rating) const
{
	return Look->Origin.Y - Rating * Look->Height / Look->Most;
}

void FSD2PpvGraph::DrawNumber(FSD2MenuCanvas& C, const FSD2PpvGraphNumber& Number, int32 Value) const
{
	auto Draw = [&C, &Number](const FString& Text, int32 By) { C.TextAt(Number.Look, Text, Number.Look.Place.X + By); };
	if (const int32 Tens = Value / 100 % 10)
	{
		Draw(FString::FromInt(Tens), 0);
	}
	Draw(FString::FromInt(Value / 10 % 10), Number.Ones);
	Draw(FString::FromInt(Value % 10), Number.Tenths);
	Draw(TEXT("."), Number.Point);
	Draw(TEXT("%"), Number.Percent);
}

void FSD2PpvGraph::DrawLine(FSD2MenuCanvas& C) const
{
	// all of it is there from the beginning, a window opens over it
	const FSD2PpvGraphLook& L = *Look;
	const bool bWhole = Phase == EPhase::Whole;
	const int32 First = C.Prims.Num();
	for (int32 i = 0; i < NumMatches; ++i)
	{
		const int32 X = L.Origin.X + i * L.MatchStep;
		for (int32 k = 0; k < L.LineThickness; ++k)
		{
			C.Line(X, HeightOf(RatingOf(i - 1)) - k, X + L.MatchStep, HeightOf(RatingOf(i)) - k, Word(L.LineColour), L.LineDepth);
		}
	}
	// how far it has grown for this match
	const int32 Grown = Phase == EPhase::Grows ? FMath::Min(PhaseFrame, L.GrowFrames) : L.GrowFrames;
	const int32 Seen = Shown * L.MatchStep + Grown * L.MatchStep / L.GrowFrames;
	C.Clip(First, L.Origin.X, L.Origin.Y - L.Height, (bWhole ? NumMatches * L.MatchStep : Seen) + 1, L.Height + 1);

	const int32 Balls = bWhole ? NumMatches : Shown + (Grown == L.GrowFrames ? 1 : 0);
	auto AtTheEnd = [this, &L](int32 InMatch) { return FIntPoint(L.Origin.X + (InMatch + 1) * L.MatchStep, HeightOf(RatingOf(InMatch))) + L.Ball.Place; };
	for (int32 i = 0; i < Balls; ++i)
	{
		const FIntPoint At = AtTheEnd(i);
		C.Sprite(L.Ball.Picture, At.X, At.Y, Grey(128), L.Ball.Depth);
	}
	if (bWhole)
	{
		const int32 n = Count % (2 * L.GlowFrames), Light = L.GlowFrom + FMath::Min(n, 2 * L.GlowFrames - 1 - n) * L.GlowStep;
		const FIntPoint At = AtTheEnd(Shown) + L.Glow.Place;
		C.Sprite(L.Glow.Picture, At.X, At.Y, Grey(Light, Semi), L.Glow.Depth);
		if (bIsRecord)
		{
			C.Sprite(L.ShowRecord, Grey(Light, Semi));
		}
		if (Records.Contains(Shown))
		{
			C.Sprite(L.MatchRecord, Grey(Light, Semi));
		}
	}
}

void FSD2PpvGraph::DrawGraph(FSD2MenuCanvas& C)
{
	// 0x800c64ec, 0x800c6788
	const FSD2PpvGraphLook& L = *Look;
	for (const FSD2MenuBarLook& Bar : L.Bars)
	{
		C.Rect(Bar);
	}
	for (const FSD2PpvGraphWord& W : L.Words)
	{
		C.Text(W.Look, W.Text);
	}
	C.Sprite(L.AverageWord, Word(L.AverageColour, Semi));
	int32 Rating = RatingOf(Shown), Average = AverageOf(Phase == EPhase::Whole ? NumMatches : Shown + 1);
	if (Phase == EPhase::Grows)
	{
		// they count from the match before
		const int32 Before = RatingOf(Shown - 1), AverageBefore = AverageOf(Shown);
		RatingCount += (Rating - Before) * 100 / L.GrowFrames;
		AverageCount += (Average - AverageBefore) * 100 / L.GrowFrames;
		Rating = Before + RatingCount / 100;
		Average = AverageBefore + AverageCount / 100;
	}
	else
	{
		RatingCount = AverageCount = 0;
	}
	DrawNumber(C, L.Rating, Rating);
	DrawNumber(C, L.Average, Average);
	DrawLine(C);
}

void FSD2PpvGraph::DrawMatch(FSD2MenuCanvas& C)
{
	const FSD2PpvGraphLook& L = *Look;
	const int32 Row = FSD2CardView::MatchOf(Match), Height = View->HeightOf(Row);
	C.TextAt(L.Name, Ppv->Ppv.Name, L.Name.Place.X - (C.WidthOf(L.Name.Font, Ppv->Ppv.Name) >> 1));
	View->DrawRow(C, Row, L.RowTop);
	if (LinesLit != INDEX_NONE)
	{
		DrawCardLines(C, *Lines, View->LineColour, L.LinesTop, Height + L.LinesBelow, LinesLit);
	}
	else
	{
		C.Rect(L.RowBar);
		C.Rect(L.RowBar, FIntPoint(0, Height + L.BarBelow));
	}
}

void FSD2PpvGraph::GoOn()
{
	// 0x800c611c
	++PhaseFrame;
	if (Phase == EPhase::Grows && PhaseFrame > Look->GrowFrames)
	{
		Phase = EPhase::Stands;
		PhaseFrame = 0;
	}
	else if (Phase == EPhase::Stands && PhaseFrame >= Look->StandFrames)
	{
		const bool bLast = Match == NumMatches - 1;
		Phase = bLast ? EPhase::Whole : EPhase::Grows;
		PhaseFrame = 0;
		Match += bLast ? 0 : 1;
		Arrows.bBack = bLast;
	}
	Shown = Match;
}

void FSD2PpvGraph::Input(const FSD2MenuPad& Pad, TArray<ESD2MenuSound>& Sounds)
{
	// 0x800ae020
	const uint16 Pressed = Pad.EdgeRepeat();
	const int32 By = Pressed & SD2Pad::Right ? 1 : Pressed & SD2Pad::Left ? -1 : 0;
	if (By == 0 || Match + By < 0 || Match + By >= NumMatches)
	{
		return;
	}
	Match += By;
	LinesLit = 0;
	Sounds.Add(ESD2MenuSound::Move);
	Arrows.Jump(By);
	Arrows.bBack = Match > 0;
	Arrows.bOn = Match < NumMatches - 1;
}

void FSD2PpvGraph::Tick(const FSD2MenuPad& Pad, FSD2MenuCanvas& C, TArray<ESD2MenuSound>& Sounds)
{
	if (Phase != EPhase::Waits)
	{
		DrawGraph(C);
		GoOn();
	}
	LinesLit += LinesLit != INDEX_NONE ? 1 : 0;
	DrawMatch(C);
	Arrows.Update();
	Arrows.Draw(C, FIntPoint::ZeroValue);
	if (IsWhole() && LinesLit == INDEX_NONE)
	{
		LinesLit = Lines->BrightnessTo;                                          // (at first they are as bright as they get)
	}
	if (IsWhole() && !bLeaves)
	{
		Input(Pad, Sounds);
	}
	++Count;
}

FString FSD2PpvGraph::DebugState() const
{
	static const TCHAR* Names[] = { TEXT("Waits"), TEXT("Grows"), TEXT("Stands"), TEXT("Whole") };
	return FString::Printf(TEXT("graph %s/%d match %d"), Names[int32(Phase)], PhaseFrame, Match);
}
