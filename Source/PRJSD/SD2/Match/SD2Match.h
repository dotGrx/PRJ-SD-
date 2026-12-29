// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Core/SD2Codes.h"
#include "SD2/Data/SD2MatchEndData.h"
#include "SD2/Match/SD2MatchRules.h"

struct FSD2Fighter;

/**
 *  The crowd (FUN_8004FD64 init, FUN_8004FE74 tick; RE/audio_music_crowd_findings.md 3.2): its steady noises, as loud as slow waves and its
 *  excitement make them, a swell and a shout now and then, sooner the more excited it is. Strikes, reversals and big bumps stir it up; its
 *  mood (0..2, never down) says how loud all its shouts are (gp+0x1F4). What it sounds like and how fast all that goes, its data say
 *  (DA_SD2_Crowd).
 */
struct FSD2Crowd
{
	/** how excited it is, as each of its noises follows it (+0x14, +0x18); the first one is the crowd's */
	TArray<int32> Excitement;
	int32 Impulse = 0;               // +0x1C: what stirs it up right now
	int32 Phases[4] = {};            // +0x20, +0x22, +0x24, +0x26: the waves
	int32 NextSwell = 0;             // +0x2A
	int32 NextShout = 0;             // +0x2E
	int32 State = 0;                 // +0x30: its mood (USD2CrowdData::Moods)
	int32 Level = 0;                 // gp+0x1F4: how loud its shouts are (128 = as they were recorded)
	/** how loud each of its noises is (100 = as it was recorded) */
	TArray<int32> Volumes;

	/** the noises set in */
	TFunction<void()> OnSetsIn;
	/** a swell, a shout; Level and Volumes are those of this frame already */
	TFunction<void(int32 Sound, int32 Volume)> OnSound;

	/** FUN_80050348: somebody has just started a motion of his own (sel 0) */
	void Excite(const FSD2Fighter& W);
	/** one match frame (MatchClock = 0x8008BD90) */
	void Tick(int32 MatchClock);
};

/**
 *  The referee loop (FUN_8004ED.. state machine at 0x8008BD..): spots a pin hold (+0xAC & 0xC00 == 0x800),
 *  counts it (FUN_8004F724), ends it on a kick-out or rope break, and declares the result once a wrestler's
 *  match is decided (A7).
 */
struct FSD2Referee
{
	/** 0x8008BD90: the bell clock, game frames since the match began. The decision stops it for good (0x8008BD94), but not in a
	 *  match that goes on after one */
	int32 Clock = 0;
	bool bClockStopped = false;
	/** what the clock on the screen says: he draws it before he does anything else */
	int32 ShownClock = 0;
	static constexpr int32 FramesAMinute = 1800;

	/** SD2RefereeState */
	int32 State = SD2RefereeState::Watches;
	int32 Frames = 0;                // +0x1A
	int32 Count = 0;                 // +0x1C: (frames + 40) / 45 -> 1 at f5, 2 at f50, 3 at f95
	int32 ShownCount = 0;            // +0x1E
	int32 Pinner = -1;               // +0x22
	bool bOut[4] = {};               // +0x24..: who is being counted out
	ESD2MatchResult Result = ESD2MatchResult::None;
	int32 Winner = -1;
	int32 Loser = -1;
	/** +0x28: a SPECIAL REFEREE is in the match (some slot's control type W+0x47C == 1), rebuilt every tick (FUN_8004EF40).
	 *  While it is set nothing counts by itself: the pin and count-out counts (+0x1C) come from his motions 0xBE / 0xBF
	 *  (FSD2Fighter::TickRefereeCount) and the pin has no kick-out roll (RE/special_referee_findings.md) */
	bool bSpecial = false;
	/** 0x80080E2C: the men out over the top rope, in order (whoever sends in the next man takes them off) */
	TArray<int32> ThrownOut;
	/** not everybody has come yet (ROYAL RUMBLE): the last man in the ring has not won */
	bool bMoreToCome = false;
	/** the match's wrestlers in slot order, as the last Tick saw them (EndCount clears their W+0x57C) */
	TArray<FSD2Fighter*> Wrestlers;
	/** IRON MAN / SLOBBER KNOCKER bookkeeping (falls / wins 0x800963B4, the in-match fall message): FUN_8004F1B0 under CC
	 *  eliminates a beaten opponent through it instead of deciding the match (SD2ContinuousMatch.h); kept by Reset */
	struct FSD2ContinuousMatch* Continuous = nullptr;

	/** Count (pin) / RingOutCount / kick-out / rope break / result, for the HUD (name, value) */
	TFunction<void(FName Event, int32 Value)> OnEvent;
	/** what is heard of him: a number of the sound bank; 100 = as it was recorded */
	TFunction<void(int32 Sound, int32 Volume)> OnSound;

	void Tick(const TArray<FSD2Fighter*>& Fighters, const FSD2MatchRules& Rules = FSD2MatchRules::Default());
	void Reset()
	{
		TFunction<void(FName, int32)> KeepEvent = MoveTemp(OnEvent);
		TFunction<void(int32, int32)> KeepSound = MoveTemp(OnSound);
		FSD2ContinuousMatch* KeepContinuous = Continuous;
		*this = FSD2Referee();
		OnEvent = MoveTemp(KeepEvent);
		OnSound = MoveTemp(KeepSound);
		Continuous = KeepContinuous;
	}
	/** FUN_8004EF00 ("end count"): the count and the shown count go to 0 and every wrestler's W+0x57C (counting) is cleared.
	 *  Also called by the special referee's 0xBE var 2 (he gets up without the count) and when a counting referee is hit */
	void EndCount();
	/** FUN_8003F910: this man may count the count-out (nothing counted yet, or he is the one counting) */
	bool MayCountOut(const FSD2Fighter& W) const;
	/** FUN_8004F9D8: how many legal men are off the ring; a new one starts the count over */
	int32 OutsideScan(const TArray<FSD2Fighter*>& Fighters);

private:
	void Event(FName Name, int32 Value) const { if (OnEvent) { OnEvent(Name, Value); } }
	void SetResult(ESD2MatchResult InResult, int32 InWinner, int32 InLoser);
	void Say(const struct FSD2SoundCue& Cue) const;
	/** "one", "two" ... */
	void SayNumber(int32 Number) const;
	/** FUN_8003EB70 with the count on the screen: his voice and his hand on the mat */
	void CallPin(int32 Number);
	void Watch(const TArray<FSD2Fighter*>& Fighters, const FSD2MatchRules& Rules);
	/** who has done something the rules forbid: his side loses. true: that was it */
	bool JudgeFouls(const TArray<FSD2Fighter*>& Fighters, const FSD2MatchRules& Rules);
	/** who is beaten, who pins somebody. false: that has given him something else to do */
	bool WatchMen(const TArray<FSD2Fighter*>& Fighters, const FSD2MatchRules& Rules);
	void CountPin(const TArray<FSD2Fighter*>& Fighters, const FSD2MatchRules& Rules);
	void CountOut(const TArray<FSD2Fighter*>& Fighters, const FSD2MatchRules& Rules);
};
