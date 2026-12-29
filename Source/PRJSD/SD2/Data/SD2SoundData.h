// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2SoundData.generated.h"

class USoundBase;

/** A sound of the match and how loud it is played. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SoundCue
{
	GENERATED_BODY()

	/** Its number in the sound bank (DA_SD2_Sounds), 0 = none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound", meta=(ClampMin=0))
	int32 Sound = 0;

	/** 127 = as loud as it is, half of that a quarter as loud (LoudnessPower of the bank). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound", meta=(ClampMin=0, ClampMax=127))
	int32 Volume = 100;

	FSD2SoundCue() = default;
	FSD2SoundCue(int32 InSound, int32 InVolume) : Sound(InSound), Volume(InVolume) {}
};

/** A sound under the number the motions and the game's data know it by. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SoundEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound", meta=(ClampMin=1))
	int32 Number = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	TSoftObjectPtr<USoundBase> Sound;

	/** A shout from the crowd: its loudness follows how excited the crowd is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	bool bCrowd = false;

	/** For so many seconds it is held: it can be silenced, and it is let go when its turn is needed for another one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound", meta=(ClampMin=0, Units="s"))
	float Held = 0.5f;

	/** Let go, it dies away in so many seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound", meta=(ClampMin=0, Units="s"))
	float DiesAwayIn = 1.0f;
};

/**
 *  The sounds of the match (DA_SD2_Sounds): the effects of SD2's bank VAB2, the music, and what the rules of the match are heard by. What a
 *  move, a hit, a thing or an arena sounds like is in their own data, the crowd's noise in DA_SD2_Crowd.
 */
UCLASS(BlueprintType)
class PRJSD_API USD2SoundBank : public USD2DataAsset
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sounds", meta=(TitleProperty="Number"))
	TArray<FSD2SoundEntry> Match;

	/** The music of the match in the order of the BGM option. Any number of tracks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sounds")
	TArray<TSoftObjectPtr<USoundBase>> MatchMusic;

	/** So many sounds have their turns one after another. With one more the oldest is let go: as loud as the new one it dies away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sounds", meta=(ClampMin=1, ClampMax=64))
	int32 Voices = 14;

	/** The volume at which a sound is as loud as it is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sounds", meta=(ClampMin=1, ClampMax=127))
	int32 LoudestVolume = 127;

	/** How fast it gets softer below that: 1 = half the volume is half as loud, 2 = a quarter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sounds", meta=(ClampMin=0.1, ClampMax=8))
	float LoudnessPower = 2.0f;

	/** The bell: a match begins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	FSD2SoundCue Bell;

	/** The referee counts: "one", "two" and so on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	TArray<FSD2SoundCue> Counts;

	/** His hand on the mat with every count of a pin. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	FSD2SoundCue PinSlap;

	/** The ropes save a man. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	FSD2SoundCue RopeBreak;

	/** A man kicks out of a pin. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	FSD2SoundCue KickOut;

	/** A man is shoved off the apron or the cage, or out of the air. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	FSD2SoundCue ShovedOff;

	/** How loud a motion plays its sounds, and how loud the shouts of the crowd among them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions", meta=(ClampMin=0, ClampMax=127))
	int32 MotionVolume = 100;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions", meta=(ClampMin=0, ClampMax=127))
	int32 MotionCrowdVolume = 90;

	/** How loud the motions of an entrance play all of them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions", meta=(ClampMin=0, ClampMax=127))
	int32 EntranceVolume = 127;

	/** The motions sound as they do in the ring. These are heard instead of others on any other floor, */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	TMap<int32, int32> OnTheFloor;

	/** and these on the roof of the cell. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	TMap<int32, int32> OnTheCell;

	/** the match sound with a number, null if there is none */
	const FSD2SoundEntry* FindMatchSound(int32 Number) const
	{
		return Match.FindByPredicate([Number](const FSD2SoundEntry& E) { return E.Number == Number; });
	}

	/** what a volume (0 to LoudestVolume) makes of a sound: 0 = silent, 1 = as loud as it is */
	float LoudnessOf(int32 Volume) const
	{
		return FMath::Pow(FMath::Clamp((float)Volume / LoudestVolume, 0.0f, 1.0f), LoudnessPower);
	}

	/** what a motion's sound is where the one who plays it is (FUN_8003AF0C; Location: 0 the ring, 10 the roof of the cell) */
	FSD2SoundCue OfMotion(int32 Number, int32 Location) const;

	/** the game's bank; without one everything is silent */
	static const USD2SoundBank& Get();

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
