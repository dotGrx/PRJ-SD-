// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SD2/Arena/SD2Prop.h"
#include "SD2Cell.generated.h"

struct FSD2Fighter;
class UStaticMeshComponent;
class UStaticMesh;

/**
 *  HELL IN A CELL (match type 102, rule row 31: B4 1, BB 1, BC 1, C9 1; RE/hell_in_a_cell_findings.md).
 *
 *  The cell is two things in SD2:
 *  * a static frame (C2.PAC STG2/CAGE: record 0 = one wall placed 4 times at yaw 0 / 0x400 / 0x800 / 0xC00, record 3 = the
 *    roof with its 1592 x 1592 hole) standing on the apron at +-3186 from the mat up to the roof at y -4700; the walls
 *    shake (FUN_80033DBC: an attack volume past +-3200 starts that wall's 60-tick timer, the roof's 40-tick timer starts
 *    on a mat impact on the roof);
 *  * five items (FUN_800172A4 with C9): the doors (type 200, slots 0..3 = sides 0 -z, 1 -x, 2 +z, 3 +x, at (0, -3180)
 *    (-3180, 0) (0, 3180) (3180, 0) y -2050, motion 0x6A3, flags | 0x1001000: no collision) and the roof hatch (type 201
 *    = 0xC9, slot 4, at (0, -4700, 0)). A door is knocked out (DAT_80080E41[side] = 1) by a man run / whipped into it
 *    (0x686); the hatch drops into the ring when the roof breaks (0x68A, DAT_80080E45 = 1). Knocked out they are class-0
 *    weapons like any other (0x5EC flight, 0x5ED slide, 0x5DC resting, pick-up / carry / swing / throw).
 *
 *  This struct is the game state the rules read (the door / roof bytes, the shake timers) and the door test the wrestler
 *  code uses everywhere (FUN_8003FADC / FUN_8003FB38).
 */
struct PRJSD_API FSD2Cell
{
	/** roof height (PS1 +y down): the cage-top location 10's ground (FUN_80045AD8 0xEDA4) */
	static constexpr int32 RoofY = -4700;
	/** FUN_80045938: inside the ring box (+-3200) with the pelvis above this -> location 10 (C9 only) */
	static constexpr int32 RoofPelvisY = -4300;
	/** the roof's rope-clamp line (FUN_800366C8: 0xC6C - R) */
	/** the middle of a door in its wall */
	static constexpr int32 DoorY = -2050;
	/** the roof hole (DAT_80080E45: +-800 box, +0x164) */
	static constexpr int32 HoleHalf = 800;

	/** DAT_80080E41..44: 1 = that side's door knocked out */
	uint8 Door[4] = { 0, 0, 0, 0 };
	/** DAT_80080E45: the roof is broken (the hatch fell into the ring): the +-800 hole is open */
	bool bRoofBroken = false;
	/** DAT_800856D0..D6: wall shake timers (60 down to 0), DAT_800856D8: roof shake timer (40 down to 0) */
	int32 WallShake[4] = { 0, 0, 0, 0 };
	int32 RoofShake = 0;
	/** this frame's shake offsets (FUN_80033DBC): per wall along its normal (the frame objects' +0xBE / +0xC0), roof y */
	int32 WallOffset[4] = { 0, 0, 0, 0 };
	int32 RoofOffset = 0;
	/** DAT_800856DC..E2: the unscaled wave of each wall's last shake step, sin(..) >> 6 (-64..64), kept after the timer runs
	 *  out (-63: the step that reaches 0), cleared only at the match start / end (FUN_80034198). The steel cage's climber
	 *  stands on it: his anchor is wave - 2280 into his side (FUN_80041E10) */
	int32 WallWave[4] = { 0, 0, 0, 0 };

	/** the door / hatch items (slots 0..3, 4); set by the game mode */
	struct FSD2CellPanel* Panels[5] = { nullptr, nullptr, nullptr, nullptr, nullptr };

	/** FUN_8003FADC: the anchor (x, z) rotated into side `Side`'s frame is within +-799 across (at that side's door) */
	static bool AtDoor(int32 X, int32 Z, int32 Side);
	static bool AtDoor(const FSD2Fighter& W, int32 Side);
	/** FUN_8003FB38: that side's door is out (DAT_80080E41[side] == 1) and he is at it */
	bool DoorOpen(const FSD2Fighter& W, int32 Side) const;
	bool IsDoorOut(int32 Side) const { return Door[Side & 3] == 1; }

	/** FUN_8003FB70: the side of the anchor's dominant axis (3 x > 0, 1 x < 0, 2 z >= 0, 0 z < 0) -> W+0x580 */
	static int32 DominantSide(int32 X, int32 Z);

