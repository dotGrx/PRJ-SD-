// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2SoundData.h"
#include "SD2ThingData.generated.h"

class UStaticMesh;

/** The points of a thing that hit somebody (or can be hit), in its own space (PS1 units, y down). */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ItemHitShape
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item", meta=(ClampMin=0))
	int32 Radius = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	TArray<FIntVector> Points;
};

/** How a man who runs up to a thing by himself gets onto it. */
UENUM(BlueprintType)
enum class ESD2ThingClimb : uint8
{
	/** He cannot. */
	None,
	/** He steps onto it: a table in the diner, a car. */
	StepsOnto,
	/** He pulls himself up: the announce table, a crate. */
	PullsUp,
};

/** Whether a man falls onto (or into) a thing and stays there. */
UENUM(BlueprintType)
enum class ESD2ThingBed : uint8
{
	None,
	/** A struck, a whipped and a running man end on it. */
	Table,
	/** The same without the whipped man: he crashes into it. */
	SturdyTable,
	/** A struck man falls in. */
	Casket,
};

/** The room a thing takes in the hands of a man: a ball of his body. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CarryBall
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item", meta=(ClampMin=0))
	int32 Radius = 0;

	/** Its middle, in the thing's own space. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	FIntVector At = FIntVector::ZeroValue;

	/** Its height in the arena instead of the thing's (y points down); 0 = the thing's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	int32 Height = 0;
};

/** What a man sets off who crashes into a thing: the alarm of a parked car. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ThingAlarm
{
	GENERATED_BODY()

	/** What is heard, all of it at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Alarm")
	TArray<FSD2SoundCue> Sounds;

	/** Its lamps blink for so many frames: in each of them they are on or off by chance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Alarm", meta=(ClampMin=0))
	int32 Frames = 0;

	/** Where the lamps are, seen from the thing (PS1 units, y points down). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Alarm")
	TArray<FIntVector> Lamps;

	/** The beam of each of them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Alarm")
	TSoftObjectPtr<UStaticMesh> Beam;

	/** The way they shine, seen from the thing (4096 = a full turn, 0 = towards the camera). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Alarm")
	int32 BeamFacing = 0;

	/** The light the men around get from it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Alarm")
	FColor Light = FColor::Black;
};

/**
 *  What a thing does in a match (SD2's item code FUN_8002D764 asks for its type number; here the thing says it itself): who can take it,
 *  who runs into it, who ends on it, what comes loose.
 */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ThingRules
{
	GENERATED_BODY()

	// ---- in a man's hands

	/** A man can take it up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hands")
	bool bCanBePickedUp = true;

	/** Also while it has its second shape: the ladder when it stands. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hands")
	bool bPickedUpInBothShapes = false;

	/** The computer does not go and get it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hands")
	bool bIgnoredByCpu = false;

	/** The computer puts it down again as soon as he has it: the stretcher. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hands")
	bool bPutDownByCpu = false;

	/** The computer keeps it for a man who is down, to ask him whether he quits: the microphone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hands")
	bool bForIQuit = false;

	/** The man who has it sets it up instead of laying it down: the ladder. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hands")
	bool bIsSetUp = false;

	/** Other men still bump into it while he has it, and it stops at once when it lands. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hands")
	bool bSolidInHands = false;

	/** The balls of the man who has it: a fourth one, and a second entry takes the place of his third (which keeps its own radius). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hands")
	TArray<FSD2CarryBall> CarryBalls;

	/** Let go of in the big swing after this frame it flies on by the swing itself: the ring steps; 0 = it falls like everything else. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hands")
	int32 SwingLetsGoAt = 0;

	// ---- runners

	/** A man who is whipped into it crashes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Runners")
	bool bStopsRunners = false;

	/** ...and sets this off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Runners")
	FSD2ThingAlarm Alarm;

	/** A man who runs up to it by himself gets onto it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Runners")
	ESD2ThingClimb Climb = ESD2ThingClimb::None;

	/** Bolted down, it comes loose when a whipped man gets this near; 0 = never. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Runners")
	int32 KnockedLooseWithin = 0;

	/** The motion he goes into then; 0 = he runs on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Runners")
	int32 KnockedLooseMotion = 0;

	/** What falls out of it then, by item number. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Runners")
	TArray<int32> DropsItems;

	/** Bolted down, a man who runs up to it by himself takes it off the wall from this near; 0 = never... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Runners")
	int32 TakenDownWithin = 0;

	/** ...if he looks exactly this way (4096 = a full turn), with this motion. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Runners")
	int32 TakenDownFacing = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Runners")
	int32 TakenDownMotion = 0;

	// ---- where an arena has it standing

	/** Not there in a tag match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena")
	bool bNotInTag = false;

	/** Not there with a cage round the ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena")
	bool bNotInACage = false;

	/** Not there in a HARDCORE match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena")
	bool bNotInHardcore = false;

	// ---- on it

	/** Men end on it or in it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Bed")
	ESD2ThingBed Bed = ESD2ThingBed::None;

	/** It can be pushed about again when he is off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Bed")
	bool bLooseWhenLeft = false;

	/** A move through it does not always break it; a TABLE match is won with it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Bed")
	bool bWoodenTable = false;

	/** In pieces it is no obstacle any more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Bed")
	bool bFlatWhenBroken = false;

	// ---- how it looks

	/** Just as its picture, wherever it is: the light that falls on men and other things makes no difference, only shadows are seen on it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	bool bUnlit = false;

	/** While it lies about an arrow points at it, if the players want one (PLAYER'S INDICATOR). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	bool bHasArrow = true;

	// ---- where it stands

	/** Nothing ever moves it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place")
	bool bBolted = false;

	/** The height of its origin over the floor while it is bolted down (y points down). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place")
	int32 BoltedHeight = 0;

	/** It lies on a shelf, out of everybody's way, and is back there whenever it comes to rest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place")
	bool bOnShelf = false;

	/** The shelf (x, height, z in the arena). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place")
	FIntVector Shelf = FIntVector::ZeroValue;

	/** The next one of its kind lies so far beside it (x). In SD2 they lie inside each other. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place")
	int32 ShelfStep = 0;

	/** It drives through the arena, this far a tick along x... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place")
	int32 DrivesBy = 0;

	/** ...until it is gone here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place")
	int32 DrivesTo = 0;

	/** It comes from so much further away and drives on so much further: far enough that all of it is behind what closes the street off when it is
	 *  put there and when it is taken away. (In SD2 it comes out of nothing and is gone in full sight: sd2.OriginalFaults.) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place", meta=(ClampMin=0))
	int32 DrivesFurther = 0;

	// ---- its body

	/** What a man's attack can touch of it: the ladder. No points: nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Body")
	FSD2ItemHitShape Body;

	/** How far under its origin the imported mesh starts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Body")
	int32 MeshOffset = 0;

	/** The screen of a TV set, in the thing's own space: it is running and shows the match. None = it has no screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Body")
	TSoftObjectPtr<UStaticMesh> Screen;

	/** Three corners of that screen, clockwise for whoever looks at it. While it can be seen, its picture flickers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Body")
	TArray<FIntVector> ScreenCorners;
};
