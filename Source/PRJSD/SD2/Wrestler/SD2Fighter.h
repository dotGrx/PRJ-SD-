// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Wrestler/SD2CombatData.h"
#include "SD2/Wrestler/SD2Locomotion.h"
#include "SD2/Core/SD2Math.h"
#include "SD2/Data/SD2MoveData.h"
#include "SD2/Data/SD2StateMotions.h"
#include "SD2/Match/SD2MatchRules.h"
#include "SD2/Motion/SD2MotionPlayer.h"
#include "SD2/Wrestler/SD2ObjectPass.h"
#include "SD2/Wrestler/SD2Body.h"

class UDataTable;

enum class ESD2PadShake : uint8;

/** What a wrestler is doing (the game keys most of this off the current motion id) */
enum class ESD2FighterState : uint8
{
	Free,       // standing locomotion: idle / walk / run, takes button input
	Blocking,   // Square held: block motion 0xDE
	Action,     // playing a strike, taunt, reaction, exit / entry, or a stun loop
	Paired,     // in a grapple with Partner, both tracks of one motion
	Down,       // lying (motion 0 face up, 1 / 2 face down) until the stun counter runs out
};

/** What the computer players see of a man: the bits of FSD2Fighter::StateWord (W+0x224) */
namespace SD2State
{
	enum : uint32
	{
		Stands				= 0x1,								// free to act, empty-handed or with a thing in his hands
		Walks				= 0x2,
		Runs				= 0x4,
		Dazed				= 0x8,								// on his feet
		FaceUp				= 0x10,
		FaceDown			= 0x20,
		LiesOnATable		= 0x40,
		OnTheRopes			= 0x80,
		DazedInTheCorner	= 0x100,
		InTheCasket			= 0x200,
		SitsInTheCorner		= 0x400,
		HasAThing			= 0x800,							// in his hands
		PicksUp				= 0x1000,
		Strikes				= 0x2000,
		Reaches				= 0x4000,							// for a hold
		StandsOnATable		= 0x8000,
		OffTheRopes			= 0x10000,
		PushesOffTheRopes	= 0x20000,							// the ropes behind him
		OnTheTopRope		= 0x40000,
		ClimbsTheCorner		= 0x80000,
		IsHit				= 0x100000,
		CaughtStriking		= 0x200000,							// his strike was reversed
		OnLadderOrCage		= 0x400000,
		IsWhipped			= 0x800000,
		IsHeld				= 0x1000000,						// one of the two in a hold
		Taunts				= 0x2000000,
		Pins				= 0x4000000,
		Guards				= 0x8000000,
		GetsUp				= 0x10000000,
		OnTheApron			= 0x20000000,
		ReachesForTheTag	= 0x40000000,
		Tags				= 0x80000000,
	};

	constexpr uint32 Of(ESD2ManState State) { return 1u << (uint32)State; }

	// sets the computer players ask about
	constexpr uint32 DoesNothing = Stands | Walks | Runs | Dazed | FaceUp | FaceDown | LiesOnATable | DazedInTheCorner | InTheCasket | SitsInTheCorner;
	constexpr uint32 Helpless = Dazed | FaceUp | FaceDown | LiesOnATable | OnTheRopes | DazedInTheCorner | InTheCasket | SitsInTheCorner;
	constexpr uint32 Busy = PicksUp | Strikes | IsHit | IsWhipped | IsHeld | Taunts | GetsUp;
	constexpr uint32 OnHisFeet = Stands | Walks | Dazed | DazedInTheCorner | HasAThing | Taunts;
	constexpr uint32 CanBeHit = Stands | Walks | Dazed | OnTheRopes | DazedInTheCorner | SitsInTheCorner | HasAThing | PicksUp | Strikes | Reaches | StandsOnATable
		| OnTheTopRope | IsHit | CaughtStriking | Taunts | OnTheApron | ReachesForTheTag;
}

/**
 *  One wrestler's game logic at the 30 Hz game rate: locomotion, button input, the motion runner
 *  and its event records, the strike / grapple / reaction rules, the stun counter, location (in the
 *  ring / on the floor) and body collision of the SmackDown! 2 match code.
 *  Positions are PS1 world units. Unreal-side presentation lives in ASD2Wrestler.
 */
struct FSD2Fighter : public ISD2MotionEvents, public FSD2Body
{
	FSD2Fighter()
	{
		NumSpheres = 3;
		BodyRadius = SphereR[0] = 350;
		SphereR[1] = 340;
		SphereR[2] = 330;
	}
	virtual FSD2Fighter* AsMan() override { return this; }

	friend struct FSD2ObjectPass;                    // steps him in the frame's order
	friend struct FSD2Prop;                          // a table he falls on, a chair in his hands
	friend class USD2EntranceShow;                   // stands him up for his walk-out
	friend struct FSD2ReplayMan;                     // tests: puts him into a recorded state
	// ---- character data
	TArray<int32> Moveset;                 // CHAR +0x17A, 76 motion ids, see ESD2MoveSlot
	/** the motion in one of his slots, 0 = none */
	int32 Move(ESD2MoveSlot Slot) const;
	TArray<FIntVector> BoneOffsets;        // EMD body bone offsets
	int32 BodyScale = 4096;                // CHAR +0x102 (4.12): skeleton / mesh size
	int32 Index = 0;

	FSD2Fighter* Opponent = nullptr;

	/** every wrestler in the match (corner occupancy looks at all of them) */
	TArray<FSD2Fighter*> Everyone;

	/** Match rules (null = the one-on-one defaults) */
	const struct FSD2MatchRules* Rules = nullptr;
	const FSD2MatchRules& MatchRules() const;

	/** The match's props (tables, steps): collision spheres, things to crash into, climb and break */
	const TArray<struct FSD2Prop*>* Props = nullptr;

	/** the cage walls of rule BB (the steel CAGE and the cell: FSD2Cell's shake timers DAT_800856D0 and waves DAT_800856DC,
	 *  which the steel cage's climb reads); null without BB */
	struct FSD2Cell* CageWalls = nullptr;

