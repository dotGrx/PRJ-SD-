// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/Data/SD2Unlocks.h"
#include "SD2/Match/SD2Rankings.h"
#include "SD2/Ppv/SD2PpvRules.h"
#include "SD2/Season/SD2SeasonState.h"
#include "SD2/Teams/SD2Teams.h"
#include "SD2SaveGames.generated.h"

/** A save game of the player who sits at the machine. USD2SaveSubsystem writes and reads them. */
UCLASS(Abstract)
class PRJSD_API USD2SaveGame : public ULocalPlayerSaveGame
{
	GENERATED_BODY()

public:

	/** it has been written, or that has failed */
	TFunction<void(bool)> OnWritten;

	virtual void HandlePostSave(bool bSuccess) override;
};

/** The best results in matches of one type, as the players have them (USD2MatchTypeData::Records: those of a new game). */
USTRUCT()
struct PRJSD_API FSD2RecordTable
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FSD2MatchRecord> Results;
};

/** What belongs to whoever plays, whatever game is loaded: the options and the best results. */
UCLASS()
class PRJSD_API USD2ProfileSave : public USD2SaveGame
{
	GENERATED_BODY()

public:

	/** another number for everything that is saved in another way from then on; HandlePostLoad puts older ones right */
	enum EVersion { First = 1, Latest = First };
	virtual int32 GetLatestDataVersion() const override { return Latest; }

	/** the options (FSD2GameOptions) that are not as the game's data has them, by their names. A switch is 0 or 1 */
	UPROPERTY()
	TMap<FName, int32> Options;

	UPROPERTY()
	TMap<TSoftObjectPtr<USD2MatchTypeData>, FSD2RecordTable> Records;
};

/** What a list of saved games says about one of them. */
USTRUCT()
struct PRJSD_API FSD2SaveSummary
{
	GENERATED_BODY()

	/** when it was saved, by the player's clock */
	UPROPERTY()
	FDateTime Time;

	/** a season has begun: where it stands, and whom the players play with (their numbers) */
	UPROPERTY()
	bool bSeason = false;

	UPROPERTY()
	int32 Year = 0;

	UPROPERTY()
	int32 Month = 0;

	UPROPERTY()
	int32 Week = 0;

	UPROPERTY()
	TArray<int32> Players;
};

/**
 *  A saved game: who holds the titles and who comes after them, the stables and the managers, the season with the card of the show that is on,
 *  and the stories that have been told. The options are not in it (USD2ProfileSave).
 */
UCLASS()
class PRJSD_API USD2GameSave : public USD2SaveGame
{
	GENERATED_BODY()

public:

	enum EVersion { First = 1, Latest = First };
	virtual int32 GetLatestDataVersion() const override { return Latest; }
	virtual void HandlePreSave() override;

	UPROPERTY()
	FSD2SaveSummary Summary;

	UPROPERTY()
	FSD2SeasonState State;

	/** a show is on: its card, with the matches that are over and the next one. bShowIsNew: it has not been looked at yet */
	UPROPERTY()
	bool bShowIsOn = false;

	UPROPERTY()
	bool bShowIsNew = false;

	UPROPERTY()
	FSD2SeasonCard Card;

	/** ...and the last scene of it */
	UPROPERTY()
	FSD2SeasonScene Scene;

	UPROPERTY()
	FSD2Rankings Rankings;

	/** CREATE A STABLE, CREATE A MANAGER */
	UPROPERTY()
	FSD2Teams Teams;

	UPROPERTY()
	FSD2Unlocks Unlocks;

	/** CREATE A P.P.V.: the best P.P.V.s and the best matches */
	UPROPERTY()
	FSD2PpvRecords PpvRecords;

	/** the word of the season's menu that was chosen last */
	UPROPERTY()
	int32 MenuCursor = 0;
};
