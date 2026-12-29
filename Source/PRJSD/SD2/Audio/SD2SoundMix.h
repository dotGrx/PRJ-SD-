// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "Sound/SoundEffectSubmix.h"
#include "Subsystems/WorldSubsystem.h"
#include "SD2SoundMix.generated.h"

class USoundClass;
class USoundControlBus;
class USoundControlBusMix;
struct FSD2GameOptions;

/** There is nothing to set about it. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MonoEffectSettings
{
	GENERATED_BODY()
};

/** Mono: both sides play the mean of what they would play in stereo. */
class PRJSD_API FSD2MonoEffect : public FSoundEffectSubmix
{
public:
	virtual void Init(const FSoundEffectSubmixInitData& InData) override {}
	virtual void OnPresetChanged() override {}
	virtual void OnProcessAudio(const FSoundEffectSubmixInputData& InData, FSoundEffectSubmixOutputData& OutData) override;
};

UCLASS()
class PRJSD_API USD2MonoEffectPreset : public USoundEffectSubmixPreset
{
	GENERATED_BODY()

public:

	EFFECT_PRESET_METHODS(SD2MonoEffect)

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mono", meta=(ShowOnlyInnerProperties))
	FSD2MonoEffectSettings Settings;
};

/** Sounds the players make louder or softer with one of their options. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SoundGroup
{
	GENERATED_BODY()

	/** They are the sounds of this class. It listens to the bus, and its volume is the loudest of the levels. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Group")
	TObjectPtr<USoundClass> Class;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Group")
	TObjectPtr<USoundControlBus> Bus;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Group", meta=(GetOptions="/Script/PRJSD.SD2SoundMixData.GetOptionNames"))
	FName Option;

	/** How loud they are for each value of the option: silent, min, normal, max. 1 = as in their files. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Group", meta=(ClampMin=0))
	TArray<float> Levels;

	float GetLoudest() const { return FMath::Max(0.0f, FMath::Max(Levels)); }
	/** what the bus lets through, 0..1 of the loudest */
	float GetLevel(const FSD2GameOptions& Options) const;
};

/** How loud the music and the effects are (DA_SD2_SoundMix), and what SOUND, BGM VOLUME and SE VOLUME do to them. */
UCLASS(BlueprintType)
class PRJSD_API USD2SoundMixData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Volume", meta=(TitleProperty="Option"))
	TArray<FSD2SoundGroup> Groups;

	/** The mix the players' levels are in. It is on as long as the game runs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Volume")
	TObjectPtr<USoundControlBusMix> Mix;

	/** Behind everything that is heard: it holds the peaks below what the output can play. SD2 plays its streamed music with MAX twice as loud as it is stored, and cuts them off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Volume")
	TObjectPtr<USoundEffectSubmixPreset> Limiter;

	/** Behind everything that is heard while SOUND is MONO. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mono")
	TObjectPtr<USoundEffectSubmixPreset> Mono;

	UFUNCTION()
	static TArray<FName> GetOptionNames();

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};

/** Everything that is heard follows the options, also while they are being changed. */
UCLASS()
class PRJSD_API USD2SoundMixSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Deinitialize() override;

	/** probes: how loud every group is now, and whether it is mono */
	UFUNCTION(BlueprintPure, Category="SD2|Debug")
	FString GetDebugState() const;

protected:

	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override { return Type == EWorldType::Game || Type == EWorldType::PIE; }

private:

	UPROPERTY(Transient)
	TObjectPtr<const USD2SoundMixData> Data;

	bool bMono = false;
	bool bLimits = false;
	FDelegateHandle Listening;

	void Apply();
	void SetMono(bool bOn);
	void SetLimiter(bool bOn);
	static void Put(const UObject* World, USoundEffectSubmixPreset* Effect, bool bOn);
};
