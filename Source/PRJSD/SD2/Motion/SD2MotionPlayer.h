// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"

/**
 *  Runtime port of the SmackDown! 2 motion system. Motions are decoded straight from the game's
 *  motion packs (M.PAC MOT/*), so moves chain, loop and blend exactly like the game:
 *  - FSD2MotionLibrary: the packs, searched in order like FUN_8002BC7C (key = id<<16 | var<<8 | sel)
 *  - FSD2Joint / FSD2MotionPose: joint key decoding and per-frame blending (FUN_800208F4 and the
 *    joint step functions; integer-exact, see RE/tools/sd2anim.py)
 *  - FSD2MotionRunner: per-wrestler playback state, one game frame per Tick (FUN_8003BC24)
 */

/** 3x3 4.12 fixed-point matrix, row-major ("compact" layout of the GTE matrices) */
struct FSD2Mat3
{
	int32 M[9] = { 4096, 0, 0, 0, 4096, 0, 0, 0, 4096 };
};

/** One motion pack (MotionPack layout: u32 n, n x {u32 key, u32 frames<<20 | offset}, data) */
struct FSD2MotionPack
{
	TArray<uint8> Data;
	TMap<uint32, TPair<int32, int32>> Entries;   // key -> (frames, data offset)
	TSet<uint32> AnchorKeys;                      // tracks with header bit 31: rebase at start, root x/z move the anchor
	int32 Base = 0;

	/** the pack from its bytes (USD2MotionPack); false if they are not one */
	bool Parse(TArray<uint8>&& InBytes);
	bool Find(uint32 Key, int32& OutFrames, int32& OutOffset) const;
};

/** Which packs are loaded: the match's (M.PAC MOT/*) or the entrance program's (DENT.PAC ENT/0100..0102), never both:
 *  59 entrance ids collide with match ids (RE/entrance_findings.md 9). A story scene has its own one and nothing else (EV.PAC EVMT/nnnn) */
enum class ESD2MotionBank : uint8
{
	Match,
	Entrance,
	Story,
};

/** All motion packs the match uses */
class FSD2MotionLibrary
{
public:

	static FSD2MotionLibrary& Get();

	/** takes the packs of the game data (DA_SD2_Motions), again when a data asset changed since; false without any */
	bool EnsureLoaded();

	static uint32 MakeKey(int32 Id, int32 Var, int32 Sel) { return ((uint32)(Id & 0x3FFF) << 16) | ((uint32)(Var & 0xFF) << 8) | (uint32)(Sel & 0xFF); }

	/** Frame count of a motion, 0 if it does not exist */
	int32 NumFrames(int32 Id, int32 Var, int32 Sel) const;

	/** Chunk for one frame (FUN_8002BD78): nullptr for an empty frame or past the end */
	const uint8* GetFrame(int32 Id, int32 Var, int32 Sel, int32 Frame, int32& OutLength) const;

	bool Exists(int32 Id, int32 Var, int32 Sel) const { return NumFrames(Id, Var, Sel) > 0; }

	/** Track header bit 31 (FUN_8002BEE8 / FUN_8002BD78): the track rebases the wrestler when it starts and
	 *  its root x/z keys are steps of the anchor (x4 per frame) instead of root offsets */
	bool IsAnchorTrack(int32 Id, int32 Var, int32 Sel) const;

	/** Number of variants 0..n-1 that exist for (id, sel) */
	int32 NumVariants(int32 Id, int32 Sel = 0) const;

	/** Every track the current bank resolves to (a key shadowed by an earlier pack is visited once), as (id, var, sel) */
	void ForEachTrack(TFunctionRef<void(int32 Id, int32 Var, int32 Sel)> Visit) const;

	/** switch the packs every lookup uses */
	void SetBank(ESD2MotionBank InBank) { Bank = InBank; }
	ESD2MotionBank GetBank() const { return Bank; }

	/** the pack of the story scene that comes; false: it is none */
	bool SetStory(const class USD2MotionPack* Asset);

private:

	bool FindPack(uint32 Key, const FSD2MotionPack*& OutPack, int32& OutFrames, int32& OutOffset) const;
	const TArray<FSD2MotionPack>& InBank() const { return Bank == ESD2MotionBank::Story ? StoryPacks : Bank == ESD2MotionBank::Entrance ? EntrancePacks : Packs; }

