// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SD2Sounds.generated.h"

class UAudioComponent;
class USoundBase;

/** A sound that is heard, on which of the slots, and until when it is held (FSD2SoundEntry::Held) */
USTRUCT()
struct FSD2HeardSound
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Component;

	int32 Slot = INDEX_NONE;
	double HeldUntil = 0.0;
	float DiesAwayIn = 0.0f;
};

/**
 *  Everything that is heard of a match but its music. Whoever makes a sound only says its number in the sound bank (DA_SD2_Sounds) and its
 *  volume. As on the PS1 (FUN_8002B9A0) there is a fixed number of slots, the first ones for what the crowd (DA_SD2_Crowd) sets in with, the
 *  others in turn. A slot has one volume: the next sound on it lets go what is still held there and gives its own volume to all that is
 *  still to be heard of it, so a shout from the crowd rises once more and dies away. The crowd's shouts are as loud as it is excited.
 */
UCLASS()
class PRJSD_API USD2SoundSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** loads the bank: nothing has to be loaded any more when it is to be heard */
	void Load();

	/** a sound of the bank at a volume (USD2SoundBank::LoudnessOf) */
	UFUNCTION(BlueprintCallable, Category="SD2")
	void Play(int32 Number, int32 Volume = 100);

	/** the same in the world somebody is in; in one that is not played (the editor's, a test's) nothing is heard */
	static void PlayIn(const UObject* Who, int32 Number, int32 Volume = 100);

	/** the crowd sets in, each of its noises at this volume */
	void StartCrowd(TConstArrayView<int32> Volumes);
	/** how loud its shouts are (128 = as loud as they are), and the volume of each of its noises as long as it is held (one that is not given
	 *  is silent) */
	void SetCrowd(int32 Shouts, TConstArrayView<int32> Volumes);
	/** the slots on which something is held fall silent (FUN_800171BC, FUN_80017A40: the match ends, or goes on somewhere else) */
	void Hush();
	/** nothing is heard any more, not even what is dying away (FUN_80075E4C: the pause menu opens) */
	void Silence();

	/** everything holds still while the window is not looked at */
	void SetPaused(bool bPause);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override { return Type == EWorldType::Game || Type == EWorldType::PIE; }

private:
	/** the sounds of the bank, loaded */
	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<USoundBase>> Loaded;
	/** all there have ever been at a time; one that has ended is taken again */
	UPROPERTY(Transient)
	TArray<FSD2HeardSound> Heard;
	/** whose turn it is, behind the slots of the crowd */
	int32 Turn = 0;
	int32 CrowdSlots = 0;
	int32 CrowdVolume = 128;
	double PausedSince = -1.0;

	double Now() const;
	bool IsHeld(const FSD2HeardSound& S) const;
	bool IsHeld(int32 Slot) const;
	void Start(int32 Slot, int32 Number, int32 Volume);
	/** of everything that is still to be heard of a slot */
	void SetVolume(int32 Slot, int32 Volume);
};
