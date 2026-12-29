// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/AI/SD2CpuTypes.h"
#include "SD2/Core/SD2Math.h"
#include "SD2/Core/SD2Rng.h"
#include "SD2/Match/SD2MatchRules.h"

struct FSD2Fighter;
struct FSD2Referee;
class FSD2CpuController;
class USD2AiData;
class USD2ArenaData;
struct FSD2AiDistances;
struct FSD2AiRingside;
struct FSD2AiSenses;

/**
 *  SmackDown! 2 CPU opponent AI (match overlay 0x80052844..0x80060BF4), RE/ai_architecture_findings.md.
 *  One FSD2CpuController per wrestler = the 0xD8-byte AI object; it runs after the pad poll and before every
 *  wrestler handler and returns the pad word that wrestler consumes in the same tick (held bits; pressed = held &
 *  ~previous held, as for a human). Port notes, registry and step API: RE/ai_port_notes.md.
 */

/** the rules the computer players ask about (settings block 0x800808B4.., the stage 0x80080900, difficulty 0x80080E5C) */
struct PRJSD_API FSD2AiMatchSetup
{
	ESD2FallRule Falls = ESD2FallRule::Anywhere;   // B4
	bool bRopeBreaks = true;        // B6
	bool bRingOutCount = true;      // B7: they come back in when it gets late
	bool bOverTheTop = false;       // B8: ROYAL RUMBLE, OVER THE TOP ROPE
	bool bCage = false;             // BB: CAGE and HELL IN A CELL: B_CageClimbWatch, 0x4C
	bool bNoExits = false;          // BC: nobody leaves the ring (in the cell too)
	bool bTag = false;              // C1
	bool bIQuit = false;            // C2: the microphone is thing 0 (RE/casket_match_findings.md 1)
	bool bHandicap = false;         // C3
	bool bElimination = false;      // C4: BATTLE ROYAL (its rules for who may fight)
	bool bTables = false;           // C6: a man on a table makes them let go of things, the 4th grapple, no pin after the finisher
	bool bLadder = false;           // C7: LADDER and TLC TITLE: 0x3A / 0x3B, B_LadderWatch -> 0x3E, finisher -> 0x3A
	                                // (TLC's own byte CD is not read by the AI: TLC SINGLE = a normal match with items)
	bool bCasket = false;           // C8: the casket is thing 0; the 4th grapple (+ R1) proposal, no pin
	bool bDisqualification = false; // (not SD2's) they do nothing that is a foul
	bool bCell = false;             // C9: HELL IN A CELL: 0x3C / 0x3F, the 0x1F door orbit, no 0x37 / 0x4C, on the roof they let go of things
	const USD2ArenaData* Arena = nullptr;   // 0x80080900: its map (CpuMap) and a referee's corners
	uint8 Difficulty = 2;    // 0x80080E5C, 0..2 (row 8 * difficulty of the probability table)
	FSD2TagRules Tag;        // with C1: where the teams wait

	/** the one-on-one setup from the port's rule bytes */
	static FSD2AiMatchSetup FromRules(const FSD2MatchRules& Rules, int32 Difficulty);
};

/** the game globals the controllers share; the match owns one and calls EndFrame() after the wrestler handlers */
struct PRJSD_API FSD2AiShared
{
	FSD2Rng Rng;                                   // LCG 0x80091528 + RAND() table index 0x8008BE20
	int32 MatchTick = 0;                           // 0x8008BD90 (the AI sees it before the tick's increment)
	const FSD2Referee* Referee = nullptr;          // *(0x8008BD20): state +0x18, count +0x1C
	FSD2AiMatchSetup Setup;
	/** DAT_80080E41..44 (cell doors knocked out) for controllers without a fighter cell (replay / unit tests); a fighter
	 *  with FSD2Fighter::Cell reads the cell's own bytes */
	uint8 CellDoors[4] = { 0, 0, 0, 0 };

	/** 0x8008BD90++ (after both wrestler handlers) */
	void EndFrame() { ++MatchTick; }
};