	/** W+0x33E: the thing his motions with things refer to (the one he reaches for or holds, the ladder he ran into, climbed or lies
	 *  under, the table he fell on). It stays set when he is done with it */
	struct FSD2Prop* SlotProp = nullptr;
	/** the thing in his hands, null = none */
	struct FSD2Prop* Carried() const;
	/** the thing in a slot of the match (DAT_80080668[n]): 0..3 what the match brings, 4..7 the arena's; null = none */
	struct FSD2Prop* ThingInSlot(int32 InSlot) const;
	/** FUN_80049878: his pad shakes, for a hit, a grapple's damage, a hit with a thing */
	void ShakePad(ESD2PadShake How);
	/** somebody's pad was to shake in this game frame, whether a player holds it or not: DAT_8008BDCC, which the hanging prize reads (a
	 *  push). The object pass clears it */
	bool bPadShakes = false;
	/** W+0x340: the way to the item he reaches for (0xE1) */
	int32 PickFacing = 0;
	/** W+0x584: the facing of the end of the table he stands on, -1 none (he jumps off along it) */
	int32 TableFacing = -1;
	/** W+0x588 / +0x58C: where the ladder stood when he took off from it */
	FIntPoint LadderAt = FIntPoint::ZeroValue;
	/** W+0x580 (FUN_8003FB70): the ring side he was last on when the HARDCORE swap was tried (0 -z, 1 -x, 2 +z, 3 +x) */
	int32 ApronSide = 0;

	/** the model part record *(W+0xC4) (FUN_8003AF0C events B0 / B1..B8): 8 groups (hands, face...) each showing a
	 *  variant; [8..15] keep the previous values. RE/part_variants_findings.md */
	uint8 PartVariant[16] = {};
	/** W+0x230 sock on (0xC on groups 6/7), W+0x231 elbow pad state (1 worn, 2 thrown -> group 6 = 0xB; 10 = Mankind),
	 *  W+0x234 a create-a-wrestler body */
	uint8 PartRule230 = 0, PartRule231 = 0, PartRule234 = 0;
	/** set from the model (parts.json) before Init: W+0x231 at load, B0 6x giving face 8, the variants each group has */
	uint8 PartLoad231 = 0;
	/** what his outfit brings that he can put on or throw off */
	ESD2BodyExtra Extra = ESD2BodyExtra::None;
	bool bPartB06Gives8 = false;
	/** W+0x56C: the women's walk (variant 1 of the walk motions) */
	bool bWomansWalk = false;
	uint32 PartAvailable[8] = {};
	/** FUN_800616BC: a group whose value has no variant goes back to its saved value; still none = nothing drawn */
	void ResolveParts();
	/** tests: back to idle; one single-byte part event (B1..B8) */
	void BackToIdleForTest() { BackToIdle(); }
	/** tests: FUN_80050A24 / FUN_80050920 eligibility (FallsCount) */
	bool FallsCountForTest() const { return FallsCount(); }
	void ApplyPartEventForTest(uint8 Op) { const uint8 Chunk[1] = { Op }; HandleMotionEvents(Chunk, 1); }
	bool IsPartShown(int32 Group) const { return PartAvailable[Group] == 0 || (PartVariant[Group] < 32 && (PartAvailable[Group] & (1u << PartVariant[Group]))); }
	/** bumped on every part change (the wrestler actor swaps meshes when it differs) */
	int32 PartChanges = 0;

	/** playing an entrance (EXE/0000): the motion and its anchor events only; no input, ring, collision or rope tracks */
	bool bEntrance = false;

	/** entrance tracks: photo flashes (0x64..0x67, level), screen tile (0x26, v), global fades (0x1B / 0x1C, n) go to the
	 *  entrance lighting instead of the arena */
	TFunction<void(uint8 Op, int32 Value)> OnEntranceEvent;

	/** he plays in a scene of the season's stories (FSD2ScenePlay): it is asked about every event of his motion first; true: that was all of it */
	TFunction<bool(const uint8* Event)> OnStoryEvent;
	/** ...and it is the last part of the scene: his ropes stay where they are pulled to */
	bool bHoldsTheRopes = false;
	/** a part of the scene begins: his track of its motion, from this place on */
	void BeginStoryPart(int32 Id, int32 Track, const FIntVector& At, int32 Facing, bool bOnTheMat);
	/** a step of the scene: his motion, then the bones */
	void StoryThink();

	/** makes him one of an entrance: at the origin, straight, before his first motion. bOwnSize: he keeps his size */
	void EnterStage(bool bOwnSize);

	/** one entrance tick (EXE/0000 FUN_800B0FB0 task list, one per movie frame) */
	void EntranceThink();

	/** an entrance part (or the first clip) starts, var 0 (FUN_800B27F4): with track 0 a new camera shot. Presentation: the
	 *  part's first keys are reached at once (FSD2MotionPose::SnapNextKeys) instead of the game blending the joints and
	 *  the root from the last part's pose over the keys' 1..n frames, which played as the body sliding into the part
	 *  after the camera had cut. Nothing in the entrance reads the pose (no contacts), so only the look changes */
	void StartEntrancePart(int32 Id, int32 Track = 0);

	/** testing: off = the game's own blend into a part's first keys */
	static bool bSnapEntranceParts;

	/** FUN_8004DBC8: hit by a weapon (By = its carrier or thrower) */
	void TakeItemHit(FSD2Fighter* By, const FVector& Contact, uint8 Parts, const FVector* From = nullptr);

	/** FUN_8003FC20: the motion is in the reaction info table @0x800888D0 (bumps and knockdowns) */
	static bool IsReactionTableId(int32 Id);

	/** the carry motions keep the weapon in his hands (FUN_8004AA4C LAB_8004BB98) */
	static bool IsCarryMotion(int32 Id);
	/** FUN_8001C568 / FUN_8001C0C8 (the per-axis box test, the first victim part touched; -1 none): strikes, grab reaches and
	 *  the items' attack volumes (FSD2Prop::OnTouchedMan) */
	static int32 TouchParts(const TArray<FSD2Sphere>& Hurt, const TArray<FSD2Sphere>& Atk, FVector& OutContact);

	/** The ring's ropes / turnbuckles / mat (shared by both wrestlers; null = no ring) */
	struct FSD2RingSim* Ring = nullptr;

	/** 0x8008BD24: the crowd, stirred up by what he does; null = nobody watches */
	struct FSD2Crowd* Crowd = nullptr;

	/** sound id (VAB2 bank, 1..135) and volume (100 = normal) */
	TFunction<void(int32 SoundId, int32 Volume)> OnSound;

	/** a role-0 motion / variant started (FUN_800472D4: the camera tracks of the move), (id, variant, the shot picked: sel 50..54, -1 none) */
	TFunction<void(int32 Id, int32 Var, int32 Shot)> OnMotionCamera;

