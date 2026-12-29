// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2/Data/SD2SoundData.h"
#include "SD2CrowdData.generated.h"

class UNiagaraSystem;

/** How the cameras in the crowd flash */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2FlashStrength
{
	GENERATED_BODY()

	/** For how many frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flashes", meta=(ClampMin=0))
	int32 Frames = 30;

	/** One frame in so many lights up the wrestlers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flashes", meta=(ClampMin=1))
	int32 LightOneIn = 8;

	/** Pairs of stars that are seen at a time. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flashes", meta=(ClampMin=0))
	int32 Stars = 1;

	/** The same while it dies away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flashes", meta=(ClampMin=1))
	int32 LastLightOneIn = 10;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flashes", meta=(ClampMin=0))
	int32 LastStars = 1;
};

/** A part of the crowd that moves together */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CrowdGroup
{
	GENERATED_BODY()

	/** Frames it is ahead. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crowd")
	int32 Ahead = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crowd", meta=(ClampMin=1))
	int32 FramesPerPose = 6;
};

/** A mood of the crowd. During a match it only gets into a wilder one */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CrowdMood
{
	GENERATED_BODY()

	/** How loud everything is that the crowd does. 128 = as loud as its sounds are. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crowd", meta=(ClampMin=0, ClampMax=128))
	int32 Volume = 80;

	/** When nothing happens, its excitement dies down to this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crowd", meta=(ClampMin=0))
	int32 CalmsDownTo = 12;

	/** The next mood begins above this excitement. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crowd", meta=(ClampMin=0))
	int32 NextAbove = 120;
};

/** One of the noises the crowd sets in with: the murmur, and the cheering that rises over it */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CrowdNoise
{
	GENERATED_BODY()

	/** Its number in the sound bank (DA_SD2_Sounds). It is heard once; its loudness below also makes that of the swells and shouts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise", meta=(ClampMin=0))
	int32 Sound = 0;

	/** How loud it is when nothing happens. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise", meta=(ClampMin=0, ClampMax=100))
	int32 Volume = 72;

	/** So much excitement makes it louder by one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise", meta=(ClampMin=1))
	int32 LouderPer = 12;

	/** It is stirred up half as much again as the others. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise")
	bool bStirsMore = false;

	/** How fast its excitement dies down, a frame, */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise", meta=(ClampMin=0))
	int32 CalmsBy = 2;

	/** and how far it goes at most. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise", meta=(ClampMin=0))
	int32 Most = 768;

	/** It goes up and down by itself: 1 = by up to 14, 4 = by up to 3. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise", meta=(ClampMin=1))
	int32 WavesDividedBy = 1;

	/** How far it is ahead of the others with that (4096 = a whole wave). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise")
	int32 WavesAhead = 0;
};

/** The crowd (DA_SD2_Crowd): how it moves, how its cameras flash and how loud it gets */
UCLASS(BlueprintType)
class PRJSD_API USD2CrowdData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	/** The poses one after the other, over and over. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crowd")
	TArray<int32> Poses;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crowd")
	TArray<FSD2CrowdGroup> Groups;

	/** The stars of the flashing cameras. User.Rate = pairs a second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flashes")
	TSoftObjectPtr<UNiagaraSystem> Stars;

	/** The four strengths a motion can ask for (its events 64 to 67). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flashes")
	TArray<FSD2FlashStrength> Flashes;

	/** For how many frames they die away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flashes")
	int32 LastFrames = 30;

	/** What it sets in with. The excitement of the first one is that of the crowd, and as loud as that one are its swells and shouts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise")
	TArray<FSD2CrowdNoise> Noises;

	/** The four waves the noises go up and down with, how far each goes in a frame (4096 = once round); the first one is half as high. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise")
	TArray<int32> Waves = { 2, 4, 15, 49 };

	/** Whatever stirs it up works on for a while: in each frame this part of what is left of it makes the crowd more excited (16 = a
	 *  sixteenth), */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise", meta=(ClampMin=1))
	int32 StirsUpBy = 16;

	/** and so much of it is over after each, down to here; from then on it ends by one a frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise", meta=(ClampMin=1))
	int32 StirFades = 8;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise", meta=(ClampMin=0))
	int32 StirEndsSlowlyFrom = 32;

	/** How excited it is when it comes in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise", meta=(ClampMin=0))
	int32 ExcitedAtFirst = 30;

	/** From the calmest to the wildest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise")
	TArray<FSD2CrowdMood> Moods;

	/** How much it is stirred up when somebody strikes, */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise", meta=(ClampMin=0, ClampMax=255))
	int32 ByAStrike = 0x98;

	/** when somebody gets out of a hold, */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise", meta=(ClampMin=0, ClampMax=255))
	int32 ByAReversal = 0xA8;

	/** and when somebody is hit or falls. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise", meta=(ClampMin=0, ClampMax=255))
	int32 ByAFall = 0xA0;

	/** The motions of getting out of a hold. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise")
	TArray<int32> Reversals;

	/** The game frame of the match in which it sets in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise", meta=(ClampMin=0))
	int32 SetsInAt = 20;

	/** A swell of the noise now and then, and how loud it is in percent of the first noise. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise")
	FSD2SoundCue Swell;

	/** Game frames from one swell to the next, and how much excitement makes it come a frame sooner. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise", meta=(ClampMin=1))
	int32 SwellsEvery = 120;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise", meta=(ClampMin=1))
	int32 SwellsSoonerPer = 24;

	/** The same for its shouts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise")
	FSD2SoundCue Shout;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise", meta=(ClampMin=1))
	int32 ShoutsEvery = 150;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise", meta=(ClampMin=1))
	int32 ShoutsSoonerPer = 12;

	/** the pose of a group at a frame */
	int32 PoseOf(int32 Group, int32 Frame) const
	{
		return Groups.IsValidIndex(Group) && Poses.Num() ? Poses[(Frame + Groups[Group].Ahead) / Groups[Group].FramesPerPose % Poses.Num()] : 0;
	}

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
