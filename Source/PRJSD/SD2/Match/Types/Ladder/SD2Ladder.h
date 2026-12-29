// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Arena/SD2Prop.h"
#include "SD2Ladder.generated.h"

struct FSD2Fighter;
struct FSD2Rng;

/**
 *  The ladder (item type 0x35, class 6, C2.PAC STG2/LADD: record 0 lying, record 1 the standing A-frame; MOT/LAD 0x640..0x662;
 *  RE/ladder_tlc_findings.md). LADDER (C7) and TLC (CD) put it in item slot 0 (FUN_80017278 / FUN_800172A4).
 *
 *  As an item it is a movable class-6 weapon like any other (pick-up 0xE1 / 0x5E4, carry 0x5DE.., swings 0x5E8..0x5EA,
 *  throws, the carry runs 0x5EE / 0x5EF), plus:
 *  * R1 while carrying it: 0x648 sets it up - its sel-1 track turns it on end (`B0 10`: record 1) and its `52 (136, -1628)
 *    turn 0x800` stands it 1632 ahead of the carrier, facing him; then resting standing (0x5DD var 6);
 *  * FUN_8002F234 (its contact callback: a wrestler's attack volume touched it): a man running into it standing - 0x641 (he
 *    climbs it: his anchor and facing become its own, 2400 up, then 0x640 on top), whipped - 3 in 4 (FUN_80025040) it
 *    falls on him (0x65F, 0x65E lying under it) else it falls (0x647) and he 0x12D; running into it lying - 0x35. Any other
 *    touch of the standing ladder (a reach 0xDC at its foot, a strike) rocks it unless a COIN keeps a man on it steady:
 *    1 in 4 it falls (0x647 var 6), else it wobbles (0x647 var 0: 25 frames of code-driven sway) - either way the man on
 *    top falls (0x640 / 0x642: ladder not 0x5DD -> knock-back 0x294);
 *  * the wrestler motions of the ladder (FUN_8004AA4C, W+0x33E = its slot): 0x640..0x65D link him to it (no push) with his
 *    anchor x / z on its (0x641: its whole transform, from the nearer side, facing a man already on it); 0x65E..0x661 make
 *    it play their sel-1 track on him (attached, still solid); out of them it goes back to resting (FUN_8002E8FC).
 */
struct PRJSD_API FSD2Ladder : public FSD2Prop
{
	FSD2Ladder();

	/** FUN_8002F234: a man's attack touched it (the run, the whip, the bump rules above) */
	virtual void OnTouched(FSD2Fighter& By, const TArray<FSD2Fighter*>& Men) override;

	/** FUN_8003F6A4: a ladder motion (0x640..0x667) */
	static bool IsLadderMotion(int32 Id) { return SD2::Motions().Ladder.Ladder.Has(Id); }
	/** standing (resting 0x5DD): climbable, the man on top stays up */
	bool IsStanding() const { return Runner.Id == SD2::Motions().Things.Stands; }

	/** the wobble (0x647 var 0): the way it leans (+0x2E4), its phase (+0x2E8, +0xA0 a frame) and how far (+0x2EC, 100 down 4 a frame) */
	int32 WobbleAxis = 0;
	int32 WobblePhase = 0;
	int32 WobbleAmp = 0;

	/** how often it has been touched (tests) */
	int32 TouchCount = 0;

protected:
	virtual void AfterTick() override;
};

/**
 *  The title hanging over the ring (C7 on the ring stages: FUN_80030CBC(0, -6000, 0, stage item set) -> FUN_80030D24 /
 *  update FUN_80030EC4; RE/ladder_tlc_findings.md): the stage's item record 1 (the belt, type 0x01) on a 3000 cable from a
 *  pivot 9200 up, swinging as a pendulum (h, v on a 4096 circle, gravity 100, random pushes, a push on every pad rumble),
 *  its swing plane turning 10 a frame, the belt spinning 0x40 a frame about its long axis (the belt hangs at (0, -6200, 0)
 *  at rest). A man in 0x642 (frames 0x1D..0x26) or 0x643 var 110 (frames < 7) whose hand (bone 11 x (200, 0, 0)) is within
 *  400 of it grabs it: FUN_8003EF34(his target, 6, him) - result 6 - and it stays in his hand (bone 11). It stops (and is no
 *  longer drawn) once the match is over (DAT_8008BD0C).
 */
struct PRJSD_API FSD2Prize : public FSD2Prop
{
	FSD2Prize();
	virtual bool HasContact() const override { return false; }   // an object of its own, not an item
	virtual void GameFrame(const TArray<FSD2Fighter*>& Men) override;
	virtual void LateStep() override {}

	/** P+0x24 / +0x26: the pendulum point on its 4096 circle; +0x2C / +0x2E its velocity; +0x3C the push timer; +0x1C (unused
	 *  yaw), +0x34 the swing plane's yaw, the belt's spin (its item's +0xB8) */
	int32 H = 0, V = 0, VH = 0, VV = 0;
	int32 Timer = 0;
	int32 Yaw1C = 0;
	int32 PlaneYaw = 0;
	int32 Spin = 0;
	/** the swing angle of the frame (+0x14) */
	int32 Theta = 0x400;
	/** P+0x44 / P+0x40 */
	bool bGrabbed = false;
	FSD2Fighter* Grabber = nullptr;
	/** DAT_8008BD0C: frozen and hidden */
	bool bMatchOver = false;

	/** FUN_80030D24: one RAND() for +0x1C */
	void Init();
	/** somebody was hit in this frame, his pad shakes (FUN_80049878 sets DAT_8008BDCC; the object pass clears it each frame) */
	TFunction<bool()> HitThisFrame;

	/** a hand within reach (FUN_80030EC4's grab test) */
	static FVector HandPoint(const FSD2Fighter& W);
	static bool InGrabWindow(const FSD2Fighter& W);

protected:
	/** where the pendulum has it (ModelR, ModelT) */
	void Hang();
};

/** The ladder (prop 0x35): lying / standing models (files/Props/Casket SD2_Ladder_Lying / _Standing) */
UCLASS()
class PRJSD_API ASD2LadderActor : public ASD2PropActor
{
	GENERATED_BODY()

public:

	/** Testing: the ladder standing (0x5DD var 6, record 1) at (x, z) facing f, on the ground of that place */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugStand(int32 X, int32 Z, int32 Facing);

protected:
	virtual int32 DefaultItem() const override { return SD2Item::Ladder; }
	virtual TUniquePtr<FSD2Prop> MakeLogic() const override { return MakeUnique<FSD2Ladder>(); }
};

/** The title over the ring (FSD2Prize) */
UCLASS()
class PRJSD_API ASD2PrizeActor : public ASD2PropActor
{
	GENERATED_BODY()

public:
	ASD2PrizeActor();

	/** hangs an item over the ring */
	static ASD2PrizeActor* SpawnForMatch(UWorld* World, const USD2ItemData* Prize, FSD2Rng& Rng);

protected:
	virtual int32 DefaultItem() const override { return SD2Item::TitleBelt; }
	virtual TUniquePtr<FSD2Prop> MakeLogic() const override { return MakeUnique<FSD2Prize>(); }
	virtual void PlaceLogic() override {}
};
