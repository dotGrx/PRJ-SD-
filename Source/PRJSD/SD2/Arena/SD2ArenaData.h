// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Arena/SD2Arena.h"
#include "SD2/Arena/SD2ArenaTypes.h"
#include "SD2/Core/SD2Codes.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2/Data/SD2ThingData.h"
#include "SD2/Match/SD2Arrival.h"
#include "SD2ArenaData.generated.h"

class UStaticMesh;
class UTexture2D;
struct FSD2MatchRules;

/** The part of SD2's light set a real light stands for: entrances and the arena's flicker change that part's colour and strength */
UENUM(BlueprintType)
enum class ESD2LightPart : uint8
{
	/** the key light from the camera's side */
	KeyFront,
	/** the key light from behind */
	KeyBack,
	/** the weak light from below */
	Fill
};

/** One lamp of an arena. How bright something looks is SD2's own sum, with the arena's light set (USD2ModelLight); a lamp decides how much of it
 *  goes where something stands in its way: the shadows are Unreal's. */
USTRUCT(BlueprintType)
struct FSD2ArenaLight
{
	GENERATED_BODY()

	/** whose colour and strength it has */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="SD2")
	ESD2LightPart Part = ESD2LightPart::KeyFront;

	/** how much of that strength */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="SD2", meta=(ClampMin=0))
	float Share = 1.0f;

	/** where it hangs, seen from the ring: degrees round it from the camera's side (90 = the camera's left) ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="SD2", meta=(Units="Degrees"))
	float Side = 0.0f;

	/** ... and degrees above the floor (90 = straight above, below 0 = from under it) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="SD2", meta=(Units="Degrees", ClampMin=-90, ClampMax=90))
	float Height = 45.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="SD2")
	bool bShadows = true;

	/** how big the lamp looks from the ring: a shadow is sharp where a man touches the mat and gets softer with the distance, the
	 *  more so the bigger the lamp */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="SD2", meta=(Units="Degrees", ClampMin=0, ClampMax=20))
	float Softness = 3.0f;
};

/** What a part of an arena's light set shines with */
USTRUCT(BlueprintType)
struct FSD2ArenaLightColour
{
	GENERATED_BODY()

	/** 1 = a man who faces the light looks as his picture does */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Light")
	FLinearColor Colour = FLinearColor::White;

	/** times this */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Light", meta=(ClampMin=0))
	float Strength = 1.0f;

	/** where SD2's own light comes from (X away from the camera's side, Y right, Z up). The real lamps hang elsewhere; what no lamp can
	 *  light, because one looks through it (water, steam, flames, glass), is lit from here (M_SD2_PropSemi). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Light")
	FVector From = FVector::UpVector;
};

/** One boundary: a box that keeps the men in or out, or a wall they stay on one side of (PS1 units) */
USTRUCT(BlueprintType)
struct FSD2ArenaBoundary
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	ESD2BoundaryKind Kind = ESD2BoundaryKind::KeepOutside;

	/** box min / max (x, z), or the wall's point in X0 / Z0 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	int32 X0 = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	int32 Z0 = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	int32 X1 = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	int32 Z1 = 0;

	/** wall: 12-bit direction of the kept side */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	int32 Angle = 0;

	/** solid box: the number a man who runs into it gets (1 = a wall, 3..7 = the edges of the lower level) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	int32 Id = 1;

	/** solid box: it counts as the ring's apron, not as a wall */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	bool bApronFlag = false;

	FSD2Boundary ToBoundary() const;
};

/** Where a man who runs into the wall of the lower level climbs out of it (table 0x80085EB0, FUN_80033734) */
USTRUCT(BlueprintType)
struct FSD2ArenaClimbRegion
{
	GENERATED_BODY()

	/** its place on the floor, and how far it goes from there (PS1 units) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int32 X = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int32 Z = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int32 W = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int32 D = 0;
	/** the way he climbs (4096 = a full turn) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int32 Facing = 0;
};

/** What holds the men in on one side of the lower level */
USTRUCT(BlueprintType)
struct FSD2ArenaLowerSide
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lower Level")
	TArray<FSD2ArenaBoundary> Boundaries;

