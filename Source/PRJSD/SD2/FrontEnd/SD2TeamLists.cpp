// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2TeamLists.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Data/SD2EntranceData.h"
#include "SD2/Data/SD2FontData.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2TeamData.h"
#include "SD2/Data/SD2TeamScreensData.h"
#include "SD2/Data/SD2WrestlerData.h"

using namespace SD2Menu;

/** 0x800b3ca8: From before the first of these frames, To behind the last */
static int32 Between(int32 From, int32 To, int32 T, int32 Frames)
{
	return T >= Frames ? To : From + (((To - From) * T * 0x100 / Frames) >> 8);
}

int32 FSD2TeamSlide::Of(int32 Y) const
{
	return Way == EWay::Stands ? Y : Way == EWay::Comes ? Between(From, Y, T, Frames) : Between(Y, To, T, Frames);
}

// ================================================================================================================ a list

int32 FSD2TeamList::Shown() const
{
	return FMath::Min(Look->Shown, Num);
}

void FSD2TeamList::Begin(const FSD2TeamListLook& InLook, int32 InNum, int32 First)
{
	// 0x800b1ed4, 0x800b2364: a row that wouldn't be in the window becomes the last one there
	Look = &InLook;
	Num = InNum;
	const int32 Index = FMath::Clamp(First, 0, FMath::Max(0, Num - 1));
	Top = Seen = FMath::Max(0, Index - Shown() + 1);
	Row = Index - Top;
	Rest = Offset = 0;
	T = INDEX_NONE;
	bHas = true;
	Arrows.Start(Look->Arrows);
	SetArrows();
}

void FSD2TeamList::SetArrows()
{
	// (0x800b6360: SD2 makes two rows more than are seen, and arrows only for what is not even in those: RE/original_bugs.md P20)
	constexpr int32 RowsNotSeen = 2;
	const bool bHasSome = !SD2::HasOriginalFaults() || Num > Shown() + RowsNotSeen;
	Arrows.bBack = bHasSome && Top > 0;
	Arrows.bOn = bHasSome && Top + Shown() < Num;
}

void FSD2TeamList::Take(bool bInHas)
{
	bHas = bInHas;
	Arrows.bShown = bHas;
}

void FSD2TeamList::Roll(int32 By, TArray<ESD2MenuSound>& Sounds)
{
	// on: the rows go up, and then the next one is the first. Back: that one is the first at once, and the rows come down
	Top += By;
	Seen = By < 0 ? Top : Seen;
	Way = By;
	T = 0;
	Rest = Look->ScrollFrames + (By > 0 || Look->bBothArrowsMeanwhile ? 1 : 0);
	Arrows.Jump(By);
	if (!Look->bBothArrowsMeanwhile)
	{
		SetArrows();
	}
	Sounds.Add(ESD2MenuSound::Move);
}

void FSD2TeamList::Go(int32 By, TArray<ESD2MenuSound>& Sounds)
{
	if (Rest < 1 && Top + By >= 0 && Top + By + Shown() <= Num)
	{
		Roll(By, Sounds);
	}
}

void FSD2TeamList::Update(FSD2MenuWorld& Wd)
{
	Rest = FMath::Max(0, Rest - 1);
	Arrows.Update();
	if (T == INDEX_NONE)
	{
		return;
	}
	if (Look->bBothArrowsMeanwhile)
	{
		Arrows.bBack = Arrows.bOn = true;
	}
	if (T >= Look->ScrollFrames)
	{
		T = INDEX_NONE;
		Offset = 0;
		Seen = Top;
		SetArrows();
		return;
	}
	// (the pairs count how far they have come, the others where their rows are: that is rounded the other way)
	const int32 From = Way > 0 ? 0 : -Look->Step, To = Way > 0 ? -Look->Step : 0;
	Offset = Look->bBothArrowsMeanwhile ? -Between(-From, -To, T, Look->ScrollFrames) : Between(From, To, T, Look->ScrollFrames);
	++T;
}

void FSD2TeamList::DrawRows(const FSD2TeamSlide& Slide, FDrawRow DrawRow) const
{
	int32 Y = Slide.Of(Look->Place.Y) + Offset;
	for (int32 i = Seen; i < Num && Y - Look->Step <= Look->Window.End.Y; ++i, Y += Look->Step)
	{
		DrawRow(i, FIntPoint(Look->Place.X, Y));
	}
}

void FSD2TeamList::DrawArrows(FSD2MenuCanvas& C, const FSD2TeamSlide& Slide) const
{
	Arrows.Draw(C, FIntPoint(Look->Place.X, Slide.Of(Look->Place.Y)));
}

void FSD2TeamList::Draw(FSD2MenuCanvas& C, const FSD2TeamSlide& Slide, FDrawRow DrawRow) const
{
	const int32 First = C.Prims.Num();
	DrawRows(Slide, DrawRow);
	C.Clip(First, Look->Window);
	DrawArrows(C, Slide);
}

