// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2FrontEnd.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Core/SD2SceneGate.h"
#include "SD2/Data/SD2FrontEndData.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/FrontEnd/SD2CharacterSelect.h"
#include "SD2/FrontEnd/SD2Matchup.h"
#include "SD2/FrontEnd/SD2MenuScreens.h"
#include "SD2/FrontEnd/SD2MovieWidget.h"
#include "SD2/FrontEnd/SD2Options.h"
#include "SD2/FrontEnd/SD2PpvScreens.h"
#include "SD2/FrontEnd/SD2TeamScreens.h"
#include "SD2/FrontEnd/SD2SeasonScreens.h"
#include "SD2/FrontEnd/SD2Title.h"
#include "SD2/Input/SD2Pads.h"
#include "SD2/Match/SD2MatchSetup.h"
#include "SD2/Match/Types/Rumble/SD2RumbleFeature.h"
#include "SD2/Match/Types/Tournament/SD2TournamentFeature.h"
#include "SD2/Ppv/SD2PpvSubsystem.h"
#include "SD2/Save/SD2SaveSubsystem.h"
#include "SD2/Season/SD2SeasonSubsystem.h"
#include "SD2/Data/SD2TournamentData.h"
#include "SD2/Wrestler/SD2Locomotion.h"
#include "Algo/Count.h"
#include "Algo/Transform.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

ASD2FrontEndPlayerController::ASD2FrontEndPlayerController()
{
	bShowMouseCursor = false;
}

void ASD2FrontEndPlayerController::BeginPlay()
{
	Super::BeginPlay();
	SetInputMode(FInputModeGameOnly());
}

ASD2FrontEndGameMode::ASD2FrontEndGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	PlayerControllerClass = ASD2FrontEndPlayerController::StaticClass();
	DefaultPawnClass = nullptr;
	HUDClass = nullptr;
	SelectWidgetClass = USD2CharacterSelectWidget::StaticClass();
	MatchupWidgetClass = USD2MatchupWidget::StaticClass();
	MenuWidgetClass = USD2MenuFlowWidget::StaticClass();
	TitleWidgetClass = USD2TitleWidget::StaticClass();
	OptionsWidgetClass = USD2OptionsWidget::StaticClass();
	SeasonWidgetClass = USD2SeasonWidget::StaticClass();
	PpvWidgetClass = USD2PpvWidget::StaticClass();
	TeamsWidgetClass = USD2TeamsWidget::StaticClass();
}

USD2MatchSetupSubsystem* ASD2FrontEndGameMode::GetSetup() const
{
	return GetGameInstance() ? GetGameInstance()->GetSubsystem<USD2MatchSetupSubsystem>() : nullptr;
}

void ASD2FrontEndGameMode::StartPlay()
{
	Super::StartPlay();
	if (USD2PadSubsystem* Players = USD2PadSubsystem::Get(this))
	{
		Players->JoinPlayers();
	}
	const USD2GameData* Game = USD2GameData::Get();
	Look = Game ? Game->FrontEnd.LoadSynchronous() : nullptr;
	if (!Look)
	{
		UE_LOG(LogTemp, Error, TEXT("SD2FE: DA_SD2_Game has no front end"));
		return;
	}
	SeedNumbers();
	bManualStep = FParse::Param(FCommandLine::Get(), TEXT("SD2ManualStep"));
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	Select = CreateWidget<USD2CharacterSelectWidget>(PC, SelectWidgetClass ? *SelectWidgetClass : USD2CharacterSelectWidget::StaticClass());
	if (Select)
	{
		Select->AddToViewport(0);
	}
	Matchup = CreateWidget<USD2MatchupWidget>(PC, MatchupWidgetClass ? *MatchupWidgetClass : USD2MatchupWidget::StaticClass());
	if (Matchup)
	{
		Matchup->AddToViewport(1);
		Matchup->LoadArt();
	}
	Menus = CreateWidget<USD2MenuFlowWidget>(PC, MenuWidgetClass ? *MenuWidgetClass : USD2MenuFlowWidget::StaticClass());
	if (Menus)
	{
		Menus->AddToViewport(2);
		Menus->Init();
		Menus->GetFlow().Ctx.Rng = &Rng;
		// back from a match whose results are kept (SLOBBER KNOCKER) the front end puts the new one in first (FUN_800ad26c, main
		// loop with 0x800960FF == 9 and the rule byte CC)
		if (USD2MatchSetupSubsystem* Results = GetSetup())
		{
			Results->KeepRecord();
			Menus->GetFlow().RecordsOf = [Results](const USD2MatchTypeData& Type) { return Results->GetRecords(Type); };
			Menus->GetFlow().CanBeMade = [this](const USD2MatchTypeData& Type) { return CanBeMade(Type); };
			Menus->GetFlow().OnMainMenuChoice = [Results](int32 Entry) { Results->MainMenuEntry = Entry; };
		}
	}
	Title = CreateWidget<USD2TitleWidget>(PC, TitleWidgetClass ? *TitleWidgetClass : USD2TitleWidget::StaticClass());
	if (Title)
	{
		Title->AddToViewport(3);
	}
	Options = CreateWidget<USD2OptionsWidget>(PC, OptionsWidgetClass ? *OptionsWidgetClass : USD2OptionsWidget::StaticClass());
	if (Options)
	{
		Options->AddToViewport(4);
	}
	Season = CreateWidget<USD2SeasonWidget>(PC, SeasonWidgetClass ? *SeasonWidgetClass : USD2SeasonWidget::StaticClass());
	if (Season)
	{
		Season->AddToViewport(5);
	}
	Ppv = CreateWidget<USD2PpvWidget>(PC, PpvWidgetClass ? *PpvWidgetClass : USD2PpvWidget::StaticClass());
	if (Ppv)
	{
		Ppv->AddToViewport(5);
	}
	Teams = CreateWidget<USD2TeamsWidget>(PC, TeamsWidgetClass ? *TeamsWidgetClass : USD2TeamsWidget::StaticClass());
	if (Teams)
	{
		Teams->AddToViewport(5);
	}
	// where the front end starts: the title on boot; the MAIN MENU after a match (SD2: WINNER -> MAIN MENU, cursor on
	// EXHIBITION), but a tournament goes on; probes: -SD2FrontEndStart=title|menu|select
	USD2MatchSetupSubsystem* Setup = GetSetup();
	if (Setup)
	{
		for (FSD2MatchEntrant& E : Setup->Entrants)
		{
			E.EntryNumber = -1;                                  // (0x800F731C belongs to the program, which is loaded anew)
		}
	}
	FString Start = TEXT("title");
	USD2SeasonSubsystem* Played = GetGameInstance() ? GetGameInstance()->GetSubsystem<USD2SeasonSubsystem>() : nullptr;
	const USD2SeasonSubsystem::EReturn Back = Played ? Played->TakeReturn() : USD2SeasonSubsystem::EReturn::None;
	USD2PpvSubsystem* Created = GetGameInstance() ? GetGameInstance()->GetSubsystem<USD2PpvSubsystem>() : nullptr;
	if (Back != USD2SeasonSubsystem::EReturn::None)
	{
		Start = Back == USD2SeasonSubsystem::EReturn::Card ? TEXT("season:Card") : TEXT("season:Menu");      // (a scene or a match of it is over)
	}
	else if (Created && Created->TakeReturn())
	{
		Start = TEXT("ppv:Card");
	}
	else if (Setup && Setup->bReturnToFrontEnd)
	{
		Start = Setup->Tournament.IsRunning() ? TEXT("bracket") : TEXT("menu");
		if (!Setup->Tournament.IsRunning())
		{
			Setup->CountForRankings();                           // FUN_800a5888 (a match of a tournament: BeginBracket)
		}
	}
	else
	{
		FParse::Value(FCommandLine::Get(), TEXT("SD2FrontEndStart="), Start);
	}
	if (USD2SaveSubsystem* Saves = USD2SaveSubsystem::Get(this))
	{
		Saves->Autosave();                                       // (what the last match has changed)
	}
	if (Played && Played->TakeCredits())
	{
		BeginFilm(Start);
		return;
	}
	DebugGoTo(Start);
}