/** the wrestler fields the AI reads (W+..), sampled from FSD2Fighter at the start of each AI tick
 *  (replay tests fill them from the capture instead) */
struct PRJSD_API FSD2AiBody
{
	FSD2Fighter* F = nullptr;      // null in replays
	int32 Slot = 0;                // +0x318 (= pad slot +0xAB)
	int32 Team = 0;                // +0x482
	uint8 Loc = 0;                 // +0xA5 (SD2Location)
	uint8 Role = 0;                // +0xA6 (SD2Role)
	int32 Motion = -1;             // +0x216
	int32 Sel = 0;                 // +0x21C
	int32 Frame = 0;               // +0x21E
	uint32 St = 0;                 // +0x224 state word (SD2State)
	uint32 Flags = 0;              // +0xAC
	int32 Stun = 0;                // +0x78
	int32 Rev = -1;                // +0x350
	int32 Facing = 0;              // +0x146
	int32 PelvisX = 0, PelvisZ = 0;     // bone 0 +0x1C / +0x1A
	int32 AnchorX = 0, AnchorZ = 0;     // +0x14C / +0x14A
	int32 OppAngle = 0;            // +0x320 = -0x400 - ratan2(dz, dx) to the target
	int32 OppDist = 0;             // +0x322 pelvis distance to the target
	int32 TargetSlot = -1;         // +0x328
	int32 PairedSlot = -1;         // +0x31C: the man he is paired with (a pinner's victim)
	int16 Hp[4] = { 120, 120, 120, 120 };   // +0x68
	bool bApron = false;           // +0x160 floor boundary pushed against the apron
	bool bWall = false;            // +0x161
	bool b162 = false;             // +0x162 (UNVERIFIED, not in the port)
	bool bRope = false;            // +0x163 rope clamp
	bool bCage = false;            // +0x164 pushed out of the broken cell roof's +-800 hole (FSD2Fighter::bRoofHoleContact)
	bool bAtRopes = false;         // +0x202 rope break (FUN_8004F668)
	int32 StickDir = -1;           // +0x378
	int32 ComboStep = 0;           // +0x1EE
	int32 SpecialMotion = -1;      // +0x1F4
	bool bSpecialReady = false;    // +0x1F2
	int32 HitFlag = 0;             // +0x94
	int32 LastAttacker = -1;       // +0x90
	ESD2MatchRole ControlType = ESD2MatchRole::Wrestler; // +0x47C
	bool bHuman = false;           // +0x480
	bool bHumanSlot = false;       // +0x481
	/** what the thing in his hands (+0x33E) is to a computer player (FSD2ThingRules) */
	bool bHasTheMicrophone = false;
	bool bPutsItDown = false;

	bool IsSolid() const { return (Flags & 1) != 0; }
	/** live sample of a fighter (Pelvis from BoneT[0], St as he last noted it) */
	void Sample(FSD2Fighter& W);
};

/** AI+0x78.. position record (FUN_800531A4) */
struct FSD2AiPosRec
{
	int32 Facing = 0;              // +2 facing & 0xFFF
	int32 Z = 0;                   // +6 pelvis z
	int32 X = 0;                   // +8 pelvis x
};