	/** ...and instead of these for somebody who is thrown or falls */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lower Level")
	TArray<FSD2ArenaBoundary> InTheAir;
};

/** The part of an area that lies lower than the rest of it: on both sides of the entrance way (RE/arena_findings.md 11.2) */
USTRUCT(BlueprintType)
struct FSD2ArenaLowerLevel
{
	GENERATED_BODY()

	/** It begins this far from the middle on both sides (PS1 x)... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lower Level")
	int32 FromX = 1501;

	/** ...and is nearer to the camera than this (PS1 z). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lower Level")
	int32 BeforeZ = -3000;

	/** How much lower it is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lower Level", meta=(ClampMin=0))
	int32 Depth = 1200;

	/** On the upper level: these hold somebody in who is thrown or falls over the edge, instead of the area's Boundaries. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lower Level")
	TArray<FSD2ArenaBoundary> OverTheEdge;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lower Level")
	FSD2ArenaLowerSide Left;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lower Level")
	FSD2ArenaLowerSide Right;

	/** Who stands on the upper level between these can dive down to a man on the lower one: how far beside the middle, how far toward the far side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lower Level")
	FInt32Interval LedgeX = FInt32Interval(501, 6999);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lower Level")
	FInt32Interval LedgeZ = FInt32Interval(-6999, -2001);

	/** The ways out of it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lower Level")
	TArray<FSD2ArenaClimbRegion> WaysUp;
};

/** An item type's tables (FUN_800172A4: class 0x800102E4, collision {R, a, b, c} 0x80010348, sounds 0x800101B4 / 0x80010218) */
USTRUCT(BlueprintType)
struct FSD2ArenaItemType
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int32 Type = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int32 Class = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int32 R = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int32 A = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int32 B = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int32 C = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int32 HitSound = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int32 LandSound = 0;
	/** What of it hits a man; empty: the points of its class. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") FSD2ItemHitShape HitShape;
	/** What it does in a match. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") FSD2ThingRules Rules;
};

/** A placement as FUN_80033854 sets it up (after FUN_800172A4) */
USTRUCT(BlueprintType)
struct FSD2ArenaPropSetup
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int32 Type = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int32 X = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int32 Z = 0;
	/** 12-bit yaw (I+0xBA) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int32 Facing = 0;
	/** item slot DAT_80080668[n] */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int32 Slot = 0;
	/** I+0x19: 2 = backstage, 3 = in the pit (SD2Location) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int32 Location = SD2Location::Backstage;
	/** item motion: -1 fixed (bolted), 0x5DC resting, 0x5DD standing, 0x608 class 10 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int32 Motion = 0x5DC;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int32 Variant = 0;
	/** flags OR'd in (0x400000 immovable, 0x1000000 no collision) and AND'd (stage 8 0x14: & ~1) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int64 FlagsOr = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int64 FlagsAnd = 0xFFFFFFFF;
	/** how high its origin is (PS1, y down) and how far the model stands from it along its own x (I+0x64: 0x4E / 0x4F / 0x21) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int32 Height = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int32 ModelX = 0;
	/** I+0xB8 / I+0xBC model rotation x / z (12-bit) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int32 RotX = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int32 RotZ = 0;
	/** I+0x2F8 dismount angle (-1 = not set) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") int32 DismountAngle = -1;
	/** I+0x20C = 2: drawn unlit */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2") bool bUnlit = false;
};

/** A PS1 semi-transparent record of the venue (STP texels blend, the rest opaque), drawn in the translucency pass */
USTRUCT(BlueprintType)
struct FSD2ArenaSemiPart
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	TSoftObjectPtr<UStaticMesh> Mesh;

	/** translucent sort priority: the PS1 draw order (titantron video 0, then the fixed-order records by index, then
	 *  the depth-sorted ones; the flash stars are drawn last) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	int32 SortPriority = 1;
};

/** Other pictures of an area for some matches: a door that isn't boarded up any more, another show's posters (FUN_80034454) */
USTRUCT(BlueprintType)
struct FSD2ArenaVariant
{
	GENERATED_BODY()