void ASD2FrontEndGameMode::BeginFilm(const FString& Then)
{
	// EXE/0006 with 0x8009613a = 1: the film of the CREDITS, START ends it
	AfterFilm = Then;
	FMemory::Memset(FilmPads, 0xFF);                             // (a button that is held already does not count)
	Stage = EStage::Film;
	ShowOnly(nullptr);
	Film = USD2MovieWidget::ShowCredits(GetWorld()->GetFirstPlayerController(), Look->Options);
	UE_LOG(LogTemp, Log, TEXT("SD2FE film: %s"), Film ? *Film->GetDebugState() : TEXT("none"));
}

void ASD2FrontEndGameMode::SeedNumbers()
{
	FrameCounter = Rng.Begin() ? 0 : uint32(FMath::Rand());
}

void ASD2FrontEndGameMode::DebugGoTo(const FString& Where)
{
	SeedNumbers();
	if (Where.Equals(TEXT("select"), ESearchCase::IgnoreCase))
	{
		// straight into the character select of the game's default match (EXHIBITION > SINGLE > NO MANAGER > 1P vs COM)
		PlaySong(Look->MenuMusic);
		if (Menus && Menus->GetFlow().GoToSelect(USD2GameData::GetDefaultMatch()))
		{
			EnterSelect();
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("SD2FE: no menu leads to the default match %s"), *GetNameSafe(USD2GameData::GetDefaultMatch()));
			BeginMenus(true);
		}
	}
	else if (Where.Equals(TEXT("bracket"), ESearchCase::IgnoreCase))
	{
		// FUN_800A58EC with the front end loaded anew: the tree is there at once, the column beside it still slides in
		PlaySong(Look->MenuMusic);
		if (Matchup)
		{
			Matchup->GetBackground().Start(Look->Background);
		}
		BeginBracket();
	}
	else if (Where.StartsWith(TEXT("menu"), ESearchCase::IgnoreCase) || Where.Equals(TEXT("mainmenu"), ESearchCase::IgnoreCase))
	{
		BeginMenus(true);
	}
	else if (Where.Equals(TEXT("options"), ESearchCase::IgnoreCase))
	{
		BeginOptions();
	}
	else if (Where.StartsWith(TEXT("season"), ESearchCase::IgnoreCase))
	{
		FString Season_, Screen;
		Where.Split(TEXT(":"), &Season_, &Screen);
		const int64 First = StaticEnum<ESD2SeasonScreen>()->GetValueByNameString(Screen);
		BeginSeason(First == INDEX_NONE ? ESD2SeasonScreen::FirstMenu : ESD2SeasonScreen(First), ESD2SeasonScreen::Menu);
	}
	else if (Where.StartsWith(TEXT("ppv"), ESearchCase::IgnoreCase))
	{
		FString Ppv_, Screen;
		Where.Split(TEXT(":"), &Ppv_, &Screen);
		const int64 First = StaticEnum<ESD2PpvScreen>()->GetValueByNameString(Screen);
		BeginPpv(First == INDEX_NONE ? ESD2PpvScreen::FirstMenu : ESD2PpvScreen(First));
	}
	else if (FString Own_, Screen; Where.Split(TEXT(":"), &Own_, &Screen) && Own_.Equals(TEXT("own"), ESearchCase::IgnoreCase))
	{
		BeginOwnScreen(ESD2MenuScreen(FMath::Max<int64>(0, StaticEnum<ESD2MenuScreen>()->GetValueByNameString(Screen))));
	}
	else
	{
		BeginTitle();
	}
}

