// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2BeltRecords.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2SeasonScreensData.h"
#include "SD2/Data/SD2TitleData.h"
#include "SD2/Match/SD2MatchSetup.h"
#include "SD2/Season/SD2SeasonSubsystem.h"
#include "SD2/Wrestler/SD2Locomotion.h"

using namespace SD2Menu;

FSD2BeltRecords::FSD2BeltRecords(FSD2SeasonContext& InCtx) : FSD2SeasonScreen(InCtx), Look(InCtx.Look->BeltRecords)
{
	Ctx.Bg->Prompts = ESD2MenuPrompts::OnTheRight;
	Heading = MakeShared<FSD2MenuHeaderObj>();
	Heading->Start(Look.Program.Background, Look.Program.Name);
	At = MakeShared<FSD2MenuPlaced>();
	Open(EPage::Titles);
}

const FSD2TitleHistory* FSD2BeltRecords::GetHistory(int32 Which) const
{
	const TArray<FSD2TitleHistory>& All = Ctx.Season->GetSetup().GetRankings().Histories;
	return All.IsValidIndex(Which) ? &All[Which] : nullptr;
}

bool FSD2BeltRecords::IsForTeams(int32 Which) const
{
	const FSD2TitleHistory* History = GetHistory(Which);
	return History && History->Title == Ctx.Season->GetSetup().GetRankings().TeamTitle();
}

void FSD2BeltRecords::Open(EPage Which)
{
	Page = Which;
	Phase = EPhase::Opens;
	PhaseFrame = 0;
	Pause = 0;
	bTurnsTitles = false;
	Ctx.World.Reset();
	Ctx.World.Objects.Add(Heading);
	if (Page == EPage::Titles)
	{
		TArray<UTexture2D*> Words;
		for (const FSD2BeltRecordsWord& Word : Look.Words)
		{
			Words.Add(Word.Label);
		}
		Menu.Build(Ctx.World, Look.Column.Balls, Words, Look.Column.Place, Look.Column.Step, Look.Column.Depth);
		Menu.FlyIn(Ctx.World, Look.Column.FlyFrames, Ctx.Sounds);
		Arrows.Start(Look.Title.Arrows);
		Arrows.bShown = false;
	}
	else
	{
		Arrows.Start(Look.List.Arrows);
	}
	ShowTitle();
	At->X = 0;
	Ctx.World.Tween(At, FSD2MenuTween::EWhat::Y, Look.Moves.From, 0, Look.Moves.FlyFrames);
	Lines.Start(Look.Moves.FlyFrames / 2);
	Ctx.Play(ESD2MenuSound::Whoosh);
}

void FSD2BeltRecords::ShowTitle()
{
	// RecordList_ctor 0x800b44fc: the newest champion is the last row that can be seen
	Shown = Title;
	const FSD2TitleHistory* History = GetHistory(Shown);
	const int32 Height = (History ? History->Reigns.Num() : 0) * (IsForTeams(Shown) ? Look.List.Team : Look.List.Man).Step;
	const FSD2MenuWindowLook& Window = Look.List.RowsWindow;
	MaxScroll = Height > Look.List.ScrollsAbove ? Height - (Window.End.Y - Window.Corner.Y) : 0;
	Scroll = MaxScroll;
	ScrollFrame = INDEX_NONE;
	MoreArrows.Start(Look.List.MoreArrows);
	MoreArrows.bShown = MaxScroll > 0;
	MoreArrows.bOn = false;
}