FString FSD2TeamList::DebugState() const
{
	return FString::Printf(TEXT("list %d of %d top %d%s%s"), GetIndex(), Num, Top, bHas ? TEXT(" has the buttons") : TEXT(""), T != INDEX_NONE ? TEXT(" moves") : TEXT(""));
}

// ================================================================================================================ a choice

void FSD2TeamChoice::Begin(const FSD2TeamChoiceLook& InLook, int32 InNum, int32 First)
{
	Choice = &InLook;
	FSD2TeamList::Begin(InLook.List, InNum, First);
	Pulse = 0;
	BallT = INDEX_NONE;
	BallY = RowY();
	bHangs = true;
}

int32 FSD2TeamChoice::RowY() const
{
	return Row * Look->Step;
}

void FSD2TeamChoice::MoveBall()
{
	BallFrom = BallY;
	BallT = 0;
	bHangs = false;
}

void FSD2TeamChoice::Go(int32 By, TArray<ESD2MenuSound>& Sounds)
{
	if (Row + By >= 0 && Row + By < Shown())
	{
		// also while the rows move
		Row += By;
		MoveBall();
		Sounds.Add(ESD2MenuSound::Move);
	}
	else if (Rest < 1)
	{
		if (Top + By >= 0 && Top + By + Shown() <= Num)
		{
			Roll(By, Sounds);
		}
		else if (By > 0)
		{
			Rest = Look->ScrollFrames + 1;
		}
	}
}

void FSD2TeamChoice::GoRound(int32 By)
{
	Row = Num > 0 ? (Row + By + Num) % Num : 0;
	BallY = RowY();
	BallT = INDEX_NONE;
}

void FSD2TeamChoice::Update(FSD2MenuWorld& Wd)
{
	FSD2TeamList::Update(Wd);
	Pulse = bHas || Pulse != 0 ? uint8(Pulse + Choice->PulseSpeed) : 0;
	if (BallT != INDEX_NONE)
	{
		// 0x800b2cb4: it leaves images of its glow behind
		const bool bIsThere = BallT >= Choice->BallFrames;
		BallY = Between(BallFrom, RowY(), BallT, Choice->BallFrames);
		BallT = bIsThere ? INDEX_NONE : BallT + 1;
		FSD2MenuSprite Glow;
		Glow.SetPicture(Choice->Glow.Picture);
		Glow.Centre(Look->Place.X + Choice->Glow.Place.X, Look->Place.Y + BallY + Choice->Glow.Place.Y);
		Glow.Z = Choice->Glow.Depth;
		Wd.Trail(Glow)->Window = Look->Window;
	}
}

void FSD2TeamChoice::Draw(FSD2MenuCanvas& C, const FSD2TeamSlide& Slide, FDrawChoice DrawRow) const
{
	int32 First = C.Prims.Num();
	DrawRows(Slide, [this, &DrawRow](int32 Item, FIntPoint At) { DrawRow(Item, At, Item - Seen == Row ? 128 : Choice->OthersLight); });
	if (Num > 0)
	{
		// 0x800b28d0: the line and the glow come and go on ways of their own, and the ball goes with the glow: in the middle of it (rounded down), or where its own middle is
		auto Of = [&](int32 Y) { return Choice->bInOnePiece ? Slide.Of(Look->Place.Y) + Y - Look->Place.Y : Slide.Of(Y); };
		const FSD2MenuPictureLook& Glow = Choice->Glow, & Ball = Choice->Ball;
		const FIntPoint Size = SizeOf(Glow.Picture), Small = SizeOf(Ball.Picture);
		const int32 GlowY = Look->Place.Y + BallY + Glow.Place.Y - (Size.Y >> 1), Y = Of(GlowY);
		const bool bInTheMiddle = !Choice->bInOnePiece && (bHangs || Slide.Way != FSD2TeamSlide::EWay::Stands);
		C.Sprite(Glow.Picture, Look->Place.X + Glow.Place.X - (Size.X >> 1), Y, Grey(Triangle(Pulse), Semi), Glow.Depth);
		const FSD2MenuBarLook& Line = Choice->Underline;
		C.Rect(Look->Place.X + Line.Place.X, Of(Look->Place.Y + RowY() + Line.Place.Y), Line.Size.X, Line.Size.Y, SD2Menu::Pulse(Line.Colour, Pulse) | (Line.bHalfTransparent ? Semi : 0), Line.Depth);
		if (Choice->bBallOverTheEdge)
		{
			C.Clip(First, Look->Window);
			First = C.Prims.Num() + 1;
		}
		C.Sprite(Ball.Picture, Look->Place.X + Ball.Place.X - (Small.X >> 1), Y + (bInTheMiddle ? (Size.Y - Small.Y) >> 1 : Look->Place.Y + BallY + Ball.Place.Y - (Small.Y >> 1) - GlowY),
			bHas ? Full : Word(Choice->DarkBallColour), Ball.Depth);
	}
	C.Clip(First, Look->Window);
	DrawArrows(C, Slide);
}

