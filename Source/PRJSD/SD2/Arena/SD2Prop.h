// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SD2/Arena/SD2Arena.h"
#include "SD2/Data/SD2StateMotions.h"
#include "SD2/Data/SD2ThingData.h"
#include "SD2/Motion/SD2MotionPlayer.h"
#include "SD2/Wrestler/SD2Body.h"
#include "SD2/Wrestler/SD2ObjectPass.h"
#include "SD2Prop.generated.h"

struct FSD2Fighter;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class UStaticMesh;
class USD2ArenaData;
class USD2ItemData;

/** The items whose number the rules themselves know (the types of SD2's item table 0x800102E4; what they are like is in the
 *  item assets, IT_*). */
namespace SD2Item
{
	constexpr int32 TitleBelt = 0x01;
	constexpr int32 Table = 0x0C;
	constexpr int32 AnnounceTable = 0x0D;
	constexpr int32 RingSteps = 0x10;
	constexpr int32 Casket = 0x30;
	constexpr int32 Ladder = 0x35;
	constexpr int32 CellDoor = 200;
	constexpr int32 CellHatch = 201;
}

/** What a prop is doing (RE/barricade_table_findings.md B.7, the game's item motion / flags / record) */
UENUM(BlueprintType)
enum class ESD2PropState : uint8
{
	/** placed and bolted down (motion -1): the ring steps until a whipped man knocks them loose */
	Fixed,
	/** lying where it is (motion 0x5DC) */
	Resting,
	/** a wrestler is on it or in it (+0x2F0): his body is linked to it */
	Occupied,
	/** knocked loose, thrown or dropped: in the air (0x5EC) or sliding to a stop (0x5ED) */
	Flying,
	/** in a wrestler's hands (linked to its carrier, no collision of its own) */
	Carried,
	/** its alternate model (record 1): a broken table, for good */
	Broken,
};

/**
 *  A thing of the match: the game's "item" (0x300 bytes, FUN_8002D3B8) in game units. A weapon, a table, the ladder, the casket, the ring
 *  steps, the furniture backstage. Like a wrestler it has a body, an anchor and a motion with events, only with a single bone (joint table
 *  0x8008BDD0); its tracks are track 1 (or 2) of the motion a man plays with it, and a few of its own: 0x5DC it rests, 0x5DD it rests in its
 *  second shape, 0x5EC it flies, 0x5ED it slides to a stop. What sort of thing it is, its data say (FSD2ThingRules).
 *  RE/toprope_carry_findings.md B, RE/barricade_table_findings.md B.7.
 */
struct PRJSD_API FSD2Prop : public FSD2Body, public ISD2MotionEvents
{
	/** a spot on a table has its takes by the table's class, and these further ones in which the table holds (the numbering of the motion packs) */
	static constexpr int32 TakeInWhichItHolds = 90;

	/** the thing with this number, resting; -1: an empty shell */
	explicit FSD2Prop(int32 InType = -1);
	virtual FSD2Prop* AsThing() override { return this; }
	friend struct FSD2Fighter;
	friend struct FSD2ReplayMan;                                 // tests: puts it into a recorded state

	// ---- what it is
	int32 Type = -1;                 // +0x184
	int32 Class = 0;                 // +0x248: the variant of every motion with it
	/** its place among the match's eight things (DAT_80080668): 0..3 what the match brings, 4..7 the arena's; -1 = it has none */
	int32 Slot = INDEX_NONE;
	/** a slot nothing has been put into yet */
	bool bEmptySlot = false;
	FSD2ThingRules Rules;
	/** what of it hits a man while it is swung or flies (PTR_DAT_80080D50[class], or its own) */
	FSD2ItemHitShape HitShape;
	int32 BaseRadius = 0;            // +0xD2
	int32 SphereA = 0, SphereB = 0, SphereC = 0;   // spacing / height / offset (0x80010348)
	/** sounds: a hit with it (0x800101B4[type]) and its landing (0x80010218[type]) */
	int32 HitSound = 0, LandSound = 0;