void FSD2BeltRecords::Turn(int32 By)
{
	// TitlePage_next 0x800b3a34, Records_next 0x800b51a8: this one goes to the side, then the next one comes from the other. No sound
	const int32 Num = Ctx.Season->GetSetup().GetRankings().Histories.Num();
	if (Pause > 0 || Num == 0)
	{
		return;
	}
	Pause = Look.Moves.TurnPause;
	Title = (Title + By + Num) % Num;
	Arrows.Jump(By);
	Lines.Start(Look.Moves.TurnFrames);
	const int32 Far = -By * Look.Moves.TurnDistance;
	Ctx.World.Tween(At, FSD2MenuTween::EWhat::X, 0, Far, Look.Moves.TurnFrames)->Then = [this, Far](FSD2MenuWorld& Wd)
	{
		ShowTitle();
		Wd.Tween(At, FSD2MenuTween::EWhat::X, -Far, 0, Look.Moves.TurnFrames);
	};
}

void FSD2BeltRecords::Move(int32 By)
{
	// RecordList_down 0x800b4da0, RecordList_up 0x800b4e18
	if (ScrollFrame == INDEX_NONE && (By > 0 ? Scroll < MaxScroll : Scroll > 0))
	{
		ScrollFrame = 0;
		ScrollFrom = Scroll;
		ScrollTo = Scroll + By * Look.List.ScrollStep;
		MoreArrows.Jump(By);
		Ctx.Play(ESD2MenuSound::Move);
	}
}

void FSD2BeltRecords::UpdateScroll()
{
	// RecordList_update 0x800b4a2c: on its way both arrows are there, at an end one is not
	if (ScrollFrame == INDEX_NONE)
	{
		return;
	}
	const bool bThere = ScrollFrame >= Look.List.ScrollFrames;
	Scroll = bThere ? ScrollTo : ScrollFrom + ((ScrollTo - ScrollFrom) * ScrollFrame * 0x100 / Look.List.ScrollFrames >> 8);
	MoreArrows.bBack = bThere ? Scroll > 0 : Scroll >= 0;
	MoreArrows.bOn = bThere ? Scroll < MaxScroll : Scroll <= MaxScroll;
	ScrollFrame = bThere || Scroll < 0 || Scroll > MaxScroll ? INDEX_NONE : ScrollFrame + 1;
	Scroll = FMath::Clamp(Scroll, 0, MaxScroll);
}

void FSD2BeltRecords::InputTitles()
{
	const uint16 Edge = Ctx.Pad.Edge(), Pressed = Ctx.Pad.EdgeRepeat();
	if (!bTurnsTitles)
	{
		if (Pressed & SD2Pad::Up)
		{
			Menu.Go(-1, Ctx.Sounds);
		}
		if (Pressed & SD2Pad::Down)
		{
			Menu.Go(1, Ctx.Sounds);
		}
	}
	else
	{
		if (Pressed & SD2Pad::Left)
		{
			Turn(-1);
		}
		if (Pressed & SD2Pad::Right)
		{
			Turn(1);
		}
	}
	for (const uint16 Button : { SD2Pad::Cross, SD2Pad::Triangle })
	{
		if ((Edge & Button) == 0)
		{
			continue;
		}
		if (bTurnsTitles)
		{
			bTurnsTitles = Arrows.bShown = false;
			Menu.Brighten();
		}
		else if (Button == SD2Pad::Cross && Look.Words[Menu.Cursor].Opens == ESD2BeltRecordsEntry::Titles)
		{
			bTurnsTitles = Arrows.bShown = true;
			Menu.Darken(Look.Column.DarkBallColour, Look.Column.DarkWordColour);
		}
		else
		{
			bLeaves = Button == SD2Pad::Triangle || Look.Words[Menu.Cursor].Opens != ESD2BeltRecordsEntry::Records;
			Phase = EPhase::Closes;
		}
		Ctx.Play(Button == SD2Pad::Cross ? ESD2MenuSound::Select : ESD2MenuSound::Back);
	}
}

