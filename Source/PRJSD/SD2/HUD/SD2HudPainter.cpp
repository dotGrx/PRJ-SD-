// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/HUD/SD2HudPainter.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Core/SD2Math.h"
#include "SD2/Data/SD2FontData.h"
#include "SD2/Match/SD2Match.h"
#include "SD2/Match/Types/Continuous/SD2ContinuousMatch.h"
#include "Engine/Texture2D.h"

void FSD2HudPainter::On(ESD2HudSide Where)
{
	Side = Where == ESD2HudSide::Left ? 0.0f : Where == ESD2HudSide::Right ? 1.0f : 0.5f;
}

void FSD2HudPainter::Picture(UTexture2D* Texture, const FIntPoint& Corner, int32 Depth, const FColor& Colour)
{
	const FIntPoint Size = Texture ? Texture->GetImportedSize() : FIntPoint::ZeroValue;
	if (FSD2PsxPrim* P = USD2PsxCanvasWidget::AddSprite(Out, Texture, Corner.X, Corner.Y, 0, 0, Size.X, Size.Y, Colour, ESD2PsxBlend::Opaque, Depth))
	{
		P->Anchor = Side;
	}
}

void FSD2HudPainter::Box(const FIntPoint& Corner, const FIntPoint& Size, const FColor& Colour, int32 Depth, bool bHalf)
{
	if (FSD2PsxPrim* P = USD2PsxCanvasWidget::AddRect(Out, Corner.X, Corner.Y, Size.X, Size.Y, Colour, bHalf ? ESD2PsxBlend::Average : ESD2PsxBlend::Opaque, Depth))
	{
		P->Anchor = Side;
	}
}

void FSD2HudPainter::Text(const USD2FontData* Font, const FString& S, const FIntPoint& Corner, int32 Depth, const FColor& Colour)
{
	USD2PsxCanvasWidget::AddText(Out, Font, S, Corner.X, Corner.Y, Colour, ESD2PsxBlend::Opaque, Depth, Side);
}

void FSD2HudPainter::Number(const USD2FontData* Font, int32 N, const FIntPoint& Middle, const FColor& Colour)
{
	// (the digits of a number are as deep as the number is big)
	const int32 Depth = FMath::Clamp(N + 1, 1, 4);
	FString S = FString::FromInt(FMath::Max(0, N));
	if (Look.Numbers.IsEmpty())
	{
		return;
	}
	if (S.Len() > Look.Numbers.Num())
	{
		S = FString::ChrN(Look.Numbers.Num(), TEXT('9'));
	}
	const TArray<int32>& Left = Look.Numbers[S.Len() - 1].Left;
	for (int32 i = 0; i < S.Len() && Left.IsValidIndex(i); ++i)
	{
		Text(Font, S.Mid(i, 1), Middle + FIntPoint(Left[i], 0), Depth, Colour);
	}
}

void FSD2HudPainter::Window(const FSD2HudWindow& W)
{
	const FSD2HudWindowLook& L = Look.Window;
	const float X = W.Corner.X, Y = W.Corner.Y, Right = X + W.Size.X, Below = Y + W.Size.Y;
	Box(W.Corner, W.Size + FIntPoint(1, 1), L.Fill, WindowFill, true);
	if (L.Edge.Num() < 9)
	{
		return;
	}
	auto Line = [&](TArray<FSD2PsxPoint>&& Points)
	{
		USD2PsxCanvasWidget::AddLine(Out, MoveTemp(Points), WindowEdge).Anchor = Side;
	};
	const TArray<FColor>& E = L.Edge;
	// (of the same depth the last one is drawn first)
	Line({ { { X + 1, Y - 2 }, E[2] }, { { Right - 1, Y - 2 }, E[3] }, { { Right + 1, Y }, E[4] }, { { Right + 1, Below }, E[5] }, { { Right - 1, Below + 2 }, E[6] },
		{ { X + 1, Below + 2 }, E[7] }, { { X - 1, Below }, E[8] } });
	Line({ { { X - 1, Below }, E[0] }, { { X - 1, Y }, E[1] }, { { X + 1, Y - 2 }, E[2] } });
	Line({ { { X, Y - 1 }, L.Line }, { { Right, Y - 1 }, L.Line }, { { Right, Below + 1 }, L.Line }, { { X, Below + 1 }, L.Line }, { { X, Y - 1 }, L.Line } });
}

