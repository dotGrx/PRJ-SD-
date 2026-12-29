// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2CardScreen.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/Data/SD2SeasonData.h"
#include "SD2/Data/SD2SeasonScreensData.h"
#include "SD2/Data/SD2TournamentData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Match/Types/Tournament/SD2Tournament.h"
#include "SD2/Season/SD2SeasonSubsystem.h"
#include "SD2/Wrestler/SD2Locomotion.h"

using namespace SD2Menu;

// ================================================================================================================ the show's picture

FSD2SeasonShowPicture::FSD2SeasonShowPicture(FSD2SeasonContext& InCtx) : FSD2SeasonScreen(InCtx)
{
	Ctx.StopSong();
	const FSD2ShowKind* Show = Ctx.Season->GetRules().GetShow();
	Picture = Show ? Ctx.Art->Load(Show->Picture) : nullptr;
	Ctx.Season->GetShow().Begin(Ctx.Connected);
}

bool FSD2SeasonShowPicture::Tick(FSD2MenuCanvas& C)
{
	const FSD2ShowPictureLook& Look = Ctx.Look->ShowPicture;
	const int32 At = Frame++ - Look.BlackBefore;
	if (At == Look.MusicAfter)
	{
		Ctx.Song = Ctx.GetShowsSong();
	}
	if (Picture && At >= 0 && At < Look.Frames)
	{
		const FIntPoint Size = SizeOf(Picture);
		FSD2MenuPrim& P = C.Prims.AddDefaulted_GetRef();
		P.Tex = Picture;
		P.X = Look.Middle.X - Size.X * Look.Scale / 2;
		P.Y = Look.Middle.Y - Size.Y * Look.Scale / 2;
		P.W = Size.X * Look.Scale;
		P.H = Size.Y * Look.Scale;
		P.UW = Size.X;
		P.VH = Size.Y;
		P.Colour = Plain;
	}
	if (At + 1 >= Look.Frames + Look.BlackAfter)
	{
		Next = ESD2SeasonScreen::Card;
	}
	return true;
}

FString FSD2SeasonShowPicture::DebugState() const
{
	return FString::Printf(TEXT("the show's picture %s %d"), *GetNameSafe(Picture), Frame);
}

// ================================================================================================================ the card

FSD2SeasonCardScreen::FSD2SeasonCardScreen(FSD2SeasonContext& InCtx) : FSD2SeasonScreen(InCtx)
{
	const FSD2SeasonShow& Show = Ctx.Season->GetShow();
	Chosen = ESD2SeasonEntry::List;
	View.Begin(*Ctx.Art, Look(), Ctx.Season->GetRules());
	Ctx.World.Reset();
	Ctx.Bg->Header.Reset();
	Ctx.Bg->Prompts = ESD2MenuPrompts::None;
	Ctx.Bg->bGlobe = true;
	if (Show.GetStep() == ESD2ShowStep::Versus)
	{
		// a scene has led here: on to the match at once
		bNotSeenYet = true;
		View.Shrunk = Look().Lines.ShrinkFrames;
		View.Stand(View.MatchOf(Card().Match));
		ToVersus();
	}
	else if (Show.IsNew())
	{
		Ctx.Bg->ResetColumns();                                            // (otherwise this is the first screen, and they slide in)
		View.Row = View.LastRow = View.MatchOf(0);
		View.Top = Look().RollFrom;
		if (IsTournaments(0))
		{
			BeginTree();
		}
	}
	else
	{
		ShowMatch(true);
	}
}

const FSD2SeasonCardLook& FSD2SeasonCardScreen::Look() const
{
	return Ctx.Look->Card;
}

const FSD2SeasonCard& FSD2SeasonCardScreen::Card() const
{
	return Ctx.Season->Card;
}

// ---------------------------------------------------------------------------------------------------------------- what is drawn

