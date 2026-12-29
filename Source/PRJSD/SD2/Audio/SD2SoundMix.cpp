// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Audio/SD2SoundMix.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Data/SD2GameData.h"
#include "AudioMixerBlueprintLibrary.h"
#include "AudioModulationStatics.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Sound/SoundClass.h"
#include "SoundControlBus.h"
#include "SoundControlBusMix.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

void FSD2MonoEffect::OnProcessAudio(const FSoundEffectSubmixInputData& InData, FSoundEffectSubmixOutputData& OutData)
{
	// SD2's streamed music does just this; its voices get the louder of their two sides on both (FUN_800c312c -> SsSetMono), which for a
	// whole song comes to the same (RE/options_findings.md 8)
	const float* In = InData.AudioBuffer->GetData();
	float* Out = OutData.AudioBuffer->GetData();
	FMemory::Memcpy(Out, In, sizeof(float) * InData.NumFrames * InData.NumChannels);
	for (int32 i = 0; InData.NumChannels >= 2 && i < InData.NumFrames; ++i, Out += InData.NumChannels)
	{
		Out[0] = Out[1] = 0.5f * (Out[0] + Out[1]);
	}
}

float FSD2SoundGroup::GetLevel(const FSD2GameOptions& Options) const
{
	const int32 Setting = Options.GetNumber(Option);
	const float Loudest = GetLoudest();
	return Levels.IsValidIndex(Setting) && Loudest > 0.0f ? Levels[Setting] / Loudest : 1.0f;
}

TArray<FName> USD2SoundMixData::GetOptionNames()
{
	return FSD2GameOptions::GetNames();
}

#if WITH_EDITOR
EDataValidationResult USD2SoundMixData::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	auto Fail = [&](const FString& Why)
	{
		Context.AddError(FText::FromString(FString::Printf(TEXT("%s: %s"), *GetName(), *Why)));
		Result = EDataValidationResult::Invalid;
	};
	if (!Mix || !Mono || !Limiter || Groups.IsEmpty())
	{
		Fail(TEXT("it has no mix, no mono effect, no limiter or no groups"));
	}
	for (const FSD2SoundGroup& G : Groups)
	{
		if (!G.Class || !G.Bus || !FSD2GameOptions::GetNames().Contains(G.Option))
		{
			Fail(FString::Printf(TEXT("the group %s has no class, no bus or no option"), *GetNameSafe(G.Class)));
			continue;
		}
		if (!G.Class->Properties.ModulationSettings.VolumeModulationDestination.Modulators.Contains(G.Bus))
		{
			Fail(FString::Printf(TEXT("the sound class %s doesn't listen to %s"), *G.Class->GetName(), *G.Bus->GetName()));
		}
		if (!FMath::IsNearlyEqual(G.Class->Properties.Volume, G.GetLoudest(), 0.001f))
		{
			Fail(FString::Printf(TEXT("the sound class %s has the volume %.3f, the loudest level is %.3f"), *G.Class->GetName(), G.Class->Properties.Volume,
				G.GetLoudest()));
		}
	}
	return Result;
}
#endif

// ---------------------------------------------------------------------------------------------- the options at work

void USD2SoundMixSubsystem::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	Data = USD2GameData::GetSoundMix();
	if (!Data)
	{
		return;
	}
	UAudioModulationStatics::ActivateBusMix(&World, Data->Mix);
	SetLimiter(!SD2::HasOriginalFaults());
	if (USD2DataSubsystem* Options = GEngine ? GEngine->GetEngineSubsystem<USD2DataSubsystem>() : nullptr)
	{
		Listening = Options->OnOptionsChanged.AddUObject(this, &USD2SoundMixSubsystem::Apply);
	}
	Apply();
}

void USD2SoundMixSubsystem::Deinitialize()
{
	if (USD2DataSubsystem* Options = GEngine ? GEngine->GetEngineSubsystem<USD2DataSubsystem>() : nullptr)
	{
		Options->OnOptionsChanged.Remove(Listening);
	}
	if (Data)
	{
		// (Play in the editor shares the editor's audio device: nothing of the game stays in it)
		SetMono(false);
		SetLimiter(false);
		UAudioModulationStatics::DeactivateBusMix(GetWorld(), Data->Mix);
	}
	Super::Deinitialize();
}

void USD2SoundMixSubsystem::Apply()
{
	const FSD2GameOptions& Options = USD2GameData::GetOptions();
	TArray<FSoundControlBusMixStage> Stages;
	for (const FSD2SoundGroup& G : Data->Groups)
	{
		FSoundControlBusMixStage& Stage = Stages.Emplace_GetRef(G.Bus.Get(), G.GetLevel(Options));
		Stage.Value.AttackTime = Stage.Value.ReleaseTime = 0.0f;
	}
	UAudioModulationStatics::UpdateMix(GetWorld(), Data->Mix, Stages, 0.0f);
	SetMono(Options.bMono);
}

void USD2SoundMixSubsystem::SetMono(bool bOn)
{
	if (bMono != bOn && Data->Mono)
	{
		bMono = bOn;
		Put(this, Data->Mono, bOn);
		if (bOn && bLimits)
		{
			SetLimiter(false);                                   // the limiter stays the last one
			SetLimiter(true);
		}
	}
}

void USD2SoundMixSubsystem::SetLimiter(bool bOn)
{
	if (bLimits != bOn && Data->Limiter)
	{
		bLimits = bOn;
		Put(this, Data->Limiter, bOn);
	}
}

void USD2SoundMixSubsystem::Put(const UObject* World, USoundEffectSubmixPreset* Effect, bool bOn)
{
	if (bOn)
	{
		UAudioMixerBlueprintLibrary::AddMasterSubmixEffect(World, Effect);
	}
	else
	{
		UAudioMixerBlueprintLibrary::RemoveMasterSubmixEffect(World, Effect);
	}
}

FString USD2SoundMixSubsystem::GetDebugState() const
{
	FString S = FString(bMono ? TEXT("mono") : TEXT("stereo")) + (bLimits ? TEXT(", limited") : TEXT(""));
	for (const FSD2SoundGroup& G : Data ? Data->Groups : TArray<FSD2SoundGroup>())
	{
		S += FString::Printf(TEXT(" %s %.4f/%.4f"), *GetNameSafe(G.Class), G.GetLevel(USD2GameData::GetOptions()) * G.GetLoudest(),
			UAudioModulationStatics::GetModulatorValue(GetWorld(), G.Bus) * G.GetLoudest());
	}
	return S;
}
