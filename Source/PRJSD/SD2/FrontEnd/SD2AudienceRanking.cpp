// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2AudienceRanking.h"
#include "SD2/Data/SD2PpvScreensData.h"
#include "SD2/Data/SD2SeasonData.h"
#include "SD2/FrontEnd/SD2CardView.h"
#include "SD2/Ppv/SD2PpvSubsystem.h"
#include "SD2/Wrestler/SD2Locomotion.h"

using namespace SD2Menu;

// ---------------------------------------------------------------------------------------------------------------- the rows

void FSD2AudienceList::Begin(const FSD2PpvContext& Ctx, bool bInMatches)
{
	// 0x800c8aec
	const FSD2PpvRecords& Records = Ctx.Ppv->Records;
	Art = Ctx.Art;
	Look = &Ctx.Look->Ranking;
	Data = Ctx.Ppv->GetSeason();
	bMatches = bInMatches;
	Middle = Look->Middle;
	Speed = Look->Speed;
	Row = Moving = Wanted = 0;
	Rows.Reset();
	if (!bMatches)
	{
		for (const FSD2PpvShowRecord& R : Records.Shows)
		{
			Rows.Add({ R.Name, R.Rating, Look->ShowHeight });
		}
	}
	else
	{
		const FSD2CardRowPainter Painter(*Art, Look->MatchRows, *Data);
		for (const FSD2PpvMatchRecord& R : Records.Matches)
		{
			FRow New{ R.Show, R.Rating, 0, R.Number, R.Get(*Data) };
			FSD2CardRow OnACard;
			OnACard.Match = &New.Match;
			New.Height = Painter.HeightOf(OnACard);
			if (New.Height > 0)                                                  // (else the game has no such kind of match any more)
			{
				Rows.Add(MoveTemp(New));
			}
		}
	}
	Top = 0;
	Top = -TopOf(Rows.Num());
}

const FSD2AudienceRowLook& FSD2AudienceList::GetRowLook() const
{
	return bMatches ? Look->Matches : Look->Shows;
}

void FSD2AudienceList::Draw(FSD2MenuCanvas& C) const
{
	// 0x800c961c, 0x800c99d8
	const FSD2AudienceRowLook& L = GetRowLook();
	const FSD2CardRowPainter Painter(*Art, Look->MatchRows, *Data);
	int32 Y = Top;
	auto Write = [&C, &Y](const FSD2MenuTextLook& T, const FString& S, int32 X) { C.Text(T.Font, S, X, Y + T.Place.Y, Word(T.Colour, T.bGlows ? Semi : 0), T.Depth); };
	for (int32 i = 0; i < Rows.Num(); ++i)
	{
		const FRow& R = Rows[i];
		C.Rect(Look->Line, FIntPoint(0, Y));
		FSD2MenuTextLook Number = L.Number;
		Number.Colour = i == 0 ? L.FirstColour : Number.Colour;
		Write(Number, Look->Numbers.IsValidIndex(i) ? Look->Numbers[i] : FString::FromInt(i + 1), Number.Place.X);
		const int32 Wide = C.WidthOf(L.Show.Font, R.Show);
		Write(L.Show, R.Show, L.Show.Place.X - (L.bShowEndsThere ? Wide : Wide >> 1));
		const FString Rating = FString::Printf(TEXT("%d.%d%%"), R.Rating / 10, R.Rating % 10);
		Write(L.Rating, Rating, L.Rating.Place.X - C.WidthOf(L.Rating.Font, Rating));
		if (bMatches)
		{
			FSD2CardRow OnACard;
			OnACard.Match = &R.Match;
			OnACard.Number = R.Number;
			OnACard.bShowsResult = true;
			Painter.Draw(C, OnACard, Y, Look->MatchRows.Bright);
		}
		Y += R.Height;
	}
	C.Rect(Look->Line, FIntPoint(0, Y));
}

// ---------------------------------------------------------------------------------------------------------------- the screen

FSD2AudienceRanking::FSD2AudienceRanking(FSD2PpvContext& InCtx) : FSD2PpvScreen(InCtx)
{
	// 0x800c87e8
	const FSD2BallColumnLook& Column = Look().Column;
	Ctx.World.Reset();
	Ctx.Bg->Header.Reset();
	Ctx.Bg->Prompts = ESD2MenuPrompts::None;
	TArray<UTexture2D*> Labels;
	for (const FSD2PpvWord& W : Look().Words)
	{
		Labels.Add(W.Label);
	}
	Menu.Build(Ctx.World, Column.Balls, Labels, Column.Place, Column.Step, Column.Depth);
	Menu.FlyIn(Ctx.World, Column.FlyFrames, Ctx.Sounds);
	Arrows.Start(Look().Arrows);
	Arrows.bBack = Arrows.bOn = false;
	DropName(false);
	Go(EPhase::NameFalls);
}

const FSD2AudienceRankingLook& FSD2AudienceRanking::Look() const
{
	return Ctx.Look->Ranking;
}

void FSD2AudienceRanking::DropName(bool bOfAList)
{
	// 0x800aa634
	Name = Ctx.World.Spawn<FSD2MenuHeaderObj>();
	Name->Own = bOfAList ? &Look().ListName : nullptr;
	Name->Start(Ctx.World.GetBackground(), Look().Name);
}

void FSD2AudienceRanking::DrawName(FSD2MenuCanvas& C) const
{
	if (!Name)
	{
		const FSD2MenuBackgroundLook& Back = Ctx.World.GetBackground();
		const FSD2MenuTextLook& T = HasRows() ? Look().ListName : Back.Name;
		C.TextUp(T.Font, Look().Name, T.Place.X, T.Place.Y, Word(Look().NameColour, Semi), T.Depth, Back.NameStretch);
	}
}