FSD2CardView::EMode FSD2SeasonCardScreen::GetMode() const
{
	const bool bGoesOn = Phase == EPhase::Moves || (Phase == EPhase::MenuCloses && Chosen == ESD2SeasonEntry::NextMatch);
	return Phase == EPhase::Rolls ? FSD2CardView::EMode::Rolls : Phase == EPhase::List ? FSD2CardView::EMode::List : bGoesOn ? FSD2CardView::EMode::GoesOn : FSD2CardView::EMode::Stands;
}

void FSD2SeasonCardScreen::DrawSide(FSD2MenuCanvas& C) const
{
	const FSD2CardSideLook& Side = Look().Side;
	const FSD2SeasonState& State = Ctx.Season->State;
	auto Write = [&C](const FSD2MenuTextLook& T, const FString& S, int32 From) { C.TextUp(T.Font, S, T.Place.X, From, Word(T.Colour, Semi), T.Depth, 0); };
	if (State.Year >= 10)
	{
		Write(Side.Year, FString::FromInt(State.Year / 10), Side.TensFrom);
	}
	Write(Side.Year, FString::FromInt(State.Year % 10), Side.Year.Place.Y);
	Write(Side.Year, Side.YearWord, Side.YearWordFrom);
	Write(Side.Week, FString::FromInt(Ctx.Season->GetWeek()), Side.Week.Place.Y);
	DrawOnItsSide(C, Side.Months.IsValidIndex(State.Month - 1) ? Side.Months[State.Month - 1] : nullptr, Side.Month);
	if (State.Year > 1)
	{
		DrawOnItsSide(C, Side.SeveralYears, Side.SeveralYearsLook);
	}
}

void FSD2SeasonCardScreen::DrawCard(FSD2MenuCanvas& C)
{
	const FSD2MenuTextLook& Title = Look().Side.Show;
	const FSD2ShowKind* Show = Ctx.Season->GetRules().GetShow();
	if (Show && !Name)
	{
		C.TextUp(Title.Font, Show->Name, Title.Place.X, Title.Place.Y, Word(Title.Colour, Semi), Title.Depth, (*Ctx.Art)->Background.NameStretch);
	}
	if (Words)
	{
		Menu.Pulse();
	}
	const FSD2CardStripLook& Strip = Look().Strip;
	const FString Coming = Strip.Texts.IsValidIndex(Card().Match) ? Strip.Texts[Card().Match] : FString();
	auto WriteIt = [&C, &Strip, &Coming](int32 Y) { C.TextUp(Strip.Text.Font, Coming, Strip.Text.Place.X, Y, Word(Strip.Text.Colour), Strip.Text.Depth, 0); };
	View.Draw(C, Coming.IsEmpty() ? TFunction<void(int32)>() : WriteIt, Ctx.Sounds);
	DrawSide(C);
}

// ---------------------------------------------------------------------------------------------------------------- the menu

void FSD2SeasonCardScreen::OpenMenu(const TArray<FSD2SeasonWord>& InWords, ESD2SeasonEntry First)
{
	const FSD2BallColumnLook& Column = Look().Column;
	Words = &InWords;
	TArray<UTexture2D*> Labels;
	for (const FSD2SeasonWord& W : InWords)
	{
		Labels.Add(W.Label);
	}
	Ctx.World.Reset();
	Menu.Build(Ctx.World, Column.Balls, Labels, Column.Place, Column.Step, Column.Depth);
	Menu.Cursor = FMath::Max(0, InWords.IndexOfByPredicate([First](const FSD2SeasonWord& W) { return W.Opens == First; }));
	Menu.FlyIn(Ctx.World, Column.FlyFrames, Ctx.Sounds);
}

void FSD2SeasonCardScreen::OpenTheNextMenu()
{
	const FSD2SeasonShow& Show = Ctx.Season->GetShow();
	if (Show.AsksAgain())
	{
		OpenMenu(Look().MatchWords, ESD2SeasonEntry::Match);
	}
	else if (Show.IsAtTheEnd())
	{
		OpenMenu(Look().LastWords, ESD2SeasonEntry::List);
	}
	else
	{
		OpenMenu(Look().Words, ESD2SeasonEntry::NextMatch);
	}
	Go(EPhase::MenuOpens);
}

