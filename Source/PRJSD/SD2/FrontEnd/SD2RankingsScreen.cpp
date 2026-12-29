// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2RankingsScreen.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2SeasonScreensData.h"
#include "SD2/Data/SD2TitleData.h"
#include "SD2/Match/SD2MatchSetup.h"
#include "SD2/Season/SD2SeasonSubsystem.h"
#include "SD2/Wrestler/SD2Locomotion.h"

using namespace SD2Menu;

static FColor Part(const FColor& Colour, int32 Of, int32 All)
{
	return FColor(Colour.R * Of / All, Colour.G * Of / All, Colour.B * Of / All);
}

// ================================================================================================================ pages

void FSD2RankingsScreen::FPage::Slide(int32 From, int32 InTo, int32 InFrames)
{
	// Slide_ctor 0x800b5214: it makes its first step at once
	X = From;
	To = InTo;
	Frames = InFrames;
	bMoves = true;
	Step();
}

void FSD2RankingsScreen::FPage::Step()
{
	// Slide_update 0x800b5308: always the same part of what is left
	if (!bMoves)
	{
		return;
	}
	--Frames;
	if (Frames < 1)
	{
		bMoves = false;
		X = To;
	}
	else
	{
		X += (To - X) / Frames;
	}
}

FSD2RankingsScreen::FSD2RankingsScreen(FSD2SeasonContext& InCtx) : FSD2SeasonScreen(InCtx), Look(InCtx.Look->Rankings)
{
	Edited = Ctx.Season->GetSetup().GetRankings();
	for (const FSD2RankingTable& Table : Edited.Tables)
	{
		Titles.Add(Table.Title);
	}
	Titles.Append({ 0, Edited.TeamTitle() });
	// (they are there from the beginning, black)
	const FSD2MenuBackgroundLook& Background = Look.Program.Background;
	const FSD2MenuPromptPlaces& At = Background.PromptsOnTheRight;
	Ctx.Bg->Prompts = ESD2MenuPrompts::None;
	Prompts[0] = Ctx.World.Sprite(Background.SelectPrompt, At.Select.X, At.Select.Y, At.Depth, Grey(0));
	Prompts[1] = Ctx.World.Sprite(Background.BackPrompt, At.Back.X, At.Back.Y, At.Depth, Grey(0));
	Arrows.Start(Look.Arrows);
	MoreArrows.Start(Look.Men.Arrows);
	Arrows.bBack = Arrows.bOn = MoreArrows.bBack = MoreArrows.bOn = false;
	Page.Which = 0;
	Page.Slide(-Look.TurnDistance, 0, Look.TurnFrames);
	Ctx.Play(ESD2MenuSound::Drum);
}

bool FSD2RankingsScreen::HasChanged() const
{
	const FSD2Rankings& Now = Ctx.Season->GetSetup().GetRankings();
	return !(Edited.Tables == Now.Tables && Edited.Unranked == Now.Unranked);
}

int32 FSD2RankingsScreen::PageBeside(int32 Way) const
{
	// Pages_mayTurn 0x800b2b98
	int32 Which = Page.Which;
	for (int32 i = 1; i < Titles.Num(); ++i)
	{
		Which = (Which + Way + Titles.Num()) % Titles.Num();
		const bool bEmpty = IsOthers(Which) && Mode != EMode::Carries && LengthOf(Which) == 0;
		const bool bNoMen = IsForTeams(Which) && Mode != EMode::Titles;
		if (!bEmpty && !bNoMen && !(Mode == EMode::Carries && Which == TakenFrom))
		{
			return Which;
		}
	}
	return INDEX_NONE;
}

bool FSD2RankingsScreen::Turn(int32 Way, int32 Which)
{
	// Pages_turn 0x800b2ce0
	if (Which == INDEX_NONE)
	{
		return false;
	}
	Arrows.Jump(Way);
	Ctx.Play(ESD2MenuSound::Move);
	Before = Page;
	Before.Slide(0, -Way * Look.TurnDistance, Look.TurnFrames);
	Page = FPage();
	Page.Which = Which;
	Page.Slide(Way * Look.TurnDistance, 0, Look.TurnFrames);
	MoreArrows.Look = &LookOf(Which).Arrows;
	Cursor = 0;
	return true;
}

