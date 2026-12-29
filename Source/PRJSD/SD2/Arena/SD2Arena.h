// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SD2/Arena/SD2ArenaTypes.h"
#include "SD2Arena.generated.h"

class UBoxComponent;
class UArrowComponent;
class USphereComponent;

/** What a boundary volume does to a wrestler's body (the game's arena list record types) */
UENUM(BlueprintType)
enum class ESD2BoundaryKind : uint8
{
	/** wrestlers on the floor stay inside the box (type 0) */
	KeepInside,
	/** wrestlers on the floor are pushed out of the box (type 1: walls, barricades, the entrance way) */
	KeepOutside,
	/** wrestlers on the floor stay on the side the volume faces (type 2: the cut corners) */
	Wall,
	/** the solid ring apron for wrestlers on the floor (moves through the ropes ignore it) */
	Apron,
};

/** One boundary in game units (PS1: x, z on the floor) */
struct FSD2Boundary
{
	ESD2BoundaryKind Kind = ESD2BoundaryKind::KeepOutside;
	int32 X0 = 0, Z0 = 0, X1 = 0, Z1 = 0;   // box (or the wall's point in X0 / Z0)
	int32 Angle = 0;                         // wall: 12-bit direction of the kept side
	/** the result a solid box (type 1) reports: res161 = type word >> 8 (0 -> 1; ids >= 3 are the backstage ledges), or
	 *  res160 = 1 when the type word has flag 0x10 */
	uint8 Id = 1;
	bool bApronFlag = false;

	/** FUN_80036380, one record: it is tested against the point where it stood, and its push REPLACES that axis of P (a later record
	 *  overrides an earlier one). Wall: the number of the wall that pushed; Apron: 1 when it was the solid ring */
	void Push(const FVector& C, FIntVector& P, uint8& Wall, uint8& Apron) const;
};

/** A climb spot out of the lower level (FUN_80033734, table 0x80085EB0): {x, z, w, d} (exclusive) and the facing of the climb */
struct FSD2ClimbRegion
{
	int32 X = 0, Z = 0, W = 0, D = 0, Facing = 0;
	bool Contains(double PX, double PZ) const;
};

/** An immovable collision sphere of a placed prop (ring steps, announce tables), game units (y up negative) */
struct FSD2Obstacle
{
	FVector Center = FVector::ZeroVector;
	int32 Radius = 0;
};

/** The part of an area that lies lower than the rest of it (stages 3 and 4, FUN_80036A84 / FUN_80045938): there a body is at location 3 */
struct FSD2LowerLevel
{
	/** it is where |x| is at least this and z is less than this; how deep it is */
	int32 FromX = 0, BeforeZ = 0, Depth = 0;
	/** what holds a body on the upper level that is in the air (flag 0x1000), instead of the area's own list */
	TArray<FSD2Boundary> OverTheEdge;
	/** down there, for x < 0 and x >= 0; the same for a body in the air */
	TArray<FSD2Boundary> Sides[2], SidesInTheAir[2];
	/** the ledge: who stands there can dive down (|x|, z) */
	FInt32Interval LedgeX, LedgeZ;
	/** the climb spots back up (FUN_80033734) */
	TArray<FSD2ClimbRegion> WaysUp;
};

/**
 *  The match area the wrestler logic collides with: made from the arena's data asset (USD2ArenaData::MakeArena). A level can have its
 *  own floor instead (ASD2BoundaryVolume actors placed in it).
 */
struct FSD2Arena
{
	/** the boundaries of the floor: round the ring, or of the whole area when there is none (FUN_800368D0, FUN_80036A84 / FUN_80036B58) */
	TArray<FSD2Boundary> Floor;
	FSD2Boundary Apron;

	/** prop spheres in the body-push list (flag 0x400000: they push wrestlers, nothing pushes them) */
	TArray<FSD2Obstacle> Obstacles;

	bool bHasRing = true;
	TOptional<FSD2LowerLevel> Lower;

	/** half the width of the announcers' place in the barricade on the camera's side, and of the aisle's in the one on the far side: nobody
	 *  is thrown into the barricade there. -1 = the barricade runs straight on */
	int32 TablePlace = -1, AislePlace = -1;

	/** where the picture's floor is higher than this one (only for what is shown: ShownAbove) */
	TArray<FSD2RaisedFloor> Raised;

	bool IsBackstage() const { return !bHasRing; }

	/** how much higher somebody or something at (x, z) is shown than it is (PS1 units) */
	double ShownAbove(double X, double Z) const;

	/** FUN_80036A84 / FUN_80036B58: the list a backstage sphere at x is tested against (null = none) */
	const TArray<FSD2Boundary>* SelectList(uint8 Location, uint32 Flags, double X) const;

	/** FUN_80045938 for a backstage stage from the root (x, z): 3 on its lower level, else 2 */
	uint8 BackstageLocation(double X, double Z) const;

	/** the first arena of the catalog, for whoever has none */
	static const FSD2Arena& Default();

	/** Takes the floor somebody placed in the level itself, if there is one: its boundary and obstacle volumes instead of the arena's own */
	bool TakeFromWorld(const UWorld* World);
};

/** Presentation: how many cm higher than it is somebody or something is shown (FSD2Arena::ShownAbove). A slope is followed exactly, a step
 *  up or down is taken smoothly */
struct FSD2ShownHeight
{
	/** a game frame is over: that high now */
	void Frame(double Now);
	/** what to show between the last two game frames */
	float Show(float Alpha, float DeltaSeconds);
	/** he or it has been put somewhere else: there is no step to take, the next frame's height counts at once */
	void Cut();

private:
	float From = 0.0f, To = 0.0f, Step = 0.0f;
	bool bSet = false;
};

/**
 *  A boundary of the match area, placed and sized in the level. The box is shown in the editor; the logic
 *  reads it once at match start (FSD2Arena). Walls keep wrestlers on the side the arrow points to.
 */
UCLASS()
class ASD2BoundaryVolume : public AActor
{
	GENERATED_BODY()

public:

	ASD2BoundaryVolume();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SD2")
	TObjectPtr<UBoxComponent> Box;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SD2")
	TObjectPtr<UArrowComponent> Arrow;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="SD2")
	ESD2BoundaryKind Kind = ESD2BoundaryKind::KeepOutside;

	/** the number a man who runs into it gets (KeepOutside: 1 = a wall, 3..7 = the edges of a lower level) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="SD2")
	int32 Id = 1;

	/** it counts as the ring's apron, not as a wall (KeepOutside) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="SD2")
	bool bApronFlag = false;

	/** The logic form in game units */
	FSD2Boundary ToBoundary() const;

	/** Places this volume to match a boundary in game units */
	void FromBoundary(const FSD2Boundary& B);

	/** Spawns volumes for the floor of an arena, to look at it in the running level: the boundaries, the apron, the obstacles */
	static TArray<AActor*> SpawnArena(UWorld* World, const FSD2Arena& Arena);
};

/**
 *  A solid prop's collision sphere, placed in the level (the game gives each placed prop immovable spheres in
 *  the wrestlers' body-push list: the ring steps one of r560, each announce-table half three of r480).
 */
UCLASS()
class ASD2ObstacleVolume : public AActor
{
	GENERATED_BODY()

public:

	ASD2ObstacleVolume();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SD2")
	TObjectPtr<USphereComponent> Sphere;

	FSD2Obstacle ToObstacle() const;
	void FromObstacle(const FSD2Obstacle& O);
};
