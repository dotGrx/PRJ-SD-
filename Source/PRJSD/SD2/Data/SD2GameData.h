// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2/Data/SD2MenuLook.h"
#include "SD2/Data/SD2Unlocks.h"
#include "Subsystems/EngineSubsystem.h"
#include "SD2GameData.generated.h"

class USD2AiData;
class USD2ArenaCatalog;
class USD2CombatTuning;
class USD2CameraRules;
class USD2CrowdData;
class USD2EntranceLibrary;
class USD2FrontEndData;
class USD2HudData;
class USD2InputData;
class USD2ItemLibrary;
class USD2MatchEndData;
class USD2MatchMenu;
class USD2MatchTypeData;
class USD2MotionBanks;
class USD2MoveLibrary;
class USD2PauseData;
class USD2RosterData;
class USD2PpvData;
class USD2SeasonData;
class USD2StoryData;
class USD2SoundBank;
class USD2SoundMixData;
class USD2StateMotions;
class USD2TeamLibrary;
class USD2TitleLibrary;
class UMaterialInterface;
class UTexture2D;
class UWorld;

/** What the 2D screens are drawn with (USD2PsxCanvasWidget). The materials take a texture and the colour of a PS1 primitive. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CanvasMaterials
{
	GENERATED_BODY()

	/** Covers what is behind it, or half of it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Canvas")
	TSoftObjectPtr<UMaterialInterface> Covers;

	/** Is added to what is behind it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Canvas")
	TSoftObjectPtr<UMaterialInterface> Shines;

	/** Pictures that have both: what is solid in them covers what is behind it, what one half sees through (alpha 128) is added to it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Canvas")
	TSoftObjectPtr<UMaterialInterface> Both;

	/** For flat areas: a white pixel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Canvas")
	TSoftObjectPtr<UTexture2D> White;
};

/** What the players can set on the OPTIONS screen and in the pause menu, as a new game has it. Every match starts from these. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2GameOptions
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rules")
	bool bKnockOuts = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rules")
	bool bSubmissions = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rules")
	bool bRopeBreaks = true;

	/** RING OUT: the ring can be left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rules")
	bool bLeavingTheRing = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rules")
	bool bRingOutCount = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rules")
	bool bEntrances = true;

	/** INTERFERENCE: friends of the wrestlers may run in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rules")
	bool bRunIns = true;

	/** DISQUALIFICATION: things, interference and attacks on the referee are fouls, in every match that has rules. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rules")
	bool bDisqualification = false;

	/** MATCH LENGTH, 0 = no limit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rules", meta=(ClampMin=0, Units="min"))
	int32 Minutes = 15;

	/** CHARGE SPEED of the SmackDown! meter: 0 normal, 1 fast, 2 fastest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rules", meta=(ClampMin=0, ClampMax=2))
	int32 ChargeSpeed = 0;

	/** CAMERA ANGLE: the moves show their own camera shots. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presentation")
	bool bCameraAngles = true;

	/** VIBRATION: the pads shake when somebody is hit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presentation")
	bool bVibration = true;

	/** PLAYER'S INDICATOR: a ring under every wrestler points at the one he is after, and an arrow at everything that lies about. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presentation")
	bool bPlayersIndicator = false;

	/** DIFFICULTY, how well the CPU plays: 0 easy, 1 normal, 2 hard. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rules", meta=(ClampMin=0, ClampMax=2))
	int32 Difficulty = 1;

	/** The arena and the ring mat, by their place in the lists of DA_SD2_Arenas. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Venue", meta=(ClampMin=0))
	int32 Arena = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Venue", meta=(ClampMin=0))
	int32 Mat = 0;

	/** SOUND: mono instead of stereo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	bool bMono = false;

	/** BGM, the music of the match: 1 = the first track of the sound bank, 0 = a random one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound", meta=(ClampMin=0))
	int32 MatchMusic = 0;

	/** BGM VOLUME and SE VOLUME: 0 silent, 1 min, 2 normal, 3 max. How loud that is stands in the sound mix. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound", meta=(ClampMin=0, ClampMax=3))
	int32 MusicVolume = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound", meta=(ClampMin=0, ClampMax=3))
	int32 EffectsVolume = 3;

	/** the names of all of them, and of the switches among them */
	static TArray<FName> GetNames();
	static TArray<FName> GetSwitches();
	bool GetSwitch(FName Name) const;
	void SetSwitch(FName Name, bool bOn);
	/** any of them as a number: a switch is 0 or 1 */
	int32 GetNumber(FName Name) const;
	void SetNumber(FName Name, int32 Number);
	bool operator==(const FSD2GameOptions& Other) const;
};

