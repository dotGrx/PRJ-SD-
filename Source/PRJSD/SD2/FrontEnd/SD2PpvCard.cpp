// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2PpvCard.h"
#include "SD2/Data/SD2PpvScreensData.h"
#include "SD2/Data/SD2SeasonScreensData.h"
#include "SD2/Ppv/SD2PpvSubsystem.h"
#include "SD2/Wrestler/SD2Locomotion.h"

using namespace SD2Menu;

FSD2PpvCard::FSD2PpvCard(FSD2PpvContext& InCtx) : FSD2PpvScreen(InCtx)
{
	// 0x800ab634 and the beginning of 0x800abffc
	USD2PpvSubsystem& Ppv = *Ctx.Ppv;
	Chosen = ESD2PpvEntry::List;
	View.Begin(*Ctx.Art, CardLook(), Ppv.GetRules(), &Look().Rows);
	Ctx.World.Reset();
	Ctx.Bg->Header.Reset();
	Ctx.Bg->Prompts = ESD2MenuPrompts::None;
	Ctx.Bg->bGlobe = true;
	const bool bBackFromTheMaker = IsMade() && Ppv.Making != INDEX_NONE;
	if (bBackFromTheMaker || !IsMade())
	{
		const FSD2SeasonShow& Show = Ppv.GetShow();
		View.Stand(View.MatchOf(bBackFromTheMaker ? Ppv.Making : Ppv.Card.Match - (Show.HasHeldMatch() ? 1 : 0)));
		View.Shrunk = bBackFromTheMaker ? 0 : CardLook().Lines.ShrinkFrames;
		Ppv.Making = INDEX_NONE;
		Ctx.World.Spawn<FSD2MenuIris>();
		Go(EPhase::StarOpens);
		return;
	}
	Ppv.Create();
	View.Row = View.LastRow = View.MatchOf(0);
	View.Top = CardLook().RollFrom;
}

const FSD2PpvCardLook& FSD2PpvCard::Look() const
{
	return Ctx.Look->Card;
}

const FSD2SeasonCardLook& FSD2PpvCard::CardLook() const
{
	return Ctx.Season->Card;
}

bool FSD2PpvCard::IsMade() const
{
	return Ctx.Ppv->GetShow().GetStep() == ESD2ShowStep::None;
}

// ---------------------------------------------------------------------------------------------------------------- what is drawn

FSD2CardView::EMode FSD2PpvCard::GetMode() const
{
	const bool bGoesOn = Phase == EPhase::Moves || (Phase == EPhase::MenuCloses && Chosen == ESD2PpvEntry::NextMatch);
	return Phase == EPhase::Rolls || Phase == EPhase::RowsFall ? FSD2CardView::EMode::Rolls
		: Phase == EPhase::List ? FSD2CardView::EMode::List : bGoesOn ? FSD2CardView::EMode::GoesOn : FSD2CardView::EMode::Stands;
}

void FSD2PpvCard::SetColours(bool bMaking)
{
	const FSD2SeasonCardLook& L = CardLook();
	View.Bright = bMaking ? Look().Bright : Look().Rows.Bright;
	View.Dark = bMaking ? Look().Dark : Look().Rows.Dark;
	View.LineColour = bMaking ? Look().LineColour : L.Lines.Colour;
	View.ArrowColour = bMaking ? Look().ArrowColour : L.List.ArrowColour;
}

void FSD2PpvCard::DrawName(FSD2MenuCanvas& C) const
{
	const FSD2MenuTextLook& Title = CardLook().Side.Show;
	if (!Name)
	{
		C.TextUp(Title.Font, Ctx.Ppv->Ppv.Name, Title.Place.X, Title.Place.Y, Word(Title.Colour, Semi), Title.Depth, Ctx.World.GetBackground().NameStretch);
	}
}