	// ---- where it is
	int32 X = 0, Y = 0, Z = 0;       // the anchor (PS1 units, y down, floor 0)
	int32 Facing = 0, RotX = 0, RotZ = 0;
	/** the flags every motion starts from */
	uint32 BaseFlags = SD2Flags::Solid;
	FSD2MotionRunner Runner;         // Id -1: bolted down
	int32 Record = 0;                // the model it shows: 0 the normal one, 1 its second shape
	bool bUnlit = false;             // +0x20C = 2: it looks as its picture does, 1: it has the light of the men
	/** the model (+0x44): matrix and place */
	FSD2Mat3 ModelR;
	FVector ModelT = FVector::ZeroVector;
	/** +0x2F8: the way a man on it looks when he jumps off, -1 = any */
	int32 DismountAngle = -1;

	// ---- men
	FSD2Fighter* Carrier = nullptr;  // +0x150: it moves with him
	/** whose it is for the contact pass (+0x1CE): the last man who had it in his hands, also after a throw */
	FSD2Fighter* Holder = nullptr;
	int32 AttachBone = -1;           // +0x188: -1 at its own place, 0xFF at his anchor, 0xFE under him, n at his bone n
	bool bOccupied = false;          // +0x2F0
	FSD2Fighter* Occupant = nullptr; // +0x2FC: who is or was the last on it
	int32 VX = 0, VY = 0, VZ = 0;    // its flight, as it faces (forward = -z)
	bool bHitSomething = false;      // +0x244: this swing has hit; the man who swings it feels it (FSD2Fighter::TickSwing)

	// ---- contacts
	FSD2TouchList TouchedMen;
	/** this frame's volumes: what of it hits a man, and (the ladder) what a man's attack can touch */
	TArray<FSD2Sphere> AttackVolume, BodyVolume;
	virtual bool HasContact() const { return !bEmptySlot; }
	/** what belongs to it and only takes up room in the contact list: nothing touches it, but the list's shuffle counts it */
	virtual int32 NumIdleContacts() const { return 0; }
	virtual bool HasContactBody() const { return Rules.Body.Points.Num() > 0; }

	/** frames the lamps of its alarm still blink after somebody ran into it (+0x2F4), and whether they are on in this one */
	int32 Flash = 0;
	bool bFlashNow = false;
	/** the picture on its screen (a TV set) in this frame: the brighter one of the two it flickers between */
	bool bBrightNow = false;
	/** the camera sees that picture. (What is not there any more is not looked at again, and what was only just made has no place yet) */
	bool bScreenSeen = false;
	/** it has had a turn of its own since it was made */
	bool bHadATurn = false;
	/** Presentation: how often it was put somewhere or became something else. It is there at once then, it does not come from where it was
	 *  (ASD2PropActor::EndGameFrame): the next car starts where the last one's place is, at the other end of the street */
	int32 Placements = 0;

	// ---- the match around it
	/** BB (cage / cell): in flight it keeps its location (FUN_8002D764: the floor / ring box test only without BB), so a cell door knocked
	 *  out to the floor lands on the floor, the roof hatch in the ring */
	bool bCageRules = false;
	const struct FSD2RingSim* Ring = nullptr;
	/** the match's random sources (RAND(), FUN_80025040's second index); null = its own */
	struct FSD2Rng* Rng = nullptr;
	int32 RandByte();
	/** FUN_80024FD4 */
	int32 Coin() { return RandByte() & 1; }
	/** notifies for presentation / audio / tests: Break, Occupied, Knocked, Sound */
	TFunction<void(FName Event, int32 Value)> OnEvent;
	/** a sound; 100 = normal volume */
	TFunction<void(int32 Id, int32 Volume)> OnSound;
	/** does the camera see the front of a surface (FSD2MatchView::Faces)? */
	TFunction<bool(const FSD2Mat3& Turn, const FVector& At, TConstArrayView<FIntVector> Corners)> IsSeen;
	/** something falls out of it, into this slot: item number, from where */
	TFunction<void(int32 InSlot, int32 InType, const FVector& At)> DropItem;