void ASD2FrontEndGameMode::ShowOnly(UUserWidget* W)
{
	for (UUserWidget* X : { static_cast<UUserWidget*>(Select.Get()), static_cast<UUserWidget*>(Matchup.Get()),
		static_cast<UUserWidget*>(Menus.Get()), static_cast<UUserWidget*>(Title.Get()), static_cast<UUserWidget*>(Options.Get()),
		static_cast<UUserWidget*>(Season.Get()), static_cast<UUserWidget*>(Ppv.Get()), static_cast<UUserWidget*>(Teams.Get()) })
	{
		if (X)
		{
			X->SetVisibility(X == W ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}
	}
}

void ASD2FrontEndGameMode::ShowSelect(bool bSelect)
{
	ShowOnly(bSelect ? static_cast<UUserWidget*>(Select.Get()) : static_cast<UUserWidget*>(Matchup.Get()));
}

void ASD2FrontEndGameMode::Hold(int32 Frames, TFunction<void()> Then)
{
	Stage = EStage::Hold;
	HoldFrames = Frames;
	AfterHold = MoveTemp(Then);
}

void ASD2FrontEndGameMode::BeginTitle()
{
	// EXE/0006: the title from its first frame, XA WRES 57 with it (the XA driver loops it until Start)
	Stage = EStage::Title;
	ShowOnly(Title);
	PlaySong(nullptr);
	if (Title)
	{
		Title->Begin();
	}
	if (!TitleAudio)
	{
		if (USoundBase* S = Look->TitleMusic)
		{
			TitleAudio = UGameplayStatics::CreateSound2D(this, S, 1.0f, 1.0f, 0.0f, nullptr, false, false);
			if (TitleAudio)
			{
				TitleAudio->OnAudioFinished.AddDynamic(this, &ASD2FrontEndGameMode::OnTitleMusicFinished);
			}
		}
	}
	if (TitleAudio && !TitleAudio->IsPlaying())
	{
		TitleAudio->Play();
	}
	UE_LOG(LogTemp, Log, TEXT("SD2FE title: %s, music %s"), Title ? *Title->GetTitle().DebugState() : TEXT("-"), *GetNameSafe(Look->TitleMusic));
}

void ASD2FrontEndGameMode::OnTitleMusicFinished()
{
	if (Stage == EStage::Title && TitleAudio)
	{
		TitleAudio->Play();
	}
}

void ASD2FrontEndGameMode::BeginMenus(bool bMainMenu)
{
	// EXE/0001 boot: the menu background object (columns sliding in from -120, prompts fading in), SEQ 200, the MAIN MENU
	if (TitleAudio)
	{
		TitleAudio->Stop();
	}
	PlaySong(Look->MenuMusic);
	Stage = EStage::Menus;
	ShowOnly(Menus);
	if (!Menus)
	{
		return;
	}
	if (bMainMenu)
	{
		bMakesForPpv = false;
		LoadMenus();
		const USD2MatchSetupSubsystem* Setup = GetSetup();
		Menus->GetFlow().BeginMainMenu(Setup && !SD2::HasOriginalFaults() ? Setup->MainMenuEntry : 0);
	}
	UE_LOG(LogTemp, Log, TEXT("SD2FE menus: %s"), *Menus->GetFlow().DebugState());
}

void ASD2FrontEndGameMode::LoadMenus()
{
	Menus->Blank();                                          // (nothing of the visit before)
	Menus->GetBackground().Start(Look->Background);
	Menus->GetFlow().Ctx.World.Reset();
	Menus->GetFlow().Ctx.bTransitionDone = false;            // EXE/0001 (re)loaded: the first menu opens with the star
}

void ASD2FrontEndGameMode::BeginMaker()
{
	// EXE/0001 with 0x800960FF = 1; the song of the P.P.V. goes on
	bMakesForPpv = true;
	Stage = EStage::Menus;
	ShowOnly(Menus);
	LoadMenus();
	Menus->GetFlow().BeginPart(Ppv->GetMaker());
	UE_LOG(LogTemp, Log, TEXT("SD2FE a match for the P.P.V.: %s"), *Menus->GetFlow().DebugState());
}

void ASD2FrontEndGameMode::MatchIsMade(const FSD2MenuBackground& Last)
{
	const USD2MatchTypeData& Type = *Menus->GetFlow().Choice.Match;
	KeepTitles();
	GetGameInstance()->GetSubsystem<USD2PpvSubsystem>()->PutMatch(Type, GetSetup()->Entrants, RuleSetup.TitleMask);
	UE_LOG(LogTemp, Log, TEXT("SD2FE made for the P.P.V.: %s, titles %d"), *Type.GetName(), RuleSetup.TitleMask);
	ReturnToMenus(Last);
	Menus->GetFlow().ClosePart();
}

TArray<int32> ASD2FrontEndGameMode::GetAway() const
{
	return bMakesForPpv ? GetGameInstance()->GetSubsystem<USD2PpvSubsystem>()->GetBooked() : TArray<int32>();
}

bool ASD2FrontEndGameMode::CanBeMade(const USD2MatchTypeData& Type) const
{
	if (bMakesForPpv && !GetGameInstance()->GetSubsystem<USD2PpvSubsystem>()->CanHave(Type))
	{
		return false;
	}
	if (Type.Titles != ESD2TitleStakes::Always)
	{
		return true;
	}
	// it takes people from the ranking of its title, the champion too
	const FSD2Rankings& Rankings = GetSetup()->GetRankings();
	const TArray<int32> Ranked = Rankings.RankingOf(Type.TitleOnTheLine), Away = GetAway();
	const int32 Seats = Type.LineUp && Type.LineUp->Lines.Num() > 0 ? Type.LineUp->Lines[0].Seats.Num() : 0;
	return !Away.Contains(Rankings.Champion(Type.TitleOnTheLine)) && Algo::CountIf(Ranked, [&Away](int32 Man) { return !Away.Contains(Man); }) >= Seats;
}

void ASD2FrontEndGameMode::BeginOptions()
{
	if (!Options)
	{
		BeginMenus(true);
		return;
	}
	if (TitleAudio)
	{
		TitleAudio->Stop();
	}
	Stage = EStage::Options;
	ShowOnly(Options);
	Options->Begin();
	PlaySong(Options->GetSong());
}

void ASD2FrontEndGameMode::BeginOwnScreen(ESD2MenuScreen Which)
{
	switch (Which)
	{
	case ESD2MenuScreen::Options: BeginOptions(); break;
	case ESD2MenuScreen::Season: BeginSeason(ESD2SeasonScreen::FirstMenu, ESD2SeasonScreen::Menu); break;
	case ESD2MenuScreen::Ppv: BeginPpv(ESD2PpvScreen::FirstMenu); break;
	case ESD2MenuScreen::BeltRecords: BeginSeason(ESD2SeasonScreen::BeltRecords, ESD2SeasonScreen::MainMenu); break;
	case ESD2MenuScreen::Rankings: BeginSeason(ESD2SeasonScreen::Rankings, ESD2SeasonScreen::MainMenu); break;
	case ESD2MenuScreen::Stable: BeginTeams(false); break;
	case ESD2MenuScreen::Manager: BeginTeams(true); break;
	default: BeginMenus(true); break;
	}
}

void ASD2FrontEndGameMode::BeginSeason(ESD2SeasonScreen First, ESD2SeasonScreen Home)
{
	ShowProgram(Season, Season && Season->Begin(First, Home));
}

void ASD2FrontEndGameMode::BeginPpv(ESD2PpvScreen First)
{
	ShowProgram(Ppv, Ppv && Ppv->Begin(First));
}

void ASD2FrontEndGameMode::BeginTeams(bool bManagers)
{
	ShowProgram(Teams, Teams && Teams->Begin(bManagers, Rng));
}

void ASD2FrontEndGameMode::ShowProgram(USD2ProgramWidget* Which, bool bHasBegun)
{
	if (!bHasBegun)
	{
		BeginMenus(true);
		return;
	}
	if (TitleAudio)
	{
		TitleAudio->Stop();
	}
	Stage = EStage::Program;
	Program = Which;
	ShowOnly(Program);
	PlaySong(Program->GetSong());
}

void ASD2FrontEndGameMode::BackToTheMainMenu()
{
	BeginMenus(true);
	if (Menus)
	{
		Menus->GetBackground().Frame = 0;
	}
}

void ASD2FrontEndGameMode::ReturnToMenus(const FSD2MenuBackground& Last)
{
	Menus->GetBackground().GoOnFrom(Last);
	Stage = EStage::Menus;
	ShowOnly(Menus);
}

void ASD2FrontEndGameMode::EnterSelect()
{
	// FUN_800a9a70 screens 0xE..0x11: the select screen of the match, with the menus' header
	if (!Select || !Menus)
	{
		return;
	}
	const FSD2MenuFlow::FChoice& C = Menus->GetFlow().Choice;
	const FSD2LineUp* Line = C.GetLine();
	if (Line && C.Match->LineUp->bEntries && Line->NumPads() == 0)
	{
		// screen 0x12 (ALL COM): there is nobody to choose for
		FSD2MenuBackground& Bg = Matchup->GetBackground();
		Bg = Menus->GetBackground();
		Bg.Columns = FSD2MenuBackground::EColumns::Scroll;
		OnMenChosen(false);
		return;
	}
	Select->SetHeader(C.Header, C.Label1, C.Label2, C.Match ? C.Match->Picture : TSoftObjectPtr<UTexture2D>());
	BeginSelect();
	// the background object goes on from the menus; its columns come back in from where they are
	FSD2MenuBackground& Bg = Select->GetMutableModel().Bg;
	Bg.GoOnFrom(Menus->GetBackground());
	Bg.Columns = FSD2MenuBackground::EColumns::SlideIn;
	UE_LOG(LogTemp, Log, TEXT("SD2FE select for %s (%s, players %s|%s)"), *C.Header, *GetNameSafe(C.Match), *C.Label1, *C.Label2);
}

void ASD2FrontEndGameMode::PlaySong(USoundBase* NewSong, float FadeSeconds)
{
	if (NewSong == Song)
	{
		return;
	}
	// FUN_800d4ec4 (SsSeqStop, SsSeqClose), then FUN_800d4c2c (SsSeqOpen, SsSeqPlay from tick 0). How loud it is comes from BGM VOLUME
	// (USD2SoundMixData)
	if (IsValid(Music))
	{
		Music->OnAudioFinished.RemoveDynamic(this, &ASD2FrontEndGameMode::OnSongEnds);
		Music->bAutoDestroy = true;
		if (!NewSong && FadeSeconds > 0.0f)
		{
			Music->FadeOut(FadeSeconds, 0.0f);
		}
		else
		{
			Music->Stop();
		}
	}
	Song = NewSong;
	Music = Song ? UGameplayStatics::SpawnSound2D(this, Song, 1.0f, 1.0f, 0.0f, nullptr, false, false) : nullptr;
	if (Music)
	{
		Music->OnAudioFinished.AddDynamic(this, &ASD2FrontEndGameMode::OnSongEnds);
	}
	UE_LOG(LogTemp, Log, TEXT("SD2FE music: %s%s"), *GetNameSafe(Song), Song && !Music ? TEXT(", nothing plays") : TEXT(""));
}

void ASD2FrontEndGameMode::OnSongEnds()
{
	// every song goes round and round, also one that is no loop by itself (0x800af2d0: the song of SMACKDOWN! is the title's)
	if (Song && IsValid(Music))
	{
		Music->Play();
	}
}

void ASD2FrontEndGameMode::BeginSelect(bool bContinueBackground)
{
	const FSD2MenuFlow::FChoice Choice = Menus ? Menus->GetFlow().Choice : FSD2MenuFlow::FChoice();
	const FSD2LineUp* Line = Choice.GetLine();
	if (!Select || !Matchup || !Line)
	{
		UE_LOG(LogTemp, Error, TEXT("SD2FE: no match chosen, or it has no line-up (%s)"), *GetNameSafe(Choice.Match));
		BeginMenus(true);
		return;
	}
	Stage = EStage::Select;
	ShowSelect(true);
	// a panel for each seat somebody has. The cursors start on the last picks (SD2 keeps them in the setup slots, 0x80096318 +
	// 0xC i); only the SLOBBER KNOCKER's records screen forgets the player's (FUN_800ad4d4)
	const USD2MatchTypeData& Type = *Choice.Match;
	const USD2MatchSetupSubsystem* Setup = GetSetup();
	TArray<FSD2CsPlace> Places;
	for (int32 s = 0; s < Line->Seats.Num(); ++s)
	{
		const FSD2LineUpSeat& Seat = Line->Seats[s];
		FSD2CsPlace& P = Places.AddDefaulted_GetRef();
		P.Pad = Seat.IsComputer() ? FSD2CsPlace::Computer : Seat.IsFilled() ? Seat.GetPad() : FSD2CsPlace::Nobody;
		P.Team = Seat.Team;
		if (Setup && Setup->Entrants.IsValidIndex(s) && !Type.HasRecords())
		{
			const FSD2MatchEntrant& Last = Setup->Entrants[s];
			const USD2WrestlerData* W = Last.Wrestler.LoadSynchronous();
			P.CharId = W ? W->Number : -1;
			P.Start = Last.StartStock >= 0 ? Last.StartStock : Type.StartSpecials;
			P.Max = Last.MaxStock >= 0 ? Last.MaxStock : Type.MaxSpecials;
		}
	}
	FSD2CsRules Rules;
	Rules.Step = Type.SelectStep;
	Rules.Start = Type.StartSpecials;
	Rules.Max = Type.MaxSpecials;
	if (const USD2RumbleFeature* Rumble = Type.FindFeature<USD2RumbleFeature>())
	{
		Rules.NumEntries = Rumble->Entrants;
	}
	if (Type.Titles == ESD2TitleStakes::Always)
	{
		// a match for one title (HARDCORE > TIME LIMIT TITLE, FUN_800b5148): only its ranking list, and its champion must be in
		Rules.Only = GetSetup()->GetRankings().RankingOf(Type.TitleOnTheLine);
		Rules.MustInclude = GetSetup()->GetRankings().Champion(Type.TitleOnTheLine);
	}
	Rules.Away = GetAway();
	Rules.bOnePersonOnce = bMakesForPpv;
	Select->Begin(Places, Rules, GetSetup()->GetRankings());
	if (bContinueBackground)
	{
		// back from TITLE SELECT / the VS screen: the background object goes on (no slide-in)
		Select->GetMutableModel().Bg.GoOnFrom(Matchup->GetBackground());
	}
	UE_LOG(LogTemp, Log, TEXT("SD2FE select begin: %s"), *GetDebugState());
}

FString ASD2FrontEndGameMode::GetStage() const
{
	switch (Stage)
	{
	case EStage::Title: return TEXT("pressstart");
	case EStage::Menus: return Menus ? Menus->GetFlow().StageName() : TEXT("none");
	case EStage::Select: return TEXT("select");
	case EStage::Hold: return TEXT("hold");
	case EStage::Options: return TEXT("options");
	case EStage::Program: return Program->GetStageName();
	case EStage::Film: return TEXT("film");
	case EStage::Leaving: return TEXT("leaving");
	default: break;
	}
	if (!Matchup)
	{
		return TEXT("none");
	}
	if (Matchup->GetScreen() == USD2MatchupWidget::EScreen::TitleSelect)
	{
		return TEXT("title");
	}
	if (Matchup->GetScreen() == USD2MatchupWidget::EScreen::Bracket)
	{
		return TEXT("bracket");
	}
	const FSD2VsScreen& Vs = Matchup->GetVs();
	if (Vs.Phase == FSD2VsScreen::EPhase::Rules)
	{
		return Vs.Rules.Kind == 1 ? TEXT("rules1") : TEXT("rules2");
	}
	return TEXT("vs");
}

FString ASD2FrontEndGameMode::GetMenuState() const
{
	return Menus ? Menus->GetFlow().DebugState() : FString();
}

FString ASD2FrontEndGameMode::GetDebugState() const
{
	const FString S = FString::Printf(TEXT("stage=%s | "), *GetStage());
	// what is heard in the menus, the character select and the matchup, whichever has just come or gone
	TArray<FString> Heard;
	for (const USD2MenuScreenWidget* W : TArray<const USD2MenuScreenWidget*>{ Menus, Select, Matchup })
	{
		for (const ESD2MenuSound Sound : W ? W->Heard : TArray<ESD2MenuSound>())
		{
			Heard.Add(StaticEnum<ESD2MenuSound>()->GetNameStringByValue(int64(Sound)));
		}
	}
	const FString End = FString::Printf(TEXT(" sounds=%s drawn=%d"), *FString::Join(Heard, TEXT(",")), Drawn);
	switch (Stage)
	{
	case EStage::Title: return S + (Title ? Title->GetTitle().DebugState() : FString());
	case EStage::Menus: return S + GetMenuState() + End;
	case EStage::Matchup: return S + (Matchup ? Matchup->DebugState() : FString()) + End;
	case EStage::Options: return S + (Options ? Options->GetDebugState() : FString());
	case EStage::Program: return S + Program->GetDebugState();
	case EStage::Film: return S + (Film ? Film->GetDebugState() : FString());
	default: break;
	}
	return S + (Select ? Select->GetModel().DebugState() : FString(TEXT("no select screen"))) + End;
}

FString ASD2FrontEndGameMode::DebugMatchupPrims() const
{
	switch (Stage)
	{
	case EStage::Title: return Title ? Title->DumpPrims() : FString();
	case EStage::Menus: return Menus ? Menus->DumpPrims() : FString();
	case EStage::Select: return Select ? Select->DumpPrims() : FString();
	case EStage::Options: return Options ? Options->DumpPrims() : FString();
	case EStage::Program: return Program->DumpPrims();
	case EStage::Hold:
		// the last picture of the screen before
		for (const USD2MenuScreenWidget* W : TArray<const USD2MenuScreenWidget*>{ Menus, Select, Matchup, Title })
		{
			if (W && W->GetVisibility() != ESlateVisibility::Collapsed)
			{
				return W->DumpPrims();
			}
		}
		return FString();
	default: return Matchup ? Matchup->DumpPrims() : FString();
	}
}

FString ASD2FrontEndGameMode::DebugPrims(bool bText) const
{
	const USD2PsxCanvasWidget* Up = Matchup;
	switch (Stage)
	{
	case EStage::Title: Up = Title; break;
	case EStage::Menus: Up = Menus; break;
	case EStage::Select: Up = Select; break;
	case EStage::Options: Up = Options; break;
	case EStage::Program: Up = Program; break;
	default: break;
	}
	const FString S = Up ? Up->DescribePrims() : FString();
	int32 Lines = 0;
	for (const TCHAR C : S)
	{
		Lines += C == TEXT('\n') ? 1 : 0;
	}
	return bText ? S : FString::Printf(TEXT("%d %08x"), Lines, FCrc::StrCrc32(*S));
}

void ASD2FrontEndGameMode::DebugTitleVBlank(int32 VBlank)
{
	if (Title)
	{
		Title->GetMutableTitle().VBlank = VBlank;
	}
}

void ASD2FrontEndGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Look || !Select || bLeaving || bManualStep)
	{
		return;
	}
	USD2PadSubsystem* Players = USD2PadSubsystem::Get(this);

	// the menu runs once per vblank (60 Hz), whatever the render rate
	constexpr double Step = 1.0 / 60.0;
	Accumulator = FMath::Min(Accumulator + DeltaSeconds, Step * 4);
	while (Accumulator >= Step)
	{
		Accumulator -= Step;
		uint16 Held[SD2::NumPads] = {};
		for (int32 i = 0; Players && i < SD2::NumPads; ++i)
		{
			const USD2PadSubsystem::FButtons Now = Players->Take(i);
			Held[i] = Now.Held | Now.Pressed;
		}
		if (!MenuFrame(Held))
		{
			return;
		}
	}
}