/** AI_Perceive output (FUN_800528E4): AI+0x28..+0xC7 */
struct PRJSD_API FSD2AiPerception
{
	/** bodies: 0 self (+0x24), 1 target (+0x28), 2 other opponent (+0x2C, = target if none), 3 partner (+0x30, = self) */
	FSD2AiBody Body[4];
	bool bHasOther = false;
	bool bHasPartner = false;
	int32 Sorted[3] = { 1, 2, 3 }; // +0x3C..: body index by distance
	int32 SortedDist[3] = {};      // +0x48..
	uint32 SortedSt[3] = {};       // +0x50..
	uint32 St[4] = {};             // +0x5C..+0x68
	uint8 Loc[4] = {};             // +0x6C..+0x6F
	uint8 Out[2] = {};             // +0x70 / +0x71
	uint8 Side[3] = {};            // +0x72..+0x74 ring side (FUN_80038D04) of self / target / partner
	uint8 Corner[3] = {};          // +0x75..+0x77 nearest corner (FUN_80038CCC) of self / target / other
	FSD2AiPosRec Pos[4];           // +0x78 / +0x84 / +0x90 / +0x9C
	int32 Angle = 0;               // +0xA8 angle to the target (0 = Down on the pad)
	int32 Dist = 0;                // +0xAA
	int32 DistOther = 0;           // +0xAC
	int32 DistPartner = 0;         // +0xAE
	uint8 B0 = 0;                  // +0xB0 target standing-grabbable
	uint8 B1 = 0;                  // +0xB1 target attackable
	uint8 B2 = 0;                  // +0xB2 target down and stunned
	uint8 DamageLevel = 0;         // +0xB3 target damage level 0..3 (weight nibble)
	uint16 Situation = 1;          // +0xBE
	uint8 FacingTarget = 0;        // +0xC6 self faces target within +-0x200
	uint8 TargetFacing = 0;        // +0xC7 target faces self within +-0x400
	uint8 TeamCount[4] = {};       // +0xD1..+0xD4 normal (ctl 0) wrestlers per team
};

/**
 *  Action object base (FUN_80059C94, 0x30..0x3C bytes). Update returns -2 continue, -1 finished, or the id of the
 *  action to chain to (created now, first update next tick). How long it lasts and what ends it: its row in DA_SD2_AI's Limits (ESD2CpuEnd;
 *  SD2: RE/ai_architecture_findings.md 2.6).
 */
class PRJSD_API FSD2AiAction
{
public:
	static constexpr int32 Continue = -2;
	static constexpr int32 End = -1;

	FSD2AiAction(FSD2CpuController& InAi, uint8 InId);
	virtual ~FSD2AiAction();

	/** the class's update (vtable +0x14) */
	virtual int32 Update() = 0;

	FSD2CpuController& Ai;
	uint8 Id = 0;

	int32 Counter = 0;             // +0x00 the frames it has left (ESD2CpuEnd::TimeIsUp)
	int32 Frames = 0;              // what it had at first, without the thrown ones
	int32 Every = 0;               // what he does again and again: every so many frames (+0x30 of the referee's counts)
	int32 Aux = 0;                 // +0x04 (weapon pointer in 0x26/0x3E; unused by the core actions)
	int32 Point = 0;               // +0x14 target point / corner
	int32 DownCooldown = 0;        // +0x16 for so many frames it does not matter that somebody is near
	int32 Dir = 0;                 // +0x18 0..7
	uint16 LastDir = 0xFFFF;       // +0x1C HoldDirSmoothed
	int32 Hold = 0;                // +0x1E
	int32 Flag = 0;                // +0x20
	uint32 AbortMask = 0;          // +0x24 what ends it now (a bit for each ESD2CpuEnd)
	/** its row in DA_SD2_AI, null when nothing is special about it */
	const FSD2CpuActionLimit* GetLimit() const;

	int32 Stage = 0;               // +0x28 (per class: a counter of presses, a stage ...)
	struct FSD2AiSlot* SubA = nullptr;   // +0x0C sub-action slot
	struct FSD2AiSlot* SubB = nullptr;   // +0x10
	/** +0x04 of the weapon / ladder actions: the item (abort bit 0x200000 = no longer usable, FUN_80050F0C) */
	const struct FSD2Prop* Weapon = nullptr;

	/** what ends it from now on: this row of its Ends (nothing when there is none) */
	void SetEnds(int32 Step);