	/** CAMERA ANGLE (pause menu, 0x80095E88): the moves show their own camera shots */
	bool bCameraAngles = true;

	/** gameplay notifies from the motion events and the match logic (name, value), like anim notifies:
	 *  MotionStart (id), Takeoff / Flight / Landing, AttackBegin (mask) / AttackEnd, GrappleDamage, StunAdded,
	 *  MatImpact (power), Snap (mode), Align (mode), Rebase, Sound (id), HitLanded (reaction) */
	TFunction<void(FName Notify, int32 Value)> OnNotify;

	/** sparks fly from a hit */
	TFunction<void(const FVector& At, int32 Count)> OnSparks;

	/** his pad shakes */
	TFunction<void(ESD2PadShake How)> OnShakePad;
	void Notify(FName Name, int32 Value = 0) const { if (OnNotify) { OnNotify(Name, Value); } }

	// ---- state
	FSD2Locomotion Loco;                   // anchor x / z and facing live here
	int32 AnchorY = SD2::MatY;             // anchor height (+0x14E): mat -1200, floor 0
	FSD2MotionRunner Runner;
	/** what he is doing, by his motion (UpdateState): for the presentation and the tests */
	ESD2FighterState State = ESD2FighterState::Free;
	FSD2MoveAttr Attr;
	/** W+0x31C: the man of his last paired move; he himself after a motion of his own (FUN_8003FD78) */
	FSD2Fighter* Partner = nullptr;
	/** the man he is in a move with now, null = none */
	FSD2Fighter* PairedWith() const { return State == ESD2FighterState::Paired && Partner != this ? Partner : nullptr; }

	uint16 PadHeld = 0;
	uint16 PadPressed = 0;
	/** W+0x1EC: the buttons pressed since the motion asked for them (a run, a roll, a strike of a combo, a whip) */
	uint16 PressLatch = 0;
	/** W+0x358 / +0x35A: the last direction tapped and the frames left to tap it again (the quick step) */
	int32 TapDir = -1;
	int32 TapTimer = 1;

	/** pad direction latched at the grapple press (+0x34C: 0 none, else dir/2+1) */
	int32 GrabDir = 0;

	/** the parts that attack (+0x50, event 0x57) while flag 0x10 is on (57 .. 5E, or running) */
	uint8 AttackMask = 0;
	bool IsAttacking() const { return (Flags & SD2Flags::Attacking) != 0; }
	/** this frame's volumes, built at its end from the bones of its handler (FUN_80040B74); empty = nothing to hit / no attack */
	TArray<FSD2Sphere> HurtVolumes, AttackVolumes;
	/** the bottom of the box round his body (*(*(W+0x368)+0x24)+6): the lowest point where he can be hit (+y is down) when somebody last asked for
	 *  that box. In a hold nobody does */
	int32 BodyBottom = 0;
	/** whom this attack window has touched already */
	FSD2TouchList Touched;
	/** the frame he is stepped in (null: a wrestler on his own) */
	FSD2ObjectPass* Pass = nullptr;

	/** rope side the wrestler is working with (+0xA4): 0 = -z, 1 = -x, 2 = +z, 3 = +x */
	int32 RopeSide = 0;

	/** sent running by an Irish whip (+0x1FB): rebounds can stumble */
	bool bWhipped = false;

	/** corner quadrant of the body (+0x1F9): 0 (-x,-z), 1 (-x,+z), 2 (+x,+z), 3 (+x,-z) */
	int32 CornerIdx = 0;

	/** DAT_8008BD0C, the match is over (winner screen): rope side and corner are no longer tracked */
	bool bMatchOver = false;

	/** corner a run is aimed at (+0x1FA, -1 = straight run) */
	int32 CornerRun = -1;

	/** Irish whip: direction latched at frame 9 (+0x1FC, 0..7 / 0x80 + angle/32) */
	int32 WhipDir = 0;

	/** counter window (+0x350, RE/reversal_findings.md): -1 closed, else frames since it opened (0..20, then -1);
	 *  FUN_80049E88 = 0..8 in a reversible (0x200000) motion. Opened by Square in a reversible motion
	 *  (FUN_8004578C), by Square + a fresh stick direction from idle / walk (walk handler, 0xDE var 2), or by a
	 *  direction while blocking / staggered by a blocked hit (0xDE var 2) */
	int32 ReverseTimer = -1;
	/** +0x206: block re-entry cooldown (30 after a block turned into a reversal tap), signed byte, -1 at load */
	int32 BlockCooldown = -1;
	/** W+0x378..0x397: the stick direction of this frame and the 31 before it (0..7, -1 none; bzero at load); the steel
	 *  cage's climb mash (FUN_80041E10, 0x60F) counts the changes in its first 30 entries */
	int8 StickHist[32] = {};

	/** +0x35C: the downed man grabbed was face up (or slumped in a corner) */
	bool GroundGrabFaceUp = true;

	/** +0x1EE: strike combo step (1 after the first Cross, 2 after the second), read on its chain frame (table 0x80088BB4) */
	int32 ComboStep = 0;

	/** who is coming down on this man with his finisher off the top (the objects of FUN_800475B0) */
	struct FDiver
	{
		const FSD2Fighter* Man = nullptr;
		int32 Finisher = -1;
	};
	TArray<FDiver> Divers;
	/** he can't roll or sell, and getting up puts him back down */
	bool IsHeldDownByDive() const { return (BaseFlags & SD2Flags::HeldDown) != 0; }

	/** W+0x1F6: set right before his finisher starts (FSD2SpecialRules::FinisherShows), runs down with the frames. The start sees it full:
	 *  can knock out, the full stun, more stun power */
	int32 FinisherTimer = 0;
	/** the finisher he has begun in this frame, if he throws something off in it that he wears: whoever runs the match makes that thing
	 *  (FSD2ThrownOff) and takes this back */
	const USD2MoveData* ThrowsOff = nullptr;
	/** frames since a motion that nothing follows ended */
	int32 FramesPastEnd = 0;

	/** +0x360: the downed-grab move waiting while the grabber turns the man over first (5C 0A..0D mismatch) */
	int32 TurnOverMove = 0;

	/** +0xB0: the flags (SD2Flags) every motion starts from; the motion's own come on top */
	uint32 BaseFlags = SD2Flags::Solid;

	/** stun counter (+0x78), frames: lying / dazed wrestlers wait for it to run out */
	int32 Stun = 0;