bool ASD2FrontEndGameMode::MenuFrame(TConstArrayView<uint16> Pads)
{
	for (USD2MenuScreenWidget* W : TArray<USD2MenuScreenWidget*>{ Menus, Select, Matchup })
	{
		if (W)
		{
			W->Heard.Reset();
		}
	}
	Drawn += Stage == EStage::Hold || (Stage == EStage::Menus && Menus && Menus->GetFlow().HoldFrames > 0) ? 0 : 1;
	const bool bGoOn = RunFrame(Pads);
	Rng.Index += uint8(++FrameCounter);
	if (Stage == EStage::Program)
	{
		Program->EndOfFrame(uint8(FrameCounter));
	}
	return bGoOn;
}

bool ASD2FrontEndGameMode::RunFrame(TConstArrayView<uint16> Pads)
{
	const uint16 Pad = Pads[0];
	if (Select && Stage != EStage::Select)
	{
		Select->GetMutableModel().WatchPads(Pads);              // (the console's pad words are everybody's)
	}
	switch (Stage)
	{
	case EStage::Title:
	{
		if (!Title)
		{
			BeginMenus(true);
			return true;
		}
		Title->GameFrame(Pad);
		const FSD2TitleScreen& T = Title->GetTitle();
		if (T.Phase == FSD2TitleScreen::EPhase::Finished)
		{
			UE_LOG(LogTemp, Log, TEXT("SD2FE %s"), *T.DebugState());
			if (T.Result == FSD2TitleScreen::EResult::Timeout)
			{
				// SD2 runs its attract demo here and comes back to the title (not ported: the title starts again)
				BeginTitle();
			}
			else
			{
				// Start: EXE/0001 opens the MAIN MENU
				BeginMenus(true);
			}
		}
		return true;
	}
	case EStage::Menus:
	{
		if (!Menus)
		{
			return true;
		}
		const FString Before = Menus->GetFlow().StageName();
		const USD2PadSubsystem* Players = USD2PadSubsystem::Get(this);
		Menus->GetFlow().ConnectedPads = Players ? Players->GetConnected() : 1;
		Menus->GameFrame(Pad);
		const FSD2MenuFlow& F = Menus->GetFlow();
		if (F.StageName() != Before)
		{
			UE_LOG(LogTemp, Log, TEXT("SD2FE menus -> %s"), *F.DebugState());
		}
		if (F.Screen == FSD2MenuFlow::EScreen::CharSelect)
		{
			// the real game draws nothing while the select screen loads (GP0 captures)
			Hold(Look->Pauses.Select, [this]() { EnterSelect(); });
		}
		else if (F.Screen == FSD2MenuFlow::EScreen::Closed)
		{
			bMakesForPpv = false;
			BeginPpv(ESD2PpvScreen::Card);
		}
		else if (F.Screen == FSD2MenuFlow::EScreen::Own)
		{
			// the star has closed, the console loads another program
			BeginOwnScreen(F.Path.Last().Own);
		}
		return true;
	}
	case EStage::Options:
		// back in EXE/0001 the MAIN MENU opens like after a match
		Options->GameFrame(Pads);
		PlaySong(Options->GetSong());
		if (Options->GetFlow().IsFinished())
		{
			BackToTheMainMenu();
		}
		return true;
	case EStage::Program:
	{
		const USD2PadSubsystem* Players = USD2PadSubsystem::Get(this);
		Program->GameFrame(Pads, Players ? Players->GetConnected() : 1);
		PlaySong(Program->GetSong(), Program->GetFadeSeconds());
		FSD2ProgramFlow& Way = Program->GetProgram();
		if (Way.GoesOn())
		{
			// (the last picture stays black: nothing is drawn any more)
			Stage = EStage::Leaving;
			bLeaving = true;
			PlaySong(nullptr);
			Way.GoOn(*this);
		}
		else if (Program == Ppv && Ppv->GetFlow().IsMakingAMatch())
		{
			BeginMaker();
		}
		else if (Way.IsFinished())
		{
			BackToTheMainMenu();
		}
		return true;
	}
	case EStage::Film:
	{
		bool bEnds = !Film || !Film->IsPlaying();
		for (int32 i = 0; i < FMath::Min(Pads.Num(), SD2::NumPads); ++i)
		{
			bEnds |= (Pads[i] & ~FilmPads[i] & SD2Pad::Start) != 0;
			FilmPads[i] = Pads[i];
		}
		if (bEnds)
		{
			if (Film)
			{
				Film->Close();
				Film = nullptr;
			}
			DebugGoTo(AfterFilm);
		}
		return true;
	}
	case EStage::Hold:
		// the console uploads the next screen and draws nothing: the visible screen stays as it is
		if (--HoldFrames <= 0 && AfterHold)
		{
			TFunction<void()> Then = MoveTemp(AfterHold);
			AfterHold = nullptr;
			Then();
		}
		return true;
	case EStage::Select:
	{
		const FSD2CharSelect::EPhase Before = Select->GetModel().Phase;
		Select->GameFrame(Pads);
		const FSD2CharSelect& M = Select->GetModel();
		if (M.Phase != Before)
		{
			UE_LOG(LogTemp, Log, TEXT("SD2FE %s"), *M.DebugState());
		}
		if (M.Phase == FSD2CharSelect::EPhase::Finished)
		{
			if (M.Result == FSD2CharSelect::EResult::Done)
			{
				OnSelectDone();
				return true;
			}
			// cancelled: back to the screen before (0x800F70F4[0xF] = 0xD, the player list, its cursor kept)
			KeepPicks();
			Hold(Look->Pauses.SelectLeft, [this]()
			{
				ReturnToMenus(Select->GetModel().Bg);
				Menus->GetFlow().Back();
				UE_LOG(LogTemp, Log, TEXT("SD2FE select cancelled -> %s"), *Menus->GetFlow().DebugState());
			});
		}
		return true;
	}
	case EStage::Matchup:
	{
		if (!Matchup)
		{
			return true;
		}
		Matchup->GameFrame(Pads);
		if (Matchup->GetScreen() == USD2MatchupWidget::EScreen::TitleSelect)
		{
			const FSD2TitleSelect& T = Matchup->GetTitleSelect();
			if (T.Phase == FSD2TitleSelect::EPhase::Finished)
			{
				UE_LOG(LogTemp, Log, TEXT("SD2FE %s"), *T.DebugState());
				if (T.bDecided)
				{
					// DECISION: the VS screen with the titles on the line; their holders are marked in the setup (+11, FUN_800afb84)
					RuleSetup.TitleMask = T.TitleMask;
					for (int32 s = 0; s < Entrants.Num() && s < UE_ARRAY_COUNT(T.EntrantTitles); ++s)
					{
						Entrants[s].TitleFlags = T.EntrantTitles[s];
					}
					if (bMakesForPpv)
					{
						// (its last picture stays until the star is drawn)
						Hold(1, [this]() { MatchIsMade(Matchup->GetBackground()); });
						return true;
					}
					Matchup->BeginVs(Entrants, T.TitleMask, RuleSetup);
				}
				else
				{
					// Triangle: back to the character select, picks kept
					Hold(Look->Pauses.Back, [this]() { BeginSelect(true); });
				}
			}
		}
		else if (Matchup->GetScreen() == USD2MatchupWidget::EScreen::Vs)
		{
			const FSD2VsScreen& V = Matchup->GetVs();
			if (V.Phase == FSD2VsScreen::EPhase::Finished)
			{
				UE_LOG(LogTemp, Log, TEXT("SD2FE %s"), *V.DebugState());
				if (V.Result == FSD2VsScreen::EResult::Match)
				{
					RuleSetup = V.RuleSetup;
					StartMatch();
					return false;
				}
				if (GetSetup()->Tournament.IsRunning())
				{
					// skipped: the winner goes on; Triangle: the tree offers the same match again
					GetSetup()->Tournament.bStarted &= V.Result == FSD2VsScreen::EResult::Skipped;
					Hold(Look->Pauses.Back, [this]() { BeginBracket(); });
					return true;
				}
				// Triangle: back to TITLE SELECT when it was offered, else to the select
				if (TitleOffer > 0)
				{
					Hold(Look->Pauses.BackToTitleSelect, [this]()
					{
						Stage = EStage::Matchup;
						Matchup->BeginTitleSelect(Entrants, TitleOffer);
					});
				}
				else
				{
					LeaveMatchup();
				}
			}
		}
		else if (Matchup->GetScreen() == USD2MatchupWidget::EScreen::Bracket && Matchup->GetBracket().Phase == FSD2BracketScreen::EPhase::Finished)
		{
			OnBracketDone();
		}
		return true;
	}
	default:
		return true;
	}
}