void FSD2RankingsScreen::Scroll(int32 Way)
{
	// 0x800b7d98, 0x800b7e90
	if (CanScroll(Way))
	{
		Page.Top += Way;
		Page.Way = Way;
		Page.Moved = 0;
		MoreArrows.Jump(Way);
		Ctx.Play(ESD2MenuSound::Move);
	}
}

void FSD2RankingsScreen::MoveCursor(int32 Way)
{
	// Cursor_down 0x800b2014, Cursor_up 0x800b2190: at the edge the list moves instead
	const int32 Place = Page.Top + Cursor + Way;
	if (Place < 0 || Place >= LengthOf(Page.Which))
	{
		return;
	}
	const bool bScrolls = Cursor + Way < 0 || Cursor + Way >= Look.Shown;
	Cursor += bScrolls ? 0 : Way;
	// 0x800b2560: the newest images take the place of the darkest ones
	auto LevelOf = [](const TArray<FImage>& Set) { return Set.IsEmpty() ? 0 : Set[0].Level; };
	TArray<FImage>& Set = Images[LevelOf(Images[1]) < LevelOf(Images[0]) ? 1 : 0];
	Set.Reset();
	for (int32 i = 0; i < Look.ReEnter.Images; ++i)
	{
		Set.Add({ Cursor * Look.Step - Way * Look.Step * i / Look.ReEnter.Images, Look.ReEnter.ImageBrightness - Look.ReEnter.ImageBrightness * i / Look.ReEnter.Images });
	}
	if (bScrolls)
	{
		Scroll(Way);
	}
	else
	{
		Ctx.Play(ESD2MenuSound::Move);
	}
}

// ================================================================================================================ RE-ENTER

const FSD2MenuMessage* FSD2RankingsScreen::WhyNotTake() const
{
	// Rankings_mayTake 0x800b1804
	const FSD2ReEnterRefusals& Says = Look.ReEnter.Refusals;
	const FSD2RankingTable* Table = Edited.Find(Titles[Page.Which]);
	const int32 Place = Page.Top + Cursor;
	if (Place == 0 && !IsOthers(Page.Which))
	{
		return &Says.IsChampion;
	}
	if (Table && Table->Ranked.IsValidIndex(Place) && Ctx.Season->GetRules().IsManager(Table->Ranked[Place].Man))
	{
		return &Says.IsManager;
	}
	const USD2TitleLibrary* All = USD2GameData::GetTitles();
	const USD2TitleData* Title = All ? All->Find(Titles[Page.Which]) : nullptr;
	return Title && Title->Class == ESD2TitleClass::Women && Edited.IsFull(0) ? &Says.OthersAreFull : nullptr;
}

const FSD2MenuMessage* FSD2RankingsScreen::WhyNotPut() const
{
	// Rankings_mayPlace 0x800b1918
	const FSD2ReEnterRefusals& Says = Look.ReEnter.Refusals;
	const USD2TitleLibrary* All = USD2GameData::GetTitles();
	const USD2TitleData* Title = All ? All->Find(Titles[Page.Which]) : nullptr;
	const bool bWomens = Title && Title->Class == ESD2TitleClass::Women;
	if (IsOthers(Page.Which) && Ctx.Season->GetRules().PartnerOf(Taken.Man) >= 0)
	{
		return &Says.HasManager;
	}
	if (Edited.IsWomanAmongWomen(Taken.Man) && !bWomens && !IsOthers(Page.Which))
	{
		return &Says.OnlyForWomen;
	}
	if (Edited.IsMan(Taken.Man) && bWomens)
	{
		return &Says.NotForMen;
	}
	if (!Edited.IsLight(Taken.Man) && Title && Title->Class == ESD2TitleClass::LightHeavyweights)
	{
		return &Says.TooHeavy;
	}
	return Edited.IsFull(Titles[Page.Which]) ? &Says.TitleIsFull : nullptr;
}

void FSD2RankingsScreen::Take()
{
	const FSD2RankingTable* Table = Edited.Find(Titles[Page.Which]);
	const int32 Place = Page.Top + Cursor;
	if (!Table || !Table->Ranked.IsValidIndex(Place))
	{
		return;
	}
	if (const FSD2MenuMessage* Why = WhyNotTake())
	{
		Say(*Why);
		return;
	}
	Taken = Table->Ranked[Place];
	TakenFrom = Page.Which;
	TakenPlace = Place;
	Mode = EMode::Carries;
	const bool bTurned = Turn(1);
	Mode = bTurned ? EMode::Carries : EMode::ReEnter;
	Ctx.Play(bTurned ? ESD2MenuSound::Select : ESD2MenuSound::No);
}

