// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2StoryData.generated.h"

class USD2FontData;
class USoundBase;
class UMaterialInterface;
class UStaticMesh;

/** What lies over the picture of a scene, or lets only a part of it be seen (EXE/0011 FUN_800cb9b4). */
UENUM(BlueprintType)
enum class ESD2SceneWipe : uint8
{
	/** out of the black, into the black */
	FromBlack,
	ToBlack,
	/** the picture is a window that grows out of the lower right corner, or out of the middle */
	FromTheCorner,
	FromTheMiddle,
	/** a blaze: yellow turns to red, then everything to white */
	Blaze,
	/** the white goes away */
	FromWhite,
	/** it is dark, and after three seconds everything turns red */
	RedLight
};
ENUM_RANGE_BY_FIRST_AND_LAST(ESD2SceneWipe, ESD2SceneWipe::FromBlack, ESD2SceneWipe::RedLight);

/** A colour that goes over into another one. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SceneFade
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fade")
	FColor From = FColor::Black;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fade")
	FColor To = FColor::Black;

	/** in ticks of the wipe, 30 a second: it is not there before this one, and has gone over so many later */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fade", meta=(ClampMin=0))
	int32 Begins = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fade", meta=(ClampMin=0))
	int32 Takes = 16;

	/** null: it is not there yet */
	TOptional<FLinearColor> At(int32 Clock) const;
};

/** What a colour does to the picture under it. */
UENUM(BlueprintType)
enum class ESD2SceneBlend : uint8
{
	/** half of each */
	Average,
	Add,
	Subtract
};

USTRUCT(BlueprintType)
struct PRJSD_API FSD2SceneWipeLayer
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wipe")
	ESD2SceneBlend Blend = ESD2SceneBlend::Subtract;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wipe")
	FSD2SceneFade Colour;
};

/** What a wipe does. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SceneWipeLook
{
	GENERATED_BODY()

	/** one after the other over the picture */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wipe")
	TArray<FSD2SceneWipeLayer> Layers;

	/** The picture is a window that grows out of this place (0 to 1 from the upper left corner) until all of it is seen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wipe")
	bool bWindow = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wipe", meta=(EditCondition="bWindow"))
	FVector2D WindowFrom = FVector2D(0.5, 0.5);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wipe", meta=(EditCondition="bWindow", ClampMin=1))
	int32 WindowTakes = 16;

	/** The light that is everywhere on people and things is this one meanwhile (GTE back colour: 48 of 255 is usual). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wipe")
	bool bLight = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wipe", meta=(EditCondition="bLight"))
	FSD2SceneFade Light;
};

/** What is heard when a part of a scene begins, and what goes on or ends with it. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SceneSound
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound", meta=(MayBeEmpty))
	TSoftObjectPtr<USoundBase> Sound;

	/** instead: the theme of this person of the scene (0 to 3); -1 = nobody's */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound", meta=(ClampMin=-1, ClampMax=3))
	int32 ThemeOf = -1;

	/** instead: the song of the show */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	bool bSongOfTheShow = false;

	/** heard once. Everything else is a song that goes on until another one comes */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	bool bVoice = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound", meta=(ClampMin=0, ClampMax=1))
	float Volume = 1.0f;
};