void ASD2FrontEndGameMode::KeepPicks()
{
	// FUN_800b4388 / FUN_800b558c: left either way, the wrestler under each cursor is in the setup, and nobody in the places
	// without a panel; START / MAX once a panel was done
	USD2MatchSetupSubsystem* Setup = GetSetup();
	if (!Setup || !Select)
	{
		return;
	}
	const FSD2CharSelect& M = Select->GetModel();
	const FSD2LineUp* Line = Menus ? Menus->GetFlow().Choice.GetLine() : nullptr;
	Setup->Entrants.SetNum(Line ? FMath::Min(Line->Seats.Num(), int32(UE_ARRAY_COUNT(M.Panels))) : 0);
	for (int32 s = 0; s < Setup->Entrants.Num(); ++s)
	{
		const FSD2CsPanel& P = M.Panels[s];
		const FSD2CsEntry* E = M.EntryOf(P);
		Setup->Entrants[s].Wrestler = E ? const_cast<USD2WrestlerData*>(E->Wrestler) : nullptr;
		if (P.bStored)
		{
			Setup->Entrants[s].StartStock = P.StoredStart;
			Setup->Entrants[s].MaxStock = P.StoredMax;
		}
		Setup->Entrants[s].EntryNumber = P.EntryNumber;
	}
}