	// ---- base services (FUN_8005A0FC..)
	/** FUN_8005A1BC: End as soon as one of its ends has come, else Continue */
	int32 AbortCheck();
	/** FUN_8005A0FC: hold d-pad direction d (0 Down .. 7 DR), -1 nothing */
	void HoldDir(int32 D);
	/** FUN_8005A138: a +-1 change of direction is held off for some ticks (KeepsHisWayFor) */
	void HoldDirSmoothed(int32 D);
	/** FUN_8005A0B8: direction from self to corner c */
	int32 DirToCorner(int32 C) const;
	/** FUN_80059FE0: hold-off +0x16, then target (or other) within D, same location, state & 0x77F */
	bool TargetDownNear(int32 D);
	/** FUN_80059D98: at the rope / apron edge */
	bool AtRopeEdge() const;
	/** FUN_80059E0C: Dir toward own side of the ring; returns the coordinate along that side */
	int32 ApronApproachDir();
	/** FUN_80059EAC: when he is behind the announce tables, Dir becomes the way through the gap between them, or behind the left or the
	 *  right one the way to it (then true). Nothing when that one is in pieces */
	bool AvoidTables(int32 InTheGap, int32 BehindLeft, int32 BehindRight);
	/** FUN_80059F54: the target strikes or reaches for him, near enough, and he notices it */
	bool RunAttackRoll();
	/** FUN_8005A918: (angle - target facing) & 0xFFF < P */
	bool TargetFacingAway(int32 P) const;
	/** FUN_8005A888: where A stands around B: 0 front, 1 side, 2 back, 3 other side */
	static int32 RelBearing4(const FSD2AiBody& A, const FSD2AiBody& B);
};

/** action / override slot {obj, AI} (FUN_800591D4) */
struct PRJSD_API FSD2AiSlot
{
	TUniquePtr<FSD2AiAction> Obj;

	/** FUN_80059250: delete the current one, create id from the action table (0 / unknown = empty) */
	void Make(FSD2CpuController& Ai, uint8 Id);
	/** FUN_800597D0: run it; -1 deletes it (false), a chain id sets AI+0xBC and creates it; true = it ran */
	bool Run(FSD2CpuController& Ai);
	bool IsEmpty() const { return !Obj.IsValid(); }
};

/** behaviour watcher (FUN_80056EFC base): runs every tick in list order */
class PRJSD_API FSD2AiBehaviour
{
public:
	virtual ~FSD2AiBehaviour() {}
	virtual void Tick(FSD2CpuController& Ai) = 0;
	virtual const TCHAR* Name() const = 0;
};

/** action factory: a new action / override object of class for Id */
using FSD2AiActionFactory = FSD2AiAction* (*)(FSD2CpuController& Ai, uint8 Id);

/**
 *  Action id -> constructor, one table for actions (jump table 0x80012400) and one for overrides (0x80012560).
 *  Each actions .cpp registers its own ids from a function `void SD2AiRegister<Name>(FSD2AiActionRegistry&)`
 *  listed once with SD2_AI_REGISTER(<Name>) in SD2AiCore.cpp. An id without a constructor yields no object
 *  (logged once), which ends the action at once.
 */
class PRJSD_API FSD2AiActionRegistry
{
public:
	static FSD2AiActionRegistry& Get();

	void RegisterAction(uint8 Id, FSD2AiActionFactory Factory);
	void RegisterOverride(uint8 Id, FSD2AiActionFactory Factory);
	bool HasAction(uint8 Id) const { return Id < 128 && Actions[Id] != nullptr; }
	bool HasOverride(uint8 Id) const { return Id < 128 && Overrides[Id] != nullptr; }

	TUniquePtr<FSD2AiAction> MakeAction(FSD2CpuController& Ai, uint8 Id) const;
	TUniquePtr<FSD2AiAction> MakeOverride(FSD2CpuController& Ai, uint8 Id) const;

	/** helper for registrations: SD2AiNew<FClass> */
	template <class T>
	static FSD2AiAction* New(FSD2CpuController& Ai, uint8 Id) { return new T(Ai, Id); }

private:
	FSD2AiActionFactory Actions[128] = {};
	FSD2AiActionFactory Overrides[128] = {};
	mutable bool bLogged[2][128] = {};
};

