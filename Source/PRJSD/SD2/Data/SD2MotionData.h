// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2MotionData.generated.h"

/**
 *  One motion pack in SD2's own format (M.PAC MOT/nn, DENT.PAC ENT/01nn). It is decoded while it plays, exactly like the
 *  game does, because the match reads much more than poses from it: the moments of impact, throws, sounds, cameras, rope
 *  bends and what happens next are all records in the motion's track.
 */
UCLASS(BlueprintType)
class PRJSD_API USD2MotionPack : public USD2DataAsset
{
	GENERATED_BODY()

public:

	/** Where the pack comes from. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Motions")
	FString Source;

	/** Motions in the pack (a paired move is one motion with a track for each man). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Motions")
	int32 NumMotions = 0;

	/** Tracks in the pack: motion x variation x track. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Motions")
	int32 NumTracks = 0;

	/** the pack as it is on the disc: u32 count, count x { u32 key, u32 frames << 20 | offset }, the tracks */
	UPROPERTY()
	TArray<uint8> Bytes;

	/** sets the bytes and what is shown about them; false if they are not a motion pack */
	bool SetBytes(TArray<uint8>&& InBytes, const FString& InSource);
};

/**
 *  The motion banks (DA_SD2_Motions): which packs a match and an entrance use, in search order: a motion that is in two
 *  packs comes from the first. A new motion is a pack added to a list here.
 */
UCLASS(BlueprintType)
class PRJSD_API USD2MotionBanks : public USD2DataAsset
{
	GENERATED_BODY()

public:

	/** The packs of a match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	TArray<TObjectPtr<USD2MotionPack>> Match;

	/** The packs of the entrances. SD2 never has both loaded: some entrance motions have the number of a match motion. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	TArray<TObjectPtr<USD2MotionPack>> Entrance;
};