void ASD2FrontEndGameMode::KeepTitles()
{
	// (the setup slots have been filled since the character select)
	TArray<FSD2MatchEntrant>& Places = GetSetup()->Entrants;
	for (int32 s = 0; s < FMath::Min(Entrants.Num(), Places.Num()); ++s)
	{
		Places[s].TitleFlags = Entrants[s].TitleFlags;
	}
}

void ASD2FrontEndGameMode::OnSelectDone()
{
	if (!Menus->GetFlow().Choice.GetLine())
	{
		BeginMenus(true);
		return;
	}
	KeepPicks();
	// the background object goes on into the next screen
	FSD2MenuBackground& Bg = Matchup->GetBackground();
	Bg = FSD2MenuBackground();
	Bg.GoOnFrom(Select->GetModel().Bg);
	Bg.Slide = 0;
	OnMenChosen(true);
}

void ASD2FrontEndGameMode::OnMenChosen(bool bLoads)
{
	// FUN_800b4388 results -> the setup bytes; FUN_800b0644: the match's rules; FUN_800aebc4: TITLE SELECT or not
	const FSD2MenuFlow::FChoice Choice = Menus->GetFlow().Choice;
	const FSD2LineUp* Line = Choice.GetLine();
	const USD2MatchTypeData& Type = *Choice.Match;
	USD2MatchSetupSubsystem* Setup = GetSetup();
	const FSD2Rankings& Rankings = Setup->GetRankings();
	auto Show = [this, bLoads](int32 Frames, TFunction<void()> Next)
	{
		if (bLoads)
		{
			Hold(Frames, MoveTemp(Next));
		}
		else
		{
			Next();
		}
	};
	Setup->Rumble.Reset();
	if (Type.FindFeature<USD2TournamentFeature>())
	{
		Show(Look->Pauses.Tournament, [this]() { BeginTournament(); });
		return;
	}
	TArray<FSD2MatchEntrant>& Places = Setup->Entrants;
	Places.SetNum(Line->Seats.Num());
	for (int32 s = 0; s < Places.Num(); ++s)
	{
		Places[s].PadSlot = Line->Seats[s].GetPad();
		Places[s].Role = Type.LineUp->GetRole(s);
		Places[s].Team = Line->Seats[s].Team;
	}
	if (Type.FindFeature<USD2RumbleFeature>())
	{
		Setup->Rumble.Draw(Type, Places, Rng);
		UE_LOG(LogTemp, Log, TEXT("SD2FE rumble: %s"), *Setup->Rumble.Describe());
	}
	ListEntrants();
	TitleOffer = FSD2TitleSelect::ComputeMask(Rankings, Entrants, Type);
	RuleSetup = FSD2MatchRuleSetup::For(&Type);
	ForcedTitles = 0;
	if (Type.Titles == ESD2TitleStakes::Always)
	{
		// HARDCORE > TIME LIMIT TITLE (FUN_800b558c): no TITLE SELECT; the champion's setup flags (+11) get the title and it goes
		// on the line (0x8009611A); the match makes him the holder (rule CA)
		ForcedTitles = uint8(1 << FMath::Max(0, Type.TitleOnTheLine - 1));
		const int32 Champ = Rankings.Champion(Type.TitleOnTheLine);
		for (FSD2MuEntrant& E : Entrants)
		{
			E.TitleFlags = Champ >= 0 && E.CharId == Champ ? ForcedTitles : 0;
		}
		TitleOffer = -1;
		RuleSetup.TitleMask = ForcedTitles;
	}
	UE_LOG(LogTemp, Log, TEXT("SD2FE select done: %s"), *FString::JoinBy(Entrants, TEXT(" vs "), [](const FSD2MuEntrant& E)
		{
			return E.CharId < 0 ? FString(TEXT("-")) : FString::Printf(TEXT("%s%s"), *E.Name,
				E.Role == ESD2MatchRole::Referee ? TEXT(" (referee)") : E.Role == ESD2MatchRole::Manager ? TEXT(" (manager)") : TEXT(""));
		}));
	if (Type.HasRecords())
	{
		// screen 0xE (SLOBBER KNOCKER): FUN_800b4388 returns into the match - no TITLE SELECT, no VS screen (recomp: the match
		// loads right after the select's outro)
		UE_LOG(LogTemp, Log, TEXT("SD2FE straight to the match, rules %s"), *RuleSetup.Describe());
		StartMatch();
		return;
	}
	UE_LOG(LogTemp, Log, TEXT("SD2FE title offer %d, rules %s"), TitleOffer, *RuleSetup.Describe());
	if (TitleOffer > 0)
	{
		Show(Look->Pauses.TitleSelect, [this]()
		{
			Stage = EStage::Matchup;
			ShowSelect(false);
			Matchup->BeginTitleSelect(Entrants, TitleOffer);
		});
	}
	else if (bMakesForPpv)
	{
		Show(Look->Pauses.Back, [this]() { MatchIsMade(Matchup->GetBackground()); });
	}
	else
	{
		Show(Look->Pauses.Versus, [this]()
		{
			Stage = EStage::Matchup;
			ShowSelect(false);
			Matchup->BeginVs(Entrants, ForcedTitles, RuleSetup);
		});
	}
}

