// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SD2/Input/SD2Pads.h"
#include "SD2/Arena/SD2Arena.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Wrestler/SD2Hair.h"
#include "SD2Wrestler.generated.h"

class USkeletalMeshComponent;
class USkeletalMesh;
class USD2AnimInstance;
class USD2WrestlerData;
struct FSD2Costume;
struct FSD2BonePose;

/** What a wrestler is doing, for Blueprints / UI (the logic's ESD2FighterState) */
UENUM(BlueprintType)
enum class ESD2WrestlerState : uint8
{
	Free,       // idle / walking / running: takes input
	Blocking,
	Action,     // a strike, taunt, reaction, climb, dive ...
	Paired,     // in a grapple
	Down,       // lying on the mat
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FSD2MotionNotifySignature, FName, Notify, int32, Value);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FSD2StateChangedSignature, ESD2WrestlerState, OldState, ESD2WrestlerState, NewState);

/**
 *  A wrestler: the SmackDown! 2 game logic (FSD2Fighter: locomotion, strikes, grapples, reactions,
 *  motions decoded at runtime from the game's motion packs) shown on the exported skinned mesh.
 *  The match (ASD2MatchGameMode) steps every wrestler together at the game's 30 Hz.
 */
UCLASS()
class ASD2Wrestler : public AActor
{
	GENERATED_BODY()
	friend class ASD2MatchGameMode;                  // the match, the entrances and the stories' scenes step him outside a match frame too
	friend class USD2EntranceShow;
	friend class ASD2SceneGameMode;

	/** Skinned wrestler mesh (head + body + legs exported from ED1H/ED1B/ED1L) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USkeletalMeshComponent* Mesh;

public:

	ASD2Wrestler();

	virtual void Tick(float DeltaSeconds) override;

	/**
	 *  Makes this actor the wrestler of a data asset (body and parts of his costume, moveset, abilities, skeleton) and
	 *  places him at a PS1 ground position and facing. bReferee: in the referee's shirt (FUN_8003E244 with control type 1).
	 *  InCostume: one of his costumes, -1 = the one he wrestles in. False when he has nothing to show.
	 */
	bool Setup(const USD2WrestlerData* InCharacter, const FIntVector& InGroundPsx, int32 InFacing, int32 InIndex, bool bReferee = false, int32 InCostume = -1);
	/** before a second Setup with another character (SLOBBER KNOCKER's next opponent, FUN_80019734 reloads the slot): the
	 *  part meshes / components and the hair of the old one go (SD2MatchContinuous.cpp) */
	void ResetCharacter();

	/** a camera cut: the next game frame is shown exactly where and as it is (no interpolation from the old place, no
	 *  inertial fade); the entrance's shots and the match start, where SD2 shows a fresh scene */
	void CutPresentation(bool bResetHair = true);

	/** the next game frame (EndGameFrame) is a camera cut: its pose is shown as it is (CutPresentation), the hair starts
	 *  that frame at rest and a fading root shift is dropped. Entrance motion starts cut by themselves, and so does a frame in which he was
	 *  put somewhere else (FSD2Fighter::Placements) or is seen again */
	void CutNextFrame() { bCutNextFrame = true; }
	/** the last game frame was one: what goes with him is to be shown the same way */
	bool WasCut() const { return Fighter.Drawn.bCut; }

	/** FUN_80041958 draws a wrestler (body, part models, hair, shadow) only while W+0xAC bit 0 is set: the actor is
	 *  hidden in game (not destroyed) while the fighter's flag bit 0 is clear (the losers on the winner screen, the
	 *  casket's `50 00`). Runs after every game frame; call it after changing the flags outside one */
	void SyncDrawn();

	/** name on the HUD plate (the wrestler asset's, CHAR +0x216) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SD2")
	FString DisplayName;

	/** who he is */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SD2")
	TObjectPtr<const USD2WrestlerData> Character;