	// ---- the frame
	/** FUN_8002D764: after the men's handlers */
	virtual void GameFrame(const TArray<FSD2Fighter*>& Men);
	/** FUN_8002EAC4, the end of a frame, after the push: its links once more, the volumes */
	virtual void LateStep();
	/** behind everybody's late step: the turn of what it has thrown out during the match, the newest there is (the drops of a shower) */
	virtual void LastStep() {}
	/** a man's attack, or the thing in his hands, touched it (FUN_8002F234) */
	virtual void OnTouched(FSD2Fighter& By, const TArray<FSD2Fighter*>& Men) {}
	/** its attack volume touched a man (FUN_8002F0F4, then his side FUN_8004DBC8) */
	virtual void OnTouchedMan(FSD2Fighter& Man, const FVector& Contact, uint8 Parts);
	/** FUN_800186A0's item loop: the match is over and the winner poses. Things are switched off then, and what is off is not drawn (the
	 *  announce table and the cell's panels stay, RE/winner_screen_findings.md) */
	virtual void OnWinnerScreen()
	{
		if (!Rules.bBolted)
		{
			BaseFlags &= ~SD2Flags::Solid;
			Flags &= ~SD2Flags::Solid;
		}
	}

	/** FUN_8003BA9C: a motion of its own */
	void Start(int32 Id, int32 Var = 0, int32 Sel = 0, int32 Frame = 0);

	/** FUN_8002D5E0: a man goes onto it if it is ahead of him */
	bool PutOn(FSD2Fighter& W);

	// ---- making one
	/** its values by its number: the arena's own things first (ExtraItemTypes), then the item assets. false = there is no such thing */
	bool SetType(int32 InType);
	/** puts it on the ground of its location */
	void Place(int32 InX, int32 InZ, int32 InFacing);
	/** where and how an arena places it (FUN_80033854) */
	void Setup(const struct FSD2ArenaPropSetup& S);
	/** it lies or stands there, nobody has it */
	bool IsAtRest() const;
	/** a table in pieces: nobody lies on it, nobody runs into it */
	bool IsWreck() const { return Record == 1 && (Rules.bFlatWhenBroken || Rules.bWoodenTable); }
	/** bolted down at its rules' height */
	void Bolt();
	/** another thing comes into its slot: everything new but the slot itself and the match around it */
	void BecomeA(int32 InType);
	/** FUN_800172A4 with a wrestler (HARDCORE, from under the ring): the new thing stands at the middle of the ring, only its body is at
	 *  his feet, so he picks this one up */
	void Retype(int32 InType, const FSD2Body& By);
	/** FUN_800172A4 with a place: it falls from there */
	void Make(int32 InType, const FVector& At, uint8 InLocation);
	/** a car comes by there */
	void ComeBy(int32 InType, const FVector& At, uint8 InLocation);
	/** the slot is free */
	void Empty();
	/** the things only one arena has, by type (the arena's data, registered when it is built) */
	static TMap<int32, struct FSD2ArenaItemType>& ExtraItemTypes();

	// ---- the places of a match (0x80080668)
	/** what is there; null: nothing */
	static FSD2Prop* InSlot(const TArray<FSD2Prop*>& Things, int32 InSlot);
	/** what has a place, in the order of the places (the order in which SD2 looks for the nearest: of two as near, the first is it) */
	static TArray<FSD2Prop*> BySlot(const TArray<FSD2Prop*>* Things);
	/** the first free place of those that belong to the match (0..3), INDEX_NONE: there is none */
	static int32 FreeSlot(const TArray<FSD2Prop*>& Things);
	/** what waits there for the next thing (null: nothing yet). Who has the place now stays where it is, but nobody takes it up any more */
	static FSD2Prop* Vacate(const TArray<FSD2Prop*>& Things, int32 InSlot);