	TArray<FSD2MotionPack> Packs;
	TArray<FSD2MotionPack> EntrancePacks;
	TArray<FSD2MotionPack> StoryPacks;
	ESD2MotionBank Bank = ESD2MotionBank::Match;
	uint32 Revision = 0;
	bool bLoaded = false;
};

/** One of the 21 joints (joint table @0x80080E98) */
struct FSD2Joint
{
	uint8 Type = 0;
	uint8 Bone = 0;
	uint8 Depth = 0;
	uint8 NumExtra = 0;

	int32 N = 0;
	int32 K = 0;

	// types 0/9: target P, current C, swing-twist blend angles
	FSD2Mat3 P;
	FSD2Mat3 C;
	int32 Blend[3] = { 0, 0, 0 };

	// other types: angle interpolation
	int32 Cur[3] = { 0, 0, 0 };
	int32 Start[3] = { 0, 0, 0 };
	int32 Tgt[3] = { 0, 0, 0 };

	/** Number of key bytes this joint type consumes */
	int32 KeyBytes() const;

	/** Set a new key reached over N frames; returns bytes consumed */
	int32 Feed(const uint8* Key, int32 InN);

	/** Advance one frame; writes 1 + NumExtra local rotations */
	void Step(FSD2Mat3* OutLocals);

	/** a key's three bytes as a rotation: RotZ(c) * RotY(b) * RotX(a) (FUN_8002487C) */
	static FSD2Mat3 KeyTurn(const uint8* Key);

	/** how far From is off To, as swing and twist (FUN_8001FB9C). bHalfTurn: a swing of exactly half a turn is one (only the motion cameras'
	 *  function knows it, FUN_80021880) */
	static void Split(const FSD2Mat3& From, const FSD2Mat3& To, int32 OutBlend[3], bool bHalfTurn = false);

	/** To, with the rest of the way (4.12) still to go (FUN_80024A44) */
	static FSD2Mat3 OnTheWay(const FSD2Mat3& To, const int32 Blend[3], int32 Rest);
};

/** The decoded pose state of a body: joint keys + root offset, advanced once per game frame. A wrestler's 21 joints, or a thing's one */
struct FSD2MotionPose
{
	FSD2MotionPose();

	/** a thing: only the root joint (joint table 0x8008BDD0) */
	void MakeOneBone() { Joints.SetNum(1); }

	TArray<FSD2Joint> Joints;

	/** Root (hips) offset from the wrestler's base, wrestler-local PS1 units */
	FIntVector Root = FIntVector::ZeroValue;
	FIntVector RootStart = FIntVector::ZeroValue;
	FIntVector RootTarget = FIntVector::ZeroValue;
	int32 RootN = 0;
	int32 RootK = 0;

	/** Local rotation of every skeleton bone (index = EMD bone id, 31 bones) after the last Step */
	FSD2Mat3 Locals[32];

	/** Apply the pose commands of a frame chunk (event records already stripped) */
	void Apply(const uint8* Chunk, int32 Length);

	/** Advance one frame */
	void Step();

	/** Move the base to the current root on the ground plane: zero root x/z (FUN_8003BB74) */
	void CommitRootXZ();

	/** Turn the root joint by a 12-bit angle about Y; used to keep the body still when the
	 *  wrestler's facing changes by the opposite amount (FUN_8003AE90) */
	void RotateRootY(int32 Angle);

	/** set at a camera cut (an entrance part start): the keys of the next applied frame are reached at once - every
	 *  joint and the root start their interpolation at the key instead of at the pose shown before - so the new shot opens on the motion's own first pose. The keys' durations (and an anchor
	 *  track's per-frame x/z steps) are unchanged, so the motion runs on exactly as it would have after its first keys */
	bool bSnapNextKeys = false;

	/** the snap above, applied right after the frame's keys were fed (FSD2MotionRunner::Tick) */
	void SnapFedKeys();

	/** the wrestler's body scale (CHAR +0x102, 4.12): bone offsets about the pelvis and root height keys */
	int32 BodyScale = 4096;

	/** event 0x42 take-off aim (+0x11C, 4.12, 0 = off): scales the horizontal root keys */
	int32 RootScale = 0;

	/** +0x114 bit 8 (= S+0x3C bit 8): the motion plays mirrored (moveset id bit 15). The game mirrors in the decoder
	 *  (FUN_800206f4): every key goes to the other side's joint with its sideways angles negated, and the root keys' x
	 *  is negated (FUN_80020548 / FUN_80020608), so the skeleton (and the mesh) is never reflected: the left arm plays the
	 *  right arm's keys mirrored, and the attack volumes swap sides (FUN_80041958) */
	bool bMirror = false;