/** How a thing looks that somebody has in a scene. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SceneThing
{
	GENERATED_BODY()

	/** An arena can have a look of its own for it (USD2ArenaData::PropMeshes). This one is for all others. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Thing")
	TSoftObjectPtr<UStaticMesh> Mesh;

	/** its second shape: the table broken, the bus crushed */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Thing", meta=(MayBeEmpty))
	TSoftObjectPtr<UStaticMesh> SecondMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Thing", meta=(ClampMin=0.01))
	float Size = 1.0f;

	/** No light falls on it, it looks as its picture does: what is as big as a part of the arena. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Thing")
	bool bUnlit = false;
};

/** What a scene takes for the ring, and whom for somebody who is not there; how its cameras look at tall and short people. In SD2's units, y down. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SceneStage
{
	GENERATED_BODY()

	/** Whoever begins a part nearer than this to the middle stands on the ring's mat. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stage", meta=(ClampMin=0))
	int32 RingReach = 3200;

	/** Somebody whose hips are not between these heights has nothing to do at the moment: he is not shown. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stage")
	FIntPoint Seen = FIntPoint(-20000, 3000);

	/** A camera that is to look at somebody's face: how tall somebody of the usual size is for it, and so many times what a taller or a shorter one
	 *  differs from that it goes up or down */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Camera")
	int32 Height = 190;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Camera")
	int32 ForTaller = 11;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Camera")
	int32 ForShorter = 8;
};

/** The box in which the text of a scene stands, in points of SD2's picture of 320 x 220. FUN_800cc520, FUN_800cd3ec, FUN_800cd96c */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SceneTextLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Box")
	FIntPoint Middle = FIntPoint(160, 190);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Box")
	FIntPoint HalfSize = FIntPoint(148, 25);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Box")
	FColor Fill = FColor(0, 32, 64);

	/** The line around it goes over from one of these to the next: at the upper left and at the lower left corner, at the upper right one, on the
	 *  rest of the way */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Box")
	FColor FrameLeft = FColor(0, 240, 240);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Box")
	FColor FrameRight = FColor(0, 238, 255);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Box")
	FColor FrameRest = FColor(0, 192, 208);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	TObjectPtr<USD2FontData> Font;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	FColor Colour = FColor(127, 127, 127);

	/** the names of people */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	FColor NameColour = FColor(127, 127, 0);

	/** where the first line begins, from the box's corner; the others stand a little further to the left */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	FIntPoint FirstLine = FIntPoint(10, 2);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	int32 OtherLinesX = 8;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text", meta=(ClampMin=1))
	int32 LineHeight = 16;

	/** a line does not get longer; it breaks behind a blank, a comma or a hyphen */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text", meta=(ClampMin=1))
	int32 LongestLine = 287;

	// ---- in ticks, 30 a second

	/** the box waits after its part has begun */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Time", meta=(ClampMin=0))
	int32 Delay = 20;

	/** a scene that ends with its text goes on for longer than this in its last part */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Time", meta=(ClampMin=0))
	int32 EndsNotBefore = 30;

	/** it grows by this many points a tick to both sides, and half as fast up and down */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Time", meta=(ClampMin=1))
	int32 GrowsBy = 32;

	/** as many lines stand in it at once. A longer text rolls, so many points a tick, and rests whenever a page has gone by */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Time", meta=(ClampMin=1))
	int32 LinesInTheBox = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Time", meta=(ClampMin=1))
	int32 RollsBy = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Time", meta=(ClampMin=0))
	int32 PageRest = 100;

	/** ...and at its end */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Time", meta=(ClampMin=0))
	int32 LastRest = 80;

	/** how long a text stands that does not roll: for its first line, for each further one; then again so long, less this for every line it is
	 *  short of a rolling one */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Time", meta=(ClampMin=0))
	int32 FirstLineStands = 55;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Time", meta=(ClampMin=0))
	int32 LineStands = 27;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Time", meta=(ClampMin=0))
	int32 ThenStands = 100;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Time", meta=(ClampMin=0))
	int32 ShortStandsLess = 14;
};