	/** Steps a set of wrestlers one game frame: think (input, motion) for all, then contacts */
	static void StepThink(FSD2ObjectPass& Pass, const TArray<ASD2Wrestler*>& Wrestlers, const FSD2MatchPads& Pads);
	/** the rest of the frame, after the referee and the things: the push, the late steps, the contacts, what Present shows */
	static void StepFinish(FSD2ObjectPass& Pass, const TArray<ASD2Wrestler*>& Wrestlers, TFunctionRef<void()> Stage = [] {});

	/** Presentation: how far each body must ease back from the turnbuckles, and be raised onto a higher floor, this game frame */
	static void UpdateClearance(const TArray<ASD2Wrestler*>& Wrestlers);

	/** Presentation: a torso does not go into the corner's pads, whose tips are this far out along both ropes (PS1 units)... */
	UPROPERTY(EditAnywhere, Category="SD2|Presentation", meta=(ClampMin=0))
	float PadTip = 2789.0f;

	/** ...at these heights over the mat; */
	UPROPERTY(EditAnywhere, Category="SD2|Presentation")
	FFloatInterval PadHeights = FFloatInterval(150.0f, 1450.0f);

	/** it may press this far into them. */
	UPROPERTY(EditAnywhere, Category="SD2|Presentation", meta=(ClampMin=0))
	float PadPressDepth = 40.0f;

	/** Half the thickness of the body at the pelvis, the spine, the chest and the neck. */
	UPROPERTY(EditAnywhere, EditFixedSize, Category="SD2|Presentation")
	TArray<float> TorsoThickness = { 150.0f, 160.0f, 170.0f, 120.0f };

	/** How fast he is eased out of the pads. */
	UPROPERTY(EditAnywhere, Category="SD2|Presentation", meta=(ClampMin=0))
	float PadEase = 6.0f;

	/** Places the actor and pose between the last two game frames (Alpha 0..1) */
	void Present(float Alpha);

	/** The mesh must evaluate its pose after `Driver` has placed this wrestler for the frame */
	void TickAfter(AActor* Driver);

	/** Gameplay notifies of the motions and the match logic (FSD2Fighter::OnNotify): MotionStart, AttackBegin,
	 *  AttackEnd, GrappleDamage, MatImpact, Takeoff, Flight, Landing, HitLanded, Sound ... */
	UPROPERTY(BlueprintAssignable, Category="SD2")
	FSD2MotionNotifySignature OnMotionNotify;

	/** The wrestler's state changed (after a game frame) */
	UPROPERTY(BlueprintAssignable, Category="SD2")
	FSD2StateChangedSignature OnStateChanged;

	UFUNCTION(BlueprintPure, Category="SD2")
	ESD2WrestlerState GetWrestlerState() const { return (ESD2WrestlerState)Fighter.State; }

	/** Current motion id (the game's motion number) */
	UFUNCTION(BlueprintPure, Category="SD2")
	int32 GetMotionId() const { return Fighter.Runner.Id; }

	/** Stun counter (game frames left dazed / down) */
	UFUNCTION(BlueprintPure, Category="SD2")
	int32 GetStun() const { return Fighter.Stun; }

	/** Body part health 0 head, 1 body, 2 arms, 3 legs (120 = fresh, 0 or less = broken) */
	UFUNCTION(BlueprintPure, Category="SD2")
	int32 GetBodyPartHealth(int32 Part) const { return Fighter.Hp[FMath::Clamp(Part, 0, 3)]; }

	UFUNCTION(BlueprintPure, Category="SD2")
	bool IsInRing() const { return Fighter.InRing(); }

	/** The wrestler this one fights */
	UPROPERTY(EditAnywhere, Category="SD2")
	TObjectPtr<ASD2Wrestler> Opponent;

	/** Yaw that turns the imported mesh (faces local +Y) to the game's facing 0 (PS1 -Z) */
	UPROPERTY(EditAnywhere, Category="SD2")
	float MeshYawOffset = 90.0f;

	/** Game logic rate (used when no match drives this wrestler) */
	UPROPERTY(EditAnywhere, Category="SD2", meta=(ClampMin=1))
	float TickRate = 30.0f;

