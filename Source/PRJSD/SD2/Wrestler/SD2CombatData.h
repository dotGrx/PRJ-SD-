// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2CombatTuning.h"

/** Move attribute entry (table @0x80086BF4, copied to wrestler +0x44 at move start).
 *  The game's attr0 u32 is Id | Flags << 16, attr1 is Extra. */
struct FSD2MoveAttr
{
	int32 Id = -1;
	uint16 Flags = 0;      // attr0 >> 16: bits 0-1 stat category, 2 KO-capable, 3 reaction modifier,
	                       // 4-6 heavy (full stun), 7 submission, 9-14 stun power
	uint32 Extra = 0x1F;   // attr1: bits 0-5 hit spark, then 6-bit damage to head / body / arms / legs
	uint8 HitSound = 0;    // +0x4C
	uint8 Damage = 0;      // +0x4D (not read by the damage code)

	bool IsHeavy() const { return (Flags & 0x8) != 0; }
	int32 Category() const { return Flags & 3; }
	bool IsKOCapable() const { return (Flags & 0x4) != 0; }
	bool IsFullStun() const { return (Flags & 0x70) != 0; }
	bool IsSubmission() const { return (Flags & 0x80) != 0; }
	int32 StunPower() const { return (Flags >> 9) & 0x3F; }
	void SetStunPower(int32 Sp) { Flags = (uint16)((Flags & ~(0x3F << 9)) | ((Sp & 0x3F) << 9)); }
	int32 Spark() const { return Extra & 0x3F; }
	void SetSpark(int32 S) { Extra = (Extra & ~0x3Fu) | (S & 0x3F); }
	int32 PartDamage(int32 Part) const { return (Extra >> (6 + 6 * Part)) & 0x3F; }

	bool operator==(const FSD2MoveAttr& O) const { return Id == O.Id && Flags == O.Flags && Extra == O.Extra && HitSound == O.HitSound && Damage == O.Damage; }
};

/**
 *  The moves' combat records and the hit / reaction tables in the form the simulation looks them up. All of it comes from the
 *  data assets (DA_SD2_Moves, DA_SD2_Combat); there is no table here.
 */
struct PRJSD_API FSD2CombatData
{
	static FSD2CombatData& Get();

	/** builds the lookups, again when a data asset was edited since; false (and an error in the log) without data */
	bool EnsureLoaded();

	/** FUN_800513DC: the combat record of a motion */
	bool FindMoveAttr(int32 Id, FSD2MoveAttr& Out) const;

	/** FUN_8004A55C: what a motion does to the man playing it (SD2Flags) */
	uint32 MotionFlags(int32 Id, bool bBackstage) const;

	/** FUN_8003FBC8: the motion as the reaction to a hit, null when it is none */
	const FSD2Reaction* FindReaction(int32 Id) const;

	/** FUN_80049B10: the frame of a strike on which Cross goes on with the combination, 0 = it has none */
	int32 ComboFrame(int32 Id) const { return ComboFrames.FindRef(Id); }

	/** FUN_80050BA0: percent of a move's damage by the attacker's offence and the victim's defence (1..5, others count as 1) */
	int32 DamagePercent(int32 Offence, int32 Defence) const;

	/** the stun of an Irish whip by how hurt the victim is (HealthLevel) */
	int32 WhipStun(int32 HealthLevel) const { return Tuning.WhipStun.IsEmpty() ? 0 : Tuning.WhipStun[FMath::Clamp(HealthLevel, 0, Tuning.WhipStun.Num() - 1)]; }

	/** the row of a stick direction (0..7, -1 none) */
	const FSD2StickRule& Stick(int32 Dir) const;
	/** what a direction latched at the press (FSD2Fighter::GrabDir: 0 none, 1 down, 2 left, 3 up, 4 right) picks */
	const FSD2HoldRule& Hold(int32 Latched) const;
	/** FUN_80045758: the direction as it is latched, of a stick direction */
	static int32 Latch(int32 Dir) { return Dir < 0 ? 0 : (Dir >> 1) + 1; }

	/** FUN_80049EE4: what a motion that starts says about the man (SD2State), and all states that motions decide */
	uint32 StatesOf(int32 Motion) const { return States.IsValidIndex(Motion) ? States[Motion] : 0; }
	uint32 StatesOfMotions() const { return AllStates; }
	/** the walk by where he goes: the angle of the stick less the angle he looks along */
	const FSD2WalkRule& Walk(int32 Dir, int32 LookAngle) const;
	/** the motion of a swing with a long weapon by the direction latched at the press (FSD2Fighter::GrabDir) */
	int32 LongWeaponSwing(int32 Latched) const { return Tuning.LongWeaponSwings.IsValidIndex(Latched) ? Tuning.LongWeaponSwings[Latched] : 0; }

	/** the radius of a grab's reach points: the arms' attack radius */
	int32 GrabRadius = 0;

	/** the records in the order of their motion number */
	TArray<FSD2MoveAttr> MoveAttrs;

	/** those of motions SD2 has none for (only without its faults) */
	TMap<int32, FSD2MoveAttr> MissingAttrs;

	/** the frame in which a move hurts although its motion does not say so, -1: it does */
	int32 MissingHitAt(int32 Id) const;

	/** the tables that are read as they are */
	struct FTuning
	{
		TArray<FSD2StickRule> StickRules;
		TArray<FSD2HoldRule> HoldRules;
		TArray<FSD2WalkRule> WalkRules;
		TArray<int32> LongWeaponSwings;
		int32 RunStep = 0;
		FSD2HeadTurn HeadTurn;
		TArray<FSD2HitShape> HurtShapes, AttackShapes;
		TArray<FSD2GrabReach> GrabReaches;
		TArray<FSD2DamageRow> DamageByAbility;
		TArray<int32> WhipStun, SideHits, Knockdowns, FrontHits, WholeRingFinishers;
		TArray<FSD2Reaction> Reactions;
		FSD2SparkRule Sparks;
		FSD2FightRules Rules;
		FSD2MoveAttr BlowOfAThing, ShovedOff;
		TMap<int32, int32> MissingHits;
	} Tuning;

private:

	static constexpr int32 NumMotionIds = 0x4000;            // a motion number has 14 bits
	TArray<uint32> Flags[2];                                 // [backstage][motion number]
	TArray<uint32> States;                                   // [motion number]
	uint32 AllStates = 0;
	TMap<int32, int32> ReactionIndex;
	TMap<int32, int32> ComboFrames;
	uint32 Revision = 0;
	bool bLoaded = false;
};