	/** +0x114 bit 2: root height keys ignored (ballistic flight sets the height itself) */
	bool bIgnoreRootY = false;

	/** +0x114 bit 1 (events 51 1A / 51 19, cleared at a motion start): the root height keys are NOT scaled by the body
	 *  scale (FUN_800204B4) - the dives, climbs, ring entries, table moves and the paired finishers move the body by the
	 *  authored heights whoever plays them */
	bool bRootYUnscaled = false;

	/** S+0x42: the track being played moves the anchor (set by the runner per fetched frame); S+0x1E: the mode
	 *  latched with each root key (1 = the key's x/z are anchor steps, FUN_80020CF0) */
	bool bAnchorTrack = false;
	int32 RootMode = 0;

	/** anchor steps (wrestler-local, x4) produced by Step since the owner last consumed them */
	int32 AnchorStepX = 0, AnchorStepZ = 0;

	/** the root offset the bones are built from */
	FVector GameRoot() const { return FVector(Root); }

	/** the root height itself: where it is, where its key started and where it ends - what is left of a running height key is dropped */
	void SetRootY(int32 Y) { Root.Y = RootStart.Y = RootTarget.Y = Y; }
	/** the same height seen from an anchor DY lower: a running height key goes on */
	void ShiftRootY(int32 DY);

	/** Parent bone of each skeleton bone (-1 = root) */
	static int32 ParentOf(int32 Bone);

	/** every bone in the world, as the game has them: matrices in 4.12 that carry the body scale, positions in whole units */
	void WorldBones(const TArray<FIntVector>& BoneOffsets, const FIntVector& Base, int32 Facing, FSD2Mat3* OutR, FVector* OutT) const;

	/** a thing's one bone on its base (FUN_8003BFE8): the matrix and the place of its model */
	void OneBone(const FSD2Mat3& BaseR, const FVector& BaseT, FSD2Mat3& OutR, FVector& OutT) const;

	/** puts a joint into a rotation; it stays there until a key moves it */
	void SetJoint(int32 Joint, const FSD2Mat3& R);

	/** A * B in 4.12 */
	static FSD2Mat3 Mul(const FSD2Mat3& A, const FSD2Mat3& B);
	static FSD2Mat3 Transposed(const FSD2Mat3& R);
	/** a direction, turned: whole numbers, each sum cut at the 12th bit and kept within 16 (the coprocessor's) */
	static FIntVector MulDir(const FSD2Mat3& R, const FIntVector& V);
	/** Rz * Ry * Rx of three angles, 4096 to a turn (FUN_8002487C) */
	static FSD2Mat3 TurnZYX(const FIntVector& Angles);

	/** T + R * P in the game's whole numbers */
	static FVector MulPoint(const FSD2Mat3& R, const FVector& T, const FIntVector& P);
	/** a matrix times a 4.12 scale */
	static FSD2Mat3 Scaled(const FSD2Mat3& R, int32 Scale);

private:

	void SetRoot(const FIntVector& Target, int32 InN);
	void FeedAll(const uint8* Vals, int32 InN);

	/** feeds a key of joint Joint (FUN_800206f4 remaps it when mirrored); returns the key bytes consumed */
	int32 FeedJoint(int32 Joint, const uint8* Key, int32 InN);
};

/** Receives the motion event records (FUN_800400A8). Return false to re-fetch in the same tick. */
class ISD2MotionEvents
{
public:
	virtual ~ISD2MotionEvents() = default;
	virtual bool HandleMotionEvents(const uint8* Record, int32 Length) = 0;

	/** the bytes an event takes, its number included */
	static int32 EventLength(uint8 Op);
};

/** Playback state of one wrestler's motion (wrestler +0x98 object: +0x17E id, +0x180 var, +0x184 sel, +0x186 frame) */
struct FSD2MotionRunner
{
	int32 Id = -1;
	int32 Var = 0;
	int32 Sel = 0;
	int32 Frame = 0;
	int32 Ticks = 0;
	int32 PrevId = -1;

	FSD2MotionPose Pose;

	/** FUN_8003BA9C */
	void Start(int32 InId, int32 InVar = 0, int32 InSel = 0, int32 StartFrame = 0);

	/** One game frame (FUN_8003BC24 + joint step) */
	void Tick(ISD2MotionEvents* Events);

	bool IsPastEnd() const;
};