	/** damage (+0x68, FUN_80050BA0): head / body / arms / legs, 120 each; a part at 0 or less is broken
	 *  for the rest of the match */
	int16 Hp[4] = { 120, 120, 120, 120 };
	int16 HpMax[4] = { 120, 120, 120, 120 };
	/** so much less in every part from the start */
	void BeginHurt(int32 By);

	/** +0x7C: stun power of the last move that hit (scales the knock-out / big-hit / pin rolls) */
	int32 StunPower = 0;

	/** W+0xA7 (SD2Defeat): his match is decided; +0xA8 = by whom. He can't be hit and never gets up again */
	uint8 Decided = SD2Defeat::None;
	int32 DecidedBy = -1;
	void Decide(uint8 How, int32 By)
	{
		Decided = How;
		DecidedBy = By;
		Deeds.BeatenWithASpecial += FinisherTimer > 0 ? 1 : 0;
		if (FSD2Fighter** Who = Everyone.FindByPredicate([By](const FSD2Fighter* X) { return X && X->Index == By; }))
		{
			(*Who)->Deeds.WonWithASpecial += (*Who)->FinisherTimer > 0 ? 1 : 0;
		}
	}

	/** What he has done against the rules and to whom, until the referee has seen it (FSD2Referee::JudgeFouls). Only in a match with disqualifications. */
	ESD2Foul Foul = ESD2Foul::None;
	int32 FoulAgainst = -1;
	/** he has hit somebody: is that a foul? */
	void NoteFoul(const FSD2Fighter& V, bool bWithAThing = false);
	/** the motion he turns somebody's attack round with, as long as he is in it: he only defends himself */
	int32 DefendsWith = -1;

	/** SmackDown! special meter (+0x576 / +0x578 / +0x57A): only damage dealt fills it; a full meter (100) becomes
	 *  a stored special while Stock < MaxStock. A stored special is spent on the finisher (L1) or by the victim of
	 *  one to shrug it off (L1 within 20 frames) */
	int32 SpecialMeter = 0;
	int32 SpecialStock = 0;
	int32 SpecialMaxStock = 2;                // character select default: stock 0, max 2 (0..5)
	/** match option DAT_80080923: meter speed, K = {2, 3, 4, 5}[option] */
	int32 MeterSpeed = 0;
	/** +0x1F2: the finisher's situation is on (L1 would start it now): the HUD flashes */
	bool bSpecialReady = false;
	/** +0x207: frames left to answer a finisher with a stored special */
	int32 SpecialBurnWindow = -1;

	/** FUN_8004580C: meter gain for damage dealt */
	void GainSpecial(int32 Dealt);

	// ---- CPU AI inputs (FSD2CpuController; RE/ai_architecture_findings.md 8, RE/ai_port_notes.md)
	/** W+0x482 team; -1 = a one-man team (the slot Index) */
	int32 Team = -1;
	int32 TeamId() const { return Team >= 0 ? Team : Index; }
	/** W+0x47C: what he is here for (somebody who runs in later is a manager once he is there) */
	ESD2MatchRole ControlType = ESD2MatchRole::Wrestler;
	/** W+0x484: game frames until he runs in, 0 = he does not */
	int32 ArrivesIn = 0;
	/** FUN_8003F3B8: a tag partner at his place on the apron, or taking it */
	bool WaitsOnTheApron() const;
	/** W+0x480 a human plays him (his AI does not run); W+0x481 a human pad shares his slot (apron hand-off) */
	bool bHuman = false;
	bool bHumanSlot = false;
	/** tag teams: W+0x32C the partner, W+0x200 the frames left until the computer has the man who was tagged out (-1 none),
	 *  W+0xAB the pad, W+0x483 one pad plays the whole team (it goes over with the tag) */
	FSD2Fighter* TagPartner = nullptr;
	int32 HandOver = -1;
	int32 PadIndex = -1;
	bool bSharesPad = false;
	/** W+0xA6 (SD2Role) */
	uint8 MatchRole = SD2Role::Legal;
	/** W+0x203 (FUN_80041E10): frames of a scripted entry left (SLOBBER KNOCKER's next opponent, 0x46 from FUN_80019734):
	 *  while it runs his pad is ignored and AC |= 0x401004 (not grabbable, no boundary, not pushed); at 0 those bits go
	 *  from AC and B0 and W+0x350 = 0 (TickTimers) */
	int32 EntryTimer = 0;
	/** W+0x90 (damage +0x28): slot of the last attacker (FUN_80050BA0), -1 none; the AI clears it when it retargets */
	int32 LastAttacker = -1;
	/** W+0x94 (damage +0x2C): hit counter (FUN_80050BA0 ++); the AI acks it back to 0 two ticks later (FUN_800542C0) */
	int32 HitFlag = 0;
	/** W+0x224: what the computer players see of his state (SD2State). The bits of the motion are noted when it starts; the others then and at the
	 *  end of each of his frames, so a hold that has just begun is in it a frame later */
	uint32 StateWord = 0;
	/** FUN_80049EE4 (a new motion) / FUN_8004A3C4 (the end of his frame): StateWord */
	void NoteState(bool bNewMotion);
	/** W+0x1F4: motion of the finisher that started (FUN_80041958), -1 none; the AI's finisher override resets it */
	int32 SpecialMotion = -1;
	/** W+0x378: head of the stick history, d-pad direction 0..7 of this frame's held buttons (FUN_800512FC), -1 none */
	int32 StickDir = -1;
	/** W+0x478 (CHAR +0x167): his chances when the computer plays him, and those he has as the special referee; null = the default of DA_SD2_AI */
	const UDataTable* CpuProfile = nullptr;
	const UDataTable* CpuProfileAsReferee = nullptr;
	/** the wrestler's number (W+0x474, CHAR/nnnn), -1 = none */
	int32 CharId = -1;
	/** CHAR +0x256: the weapon he brings to a hardcore match, 0 = a random one */
	int32 HardcoreWeapon = 0;
	/** moves of his moveset that are not in the move library, or not with these values, by motion number */
	TMap<int32, FSD2MoveAttr> OwnAttrs;
	/** the match's shared RNG (SD2Rng.h, RAND() table walk); null = this wrestler's own stream (port default) */
	struct FSD2Rng* SharedRng = nullptr;