void FSD2PpvCard::DrawCard(FSD2MenuCanvas& C)
{
	DrawName(C);
	if (Words)
	{
		Menu.Pulse();
	}
	// while it is made its strip has a picture, then the number of the next match
	const FSD2CardStripLook& Strip = CardLook().Strip;
	const int32 Coming = Ctx.Ppv->Card.Match;
	TFunction<void(int32)> DrawStrip;
	if (!bStripIsGone && IsMade())
	{
		const FSD2SidePictureLook& P = Look().StripLook;
		DrawStrip = [this, &C, &P](int32 Y) { DrawOnItsSide(C, Look().Strip, P.Place.X, Y + P.Place.Y, P.Size, P.Colour, P.Depth); };
	}
	else if (!bStripIsGone && Strip.Texts.IsValidIndex(Coming))
	{
		DrawStrip = [&C, &Strip, Coming](int32 Y) { C.TextUp(Strip.Text.Font, Strip.Texts[Coming], Strip.Text.Place.X, Y, Word(Strip.Text.Colour), Strip.Text.Depth, 0); };
	}
	View.Draw(C, DrawStrip, Ctx.Sounds);
}

// ---------------------------------------------------------------------------------------------------------------- the menu

void FSD2PpvCard::OpenMenu(const TArray<FSD2PpvWord>& InWords, ESD2PpvEntry First)
{
	const FSD2BallColumnLook& Column = CardLook().Column;
	Words = &InWords;
	TArray<UTexture2D*> Labels;
	for (const FSD2PpvWord& W : InWords)
	{
		Labels.Add(W.Label);
	}
	Ctx.World.Reset();
	Menu.Build(Ctx.World, Column.Balls, Labels, Column.Place, Column.Step, Column.Depth);
	Menu.Cursor = FMath::Max(0, InWords.IndexOfByPredicate([First](const FSD2PpvWord& W) { return W.Opens == First; }));
	Menu.FlyIn(Ctx.World, Column.FlyFrames, Ctx.Sounds);
}

void FSD2PpvCard::OpenTheShowsMenu()
{
	const FSD2SeasonShow& Show = Ctx.Ppv->GetShow();
	if (Show.AsksAgain())
	{
		OpenMenu(Look().AtTheMatch, ESD2PpvEntry::Match);
	}
	else if (Show.IsAtTheEnd())
	{
		OpenMenu(Look().AtTheEnd, ESD2PpvEntry::List);
	}
	else
	{
		OpenMenu(Look().Held, Show.IsNew() ? ESD2PpvEntry::List : ESD2PpvEntry::NextMatch);
	}
	Go(EPhase::MenuOpens);
}

void FSD2PpvCard::CloseMenu()
{
	Menu.FlyOut(CardLook().Column.FlyFrames, Ctx.Sounds);
	Ctx.Bg->FadePromptsOut();
}

void FSD2PpvCard::ShowPrompts()
{
	Ctx.Bg->Prompts = ESD2MenuPrompts::OnTheRight;
	Ctx.Bg->FadePromptsIn();
}

void FSD2PpvCard::DropName()
{
	// 0x800ae704
	Name = Ctx.World.Spawn<FSD2MenuHeaderObj>();
	Name->Own = &CardLook().Side.Show;
	Name->Start(Ctx.World.GetBackground(), Ctx.Ppv->Ppv.Name);
	Go(EPhase::NameFalls);
}

void FSD2PpvCard::NameIsWritten()
{
	// 0x800adbb4
	USD2PpvSubsystem& Ppv = *Ctx.Ppv;
	const bool bAnother = NameEntry.IsTaken() && !NameEntry.GetName().Equals(Ppv.Ppv.Name, ESearchCase::CaseSensitive);
	OpenMenu(Look().Making, ESD2PpvEntry::Rename);
	Go(EPhase::MenuOpens);
	if (bAnother)
	{
		Ppv.Ppv.Name = NameEntry.GetName();
		DropName();
	}
}