void FSD2SeasonCardScreen::CloseMenu()
{
	Menu.FlyOut(Look().Column.FlyFrames, Ctx.Sounds);
	Ctx.Bg->FadePromptsOut();
}

void FSD2SeasonCardScreen::ShowSelect()
{
	Ctx.Bg->Prompts = ESD2MenuPrompts::OnTheRightNoBack;
	Ctx.Bg->FadePromptsIn();
}

void FSD2SeasonCardScreen::Input()
{
	// 0x800d154c
	if (Ctx.Pad.EdgeRepeat() & SD2Pad::Down)
	{
		Menu.Go(1, Ctx.Sounds);
	}
	if (Ctx.Pad.EdgeRepeat() & SD2Pad::Up)
	{
		Menu.Go(-1, Ctx.Sounds);
	}
	if (!(Ctx.Pad.Edge() & SD2Pad::Cross) || !Words->IsValidIndex(Menu.Cursor))
	{
		return;
	}
	Chosen = (*Words)[Menu.Cursor].Opens;
	switch (Chosen)
	{
	case ESD2SeasonEntry::List:
		Ctx.Play(ESD2MenuSound::Select);
		Ctx.Bg->Prompts = ESD2MenuPrompts::OnTheRight;
		Menu.Darken(Look().Column.DarkBallColour, Look().Column.DarkWordColour);
		View.LastRow = View.Row;
		Go(EPhase::List);
		break;
	case ESD2SeasonEntry::EndOfShow:
		Go(EPhase::Leaves);
		break;
	case ESD2SeasonEntry::Skip:
		if (Ctx.Season->GetShow().PlayersAreInMatch() && Box.Open(Look().Window, Look().AskToSkip, Ctx.Sounds))
		{
			Go(EPhase::Asks);
			break;
		}
		CloseMenu();
		Go(EPhase::MenuCloses);
		break;
	default:
		Ctx.Play(ESD2MenuSound::Select);
		CloseMenu();
		Go(EPhase::MenuCloses);
		break;
	}
}

void FSD2SeasonCardScreen::ListInput()
{
	if (!View.ListInput(Ctx.Pad, Ctx.Sounds))
	{
		return;
	}
	const uint16 Edge = Ctx.Pad.Edge();
	if (Edge & SD2Pad::Triangle)
	{
		Ctx.Play(ESD2MenuSound::Back);
	}
	if (Edge & SD2Pad::Cross)
	{
		Ctx.Play(ESD2MenuSound::Select);
	}
	Menu.Brighten();
	Ctx.Bg->Prompts = ESD2MenuPrompts::OnTheRightNoBack;
	Go(EPhase::Waits);
}

void FSD2SeasonCardScreen::MenuIsGone()
{
	if (Chosen == ESD2SeasonEntry::NextMatch)
	{
		Go(EPhase::Moves);
		return;
	}
	// 0x800d0938
	FSD2SeasonShow& Show = Ctx.Season->GetShow();
	Show.Choose(Chosen == ESD2SeasonEntry::Skip);
	if (Show.GetStep() == ESD2ShowStep::Scene)
	{
		Ctx.StopSong();
		Ctx.World.Spawn<FSD2MenuIris>()->bCloses = true;
		Go(EPhase::StarCloses);
		return;
	}
	Go(EPhase::BeforeVersus);
}

void FSD2SeasonCardScreen::ShowMatch(bool bStar)
{
	const bool bHeld = Ctx.Season->GetShow().HasHeldMatch();
	const int32 Match = Card().Match - (bHeld ? 1 : 0);
	View.Stand(View.MatchOf(Match));
	View.Shrunk = Look().Lines.ShrinkFrames;
	if (bHeld && IsTournaments(Match))
	{
		BeginTree();
	}
	else if (bStar && !IsTournaments(Card().Match))
	{
		Ctx.World.Reset();
		Ctx.World.Spawn<FSD2MenuIris>()->bCloses = false;
		Go(EPhase::StarOpens);
	}
	else
	{
		OpenTheNextMenu();
	}
}