void FSD2RankingsScreen::Put()
{
	if (const FSD2MenuMessage* Why = WhyNotPut())
	{
		Say(*Why);
		return;
	}
	Edited.ReEnter(Titles[TakenFrom], TakenPlace, Titles[Page.Which]);
	// 0x800b32c4: the page is made anew where it is
	const int32 Which = Page.Which;
	Page = FPage();
	Page.Which = Which;
	Page.bHasRows = true;
	Mode = EMode::ReEnter;
	Ctx.Play(ESD2MenuSound::Select);
	ToTheMenu();
}

// ================================================================================================================ buttons

void FSD2RankingsScreen::ToTheMenu()
{
	Phase = EPhase::Menu;
	Menu.Brighten();
	bShowsCursor = false;
}

void FSD2RankingsScreen::Leave(bool bSave)
{
	if (bSave && HasChanged())
	{
		Ctx.Season->GetSetup().EditRankings() = Edited;
	}
	Phase = EPhase::Leaves;
	PhaseFrame = 0;
	Page.Slide(0, Look.TurnDistance, Look.TurnFrames);
	for (const TSharedPtr<FSD2MenuSprite>& Prompt : Prompts)
	{
		Ctx.World.Tween(Prompt, FSD2MenuTween::EWhat::FadeOut, Look.Program.Background.PromptBrightness, 0, Look.Times.PromptsOutFrames);
	}
}

void FSD2RankingsScreen::InputMenu()
{
	const uint16 Edge = Ctx.Pad.Edge(), Pressed = Ctx.Pad.EdgeRepeat();
	const ESD2RankingsEntry Opens = Look.Words[Menu.Cursor].Opens;
	Arrows.bBack = Arrows.bOn = MoreArrows.bBack = MoreArrows.bOn = false;
	if (Edge & SD2Pad::Triangle)
	{
		if (HasChanged())
		{
			bAsks = true;
			Box.Open(Look.Window, Look.AskToLose, Ctx.Sounds);
			return;
		}
		Leave(false);
		return;
	}
	if (Edge & SD2Pad::Cross)
	{
		if (Opens == ESD2RankingsEntry::SaveAndExit)
		{
			Leave(true);
			return;
		}
		Ctx.Play(ESD2MenuSound::Select);
		Phase = EPhase::Lists;
		Mode = Opens == ESD2RankingsEntry::ReEnter ? EMode::ReEnter : EMode::Titles;
		Menu.Darken(Look.Column.DarkBallColour, Look.Column.DarkWordColour);
		if (Mode == EMode::ReEnter && IsForTeams(Page.Which))
		{
			Turn(1);
		}
	}
	if (Pressed & SD2Pad::Up)
	{
		Menu.Go(-1, Ctx.Sounds);
	}
	else if (Pressed & SD2Pad::Down)
	{
		Menu.Go(1, Ctx.Sounds);
	}
}

void FSD2RankingsScreen::InputLists()
{
	const uint16 Edge = Ctx.Pad.Edge(), Pressed = Ctx.Pad.EdgeRepeat(), Held = Ctx.Held[0];
	Arrows.bBack = Arrows.bOn = PageBeside(1) != INDEX_NONE;
	MoreArrows.bBack = CanScroll(-1);
	MoreArrows.bOn = CanScroll(1);
	// a way only counts while none of the other two is held
	const bool bUpright = (Held & (SD2Pad::Up | SD2Pad::Down)) != 0, bSideways = (Held & (SD2Pad::Left | SD2Pad::Right)) != 0;
	if ((Pressed & SD2Pad::Right) && !bUpright)
	{
		Turn(1);
	}
	else if ((Pressed & SD2Pad::Left) && !bUpright)
	{
		Turn(-1);
	}
	else if ((Pressed & (SD2Pad::Up | SD2Pad::Down)) && !bSideways)
	{
		const int32 Way = Pressed & SD2Pad::Up ? -1 : 1;
		Mode == EMode::ReEnter ? MoveCursor(Way) : Scroll(Way);
	}
	else if (Edge & SD2Pad::Triangle)
	{
		Ctx.Play(ESD2MenuSound::Back);
		if (Mode == EMode::Carries)
		{
			Turn(-1, TakenFrom);
			Mode = EMode::ReEnter;
		}
		else
		{
			ToTheMenu();
		}
	}
	else if (Edge & SD2Pad::Cross)
	{
		switch (Mode)
		{
		case EMode::Titles:
			ToTheMenu();
			Ctx.Play(ESD2MenuSound::Select);
			break;
		case EMode::ReEnter: Take(); break;
		case EMode::Carries: Put(); break;
		}
	}
}