	/** Blend placement and pose between 30 Hz game frames for high frame rates (state stays exact) */
	UPROPERTY(EditAnywhere, Category="SD2")
	bool bInterpolate = true;

	/** Presentation: blend into a new walk / run / idle motion over this time (the PS1 snaps in 1-6 frames) */
	UPROPERTY(EditAnywhere, Category="SD2|Presentation", meta=(ClampMin=0))
	float LocomotionBlendSeconds = 0.25f;

	/** Presentation: blend into a new strike / grapple / reaction motion over this time */
	UPROPERTY(EditAnywhere, Category="SD2|Presentation", meta=(ClampMin=0))
	float ActionBlendSeconds = 0.12f;

	/** Presentation: joint rotation smoothing half-life (softens one-frame key snaps; 0 = off) */
	UPROPERTY(EditAnywhere, Category="SD2|Presentation", meta=(ClampMin=0))
	float PoseSmoothingSeconds = 0.025f;

	/** Set by the match: stepping happens in StepThink / StepFinish instead of this actor's Tick */
	bool bDrivenByMatch = false;

	/** Testing: when >= 0, this pad word instead of the pad he has (a player's or the computer's) */
	UPROPERTY(EditAnywhere, Category="SD2|Debug")
	int32 DebugPad = -1;

	/** Testing: hold a PS1 pad word (-1 = back to his own pad) */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void SetDebugPad(int32 Pad) { DebugPad = Pad; }
	/** the head of a game frame: what is newly pressed on it */
	void PollDebugPad();
	uint16 GetDebugPressed() const { return DebugPressed; }

	/** Testing: presentation blend times (0 = show the PS1 snaps) */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void SetPresentationBlends(float Locomotion, float Action) { LocomotionBlendSeconds = Locomotion; ActionBlendSeconds = Action; PoseSmoothingSeconds = Action > 0.0f ? 0.025f : 0.0f; }

	/** Testing: put the wrestler at a PS1 ground position / facing playing a motion with a stun count
	 *  (RopeSide = which ropes the motion works against) */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugStage(int32 X, int32 Z, int32 Facing, int32 Motion, int32 Stun, int32 RopeSide);

	/** he runs because somebody whipped him (after DebugStage with the run, 0x32) */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugSetWhipped(bool bWhipped) { Fighter.bWhipped = bWhipped; }

	/** Testing (HELL IN A CELL): stand on the cell roof (location 10) at a PS1 position / facing, motion (-1 idle) */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugStageRoof(int32 X, int32 Z, int32 Facing, int32 Motion, int32 Stun);

	/** Testing: set the SmackDown! meter and stored specials */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugSetSpecial(int32 Meter, int32 Stock) { Fighter.SpecialMeter = Meter; Fighter.SpecialStock = Stock; }

	/** Testing: set the stun count only (no placement) */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugSetStun(int32 Stun) { Fighter.Stun = Stun; }

	/** Testing: every body part's hp (like poking W+0x68.. in the recomp; the casket lid's odds follow the health) */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugSetHealth(int32 Hp) { for (int32 k = 0; k < 4; ++k) { Fighter.Hp[k] = (int16)Hp; } }

	/** Testing: the stun power of the last hit (W+0x7C; the pin / KO / I QUIT rolls FUN_80050858 scale by it) */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugSetStunPower(int32 Sp) { Fighter.StunPower = Sp; }

	/** Testing: put a move into a moveset slot (like poking W+0x492 + 2 * Slot in the recomp) */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugSetMove(int32 Slot, int32 MotionId) { if (Fighter.Moveset.IsValidIndex(Slot)) Fighter.Moveset[Slot] = MotionId; }

	/** Testing: start a paired move on the opponent */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugStartMove(int32 MotionId);

	/** Testing: this wrestler's pin can reach 3 (big-hit roll won, opponent stun 300) */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugArmPin();