/** The save games of the game (USD2SaveSubsystem), and the sign in the corner of the screen while one is being written (USD2SavingSign). */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SavingData
{
	GENERATED_BODY()

	/** The names of the save games: the options and the records, the game that is saved by itself, and the players' own ones: {Number} from 1 on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Save games")
	FString Profile = TEXT("Profile");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Save games")
	FString Autosave = TEXT("Autosave");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Save games")
	FString Slot = TEXT("Game{Number}");

	/** So many games the players can save for themselves. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Save games", meta=(ClampMin=0, ClampMax=6))
	int32 NumSlots = 6;

	/** What the sign says; Place is where the word ends. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sign")
	FString Saves;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sign")
	FString Failed;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sign")
	FSD2MenuTextLook Text;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sign")
	FColor FailedColour = FColor::Red;

	/** Beside the word, from where the word begins. It gets darker and brighter, once in so many seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sign")
	TObjectPtr<UTexture2D> Ball;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sign")
	FIntPoint BallPlace = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sign", meta=(ClampMin=0, ClampMax=128))
	int32 DarkestBall = 32;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sign", meta=(ClampMin=0.1, Units="s"))
	float BeatSeconds = 0.6f;

	/** It is there for so long at least, however fast the disk is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sign", meta=(ClampMin=0, Units="s"))
	float LeastSeconds = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sign", meta=(ClampMin=0, Units="s"))
	float FailedSeconds = 4.0f;

	/** Over all other screens. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sign")
	int32 SignLayer = 100;
};

/**
 *  The game's data (DA_SD2_Game): one asset that knows all the others. Everything SD2 has as a table, a list or a file is
 *  reached from here. The heavy things behind it (meshes, sounds, movies) are soft references and load when they are used.
 */
UCLASS(BlueprintType)
class PRJSD_API USD2GameData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Data")
	TObjectPtr<USD2RosterData> Roster;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Data")
	TObjectPtr<USD2TeamLibrary> Teams;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Data")
	TObjectPtr<USD2TitleLibrary> Titles;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Data")
	TObjectPtr<USD2EntranceLibrary> Entrances;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Data")
	TObjectPtr<USD2MoveLibrary> Moves;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Data")
	TObjectPtr<USD2MotionBanks> Motions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Data")
	TObjectPtr<USD2CombatTuning> Combat;

	/** What a wrestler plays in each of his states. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Data")
	TObjectPtr<USD2StateMotions> StateMotions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Data")
	TObjectPtr<USD2AiData> Ai;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Data")
	TObjectPtr<USD2ArenaCatalog> Arenas;

	/** how the cameras of a match move */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Data")
	TObjectPtr<USD2CameraRules> Camera;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Data")
	TObjectPtr<USD2CrowdData> Crowd;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Data")
	TObjectPtr<USD2SoundBank> Sounds;

	/** How loud the music and the effects are, and what the players' options do to them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Data")
	TObjectPtr<USD2SoundMixData> SoundMix;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Data")
	TObjectPtr<USD2ItemLibrary> Items;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Data")
	TObjectPtr<USD2MatchEndData> MatchEnd;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Data")
	TObjectPtr<USD2HudData> Hud;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Data")
	TObjectPtr<USD2PauseData> Pause;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Data")
	TObjectPtr<USD2InputData> Input;

	/** The first menu behind the title. Every match type the players can choose is reached from it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Matches")
	TObjectPtr<USD2MatchMenu> MainMenu;

	/** The match a level starts that nobody chose a match for (Play in the editor). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Matches")
	TObjectPtr<USD2MatchTypeData> DefaultMatch;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Matches")
	FSD2GameOptions Options;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Saving")
	FSD2SavingData Saving;

	/** The season: its stories, its calendar, its people. It is loaded when somebody plays one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Matches")
	TSoftObjectPtr<USD2SeasonData> Season;

	/** CREATE A P.P.V.: what the audience likes. The rest of it is the season's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Matches")
	TSoftObjectPtr<USD2PpvData> Ppv;

	/** How the scenes of its stories are shown. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Matches")
	TSoftObjectPtr<USD2StoryData> Story;

	/** Everything is there from the start: every wrestler, every kind of match, every room and the film of the credits, in the SEASON too. false: what
	 *  SmackDown! 2 has locked has to be won in a season first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Unlocks")
	bool bEverythingUnlocked = true;

	/** Everything from the title to the match. Only the front end loads it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens")
	TSoftObjectPtr<USD2FrontEndData> FrontEnd;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens")
	FSD2CanvasMaterials Canvas;

	/** The level with the title and the menus, and the one the matches are in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens")
	TSoftObjectPtr<UWorld> FrontEndLevel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens")
	TSoftObjectPtr<UWorld> MatchLevel;

	/** the asset the project settings name, loaded and kept; null (and an error in the log) when there is none */
	static const USD2GameData* Get();

	/** the parts of it (null when the asset or the part is missing) */
	static const USD2RosterData* GetRoster();
	static const USD2TeamLibrary* GetTeams();
	static const USD2TitleLibrary* GetTitles();
	static const USD2EntranceLibrary* GetEntrances();
	static const USD2MoveLibrary* GetMoves();
	static const USD2MotionBanks* GetMotions();
	static const USD2CombatTuning* GetCombat();
	static const USD2StateMotions* GetStateMotions();
	static const USD2CameraRules* GetCamera();
	static const USD2CrowdData* GetCrowd();
	static const USD2SoundBank* GetSounds();
	static const USD2SoundMixData* GetSoundMix();
	static const USD2ItemLibrary* GetItems();
	static const USD2MatchEndData* GetMatchEnd();
	static const USD2HudData* GetHud();
	static const USD2PauseData* GetPause();
	static const USD2InputData* GetInput();
	static const USD2MatchTypeData* GetDefaultMatch();
	/** (loads it if need be) */
	static const USD2SeasonData* GetSeason();
	static const USD2PpvData* GetPpv();
	static const USD2StoryData* GetStory();
	/** the options as they stand: these, and over them what the players have changed (USD2DataSubsystem) */
	static const FSD2GameOptions& GetOptions();
	/** what the stories of the players' seasons have brought */
	static const FSD2Unlocks& GetUnlocks();
	static bool IsEverythingUnlocked();
	/** what needs this is there (USD2SeasonData::Extras): nothing is needed, everything is unlocked or it has been won */
	static bool IsUnlocked(FName Needed);
};