	// ---- SPECIAL REFEREE / more than two wrestlers (RE/special_referee_findings.md)
	/** the match's referee object (*PTR_DAT_8008BD20): a special referee's L2 counts into it (0xBE / 0xBF), a hit on a
	 *  counting man ends its count; null = no referee (tests) */
	struct FSD2Referee* Referee = nullptr;
	/** W+0x57C: this man started the count now running (his 0xBE / 0xBF); FUN_8004EF00 clears it on everyone */
	int32 RefCounting = 0;
	/** W+0x324: the target's slot (W+0x328 = that wrestler, Opponent); R2 steps it to the next valid slot, held > 10 frames
	 *  picks the nearest of the next three (FUN_8004117C), FUN_8003EF80 checks it every frame */
	int32 TargetSlot = -1;
	/** W+0x320 / +0x322: the angle and the distance to the target, pelvis to pelvis (FUN_8003EF80, before the motion step) */
	int32 TargetAngle = 0;
	int32 TargetDist = 0;
	/** W+0x1FF: frames R2 has been held */
	uint8 R2Held = 0;
	/** more than two wrestlers (a special referee, handicap, triple threat...): target slots, contacts with everyone */
	bool IsMultiMan() const { return Everyone.Num() > 2; }
	/** FUN_8003EF80: W+0x324 -> W+0x328, skipping empty / own / inactive slots and men out of the match (A6 5, A6 4 unless I
	 *  am too); none after 5 tries = no target. Then the angle and the distance to him */
	void ResolveTarget();
	/** FUN_80015FA0 (load, a special referee present): the target = the first wrestler of another team in slot order */
	void TargetFirstEnemy();
	/** a man just made: in his stance, but no frame of it seen yet */
	void DropPose();
	/** and what he is before a match: in his stance for a while already */
	void TakeStance();
	/** a man made during the match, in the memory of the one he replaces (FUN_80019734): no bone of his stands anywhere before his first turn,
	 *  and what nobody sets is still the other's - where his body was, his ropes, the way he grabbed */
	void InheritFrom(const FSD2Fighter& Before);
	/** a hit on this man (strike, grapple damage, item, shove): FUN_8004EF00 if he is counting (W+0x57C) */
	void EndRefereeCountOnHit();

	/** A9 (+0xA9): this wrestler's last grapple or cover won the big-hit roll; a pin without it is always
	 *  kicked out (at count 2 or 3) */
	bool bPinArmed = false;

	/** FUN_8004F668: rope break for a pinned / held wrestler (in the ring, body 100 past a rope line) */
	bool IsAtRopes() const { return bAtRopes; }
	bool ReachesRopes();
	/** +0x202: as of the head of his handler */
	bool bAtRopes = false;

	/** +0x84: attribute record of the last hit taken */
	FSD2MoveAttr LastHitAttr;

	/** character stats 1..5 per move category (CHAR +0x172 / +0x176): offence picks the damage
	 *  multiplier row, defence the column */
	uint8 Offence[4] = { 1, 1, 1, 1 };
	uint8 Defence[4] = { 1, 1, 1, 1 };

	/** pelvis displacement of the last evaluated step (+0x1A4) */
	FVector PelvisVel = FVector::ZeroVector;

	/** in the air (the variants 110 / 111 / 112 of any motion: take-off, fall, landing; 0x294 knocked away): the way he is
	 *  carried (+0x1E4) and the fall speed (+0x19E) */
	FIntVector TumbleVel = FIntVector::ZeroValue;
	int32 TumbleVY = 0;
	/** the steel cage's falls 0x614 / 0x616 (FUN_80041E10): the root's step back toward the ring (W+0x1A0: 60, -2 a frame
	 *  down to 20); the fall speed is TumbleVY (W+0x19E: 100, +22 a frame) */
	int32 CageStepZ = 0;
	/** W+0x1F8: extra motion steps this frame (0 at every Think, FUN_8004117C; the cage climb 0x60F's mash sets 1..3) */
	int32 ExtraSteps = 0;

	int32 BlockedFrames = 0;               // +0x1FE: blocked run frames (stops after 2)

	/** rope / turnbuckle tracks (selectors 10..21 / 30..41, FUN_800472D4 / FUN_80038DA0): spawned at each motion
	 *  and variant start of the attacker's role; a track lives while its wrestler stays in that motion and it has
	 *  frames left (FUN_80038E50), then the rope rings down on its own */
	struct FRopeTrack
	{
		int32 Id = 0;
		int32 Var = 0;
		int32 Code = 0;
		int32 Frame = 0;
		int32 CurA = 0, CurB = 0;
		int32 StartA = 0, StartB = 0;
		int32 TgtA = 0, TgtB = 0;
		int32 Dur = 0, K = 0;
		int32 Corner = 0;              // turnbuckle tracks: corner latched at the motion start
		int32 Side = 0;                // rope tracks: rope side (+0xA4) latched when the task is made (FUN_80038DA0)
	};
	TArray<FRopeTrack> RopeTracks;

	/** event 0x5C pair sync (FUN_80049624 / FUN_8004945C): the mover eases into place relative to the
	 *  reference over 8 (or 4) frames */
	struct FAlignTask
	{
		FSD2Fighter* Mover = nullptr;
		FSD2Fighter* Anchor = nullptr;
		int32 Dist = 0;
		int32 DirOffset = 0;
		int32 FacingOffset = 0;
		bool bFromAnchorFacing = false;    // place along the reference's own facing (else the bearing between them)
		bool bTurnAnchor = true;           // the reference turns toward the bearing too
		int32 TurnRate = 0xC0;
		int32 Frames = 0;
		int32 Bearing = 0;
	};
	FAlignTask AlignTask;

	/** world-space bones of the last frame (PS1 units, game state), for hit shapes and the camera */
	FSD2Mat3 BoneR[32];
	FVector BoneT[32];
	/** the body as the last motion step posed it: what is drawn. The anchor may have moved since (its own track's step, a push, an align
	 *  task) or stand under the next motion already; that shows a frame later, as in the game, which draws the bones' matrices */
	struct FDrawn
	{
		FIntVector Base = FIntVector::ZeroValue;                 // the anchor these bones were built on
		int32 Facing = 0;
		FSD2Mat3 Locals[32];
		FVector Root = FVector::ZeroVector;                      // the pelvis from the anchor
		/** the floor under the middle of his body, in his last step of the frame: his ring lies there (PLAYER'S INDICATOR, FUN_80049B5C) */
		FVector Floor = FVector::ZeroVector;
		int32 Motion = -1;
		int32 MotionStarts = 0;
		int32 Placements = 0;
		/** Presentation: he is shown so many cm above that, on top of a floor whose model is higher (ASD2Wrestler::Present) */
		float Raised = 0.0f;
		/** Presentation: this frame is shown as it is, nothing of it comes from the one before (ASD2Wrestler::EndGameFrame) */
		bool bCut = false;
	};
	FDrawn Drawn;
	/** Presentation: how often he was put somewhere. He is there at once then, he does not slide over from where he was */
	int32 Placements = 0;
	/** how far his head has turned to his opponent (+0x374 / +0x376) */
	int32 HeadYaw = 0, HeadPitch = 0;