void FSD2RankingsScreen::Run()
{
	// Screen_frame 0x800af624, Rankings_update 0x800b0c80
	const FSD2RankingsTimes& Times = Look.Times;
	++PhaseFrame;
	if (Phase == EPhase::Opens && PhaseFrame == Times.MenuComesAfter)
	{
		Ctx.World.Spawn<FSD2MenuHeaderObj>()->Start(Look.Program.Background, Look.Program.Name);
		TArray<UTexture2D*> Words;
		for (const FSD2RankingsWord& Word : Look.Words)
		{
			Words.Add(Word.Label);
		}
		Menu.Build(Ctx.World, Look.Column.Balls, Words, Look.Column.Place, Look.Column.Step, Look.Column.Depth);
		Menu.FlyIn(Ctx.World, Look.Column.FlyFrames, Ctx.Sounds);
		bHasMenu = true;
	}
	if (Phase == EPhase::Opens && PhaseFrame == Times.PromptsComeAfter)
	{
		for (const TSharedPtr<FSD2MenuSprite>& Prompt : Prompts)
		{
			Ctx.World.Tween(Prompt, FSD2MenuTween::EWhat::Grey, 0, Look.Program.Background.PromptBrightness, Times.PromptsInFrames);
		}
	}
	if (bHasMenu)
	{
		Menu.Pulse();
	}
	if (Phase == EPhase::Opens && PhaseFrame > Times.InFrames)
	{
		Phase = EPhase::Menu;
	}
	if (Phase == EPhase::Leaves)
	{
		if (PhaseFrame == Times.MenuLeavesAfter)
		{
			Menu.FlyOut(Look.Column.FlyFrames, Ctx.Sounds);
		}
		if (PhaseFrame >= Times.OutFrames)
		{
			Next = Ctx.Home;
		}
		return;
	}
	if (Phase == EPhase::Opens || Box.IsOpen() || IsBusy())
	{
		return;
	}
	if (Before.Which != INDEX_NONE)
	{
		Before = FPage();
	}
	if (Phase == EPhase::Menu)
	{
		InputMenu();
		return;
	}
	InputLists();
	if (Page.bMoves)
	{
		MoreArrows.bBack = MoreArrows.bOn = false;
	}
	bShowsCursor = Mode == EMode::ReEnter && Phase == EPhase::Lists && !Page.bMoves;
}

// ================================================================================================================ drawing

int32 FSD2RankingsScreen::Wave(int32 Most) const
{
	const int32 Half = Look.ReEnter.PulseFrames / 2, At = Count % (2 * Half);
	return Most * (At >= Half ? At - Half : Half - 1 - At) / (Half - 1);
}

void FSD2RankingsScreen::Shine(FSD2MenuCanvas& C, const FSD2MenuTwinLineLook& Line, int32 Down, const FColor& Colour)
{
	C.Shine(Line.Place.X, Line.Place.Y + Down, Line.Width, 1, Colour, Line.Depth);
	C.Shine(Line.Place.X + Line.Second.X, Line.Place.Y + Line.Second.Y + Down, Line.Width, 1, Colour, Line.Depth);
}

