// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;

/**
 *  Tells when a scene that has just changed can be shown (the curtain, NOW LOADING): it was drawn for some frames, nothing of
 *  it compiles or streams in any more, and the frames come evenly (the first ones of a new scene build pipeline states, render
 *  targets and shadow maps).
 */
struct PRJSD_API FSD2SceneGate
{
	/** once in every rendered frame */
	void Frame();

	/** the scene changes now: it is not ready before a few frames on */
	void Close() { Changed = GFrameCounter; }
	bool IsOpen() const;

	/** asks for the textures of everything in the level, before it is seen */
	static void Prestream(const UWorld& World, float Seconds = 3.0f);

	/** has everything compiled that this material can be drawn with, before it is seen: the editor would do it then, and show its grey squares
	 *  meanwhile (a cooked game has it all) */
	static void Precompile(UMaterialInterface* Material);

	/** To another level (its package, its object path or only its name). The picture is black by now and stays black: the engine is not to draw
	 *  this level again, without the screens over it. Options: more of the level's URL ("?game=...") */
	static void Leave(const UObject& From, const FString& Level, const TCHAR* Options = TEXT(""));

private:

	uint64 Changed = 0;
	int32 SmoothFrames = 0;                  // in a row, each under 50 ms
};