void FSD2HudPainter::Match(const FSD2HudState& Now)
{
	for (int32 i = 0; Now.bPlates && i < Look.Plates.Num(); ++i)
	{
		Plate(Now, i);
	}
	if (Now.bClock)
	{
		Clock(Now);
		Count(Now);
	}
	for (int32 i = 0; i < FMath::Min(Look.Plates.Num(), Now.Men.Num()); ++i)
	{
		if (Now.Men[i].bReady)
		{
			On(Look.Plates[i].Side);
			Picture(Look.SmackDown, Look.Plates[i].Corner + Look.Plates[i].Ready, Front);
		}
	}
	if (Now.FlyBy > 0)
	{
		FlyBy(Now.FlyBy);
	}
	if (Now.Countdown >= 0)
	{
		Countdown(Now.Countdown);
	}
	if (Now.bLoading)
	{
		Loading();
	}
	if (Now.Beaten >= 0)
	{
		Beaten(Now.Beaten);
	}
	On(ESD2HudSide::Middle);
	for (const FSD2HudPicture& P : Now.Pictures)
	{
		Picture(P.Picture, P.Corner, Front);
	}
}

void FSD2HudPainter::Plate(const FSD2HudState& Now, int32 Place)
{
	const FSD2HudState::FMan* Man = Now.Men.IsValidIndex(Place) ? &Now.Men[Place] : nullptr;
	if (!Man || !Man->bHere)
	{
		return;
	}
	const FSD2HudPlate& P = Look.Plates[Place];
	On(P.Side);
	// (whoever is sent into a SLOBBER KNOCKER has nothing to count)
	if (P.bScore && (Now.Rules.bFallsScore || (Now.Rules.bSlobber && Place != FSD2ContinuousMatch::OpponentSlot)))
	{
		Number(Look.ScoreFont, Man->Falls, P.Corner + P.Score);
	}
	if (Man->Role == SD2Role::Beaten)
	{
		return;
	}
	Picture(P.Picture, P.Corner, ThePlate);
	Text(Look.NameFont, Man->Name.Left(Look.NameLetters), P.Corner + Look.NameCorner, OnThePlate);
	if (Now.Rules.bTitleHolder && Man->Falls != 0)
	{
		Picture(Look.HolderPicture, P.Corner + P.Holder, OnThePlate);
	}
	if (Now.Rules.bOverTheTop)
	{
		Players(Now, Place, P);
	}
	for (int32 i = 0; i < Man->Specials; ++i)
	{
		Picture(Look.Special.Picture, P.Corner + Look.Special.Corner + FIntPoint(i * Look.SpecialStep, 0), OnThePlate);
	}
	const FSD2HudMeter& M = Look.Meter;
	int32 Sine, Cosine;
	SD2::SinCos((Now.Frame * M.PulseStep) & 0xFFF, Sine, Cosine);
	auto Pulse = [&Sine](uint8 Dark, uint8 Bright) { return uint8(Dark + (Bright - Dark) * (16 + (Sine >> 8)) / 32); };
	Box(P.Corner + M.Corner, M.Size, M.Empty, MeterEmpty);
	Box(P.Corner + M.Corner, FIntPoint(M.Size.X * FMath::Clamp(Man->Meter, 0, 100) / 100, M.Size.Y),
		FColor(Pulse(M.Dark.R, M.Bright.R), Pulse(M.Dark.G, M.Bright.G), Pulse(M.Dark.B, M.Bright.B)), MeterFull);
	if (Man->Role != SD2Role::Legal)
	{
		Box(P.Corner + Look.NotLegal.Corner, Look.NotLegal.Size, Look.NotLegal.Colour, Front, true);
	}
}

void FSD2HudPainter::Players(const FSD2HudState& Now, int32 Place, const FSD2HudPlate& P)
{
	const FSD2HudState::FMan& Man = Now.Men[Place];
	const FSD2HudPlayers& L = Look.Players;
	auto Tag = [&L](int32 Pad) { return L.Tags.IsValidIndex(Pad) ? L.Tags[Pad].Get() : nullptr; };
	if (!Man.bComesIn)
	{
		Picture(Man.bHuman ? Tag(Man.Pad) : L.Computer.Get(), P.Corner + P.Player, OnThePlate);
	}
	// the players who play nobody, or somebody else
	bool bWanted = false;
	for (int32 Pad = 0; Pad < SD2::NumPads; ++Pad)
	{
		if (Now.Cursors[Pad] == Place && !(Man.bHuman && Man.Pad == Pad))
		{
			Picture(Tag(Pad), P.Corner + P.WhoWantsHim + FIntPoint(Pad * L.Step, 0), OnThePlate);
			bWanted = true;
		}
	}
	if (bWanted && !Man.bHuman && Man.Role == SD2Role::Legal && !Man.bComesIn && (Now.Clock / L.PromptFrames & 1))
	{
		Text(L.Prompt.Font, L.Prompt.Text, P.Corner + L.Prompt.Corner, OnThePlate);
		Box(P.Corner + L.PromptBack.Corner, L.PromptBack.Size, L.PromptBack.Colour, OnThePlate, true);
	}
}

