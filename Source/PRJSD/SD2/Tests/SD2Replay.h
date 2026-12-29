// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"

/**
 *  Whole matches of the real game, tick by tick (recorded by RE/tools/replay_capture, read from RE/work/replay/*.rep): every tick the men get
 *  the pads and the random numbers they got there, and what comes out of the port's frame is compared with what came out there - motion,
 *  variant, track, frame, place, facing, side, location, flags, stun, damage, meter, and how many random numbers were drawn. A difference
 *  is counted under its kind; a wrong value is put right and the match goes on, after a wrong motion it goes on at the next moment when
 *  everybody stands free or lies.
 *  -rep=<part of a name> only these; -replaylog every difference; -from=a -to=b with it: every tick of that window
 */
void SD2TestReplay(const FString& Params, bool bLog, TFunctionRef<void(bool, const FString&)> Check, TFunctionRef<void(const FString&)> Info);