/**
 *  The AI object (AI_Ctor FUN_80054300) and its tick AI_Tick FUN_800544BC, split in SD2's order:
 *    BeginTick(BasePad)      FUN_800542C0 ack hit flag, FUN_80054028 should run, FUN_800528E4 perceive, FUN_80053268 base pad
 *    RunPreTriggers()        FUN_80053B40 pre-update triggers + FUN_80053C60 control-type switch
 *    RunBehaviours()         FUN_80056794 every watcher; a requested override (+0xBA) kills the action
 *    HasOverride/RunOverride FUN_80059BCC: true = it ran, the tick is over (pad = base | buttons)
 *    HasAction/RunAction     FUN_800597D0: true = it ran, the tick is over; false = no action / it ended:
 *                            something new is chosen in the same tick
 *    Choose(Option) ..       FUN_8005543C, in the behaviour trees (/Game/SD2/AI/BT_SD2_Decide): the first option that wins its throw
 *    StartChosen()           ... becomes the action (first update next tick, a reversal at once)
 *    EndTick() -> pad        the pad word the wrestler consumes this tick
 *  The tree of an ASD2AIController calls them in that order. Tick(BasePad) runs them all without one (the tests' bare matches); there Decider
 *  finds the way through the decision trees. Every step is a no-op once the tick is over or when the AI does not run.
 */
class PRJSD_API FSD2CpuController
{
public:
	FSD2CpuController();
	~FSD2CpuController();
	FSD2CpuController(const FSD2CpuController&) = delete;
	FSD2CpuController& operator=(const FSD2CpuController&) = delete;

	/** what all of them have in common (DA_SD2_AI) */
	static const USD2AiData& Data();
	static const FSD2AiDistances& Reach();
	static const FSD2AiSenses& Senses();
	static const FSD2AiRingside& Ringside();

	/** AI_Create FUN_8005278C: with these chances (null = his own, as referee his other ones; whoever is not in the match has
	 *  the outsiders' of DA_SD2_AI), difficulty 0..2. Target and opponents come from Self.Opponent / Self.Everyone each tick. */
	void Init(FSD2Fighter& Self, const UDataTable* Profile = nullptr, int32 Difficulty = 2);
	/** replay / test init without a fighter: the profile and difficulty only */
	void InitDetached(const UDataTable* Profile, int32 Difficulty);
	/** the match's shared globals (RNG, match tick, referee, rules); null = a private copy (own RNG, own tick) */
	void SetShared(FSD2AiShared* InShared);
	FSD2AiShared& Shared() { return *SharedPtr; }
	const FSD2AiShared& Shared() const { return *SharedPtr; }

	// ---- step API (SD2 order)
	void BeginTick(uint16 BasePad = 0);
	void RunPreTriggers();
	void RunBehaviours();
	bool HasOverride() const { return !OverrideSlot.IsEmpty(); }
	bool RunOverride();
	bool HasAction() const { return !ActionSlot.IsEmpty(); }
	bool RunAction();
	/** without a controller: Decider goes through the decision trees, then StartChosen */
	void Evaluate();
	/** FUN_80054954: true = he does that (nothing was chosen yet, nothing rules it out, and it won its throw) */
	bool Choose(const FSD2CpuOption& Option);
	/** FUN_80054A24: the match, his place or what he has in his hands rules it out */
	bool IsRuledOut(const FSD2CpuOption& Option) const;
	/** the match has that */
	bool HasRule(ESD2CpuRule Rule) const;
	/** a manager whose man would be disqualified for what he does */
	bool KeepsHisHandsOff() const;
	/** what was chosen begins; the tick is over */
	void StartChosen();
	/** how likely something is for him (0 when his table has no such row) */
	uint16 GetChance(FName Name) const;
	/** what he knows, for the blackboard */
	void GetView(FSD2CpuView& Out) const;
	/** finds the way through the decision trees for a brain without an ASD2AIController; the tests set it */
	static TFunction<void(FSD2CpuController&)> Decider;
	uint16 EndTick();
	/** he has written his pad this tick (a man a player drives is left alone) */
	bool HasWrittenPad() const { return bPadWritten; }
	uint16 Tick(uint16 BasePad = 0);