bool FSD2PpvCard::Ask(const FSD2MenuMessage& Message, ESD2PpvEntry About)
{
	Chosen = About;
	if (!Box.Open(Look().Window, Message, Ctx.Sounds))
	{
		return false;
	}
	Menu.Darken(CardLook().Column.DarkBallColour, CardLook().Column.DarkWordColour);
	Go(EPhase::Asks);
	return true;
}

void FSD2PpvCard::Input()
{
	// 0x800ad844, 0x800ae118
	const uint16 Edge = Ctx.Pad.Edge(), Pressed = Ctx.Pad.EdgeRepeat();
	if (Pressed & SD2Pad::Down)
	{
		Menu.Go(1, Ctx.Sounds);
	}
	if (Pressed & SD2Pad::Up)
	{
		Menu.Go(-1, Ctx.Sounds);
	}
	const int32 Decision = Words->IndexOfByPredicate([](const FSD2PpvWord& W) { return W.Opens == ESD2PpvEntry::Decision; });
	if ((Edge & SD2Pad::Start) && Decision != INDEX_NONE && Menu.Cursor != Decision)
	{
		Menu.Cursor = Decision;
		Menu.Layout();
		Ctx.Play(ESD2MenuSound::Move);
	}
	if ((Edge & SD2Pad::Cross) && Words->IsValidIndex(Menu.Cursor))
	{
		Choose((*Words)[Menu.Cursor].Opens);
	}
	else if (Edge & SD2Pad::Triangle)
	{
		Ask(IsMade() ? Look().AskToLose : Look().AskToCancel, ESD2PpvEntry::Exit);
	}
}

void FSD2PpvCard::Choose(ESD2PpvEntry Entry)
{
	// (nothing is heard when a match is skipped, and at the end)
	if (Entry != ESD2PpvEntry::Skip && Entry != ESD2PpvEntry::EndOfShow)
	{
		Ctx.Play(ESD2MenuSound::Select);
	}
	Chosen = Entry;
	switch (Entry)
	{
	case ESD2PpvEntry::MakeMatches:
	case ESD2PpvEntry::List:
		Menu.Darken(CardLook().Column.DarkBallColour, CardLook().Column.DarkWordColour);
		SetColours(Entry == ESD2PpvEntry::MakeMatches);
		View.LastRow = View.Row;
		Go(EPhase::List);
		break;
	case ESD2PpvEntry::ClearAll:
		Ask(Look().AskToClear, Entry);
		break;
	case ESD2PpvEntry::Exit:
		Ask(Look().AskToLose, Entry);
		break;
	case ESD2PpvEntry::Decision:
		if (!Ctx.Ppv->IsComplete())
		{
			Ask(Look().SayIncomplete, Entry);
			break;
		}
		Menu.Darken(CardLook().Column.DarkBallColour, CardLook().Column.DarkWordColour);
		bStripIsGone = true;
		Go(EPhase::Decided);
		break;
	case ESD2PpvEntry::EndOfShow:
		Go(EPhase::Decided);
		break;
	case ESD2PpvEntry::Skip:
		if (Ctx.Ppv->GetShow().PlayersAreInMatch() && Box.Open(Look().Window, Look().AskToSkip, Ctx.Sounds))
		{
			Go(EPhase::Asks);
			break;
		}
		[[fallthrough]];
	default:
		CloseMenu();
		Go(EPhase::MenuCloses);
		break;
	}
}

void FSD2PpvCard::ListInput()
{
	// 0x800ac76c
	if (!View.ListInput(Ctx.Pad, Ctx.Sounds))
	{
		return;
	}
	const uint16 Edge = Ctx.Pad.Edge();
	if (IsMade() && !(Edge & SD2Pad::Triangle))
	{
		Ctx.Play(ESD2MenuSound::Select);
		Ctx.Ppv->Making = View.MatchOf(View.Row);
		Go(EPhase::Decided);
		return;
	}
	if (Edge & SD2Pad::Triangle)
	{
		Ctx.Play(ESD2MenuSound::Back);
	}
	if (Edge & SD2Pad::Cross)
	{
		Ctx.Play(ESD2MenuSound::Select);
	}
	Menu.Brighten();
	SetColours(false);
	Go(EPhase::Waits);
}

