// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2SeasonScreens.h"
#include "SD2/Data/SD2SeasonData.h"
#include "SD2/Data/SD2SeasonScreensData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/FrontEnd/SD2BeltRecords.h"
#include "SD2/FrontEnd/SD2CardScreen.h"
#include "SD2/FrontEnd/SD2RankingsScreen.h"
#include "SD2/FrontEnd/SD2SeasonMenus.h"
#include "SD2/FrontEnd/SD2StatusScreen.h"
#include "SD2/Save/SD2SaveSubsystem.h"
#include "SD2/Season/SD2SeasonSubsystem.h"
#include "Engine/GameInstance.h"

void FSD2SeasonContext::StopSong()
{
	Song = nullptr;
	Wait = FadeFrames;
}

USoundBase* FSD2SeasonContext::GetShowsSong() const
{
	const FSD2ShowKind* Show = Season->GetRules().GetShow();
	return Show ? Art->Load(Show->Music) : nullptr;
}

FString FSD2SeasonContext::NameOf(int32 Man) const
{
	const USD2WrestlerData* W = Season->GetData()->FindPerson(Man);
	return W ? W->DisplayName : FString();
}

const FSD2SeasonProgramLook* FSD2SeasonFlow::ProgramOf(ESD2SeasonScreen Which) const
{
	return Which == ESD2SeasonScreen::BeltRecords ? &Ctx.Look->BeltRecords.Program : Which == ESD2SeasonScreen::Rankings ? &Ctx.Look->Rankings.Program : nullptr;
}

void FSD2SeasonFlow::Begin(const FSD2MenuArt& Art, const USD2SeasonScreensData& Look, USD2SeasonSubsystem& Season, ESD2SeasonScreen First, ESD2SeasonScreen Home)
{
	// 0x800a984c: a new background, the menu's song, the star; the columns slide in and SELECT lights up behind it
	Reset(Art, Season.Rng);
	Ctx.StatusCursor = 0;
	Ctx.Home = Home;
	Ctx.Look = &Look;
	Ctx.Season = &Season;
	Ctx.ListLook = &Look.List;
	Ctx.ShotLook = &Look.Shot;
	Ctx.FadeFrames = Look.FadeFrames;
	Open(First);
}

void FSD2SeasonFlow::Open(ESD2SeasonScreen First)
{
	Own = ProgramOf(First);
	Screen.Reset();
	Ctx.World.Reset();
	Ctx.World.OwnBackground = Own ? &Own->Background : nullptr;
	Ctx.Song = Own ? Own->Music.Get() : Ctx.Look->Music.Get();
	Bg.Start(Ctx.World.GetBackground());
	Bg.Frame = Own ? Own->PulseAhead : Ctx.Look->PulseAhead;
	if (First == ESD2SeasonScreen::Card || (Own && !Own->bStarOpens))
	{
		// (back from a scene or a match the card has a star of its own)
		Show(First);
		return;
	}
	Bg.Prompts = Own ? ESD2MenuPrompts::OnTheRight : ESD2MenuPrompts::OnTheRightNoBack;
	Now = First;
	MoveStar(false);
}

void FSD2SeasonFlow::Show(ESD2SeasonScreen Which)
{
	Now = Which;
	switch (Which)
	{
	case ESD2SeasonScreen::FirstMenu: Screen = MakeUnique<FSD2SeasonFirstMenu>(Ctx); break;
	case ESD2SeasonScreen::Saves: Screen = MakeUnique<FSD2SeasonSaves>(Ctx); break;
	case ESD2SeasonScreen::EnterPlayers: Screen = MakeUnique<FSD2SeasonPlayers>(Ctx); break;
	case ESD2SeasonScreen::ChooseTheMen: Screen = MakeUnique<FSD2SeasonSelect>(Ctx); break;
	case ESD2SeasonScreen::Menu: Screen = MakeUnique<FSD2SeasonMenu>(Ctx); break;
	case ESD2SeasonScreen::StatusList: Screen = MakeUnique<FSD2StatusList>(Ctx); break;
	case ESD2SeasonScreen::StatusMan: Screen = MakeUnique<FSD2StatusCard>(Ctx); break;
	case ESD2SeasonScreen::BeltRecords: Screen = MakeUnique<FSD2BeltRecords>(Ctx); break;
	case ESD2SeasonScreen::Rankings: Screen = MakeUnique<FSD2RankingsScreen>(Ctx); break;
	case ESD2SeasonScreen::ShowPicture: Screen = MakeUnique<FSD2SeasonShowPicture>(Ctx); break;
	case ESD2SeasonScreen::Card: Screen = MakeUnique<FSD2SeasonCardScreen>(Ctx); break;
	case ESD2SeasonScreen::Scene: GoElsewhere(); return;
	default: Leave(Which); return;
	}
	Ctx.Season->GetGameInstance()->GetSubsystem<USD2SaveSubsystem>()->Autosave();
	Go(EPhase::Screen);
}