	/** Testing: his match is decided (A7 = How: 1 KO, 2 GIVE UP, 3 pinned; A8 = By), as a poke of the real game's bytes */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugDecide(int32 How, int32 By) { Fighter.Decide((uint8)How, By); }

	/** Testing: state, motion, position */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	FString GetDebugState() const;

	FSD2Fighter Fighter;

protected:

	virtual void BeginPlay() override;

	uint16 DebugLast = 0, DebugPressed = 0;
	/** his frame when no match drives him */
	FSD2ObjectPass OwnPass;

	/** Second half: pose + placement targets for presentation */
	void EndGameFrame();

	FTransform HipsParentRef() const;

public:
	/** component-space transform of the hips' parent bone of a mesh (the exported floor "Root") */
	static FTransform HipsParentRefOf(const class USkinnedAsset* Asset);

	/** the hips' world transform of a game pose for a placement (actor location / yaw, no scale): the unmirrored body */
	static FTransform HipsWorldOf(const FSD2BonePose& Pose, const FTransform& ParentRef, const FTransform& Placement);

	/** the hips' local transform that shows HipsWorld on a mesh placed at Actor (its component transform, body scale).
	 *  The component never has a negative scale: a mirrored motion is mirrored in its keys (FSD2MotionPose::bMirror) */
	static FTransform HipsLocalOf(const FTransform& HipsWorld, const FTransform& ParentRef, const FTransform& Actor);
protected:

	int32 SeenMotionStarts = 0;
	bool bCutNextFrame = false;
	bool bWasDrawn = false;
	int32 SeenPlacements = 0;
	ESD2WrestlerState LastState = ESD2WrestlerState::Free;

	/** sd2.ShowCollision: body / hurt / attack / grab volumes of this frame */
	void DrawCollision() const;

	// world-space hips inertialization (see Present)
	FTransform ShownHipsWorld;
	FQuat HipsOffsetRot = FQuat::Identity;
	FVector HipsOffsetPos = FVector::ZeroVector;
	float HipsTransitionSeconds = 0.0f;
	float HipsTransitionElapsed = 0.0f;
	bool bHipsTransitionPending = false;
	bool bHipsEaseOut = false;
	bool bHasShownHips = false;

	FTransform PrevHipsWorld;
	FTransform CurHipsWorld;
	bool bHasHipsWorld = false;

	FVector PrevLocation = FVector::ZeroVector;
	FVector TargetLocation = FVector::ZeroVector;

	/** Presentation: the PS1 drew without a depth buffer, so bodies that sit inside the turnbuckle pads (the
	 *  game's own corner positions do) never showed it. Here a body is eased back toward the ring just enough to
	 *  rest against the pads (Unreal cm, world XY); grapple partners share it so the hold stays together */
	FVector CornerPushTarget = FVector::ZeroVector;
	FVector CornerPush = FVector::ZeroVector;
	/** ...and up to where the floor's model lies higher than the floor he walks on */
	FSD2ShownHeight Raised;
	float PrevYaw = 0.0f;
	float TargetYaw = 0.0f;
	float Accumulator = 0.0f;

	UPROPERTY(Transient)
	TObjectPtr<USD2AnimInstance> Anim;

	/** the switchable model parts (RE/part_variants_findings.md): the body is drawn without groups 0 / 5 / 6 / 7 and each
	 *  of those is its own mesh following the body's pose, swapped to the variant the fighter's part record shows */
	static constexpr int32 PartGroups[4] = { 0, 5, 6, 7 };
	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMeshComponent>> PartComponents;
	/** (group << 8 | variant) -> mesh */
	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<USkeletalMesh>> PartMeshes;
	int32 ShownPart[4] = { -1, -1, -1, -1 };
	int32 SeenPartChanges = -1;
	/** the costume's body, changing parts and hair; false when it has no split parts (then the whole mesh is shown) */
	bool SetupParts(const FSD2Costume& Costume, USkeletalMesh* Base);
	void UpdateParts();

	/** the long-haired wrestlers' swinging hair strands (FSD2HairData, FUN_8003D178; presentation only) */
	FSD2HairSim Hair;
};
