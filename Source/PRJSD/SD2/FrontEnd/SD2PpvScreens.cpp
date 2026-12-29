// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2PpvScreens.h"
#include "SD2/Data/SD2PpvScreensData.h"
#include "SD2/Data/SD2SeasonScreensData.h"
#include "SD2/FrontEnd/SD2AudienceRanking.h"
#include "SD2/FrontEnd/SD2PpvCard.h"
#include "SD2/Ppv/SD2PpvSubsystem.h"
#include "SD2/Save/SD2SaveSubsystem.h"
#include "SD2/Wrestler/SD2Locomotion.h"
#include "Engine/GameInstance.h"

using namespace SD2Menu;

// ================================================================================================================ the first menu

FSD2PpvMenu::FSD2PpvMenu(FSD2PpvContext& InCtx) : FSD2PpvScreen(InCtx)
{
	// 0x800b2fc4
	const FSD2ListLook& L = Look().List;
	Cursor = Look().Rows.IsValidIndex(Ctx.MenuCursor) ? Ctx.MenuCursor : 0;
	Ctx.World.Reset();
	Ctx.Bg->Header.Reset();
	Ctx.Bg->Prompts = ESD2MenuPrompts::None;
	Ctx.Bg->bGlobe = true;
	for (int32 i = 0; i < Look().Rows.Num(); ++i)
	{
		Balls.Add(Ctx.World.Sprite(L.Ball.Picture));
	}
	Glow = Ctx.World.Sprite(L.Glow.Picture, Semi);
	Glow->bVisible = false;
	Line = Ctx.World.Spawn<FSD2MenuBar>();
	Line->W = L.UnderlineSize.X;
	Line->H = L.UnderlineSize.Y;
	Line->Z = L.UnderlineDepth;
	Line->bVisible = false;
	Name = Ctx.World.Spawn<FSD2MenuHeaderObj>();
	Name->Start(Ctx.World.GetBackground(), Ctx.Look->Name);
}

const FSD2PpvMenuLook& FSD2PpvMenu::Look() const
{
	return Ctx.Look->Menu;
}

void FSD2PpvMenu::DrawRows(FSD2MenuCanvas& C)
{
	// 0x800b37b8, 0x800b3834. What stands beside the rows is drawn where it was put, a frame later
	const FSD2ListLook& L = Look().List;
	const int32 Num = Look().Rows.Num();
	if (Open == 0 || Open > L.TitleFrame)
	{
		C.Text(L.Title, Look().Rows.IsEmpty() ? FString() : Ctx.Look->Name);
	}
	if (Open == 1)
	{
		Ctx.Shot.Start(Ctx.World, Look().Shot);
	}
	for (int32 i = 0; i < Num; ++i)
	{
		const int32 Y = L.Rows.GetHeight(i, Num, Open);
		C.Text(L.Font, Look().Rows[i].Name, L.Left, Y, Word(i == Cursor ? L.ChosenColour : L.Colour), L.Depth);
		Balls[i]->Put(L.Ball.Place.X, Y + L.Ball.Place.Y, L.Ball.Depth);
		if (i == Cursor && Open == 0)
		{
			Glow->Put(L.Glow.Place.X, Y + L.Glow.Place.Y, L.Glow.Depth);
			Line->X = L.UnderlinePlace.X;
			Line->Y = Y + L.UnderlinePlace.Y;
		}
	}
	Glow->bVisible = Line->bVisible = Open == 0;
}

void FSD2PpvMenu::Move(int32 By)
{
	// 0x800b3358: the glow leaves an after-image on its row, and one on the next unless it goes round the end
	const FSD2ListLook& L = Look().List;
	const int32 Num = Look().Rows.Num();
	Ctx.World.Ghost(*Glow, 0);
	Balls[Cursor]->SetPicture(L.Ball.Picture);
	if (Balls.IsValidIndex(Cursor + By))
	{
		Ctx.World.Ghost(*Glow, By * L.Rows.GetStep(Num));
	}
	Cursor = (Cursor + By + Num) % Num;
	Balls[Cursor]->SetPicture(L.ChosenBall);
	Ctx.Play(ESD2MenuSound::Move);
}

