// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Arena/SD2ArenaData.h"
#include "SD2/Arena/SD2Prop.h"
#include "SD2StageObjects.generated.h"

struct FSD2MatchRules;
struct FSD2Referee;
class UNiagaraComponent;
class UStaticMeshComponent;

/**
 *  Everything else FUN_80034454 builds in an area (USD2ArenaData::StageObjects), as one logic object among the things (no collision). It
 *  has its turn with the last steps, when the bodies have been pushed apart:
 *  * walls something comes off (FUN_800326D0 / FUN_80032888): a man who crashes into one there gets an item, made in the first free
 *    place 0..3, or something else happens: the jukebox plays the next GAME track, a thing breaks;
 *  * steam and traffic (the same functions, types 0xB and 0x1A) come by themselves now and then; a car drives through by its own rules
 *    (FSD2ThingRules::DrivesBy);
 *  * the weak wall (FUN_80033480 / FUN_80033510): a crash there breaks it for the rest of the match (DAT_80080E4C) and builds the
 *    area's exits again;
 *  * the ways out of a lower level (FUN_80033734): a man with a wall result in one of them, running -> 0x100 (carrying on the run 0x5E3
 *    -> 0x5EE), facing its way;
 *  * the ovens (FUN_80032F6C / FUN_8003308C): the flames, their light on the men, and all over the range some flashes; one of them is a sink
 *    and sprays water; the fans (FUN_80030940), the fountain and the showers.
 *  What is seen of the steam, the flames and the water is in the Niagara systems the arena's data name; here is when, where and how much -
 *  and every number SD2 draws for them, because its random table is the match's too.
 */
struct PRJSD_API FSD2StageObjects : public FSD2Prop
{
	FSD2StageObjects();
	/** the area is built, they all stand: their first numbers (FUN_80032768) */
	void Begin();
	virtual bool HasContact() const override { return false; }
	/** a fan is a thing like any other (FUN_80030940), only without a place */
	virtual int32 NumIdleContacts() const override;
	virtual void GameFrame(const TArray<FSD2Fighter*>& Fighters) override;
	virtual void LateStep() override;
	/** without the ways out of a lower level: everything that draws numbers */
	void TickObjects(const TArray<FSD2Fighter*>& Fighters);
	/** the drops of the showers: each is an object of its own, made after the men */
	virtual void LastStep() override { TickSpray(Men); }
	/** steam or traffic comes now, and its next time is drawn */
	void Comes(int32 Index);

	TArray<FSD2ArenaStageObject> Objects;

	/** the match's clock (0x8008BD90); without one the frames since the objects were built */
	const FSD2Referee* Referee = nullptr;
	/** the weak wall is broken through */
	bool bWallBroken = false;
	/** a man went out by an exit: nothing comes off a wall and nothing comes by itself any more until the next area is built (0x80080E40) */
	bool bLeaving = false;

	/** the game mode / actor hooks */
	TFunction<bool(int32 Type, const FVector& At)> SpawnItem;               // false = no free place 0..3
	TFunction<void(int32 Slot)> BreakSlot;                                  // the thing on that place gets its second model
	TFunction<void()> NextMusic;
	TFunction<bool(int32 Type, const FVector& At, int32 Slot)> SendVehicle; // false = the place is busy
	TFunction<void()> WallBroken;
	TFunction<void(int32 Index, int32 Pitch, int32 Yaw)> StartEffect;       // the steam (turned, 12-bit) and the ovens' flames
	TFunction<void(int32 Index)> StartFlashes;                              // the ovens' flashes; those that still come stop
	TFunction<void(const FVector& At, int32 Count)> OnSparks;               // the ovens'

	/** what an object remembers */
	struct FState
	{
		int32 Timer = 0;                         // steam and traffic: until the next; an oven burns for so long; the fountain: +0x18, it rests below 0
		bool bLow = false;                       // the fountain (+0x1A)
		int32 Flashing = 0;                      // an oven (+0x20): the frame its flashes are in, 0 = none
	};
	TArray<FState> State;

	/** what throws light on whoever is near this frame (FUN_8001D644: position, colour) */
	struct FPointLight { FVector P; FColor Colour; };
	TArray<FPointLight> Lights;

	/** the water of each object this frame: how many drops leave it and how fast they go up */
	struct FWater { int32 Drops = 0, Up = 0; };
	TArray<FWater> Water;