void FSD2RankingsScreen::DrawRows(FSD2MenuCanvas& C, const FPage& P) const
{
	// Rows_* 0x800b6d24 .. 0x800b7590, ManRow_draw 0x800b85d8, TeamRow_draw 0x800b83d8
	if (P.Which == INDEX_NONE || !P.bHasRows)
	{
		return;
	}
	const bool bTeams = IsForTeams(P.Which);
	const FSD2RankingsPageLook& L = LookOf(P.Which);
	const FSD2RankingTable* Table = bTeams ? nullptr : Edited.Find(Titles[P.Which]);
	// on its way there is a row more: the one that leaves
	const bool bScrolls = P.Moved != INDEX_NONE;
	const int32 Rest = bScrolls ? P.Way * (Look.Step - Look.Step / Look.ScrollFrames * FMath::Min(P.Moved + 1, Look.ScrollFrames)) : 0;
	const int32 First = C.Prims.Num();
	for (int32 i = bScrolls && P.Way > 0 ? -1 : 0; i < Look.Shown + (bScrolls && P.Way < 0 ? 1 : 0); ++i)
	{
		const int32 Place = P.Top + i;
		const FIntPoint By(P.RowsX, i * Look.Step + Rest);
		auto Write = [&](const FSD2MenuTextLook& Where, const FSD2MenuBarLook& Behind, int32 Man)
		{
			const FString Name = Ctx.NameOf(Man);
			const FIntPoint At = Where.Place + By;
			C.Text(Where.Font, Name, At.X, At.Y, Word(Where.Colour, Semi), Where.Depth);
			C.Rect(At.X + Behind.Place.X, At.Y + Behind.Place.Y, Behind.Size.X + WidthOf(Where.Font, Name), Behind.Size.Y, Word(Behind.Colour, Semi), Behind.Depth);
		};
		const FString Number = !IsOthers(P.Which) && Place < LengthOf(P.Which) ? Ordinal(Place + 1, Look.NumberEnds) : FString();
		C.Text(L.Number.Font, Number, L.Number.Place.X + By.X - WidthOf(L.Number.Font, Number), L.Number.Place.Y + By.Y, Word(L.Number.Colour, Semi), L.Number.Depth);
		if (bTeams)
		{
			const FSD2RankedTeam Team = Edited.TagTeams.IsValidIndex(Place) ? Edited.TagTeams[Place] : FSD2RankedTeam();
			Write(L.Name, L.Backing, Team.First);
			Write(L.SecondName, L.SecondBacking, Team.Second);
		}
		else
		{
			Write(L.Name, L.Backing, Table && Table->Ranked.IsValidIndex(Place) ? Table->Ranked[Place].Man : INDEX_NONE);
		}
	}
	C.Clip(First, L.Window);
}

void FSD2RankingsScreen::DrawPage(FSD2MenuCanvas& C, FPage& P, bool bNamed) const
{
	// TitlePage_draw 0x800b4e50, TeamPage_draw 0x800b50d0
	if (P.Which == INDEX_NONE)
	{
		return;
	}
	const USD2TitleLibrary* All = USD2GameData::GetTitles();
	const USD2TitleData* Title = All ? All->Find(Titles[P.Which]) : nullptr;
	if (bNamed)
	{
		const FString Name = Title ? Title->DisplayName : Look.Others;
		C.TextAt(Look.Name, Name, Look.Name.Place.X - WidthOf(Look.Name.Font, Name) / 2);
	}
	const int32 First = C.Prims.Num();
	auto Champion = [&](const FSD2MenuTextLook& Where, int32 Man)
	{
		const FString Name = Ctx.NameOf(Man);
		C.TextAt(Where, Name, Where.Place.X + P.X - WidthOf(Where.Font, Name));
	};
	if (IsForTeams(P.Which) && !Edited.TagTeams.IsEmpty())
	{
		Champion(Look.Champion, Edited.TagTeams[0].First);
		Champion(Look.SecondChampion, Edited.TagTeams[0].Second);
	}
	else if (Title)
	{
		Champion(Look.Champion, Edited.Champion(Titles[P.Which]));
	}
	C.Clip(First, Look.ChampionWindow);
	if (P.bMoves)
	{
		P.RowsX = P.X;
		P.bHasRows = true;
	}
}

void FSD2RankingsScreen::DrawFrame(FSD2MenuCanvas& C) const
{
	// Rankings_drawFrame 0x800b48c0, Rankings_layFrame 0x800b4a90: a new page's places count at once
	const FSD2ReEnterLook& Again = Look.ReEnter;
	for (const int32 Height : LookOf(Page.Which).LineHeights)
	{
		Shine(C, Look.Line, Height, Part(Look.Line.Colour, Light, Look.LightFrames));
	}
	if (!IsOthers(Page.Which))
	{
		C.Sprite(Look.ChampionWord, Word(Part(Look.ChampionWordColour, Light, Look.LightFrames), Semi));
	}
	if (Mode == EMode::Carries)
	{
		const FColor& A = Again.HeadingFrom, & B = Again.HeadingTo;
		C.Sprite(Again.Heading, Word(FColor(A.R + Wave(B.R - A.R), A.G + Wave(B.G - A.G), A.B + Wave(B.B - A.B)), Semi));
		const FString Name = Ctx.NameOf(Taken.Man);
		C.TextAt(Again.Name, Name, Again.Name.Place.X - (WidthOf(Again.Name.Font, Name) >> 1));
	}
}