void FSD2PpvMenu::Input()
{
	if (Ctx.Pad.EdgeRepeat() & SD2Pad::Down)
	{
		Move(1);
	}
	if (Ctx.Pad.EdgeRepeat() & SD2Pad::Up)
	{
		Move(-1);
	}
	if (Ctx.Pad.Edge() & SD2Pad::Cross)
	{
		Ctx.Play(ESD2MenuSound::Select);
		Ctx.Bg->FadePromptsOut();
		Line->bVisible = false;
		Go(EPhase::RowsLeave);
	}
}

bool FSD2PpvMenu::Tick(FSD2MenuCanvas& C)
{
	const FSD2ListLook& L = Look().List;
	Ctx.Read();
	C.bCutsAtTheEdge = true;
	Line->Colour = Pulse(L.UnderlineColour, uint8((Frames + 1) * L.UnderlinePulse));
	Ctx.World.Frame();
	Glow->Colour = Grey((*Ctx.Art)->Glow.GetBrightness(Frames++), Semi);              // (0x800b3834: it is seen in the next frame)
	const int32 Frame = PhaseFrame++;
	switch (Phase)
	{
	case EPhase::NameFalls:
		if (PhaseFrame >= Look().NameFrames)
		{
			Go(EPhase::RowsCome);
		}
		break;
	case EPhase::RowsCome:
		Open = FMath::Min(PhaseFrame, L.Rows.Frames);
		DrawRows(C);
		if (!Name->Busy())
		{
			Ctx.Bg->Prompts = ESD2MenuPrompts::OnTheRightNoBack;
			Ctx.Bg->FadePromptsIn();
			Balls[Cursor]->SetPicture(L.ChosenBall);
			Open = 0;
			Go(EPhase::Waits);
		}
		break;
	case EPhase::Waits:
		DrawRows(C);
		Input();
		break;
	case EPhase::RowsLeave:
		Open = -Frame;
		DrawRows(C);
		if (PhaseFrame >= L.OutFrames)
		{
			const ESD2PpvEntry Chosen = Look().Rows[Cursor].Opens;
			Next = Chosen == ESD2PpvEntry::Create ? ESD2PpvScreen::Card : Chosen == ESD2PpvEntry::Rankings ? ESD2PpvScreen::Rankings : ESD2PpvScreen::MainMenu;
			Ctx.MenuCursor = Chosen == ESD2PpvEntry::Rankings ? Cursor : 0;
		}
		break;
	}
	return true;
}

FString FSD2PpvMenu::DebugState() const
{
	static const TCHAR* Names[] = { TEXT("NameFalls"), TEXT("RowsCome"), TEXT("Waits"), TEXT("RowsLeave") };
	return FString::Printf(TEXT("first menu %s/%d cursor %d"), Names[int32(Phase)], PhaseFrame, Cursor);
}

// ================================================================================================================ the way through the screens

void FSD2PpvFlow::Begin(const FSD2MenuArt& Art, const USD2PpvScreensData& Look, const USD2SeasonScreensData& Season, USD2PpvSubsystem& Ppv, ESD2PpvScreen First)
{
	// 0x800a628c. From the main menu the star opens first and then the song begins; behind a match, or when one has been made, the card has a star of its own
	Reset(Art, Ppv.Rng);
	Ctx.Look = &Look;
	Ctx.Season = &Season;
	Ctx.Ppv = &Ppv;
	Ctx.MenuCursor = 0;
	Ctx.FadeFrames = Look.FadeFrames;
	Ctx.World.Reset();
	Ctx.World.OwnBackground = &Look.Background;
	Bg.Start(Look.Background);
	Bg.ResetColumns();
	Bg.Frame = Look.PulseAhead;
	Bg.Prompts = ESD2MenuPrompts::None;
	if (First == ESD2PpvScreen::Card && (Ppv.Making != INDEX_NONE || Ppv.GetShow().GetStep() != ESD2ShowStep::None))
	{
		Ctx.Song = Look.Music;
		Show(First);
		return;
	}
	Ctx.Song = nullptr;
	Now = First;
	MoveStar(false);
}