void FSD2AudienceRanking::DrawRows(FSD2MenuCanvas& C)
{
	// 0x800c8ee4
	const int32 Last = Rows.GetNum() - 1;
	Arrows.bBack = Phase == EPhase::List && (Rows.Row > 0 || Rows.Moving != 0);
	Arrows.bOn = Phase == EPhase::List && (Rows.Row < Last || Rows.Moving != 0);
	if (Rows.Row != LastRow)
	{
		Arrows.Jump(Rows.Row > LastRow ? 1 : -1);
		LastRow = Rows.Row;
	}
	Rows.Move(Ctx.Sounds);
	Rows.Draw(C);
	Strip.Move(Look().Strip, [this, &C](int32 Y)
	{
		for (const FSD2PpvSidePicture& P : Rows.GetRowLook().Strip)
		{
			DrawOnItsSide(C, P.Picture, P.Look.Place.X, Y + P.Look.Place.Y, P.Look.Size, P.Look.Colour, P.Look.Depth);
		}
	});
}

void FSD2AudienceRanking::MenuInput()
{
	// 0x800c8aec
	const uint16 Edge = Ctx.Pad.Edge(), Pressed = Ctx.Pad.EdgeRepeat();
	if (Pressed & SD2Pad::Down)
	{
		Menu.Go(1, Ctx.Sounds);
	}
	if (Pressed & SD2Pad::Up)
	{
		Menu.Go(-1, Ctx.Sounds);
	}
	const ESD2PpvEntry Chosen = Look().Words.IsValidIndex(Menu.Cursor) ? Look().Words[Menu.Cursor].Opens : ESD2PpvEntry::Exit;
	if (Edge & SD2Pad::Cross)
	{
		Ctx.Play(ESD2MenuSound::Select);
		if (Chosen == ESD2PpvEntry::Exit)
		{
			Go(EPhase::Decided);
			return;
		}
		Menu.Darken(Look().Column.DarkBallColour, Look().Column.DarkWordColour);
		Rows.Begin(Ctx, Chosen == ESD2PpvEntry::BestMatches);
		Strip.Begin(Look().Strip);
		LastRow = 0;
		DropName(true);
		Go(EPhase::RowsCome);
	}
	else if (Edge & SD2Pad::Triangle)
	{
		Ctx.Play(ESD2MenuSound::Back);
		Go(EPhase::Decided);
	}
}

void FSD2AudienceRanking::ListInput()
{
	// 0x800c8d10: Triangle ends it at any time
	Rows.Press(Ctx.Pad, Ctx.Sounds);
	const uint16 Edge = Ctx.Pad.Edge();
	const bool bBack = (Edge & SD2Pad::Triangle) != 0, bCross = (Edge & SD2Pad::Cross) != 0;
	if (!bBack && !(bCross && Rows.Moving == 0))
	{
		return;
	}
	if (bBack)
	{
		Ctx.Play(ESD2MenuSound::Back);
	}
	if (bCross)
	{
		Ctx.Play(ESD2MenuSound::Select);
	}
	Go(EPhase::RowsLeave);
}

bool FSD2AudienceRanking::Tick(FSD2MenuCanvas& C)
{
	C.bCutsAtTheEdge = true;
	Arrows.Update();                                                         // (as they were left; they pulse whether they can be seen or not)
	Arrows.Draw(C, FIntPoint::ZeroValue);
	// 0x800c89cc: what has changed since the last frame
	if (Phase == EPhase::RowsCome && (Rows.GetNum() == 0 || Rows.ScrollTo(0, -1, Look().RollSpeed)))
	{
		Name->bAlive = false;
		Name.Reset();
		Go(EPhase::List);
	}
	else if (Phase == EPhase::RowsLeave)
	{
		Rows.Top += Look().RollSpeed;
		if (Rows.Top > Look().GoneAt)
		{
			Menu.Brighten();
			DropName(false);
			Go(EPhase::NameFalls);
		}
	}
	Ctx.Read();
	DrawName(C);
	Menu.Pulse();
	if (HasRows())
	{
		DrawRows(C);
	}
	else
	{
		Arrows.bBack = Arrows.bOn = false;
	}
	Ctx.World.Frame();
	++PhaseFrame;
	switch (Phase)
	{
	case EPhase::NameFalls:
		if (PhaseFrame >= Look().NameFrames && !Name->Busy())
		{
			Name->bAlive = false;
			Name.Reset();
			if (!bHasPrompts)
			{
				bHasPrompts = true;
				Ctx.Bg->Prompts = ESD2MenuPrompts::OnTheRight;
				Ctx.Bg->FadePromptsIn();
			}
			Go(EPhase::Waits);
		}
		break;
	case EPhase::Waits:
		MenuInput();
		break;
	case EPhase::List:
		ListInput();
		break;
	case EPhase::Decided:
		Menu.FlyOut(Look().Column.FlyFrames, Ctx.Sounds);
		Ctx.Bg->FadePromptsOut();
		Go(EPhase::MenuCloses);
		break;
	case EPhase::MenuCloses:
		if (PhaseFrame >= Look().OutFrames)
		{
			Ctx.World.Reset();
			Next = ESD2PpvScreen::FirstMenu;
		}
		break;
	default:
		break;
	}
	return true;
}

FString FSD2AudienceRanking::DebugState() const
{
	static const TCHAR* Names[] = { TEXT("NameFalls"), TEXT("Waits"), TEXT("RowsCome"), TEXT("List"), TEXT("RowsLeave"), TEXT("Decided"), TEXT("MenuCloses") };
	return FString::Printf(TEXT("audience ranking %s/%d cursor %d row %d top %d moving %d"), Names[int32(Phase)], PhaseFrame, Menu.Cursor, Rows.Row, Rows.Top, Rows.Moving);
}
