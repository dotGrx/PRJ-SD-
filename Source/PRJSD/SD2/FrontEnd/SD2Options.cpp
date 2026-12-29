// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2Options.h"
#include "SD2/FrontEnd/SD2MenuScreens.h"
#include "SD2/FrontEnd/SD2MovieWidget.h"
#include "SD2/Save/SD2SaveSubsystem.h"
#include "SD2/Wrestler/SD2Locomotion.h"
#include "BinkMediaPlayer.h"
#include "BinkMediaTexture.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/StreamableManager.h"

static USD2DataSubsystem* GetData()
{
	return GEngine ? GEngine->GetEngineSubsystem<USD2DataSubsystem>() : nullptr;
}

// ================================================================================================================ the screens

void FSD2OptionsFlow::Begin(const FSD2MenuArt& InArt, int32 Cursor)
{
	// FUN_800a297c: the background with its columns in place and without prompts, the star, and behind it nothing yet
	Art = &InArt;
	Look = &InArt->Options;
	Entries = Look->GetEntries();
	Opened = nullptr;
	Wait = 0;
	Bg = FSD2MenuBackground();
	Bg.Prompts = ESD2MenuPrompts::None;
	World.Reset();
	World.Look = &*InArt;
	// its pages of rules are the VS screen's in the letters of its own page
	Rules = InArt->Rules;
	Rules.Title.Font = Look->Settings.Title.Font;
	Rules.Name.Font = Look->Settings.Name.Font;
	Rules.ValueFont = Look->Settings.ValueFont;
	Rules.UnderlineStart = Look->Settings.UnderlineStart;
	Menu.Cursor = Cursor;
	MoveStar(false);
}

void FSD2OptionsFlow::MoveStar(bool bCloses)
{
	World.Spawn<FSD2MenuIris>()->bCloses = bCloses;
	Go(bCloses ? EPhase::Closes : EPhase::Opens);
}

void FSD2OptionsFlow::Frame(uint16 Held)
{
	Pad.Read(Held);
	World.Frame();
}

void FSD2OptionsFlow::ShowMenu()
{
	// FUN_800a7ef8, FUN_800acf40, FUN_800aca48
	Opened = nullptr;
	World.Reset();
	TArray<UTexture2D*> Words;
	for (const FSD2OptionsEntry* Entry : Entries)
	{
		Words.Add(Entry->Label);
	}
	const int32 Cursor = Menu.Cursor;
	Menu.Build(World, Look->Balls, Words, Look->MenuPlace, Look->MenuStep, Look->MenuDepth);
	Menu.Cursor = FMath::Clamp(Cursor, 0, Entries.Num() - 1);
	Menu.Layout();
	Menu.SetVisible(true);
	Menu.FlyIn(World, Look->MenuFlyFrames, Sounds);
	Go(EPhase::FlyIn);
}

const FSD2RulesScreen& FSD2OptionsFlow::GetPage() const
{
	const ESD2OptionsEntry Is = Opened ? Opened->Opens : ESD2OptionsEntry::Settings;
	return Is == ESD2OptionsEntry::Video ? static_cast<const FSD2RulesScreen&>(Video) : Is == ESD2OptionsEntry::Saves ? Saves : Page;
}

void FSD2OptionsFlow::OpenPage()
{
	const FSD2GameOptions Options = GetData() ? GetData()->GetOptions() : FSD2GameOptions();
	switch (Opened->Opens)
	{
	case ESD2OptionsEntry::Settings: Page.Begin(*Art, Look->Settings, Look->Settings.Pages[0], Options); break;
	case ESD2OptionsEntry::Video: Video.Begin(*Art, Look->Video); break;
	case ESD2OptionsEntry::Saves: Saves.Begin(*Art, Look->Saves, *Games); break;
	default: Page.Begin(*Art, Rules, Rules.Pages[Opened->Page], Options); break;
	}
	Wait = (*Art)->Pauses.Rules;
	Go(EPhase::Page);
}