	/** counts motion changes (presentation inertializes each one) */
	int32 MotionStarts = 0;

	/** counters for tests / UI */
	FVector LastContact = FVector::ZeroVector;
	int32 LastHitAngle = 0;
	uint8 LastHitParts = 0;
	int32 HitsLanded = 0;
	/** what the match counts about him (0x80096388) */
	FSD2MatchDeeds Deeds;
	int32 GrapplesLanded = 0;
	/** counters this wrestler pulled off (he was the one who reversed) and the last counter motion */
	int32 ReversalsLanded = 0;
	int32 LastReversal = -1;

	/** the wrestler's data: moveset, abilities, body, CPU profile, changing parts (before Init). Costume: whose skeleton he has,
	 *  null = the one he wrestles in */
	void SetCharacter(const class USD2WrestlerData& Data, const struct FSD2Costume* Costume = nullptr);
	/** FUN_800513DC: the combat record of a motion; a move of his own moveset does what its asset says */
	bool FindMoveAttr(int32 Id, FSD2MoveAttr& Out) const;
	/** the record of the motion that has just started, as it counts for this start. Only a start in variant 0 takes one: any other leaves
	 *  him the record of his last move */
	void TakeMoveRecord();

	/** FUN_8001611C at the load, by the match rules: BC (or C1) turns the corner moves that end over the top (slots 40..42
	 *  0x162A -> 0x1389, 0x1627 -> 0x1473); BB (cage / cell) sets slot 39 = 0x320 (the whip), 41 = 0x1616, 42 = 0x1617,
	 *  44 = 0x1679 */
	void ApplyRuleMovesetPatches();

	/** FUN_800186A0's winner outside, of a HELL IN A CELL or by the escape from the steel cage (result 4), with the pose of the match's end
	 *  (DA_SD2_MatchEnd): A5 = 1, no reset to the ring centre, the pose's own 54 event places him on the floor outside (MOT/WIN) */
	void StartCellWinPose(int32 Pose);

	/** FUN_8003F4FC: on the steel cage (W+0x224 & 0x400000 for the AI) */
	bool IsCageClimbing() const { return SD2::Motions().Cage.Cage.Has(Runner.Id); }

	/** the cage climb's mash (FUN_80041E10 0x60F): extra steps (W+0x1F8) from the stick history W+0x378.. (Hist[0..29], this
	 *  frame's entry already edited by a face button) and the newest entry as it was before that edit: the changes along
	 *  them, 6+ -> 1, 16+ -> 2, 26+ -> 3 */
	static int32 CageMashSteps(const int8* Hist, int8 OldNewest);

	void Init(int32 X, int32 Z, int32 Facing);

	/** One game frame, before the hit checks of any wrestler */
	void Think(uint16 Held, uint16 Pressed);

	/** FUN_8001E1F8 for a match: everything that stands in the arena, the things, the wrestlers (FSD2Body::Resolve) */
	static void ResolveCollisions(const TArray<FSD2Fighter*>& Men, const TArray<struct FSD2Prop*>& Things);

	/** Root (hips) world position, PS1 units */
	FVector RootWorld() const { return BoneT[0]; }

	/** Body centre (+0x132): sphere 0 of the collision, what the boundaries and location test */
	FVector BodyCentre() const { return Centre; }

	FIntVector Base() const { return FIntVector(Loco.X, AnchorY, Loco.Z); }

	bool IsDown() const;

	/** FUN_8003F738: 0 not lying, 1 lying face up, 2 lying face down (from the pelvis and head heights and the
	 *  pelvis orientation) */
	int32 LyingPose() const;

	/** FUN_8003F14C / FUN_8003F1A4 */
	bool IsFaceUp() const;
	bool IsFaceDown() const;
	/** lying the way a ground grab accepts (FUN_80046924 / FUN_8003F510): face up, face down, 2 / 0x1EA, or 0x15 with flag 0x2000 */
	bool IsGroundTarget() const;

	/** FUN_80050B70: body parts at 0 hp or less */
	int32 BrokenParts() const;

	/** FUN_80050638: 0 healthy .. 5 beaten */
	int32 HealthLevel() const;

	/** the standing idle (FUN_8003FE10): the character's own, or the hurt idle once a part is broken */
	int32 IdleMotion() const;
	bool IsRunning() const
	{
		const FSD2RunMotions& Run = SD2::Motions().Run;
		return Runner.Id == Run.Runs || Runner.Id == Run.Charges;
	}
	bool InRing() const { return Location == SD2Location::Ring; }

	/** FUN_8003FD78: a motion of his own (W+0x31C = himself) */
	void StartPlain(int32 Id);
	/** FUN_8003FDB0: the same with a variant and track; who he is in a move with stays */
	void React(int32 Id, int32 Var, int32 Sel, int32 StartFrame = 0);
	/** FUN_8003FE10: he stands */
	void BackToIdle();
	/** FUN_8004AA4C: what every start does */
	void PlayMotion(int32 Id, int32 Var = 0, int32 Sel = 0, int32 StartFrame = 0);

	// ISD2MotionEvents
	virtual bool HandleMotionEvents(const uint8* Record, int32 Length) override;

	FString DebugString() const;

	/** hit shapes of this frame (FUN_80040930 hurt volumes, FUN_80040B74 attack / grab volumes) */
	void BuildBodySpheres(TArray<FSD2Sphere>& Out) const;
	void BuildAttackSpheres(TArray<FSD2Sphere>& Out) const;
	/** the attack volumes of the given parts (a runner's whole body: 0x3F, FUN_80040B74 in 0x32) */
	void BuildAttackSpheresMask(TArray<FSD2Sphere>& Out, uint8 Mask) const;
	void BuildGrabSpheres(int32 Kind, TArray<FSD2Sphere>& Out) const;