/** The same box with a question in it: the answers, one a line, and the bar under the chosen one. FUN_800cd054, FUN_800cd6b8 */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SceneQuestionLook
{
	GENERATED_BODY()

	/** where the answers begin, from the box's left side */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question")
	int32 AnswersX = 24;

	/** who is asked: {0} = the number of the pad, beside the chosen answer */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question")
	FString Player = TEXT("{0}P");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question")
	TObjectPtr<USD2FontData> PlayerFont;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question")
	FIntPoint PlayerPlace = FIntPoint(6, 3);

	/** one for each pad: the bar */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question")
	TArray<FColor> PlayerColours;

	/** the bar's ends, from the box's sides (the right one stands inside it), and how far below the line's upper edge it lies */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question")
	int32 BarLeft = 8;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question")
	int32 BarRight = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question")
	int32 BarBelow = 12;

	/** where its lines wait until the box is open, below the box's upper side */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question")
	int32 BarStarts = 18;

	/** it is this many lines, each on its way after the one before */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question", meta=(ClampMin=1))
	int32 BarLines = 4;

	/** dots of light jump about on it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question", meta=(ClampMin=0))
	int32 Sparks = 8;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question")
	FColor SparkColour = FColor(210, 207, 255);

	/** numbers of the sound bank */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question")
	int32 MoveSound = 0x58;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question")
	int32 AnswerSound = 0x5A;
};

/**
 *  How the scenes of the season's stories are shown (DA_SD2_Story). What happens in them stands in the season's tables: a scene's text, songs
 *  and consequences in DT_SD2_SeasonScenes, its stage, people and motions in DT_SD2_Stagings. RE/event_scene_findings.md.
 */
UCLASS(BlueprintType)
class PRJSD_API USD2StoryData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	// ---- sounds

	/** What the scenes' Says mean. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sounds")
	TMap<FName, FSD2SceneSound> Sounds;

	/** The voices that somebody's motion starts, by their numbers there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sounds")
	TMap<int32, FName> Voices;

	/** The first part's sound comes this many ticks late, once the scene has opened. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sounds", meta=(ClampMin=1))
	int32 FirstSoundAt = 20;

	/** Where the floor is hard another sound is heard. (A match has a list of its own) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sounds")
	TMap<int32, int32> OnHardFloor;

	/** How loud a motion's sounds are, and those of the crowd (127 = as loud as they can be). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sounds", meta=(ClampMin=0, ClampMax=127))
	int32 MotionVolume = 100;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sounds", meta=(ClampMin=0, ClampMax=127))
	int32 CrowdVolume = 56;

	/** The first and the last number of the crowd's sounds, as the motions count them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sounds")
	FIntPoint CrowdSounds = FIntPoint(0x2C, 0x32);

	/** The players' SE VOLUME, from SILENT to MAX: so many times louder than in a match the sounds are, once the first song has begun. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sounds")
	TArray<float> Louder;

	/** The song fades out like this when the scene ends. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sounds", meta=(ClampMin=0, Units="s"))
	float FadeSeconds = 0.5f;

	// ---- things

	/** The things of the scenes by their numbers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Things")
	TMap<int32, FSD2SceneThing> Things;

	// ---- the picture

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Picture")
	FSD2SceneStage Stage;

	/** The material on the camera that does to the picture what the wipes say (Scripts/sd2_import_scene_material.py). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Picture")
	TSoftObjectPtr<UMaterialInterface> Picture;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Picture")
	TMap<ESD2SceneWipe, FSD2SceneWipeLook> Wipes;

	/** What is seen beside a window. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Picture")
	FColor Behind = FColor(0, 0, 8);

	/** A scene in black and white: so much of the red, the green and the blue makes the grey. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Picture")
	FLinearColor Grey = FLinearColor(6.0f / 32.0f, 7.0f / 32.0f, 19.0f / 32.0f);

	/** One of these opens a scene. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Picture")
	TArray<ESD2SceneWipe> Openings;

	/** A scene goes on for so many ticks while it gets dark. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Picture", meta=(ClampMin=1))
	int32 ClosingTicks = 15;

	/** The black bars above (X) and below (Y) the picture, in points. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Picture")
	FIntPoint Bars = FIntPoint(10, 6);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	FSD2SceneTextLook Text;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	FSD2SceneQuestionLook Question;

	const FSD2SceneThing* FindThing(int32 Type) const { return Things.Find(Type); }

	/** the asset the game data name, loaded; null = there is none */
	static const USD2StoryData* Get();

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