void FSD2PpvCard::Answered()
{
	const bool bYes = Box.GetAnswer() == 0;
	switch (Chosen)
	{
	case ESD2PpvEntry::Skip:
		Go(bYes ? EPhase::MenuCloses : EPhase::Waits);
		if (bYes)
		{
			CloseMenu();
		}
		return;
	case ESD2PpvEntry::ClearAll:
		if (bYes)
		{
			Go(EPhase::RowsFall);
			return;
		}
		break;
	case ESD2PpvEntry::Exit:
		if (!IsMade())
		{
			Ctx.Play(ESD2MenuSound::Back);
			Menu.Brighten();
		}
		if (bYes)
		{
			Go(EPhase::Decided);
			return;
		}
		break;
	default:
		break;
	}
	Menu.Brighten();
	Go(EPhase::Waits);
}

int32 FSD2PpvCard::GetCloseFrames() const
{
	// (one frame more before a match, then what was chosen happens)
	const int32 Wait = CardLook().Column.WaitFrames;
	return Chosen == ESD2PpvEntry::MakeMatches ? Wait : IsMade() || Chosen == ESD2PpvEntry::Exit || Chosen == ESD2PpvEntry::EndOfShow ? Look().OutFrames : Wait + 1;
}

void FSD2PpvCard::MenuIsGone()
{
	USD2PpvSubsystem& Ppv = *Ctx.Ppv;
	switch (Chosen)
	{
	case ESD2PpvEntry::MakeMatches:
		Ctx.World.Spawn<FSD2MenuIris>()->bCloses = true;
		Go(EPhase::StarCloses);
		break;
	case ESD2PpvEntry::Rename:
		Ctx.World.Reset();
		NameEntry.Begin(Ctx.Look->NameEntry, Ppv.Ppv.Name, Look().NameLetters, Ctx.Sounds);
		Go(EPhase::Names);
		break;
	case ESD2PpvEntry::Decision:
		// 0x800add2c: it begins
		Ppv.GetShow().BeginCard();
		OpenTheShowsMenu();
		break;
	case ESD2PpvEntry::NextMatch:
		Go(EPhase::Moves);
		break;
	case ESD2PpvEntry::EndOfShow:
		if (!bIsRated)
		{
			// 0x800ad1b4: before it is left one sees how it was. The way out is there, but dark
			bIsRated = true;
			Graph.Begin(Ctx.Look->Graph, CardLook().Lines, View, Ppv);
			SetColours(false);
			OpenMenu(Look().Rated, ESD2PpvEntry::EndOfShow);
			Menu.Darken(CardLook().Column.DarkBallColour, CardLook().Column.DarkWordColour);
			Go(EPhase::Rated);
			break;
		}
		Ctx.World.Reset();
		Ppv.Finish();
		Next = ESD2PpvScreen::FirstMenu;
		break;
	case ESD2PpvEntry::Match:
	case ESD2PpvEntry::Skip:
		Ppv.GetShow().Choose(Chosen == ESD2PpvEntry::Skip);
		Go(EPhase::BeforeVersus);
		break;
	default:
		Ctx.World.Reset();
		Ppv.Forget();
		Next = ESD2PpvScreen::FirstMenu;
		break;
	}
}

// ---------------------------------------------------------------------------------------------------------------- frame by frame