	// ---- questions
	virtual ESD2PropState GetState() const;
	/** FUN_80050F58: can be picked up: resting, whole, nobody on it */
	bool IsPickable() const;
	/** bodies push it about */
	bool IsMovable() const { return !(Flags & (SD2Flags::Immovable | SD2Flags::NoCollide)) && BodyRadius > 0; }
	/** the imported mesh: where it goes (PS1) and how it is turned */
	FVector MeshPlace() const { return FSD2MotionPose::MulPoint(ModelR, ModelT, FIntVector(0, Rules.MeshOffset, 0)); }
	FQuat MeshTurn() const;
	/** a matrix as a turn in the PS1 frame */
	static FQuat TurnOf(const FSD2Mat3& R);

	/** its model matrix and body from its motion as it stands */
	void UpdateModel();
	void BuildSpheres();

	virtual bool HandleMotionEvents(const uint8* Record, int32 Length) override;

protected:

	/** the rules of its sort for the men around it; false: it is gone */
	virtual bool TickRules(const TArray<FSD2Fighter*>& Men);
	/** the end of its handler: the model stands */
	virtual void AfterTick();
	/** FUN_8002EE10: what a motion does when it starts */
	virtual void OnStart();
	/** its anchor is two shorts (+0xC0, +0xBE): far out it goes on at the other end */
	void MoveBy(int32 DX, int32 DZ)
	{
		const int32 ToX = X + DX, ToZ = Z + DZ;
		X = (int16)ToX;
		Z = (int16)ToZ;
		Placements += !Carrier && (X != ToX || Z != ToZ) ? 1 : 0;    // (in somebody's hands it is where they are)
	}
	virtual void MoveAnchor(const FIntVector& V) override
	{
		MoveBy(V.X, V.Z);
		Y += V.Y;
	}

	/** FUN_8002E8FC: nobody holds it any more: it falls; the man on it is gone: it rests */
	void LinkRules();
	/** how much earlier and later a car is there than in SD2 */
	int32 DrivesFurther() const;
	void TickFlight();
	/** FUN_800251A8: a step of its flight */
	void Fly();
	/** FUN_8003BB74 */
	void CommitRoot();
	/** FUN_8003AE90 */
	void TurnBase(int32 Delta);
	void TakeArena(const TArray<FSD2Fighter*>& Men);
	/** a struck, a crashed or a running man ends on it or in it */
	void TickBed(const TArray<FSD2Fighter*>& Men);
	/** the man on it is still busy there, or it is free again */
	void TickOccupant();
	void Occupy(FSD2Fighter& W);
	/** he is near enough and heads for it */
	bool RunsInto(const FSD2Fighter& W) const;
	int32 DistTo(const FSD2Fighter& W) const;
	/** the way from a man's middle to its anchor, as his facing */
	int32 WayTo(const FSD2Fighter& W) const;
	void Event(FName Name, int32 Value = 0) const
	{
		if (OnEvent)
		{
			OnEvent(Name, Value);
		}
	}
	void Sound(int32 Id, int32 Volume = 100) const;
	void Sound(const FSD2SoundCue& Cue) const { Sound(Cue.Sound, Cue.Volume); }
};

/** A plain weapon; the class of the chair stands for the tests */
struct PRJSD_API FSD2Weapon : public FSD2Prop
{
	explicit FSD2Weapon(int32 InType = 0x0B) : FSD2Prop(InType) {}
};

/** The announce table half (0x0D) or a wooden table (0x0C) */
struct PRJSD_API FSD2AnnounceTable : public FSD2Prop
{
	explicit FSD2AnnounceTable(int32 InType = SD2Item::AnnounceTable) : FSD2Prop(InType) {}
};

/** The ring steps, bolted to their corner until a whipped man knocks them loose */
struct PRJSD_API FSD2RingSteps : public FSD2Prop
{
	FSD2RingSteps() : FSD2Prop(SD2Item::RingSteps) { Bolt(); }
};

/**
 *  The casket (type 0x30, class 7; MOT/CAS 0x672..0x677; RE/casket_match_findings.md). The CASKET match (rule C8) makes it in slot 0 at a
 *  random spot. It can be carried and thrown like any other weapon, and it is the bed of the match: a struck man near it falls in, 0x673 over
 *  the long side or 0x677 from an end; he lies in it (0x672) until the stun runs out, then climbs out (0x676); a hit on him closes the lid
 *  with the chance of his health (0x675) and the referee decides the match, else he stays in (0x674).
 */
