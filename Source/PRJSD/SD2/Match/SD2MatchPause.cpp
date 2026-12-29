// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
//
// The match under its pause menu (FUN_800199CC, FUN_80015470; RE/pause_menu_findings.md): when the menu comes up, what holds still, how the match
// goes on or is left. The menu itself is FSD2PauseMenu, what it looks and sounds like DA_SD2_Pause.
//
// It comes up in the middle of a game frame: the pads have been read, nobody has had his turn. That frame goes on when the menu is closed, with
// the pads as the menu has read them last. Meanwhile the engine is paused, and only the menu, its sounds and the pads go on.

#include "SD2/Match/SD2MatchGameMode.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Audio/SD2Sounds.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2PauseData.h"
#include "SD2/HUD/SD2Hud.h"
#include "SD2/Match/SD2MatchSetup.h"
#include "SD2/Save/SD2SaveSubsystem.h"
#include "SD2/Wrestler/SD2Wrestler.h"
#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

bool ASD2MatchGameMode::OpenPauseMenu()
{
	const USD2PauseData* Look = USD2GameData::GetPause();
	const int32 Pad = Look && Ending.IsMatchOn() && FramesHere >= Look->NotInTheFirst ? FSD2PauseMenu::WhoPauses(FightersBySlot(), Pads) : INDEX_NONE;
	if (Pad < 0)
	{
		return false;
	}
	PauseMenu.Open(*Look, Pad, AiShared.Rng);
	if (const USD2PadSubsystem* Players = USD2PadSubsystem::Get(this))
	{
		Players->StopShaking();
	}
	SetMusicVolume(0.0f);                                        // (the stream runs on)
	if (USD2SoundSubsystem* Sounds = GetSounds())
	{
		Sounds->Silence();
	}
	if (Hud)
	{
		Hud->HoldStill(true);
	}
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PauseWidget && PC)
	{
		PauseWidget = CreateWidget<USD2PauseWidget>(PC, USD2PauseWidget::StaticClass());
	}
	if (PauseWidget)
	{
		PauseWidget->Match = this;
		PauseWidget->AddToViewport(11);
	}
	UGameplayStatics::SetGamePaused(this, true);
	UE_LOG(LogTemp, Display, TEXT("SD2: paused by pad %d, clock %d"), Pad + 1, Referee.Clock);
	return true;
}

void ASD2MatchGameMode::TickPauseMenu(float DeltaSeconds)
{
	const USD2PauseData* Look = USD2GameData::GetPause();
	if (Ending.IsEverythingOver() || !Look)
	{
		TickLeaving(DeltaSeconds);                               // (the picture as it is, with the menu on it, goes black)
		return;
	}
	const float Step = 1.0f / TickRate;
	Accumulator += FMath::Min(DeltaSeconds, MaxFrameSeconds);
	for (int32 Steps = 0; Accumulator >= Step && Steps < MaxStepsPerFrame; ++Steps)
	{
		Accumulator -= Step;
		PollPads();
		const FSD2PauseMenu::EResult Now = PauseMenu.Step(*Look, FightersBySlot(), Pads, [this](const FSD2SoundCue& Cue) { PlayMatchSound(Cue.Sound, Cue.Volume); });
		USD2SaveSubsystem* Saves = USD2SaveSubsystem::Get(this);
		if (Saves && Now != FSD2PauseMenu::EResult::Stays)
		{
			Saves->SaveOptions();
		}
		switch (Now)
		{
		case FSD2PauseMenu::EResult::TheMatchGoesOn:
			ClosePauseMenu();
			if (!SD2::HasOriginalFaults())
			{
				Pads.Settle();                                   // (in SD2 the button that closes the menu is also one for the match)
			}
			Accumulator += Step;                                 // (the rest of the interrupted frame belongs to this one)
			return;
		case FSD2PauseMenu::EResult::TheMatchIsLeft:
			UE_LOG(LogTemp, Display, TEXT("SD2: the match is left from the pause menu, clock %d"), Referee.Clock);
			if (USD2MatchSetupSubsystem* Chosen = GetGameInstance() ? GetGameInstance()->GetSubsystem<USD2MatchSetupSubsystem>() : nullptr)
			{
				Chosen->bReturnToFrontEnd = true;                // (to the MAIN MENU, also out of a match that was not chosen there)
			}
			LeaveMatch();
			return;
		default:
			break;
		}
	}
	Accumulator = FMath::Fmod(Accumulator, Step);
}

void ASD2MatchGameMode::ClosePauseMenu()
{
	PauseMenu.Close();
	if (PauseWidget)
	{
		PauseWidget->RemoveFromParent();
	}
	if (Hud)
	{
		Hud->HoldStill(false);
	}
	SetMusicVolume(MusicVolume);
	if (USD2SoundSubsystem* Sounds = GetSounds())
	{
		Sounds->StartCrowd(Crowd.Volumes);
	}
	TakeOptions();
	// the engine is still paused until this tick is over, nothing in the level moves in it: so the frame goes on with the next one
	bFrameGoesOn = true;
	UGameplayStatics::SetGamePaused(this, false);
	UE_LOG(LogTemp, Display, TEXT("SD2: the match goes on, clock %d"), Referee.Clock);
}

float ASD2MatchGameMode::GetPauseAlpha() const
{
	return FMath::Clamp(Accumulator * TickRate, 0.0f, 1.0f);
}

void ASD2MatchGameMode::TakeOptions()
{
	for (ASD2Wrestler* W : SpawnedWrestlers)
	{
		if (IsValid(W))
		{
			W->Fighter.bCameraAngles = USD2GameData::GetOptions().bCameraAngles;
		}
	}
}

void ASD2MatchGameMode::SetMusicVolume(float Volume)
{
	for (UAudioComponent* C : { GameMusic.Get(), VictoryMusic.Get(), EntrantMusic.Get() })
	{
		if (C)
		{
			C->SetVolumeMultiplier(Volume);
		}
	}
}