	/** the run / whip handlers knock a door out (DAT_80080E41[side] = 1, its item flies: FUN_8003BA14(item, 0x5EC));
	 *  false if it was out already */
	bool KnockDoorOut(int32 Side);
	/** event 0x56 roof crash: DAT_80080E45 = 1, the hatch item goes to the ring (location 0) and flies (0x5EC) */
	bool BreakRoof();
	/** (testing) the hatch lies in the roof again as at the start of the match */
	void MendRoof();
	/** FUN_80034174: a mat impact event (60..63) of a man on the roof (location 10) */
	void ShakeRoof() { RoofShake = 0x28; }

	/** FUN_80033DBC, once per frame after the things: whatever can hit somebody (a strike, a man who runs, a swung weapon) and reaches past
	 *  +-3200 starts that wall's shake (60 ticks, only when under 30), all timers run down and give this frame's offsets */
	void Tick(const TArray<FSD2Fighter*>& Men, const TArray<FSD2Prop*>& Things = {});

	void Reset() { *this = FSD2Cell(); }
};

/** A cell door (type 200, slots 0..3) or the roof hatch (type 201, slot 4): fixed in its frame until knocked out, then
 *  an ordinary class-0 weapon (FUN_800172A4 with C9; what they are like is in IT_CellDoor and IT_CellHatch) */
struct PRJSD_API FSD2CellPanel : public FSD2Prop
{
	explicit FSD2CellPanel(int32 InSlot);

	/** fixed in its frame, as the match begins */
	void PutInItsFrame();

	/** standing in its frame (motion 0x6A3): no collision, not pickable, drawn upright in the door / flat in the hole */
	bool IsFixed() const { return Runner.Id == SD2::Motions().Things.InItsFrame; }

	/** out of the frame: it falls from where it stood and is a weapon like any other when it has landed */
	void KnockOut();

	/** fixed: it shakes with what it hangs in */
	void Shake(int32 ByX, int32 ByY, int32 ByZ);

	virtual ESD2PropState GetState() const override { return IsFixed() ? ESD2PropState::Fixed : FSD2Prop::GetState(); }
	/** the winner screen: it stays in sight and nobody bumps into it any more */
	virtual void OnWinnerScreen() override { Flags |= SD2Flags::NoCollide; }
};

/**
 *  The cell in the level: the frame (4 walls + roof, see-through chain-link material, two-sided, files/Props/Cell) and its
 *  five panel actors. Spawned by the match game mode for C9; it shakes its walls / roof with the FSD2Cell timers.
 */
UCLASS()
class PRJSD_API ASD2CellActor : public AActor
{
	GENERATED_BODY()

public:
	ASD2CellActor();

	/** what it is built from: a steel cage (RE/cage_findings.md 3: one side that shakes and its fixed parts, four times around
	 *  the ring) or a cell (a side and the roof, four doors, the hatch). Set before BeginPlay (SpawnForMatch) */
	UPROPERTY(Transient)
	TObjectPtr<const class USD2CageFeature> Built;

	/** the game state (doors, roof, shake timers; the steel cage uses its wall timers / waves only) */
	FSD2Cell Cell;

	/** the four door actors and the hatch (created in BeginPlay / Setup) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SD2")
	TArray<TObjectPtr<class ASD2CellPanelActor>> PanelActors;

	/** spawn the panels and connect them to Cell (the game mode adds them to its prop list) */
	void Setup();

	/** place the frame (shake offsets) between game frames */
	void Present(float Alpha);

	/** shown or hidden as a whole (the entrance program never draws the cell) */
	void SetCellVisible(bool bVisible);

	/** puts the cage or the cell a match feature describes around the ring */
	static ASD2CellActor* SpawnForMatch(UWorld* World, const USD2CageFeature& Feature);

	/** Testing: doors, roof, shake timers, panel states */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	FString GetDebugState() const;

	/** Testing: knock a door out (0..3) as a crash through it would */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugKnockDoor(int32 Side) { Cell.KnockDoorOut(Side); }

	/** Testing: the roof is whole again, the hatch back in it */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugMendRoof() { Cell.MendRoof(); }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TArray<TObjectPtr<UStaticMeshComponent>> Walls;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Roof;

	/** the parts of the sides that stand still (Built->FixedParts, four of each) */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> CageParts;

	/** Built as a cell, null for a steel cage */
	const class USD2CellFeature* GetCell() const;
};

/** A door / the hatch of the cell (FSD2CellPanel): its mesh standing in the frame, then flat as a weapon */
UCLASS()
class PRJSD_API ASD2CellPanelActor : public ASD2PropActor
{
	GENERATED_BODY()

public:
	ASD2CellPanelActor();

	/** 0..3 door of that side, 4 the roof hatch */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="SD2")
	int32 PanelSlot = 0;

protected:
	virtual int32 DefaultItem() const override { return PanelSlot < 4 ? SD2Item::CellDoor : SD2Item::CellHatch; }
	virtual TUniquePtr<FSD2Prop> MakeLogic() const override { return MakeUnique<FSD2CellPanel>(PanelSlot); }
	virtual void PlaceLogic() override {}
};