void FSD2RankingsScreen::DrawCursor(FSD2MenuCanvas& C)
{
	// Cursor_draw 0x800b1cd0, its after-images 0x800b23c8
	const FSD2ReEnterLook& L = Look.ReEnter;
	const int32 Down = Cursor * Look.Step;
	if (bShowsCursor)
	{
		C.Sprite(L.Ball.Picture, L.Ball.Place.X, L.Ball.Place.Y + Down, Plain, L.Ball.Depth);
		C.Sprite(L.Glow.Picture, L.Glow.Place.X, L.Glow.Place.Y + Down, Grey(Wave(L.GlowColour.R), Semi), L.Glow.Depth);
		Shine(C, L.Underline, Down, FColor(Wave(L.Underline.Colour.R), Wave(L.Underline.Colour.G), Wave(L.Underline.Colour.B)));
	}
	for (TArray<FImage>& Set : Images)
	{
		for (FImage& Image : Set)
		{
			if (Image.Level > 0)
			{
				C.Sprite(L.Glow.Picture, L.Glow.Place.X, L.Glow.Place.Y + Image.Y, Grey(Image.Level, Semi), L.ImageDepth);
				Image.Level = FMath::Max(0, Image.Level - L.ImageFade);
			}
		}
	}
}

bool FSD2RankingsScreen::Tick(FSD2MenuCanvas& C)
{
	Ctx.Read();
	C.bCutsAtTheEdge = true;
	if (Box.IsOpen())
	{
		// the window has the buttons, but all behind it goes on
		Run();
		Box.Tick(Ctx.Pad.Edge(), Ctx.Sounds);
		bAnswered = !Box.IsOpen();
	}
	else if (bAnswered)
	{
		// (the frame the window was opened in now comes to its end)
		bAnswered = false;
		if (bAsks && Box.GetAnswer() == 0)
		{
			Leave(false);
		}
	}
	else
	{
		Run();
		if (Box.IsOpen())
		{
			Run();
			Box.Tick(0, Ctx.Sounds);
		}
	}
	// as the original's objects go: the arrows, then all that moves, and the rows are drawn; then the pages say where their rows are for the next frame
	const int32 First = C.Prims.Num();
	Arrows.Update();
	MoreArrows.Update();
	Page.Step();
	Before.Step();
	Ctx.World.Update();
	DrawRows(C, Page);
	DrawRows(C, Before);
	DrawPage(C, Page, Phase != EPhase::Leaves);
	DrawPage(C, Before, false);
	const bool bMoves = Page.bMoves || Before.bMoves || Phase == EPhase::Leaves;
	Light = bMoves ? 0 : FMath::Min(Light + 1, Look.LightFrames);
	++Count;
	DrawFrame(C);
	DrawCursor(C);
	Arrows.Draw(C, FIntPoint::ZeroValue);
	MoreArrows.Draw(C, FIntPoint::ZeroValue);
	Ctx.World.Draw();
	if (Box.IsOpen() || bAnswered)
	{
		Box.Draw(C);
	}
	if (Page.Moved != INDEX_NONE && ++Page.Moved > Look.ScrollFrames)
	{
		Page.Moved = INDEX_NONE;
	}
	return true;
}

FString FSD2RankingsScreen::DebugState() const
{
	static const TCHAR* Phases[] = { TEXT("Opens"), TEXT("Menu"), TEXT("Lists"), TEXT("Leaves") };
	static const TCHAR* Modes[] = { TEXT("titles"), TEXT("re-enter"), TEXT("carries") };
	return FString::Printf(TEXT("rankings %s/%d %s cursor %d page %d row %d of %d%s%s%s"), Phases[int32(Phase)], PhaseFrame, Modes[int32(Mode)], Menu.Cursor, Page.Which, Page.Top + Cursor,
		LengthOf(Page.Which), IsBusy() ? TEXT(" busy") : TEXT(""), HasChanged() ? TEXT(" changed") : TEXT(""), Box.IsOpen() ? *(TEXT(" | ") + Box.DebugState()) : TEXT(""));
}