void FSD2PpvFlow::Show(ESD2PpvScreen Which)
{
	Now = Which;
	Screen.Reset();
	switch (Which)
	{
	case ESD2PpvScreen::FirstMenu: Screen = MakeUnique<FSD2PpvMenu>(Ctx); break;
	case ESD2PpvScreen::Card: Screen = MakeUnique<FSD2PpvCard>(Ctx); break;
	case ESD2PpvScreen::Rankings: Screen = MakeUnique<FSD2AudienceRanking>(Ctx); break;
	case ESD2PpvScreen::Maker: Go(EPhase::Finished); return;
	default: Leave(Which); return;
	}
	Ctx.Ppv->GetGameInstance()->GetSubsystem<USD2SaveSubsystem>()->Autosave();
	Go(EPhase::Screen);
}

void FSD2PpvFlow::Leave(ESD2PpvScreen For)
{
	Now = For;
	Ctx.World.Reset();
	Bg.Header.Reset();
	Bg.Prompts = ESD2MenuPrompts::None;
	if (For == ESD2PpvScreen::MainMenu)
	{
		Bg.Header = Ctx.Look->Name;                                       // (it goes with the star)
		Ctx.Song = nullptr;
	}
	MoveStar(true);
}

void FSD2PpvFlow::OnOpened()
{
	Ctx.World.Reset();
	Ctx.Song = Ctx.Look->Music;
	Show(Now);
}

void FSD2PpvFlow::OnClosed()
{
	Ctx.World.Reset();
	Ctx.Song = Now == ESD2PpvScreen::MainMenu ? (*Ctx.Art)->MenuMusic.Get() : nullptr;
	bGoesOn = Now == ESD2PpvScreen::Match;
	Go(EPhase::Finished);
}

bool FSD2PpvFlow::TickScreen(FSD2MenuCanvas& C)
{
	const bool bDrew = Screen->Tick(C);
	if (const ESD2PpvScreen Next = Screen->Next; Next != ESD2PpvScreen::None)
	{
		Show(Next);
	}
	return bDrew;
}

void FSD2PpvFlow::GoOn(const UObject& From)
{
	Ctx.Ppv->GoOn(From);
}

FString FSD2PpvFlow::DebugState() const
{
	return TEXT("ppv ") + DescribePhase() + (Phase == EPhase::Screen && Screen ? TEXT(" | ") + Screen->DebugState() : FString());
}

// ================================================================================================================ the widget

USD2PpvWidget::USD2PpvWidget(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	Program = &Flow;
}

bool USD2PpvWidget::Begin(ESD2PpvScreen First)
{
	const USD2PpvScreensData* Look = LoadArt() ? Art.LoadPpv() : nullptr;
	const USD2SeasonScreensData* Season = Art.LoadSeason();
	USD2PpvSubsystem* Ppv = GetGameInstance() ? GetGameInstance()->GetSubsystem<USD2PpvSubsystem>() : nullptr;
	if (!Look || !Season || !Ppv || !Ppv->Open())
	{
		return false;
	}
	Flow.Begin(Art, *Look, *Season, *Ppv, First);
	Blank();                                                              // (nothing of the visit before)
	return true;
}

FSD2MenuFlow::FPart USD2PpvWidget::GetMaker() const
{
	const USD2PpvScreensData& Look = *Flow.Ctx.Look;
	return { Look.MakerMenu, Look.Name, Look.MakerArrowColour };
}