// ---------------------------------------------------------------------------------------------------------------- the VS screen

void FSD2SeasonCardScreen::ToVersus()
{
	Ctx.StopSong();
	bVersusIsOn = false;
	Go(EPhase::Versus);
}

bool FSD2SeasonCardScreen::TickVersus(FSD2MenuCanvas& C)
{
	USD2SeasonSubsystem& Season = *Ctx.Season;
	if (!bVersusIsOn)
	{
		if (!Vs.Begin(*Ctx.Art, Ctx.Look->Versus, Ctx.Look->Bracket.Tournament, Season.GetRules(), Season.GetShow(), Ctx.Pad, *Ctx.Bg))
		{
			VersusIsOver(false);                                           // (there is no such screen for it)
			return false;
		}
		Ctx.Song = Ctx.Look->VersusMusic;
		bVersusIsOn = true;
	}
	const bool bDrew = Vs.Tick(Ctx.Held[0], Season.GetShow(), *Ctx.Bg, C, Ctx.Sounds);
	if (Vs.IsOver())
	{
		Ctx.Pad = Vs.GetPad();
		VersusIsOver(Vs.GoesBack());
	}
	return bDrew;
}

void FSD2SeasonCardScreen::VersusIsOver(bool bBack)
{
	Ctx.Bg->Prompts = ESD2MenuPrompts::None;
	Ctx.Season->GetShow().VersusIsOver(bBack);
	Ctx.StopSong();
	Go(EPhase::AfterVersus);
}

bool FSD2SeasonCardScreen::GoOnBehindVersus()
{
	// the show's song is back. When a scene or the match comes now it is only heard for a moment
	Ctx.Song = Ctx.GetShowsSong();
	const ESD2ShowStep Step = Ctx.Season->GetShow().GetStep();
	if (Step != ESD2ShowStep::Card)
	{
		Go(Step == ESD2ShowStep::Match ? EPhase::MatchComes : EPhase::SceneComes);
		return false;
	}
	ShowMatch(bNotSeenYet && !Ctx.Season->GetShow().IsSkipped());
	bNotSeenYet = false;
	return true;
}

// ---------------------------------------------------------------------------------------------------------------- the tournament

bool FSD2SeasonCardScreen::IsTournaments(int32 Match) const
{
	const FSD2SeasonMatchKind* Kind = Match >= 0 && Match < FSD2SeasonCard::NumMatches ? Ctx.Season->GetRules().KindOf(Card().Matches[Match]) : nullptr;
	return Kind && Kind->Name == Ctx.Season->GetData()->TournamentMatch;
}

FIntPoint FSD2SeasonCardScreen::MakeTournament(FSD2Tournament& T) const
{
	T.Type = Ctx.Art->Load(Ctx.Season->GetRules().KindOf(Card().Matches[0])->Match);
	const USD2TournamentData* Data = T.GetData();
	const int32 NumMen = Data ? Data->NumMen() : 0;
	for (int32 i = 0; i < NumMen && i / 2 < FSD2SeasonCard::NumMatches; ++i)
	{
		const FSD2CardMan& M = Card().Matches[i / 2].Men[i % 2];
		FSD2TournamentMan& Man = T.Men.AddDefaulted_GetRef();
		Man.Wrestler = Ctx.Season->GetData()->FindPerson(M.Man);
		Man.Pad = M.Player;
	}
	FIntPoint News(INDEX_NONE, INDEX_NONE);
	for (int32 m = 0; m < Card().Match && !T.IsOver(); ++m)
	{
		const FSD2CardMatch& Match = Card().Matches[m];
		News = T.Book(Match.Men[0].Result == ESD2CardResult::Won ? 0 : 1, INDEX_NONE);
	}
	return News;
}

