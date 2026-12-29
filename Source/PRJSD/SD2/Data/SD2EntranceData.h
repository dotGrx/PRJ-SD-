// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2EntranceData.generated.h"

class UBinkMediaPlayer;
class UBinkMediaTexture;
class UMaterialInterface;
class USD2FontData;
class USoundBase;
class UStaticMesh;
class UTexture2D;

/** One version of an entrance movie: the disc's own, or a remastered one. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MovieFile
{
	GENERATED_BODY()

	/** The Bink file, below Content/Movies. Empty: there is none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movie")
	FString File;

	/** Width by height of the picture. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movie", meta=(ClampMin=0.1))
	float Aspect = 1.3333334f;

	/** The movie's last picture at 15 a second; the entrance ends on it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movie", meta=(ClampMin=0))
	int32 LastFrame = 239;

	/** The music that plays with it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movie")
	TSoftObjectPtr<USoundBase> Music;

	bool IsSet() const { return !File.IsEmpty(); }
};

/** An entrance movie (the picture on the TitanTron and behind the wrestler) with its music. */
UCLASS(BlueprintType)
class PRJSD_API USD2MovieData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	/** SD2's number of the movie. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movie")
	int32 Number = 0;

	/** The movie of the disc. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movie")
	FSD2MovieFile Classic;

	/** A remastered version, used when the TitanTron style is Modern. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movie")
	FSD2MovieFile Modern;

	/** When the wrestler's name appears, in fifteenths of a second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movie", meta=(ClampMin=0))
	int32 NamePlateFrame = 70;
};

/** Something the wrestler brings with him: a motorcycle, a bottle, a belt. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2EntrancePropData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prop", meta=(EditCondition="!bTitleBelt"))
	TSoftObjectPtr<UStaticMesh> Mesh;

	/** It is the belt of the title he holds; without a title it is not there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prop")
	bool bTitleBelt = false;

	/** Which member of a team has it (0 = the first). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prop", meta=(ClampMin=0, ClampMax=1))
	int32 Member = 0;

	/** The track of the entrance motion that moves it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prop", meta=(ClampMin=1))
	int32 Track = 1;

	/** The same when a woman has it, 0 = no difference. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prop", meta=(ClampMin=0))
	int32 WomanTrack = 0;
};

/** An entrance: what the wrestler does on the way out, its lights, movie and props. Anyone may use any entrance. */
UCLASS(BlueprintType)
class PRJSD_API USD2EntranceData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	/** SD2's number of the entrance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entrance")
	int32 Number = 0;

	/** The motions of its parts in the entrance motion bank, one after the other. Of a team the first man plays track 0, the
	 *  second track 1, and so on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entrance")
	TArray<int32> Motions;

	/** The tracks for a woman in a team, the first one's first. Empty: the same as a man's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entrance")
	TArray<int32> WomanTracks;

	/** Everybody keeps his own size. Otherwise all are as tall as the wrestler the motions were made with. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entrance")
	bool bOwnSize = false;

	/** The light script it runs under. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entrance")
	int32 LightScript = 6000;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entrance")
	TObjectPtr<USD2MovieData> Movie;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entrance")
	TArray<FSD2EntrancePropData> Props;
};

/** A change of the light while somebody comes out. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2LightCue
{
	GENERATED_BODY()

	/** When it begins, in fifteenths of a second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Light", meta=(ClampMin=0))
	int32 Frame = 0;

	/** The light from all around changes, otherwise the two lamps. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Light")
	bool bAmbient = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Light")
	FColor Colour = FColor(96, 96, 96);

	/** How long the change takes, in fifteenths of a second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Light", meta=(ClampMin=1))
	int32 Frames = 1;
};

/** The light of an entrance from its beginning to its end. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2LightScript
{
	GENERATED_BODY()

	/** SD2's number of the script. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Light")
	int32 Number = 6000;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Light", meta=(TitleProperty="Frame"))
	TArray<FSD2LightCue> Cues;
};

/** The plate with the names of whoever comes out. Places are pixels of SD2's screen, 320 wide and 220 high. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2NamePlateLook
{
	GENERATED_BODY()

	/** Stands before the name of a manager. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name Plate")
	FString ManagerPrefix;

	/** Stands before the name of a partner. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name Plate")
	FString PartnerPrefix;

	/** How long the plate stays, in fifteenths of a second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name Plate", meta=(ClampMin=1))
	int32 Frames = 90;

	/** It unfolds in as many, and folds up again after that. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name Plate", meta=(ClampMin=1))
	int32 UnfoldFrames = 4;

	/** The left end of the plate, and the rest of it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name Plate")
	TObjectPtr<UTexture2D> End;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name Plate")
	TObjectPtr<UTexture2D> Bar;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name Plate")
	FIntPoint Corner = FIntPoint::ZeroValue;

	/** How much lower it is while it is folded up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name Plate")
	int32 Rise = 0;

	/** The names. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name Plate")
	TObjectPtr<USD2FontData> NameFont;

	/** The title above them, and a manager's name. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name Plate")
	TObjectPtr<USD2FontData> SmallFont;

	/** Is added to the plate; 128 is the font as it is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name Plate")
	FColor TextColour = FColor(128, 128, 128);

	/** The middle of the text, and its lines: a title, a name, a second one. All from the corner of the plate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name Plate")
	int32 Middle = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name Plate")
	int32 TitleLine = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name Plate")
	int32 FirstLine = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name Plate")
	int32 SecondLine = 0;

	/** The name of a partner that is not wider than this has a gap before it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name Plate")
	int32 WidestWithGap = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name Plate")
	int32 Gap = 0;
};

/** What the entrances have in common, and the ones that are nobody's own (DA_SD2_Entrances). */
UCLASS(BlueprintType)
class PRJSD_API USD2EntranceLibrary : public USD2DataAsset
{
	GENERATED_BODY()

public:

	// ------------------------------------------------------------------------------------------------ nobody's own

	/** Two men who are no team. The movie behind them is the first one's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entrances")
	TObjectPtr<USD2EntranceData> Strangers;

	/** A champion when his title is at stake. Light and movie stay his own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entrances")
	TObjectPtr<USD2EntranceData> Champion;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entrances")
	TObjectPtr<USD2EntranceData> WomanChampion;

	/** The tag team champions when their title is at stake. Light and movie stay their own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entrances")
	TObjectPtr<USD2EntranceData> TagTeamChampions;

	/** The motion of a manager, who walks behind his man through the whole entrance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entrances")
	int32 ManagerMotion = 900;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entrances")
	int32 WomanManagerMotion = 901;

	// ------------------------------------------------------------------------------------------------ the name plate

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name Plate")
	FSD2NamePlateLook NamePlate;

	// ------------------------------------------------------------------------------------------------ how long

	/** How long each part of an entrance with several motions is, in fifteenths of a second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Timing", meta=(ClampMin=1))
	int32 PartFrames = 120;

	/** The wrestlers stop moving after this, even when the movie is longer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Timing", meta=(ClampMin=1))
	int32 LongestFrames = 360;

	/** How long the last picture stays, in sixtieths of a second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Timing", meta=(ClampMin=0))
	int32 HoldAtTheEnd = 7;

	/** The same when a player has cut the entrance short. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Timing", meta=(ClampMin=0))
	int32 HoldWhenSkipped = 14;

	/** How long it takes to fade to black after that, in sixtieths of a second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Timing", meta=(ClampMin=1))
	int32 FadeOut = 30;

	/** An entrance runs at the speed of its movie. */
	static constexpr float FramesPerSecond = 15.0f;

	// ------------------------------------------------------------------------------------------------ the light

	/** The two lamps and the light from all around at the beginning of each entrance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Light")
	FColor LampColour = FColor(96, 96, 96);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Light")
	FColor AmbientColour = FColor(48, 48, 48);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Light", meta=(TitleProperty="Number"))
	TArray<FSD2LightScript> LightScripts;

	// ------------------------------------------------------------------------------------------------ the picture behind them

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movie")
	TSoftObjectPtr<UBinkMediaPlayer> MoviePlayer;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movie")
	TSoftObjectPtr<UBinkMediaTexture> MovieTexture;

	/** Shows the movie texture behind the wrestlers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movie")
	TSoftObjectPtr<UMaterialInterface> Backdrop;

	const FSD2LightScript* FindLightScript(int32 Number) const;
};