void FSD2BeltRecords::InputRecords()
{
	const uint16 Edge = Ctx.Pad.Edge(), Pressed = Ctx.Pad.EdgeRepeat();
	if (Pressed & SD2Pad::Left)
	{
		Turn(-1);
	}
	if (Pressed & SD2Pad::Right)
	{
		Turn(1);
	}
	if (Pressed & SD2Pad::Up)
	{
		Move(-1);
	}
	if (Pressed & SD2Pad::Down)
	{
		Move(1);
	}
	if (Edge & (SD2Pad::Cross | SD2Pad::Triangle))
	{
		Phase = EPhase::Closes;
		Ctx.Play(Edge & SD2Pad::Cross ? ESD2MenuSound::Select : ESD2MenuSound::Back);
	}
}

void FSD2BeltRecords::Leave()
{
	// TitlePage_close 0x800b3ebc, Records_close 0x800b54f4
	if (Page == EPage::Titles)
	{
		Menu.FlyOut(Look.Column.FlyFrames, Ctx.Sounds);
	}
	Ctx.World.Tween(At, FSD2MenuTween::EWhat::Y, 0, Look.Moves.To, Look.Moves.FlyFrames);
	Lines.Hide();
}

void FSD2BeltRecords::Centred(FSD2MenuCanvas& C, const FSD2MenuTextLook& Where, const FString& Text, FIntPoint By) const
{
	C.Text(Where.Font, Text, Where.Place.X + By.X - WidthOf(Where.Font, Text) / 2, Where.Place.Y + By.Y, Word(Where.Colour), Where.Depth);
}

void FSD2BeltRecords::DrawTitle(FSD2MenuCanvas& C) const
{
	// TitlePage_place 0x800b3270, TitlePage_show 0x800b3590
	const FSD2BeltTitleLook& L = Look.Title;
	const FSD2TitleHistory* History = GetHistory(Shown);
	const USD2TitleLibrary* Titles = USD2GameData::GetTitles();
	const USD2TitleData* Data = History && Titles ? Titles->Find(History->Title) : nullptr;
	const FIntPoint By(At->X, At->Y);
	const int32 First = C.Prims.Num();
	if (Data)
	{
		Centred(C, L.Name, Data->DisplayName, By);
		if (UTexture2D* Belt = Ctx.Art->Load(Data->Picture))
		{
			const FIntPoint Size = SizeOf(Belt) * L.BeltScale;
			C.Quad(Belt, L.BeltPlace.X + By.X, L.BeltPlace.Y + By.Y, Size.X, Size.Y, Full, L.Depth);
		}
	}
	if (History && !History->Reigns.IsEmpty())
	{
		const FSD2TitleReign& Now = History->Reigns.Last();
		const bool bTeam = IsForTeams(Shown);
		Centred(C, bTeam ? L.FirstOfTeam : L.Champion, Ctx.NameOf(Now.First), By);
		if (bTeam)
		{
			Centred(C, L.SecondOfTeam, Ctx.NameOf(Now.Second), By);
			Centred(C, L.AndLook, L.And, By);
		}
		Centred(C, L.Defences, FString::Format(*Look.Defences, { Now.Defences }), By);
	}
	for (FSD2MenuBarLook Line : L.Lines)
	{
		if (Lines.IsVisible())
		{
			Line.Colour = Lines.Of(Line.Colour);
			C.Rect(Line);
		}
	}
	C.Clip(First, L.Window);
	Arrows.Draw(C, FIntPoint(0, By.Y));
}