void ASD2FrontEndGameMode::LeaveMatchup()
{
	// back to the select screen. A drawn rumble is off, the players have their own men again; where nobody chose, the player list
	// comes before this screen
	USD2MatchSetupSubsystem* Setup = GetSetup();
	const FSD2MenuFlow::FChoice& Choice = Menus->GetFlow().Choice;
	if (Setup->Rumble.IsFor(Choice.Match))
	{
		Setup->Rumble.TakeBack(Setup->Entrants);
		Setup->Rumble.Reset();
	}
	const FSD2LineUp* Line = Choice.GetLine();
	if (Line && Line->NumPads() > 0)
	{
		Hold(Look->Pauses.Back, [this]() { BeginSelect(true); });
		return;
	}
	Hold(Look->Pauses.Back, [this]()
	{
		ReturnToMenus(Matchup->GetBackground());
		Menus->GetFlow().Back();
	});
}

void ASD2FrontEndGameMode::ListEntrants()
{
	const TArray<FSD2MatchEntrant>& Places = GetSetup()->Entrants;
	// the computer's places get the first pads that are free
	TArray<int32> Pads;
	Algo::Transform(Places, Pads, &FSD2MatchEntrant::PadSlot);
	SD2::HandOutPads(Pads);
	Entrants.Reset();
	for (int32 s = 0; s < Places.Num(); ++s)
	{
		const USD2WrestlerData* W = Places[s].Wrestler.LoadSynchronous();
		FSD2MuEntrant& E = Entrants.AddDefaulted_GetRef();
		E.CharId = W ? W->Number : -1;
		E.Name = W ? W->DisplayName : FString();
		E.Player = Pads[s];                                   // setup +3
		E.Control = Places[s].PadSlot < 0 ? 1 : 0;            // setup +0: 1 = COM (an empty place too)
		E.Role = Places[s].Role;                              // setup +1
		E.Team = Places[s].Team;                              // setup +2
	}
}

void ASD2FrontEndGameMode::BeginTournament()
{
	USD2MatchSetupSubsystem* Setup = GetSetup();
	const FSD2MenuFlow::FChoice& Choice = Menus->GetFlow().Choice;
	const FSD2LineUp* Line = Choice.GetLine();
	Setup->Entrants.SetNum(Line->Seats.Num());
	for (int32 s = 0; s < Line->Seats.Num(); ++s)
	{
		Setup->Entrants[s].PadSlot = Line->Seats[s].GetPad();
	}
	Setup->Tournament.Draw(*Choice.Match, Setup->Entrants, Rng, Setup->GetRankings());
	BeginBracket(true);
}