void FSD2SeasonCardScreen::BeginTree()
{
	// 0x800d4578
	FSD2Tournament T;
	const FIntPoint News = MakeTournament(T);
	Bracket.Pad = Ctx.Pad;
	Bracket.BeginToLookAt(*Ctx.Art, T, News, Ctx.Look->Bracket.PlayerTags, *Ctx.Bg);
	Go(EPhase::Tree);
}

bool FSD2SeasonCardScreen::TickTree(FSD2MenuCanvas& C)
{
	const bool bDrew = Bracket.Tick(Ctx.Held[0], *Ctx.Bg, C);
	Ctx.Sounds.Append(Bracket.Sounds);
	if (Bracket.Phase == FSD2BracketScreen::EPhase::Finished)
	{
		Ctx.Pad = Bracket.Pad;
		Ctx.Bg->Prompts = ESD2MenuPrompts::None;
		if (Ctx.Season->GetShow().IsNew())
		{
			Go(EPhase::Rolls);
		}
		else
		{
			OpenTheNextMenu();
		}
	}
	return bDrew;
}

// ---------------------------------------------------------------------------------------------------------------- frame by frame

bool FSD2SeasonCardScreen::Tick(FSD2MenuCanvas& C)
{
	// 0x800cfc8c. Some frames have none of the card
	switch (Phase)
	{
	case EPhase::Versus:
		return TickVersus(C);
	case EPhase::AfterVersus:
		if (!GoOnBehindVersus())
		{
			return false;
		}
		break;
	case EPhase::MatchComes:
	case EPhase::SceneComes:
		// (this is the second frame in which nothing moves)
		Ctx.StopSong();
		Ctx.Wait -= 2;
		if (Phase == EPhase::MatchComes)
		{
			Next = ESD2SeasonScreen::Match;
			return false;
		}
		Ctx.World.Reset();
		Ctx.World.Spawn<FSD2MenuIris>()->bCloses = true;
		Go(EPhase::StarCloses);
		return false;
	default:
		break;
	}
	if (Phase == EPhase::Tree)
	{
		return TickTree(C);
	}

	// what has changed since the last frame
	const FSD2SeasonCardLook& L = Look();
	if (Phase == EPhase::Rolls && View.ScrollTo(View.Row, 1, L.RollSpeed))
	{
		OpenMenu(L.Words, ESD2SeasonEntry::List);
		const FSD2ShowKind* Show = Ctx.Season->GetRules().GetShow();
		Name = Ctx.World.Spawn<FSD2MenuHeaderObj>();
		Name->Own = &L.Side.Show;
		Name->Start((*Ctx.Art)->Background, Show ? Show->Name : FString());
		Go(EPhase::NameFalls);
	}
	const int32 Coming = View.MatchOf(Card().Match);
	if (Phase == EPhase::Moves)
	{
		if (PhaseFrame == 0)
		{
			View.Moving = 0;
			View.Wanted = View.WayTo(Coming);
		}
		if (View.ScrollTo(Coming, View.Wanted, L.NextMatchSpeed))
		{
			View.Row = View.LastRow = Coming;
			OpenMenu(L.MatchWords, ESD2SeasonEntry::Match);
			Go(EPhase::MenuOpens);
		}
	}
	if (Phase == EPhase::MenuOpens)
	{
		View.Shrunk = FMath::Max(0, View.Shrunk - 1);
	}
	else if (Phase == EPhase::MenuCloses && Chosen != ESD2SeasonEntry::NextMatch && PhaseFrame < L.Lines.ShrinkFrames)
	{
		++View.Shrunk;
	}
	else if (Phase == EPhase::StarCloses && PhaseFrame == L.GlobeGoneAfter)
	{
		Ctx.Bg->bGlobe = false;
	}
	if (Phase == EPhase::Asks)
	{
		Box.Tick(Ctx.Pad.Edge(), Ctx.Sounds);
		Box.Draw(C, true);
	}

	View.Mode = GetMode();
	// while the card goes to a match its rows are drawn by whoever moves them (0x800d1924), and once more with the rest of the card
	if (Phase == EPhase::Rolls || Phase == EPhase::Moves)
	{
		View.DrawRows(C);
	}
	if (Phase != EPhase::Rolls)
	{
		DrawCard(C);
	}
	Ctx.Read();
	Ctx.World.Frame();
	++PhaseFrame;
	OnFrameDrawn();
	return true;
}