void FSD2OptionsFlow::Input()
{
	if (Pad.Pressed & SD2Pad::Down)
	{
		Menu.Go(1, Sounds);
	}
	if (Pad.Pressed & SD2Pad::Up)
	{
		Menu.Go(-1, Sounds);
	}
	if (Pad.Edge() & SD2Pad::Cross)
	{
		Sounds.Add(ESD2MenuSound::Select);
		Opened = Entries[Menu.Cursor];
		Menu.FlyOut(Look->MenuFlyFrames, Sounds);
		Bg.FadePromptsOut();
		Go(EPhase::FlyOut);
	}
}

void FSD2OptionsFlow::OnClosed()
{
	World.Reset();
	Go(Opened->Opens == ESD2OptionsEntry::Credits ? EPhase::Film : EPhase::Finished);
}

bool FSD2OptionsFlow::Tick(uint16 Held, FSD2MenuCanvas& C)
{
	Sounds.Reset();
	if (Wait > 0)
	{
		--Wait;
		Pad.Read(Held);
		return false;
	}
	C.bCutsAtTheEdge = Look->bCutsAtTheEdge;
	World.C = &C;
	World.Bg = &Bg;
	const int32 StarFrames = (*Art)->Menus.Star.WaitFrames;
	switch (Phase)
	{
	case EPhase::Opens:
		Frame(Held);
		if (++PhaseFrame >= StarFrames)
		{
			World.Reset();
			Go(EPhase::Name);
		}
		return true;
	case EPhase::Name:
		// the last of these frames comes again and again while a letter is still falling
		if (PhaseFrame == 1)
		{
			Name = World.Spawn<FSD2MenuHeaderObj>();
			Name->Start((*Art)->Background, Look->Name);
		}
		Frame(Held);
		PhaseFrame += PhaseFrame == Look->NameFrames - 1 && Name && Name->Busy() ? 0 : 1;
		if (PhaseFrame >= Look->NameFrames)
		{
			Name.Reset();
			Bg.Header = Look->Name;
			ShowMenu();
		}
		return true;
	case EPhase::FlyIn:
		Menu.Pulse();
		Frame(Held);
		if (++PhaseFrame >= Look->MenuFlyFrames)
		{
			Bg.Prompts = ESD2MenuPrompts::OnTheRightNoBack;
			Bg.FadePromptsIn();
			Go(EPhase::Menu);
		}
		return true;
	case EPhase::Menu:
		Menu.Pulse();
		Frame(Held);
		Input();
		return true;
	case EPhase::FlyOut:
		Menu.Pulse();
		Frame(Held);
		if (++PhaseFrame >= Look->OutFrames)
		{
			World.Reset();
			if (Opened->Opens == ESD2OptionsEntry::Credits || Opened->Opens == ESD2OptionsEntry::Exit)
			{
				MoveStar(true);
			}
			else
			{
				OpenPage();
			}
		}
		return true;
	case EPhase::Page:
	{
		FSD2RulesScreen& Now = EditPage();
		if (PhaseFrame++ == 0)
		{
			Now.Pad = Pad;                                              // one pad for all of it
		}
		const bool bDrew = Now.Tick(Held, Bg, C);
		Sounds.Append(Now.Sounds);
		if (Now.bOptionsChanged && GetData())
		{
			GetData()->SetOptions(Now.GetOptions());
		}
		if (Now.Phase == FSD2RulesScreen::EPhase::Finished)
		{
			Pad = Now.Pad;
			if (Games)
			{
				Games->SaveOptions();
			}
			ShowMenu();
		}
		return bDrew;
	}
	case EPhase::Closes:
		Frame(Held);
		if (++PhaseFrame >= StarFrames)
		{
			OnClosed();
		}
		return true;
	default:
		Pad.Read(Held);
		return false;
	}
}