	/** grab volume active this frame: 0 none, 1 standing reach, 2 ground reach, 3 running grapple */
	int32 ActiveGrabKind() const;

	/** Testing: put the wrestler at a ground position / facing, on that place's ground (AnchorY >= -2200 kept
	 *  when OnTop: standing on a turnbuckle) */
	void DebugPlace(int32 X, int32 Z, int32 Facing, bool bOnTop = false);

	/** FUN_8004DEA8: he is put there, whatever he is doing. Until his next pose his pelvis counts as being on the very spot. Who is out of
	 *  the match (and no referee) does not come along */
	void PutAt(const FIntVector& At, int32 Facing);
	/** Testing: standing on the cell roof (C9 rules: location 10, anchor y -4700) */
	void DebugPlaceRoof(int32 X, int32 Z, int32 Facing);

	/** Testing: start a paired move on a victim */
	void DebugStartPaired(FSD2Fighter& Victim, int32 Id) { StartPaired(&Victim, Id, 0, false); }

	/** Testing: he joins a move for two that Leader does with Victim */
	void DebugJoin(int32 Id, FSD2Fighter& Victim, FSD2Fighter& Leader)
	{
		Partner = &Leader;
		React(Id, 0, 2);
		Link(Victim);
		Link(Leader);
	}

	/** Testing: FUN_8004BF50 for a victim */
	int32 SelectReactionForTest(const FSD2Fighter& Victim, const FVector& Contact, uint8 Parts, int32& OutVar, int32& OutRopeSide);

	/** Testing: FUN_8004CA5C, this man's strike / dive landing on a victim */
	void DebugStrikeHit(FSD2Fighter& Victim, const FVector& Contact, uint8 Parts) { OnTouch(Victim, Contact, Parts); }

	/** Testing: FUN_8003F220 */
	bool IsStandingForTest() const { return IsStanding(); }

	/** FUN_8003BB74 for props and tools: anchor under the last evaluated pelvis */
	void CommitRootPublic() { CommitRoot(); }

private:

	// ---- FUN_80041E10: what he does in his motion, one function per group; true = the frame is dealt with (SD2FighterStates.cpp)
	void TickMotionLogic();
	void TickTimers();
	void TickRun();
	bool TickRebound();
	bool TickCarryRun();
	bool TickReach();
	bool TickCarryWalk();
	bool TickSwing();
	bool TickStanding();
	bool TickTurnOver();
	bool TickBlock();
	bool TickHold();
	bool TickRoll();
	bool TickLying();
	bool TickFlight();
	bool TickLadderDive();
	bool TickTurnbuckle();
	bool TickCounter();
	bool TickCageWall();
	bool TickCageFall();
	bool TickWhip();
	bool TickOnThings();
	bool TickLadderTop();
	bool TickCombo();
	bool TickApron();
	bool TickRefereeCount();
	bool TickLongMoves();
	/** the end of a run: what stopped it */
	void RunInto(bool bRopes, int32 Side);
	void StopAtSecondBlock();
	void StopRun();
	void RunningStrike();
	void CrashDoor(int32 Side);
	// what the buttons start
	void StartGrab();
	void StartStrike();
	void StartGesture();
	void StartRunning();
	void StartPickUp();
	void LeaveOrEnter();
	void StartRoll();
	void StartTopDive();
	void TagSwap();
	/** he waits on the apron: to be tagged, or to help with a move in the corner */
	bool WaitsForTheTag() const;
	/** a move for two on the man who sits in the corner, when my partner is near enough: false = he is not */
	bool DoubleTeam(FSD2Fighter& Victim, int32 Dir);
	bool SwapUnderRing();
	void FallOff();
	bool DivesDown() const;
	int32 TopDiveMove() const;
	/** FUN_8003F220 / FUN_8003F258: standing; standing or walking */
	bool IsStanding() const;
	bool IsOnHisFeet() const;
	void LatchGrabDir();
	void StepForward();
	void StepByStick();
	/** the last push came from his front: the angle of it as he sees it within From .. From + Range */
	bool PushedBack(int32 From, uint32 Range) const;
	/** the anchor / the body centre as seen from a side of the ring: X along it, Z across (negative: toward it), Y the facing */
	FIntVector SideFrame(int32 Side) const;
	FIntVector CentreSideFrame(int32 Side) const;
	void HitTheMat();
	struct FSD2Prop* NearestPickable() const;
	struct FSD2Prop* NearestThing() const;