	/** once the areas that are locked at first are unlocked... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Variant")
	bool bWhenUnlocked = false;

	/** ...or in matches that belong to this arena (see HomeArena) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Variant")
	TSoftObjectPtr<class USD2ArenaData> OnlyFromHome;

	/** what is shown then in place of a picture, by that picture's name */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Variant")
	TMap<FName, TSoftObjectPtr<UTexture2D>> Pictures;
};

/** One model of a stage's prop / item set (STG file 2 EMD Type, record Record) */
USTRUCT(BlueprintType)
struct FSD2ArenaPropMesh
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	int32 Type = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	int32 Record = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	TSoftObjectPtr<UStaticMesh> Mesh;
};

/**
 *  An arena with a ring, or one of the areas behind it (C2.PAC STG/00nn): everything ASD2Venue, ASD2Ring, FSD2Arena, the props and the
 *  computer players need of it. The number of an arena is its place in the catalog, and the value of ARENAS in the menus.
 *
 *  Scripts/sd2_import_arena.py makes the models and pictures from files/Arena/<nn>_<Name> and names them here; what the arena does comes
 *  from RE/tools/export_ue_data.py (kind "arenas"). RE/arena_findings.md.
 */
UCLASS(BlueprintType)
class PRJSD_API USD2ArenaData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	// ---------------------------------------------------------------------------------------------------- menus

	/** what ARENAS on the RULES screen calls it ("ARENA 1", ...) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus")
	FString MenuName;

	/** the picture ARENAS shows of it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus")
	TSoftObjectPtr<UTexture2D> MenuPicture;

	/** ARENAS offers it. Off for two areas that can only be reached through a door during a match (the shower room and the
	 *  boiler room, FUN_800BD15C) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus")
	bool bOffered = true;

	/** off: it must be unlocked first (kitchen and restaurant 2, DAT_80093886 & 1) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus")
	bool bUnlocked = true;

	// ---------------------------------------------------------------------------------------------------- match

	/** it has a ring; without one it is an area backstage, where they fight on the floor and whose pictures look as they are */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	bool bHasRing = true;

	/** Only scenes of the SEASON's stories are shown here (EVMT's stages 19 to 24): no match is ever held here, no menu knows it, and it needs none of
	 *  what only a match needs */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	bool bOnlyForScenes = false;

	/** The arena a match that started in this area belongs to: it goes back there for the winner's pose. Empty for an arena
	 *  with a ring */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match", meta=(EditCondition="!bHasRing"))
	TSoftObjectPtr<USD2ArenaData> HomeArena;

	/** where two men start along the depth of the area (PS1 units); 0 = in its middle */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match", meta=(EditCondition="!bHasRing"))
	int32 TwoMenStartZ = 0;

	/** how far the camera looks down while nobody is outside the ring */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match", meta=(Units="Degrees", ClampMin=0, ClampMax=90))
	float CameraPitch = 22.5f;

	/** somebody can come into the running match (FUN_80018BAC: not backstage)... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	bool bHasAisle = false;

	/** ...and starts from here */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match", meta=(EditCondition="bHasAisle"))
	FSD2AisleEnd AisleEnd;

	/** the ways out of it, for matches that may leave it, in the order in which the game goes through them */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	TArray<FSD2ArenaExit> Exits;

	// ---------------------------------------------------------------------------------------------------- boundaries

	/** what holds the men in: on the floor round the ring, or anywhere in an area. One after the other, a later one overrides an earlier one */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boundaries")
	TArray<FSD2ArenaBoundary> Boundaries;

	/** the ring itself, for somebody on the floor */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boundaries", meta=(EditCondition="bHasRing"))
	FSD2ArenaBoundary Apron;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boundaries")
	bool bHasLowerLevel = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boundaries", meta=(EditCondition="bHasLowerLevel"))
	FSD2ArenaLowerLevel LowerLevel;

	// ---------------------------------------------------------------------------------------------------- barricades

	/** The barricade on the camera's side (EMD 0x5A), with a place for the announcers' table... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Barricades")
	TSoftObjectPtr<UStaticMesh> Barricade;

	/** ...that is this wide to both sides of the middle (PS1 units): nobody is thrown into the barricade there. -1 = there is none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Barricades")
	int32 TablePlace = 4099;

	/** The place for the aisle in the barricade on the far side, in the same way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Barricades")
	int32 AislePlace = -1;

	/** The barricade of a tag match, which has no such table: straight, and nearer to the ring... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Barricades")
	TSoftObjectPtr<UStaticMesh> BarricadeStraight;

	/** ...so that the floor ends here (PS1 z) instead of where the boundaries say. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Barricades")
	int32 StraightFloorEnd = -6500;

	// ---------------------------------------------------------------------------------------------------- objects

	/** what stands in it from the start: the ring steps and the announce table, the furniture backstage */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Objects")
	TArray<FSD2ArenaPropSetup> PropSetups;

	/** the item tables of every type it places or gives */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Objects")
	TArray<FSD2ArenaItemType> ItemTypes;

	/** what does something during a match: walls something comes off, ovens, steam, traffic, water, in the order the game goes through them */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Objects", meta=(TitleProperty="Kind"))
	TArray<FSD2ArenaStageObject> StageObjects;

	/** its own models of things (STG file 2, local space, floor at 0): Type = EMD id, Record */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Objects")
	TArray<FSD2ArenaPropMesh> PropMeshes;

	// ---------------------------------------------------------------------------------------------------- computer players

	/** Their map of it: parts of the floor and the way from each to every other. Empty = nothing is in the way but the ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Computer Players")
	TArray<FSD2ArenaRegion> CpuMap;

	/** Where a computer referee stands here, by the corner his man is nearest to (near left, far left, far right, near right).
	 *  Empty = as everywhere (DA_SD2_AI). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Computer Players")
	TArray<FSD2RefereeCorners> RefereeCorners;

	// ---------------------------------------------------------------------------------------------------- look

	/** the unlit venue shell (every opaque record not at floor level); empty: there is nothing but the floor */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta=(MayBeEmpty))
	TSoftObjectPtr<UStaticMesh> Venue;

	/** floor-level records (floor, ramp, stage deck, barricades): part lit so the wrestlers' shadows fall on them */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UStaticMesh> VenueFloor;

	/** where that lies above the floor the men walk on: the ramp */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	TArray<FSD2RaisedFloor> RaisedFloor;

	/** the semi-transparent records, each its own mesh (stage 0: the crown, the truss flares) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	TArray<FSD2ArenaSemiPart> SemiParts;

	/** the live-video screen; empty = no titantron */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UStaticMesh> Titantron;

	/** something that moves with the first group of the crowd, by pose (EMD 0x6E) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	TArray<TSoftObjectPtr<UStaticMesh>> AnimatedPoses;

	/** the weak wall (EMD 0x50): [0] whole, [1] broken through; empty = none */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	TArray<TSoftObjectPtr<UStaticMesh>> BreakablePoses;

	/** little TV screens (FUN_80035808, table 0x80085FE8), each shown while its own random timer runs... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	TArray<TSoftObjectPtr<UStaticMesh>> TvScreens;

	/** ...and where each one's timer starts (frames) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	TArray<int32> TvTimerInit;

	/** its ropes' picture from the top of a rope down to its underside: ROPE/000<stage> TIM #1 (the faces above), then #2 (the ones below) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta=(EditCondition="bHasRing"))
	TSoftObjectPtr<UTexture2D> RopeTexture;

	/** pictures that are others in some matches */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	TArray<FSD2ArenaVariant> Variants;

	// ---------------------------------------------------------------------------------------------------- crowd

	/** crowd group g (EMD 0x64 + g) pose p at [g * 3 + p]; missing groups are null */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crowd")
	TArray<TSoftObjectPtr<UStaticMesh>> Crowd;

	/** the signs they hold up: sign set e (EMD 0x96 + e) height h at [e * 3 + h]. Set e is for the man on place e % 4 of the match and
	 *  shows his signs (CrowdSigns of the wrestler); when nobody is there, those of the first man */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crowd")
	TArray<TSoftObjectPtr<UStaticMesh>> Signs;

	/** Signs of the arena itself: they are up for the first man until he brings his own, and again when the match comes back from
	 *  backstage. Three side by side; empty = it has none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crowd")
	TSoftObjectPtr<UTexture2D> CrowdSigns;

	/** people take pictures of the big moves: flashes and stars */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Crowd")
	bool bFlashes = true;

	// ---------------------------------------------------------------------------------------------------- lights

	/** the light set (table 0x80085990) that the lamps share out: from the camera's side, from behind, from below... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	FSD2ArenaLightColour KeyFront;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	FSD2ArenaLightColour KeyBack;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	FSD2ArenaLightColour Fill;

	/** ...and how much of the men is seen where no lamp shines on them (1 = as their picture) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	FLinearColor Ambient = FLinearColor(0.375f, 0.375f, 0.375f);

	/** this arena's own lamps; empty = the catalog's (USD2ArenaCatalog::Lights) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	TArray<FSD2ArenaLight> Lights;

	// ----------------------------------------------------------------------------------------------------

	/** Where a man is (W+0xA5) when the match starts here (0x80080934: in the ring, or on the floor of an area)... */
	uint8 StartsAt() const { return bHasRing ? SD2Location::Ring : SD2Location::Backstage; }
	/** ...and when it comes in here from somewhere else (0x800104E8: beside the ring) */
	uint8 ComesInAt() const { return bHasRing ? 1 : 2; }

	/** a tag match: there the barricade is the straight one */
	static bool IsBarricadeStraight(const FSD2MatchRules& Rules);

	/** the match area of this stage for a match with these rules */
	FSD2Arena MakeArena(const FSD2MatchRules& Rules) const;

	const FSD2ArenaItemType* FindItemType(int32 Type) const;
	/** the mesh of an item type / record from PropMeshes (null if the stage has none) */
	TSoftObjectPtr<UStaticMesh> FindPropMesh(int32 Type, int32 Record = 0) const;

	const FSD2ArenaLightColour& ColourOf(ESD2LightPart Part) const { return Part == ESD2LightPart::Fill ? Fill : Part == ESD2LightPart::KeyBack ? KeyBack : KeyFront; }

	/** the part of the computer players' map a point is in, INDEX_NONE without a map */
	int32 RegionOf(int32 X, int32 Z) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};

