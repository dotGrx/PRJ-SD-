// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2SoundData.h"
#include "SD2ArenaTypes.generated.h"

class UMaterialInterface;
class UMaterialParameterCollection;
class UNiagaraSystem;
class UStaticMesh;
class USD2ArenaData;

/** A side of the ring or of an area as the camera sees it. The order is SD2's. */
UENUM(BlueprintType)
enum class ESD2RingSide : uint8
{
	Near,
	Left,
	Far,
	Right,
};

/** A corner of the ring as the camera sees it. The order is SD2's. */
UENUM(BlueprintType)
enum class ESD2Corner : uint8
{
	NearLeft,
	FarLeft,
	FarRight,
	NearRight,
};

// ------------------------------------------------------------------------------------------------------------ exits

/** What has to be true for an exit to be there. */
UENUM(BlueprintType)
enum class ESD2ExitNeeds : uint8
{
	Nothing,
	/** The areas that are locked at first are unlocked. */
	Unlocked,
	/** The weak wall of its area is broken through. */
	BrokenWall,
};

/** A way out of an arena or an area, for matches that may leave the ring (RE/arena_findings.md 11.5). */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ArenaExit
{
	GENERATED_BODY()

	/** Where it is (PS1 units)... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Exit")
	int32 X = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Exit")
	int32 Y = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Exit")
	int32 Z = 0;

	/** ...and at which side of the area: one leaves by walking, or by being thrown, that way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Exit")
	ESD2RingSide Side = ESD2RingSide::Near;

	/** Where it leads. The men come in there in front of the first exit that leads back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Exit")
	TSoftObjectPtr<USD2ArenaData> LeadsTo;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Exit")
	ESD2ExitNeeds Needs = ESD2ExitNeeds::Nothing;

	/** Only in a match that belongs to this arena (the HomeArena of the area it began in); empty: in every match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Exit")
	TSoftObjectPtr<USD2ArenaData> OnlyFromHome;

	/** They come in there on the middle line (x = 0) instead of in front of that exit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Exit")
	bool bToTheMiddle = false;
};

/** The arrows on the floor at an exit: how they look and move (FUN_80031890, FUN_800315D4). */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ExitArrowLook
{
	GENERATED_BODY()

	/** It gets the colour as "Colour", and how it is sorted as "DepthSorted" and "Bias". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrow")
	TSoftObjectPtr<UMaterialInterface> Material;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrow")
	FColor Colour = FColor::White;

	/** Half its width and its length (PS1 units)... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrow", meta=(ClampMin=0))
	int32 HalfWidth = 500;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrow", meta=(ClampMin=0))
	int32 Length = 1000;

	/** ...how far it moves out of the exit in a frame, and for how many frames it is there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrow")
	int32 Speed = 40;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrow", meta=(ClampMin=1))
	int32 Frames = 16;

	/** It covers whatever is less than this nearer to the camera (PS1 units); 0 = the arena only, and that everywhere. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrow", meta=(ClampMin=0))
	int32 Covers = 0;

	/** Its trail: on every frame a wider arrow stays behind for so many frames, grows and fades. 0 = it has none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrow", meta=(ClampMin=0))
	int32 TrailFrames = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrow", meta=(EditCondition="TrailFrames > 0"))
	FColor TrailColour = FColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrow", meta=(EditCondition="TrailFrames > 0"))
	int32 TrailHalfWidth = 600;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrow", meta=(EditCondition="TrailFrames > 0"))
	int32 TrailGrows = 16;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrow", meta=(EditCondition="TrailFrames > 0"))
	int32 TrailBehind = 150;
};

/** How the exits work, the same in every arena (FUN_80031C64, FUN_80031E10, FUN_80017A40). */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ExitRules
{
	GENERATED_BODY()

	/** A man is at an exit when he is nearer to it than this, along x and along z (PS1 units). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Exits", meta=(ClampMin=0))
	int32 Reach = 1500;

	/** It opens when two men have been there for more than so many frames... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Exits", meta=(ClampMin=0))
	int32 OpensForTwo = 60;

	/** ...or one of them for more than this. When nobody is there any more, or somebody is pinned, it closes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Exits", meta=(ClampMin=0))
	int32 OpensForOne = 150;

	/** When it has been open for more than so many frames, a man there who goes that way takes everybody with him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Exits", meta=(ClampMin=0))
	int32 LeavesAfter = 15;

	/** There is a new arrow every so many frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Exits", meta=(ClampMin=1))
	int32 ArrowEvery = 25;

	/** The arrows of an open exit, and of one that is still closed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Exits")
	FSD2ExitArrowLook Open;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Exits")
	FSD2ExitArrowLook Closed;

	/** They come in this far in front of the exit that leads back: one at the near or the far side... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Exits")
	int32 InFrontDeep = 1200;

	/** ...and one at the left or the right side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Exits")
	int32 InFrontWide = 1500;

	/** Where each man stands then, seen from there (x, z), by his place in the match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Exits")
	TArray<FIntPoint> Spots = { FIntPoint(-1000, 800), FIntPoint(1000, 800), FIntPoint(-1000, -800), FIntPoint(1000, -800) };

	/** The screen goes black for so many pictures (60 a second) before NOW LOADING comes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Exits", meta=(ClampMin=0))
	int32 BlackPictures = 30;
};

// ------------------------------------------------------------------------------------------------------------ the area

/** How a computer player gets from one part of an area to another: straight, or which way he goes first. */
UENUM(BlueprintType)
enum class ESD2CpuWay : uint8
{
	/** Nothing is in the way. */
	Straight,
	WalkDown,
	WalkDownLeft,
	WalkLeft,
	WalkUpLeft,
	WalkUp,
	WalkUpRight,
	WalkRight,
	WalkDownRight,
	RunDown,
	RunDownLeft,
	RunLeft,
	RunUpLeft,
	RunUp,
	RunUpRight,
	RunRight,
	RunDownRight,
};

/** A part of the computer players' map of an area (RE/arena_findings.md 11.6). The first one a point is in counts. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ArenaRegion
{
	GENERATED_BODY()

	/** From here to here along x and along z (PS1 units, both included). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Map")
	int32 MinX = MIN_int16;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Map")
	int32 MaxX = MAX_int16;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Map")
	int32 MinZ = MIN_int16;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Map")
	int32 MaxZ = MAX_int16;

	/** The way from here to each part of the map, in the order of the list. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Map")
	TArray<ESD2CpuWay> Ways;

	bool Contains(int32 X, int32 Z) const { return X >= MinX && X <= MaxX && Z >= MinZ && Z <= MaxZ; }
};

/** The corner a computer referee goes to, away from the two men he watches, when the second one is nearest to... */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2RefereeCorners
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Referee")
	ESD2Corner NearLeft = ESD2Corner::FarRight;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Referee")
	ESD2Corner FarLeft = ESD2Corner::FarRight;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Referee")
	ESD2Corner FarRight = ESD2Corner::FarRight;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Referee")
	ESD2Corner NearRight = ESD2Corner::FarRight;

	ESD2Corner For(int32 Corner) const
	{
		const ESD2Corner All[4] = { NearLeft, FarLeft, FarRight, NearRight };
		return All[Corner & 3];
	}
};

/** A part of the arena's model that lies above the floor everybody walks on: the ramp. SmackDown! 2 draws the men over it, whatever is
 *  higher; here who or what is there is shown on top of it. It changes nothing in the match. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2RaisedFloor
{
	GENERATED_BODY()

	/** From here to here along x and along z (PS1 units). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Floor")
	int32 MinX = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Floor")
	int32 MaxX = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Floor")
	int32 MinZ = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Floor")
	int32 MaxZ = 0;

	/** So much higher (PS1 units) at the end that is nearer to the camera, and at the far one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Floor")
	int32 NearHeight = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Floor")
	int32 FarHeight = 0;

	bool Contains(double X, double Z) const { return X >= MinX && X <= MaxX && Z >= MinZ && Z <= MaxZ; }
	double HeightAt(double Z) const { return MaxZ > MinZ ? FMath::Lerp((double)NearHeight, (double)FarHeight, (Z - MinZ) / (MaxZ - MinZ)) : NearHeight; }
};

// ------------------------------------------------------------------------------------------------------------ what is in it

/** Something in an area that does something during a match (FUN_80034454). */
UENUM(BlueprintType)
enum class ESD2StageObjectKind : uint8
{
	/** A spot of a wall: a man who is thrown into it shakes something off, or sets something off. */
	Wall,
	/** A wall that breaks when a man is thrown into it, once in a match: the arena's second BreakablePoses. An exit can wait for it. */
	WeakWall,
	/** An oven: it flares up when a man is thrown into it. */
	Oven,
	/** Steam comes out now and then. */
	Steam,
	/** Something drives through now and then. */
	Traffic,
	/** A fan on the ceiling. */
	Fan,
	Fountain,
	Shower,
};

/** A wait of a random length. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2RandomWait
{
	GENERATED_BODY()

	/** At least so many frames, */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wait", meta=(ClampMin=0))
	int32 Least = 30;

	/** and this many times a random number from 0 to 255 more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wait", meta=(ClampMin=0))
	int32 Spread = 1;
};

/** Flashes all over a kitchen range: what some ovens set off beside their flames. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2OvenFlashes
{
	GENERATED_BODY()

	/** For how many frames it flashes, 0 = never... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flashes", meta=(ClampMin=0))
	int32 Frames = 0;

	/** ...in each frame of the first ones, then in every other one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flashes", meta=(ClampMin=0))
	int32 WildFrames = 16;

	/** One time in so many nothing comes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flashes", meta=(ClampMin=1))
	int32 FailsOneIn = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flashes")
	FSD2SoundCue Sound;

	/** What is seen of it, */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flashes")
	TSoftObjectPtr<UNiagaraSystem> Effect;

	/** and where in the arena (PS1 units, y points down). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flashes")
	FIntVector At = FIntVector::ZeroValue;
};

/** One of an area's objects. What it needs beside its place depends on its kind. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ArenaStageObject
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Object")
	ESD2StageObjectKind Kind = ESD2StageObjectKind::Wall;

	/** Where it is (PS1 units, y points down); what comes off a wall falls from here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Object")
	int32 X = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Object")
	int32 Y = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Object")
	int32 Z = 0;

	/** A wall, an oven: the way a man has to look when he crashes into it. Steam: the way it goes. (4096 = a full turn, 0 = towards the camera) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Object", meta=(EditConditionHides,
		EditCondition="Kind == ESD2StageObjectKind::Wall || Kind == ESD2StageObjectKind::WeakWall || Kind == ESD2StageObjectKind::Oven || Kind == ESD2StageObjectKind::Steam"))
	int32 Facing = 0;

	/** He has to be nearer than this. The fountain runs low while somebody is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Object", meta=(ClampMin=0, EditConditionHides,
		EditCondition="Kind == ESD2StageObjectKind::Wall || Kind == ESD2StageObjectKind::WeakWall || Kind == ESD2StageObjectKind::Oven || Kind == ESD2StageObjectKind::Fountain"))
	int32 Range = 1000;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Object", meta=(EditConditionHides,
		EditCondition="Kind == ESD2StageObjectKind::Wall || Kind == ESD2StageObjectKind::WeakWall || Kind == ESD2StageObjectKind::Oven || Kind == ESD2StageObjectKind::Steam"))
	FSD2SoundCue Sound;

	/** What comes off the wall, what drives by, or the fan, by item number. One of them each time, all as likely. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Object", meta=(EditConditionHides,
		EditCondition="Kind == ESD2StageObjectKind::Wall || Kind == ESD2StageObjectKind::Traffic || Kind == ESD2StageObjectKind::Fan"))
	TArray<int32> Items;

	/** A place among the arena's things. Wall: the thing there breaks, -1 = none. Traffic: the one the car takes while it is there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Object", meta=(ClampMin=-1, EditConditionHides,
		EditCondition="Kind == ESD2StageObjectKind::Wall || Kind == ESD2StageObjectKind::Traffic"))
	int32 Slot = -1;

	/** The jukebox: it changes the music of the match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Object", meta=(EditConditionHides, EditCondition="Kind == ESD2StageObjectKind::Wall"))
	bool bNextMusic = false;

	/** The first steam or car comes after this... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Object", meta=(EditConditionHides,
		EditCondition="Kind == ESD2StageObjectKind::Steam || Kind == ESD2StageObjectKind::Traffic"))
	FSD2RandomWait First;

	/** ...and the next one after this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Object", meta=(EditConditionHides,
		EditCondition="Kind == ESD2StageObjectKind::Steam || Kind == ESD2StageObjectKind::Traffic"))
	FSD2RandomWait Then;

	/** What is seen of it: the flames, the steam, the water. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Object", meta=(EditConditionHides,
		EditCondition="Kind == ESD2StageObjectKind::Oven || Kind == ESD2StageObjectKind::Steam || Kind == ESD2StageObjectKind::Fountain || Kind == ESD2StageObjectKind::Shower"))
	TSoftObjectPtr<UNiagaraSystem> Effect;

	/** Steam: the puffs of one cloud. Water: the drops of a frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Object", meta=(ClampMin=0, EditConditionHides,
		EditCondition="Kind == ESD2StageObjectKind::Steam || Kind == ESD2StageObjectKind::Fountain || Kind == ESD2StageObjectKind::Shower"))
	int32 Amount = 0;

	/** An oven burns, a drop of a shower falls, and the fountain rests before it changes, for so many frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Object", meta=(ClampMin=0, EditConditionHides,
		EditCondition="Kind == ESD2StageObjectKind::Oven || Kind == ESD2StageObjectKind::Fountain || Kind == ESD2StageObjectKind::Shower"))
	int32 Frames = 30;

	/** The light of the flames: one of these each frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Object", meta=(EditConditionHides, EditCondition="Kind == ESD2StageObjectKind::Oven"))
	TArray<FColor> Light;

	/** Sparks fly every so many frames while it burns, 0 = never... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Object", meta=(ClampMin=0, EditConditionHides, EditCondition="Kind == ESD2StageObjectKind::Oven"))
	int32 SparksEvery = 0;

	/** ...from here, seen from the oven (x, y, z). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Object", meta=(EditConditionHides, EditCondition="Kind == ESD2StageObjectKind::Oven"))
	FIntVector SparksAt = FIntVector::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Object", meta=(EditConditionHides, EditCondition="Kind == ESD2StageObjectKind::Oven"))
	FSD2OvenFlashes Flashes;

	/** How far the fan turns in a frame (4096 = a full turn). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Object", meta=(EditConditionHides, EditCondition="Kind == ESD2StageObjectKind::Fan"))
	int32 Turns = 16;

	/** How fast the water of the fountain goes up, and how fast while somebody is near. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Object", meta=(EditConditionHides, EditCondition="Kind == ESD2StageObjectKind::Fountain"))
	int32 High = 300;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Object", meta=(EditConditionHides, EditCondition="Kind == ESD2StageObjectKind::Fountain"))
	int32 Low = 200;

	/** The drops of a frame with more than two men in the match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Object", meta=(ClampMin=0, EditConditionHides, EditCondition="Kind == ESD2StageObjectKind::Shower"))
	int32 AmountInACrowd = 0;

	/** The fountain runs on every so many frames only with more than two men in the match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Object", meta=(ClampMin=1, EditConditionHides, EditCondition="Kind == ESD2StageObjectKind::Fountain"))
	int32 EveryInACrowd = 1;

	/** Streaks of water a drop is drawn with. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Object", meta=(ClampMin=1, EditConditionHides,
		EditCondition="Kind == ESD2StageObjectKind::Fountain || Kind == ESD2StageObjectKind::Shower"))
	int32 Streaks = 3;

	/** The second shower head is this far to the right of the first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Object", meta=(EditConditionHides, EditCondition="Kind == ESD2StageObjectKind::Shower"))
	int32 SecondHead = 0;
};

// ------------------------------------------------------------------------------------------------------------ what all arenas share

/** How the ring gives: ropes, turnbuckles, mat and the cloth round it. A swing of 65536 is once to and fro. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2RingMovement
{
	GENERATED_BODY()

	/** How fast a rope swings, give or take 4 every frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	int32 RopeSpeed = 128;

	/** So many half swings until it is at rest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	int32 RopeSwings = 120;

	/** What a half swing leaves of it in 128: the first five, the others. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	TArray<int32> RopeKeeps = { 100, 124 };

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	int32 TurnbuckleSpeed = 128;

	/** What a half swing leaves of it in 32. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	int32 TurnbuckleKeeps = 25;

	/** How far a crash plucks every rope: a hard one, the hardest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement", meta=(ClampMin=0))
	TArray<int32> Plucked = { 100, 200 };

	/** The least strength of a crash that does. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	int32 PluckedFrom = 2;

	/** The mat goes up and down for so long ... Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement", meta=(ClampMin=0))
	int32 Bounces = 15;

	/** ... and the cloth flaps for so long ... Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement", meta=(ClampMin=0))
	int32 Flaps = 30;

	/** ... and so much longer for each step of the strength of the crash. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement", meta=(ClampMin=0))
	int32 LongerPerStrength = 5;

	/** The ripple in the cloth reaches the next row so much later. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement", meta=(ClampMin=0))
	int32 RippleDelay = 5;
};

/** Where things are in and round a ring: how far from its middle, straight toward the side they are about. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2RingPlaces
{
	GENERATED_BODY()

	/** The ropes. Where two of them meet is the corner. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places", meta=(ClampMin=0))
	int32 Ropes = 2880;

	/** How high they hang: the lowest, the middle one, the top rope (down is positive, the floor 0). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places")
	TArray<int32> RopeHeights = { -1540, -1960, -2380 };

	/** The turnbuckles. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places", meta=(ClampMin=0))
	int32 Turnbuckles = 3130;

	/** The edge of the mat, the posts, the walls of the cell. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places", meta=(ClampMin=0))
	int32 Edge = 3200;

	/** Half the width of the doors of the cell. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places", meta=(ClampMin=0))
	int32 CellDoor = 799;

	/** How far a man gets on the cell's roof; its doors. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places", meta=(ClampMin=0))
	int32 CellRoof = 3180;

	/** Farther out than this he is at the ropes, or at the edge of the cell's roof: he can go over, a blow from across the ring throws him into them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places", meta=(ClampMin=0))
	int32 AtTheRopes = 2200;

	/** Who starts to run with the ropes behind him, from here on, pushes himself off them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places", meta=(ClampMin=0))
	int32 PushesOff = 2001;

	/** Who runs to here with a thing in his hands goes over the ropes; on the cell's roof he teeters at the edge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places", meta=(ClampMin=0))
	int32 GoesOver = 2401;

	/** A strike out of the charge farther out than this is a dive through the ropes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places", meta=(ClampMin=0))
	int32 DivesThrough = 1400;

	/** Who strikes as he comes off the ropes does it from here at most. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places", meta=(ClampMin=0))
	int32 StrikesFrom = 3150;

	/** A part of a pinned man that is farther out than this is under the ropes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places", meta=(ClampMin=0))
	int32 RopeBreak = 2980;

	/** Who is knocked back past this lands on the floor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places", meta=(ClampMin=0))
	int32 FallsOut = 3000;

	/** From here on he can dive off the cell's roof ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places", meta=(ClampMin=0))
	int32 DivesDownFrom = 2750;

	/** ... when that far ahead of him is past the edge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places", meta=(ClampMin=0))
	int32 DivesDown = 1000;

	/** From the floor, no farther out than this, somebody can reach into the ring ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places", meta=(ClampMin=0))
	int32 ReachesInFrom = 4100;

	/** ... in under the ropes when he is no farther along them than this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places", meta=(ClampMin=0))
	int32 ReachesInBeside = 2699;

	/** A whip farther out than this goes into the barricade ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places", meta=(ClampMin=0))
	int32 Barricade = 5700;

	/** ... when it is no farther along it than this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places", meta=(ClampMin=0))
	int32 BarricadeWide = 4199;

	/** A thing no farther out than this comes down on the mat ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places", meta=(ClampMin=0))
	int32 ThingOnTheMat = 3199;

	/** ... and so far out it still flies over the ropes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places", meta=(ClampMin=0))
	int32 ThingOverTheRopes = 4199;

	/** Where a motion puts him: at the ropes, on the floor, at the barricade. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places", meta=(ClampMin=0))
	TArray<int32> Lines = { 2280, 4000, 5700 };

	/** Beside the corner at the ropes: so far along them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places", meta=(ClampMin=0))
	int32 LineBeside = 2200;

	/** Who climbs the cage hangs here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places", meta=(ClampMin=0))
	int32 OnTheCageWall = 2280;
};

namespace SD2
{
	/** the ring's places in play: DA_SD2_Arenas */
	PRJSD_API const FSD2RingPlaces& Places();
}

/** What the ring is made of. Mat, skirt and ropes get their pictures from the arena and from the chosen mat. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2RingParts
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ring")
	TSoftObjectPtr<UStaticMesh> Posts;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ring")
	TSoftObjectPtr<UStaticMesh> Mat;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ring")
	TSoftObjectPtr<UStaticMesh> Turnbuckle;

	/** The materials of the parts that move and are built by the game: the picture is their "Tex". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ring")
	TSoftObjectPtr<UMaterialInterface> Ropes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ring")
	TSoftObjectPtr<UMaterialInterface> Skirt;
};

/** How the screens in the arenas run: the titantron, the TV sets on the walls and those that fell off. All of them show the match. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ScreenRules
{
	GENERATED_BODY()

	/** They show the last picture of the match, with so many lines of it. (SD2 had the 240 of its own screen for the big ones, 32 for a TV set.) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens", meta=(ClampMin=16, ClampMax=4320))
	int32 Lines = 1080;

	/** The big ones are drawn this much farther away than they are (0.02 = 2 percent), at the same place of the picture: their frames cover them,
	 *  also where they reach a little behind them. (SD2 draws the walls in the back first, then the screens, then all the rest.) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens", meta=(ClampMin=0))
	float Behind = 0.02f;

	/** The pictures of the TV sets lie in the plane of the sets' fronts and are drawn this much nearer, at the same place, too. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens", meta=(ClampMin=0))
	float InFront = 0.005f;

	/** With the clock, the plates and everything else that is drawn over it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens")
	bool bShowTheHud = true;

	/** They flicker: in each frame a picture is this bright or that (1 = as it is). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens", meta=(ClampMin=0))
	float Dark = 0.625f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens", meta=(ClampMin=0))
	float Bright = 0.75f;

	/** A TV set on a wall shows its picture for so many frames, */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens", meta=(ClampMin=0))
	int32 OnAtLeast = 30;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens", meta=(ClampMin=0))
	int32 OnAtMost = 157;

	/** then none for so many at most. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens", meta=(ClampMin=0))
	int32 OffAtMost = 60;

	/** It comes back sooner when a number below this, drawn in each frame, is that of its dark frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens", meta=(ClampMin=1))
	int32 OffDrawnBelow = 64;
};

/** Materials for what gets its picture while the game runs (their parameter "Tex"). */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ArenaMaterials
{
	GENERATED_BODY()

	/** The titantron and the TV sets; "Brightness" flickers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Materials")
	TSoftObjectPtr<UMaterialInterface> Screens;

	/** Whatever looks just like its picture, no matter what light falls on it: the signs in the crowd, some things. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Materials")
	TSoftObjectPtr<UMaterialInterface> Unlit;

	/** In place of Unreal's tone mapper: every picture looks as it is ("Gain" = how bright all of it is, "Behind" = what is seen where nothing is). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Materials")
	TSoftObjectPtr<UMaterialInterface> Tonemap;

	/** Lays everything that is see-through over the picture as the PlayStation does: it adds or averages the colours one sees, where
	 *  Unreal would add up light. (A post-process material of the kind "Translucency After DOF".) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Materials")
	TSoftObjectPtr<UMaterialInterface> SeeThrough;

	/** The light, for the materials of men, things, floor and ring (USD2ModelLight keeps it up to date, with the flicker). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Materials")
	TSoftObjectPtr<UMaterialParameterCollection> Light;
};