void FSD2HudPainter::Clock(const FSD2HudState& Now)
{
	const FSD2HudClock& C = Look.Clock;
	On(C.Side);
	if (Now.Entrants >= 0)
	{
		Text(C.Font, FString::Printf(TEXT("%02d"), Now.Entrants % 100), C.Entrants, OnThePlate);
		return;
	}
	if (Now.Rules.Minutes <= 0)
	{
		Picture(C.NoLimit.Picture, C.NoLimit.Corner, OnThePlate);
		return;
	}
	// (a match that goes on after a fall counts down, to the full second that has begun)
	const int32 Frames = Now.Rules.bContinuous ? Now.Rules.Minutes * FSD2Referee::FramesAMinute - (Now.ShownClock - (FSD2Referee::FramesAMinute / 60 - 1)) : Now.ShownClock;
	const int32 Seconds = FMath::Max(0, Frames) * 60 / FSD2Referee::FramesAMinute;
	Text(C.Font, FString::Printf(TEXT("%02d:%02d"), Seconds / 60 % 100, Seconds % 60), C.Corner, OnThePlate);
}

void FSD2HudPainter::Count(const FSD2HudState& Now)
{
	const FSD2HudCount& C = Look.Count;
	if (Now.CountAge < 0 || Now.CountAge >= C.Frames)
	{
		return;
	}
	const uint8 Bright = C.Flash.IsValidIndex(Now.CountAge) ? C.Flash[Now.CountAge] : 128;
	const FColor Colour(Bright, Bright, Bright);
	const FSD2HudCountKind& Kind = Now.bCountsRingOut ? C.RingOut : C.Pin;
	const int32 Depth = FMath::Clamp(Now.Count + 1, 1, 4);
	On(C.Side);
	Number(Kind.Font, Now.Count, C.Middle, Colour);
	Picture(Kind.Label.Picture, C.Middle + Kind.Label.Corner, Depth, Colour);
	Picture(C.Frame.Picture, C.Middle + C.Frame.Corner, Depth, Colour);
}

void FSD2HudPainter::FlyBy(int32 Frame)
{
	const FSD2HudFlyBy& F = Look.FlyBy;
	const FIntPoint Texels = Look.SmackDown ? Look.SmackDown->GetImportedSize() : FIntPoint::ZeroValue, Size = Texels * F.Size;
	const int32 X = USD2HudData::Width - F.Speed * Frame;
	if (X + Size.X <= 0)
	{
		return;
	}
	if (FSD2PsxPrim* P = USD2PsxCanvasWidget::AddQuad(Out, Look.SmackDown, X, F.Height, Size.X, Size.Y, 0, 0, Texels.X, Texels.Y, F.Colour, ESD2PsxBlend::Average, OnThePlate))
	{
		P->Anchor = FMath::Clamp(float(X + Size.X) / float(USD2HudData::Width + Size.X), 0.0f, 1.0f);       // in at the right edge, out at the left one
	}
}

void FSD2HudPainter::Loading()
{
	const FSD2HudNotice& L = Look.Loading;
	On(L.Window.Side);
	const int32 Dots = SD2::HasOriginalFaults() ? 0 : L.Dots, Room = Dots * L.DotStep / 2;
	FSD2HudWindow Around = L.Window;
	Around.Corner.X -= Room;
	Around.Size.X += 2 * Room;
	Window(Around);
	const FIntPoint Corner = L.Text.Corner - FIntPoint(Room, 0);
	Text(L.Text.Font, L.Text.Text, Corner, Front);
	const int32 End = Corner.X + (L.Text.Font ? L.Text.Font->WidthOf(L.Text.Text) : 0);
	for (int32 i = 0; i < Dots; ++i)
	{
		Box(FIntPoint(End + L.FirstDot.X + i * L.DotStep, Corner.Y + L.FirstDot.Y), FIntPoint(L.DotSize, L.DotSize), L.DotColour, Front);
	}
}

void FSD2HudPainter::Countdown(int32 Seconds)
{
	const FSD2HudCountdown& C = Look.Countdown;
	On(C.Window.Side);
	Window(C.Window);
	Number(C.Number.Font, Seconds, C.Number.Middle);
}

void FSD2HudPainter::Beaten(int32 Men)
{
	On(ESD2HudSide::Middle);
	Text(Look.Beaten.Text.Font, Look.Beaten.Text.Text, Look.Beaten.Text.Corner, Front);
	Number(Look.Beaten.Number.Font, Men, Look.Beaten.Number.Middle);
}