/** One ring skin of the MATS option (RING/00nn): the mat and the apron skirt textures */
USTRUCT(BlueprintType)
struct FSD2MatSkin
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	FString MenuName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	TSoftObjectPtr<UTexture2D> Mat;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	TSoftObjectPtr<UTexture2D> Skirt;

	/** the picture MATS shows of it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	TSoftObjectPtr<UTexture2D> MenuPicture;

	/** MATS on the RULES screen offers it. Off for the one SD2 has on the disc but in no menu */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SD2")
	bool bOffered = true;
};

/**
 *  Every arena and mat there is (/Game/SD2/Arenas/DA_SD2_Arenas), and what they all share: the ring's parts, the lamps, the exits' rules.
 *  Arenas[number], Mats[mat]: the RULES screen offers these, the match builds the chosen one.
 */
UCLASS(BlueprintType)
class PRJSD_API USD2ArenaCatalog : public USD2DataAsset
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arenas")
	TArray<TSoftObjectPtr<USD2ArenaData>> Arenas;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arenas", meta=(TitleProperty="MenuName"))
	TArray<FSD2MatSkin> Mats;

	/** what the locked ones (bUnlocked) are won with (USD2SeasonData::Extras), and the way to them from another area */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arenas")
	FName UnlockedBy;

	/** they are open */
	bool IsUnlocked() const;

	/** the pictures ARENAS and MATS show for RANDOM */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arenas")
	TSoftObjectPtr<UTexture2D> RandomArenaPicture;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arenas")
	TSoftObjectPtr<UTexture2D> RandomMatPicture;

	/** what every ring is made of */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shared Parts")
	FSD2RingParts Ring;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shared Parts")
	FSD2ArenaMaterials Materials;

	/** how it gives when somebody hits the ropes, a corner or the mat */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ring Movement", meta=(ShowOnlyInnerProperties))
	FSD2RingMovement Movement;

	/** where things are in and round it, for whatever a man does there */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ring Places", meta=(ShowOnlyInnerProperties))
	FSD2RingPlaces Places;

	/** how the titantron and the TV sets run */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shared Parts", meta=(ShowOnlyInnerProperties))
	FSD2ScreenRules Screens;

	/** how a match gets from one area to the next */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Exits", meta=(ShowOnlyInnerProperties))
	FSD2ExitRules ExitRules;

	/** the lamps of every arena that has none of its own */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	TArray<FSD2ArenaLight> Lights;

	/** how much stronger the lamps are than SD2's lights. Nothing looks brighter by it, a surface takes as much as it needs; but with too little
	 *  what hardly faces a lamp gets weak shadows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting", meta=(ClampMin=0))
	float LampStrength = 4.0f;

	/** in the shadow maps the men are this much thinner (cm) than one sees them: else the small folds between their few big faces lie in hard
	 *  shadows of their own */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting", meta=(ClampMin=0))
	float ThinnerInShadows = 2.0f;

	/** how near a man or a thing must be (along x and along z, PS1 units) for flames, an alarm or pyros to shine on him instead of one of his own
	 *  lights ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting", meta=(ClampMin=0))
	float GlowReach = 2500.0f;

	/** ... and how far their light goes: twice as bright as its colour right beside them, nothing from here on */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting", meta=(ClampMin=1))
	float GlowFades = 2048.0f;

	/** how bright the whole picture is (1 = everything as it was painted) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting", meta=(ClampMin=0))
	float Brightness = 1.0f;

	/** what one sees where there is nothing (with it SD2 fills the picture before it draws) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	FColor Behind = FColor(0, 0, 8);

	/** a glow around what is bright; SD2 has none */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting", meta=(ClampMin=0))
	float Bloom = 0.0f;

	/** Light that comes back from mat and floor onto whatever is near them (Lumen). SD2 has none: the shaded sides of the men get brighter by it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	bool bLightBounces = false;

	/** the lights waver: four waves added up, how far each goes in a frame (4096 = once round) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lighting")
	TArray<int32> Flicker = { 1, 4, 32, 100 };

	/** the game's catalog (DA_SD2_Game) */
	static const USD2ArenaCatalog* Get();

	bool HasArena(int32 Number) const { return Arenas.IsValidIndex(Number) && !Arenas[Number].IsNull(); }
	bool HasMat(int32 Mat) const { return Mats.IsValidIndex(Mat) && !Mats[Mat].Mat.IsNull(); }
	bool IsMatOffered(int32 Mat) const { return HasMat(Mat) && Mats[Mat].bOffered; }

	/** the arena's data (loaded), the first one's if there is no such arena */
	USD2ArenaData* LoadArena(int32 Number) const;
	/** the arena's data (loaded), null if there is no such arena */
	USD2ArenaData* FindArena(int32 Number) const { return HasArena(Number) ? LoadArena(Number) : nullptr; }
	/** which one it is, INDEX_NONE: none of them */
	int32 NumberOf(const TSoftObjectPtr<USD2ArenaData>& Arena) const { return Arena.IsNull() ? INDEX_NONE : Arenas.IndexOfByKey(Arena); }

	/** there is a ring: any match can be held there */
	bool HasRing(int32 Number) const;
	/** the menus offer it */
	bool IsOffered(int32 Number) const;
	/** what ARENAS = RANDOM becomes (FUN_800BD15C): any arena (or any with a ring), one that is not offered means the nearest
	 *  one before it that is */
	int32 PickRandom(bool bOnlyWithRing) const;
	/** what MATS = RANDOM becomes: any of those that are offered */
	int32 PickRandomMat() const;
	/** the arena with the ring that an area belongs to (itself, if it has one) */
	int32 HomeOf(int32 Number) const;

	/** the shared parts every match shows, and what it needs to change to another area */
	void GetMatchAssets(TArray<FSoftObjectPath>& Out) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