void FSD2PpvCard::VersusIsOver()
{
	// 0x800acad0
	USD2PpvSubsystem& Ppv = *Ctx.Ppv;
	const int32 Match = Ppv.Card.Match;
	Ctx.Pad = Vs.GetPad();
	Ctx.Bg->Prompts = ESD2MenuPrompts::None;
	Ppv.GetShow().VersusIsOver(Vs.GoesBack());
	if (Ppv.GetShow().GetStep() == ESD2ShowStep::Match)
	{
		Next = ESD2PpvScreen::Match;
		return;
	}
	if (Ppv.Card.Match != Match)
	{
		Ppv.RateSkipped(Match);
	}
	OpenTheShowsMenu();
}

bool FSD2PpvCard::Tick(FSD2MenuCanvas& C)
{
	const FSD2SeasonCardLook& L = CardLook();
	C.bCutsAtTheEdge = true;
	if (Phase == EPhase::Versus)
	{
		const bool bDrew = Vs.Tick(Ctx.Held[0], Ctx.Ppv->GetShow(), *Ctx.Bg, C, Ctx.Sounds);
		if (Vs.IsOver())
		{
			VersusIsOver();
		}
		return bDrew;
	}

	// what has changed since the last frame
	if (Phase == EPhase::RowsFall)
	{
		if (View.Top >= Look().FallTo)
		{
			Ctx.Ppv->Clear();
			View.Row = View.LastRow = View.MatchOf(0);
			View.Top = L.RollFrom;
			Go(EPhase::Rolls);
		}
		else if (PhaseFrame > 0)
		{
			View.Top += Look().FallSpeed;
		}
	}
	if (Phase == EPhase::Rolls && View.ScrollTo(View.Row, 1, L.RollSpeed))
	{
		if (Words)
		{
			Menu.Brighten();                                               // (it has stayed there while the matches were cleared)
			View.BeginStrip();
		}
		else
		{
			OpenMenu(Look().Making, ESD2PpvEntry::ClearAll);
		}
		DropName();
	}
	if (Phase == EPhase::Moves)
	{
		const int32 Coming = View.MatchOf(Ctx.Ppv->Card.Match);
		if (PhaseFrame == 0)
		{
			View.Moving = 0;
			View.Wanted = View.WayTo(Coming);
		}
		if (View.ScrollTo(Coming, View.Wanted, L.NextMatchSpeed))
		{
			View.Row = View.LastRow = Coming;
			OpenMenu(Look().AtTheMatch, ESD2PpvEntry::Match);
			Go(EPhase::MenuOpens);
		}
	}
	if (Phase == EPhase::MenuOpens)
	{
		View.Shrunk = FMath::Max(0, View.Shrunk - 1);
	}
	else if (Phase == EPhase::MenuCloses && (Chosen == ESD2PpvEntry::Match || Chosen == ESD2PpvEntry::Skip) && PhaseFrame < L.Lines.ShrinkFrames)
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
	if (Phase == EPhase::Rolls)
	{
		View.DrawRows(C);
	}
	else if (Phase == EPhase::Names)
	{
		DrawName(C);
	}
	else if (!bIsRated)
	{
		DrawCard(C);
	}
	Ctx.Read();
	if (bIsRated)
	{
		Graph.Tick(Ctx.Pad, C, Ctx.Sounds);
		if (Graph.IsWhole() && !Ctx.Song)
		{
			Ctx.Song = Ctx.Look->Music;
			Ctx.FadeFrames = Ctx.Look->FadeFrames;
			Ctx.Bg->Prompts = ESD2MenuPrompts::OnTheRightNoBack;
			Ctx.Bg->FadePromptsIn();
		}
		Menu.Pulse();
	}
	if (Phase == EPhase::Names)
	{
		NameEntry.Tick(Ctx.Pad, C, Ctx.Sounds);
	}
	Ctx.World.Frame();
	++PhaseFrame;
	OnFrameDrawn();
	return true;
}