void FSD2SeasonFlow::Leave(ESD2SeasonScreen For)
{
	Now = For;
	Screen.Reset();
	Ctx.World.Reset();
	if (Own)
	{
		Bg.Header = Own->bNameStays ? Own->Name : FString();
	}
	else
	{
		// the song fades while everything stands still, then the star closes over the bare background
		Bg.Header = Ctx.Look->Name;
		Bg.Prompts = ESD2MenuPrompts::None;
		Bg.bGlobe = true;
		if (Ctx.Song)
		{
			Ctx.StopSong();
		}
	}
	MoveStar(true);
}

void FSD2SeasonFlow::GoElsewhere()
{
	Ctx.World.Reset();
	if (!Ctx.Season->bPassesOver)
	{
		Screen.Reset();
		bGoesOn = true;
		Go(EPhase::Finished);
		return;
	}
	Ctx.Season->PassOver();
	Ctx.Song = Ctx.Look->Music;
	Show(Ctx.Season->GetShow().GetStep() == ESD2ShowStep::None ? ESD2SeasonScreen::Menu : ESD2SeasonScreen::Card);
}

void FSD2SeasonFlow::OnClosed()
{
	if (Now == ESD2SeasonScreen::Match)
	{
		GoElsewhere();
		return;
	}
	if (Now != ESD2SeasonScreen::MainMenu)
	{
		Open(Now);
		return;
	}
	Ctx.World.Reset();
	Ctx.Song = (*Ctx.Art)->MenuMusic;
	Go(EPhase::Finished);
}

int32 FSD2SeasonFlow::GetStarFrames() const
{
	return Own && Phase == EPhase::Closes ? Own->StarOutFrames : FSD2ProgramFlow::GetStarFrames();
}

void FSD2SeasonFlow::OnOpened()
{
	Ctx.World.Reset();
	Show(Now);
}

bool FSD2SeasonFlow::TickScreen(FSD2MenuCanvas& C)
{
	const bool bDrew = Screen->Tick(C);
	if (const ESD2SeasonScreen Next = Screen->Next; Next != ESD2SeasonScreen::None)
	{
		ProgramOf(Next) != ProgramOf(Now) ? Leave(Next) : Show(Next);
	}
	return bDrew;
}

void FSD2SeasonFlow::GoOn(const UObject& From)
{
	Ctx.Season->GoOn(From);
}

FString FSD2SeasonFlow::DebugState() const
{
	return TEXT("season ") + DescribePhase() + (Phase == EPhase::Screen && Screen ? TEXT(" | ") + Screen->DebugState() : FString());
}

// ================================================================================================================ the widget

USD2SeasonWidget::USD2SeasonWidget(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	Program = &Flow;
}

bool USD2SeasonWidget::Begin(ESD2SeasonScreen First, ESD2SeasonScreen Home)
{
	const USD2SeasonScreensData* Look = LoadArt() ? Art.LoadSeason() : nullptr;
	USD2SeasonSubsystem* Season = GetGameInstance() ? GetGameInstance()->GetSubsystem<USD2SeasonSubsystem>() : nullptr;
	if (!Look || !Season || !Season->Open())
	{
		return false;
	}
	Flow.Begin(Art, *Look, *Season, First, Home);
	Blank();                                                              // (nothing of the visit before)
	return true;
}