void FSD2SeasonCardScreen::OnFrameDrawn()
{
	const FSD2SeasonCardLook& L = Look();
	const int32 StarFrames = Ctx.Menus().Star.WaitFrames;
	switch (Phase)
	{
	case EPhase::NameFalls:
		if (PhaseFrame >= L.Side.ShowFrames && !Name->Busy())
		{
			Name->bAlive = false;
			Name.Reset();
			ShowSelect();
			Go(EPhase::Waits);
		}
		break;
	case EPhase::StarOpens:
		if (PhaseFrame >= StarFrames)
		{
			OpenTheNextMenu();
		}
		break;
	case EPhase::MenuOpens:
		if (PhaseFrame >= L.Column.WaitFrames)
		{
			ShowSelect();
			Go(EPhase::Waits);
		}
		break;
	case EPhase::Waits:
		Input();
		break;
	case EPhase::List:
		ListInput();
		break;
	case EPhase::Asks:
		if (!Box.IsOpen())
		{
			Go(Box.GetAnswer() == 0 ? EPhase::MenuCloses : EPhase::Waits);
			if (Phase == EPhase::MenuCloses)
			{
				CloseMenu();
			}
		}
		break;
	case EPhase::MenuCloses:
		// (one frame more, then what was chosen happens)
		if (PhaseFrame > L.Column.WaitFrames)
		{
			MenuIsGone();
		}
		break;
	case EPhase::BeforeVersus:
		ToVersus();
		break;
	case EPhase::StarCloses:
		if (PhaseFrame >= StarFrames)
		{
			Next = ESD2SeasonScreen::Scene;
		}
		break;
	case EPhase::Leaves:
		CloseMenu();
		Go(EPhase::Ends);
		break;
	case EPhase::Ends:
		if (PhaseFrame >= L.EndFrames)
		{
			Ctx.World.Reset();
			Ctx.Season->GetShow().Leave();
			// (the film with the credits is shown when the front end comes back)
			Next = Ctx.Season->GetShow().GetStep() == ESD2ShowStep::Scene || Ctx.Season->GetShow().DoCreditsFollow() ? ESD2SeasonScreen::Scene : ESD2SeasonScreen::Menu;
		}
		break;
	default:
		break;
	}
}

FString FSD2SeasonCardScreen::DebugState() const
{
	static const TCHAR* Names[] = { TEXT("Tree"), TEXT("Rolls"), TEXT("NameFalls"), TEXT("StarOpens"), TEXT("MenuOpens"), TEXT("Waits"), TEXT("List"), TEXT("Asks"),
		TEXT("MenuCloses"), TEXT("Moves"), TEXT("BeforeVersus"), TEXT("Versus"), TEXT("AfterVersus"), TEXT("SceneComes"), TEXT("MatchComes"), TEXT("StarCloses"),
		TEXT("Leaves"), TEXT("Ends") };
	FString S = FString::Printf(TEXT("card %s/%d match %d row %d top %d "), Names[int32(Phase)], PhaseFrame, Card().Match, View.Row, View.Top);
	switch (Phase)
	{
	case EPhase::Tree: return S + Bracket.DebugState();
	case EPhase::Versus: return S + Vs.DebugState();
	case EPhase::Asks: return S + Box.DebugState();
	default: return S + FString::Printf(TEXT("cursor %d"), Menu.Cursor);
	}
}