void FSD2PpvCard::OnFrameDrawn()
{
	const FSD2SeasonCardLook& L = CardLook();
	switch (Phase)
	{
	case EPhase::NameFalls:
		if (PhaseFrame >= L.Side.ShowFrames && !Name->Busy())
		{
			Name->bAlive = false;
			Name.Reset();
			ShowPrompts();
			Go(EPhase::Waits);
		}
		break;
	case EPhase::StarOpens:
		if (PhaseFrame < Ctx.Menus().Star.WaitFrames)
		{
			break;
		}
		if (IsMade())
		{
			OpenMenu(Look().Making, ESD2PpvEntry::MakeMatches);
			Go(EPhase::MenuOpens);
		}
		else
		{
			OpenTheShowsMenu();
		}
		break;
	case EPhase::MenuOpens:
		if (PhaseFrame >= (IsMade() ? Look().InFrames : L.Column.WaitFrames))
		{
			if (bStripIsGone)
			{
				View.BeginStrip();                                         // the show has begun: now it says which match is next
				bStripIsGone = false;
			}
			ShowPrompts();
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
			Answered();
		}
		break;
	case EPhase::Decided:
		CloseMenu();
		Go(EPhase::MenuCloses);
		break;
	case EPhase::MenuCloses:
		if (PhaseFrame >= GetCloseFrames())
		{
			MenuIsGone();
		}
		break;
	case EPhase::Names:
		if (NameEntry.IsOver())
		{
			NameIsWritten();
		}
		break;
	case EPhase::Rated:
		if (PhaseFrame == Ctx.Look->Graph.WaitFrames)
		{
			Graph.Grow();
			Ctx.Song = nullptr;
			Ctx.FadeFrames = Ctx.Look->Graph.FadeFrames;
			Ctx.Jingle = Ctx.Look->Graph.Jingle;
		}
		else if (Graph.HasJustBecomeWhole())
		{
			Menu.Brighten();
		}
		else if (Graph.IsWhole() && (Ctx.Pad.Edge() & SD2Pad::Cross))
		{
			Ctx.Play(ESD2MenuSound::Select);
			Graph.Leave();
			CloseMenu();
			Go(EPhase::MenuCloses);
		}
		break;
	case EPhase::BeforeVersus:
		Ctx.World.Reset();
		Vs.UseBackground(Ctx.World.OwnBackground);
		if (Vs.Begin(*Ctx.Art, Ctx.Look->Versus, Ctx.Season->Bracket.Tournament, Ctx.Ppv->GetRules(), Ctx.Ppv->GetShow(), Ctx.Pad, *Ctx.Bg))
		{
			Go(EPhase::Versus);
		}
		else
		{
			VersusIsOver();                                                // (there is no such screen for it)
		}
		break;
	case EPhase::StarCloses:
		if (PhaseFrame >= Ctx.Menus().Star.WaitFrames)
		{
			Next = ESD2PpvScreen::Maker;
		}
		break;
	default:
		break;
	}
}

FString FSD2PpvCard::DebugState() const
{
	static const TCHAR* Names[] = { TEXT("Rolls"), TEXT("NameFalls"), TEXT("StarOpens"), TEXT("MenuOpens"), TEXT("Waits"), TEXT("List"), TEXT("Asks"), TEXT("RowsFall"),
		TEXT("Decided"), TEXT("MenuCloses"), TEXT("Names"), TEXT("Moves"), TEXT("BeforeVersus"), TEXT("Versus"), TEXT("StarCloses"), TEXT("Rated") };
	const FString S = FString::Printf(TEXT("card %s/%d %s match %d row %d top %d "), Names[int32(Phase)], PhaseFrame, IsMade() ? TEXT("made") : TEXT("held"), Ctx.Ppv->Card.Match,
		View.Row, View.Top);
	return S + (Phase == EPhase::Versus ? Vs.DebugState() : Phase == EPhase::Names ? NameEntry.DebugState() : bIsRated ? Graph.DebugState() : Phase == EPhase::Asks ? Box.DebugState() : FString::Printf(TEXT("cursor %d"), Menu.Cursor));
}