struct PRJSD_API FSD2Casket : public FSD2Prop
{
	FSD2Casket() : FSD2Prop(SD2Item::Casket) {}

	/** the casket's motions on its occupant */
	static bool IsCasketMotion(int32 Id) { return SD2::Motions().Casket.All.Has(Id); }

	/** health level FUN_8005078C (0..4 by percent left: >= 76, 63, 51, 38, less) and the lid rule's table @0x8008C08C */
	static int32 HealthLevel5(const FSD2Fighter& W);

	/** W falls in (W+0x33E = slot, 0x673; the start picks 0x677 and places him) */
	void PutIn(FSD2Fighter& W);
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FSD2PropStateChanged, ESD2PropState, OldState, ESD2PropState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FSD2PropEvent, FName, Event, int32, Value);

/**
 *  A match prop in the level: presentation and events for an FSD2Prop. Subclasses pick the logic (MakeLogic) and
 *  their meshes; the game mode steps them with the wrestlers and places them between game frames.
 */
UCLASS(Abstract)
class PRJSD_API ASD2PropActor : public AActor
{
	GENERATED_BODY()

public:

	ASD2PropActor();

	/** what it is: its model, its body, its sounds. Empty: the item its class stands for */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="SD2")
	TObjectPtr<const USD2ItemData> Item;

	/** One of the match's items (0x80080668): it has an item slot and takes part in the game. Off for things that only look like
	 *  one, the title that hangs over the ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="SD2")
	bool bIsItem = true;

	/** placement on the arena floor in game units (x, z) and 12-bit facing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="SD2")
	FIntPoint PlacementXZ = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="SD2")
	int32 PlacementFacing = 0;

	/** model record 0; empty: the item's */
	UPROPERTY(EditAnywhere, Category="SD2")
	TSoftObjectPtr<UStaticMesh> NormalMesh;

	/** model record 1 (a broken table); empty: the item's */
	UPROPERTY(EditAnywhere, Category="SD2")
	TSoftObjectPtr<UStaticMesh> AlternateMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SD2")
	ESD2PropState State = ESD2PropState::Fixed;

	UPROPERTY(BlueprintAssignable, Category="SD2")
	FSD2PropStateChanged OnStateChanged;

	UPROPERTY(BlueprintAssignable, Category="SD2")
	FSD2PropEvent OnPropEvent;

	/** the game logic (created at BeginPlay / first use) */
	FSD2Prop* GetLogic();

	/** one game frame of the prop, after the wrestlers' handlers (FUN_8002D764) */
	void GameFrame(const TArray<FSD2Fighter*>& Fighters);
	/** the frame is over (the push too): what Present shows */
	void EndGameFrame();

	/** place the mesh between the last two game frames */
	void Present(float Alpha);
	/** what the last game frame shows is shown as it is, it does not slide there from the one before: a cut, or the thing was put there. (Not seen
	 *  until then, put somewhere else, or with a man who was: EndGameFrame knows that by itself) */
	void CutPresentation();
	/** the last game frame was one: what goes with it is to be shown the same way */
	bool WasCut() const { return bWasCut; }
	/** where it was put then */
	FVector GetShownPlace() const { return Mesh->GetComponentLocation(); }

	/** FUN_8002CA18 draws an item only while its flags bit 0 (active) is set: hidden in game otherwise (the winner
	 *  screen switches the steps / weapons off). Runs in Present; call it after changing the flags */
	void SyncDrawn();

	/** puts an item into the level (FUN_800172A4); null if the item is null or has no class */
	static ASD2PropActor* SpawnItem(UWorld* World, const USD2ItemData* Item, FIntPoint Spot, int32 Facing = 0);

	/** only the logic of an item, for a match without a level (tests) */
	static TUniquePtr<FSD2Prop> MakeItemLogic(const USD2ItemData* Item);

	/** the number of its item */
	UFUNCTION(BlueprintPure, Category="SD2")
	int32 GetItemNumber() const;

	/** Testing: put a resting prop at (x, z) game units, 12-bit facing, on the ground of that place (the ring inside the
	 *  rope square, else the floor) */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugPlace(int32 X, int32 Z, int32 Facing);

	/** Testing: type, state, motion, record, position */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	FString GetDebugState();

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Why) override;
	virtual void OnConstruction(const FTransform& Transform) override;

	/** the item the class stands for when none is set */
	virtual int32 DefaultItem() const { return 0; }

	/** the prop's rules */
	virtual TUniquePtr<FSD2Prop> MakeLogic() const { checkNoEntry(); return nullptr; }          // (PURE_VIRTUAL writes the place of this file into the game)
	/** ...and where it stands at first: at the placement */
	virtual void PlaceLogic();

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** the imported meshes' frame (like the venue): the root is turned 90 degrees */
	UPROPERTY(EditAnywhere, Category="SD2")
	float MeshYawOffset = 90.0f;

	TUniquePtr<FSD2Prop> Logic;
	FVector PrevPos = FVector::ZeroVector, CurPos = FVector::ZeroVector;
	FQuat PrevRot = FQuat::Identity, CurRot = FQuat::Identity;
	/** on top of a floor whose model is higher */
	FSD2ShownHeight Raised;
	int32 ShownRecord = -1;
	int32 SeenPlacements = 0;
	bool bWasDrawn = false, bWasCut = false;

	FVector PsxToLocal(const FVector& P) const;
	void ApplyRecord(int32 Record);
	/** Present: a subclass whose logic can become another item (the HARDCORE weapon swap) */
	virtual void SyncModel() {}