	/** the way of a shower's drop (FUN_8002F9DC / FUN_8002FB70): its first streak, 8.8 velocities. On a man it bursts */
	struct FDrop { FIntVector At = FIntVector::ZeroValue; int32 Of = 0, VX = 0, VZ = 0, Age = 0; };
	TArray<FDrop> Spray;
	/** how many of them fell this frame */
	int32 Falling = 0;
	/** the active wrestlers (DAT_8008BD08) as the logic counts them */
	int32 ActiveWrestlers = 2;
	TArray<FSD2Fighter*> Men;
	int32 FrameCount = 0;

protected:
	/** FUN_8002F504: the wrestler crashes into the wall there (0x298 frame 1, facing Angle +-799, his body's centre within Range) */
	static bool CrashAt(const FSD2Fighter& W, int32 X, int32 Z, int32 Angle, int32 Range);
	/** the first man who crashes into the wall at an object */
	static FSD2Fighter* CrashInto(const TArray<FSD2Fighter*>& Fighters, const FSD2ArenaStageObject& O);
	void TickWall(const FSD2ArenaStageObject& O, const TArray<FSD2Fighter*>& Fighters);
	void TickOven(int32 Index, const TArray<FSD2Fighter*>& Fighters);
	void TickFountain(int32 Index, const TArray<FSD2Fighter*>& Fighters);
	void TickShower(int32 Index);
	void TickSpray(const TArray<FSD2Fighter*>& Fighters);
	void ClimbOut(const TArray<FSD2Fighter*>& Fighters) const;
	int32 Wait(const FSD2RandomWait& W) { return W.Least + W.Spread * RandByte(); }
	int32 OneOf(const TArray<int32>& Items);
	/** numbers of the table that only the look of something needed */
	void SkipNumbers(int32 Count);
};

/**
 *  A thing the arena places itself (FUN_80033854): the ring steps, the announce table, the furniture backstage. Or one of its free places:
 *  what a man shakes off the wall, a passing car comes into it when it happens (ASD2MatchGameMode::MakeThing).
 */
UCLASS()
class PRJSD_API ASD2ArenaThingActor : public ASD2PropActor
{
	GENERATED_BODY()

public:
	/** what stands where, and how; type -1: nothing yet */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="SD2")
	FSD2ArenaPropSetup Setup;

	/** the arena whose own models it shows */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="SD2")
	TObjectPtr<const USD2ArenaData> Arena;

	/** Area: the floor it stands on (the match's) */
	static ASD2ArenaThingActor* Spawn(UWorld* World, const USD2ArenaData* Arena, const FSD2Arena* Area, const FSD2ArenaPropSetup& Setup);
	static ASD2ArenaThingActor* SpawnFree(UWorld* World, const USD2ArenaData* Arena, const FSD2Arena* Area, int32 Slot);

	/** what the arena places in a match with these rules, then the places it keeps free (type -1), in the order the game makes them */
	static TArray<FSD2ArenaPropSetup> Placements(const USD2ArenaData& Arena, const FSD2MatchRules& Rules);
	/** the thing itself; Area: the floor it stands on */
	static TUniquePtr<FSD2Prop> MakePlaced(const FSD2ArenaPropSetup& Setup, const FSD2Arena* Area);
	static TArray<ASD2ArenaThingActor*> SpawnAll(UWorld* World, const USD2ArenaData* Arena, const FSD2Arena* Area, const FSD2MatchRules& Rules);

protected:
	virtual TUniquePtr<FSD2Prop> MakeLogic() const override;
	virtual void PlaceLogic() override {}
	virtual void SyncModel() override;
	int32 ModelType = -1;
	const FSD2Arena* Area = nullptr;
};

/** The objects of an area (one actor for all of them, spawned by the stage build, stepped before the things) */
UCLASS()
class PRJSD_API ASD2StageObjectsActor : public ASD2PropActor
{
	GENERATED_BODY()

public:
	ASD2StageObjectsActor();

	UPROPERTY(Transient)
	TObjectPtr<const USD2ArenaData> Data;

	/** null when the area has none. bWallBroken: its weak wall is broken through already */
	static ASD2StageObjectsActor* SpawnForStage(UWorld* World, const USD2ArenaData* Data, bool bWallBroken);

	FSD2StageObjects* GetObjects() { return static_cast<FSD2StageObjects*>(GetLogic()); }

protected:
	virtual TUniquePtr<FSD2Prop> MakeLogic() const override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	void WireLogic();

	bool bWallBroken = false;

	/** the fans, by object */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Fans;
	/** the water that runs all the time, by object */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UNiagaraComponent>> WaterFx;
	void SyncFx();
	/** the ovens' flashes that are seen now, by object */
	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<UNiagaraComponent>> Flashes;
};
