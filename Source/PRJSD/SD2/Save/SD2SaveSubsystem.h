// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SD2SaveSubsystem.generated.h"

class ULocalPlayer;
class USaveGame;
class USD2GameSave;
class USD2MatchTypeData;
class USD2ProfileSave;
class USD2SaveGame;
class USD2SavingSign;
struct FSD2MatchRecord;

/** One of the places for saved games. */
USTRUCT()
struct FSD2SaveSlot
{
	GENERATED_BODY()

	/** none: it is empty, or what is there can't be read */
	UPROPERTY(Transient)
	TObjectPtr<USD2GameSave> Game;

	bool bDamaged = false;

	bool IsEmpty() const { return !Game && !bDamaged; }
};

/**
 *  Everything the game saves, with Unreal's own save games for local players (ULocalPlayerSaveGame):
 *    - the profile: the options and the best results. It is written whenever one of them has changed.
 *    - the games: the season, the titles, the rankings. One is written by itself after every match and between the shows (place 0), and the
 *      players have some more places for themselves (FSD2SavesPage). How many there are is data: FSD2SavingData in DA_SD2_Game.
 *  All of it is read when the first player is there, before the first picture. From then on it is written in the background, with a small sign in the
 *  corner of the screen. A run that nobody plays keeps everything in the memory and leaves the player's files alone.
 */
UCLASS()
class PRJSD_API USD2SaveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	static USD2SaveSubsystem* Get(const UObject* From);

	/** false: nobody plays (tests, probes, the import) */
	static bool WritesFiles();

	// ------------------------------------------------------------------------------------------------ the profile

	/** the options as they are now, if they have changed */
	void SaveOptions();
	/** the players' best results in matches of this type; null: there are none yet */
	const TArray<FSD2MatchRecord>* FindRecords(const USD2MatchTypeData& Type) const;
	void SaveRecords(const USD2MatchTypeData& Type, const TArray<FSD2MatchRecord>& Results);

	// ------------------------------------------------------------------------------------------------ the games

	/** the place of the game that is saved by itself */
	static constexpr int32 AutosaveSlot = 0;
	/** with that one */
	int32 NumSlots() const { return Slots.Num(); }
	const FSD2SaveSlot& GetSlot(int32 Slot) const { return Slots[Slot]; }

	/** saves the game by itself, if there is something new in it. Not in the middle of a scene or a match */
	void Autosave();
	/** in the background; Done hears whether it has worked */
	void Save(int32 Slot, TFunction<void(bool)> Done);
	/** the game goes on from there; false: there is nothing to go on from */
	bool Load(int32 Slot);
	bool Delete(int32 Slot);

	/** another number whenever something has changed in one of the places */
	int32 GetRevision() const { return Revision; }

	/** something is being written */
	bool IsWriting() const { return Writing.Num() > 0; }
	/** the last thing that was written is not on the disk */
	bool HasFailed() const { return bFailed; }

	/** tests, probes: "AUTOSAVE|1 YEAR ...|1" */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	FString GetDebugState() const;

private:

	/** the first one, whose files these are; none in the tests */
	UPROPERTY(Transient)
	TObjectPtr<const ULocalPlayer> Player;

	UPROPERTY(Transient)
	TObjectPtr<USD2ProfileSave> Profile;

	UPROPERTY(Transient)
	TArray<FSD2SaveSlot> Slots;

	/** what is on its way to the disk */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USD2SaveGame>> Writing;

	UPROPERTY(Transient)
	TObjectPtr<USD2SavingSign> Sign;

	/** what the game was made of when it was saved by itself or loaded: nothing is written when that is all there is */
	TArray<uint8> Known;
	void KnowWhatIs();
	bool bFailed = false;
	int32 Revision = 0;

	void OnPlayerAdded(ULocalPlayer* New);
	void ReadAll();
	FString NameOf(int32 Slot) const;
	void Take(int32 Slot, USaveGame* Loaded, bool bThere);
	void Put(int32 Slot, USD2GameSave* Game, bool bDamaged = false);
	/** the game as it stands; null: this is no moment for that */
	USD2GameSave* MakeGame() const;

	/** the game goes on from this one; null: a new one */
	void TakeGame(const USD2GameSave* Game);
	static TArray<uint8> BytesOf(USD2GameSave& Game);
	void Write(USD2SaveGame& Save, const FString& Name, TFunction<void(bool)> Done);
	void WriteProfile();
	void ShowSign();
};