	/** the AI runs this tick (false: human, no target, match tick < 10) */
	bool IsRunning() const { return bRun; }
	/** the tick is decided (override / action ran, or the evaluator was asked) */
	bool IsTickDone() const { return bTickDone; }

	// ---- read-only state (Blackboard mirror)
	uint16 GetSituation() const { return P.Situation; }
	uint8 GetDamageLevel() const { return P.DamageLevel; }
	uint8 GetActionId() const { return ActionId; }
	uint16 GetActionParam() const { return Param; }
	uint8 GetOverrideId() const { return OverrideRun ? OverrideRun : OverrideReq; }
	int32 GetTargetIndex() const { return P.Body[1].Slot; }
	FSD2Fighter* GetTarget() const { return P.Body[1].F; }
	int32 GetDistance() const { return P.Dist; }
	int32 GetAngle() const { return P.Angle; }
	int32 GetDifficulty() const { return Difficulty; }
	uint16 GetLastCommand() const { return LastCommand; }
	uint16 GetButtons() const { return Buttons; }
	uint16 GetPad() const { return Pad; }
	FString GetProfileName() const;
	const FSD2AiPerception& GetPerception() const { return P; }
	FSD2Fighter* GetSelf() const { return Self; }

	// ---- services for actions / behaviours / the evaluator (the AI object's own functions)
	/** FUN_80053FA8: the digit of the weight for how hurt his target is, out of the table of odds (DA_SD2_AI) for the difficulty,
	 *  against (rand() & 0xFF); 15 = always, 0 = never, both without a random number */
	bool Roll(uint16 Weight);
	/** FUN_8005333C: command id -> buttons ORed into +0xB6 */
	void PressCommand(uint16 Cmd);
	/** FUN_80053328 */
	void PadOr(uint16 Bits) { Buttons |= Bits; }
	/** FUN_80053DD0: once per enemy attack (latches +0xCA / +0xCB) */
	bool ReversalOpportunity();
	/** FUN_80053D58: retarget request (cooldown 120, W+0x90 = -1, action 0x25 when it differs) */
	void SetTargetRequest(int32 Slot);
	/** FUN_80057018 */
	bool RetargetAllowed();
	/** FUN_800540E4 */
	bool NearOwnRopes() const;
	/** FUN_80053618: the straight path from P.Pos[0] (AI+0x78) to To is clear: by the arena's map (its way there is Straight), without
	 *  a map the ring's test (RE/arena_findings.md 11.6) */
	bool PathClear(const FSD2AiPosRec& To) const;
	/** FUN_8005383C(AI, AI+0x78, To): the detour of the arena's map from P.Pos[0] toward To (0..7 walk in that pad direction, 10..17 run
	 *  in direction - 10), -1 = straight at it / there is no map */
	int32 NavLookup(const FSD2AiPosRec& To) const;
	/** he is somewhere without a ring, and none of SD2's mistakes are wanted */
	bool IsWithoutARing() const;
	/** he is in an area SD2 has no map of, and none of its mistakes are wanted */
	bool KnowsNoWay() const;
	/** there: -1 straight at it, else the direction (0..7) that leads round the wall in between */
	int32 WayPastTheWalls(const FSD2AiPosRec& To) const;
	/** FUN_8005383C toward the target (AI+0x84) */
	int32 NavLookup() const { return NavLookup(P.Pos[1]); }
	/** DAT_80080E41[side]: that cell door is knocked out (FSD2Fighter::Cell, else Shared().CellDoors) */
	bool CellDoorOut(int32 Side) const;
	/** FUN_800541C4 */
	bool IsFreeForAll() const;
	/** FUN_80054234 */
	bool IsTwoOnTwo() const;
	/** override factory FUN_80059900 (bChained: keep +0xBB) */
	void MakeOverride(uint8 Id, bool bChained);
	/** referee state / count (R+0x18 / +0x1C), 0 without a referee */
	int32 RefState() const;
	int32 RefCount() const;
	/** the referee counts whoever is outside, and has come so far that he has to go back into the ring */
	bool IsCountedOutSoon() const;
	/** a fighter of the match by slot (0x80080658[slot]), null if none */
	FSD2Fighter* FighterAt(int32 Slot) const;