// ================================================================================================================ what a row shows

FColor SD2TeamDraw::Lit(const FColor& Colour, int32 Light)
{
	auto Of = [Light](uint8 Part) { return uint8((Part * Light) >> 7); };
	return FColor(Of(Colour.R), Of(Colour.G), Of(Colour.B));
}

void SD2TeamDraw::Text(FSD2MenuCanvas& C, const FSD2MenuTextLook& Look, const FString& S, FIntPoint At, const FColor& Colour)
{
	C.Text(Look.Font, S, At.X + Look.Place.X, At.Y + Look.Place.Y, Word(Colour, Look.bGlows ? Semi : 0), Look.Depth);
}

void SD2TeamDraw::Picture(FSD2MenuCanvas& C, const FSD2MenuPictureLook& Look, FIntPoint At)
{
	if (Look.Picture && C.Shows(At.Y + Look.Place.Y, SizeOf(Look.Picture).Y))
	{
		C.Sprite(Look.Picture, At.X + Look.Place.X, At.Y + Look.Place.Y, Full, Look.Depth);
	}
}

void SD2TeamDraw::StableName(FSD2MenuCanvas& C, const FSD2StableNameLook& Look, const FString& First, const FString& Second, const FColor& Colour, FIntPoint At, const FSD2TeamSlide* Slide)
{
	// (alone on a page it slides with its lines, the way its own place goes)
	const FIntPoint Now(At.X, Slide ? Slide->Of(At.Y) : At.Y);
	Text(C, Look.Name, First, Now, Colour);
	Text(C, Look.Name, Second, Now + FIntPoint(0, Look.LineStep), Colour);
	for (const FSD2MenuBarLook& Line : Look.Lines)
	{
		C.Rect(Line, Now);
	}
}

void SD2TeamDraw::Stable(FSD2MenuCanvas& C, const FSD2StableLook& Look, const FSD2Stable& Stable, int32 Index, FIntPoint At, bool bAlways, bool bIsKnown)
{
	Text(C, Look.Number, FString::Printf(TEXT("%s%d"), *Look.NumberSign, Index + 1), At, Look.Number.Colour);
	if (!bIsKnown)
	{
		StableName(C, Look.Name, Look.UnknownName, FString(), Look.UnknownColour, At);
		return;
	}
	if (!Stable.IsThere() && !bAlways)
	{
		return;
	}
	StableName(C, Look.Name, Stable.FirstLine, Stable.SecondLine, Look.Name.Name.Colour, At);
	for (int32 i = 0; i < Stable.Members.Num(); ++i)
	{
		const USD2WrestlerData* Man = Stable.Members[i].LoadSynchronous();
		Text(C, Look.Member, Man ? Man->DisplayName : FString(), At + FIntPoint(0, i * Look.MemberStep), Look.Member.Colour);
	}
	const USD2TeamLibrary* Library = USD2GameData::GetTeams();
	const FSD2StableMovie* Movie = Library ? Library->FindMovie(Stable.Movie) : nullptr;
	const FSD2StableMoves* Moves = Library ? Library->FindMoves(Stable.Entrance) : nullptr;
	Text(C, Look.Movie, Movie ? Movie->Name : FString(), At, Look.Movie.Colour);
	Picture(C, Look.MovieSign, At);
	Text(C, Look.Moves, Moves ? Moves->Name : FString(), At, Look.Moves.Colour);
	Picture(C, Look.MovesSign, At);
}

void SD2TeamDraw::Pair(FSD2MenuCanvas& C, const FSD2PairLook& Look, const FSD2ManagerPair& Pair, int32 Index, FIntPoint At, bool bWith, int32 Light)
{
	auto Name = [&](const FSD2MenuTextLook& Where, const TSoftObjectPtr<USD2WrestlerData>& Man)
	{
		if (const USD2WrestlerData* W = Man.LoadSynchronous())
		{
			Text(C, Where, W->DisplayName, At, Lit(Where.Colour, Light));
		}
	};
	Text(C, Look.Number, FString::Printf(TEXT("%s%d"), *Look.NumberSign, Index + 1), At, Lit(Look.Number.Colour, Light));
	Name(Look.Wrestler, Pair.Wrestler);
	Name(Look.Manager, Pair.Manager);
	if (bWith || !Pair.Manager.IsNull())
	{
		Text(C, Look.With, Look.WithSign, At, Lit(Look.With.Colour, Light));
	}
}