FString FSD2OptionsFlow::DebugState() const
{
	static const TCHAR* Names[] = { TEXT("Opens"), TEXT("Name"), TEXT("FlyIn"), TEXT("Menu"), TEXT("FlyOut"), TEXT("Page"), TEXT("Closes"),
		TEXT("Film"), TEXT("Finished") };
	return FString::Printf(TEXT("options phase=%s/%d wait=%d cursor=%d%s"), Names[int32(Phase)], PhaseFrame, Wait, Menu.Cursor,
		Phase == EPhase::Page ? *(TEXT(" | ") + GetPage().DebugState()) : TEXT(""));
}

// ================================================================================================================ the widget

void USD2OptionsWidget::Begin()
{
	HideFilm();
	if (!LoadArt())
	{
		return;
	}
	Flow.Games = GetGameInstance() ? GetGameInstance()->GetSubsystem<USD2SaveSubsystem>() : nullptr;
	Flow.Begin(Art);
	Frame = FSD2MenuCanvas();                                             // (black until its first frame: nothing of the visit before)
	const FSD2OptionsLook& Look = Art->Options;
	TArray<FSoftObjectPath> Parts = { Look.Credits.Music.ToSoftObjectPath(), Look.MoviePlayer.ToSoftObjectPath(), Look.MovieTexture.ToSoftObjectPath() };
	Parts.RemoveAll([](const FSoftObjectPath& P) { return P.IsNull(); });
	FilmParts = Parts.Num() > 0 ? UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Parts)) : nullptr;
}

void USD2OptionsWidget::GameFrame(TConstArrayView<uint16> Pads)
{
	if (!Art.IsLoaded() || Pads.IsEmpty())
	{
		return;
	}
	uint16 Edges = 0;
	for (int32 i = 0; i < FMath::Min(Pads.Num(), SD2::NumPads); ++i)
	{
		Edges |= Pads[i] & ~PadsBefore[i];
		PadsBefore[i] = Pads[i];
	}
	if (Film && Flow.Phase == FSD2OptionsFlow::EPhase::Film && (!Film->IsPlaying() || (Edges & SD2Pad::Start)))
	{
		HideFilm();
		Flow.EndFilm();
	}
	const FSD2OptionsFlow::EPhase Last = Flow.Phase;
	FSD2MenuCanvas C;
	if (Flow.Tick(Pads[0], C))
	{
		Frame = MoveTemp(C);                                              // a frame without drawing keeps the picture, like the console
		++Drawn;
	}
	for (const ESD2MenuSound Sound : Flow.Sounds)
	{
		PlayMenuSound(Sound);
	}
	if (Flow.Phase == FSD2OptionsFlow::EPhase::Film && Last != Flow.Phase)
	{
		ShowFilm();
	}
}

void USD2OptionsWidget::ShowFilm()
{
	Film = USD2MovieWidget::ShowCredits(GetOwningPlayer(), Art->Options);
	if (!Film)
	{
		Flow.EndFilm();
	}
}

void USD2OptionsWidget::HideFilm()
{
	if (Film)
	{
		Film->Close();
		Film = nullptr;
	}
}

USoundBase* USD2OptionsWidget::GetSong() const
{
	if (!Art.IsLoaded())
	{
		return nullptr;
	}
	switch (Flow.GetSong())
	{
	case FSD2OptionsFlow::ESong::Own: return Art->Options.Music;
	case FSD2OptionsFlow::ESong::Menus: return Art->MenuMusic;
	default: return nullptr;
	}
}

FString USD2OptionsWidget::GetDebugState() const
{
	const FString Now = FString::JoinBy(FSD2GameOptions::GetNames(), TEXT(","), [](FName N) { return FString::FromInt(USD2GameData::GetOptions().GetNumber(N)); });
	return FString::Printf(TEXT("%s options=%s drawn=%d"), *Flow.DebugState(), *Now, Drawn) + (Film ? TEXT(" | ") + Film->GetDebugState() : FString());
}