	/** replay tests: the decision alone (+0xBC = 0, FUN_8005543C), no action object; returns +0xBC */
	uint8 EvaluateForTest();
	/** perception from the bodies (AI_Perceive minus the sampling); public for replay tests */
	void PerceiveFromBodies();
	/** sample the bodies from the fighters (first half of AI_Perceive) */
	void SampleBodies();
	/** tests: (re)build the behaviour list now (FUN_800565C0) */
	void BuildBehavioursForTest() { Behaviours.Reset(); BuildBehaviours(); bBehavioursBuilt = true; }
	/** replay tests: the AI runs this tick on an injected perception (BeginTick's ShouldRun + PadBase of a CPU slot) */
	void ForceRunForTest() { bRun = true; bTickDone = false; Base = 0; Buttons = 0; Pad = 0; }

	// ---- the AI object (AI+..), public like the game's struct so actions, behaviours and tests can reach it
	FSD2AiPerception P;
	const UDataTable* Profile = nullptr;   // +0x38 (W+0x478): rows of FSD2AiChance
	int32 Difficulty = 2;
	FSD2AiSlot ActionSlot;             // +0x14
	FSD2AiSlot OverrideSlot;           // +0x1C
	TArray<TUniquePtr<FSD2AiBehaviour>> Behaviours;   // +0x20 list
	uint16 Param = 0;                  // +0xB4
	uint16 Buttons = 0;                // +0xB6
	uint16 Base = 0;                   // +0xB8
	uint8 OverrideReq = 0;             // +0xBA
	uint8 OverrideRun = 0;             // +0xBB
	uint8 ActionId = 0;                // +0xBC
	uint16 RetargetCooldown = 120;     // +0xC0
	uint8 SwitchSlot = 0;              // +0xC2
	uint16 RefCooldown = 0;            // +0xC4 (special referee: 150 ticks of fighting back after a hit, B_RefTrack)
	/** +0x34 (special referee): the man he holds against (the last enemy wrestler who hit him; with TWO REFEREES the
	 *  opposing wrestler from the start): his pin / count-out counts become fast or slow (B_RefPin / B_RefCountOut); slot,
	 *  -1 = none (a null pointer in SD2) */
	int32 FavSlot = -1;
	uint8 RevLatchGrab = 0;            // +0xCA
	uint8 RevLatchStrike = 0;          // +0xCB
	uint32 AiTicks = 0;                // +0xCC
	uint8 HitLatch = 0;                // +0xD0
	uint16 LastCommand = 0;            // last PressCommand id (debug / Blackboard)
	uint16 SlotPad = 0;                // pad[slot] as the poll left it (BeginTick's BasePad)
	bool bPadWritten = false;
	uint16 Pad = 0;                    // pad[slot] as this AI leaves it

	/** for tests: how many options were thrown for in this tick's decision */
	int32 OptionsTried = 0;

private:
	friend struct FSD2AiSlot;
	void BuildBehaviours();            // FUN_800565C0
	void AckHitFlag();                 // FUN_800542C0
	bool ShouldRun();                  // FUN_80054028
	void PadBase();                    // FUN_80053268
	bool OverrideSlotRun();            // FUN_80059BCC

	FSD2Fighter* Self = nullptr;
	FSD2AiShared* SharedPtr = nullptr;
	TUniquePtr<FSD2AiShared> OwnShared;
	bool bRun = false;
	bool bTickDone = true;
	bool bBehavioursBuilt = false;
	ESD2MatchRole BuiltForType = ESD2MatchRole::Wrestler;
};