private:
	/** what its rules add to the model: a screen that is running, the beams and the glow of its alarm */
	void SyncScreen(const FSD2Prop& L);
	void SyncAlarm(const FSD2Prop& L);
	UStaticMeshComponent* AddPart(UStaticMesh* Part);
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> ScreenPart;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ScreenPicture;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Beams;
	bool bAlarmGlows = false;
};

/** The announce table half: climbable, a bed for table spots, breaks for good */
UCLASS()
class PRJSD_API ASD2AnnounceTableActor : public ASD2PropActor
{
	GENERATED_BODY()

protected:
	virtual int32 DefaultItem() const override { return SD2Item::AnnounceTable; }
	virtual TUniquePtr<FSD2Prop> MakeLogic() const override { return MakeUnique<FSD2AnnounceTable>(GetItemNumber()); }
};

/** The wooden table: standing model record 0, broken record 1 */
UCLASS()
class PRJSD_API ASD2TableActor : public ASD2PropActor
{
	GENERATED_BODY()

protected:
	virtual int32 DefaultItem() const override { return SD2Item::Table; }
	virtual TUniquePtr<FSD2Prop> MakeLogic() const override { return MakeUnique<FSD2AnnounceTable>(GetItemNumber()); }
};

/** An item that is carried, swung and thrown and nothing else (FSD2Weapon): chair, bat, microphone, ... */
UCLASS()
class PRJSD_API ASD2WeaponActor : public ASD2PropActor
{
	GENERATED_BODY()

protected:
	/** the logic became another item (FSD2Weapon::Retype): that one's model */
	virtual void SyncModel() override;
	virtual TUniquePtr<FSD2Prop> MakeLogic() const override { return MakeUnique<FSD2Weapon>(GetItemNumber()); }
};

/** The ring steps */
UCLASS()
class PRJSD_API ASD2RingStepsActor : public ASD2PropActor
{
	GENERATED_BODY()

protected:
	virtual int32 DefaultItem() const override { return SD2Item::RingSteps; }
	virtual TUniquePtr<FSD2Prop> MakeLogic() const override { return MakeUnique<FSD2RingSteps>(); }
};

/** The casket: open / lid-closed models */
UCLASS()
class PRJSD_API ASD2CasketActor : public ASD2PropActor
{
	GENERATED_BODY()

protected:
	virtual int32 DefaultItem() const override { return SD2Item::Casket; }
	virtual TUniquePtr<FSD2Prop> MakeLogic() const override { return MakeUnique<FSD2Casket>(); }
};