void ASD2FrontEndGameMode::BeginBracket(bool bNew)
{
	USD2MatchSetupSubsystem* Setup = GetSetup();
	if (!Setup || !Matchup || !Setup->Tournament.IsRunning())
	{
		BeginMenus(true);
		return;
	}
	FSD2Tournament& T = Setup->Tournament;
	FIntPoint News(-1, -1);
	if (T.bStarted && Setup->Outcome.Result != ESD2MatchResult::None)
	{
		Setup->CountForRankings();                               // (also when it was skipped)
		News = T.Book(Setup->Outcome.Winner, Setup->Outcome.Loser);
	}
	T.bStarted = false;
	Setup->Outcome = FSD2MatchOutcome();
	if (USD2SaveSubsystem* Saves = USD2SaveSubsystem::Get(this))
	{
		Saves->Autosave();                                       // (the rankings; the tournament itself is not in a saved game)
	}
	Stage = EStage::Matchup;
	ShowSelect(false);
	Matchup->BeginBracket(T, News, bNew);
	UE_LOG(LogTemp, Log, TEXT("SD2FE %s"), *T.Describe());
}

void ASD2FrontEndGameMode::OnBracketDone()
{
	const FSD2BracketScreen& B = Matchup->GetBracket();
	FSD2Tournament& T = GetSetup()->Tournament;
	UE_LOG(LogTemp, Log, TEXT("SD2FE %s"), *B.DebugState());
	switch (B.Result)
	{
	case FSD2BracketScreen::EResult::Match:
	case FSD2BracketScreen::EResult::Skip:
		BeginTournamentMatch(B.Result == FSD2BracketScreen::EResult::Skip);
		break;
	case FSD2BracketScreen::EResult::Back:
		// to the player list, as out of the character select
		T.Reset();
		ReturnToMenus(Matchup->GetBackground());
		Menus->GetFlow().Back();
		break;
	default:
	{
		// EXIT: to the drum of match types
		const USD2MatchTypeData* Type = T.Type;
		T.Reset();
		ReturnToMenus(Matchup->GetBackground());
		if (!Menus->GetFlow().GoToDrumOf(Type))
		{
			BeginMenus(true);
		}
		break;
	}
	}
}

void ASD2FrontEndGameMode::BeginTournamentMatch(bool bSkip)
{
	USD2MatchSetupSubsystem* Setup = GetSetup();
	FSD2Tournament& T = Setup->Tournament;
	T.bStarted = true;
	T.bSkipped = bSkip;
	Setup->Entrants = T.MakeEntrants();
	Setup->Outcome = FSD2MatchOutcome();
	RuleSetup = T.MakeRules();
	ListEntrants();
	TitleOffer = -1;
	ForcedTitles = 0;
	if (!bSkip)
	{
		Matchup->BeginVs(Entrants, 0, RuleSetup, true);
		return;
	}
	// FUN_800BB84C: it is over before it is shown
	FSD2SkippedMatch Match;
	Match.Rules = &T.GetData()->Skipped;
	Match.Rng = &Rng;
	Match.Winner = T.DecideByPoints(Setup->GetRankings(), Rng);
	Setup->Rules = RuleSetup;
	Setup->Outcome.Result = ESD2MatchResult::Pinfall;
	Setup->Outcome.Winner = Match.Winner;
	Setup->Outcome.Loser = 1 - Match.Winner;
	Matchup->BeginSkipped(Entrants, Match, RuleSetup);
}

void ASD2FrontEndGameMode::DebugStep(int32 Frames, int32 Pad)
{
	const USD2PadSubsystem* Players = USD2PadSubsystem::Get(this);
	uint16 Held[SD2::NumPads] = { uint16(Pad) };
	for (int32 i = 1; Players && i < SD2::NumPads; ++i)
	{
		Held[i] = Players->GetHeld(i);
	}
	for (int32 i = 0; i < Frames && Select && !bLeaving; ++i)
	{
		if (!MenuFrame(Held))
		{
			break;
		}
	}
}

void ASD2FrontEndGameMode::DebugAllAvailable(bool bAll)
{
	if (Select)
	{
		Select->DebugAllAvailable(bAll);
	}
	if (Menus)
	{
		Menus->DebugAllAvailable(bAll);
	}
}

void ASD2FrontEndGameMode::DebugFreezeBackground(int32 Tint, int32 TopY)
{
	for (FSD2MenuBackground* Bg : { Select ? &Select->GetMutableModel().Bg : nullptr, Matchup ? &Matchup->GetBackground() : nullptr,
		Menus ? &Menus->GetBackground() : nullptr, Options ? &Options->GetBackground() : nullptr, Season ? &Season->GetBackground() : nullptr, Ppv ? &Ppv->GetBackground() : nullptr,
		Teams ? &Teams->GetBackground() : nullptr })
	{
		if (Bg)
		{
			Bg->FreezeTint = Tint;
			Bg->FreezeTop = TopY;
		}
	}
}

void ASD2FrontEndGameMode::StartMatch()
{
	USD2MatchSetupSubsystem* Setup = GetSetup();
	bool bReady = Setup && RuleSetup.Type && Entrants.Num() > 0;
	for (int32 s = 0; s < Entrants.Num(); ++s)
	{
		bReady &= Entrants[s].CharId < 0 || (Setup && Setup->Entrants.IsValidIndex(s) && Setup->Entrants[s].IsFilled());
	}
	if (!bReady)
	{
		UE_LOG(LogTemp, Error, TEXT("SD2FE cannot start the match: %s"), *Select->GetModel().DebugState());
		BeginSelect();
		return;
	}
	KeepTitles();
	Setup->bReturnToFrontEnd = true;
	Setup->Rules = RuleSetup;                                  // the match type and what was chosen on the VS screen
	Setup->ForgetLastMatch();
	Stage = EStage::Leaving;
	bLeaving = true;
	const TSoftObjectPtr<UWorld>& Level = USD2GameData::Get()->MatchLevel;
	UE_LOG(LogTemp, Log, TEXT("SD2FE start match %s: %s"), *Level.GetLongPackageName(), *RuleSetup.Describe());
	for (int32 s = 0; s < Setup->Entrants.Num(); ++s)
	{
		const FSD2MatchEntrant& E = Setup->Entrants[s];
		UE_LOG(LogTemp, Log, TEXT("SD2FE entrant %d: %s pad %d role %s team %d start %d max %d titles %d entry %d"), s,
			E.IsFilled() ? *E.Wrestler.GetAssetName() : TEXT("-"), E.PadSlot, *UEnum::GetValueAsString(E.Role), E.Team, E.StartStock, E.MaxStock,
			E.TitleFlags, E.EntryNumber);
	}
	FSD2SceneGate::Leave(*this, Level.ToString());
}
