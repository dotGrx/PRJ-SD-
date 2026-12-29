// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2MatchEndData.h"

struct FSD2Fighter;
struct FSD2MatchRules;

/** The bell after a decision (FUN_8004E83C, FUN_8004E7A4): it is an object of its own and rings on whatever happens then. */
struct PRJSD_API FSD2DecisionBell
{
	/** the referee has decided */
	void Ring() { Ages.Add(0); }
	/** once a game frame, the one of the decision too */
	void Tick(TFunctionRef<void(const FSD2TimedSound&)> Play);
	int32 NumRinging() const { return Ages.Num(); }

private:
	TArray<int32, TInlineAllocator<2>> Ages;
};

/**
 *  How a match ends: the message, then the winners pose (FUN_800199CC from LAB_8001A280 on, FUN_800186A0). This keeps the time
 *  and says when something is over; what is shown and heard is in USD2MatchEndData, and what the arena, the camera and the
 *  music do about it is the match game mode's business.
 */
struct PRJSD_API FSD2MatchEnding
{
	enum class EPhase : uint8
	{
		/** nobody has won yet */
		MatchIsOn,
		Message,
		/** the message is over, the winners' screen has not begun: a match that ended backstage goes back to the ring */
		BetweenScreens,
		Winners,
		/** nothing moves any more */
		Over,
	};

	EPhase Phase = EPhase::MatchIsOn;
	/** the game frames of the phase so far; the decision's own is the first one of the message */
	int32 Frames = 0;
	/** what the message says */
	ESD2MatchResult Reason = ESD2MatchResult::None;
	/** nobody says it: TIME-UP when it does not mean a draw (FUN_800180D8) */
	bool bSilent = false;
	/** who poses, the winner first */
	TArray<FSD2Fighter*, TInlineAllocator<4>> Winners;

	bool IsMatchOn() const { return Phase == EPhase::MatchIsOn; }
	/** it is, or it has been decided in this very frame */
	bool WasMatchOn() const { return IsMatchOn() || (IsMessage() && Frames <= 1); }
	bool IsMessage() const { return Phase == EPhase::Message; }
	bool IsWinnersScreen() const { return Phase == EPhase::Winners; }
	bool IsEverythingOver() const { return Phase == EPhase::Over; }

	/** the match is decided; in the game frame of the decision, before Tick */
	void Begin(ESD2MatchResult Result, bool bInSilent);
	/** before a game frame, with what has been pressed on the first pad: the message or the winners' screen is over */
	bool IsOver(uint16 Pressed) const;
	void EndMessage() { Phase = EPhase::BetweenScreens; }
	void End() { Phase = EPhase::Over; }

	/** FUN_800186A0: the winner and those of his team who wrestled pose, everybody else lies out of sight. By slot; Result is what
	 *  the match counts as, not the message */
	void BeginWinners(TConstArrayView<FSD2Fighter*> BySlot, int32 Winner, ESD2MatchResult Result, const FSD2MatchRules& Rules);

	/** at the end of a game frame */
	void Tick(TFunctionRef<void(const FSD2TimedSound&)> Play);

	/** what is over the picture after this game frame */
	TConstArrayView<FSD2HudPicture> GetPictures() const;

	/** he stands in the middle of the ring, at rest, one of its corners in mind for the pose */
	static void PutInTheMiddle(FSD2Fighter& F, int32 Corner);
};