namespace SD2Ai
{
	using SD2::Sqrt;
	using SD2::Dist;
	/** FUN_8005A088: 12-bit angle -> pad direction 0..7 */
	PRJSD_API int32 AngleToDir8(int32 Angle);
	/** FUN_800531DC: A faces B within +-Range */
	PRJSD_API bool IsFacing(const FSD2AiPosRec& A, const FSD2AiPosRec& B, int32 Range);
	/** FUN_800530A8 */
	PRJSD_API uint8 DamageLevel(const int16 Hp[4]);
	/** FUN_80038D04 / FUN_80038CCC */
	PRJSD_API uint8 RingSide(const FSD2AiPosRec& R);
	PRJSD_API uint8 NearestCorner(const FSD2AiPosRec& R);
	/** FUN_8005356C: how far it is from the ropes of that side */
	PRJSD_API int32 RopeDist(int32 Side, const FSD2AiPosRec& R);
	/** FUN_800535E4: the way to the middle of the ring */
	PRJSD_API int32 AngleToMiddle(const FSD2AiPosRec& R);
	/** which way round the ring is shorter from a corner to a side: 0 one way (0x2C / 0x2E), 1 the other (0x2D / 0x2F). The table 0x80088DF0 */
	PRJSD_API uint8 WayRound(int32 Corner, int32 Side);
	/** FUN_80038C3C / FUN_80038C84: angle / distance from a pos record to corner c (table 0x8008668C) */
	PRJSD_API int32 CornerAngle(int32 C, const FSD2AiPosRec& R);
	PRJSD_API int32 CornerDist(int32 C, const FSD2AiPosRec& R);
	/** situation classification of AI_Perceive (self / target state words, self motion, pinned by someone) */
	PRJSD_API uint16 Situation(uint32 SelfSt, uint32 TargetSt, int32 SelfMotion, bool bPinnedByAnyone);
	/** pad bits of one d-pad direction (table 0x80088DE0) */
	PRJSD_API uint16 DirPad(int32 D);
	/** FUN_8005A0FC with any index 0..0xFFF: the u16 at 0x80088DE0 + 2 * index (0..7 = DirPad, past it the data that follows
	 *  in SD2's RAM; Act 0x3D passes a raw 12-bit angle). -1 or out of 0..0xFFF: nothing */
	PRJSD_API uint16 DirPadRaw(int32 Index);
	/** FUN_8005333C on its own: the buttons of command Cmd (coin flips from Rng, the stick dir / target AC for 0x13) */
	PRJSD_API uint16 CommandButtons(uint16 Cmd, FSD2Rng& Rng, int32 StickDir, uint32 TargetFlags);
}

/** FUN_80056D34: the special referee's watcher list (control type 1; SD2AiReferee.cpp) appended to Ai.Behaviours */
void SD2AiBuildRefereeBehaviours(FSD2CpuController& Ai);
/** the watchers of SD2AiTeam.cpp: a tag partner's, those of a man who is not in the match, the over the top rope match's */
enum class ESD2AiTeamWatch : uint8 { RetargetTag, TagOut, ApronPartner, IllegalReturn, PartnerRetarget, EntryTimer, DropWeapon, Rumble };
TUniquePtr<FSD2AiBehaviour> SD2AiMakeTeamWatch(ESD2AiTeamWatch Which);
/** replay tests: the class fields of a referee override object 0x30..0x36 from SD2's object bytes (+0x00 counter, +0x14
 *  corner, +0x18 dir, +0x1C last dir, +0x1E hold, +0x30 period, +0x32 / +0x33 locations); false for other ids */
PRJSD_API bool SD2AiRefereeLoadOverride(FSD2AiAction& A, const TArray<uint8>& Hex);

/** one-line registration of an actions file: SD2_AI_REGISTER(Core) calls SD2AiRegisterCore(Registry) */
#define SD2_AI_REGISTER(Name) { void SD2AiRegister##Name(FSD2AiActionRegistry&); SD2AiRegister##Name(R); }