/** Project Settings > Game > SmackDown 2 (Config/DefaultGame.ini) */
UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="SmackDown 2"))
class PRJSD_API USD2Settings : public UDeveloperSettings
{
	GENERATED_BODY()

public:

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** The game's data. Another asset here is another game: roster, moves, match types, arenas. */
	UPROPERTY(Config, EditAnywhere, Category="Game")
	TSoftObjectPtr<USD2GameData> GameData;

	/** Where the tests find what was recorded from the original game, seen from the project's folder. The recordings are not part of the project: without
	 *  them the tests compare nothing with the original and say so. */
	UPROPERTY(Config, EditAnywhere, Category="Tests")
	FString Recordings;
};

/** Keeps the game data loaded (an engine subsystem: it is there in the game, the editor and the test commandlets alike) */
UCLASS()
class PRJSD_API USD2DataSubsystem : public UEngineSubsystem
{
	GENERATED_BODY()

public:

	const USD2GameData* GetGameData();

	/** the tests play with data of their own; null = back to the project's */
	void SetGameData(USD2GameData* Data);

	/** the options as they stand: what the players have changed over those of the game's data. USD2SaveSubsystem keeps them for the next time */
	UFUNCTION(BlueprintCallable, Category="SD2|Options")
	const FSD2GameOptions& GetOptions();
	UFUNCTION(BlueprintCallable, Category="SD2|Options")
	void SetOptions(const FSD2GameOptions& New);
	/** a switch of them, by its name */
	UFUNCTION(BlueprintCallable, Category="SD2|Options")
	void SetOption(FName Switch, bool bOn);

	/** those the players have changed, by their names (a switch is 0 or 1): this is what is saved. What is not in here is as the data has it, also when
	 *  that changes some day */
	const TMap<FName, int32>& GetChanges() const { return Changes; }
	void SetChanges(const TMap<FName, int32>& Saved);

	/** some of them have changed */
	FSimpleMulticastDelegate OnOptionsChanged;

	/** What the seasons have brought into the game: whoever offers wrestlers, arenas, matches or menus looks here. The season adds to it and
	 *  has it in its save (USD2SeasonSubsystem) */
	UPROPERTY(Transient)
	FSD2Unlocks Unlocks;

private:

	UPROPERTY(Transient)
	TObjectPtr<USD2GameData> Data;

	TMap<FName, int32> Changes;

	/** the options with that, put together again whenever some data was edited */
	FSD2GameOptions Options;
	uint32 OptionsRevision = 0;
	bool bOptionsKnown = false;

	/** the options of a new game: as the data has them */
	FSD2GameOptions NewOptions() const { return Data ? Data->Options : FSD2GameOptions(); }

	bool bWarned = false;
};
