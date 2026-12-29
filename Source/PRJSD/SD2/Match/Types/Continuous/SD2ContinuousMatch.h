// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2MatchEndData.h"

struct FSD2Fighter;
struct FSD2Referee;
struct FSD2MatchRules;
struct FSD2Rng;

/**
 *  The match loop's continuous modes (RE/ironman_slobberknocker_findings.md): rule CB (IRON MAN BF + CB, the TIME LIMIT
 *  TITLE CA + CB, SLOBBER KNOCKER CB + CC). A decision does not end the match:
 *  - IRON MAN (CB, not CC; FUN_800199CC's CB branch): the referee's result scores a fall for its winner (BF:
 *    0x800963B4[B0]++, not for a double count-out; CA: the winner becomes the only holder), the fall message plays for 60
 *    frames over the running match (FUN_800182A8), every A7 is cleared and the match goes on - nobody is reset, the clock
 *    keeps running. TIME-UP: the most falls wins (FUN_800196C8; TIME-UP shown without its call, then the winner screen),
 *    a tie is a draw (TIME-UP with the call 0x84, no winner screen).
 *  - SLOBBER KNOCKER (CC): a beaten opponent (slot 1 decided) is out (FUN_8004F1B0: A6 4, stun 0, everyone retargets, the
 *    player's win 0x800963B4[0]++, the fall message); he walks to his side's ropes and rolls out;
 *    out of the ring the match loop shows NOW LOADING for two frames and loads the next opponent (FUN_800165BC picks him,
 *    FUN_80019734 brings him in running from the aisle). The player's own decision or TIME-UP ends the match: the player
 *    poses and "RESULT n" shows his wins.
 */
struct PRJSD_API FSD2ContinuousMatch
{
	/** 0x800963B4: s16 per slot. IRON MAN falls, the CA holder, CC the player's wins (slot 0) */
	int16 Falls[4] = { 0, 0, 0, 0 };
	/** 0x8008BD68 (gp+0xA0): the fall message's frame (FUN_800182A8), -1 none; 0 = starts on the next message tick */
	int32 Msg = -1;
	/** 0x8008BDA4 (gp+0xDC): what the fall message shows */
	ESD2MatchResult Kind = ESD2MatchResult::None;
	/** 0x80080E48: CC, the next opponent's countdown (3 set, 2 / 1 NOW LOADING drawn, then he is loaded) */
	int32 Loading = 0;
	/** 0x80080E50: CC, the numbers of the wrestlers already sent in (none at the load, FUN_800166C0) */
	TSet<int32> Sent;
	/** the match loop's sounds: id, volume */
	TFunction<void(int32 Id, int32 Volume)> OnSound;

	/** a beaten man is out and the match goes on (the referee's call; Match may be null): SLOBBER KNOCKER, BATTLE ROYAL */
	static void Eliminate(FSD2ContinuousMatch* Match, FSD2Fighter& F, const TArray<FSD2Fighter*>& Fighters, const FSD2MatchRules& Rules);

	/** FUN_800182A8 (CB / C4): one match-loop frame of the fall message, before the result check. What it draws is seen in the next
	 *  frame */
	void TickMessage();
	/** the message over this frame's picture */
	TConstArrayView<FSD2HudPicture> GetPictures() const;

	/** FUN_800196C8: the slot with the most falls, -1 when two or more share the most */
	int32 FallsLeader() const;

	/** FUN_800199CC's CB branch (not CC) for a result the referee just set (not TIME-UP): the fall scores (BF / CA), the
	 *  message starts, every decision is cleared and the match goes on. Returns false for TIME-UP (the caller ends it) */
	bool ScoreFall(FSD2Referee& Ref, const TArray<FSD2Fighter*>& Fighters, const FSD2MatchRules& Rules);

	/** FUN_800199CC CC: slot 1 out of the ring (A5 1) and out of the match (A6 4) starts the countdown; true on the frame
	 *  the next opponent loads (FUN_80019734) */
	bool TickLoading(const FSD2Fighter* Opponent);
	/** the countdown has drawn NOW LOADING over this frame's picture (FUN_80013FC4 box + the large font, its two frames) */
	bool IsLoadingShown() const { return bLoadingShown; }

	/** FUN_800165BC: the next opponent out of Roster (the numbers of everybody who can come). RAND(), masked to as many bits as
	 *  the greatest number needs (SD2: & 0x7F for 0..67), until it is a wrestler who has not been sent yet and is not the
	 *  player; after 256 draws everybody can come again. -1 when there is nobody but the player */
	static int32 PickOpponent(FSD2Rng& Rng, TSet<int32>& InOutSent, int32 PlayerChar, const TArray<int32>& Roster);

	/** the opponent's slot and team under CC (the setup template 0x80080A84 -> 0x800808DC, FUN_800166C0) */
	static constexpr int32 OpponentSlot = 1;
	static constexpr int32 OpponentTeam = 1;

private:
	bool bMessageShown = false, bLoadingShown = false;
};
