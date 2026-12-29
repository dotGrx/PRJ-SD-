// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Audio/SD2Sounds.h"
#include "SD2/Data/SD2CrowdData.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2SoundData.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

/** -LogCmds="LogSD2Sound Verbose" tells every sound, VeryVerbose the crowd's loudness too (RE/tools/sound_replay.py plays all that as the PS1) */
DEFINE_LOG_CATEGORY_STATIC(LogSD2Sound, Log, All);

void USD2SoundSubsystem::Load()
{
	if (Loaded.Num() == 0)
	{
		for (const FSD2SoundEntry& E : USD2SoundBank::Get().Match)
		{
			Loaded.Add(E.Number, E.Sound.LoadSynchronous());
		}
		const USD2CrowdData* Data = USD2GameData::GetCrowd();
		CrowdSlots = Data ? Data->Noises.Num() : 0;
	}
}

double USD2SoundSubsystem::Now() const
{
	return GetWorld()->GetRealTimeSeconds();                      // (it goes on while the match is paused: the menu is heard)
}

bool USD2SoundSubsystem::IsHeld(const FSD2HeardSound& S) const
{
	return S.Component && S.Component->IsPlaying() && Now() < S.HeldUntil;
}

bool USD2SoundSubsystem::IsHeld(int32 Slot) const
{
	return Heard.ContainsByPredicate([this, Slot](const FSD2HeardSound& S) { return S.Slot == Slot && IsHeld(S); });
}

void USD2SoundSubsystem::SetVolume(int32 Slot, int32 Volume)
{
	const float Loudness = USD2SoundBank::Get().LoudnessOf(Volume);
	for (const FSD2HeardSound& S : Heard)
	{
		if (S.Slot == Slot && S.Component && S.Component->IsPlaying())
		{
			S.Component->SetVolumeMultiplier(Loudness);
		}
	}
}

void USD2SoundSubsystem::Start(int32 Slot, int32 Number, int32 Volume)
{
	const USD2SoundBank& Bank = USD2SoundBank::Get();
	const FSD2SoundEntry* Entry = Bank.FindMatchSound(Number);
	const TObjectPtr<USoundBase>* Sound = Loaded.Find(Number);
	if (!Entry || !Sound || !*Sound)
	{
		return;
	}
	for (FSD2HeardSound& S : Heard)
	{
		if (S.Slot == Slot && IsHeld(S))                          // FUN_8007558C: its key is let go
		{
			S.Component->FadeOut(S.DiesAwayIn, 0.0f, EAudioFaderCurve::Linear);
			S.HeldUntil = 0.0;
		}
	}
	SetVolume(Slot, Volume);                                      // FUN_80075AFC
	FSD2HeardSound* S = Heard.FindByPredicate([](const FSD2HeardSound& H) { return H.Component && !H.Component->IsPlaying(); });
	if (!S)
	{
		S = &Heard.AddDefaulted_GetRef();
		S->Component = UGameplayStatics::CreateSound2D(this, *Sound, 1.0f, 1.0f, 0.0f, nullptr, false, false);
	}
	S->Slot = Slot;
	S->HeldUntil = Now() + Entry->Held;
	S->DiesAwayIn = Entry->DiesAwayIn;
	if (S->Component)
	{
		S->Component->SetSound(*Sound);
		S->Component->SetVolumeMultiplier(Bank.LoudnessOf(Volume));
		S->Component->Play();
	}
}

void USD2SoundSubsystem::Play(int32 Number, int32 Volume)
{
	Load();
	const USD2SoundBank& Bank = USD2SoundBank::Get();
	const FSD2SoundEntry* Entry = Bank.FindMatchSound(Number);
	if (!Entry)
	{
		return;
	}
	Turn = (Turn + 1) % FMath::Max(1, Bank.Voices);
	const int32 Scaled = Entry->bCrowd ? Volume * CrowdVolume / 128 : Volume;
	Start(CrowdSlots + Turn, Number, Scaled);
	UE_LOG(LogSD2Sound, Verbose, TEXT("0x%02X at %d"), Number, Scaled);
}

void USD2SoundSubsystem::PlayIn(const UObject* Who, int32 Number, int32 Volume)
{
	const UWorld* World = Who ? Who->GetWorld() : nullptr;
	if (USD2SoundSubsystem* Sounds = World ? World->GetSubsystem<USD2SoundSubsystem>() : nullptr)
	{
		Sounds->Play(Number, Volume);
	}
}

void USD2SoundSubsystem::StartCrowd(TConstArrayView<int32> Volumes)
{
	Load();
	const USD2CrowdData* Data = USD2GameData::GetCrowd();
	for (int32 k = 0; Data && k < CrowdSlots; ++k)
	{
		const int32 Volume = Volumes.IsValidIndex(k) ? Volumes[k] : 0;
		Start(k, Data->Noises[k].Sound, Volume);
		UE_LOG(LogSD2Sound, Verbose, TEXT("noise %d: 0x%02X at %d"), k, Data->Noises[k].Sound, Volume);
	}
}

void USD2SoundSubsystem::SetCrowd(int32 Shouts, TConstArrayView<int32> Volumes)
{
	CrowdVolume = Shouts;
	for (int32 k = 0; k < CrowdSlots; ++k)
	{
		if (IsHeld(k))                                            // FUN_8002BB34 does nothing about one that is dying away
		{
			const int32 Volume = Volumes.IsValidIndex(k) ? Volumes[k] : 0;
			SetVolume(k, Volume);
			UE_LOG(LogSD2Sound, VeryVerbose, TEXT("noise %d at %d"), k, Volume);
		}
	}
}

void USD2SoundSubsystem::Hush()
{
	UE_LOG(LogSD2Sound, Verbose, TEXT("hush"));
	for (int32 Slot = 0; Slot < CrowdSlots + USD2SoundBank::Get().Voices; ++Slot)
	{
		if (IsHeld(Slot))
		{
			SetVolume(Slot, 0);
		}
	}
}

void USD2SoundSubsystem::Silence()
{
	UE_LOG(LogSD2Sound, Verbose, TEXT("silence"));
	for (FSD2HeardSound& S : Heard)
	{
		S.HeldUntil = 0.0;
		if (S.Component)
		{
			S.Component->Stop();
		}
	}
}

void USD2SoundSubsystem::SetPaused(bool bPause)
{
	if (bPause == (PausedSince >= 0.0))
	{
		return;
	}
	const double Rested = bPause ? 0.0 : Now() - PausedSince;
	PausedSince = bPause ? Now() : -1.0;
	for (FSD2HeardSound& S : Heard)
	{
		S.HeldUntil += Rested;
		if (S.Component)
		{
			S.Component->SetPaused(bPause);
		}
	}
}
