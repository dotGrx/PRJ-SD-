// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Match/SD2MatchCameraSolver.h"
#include "SD2/Motion/SD2MotionPlayer.h"

struct FSD2Fighter;

/** A camera on the way along the keys of its track: a bone in somebody's ground frame. In the game's whole numbers. */
struct PRJSD_API FSD2CameraPath
{
	/** a key: u8 frames, s16 x, y, z, three angles / 16 */
	static constexpr int32 KeyBytes = 10;

	/** a tick: the keys that begin in it (null: none), then on to the last one. Scale (4.12): so many times farther away.
	 *  true: a key that is reached at once took it somewhere else, a cut inside the track */
	bool Follow(const uint8* Keys, int32 Length, int32 Scale = 0x1000);
	/** what is seen from there (world -> view). It looks along the bone's -x */
	SD2::FFixedMatrix ViewFrom(const FVector& Base, int32 Facing) const;

	FIntVector At = FIntVector::ZeroValue;
	FSD2Mat3 Turn;

private:

	/** a key: the frames it takes, the place, the turn */
	void Feed(const uint8* Key, int32 Scale);
	/** FUN_8001E888: on the way to the last key. The counters are bytes and step before they are used: a key's first tick is already on its way */
	void Step();

	FIntVector From = FIntVector::ZeroValue, To = FIntVector::ZeroValue;
	FSD2Mat3 TurnTo;
	int32 Blend[3] = { 0, 0, 0 };
	uint8 PlaceFrames = 0, PlaceCount = 0, TurnFrames = 0, TurnCount = 0;
};

/**
 *  A camera that belongs to a motion (FUN_80021B08, FUN_80021C38; RE/motion_camera_findings.md): one bone in its owner's ground frame, moved by
 *  a track of its own (sel 50..54 and 60) for as long as he stays in that motion. In the game's whole numbers.
 */
struct FSD2MotionCamera
{
	const FSD2Fighter* Owner = nullptr;
	int32 Id = 0, Var = 0, Sel = 0;
	/** how many frames of its track it has played: a clock of its own, not the motion's */
	int32 Frame = 0;
	/** one for every camera: the same motion started again is another shot */
	int32 Serial = 0;
	bool bDead = false;
	/** a key that is reached at once took it somewhere else in this tick: a cut inside the track */
	bool bJumped = false;

	/** one tick; true when it sets the view. A big move's leaves the match camera on for its first ticks (not in an entrance) */
	bool Tick(bool bEntrance, SD2::FFixedMatrix& OutView);

private:

	FSD2CameraPath Path;
};

/**
 *  What the game shows: the match camera (or the winners' orbit), and over it the cameras of the men's motions, the newest last. No actors and no
 *  floating point: ASD2MatchCamera places its view in the world, the replay test compares it with the game's own.
 */
class FSD2MatchView
{
public:

	/** the match camera itself */
	FSD2MatchCameraSolver Solver;

	/** entrances (EXE/0000 FUN_800B2F6C / FUN_800A89DC): one motion camera at a time, writing from its first tick, and the last view is held once
	 *  it is gone (no match camera underneath) */
	bool bEntrances = false;

	/** the match camera starts anew (FUN_80021FD0). Its first view is shown at once; it is worked out again in its first tick */
	void Reset(TConstArrayView<const FSD2Fighter*> Men);

	/** the winners' screen (FUN_80021784 / FUN_80021804): a slow orbit of the ring instead of the match camera */
	void StartWinnerOrbit();

	/** a motion or another variant of it starts (FUN_800472D4 -> FUN_80021B08): the shot he picked (FSD2Fighter::PickMoveShot, sel 50..54, -1 none)
	 *  and sel 60 always */
	void OnMotionStart(const FSD2Fighter* Mover, int32 Id, int32 Var, int32 Shot);

	void DropMotionCameras();

	/** the match camera's turn in a tick (FUN_80022058): the men's own steps are done, the referee's comes next */
	void TickMatchCamera(TConstArrayView<const FSD2Fighter*> Men);

	/** the motions' cameras: after the referee, before anybody is pushed. What a hit starts gets its camera with its first pose, in the next tick */
	void TickMotionCameras();

	/** world -> view, as the GTE takes it (without the picture's vertical squash) */
	const SD2::FFixedMatrix& Get() const { return View; }

	/** the same as the game draws with it: its picture is squashed to the lines the television shows (FUN_8002163C) */
	SD2::FFixedMatrix GetDrawn() const { return Drawn(View); }
	static SD2::FFixedMatrix Drawn(const SD2::FFixedMatrix& InView);

	/** does a surface show its front? Three of its corners, clockwise for whoever looks at the front, in the space of a model; Turn, At: how the
	 *  model stands (FUN_80062C80, FUN_80064F18, FUN_8006549C: decided by whole points of the picture) */
	bool Faces(const FSD2Mat3& Turn, const FVector& At, TConstArrayView<FIntVector> Corners) const;

	/** the view is that of a motion's own camera */
	bool ShowsAMove() const { return Source > 0; }

	/** the last tick was a cut: another camera took over, a camera's first shot, or a key that jumps */
	bool WasCut() const { return bCut; }

	/** does the match camera look at him? Nobody who is not there yet or out of the match, no manager or helper on the floor, no referee the
	 *  computer plays, no partner at his place on the apron */
	static bool Follows(const FSD2Fighter& Man);
	static FSD2CameraSubject SubjectOf(const FSD2Fighter& Man);

private:

	void Gather(TConstArrayView<const FSD2Fighter*> Men, TArray<FSD2CameraSubject>& Out);

	/** who made the view: a motion camera's serial, or one of these */
	enum { Nobody = 0, MatchCamera = -1, WinnerOrbit = -2 };

	TArray<FSD2MotionCamera> MotionCameras;
	SD2::FFixedMatrix View;
	int32 Source = Nobody;
	int32 ShownSource = Nobody;
	int32 NextSerial = 1;
	int32 OrbitFrame = INDEX_NONE;
	bool bCut = false;
};