void FSD2BeltRecords::DrawRecords(FSD2MenuCanvas& C) const
{
	// RecordList_place 0x800b4bc8, RecordRow_place 0x800b41d8, RecordRow_fill 0x800b42cc
	const FSD2BeltListLook& L = Look.List;
	const bool bTeams = IsForTeams(Shown);
	const FSD2BeltRowLook& Row = bTeams ? L.Team : L.Man;
	// (in SD2 numbers and defences go to where they are for the next title at once, while the list still leaves)
	const FSD2BeltRowLook& Places = SD2::HasOriginalFaults() && IsForTeams(Title) != bTeams ? (bTeams ? L.Man : L.Team) : Row;
	const FSD2TitleHistory* History = GetHistory(Shown);
	const USD2TitleLibrary* Titles = USD2GameData::GetTitles();
	const USD2TitleData* Data = History && Titles ? Titles->Find(History->Title) : nullptr;
	const FIntPoint By(At->X, At->Y);
	int32 First = C.Prims.Num();
	if (Data)
	{
		Centred(C, L.Name, Data->DisplayName, By);
	}
	if (Lines.IsVisible())
	{
		FSD2MenuBarLook Line = L.Line;
		Line.Colour = Lines.Of(Line.Colour);
		C.Rect(Line);
	}
	MoreArrows.Draw(C, By);
	C.Clip(First, L.Window);
	First = C.Prims.Num();
	const int32 Num = History ? History->Reigns.Num() : 0;
	for (int32 i = 0; i < Num; ++i)
	{
		const FSD2TitleReign& Reign = History->Reigns[i];
		const int32 Y = By.Y + i * Row.Step - Scroll;
		auto Write = [&C, &By, Y](const FSD2MenuTextLook& Where, const FString& Text) { C.Text(Where.Font, Text, Where.Place.X + By.X, Where.Place.Y + Y, Word(Where.Colour), Where.Depth); };
		// the last ones keep the number they had
		Write(Places.Number, Ordinal(i + 1 + FMath::Max(0, History->Count - Num), L.NumberEnds));
		Write(Row.Name, Ctx.NameOf(Reign.First));
		if (bTeams)
		{
			Write(Row.SecondName, FString::Format(*L.Second, { Ctx.NameOf(Reign.Second) }));
		}
		Write(Places.Defences, FString::Format(*Look.Defences, { Reign.Defences }));
	}
	C.Clip(First, L.RowsWindow);
	Arrows.Draw(C, FIntPoint(0, By.Y));
}

bool FSD2BeltRecords::Tick(FSD2MenuCanvas& C)
{
	Ctx.Read();
	C.bCutsAtTheEdge = true;
	if (Phase == EPhase::Waits)
	{
		Page == EPage::Titles ? InputTitles() : InputRecords();
	}
	// as the original's objects go: the arrows, then what moves the rows, then the page. The light round the ball is only seen a frame later
	Arrows.Update();
	MoreArrows.Update();
	Pause = FMath::Max(0, Pause - 1);
	UpdateScroll();
	Lines.Update();
	Ctx.World.Update();
	Page == EPage::Titles ? DrawTitle(C) : DrawRecords(C);
	Ctx.World.Draw();
	if (Page == EPage::Titles)
	{
		Menu.Pulse();
	}
	++PhaseFrame;
	if (Phase == EPhase::Opens && PhaseFrame >= Look.Moves.InFrames)
	{
		Phase = EPhase::Waits;
		PhaseFrame = 0;
	}
	else if (Phase == EPhase::Waits)
	{
		PhaseFrame = 0;
	}
	else if (Phase == EPhase::Closes && PhaseFrame == 1)
	{
		// (the frame of the button is still one of the page)
		Leave();
	}
	else if (Phase == EPhase::Closes && PhaseFrame > Look.Moves.OutFrames)
	{
		if (Page == EPage::Titles && bLeaves)
		{
			Next = Ctx.Home;
		}
		else
		{
			Open(Page == EPage::Titles ? EPage::Records : EPage::Titles);
		}
	}
	return true;
}

FString FSD2BeltRecords::DebugState() const
{
	static const TCHAR* Names[] = { TEXT("Opens"), TEXT("Waits"), TEXT("Closes") };
	return FString::Printf(TEXT("belt records %s %s/%d cursor %d%s title %d scroll %d of %d"), Page == EPage::Titles ? TEXT("titles") : TEXT("records"), Names[int32(Phase)], PhaseFrame,
		Menu.Cursor, bTurnsTitles ? TEXT(" turns") : TEXT(""), Shown, Scroll, MaxScroll);
}