	// ---- his frame and what bodies do to each other (SD2FighterContacts.cpp; called by FSD2ObjectPass)
	/** FUN_80041958: the finisher and microphone checks, the damage step, the volumes, the location */
	void LateStep();
	void BuildVolumes();
	/** FUN_80041100 */
	void EndAttack();
	/** FUN_8004CA5C: my attack touched him (VictimParts = 1 << the first part touched) */
	void OnTouch(FSD2Fighter& Victim, const FVector& Contact, uint8 VictimParts);
	void OnRunInto(FSD2Fighter& Victim);
	void OnGrabContact(FSD2Fighter& Victim, bool bRev, uint8 VictimParts);
	void OnGroundGrabContact(FSD2Fighter& Victim, bool bRev);
	void OnRunningGrabContact(FSD2Fighter& Victim, bool bRev);
	/** FUN_8004BF50, on the man who is hit: the reaction, -1 none. It changes him (rope side, place, the way he is carried off) */
	int32 PickReaction(const FVector& Contact, const FVector& From, uint8 Parts, bool bHeavy, FSD2Fighter* By);
	/** FUN_8004DB30, with my move's record: the end of a hold. The pinned man is free, nobody is hurt */
	void BreakPin(FSD2Fighter& Pinner, const FVector& At);
	/** FUN_8002CDA4: sparks fly at a spot. They use up random numbers whether anybody sees them or not */
	void Sparks(const FVector& At, int32 Count);
	/** the sparks of a hit by its record */
	static int32 SparksOf(const FSD2MoveAttr& A);
	/** the attack record every thing has (0x800856A4) */
	static FSD2MoveAttr ItemRecord();
	/** the sparks of my move on him */
	void HitSparks(const FSD2Fighter& Victim, const FVector& At);
	/** FUN_80045C34: knocked away from a point (null: forward), before 0x294; FallBack = both */
	void SetPushVelocity(const FVector* From);
	void SetKnockBack(const FVector* From);
	void FallBack();
	/** FUN_8003F6B8: a tag partner's motions between the floor, the apron and the ring */
	static bool IsApronMotion(int32 Id);
	void CountReversal(int32 Id);
	// ---- the parts of his handler (FUN_8004117C)
	void MeasureTarget();
	void SwitchTarget();
	void TurnToTarget();
	void UpdateSide();
	void UpdateRadius();
	uint8 LocationFor(int32 Id, int32 Var) const;
	void UpdateState();
	void UpdateWorldBones();
	void UpdateSpheres();
	void UpdateLocation();
	/** FUN_80045938's in-the-ring-box answer: 0, or 10 on the cell roof (C9, pelvis above -4300) */
	uint8 RingOrRoof() const;
	/** FUN_80045AD8: the height of a location's ground for a man (FloorAt, and the cell's roof) */
	int32 GroundOf(uint8 InLocation) const;
	/** a backstage stage (3..18): FUN_80045938's location 2 / 3 from (x, z); else the ring stages' floor (1) */
	uint8 FloorLocationAt(double X, double Z) const;
	bool IsBackstage() const;
	/** FUN_800504F4: the stun runs down, a press may end it, broken parts creep back to 0 */
	void TickDamage();
	/** FUN_80046D3C (I QUIT, rule C2; RE/i_quit_findings.md): carrying the microphone (item slot 0) standing / walking,
	 *  Circle at a man down within 2000 holds it to him: 0x3ED or 0x451 by where I stand round him */
	bool TryIQuitMic();
	/** event 0x56 on the cell roof: 1 in 8 standing grapples near the centre go through the roof (0x68A) */
	bool TryRoofCrash();
	/** a 0x329 counter on the cell roof edge becomes 0x68C (the attacker thrown off the roof) */
	bool RoofEdgeThrow(const FSD2Fighter& V) const;
	bool TickSpecial();
	void ApplyAnchorSteps();
	// ---- the start of a motion or of its next variant (FUN_8004AA4C)
	void StartMotion();
	static bool StartsFromBody(int32 Id);
	/** FUN_8004DF94 */
	void CheckThrownOut();
	void TakeOff();
	void FlyOn();
	void AimLyingBody();
	void ResetParts();
	void StartApronMotion();
	bool Clutch();
	void AimDive();
	bool StartWithThing();
	/** he goes to a thing's place and faces its nearer end (or, bAlongX, its nearer long side) */
	void TakeEndOf(const struct FSD2Prop& T, bool bAlongX);
	/** FUN_800472D4 */
	void StartTracks();
	int32 EvalGround();
	void NoteBodyBottom(const TArray<FSD2Sphere>& Body);
public:
	/** FUN_800458C4: pelvis 500 and both feet 400 above the ground */
	bool IsAirborne() const;
private:
	void TickAlignTask();
	void TickDivers();
	/** FUN_8003FF1C; bDraw: variant 0 draws for the alternate take 200 */
	void StartPaired(FSD2Fighter* Victim, int32 Id, int32 Var = 0, bool bDraw = true);
	void CommitRoot();
	void RebaseState();
	/** FUN_8003BBBC */
	void RebaseTo(int32 Y);
	/** the anchor at this height, the pelvis where the last pose had it */
	void SetGround(int32 Y);
	/** FUN_80045AD8: the anchor goes to the ground of the current location; the root offset is left alone */
	void GroundAnchor();
	void TurnBase(int32 Delta);
	void Rebase(int32 X, int32 Y, int32 Z, int32 FacingDelta);
	bool Align(int32 Mode);
	bool TryStrikePairing(FSD2Fighter& Victim, int32 Reaction, bool bBehind);
	void PlaySound(int32 Id, int32 Volume = 100);
	void PlaySound(const struct FSD2SoundCue& Cue);
	bool NearDownOpponent() const;
	bool OnApron() const;
	void TurnHead();
	/** ...and turns the head by HeadYaw / HeadPitch */
	void LookWhereHeLooks();
	int32 DealDamage(FSD2Fighter& Victim, uint8 Mask, int32 Kind, const FSD2MoveAttr* Use = nullptr);
	void Whip(FSD2Fighter& Victim, int32 Id);
	void KnockOff(FSD2Fighter& Victim);
	void GrappleDamage(FSD2Fighter& Victim);
	/** he hurts himself, as this motion does: thrown into a corner, onto a table */
	void CrashInto(int32 Motion);
	bool DamageRoll(int32 P);
	bool KnockOutRoll();
	bool FallsCount() const;
	/** CA (TIME LIMIT TITLE): he holds the title (0x800963B4[W+0x318], FSD2ContinuousMatch::Falls through the referee) */
	bool IsTitleHolder() const;
	int32 StunKind() const;
	virtual void MoveAnchor(const FIntVector& V) override
	{
		Loco.X += V.X;
		AnchorY += V.Y;
		Loco.Z += V.Z;
	}
	virtual int32 PassingSide() const override { return RopeSide; }
	void TickRopeTracks();
	/** FUN_800472D4's gate and FUN_80047180: one of the move's own camera shots at random (sel 50..54), -1 none */
	int32 PickMoveShot();
	void SnapToRopes(int32 Mode);
	int32 NearestCorner() const;
	FSD2Fighter* CornerOccupant(int32 Corner) const;
	int32 DistToCorner() const;
	int32 DistToPost() const;
	static int32 AimAtCorner(int32 Corner, int32 X, int32 Z);
	bool IsReversing() const { return ReverseTimer >= 0 && ReverseTimer < SD2::Fight().Times.ReversalWorks && (Flags & SD2Flags::Reversible); }
	/** FUN_8003FF1C with FUN_8002BF5C's random variant: this wrestler is countered, the reverser plays track 1 */
	bool StartReversal(FSD2Fighter& Reverser, int32 Id);
	/** FUN_8002BF5C: one of a motion's variants 0..n-1 at random, -1 when it has none (then nothing is drawn) */
	int32 RandomVariant(int32 Id);
	/** bookkeeping of a counter that started (counters, "Reversal" notify on the reverser) */
	void NoteReversal(FSD2Fighter& Reverser, int32 Id);
	/** FUN_8004CA5C's reversal branch for a strike that reached a man in his window */
	void StrikeReversal(FSD2Fighter& Victim, int32 Reaction, bool bFromBehind);

	FRandomStream Random;
public:
	/** the game's RAND() (one u8 per call) */
	int32 Rand();
	/** one of a list, drawn */
	int32 DrawOne(const TArray<int32>& List);
};
