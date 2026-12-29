// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2SeasonPagesData.h"
#include "SD2/FrontEnd/SD2MenuCommon.h"

namespace SD2Menu
{
	/** a place in a list as it is said: 1ST, 2ND, 3RD, 4TH, 11TH, 21ST. Ends: behind 1, 2, 3, and behind all others */
	PRJSD_API FString Ordinal(int32 Number, const TArray<FString>& Ends);
}

/** A pair of arrows that say that there is more (EXE/0004 0x800ae21c): they pulse, and one of them jumps when it goes on that way. */
struct PRJSD_API FSD2MenuArrows
{
	const FSD2MenuArrowsLook* Look = nullptr;
	/** none of them can be seen */
	bool bShown = true;
	/** there is more that way */
	bool bBack = true, bOn = true;

	void Start(const FSD2MenuArrowsLook& InLook);
	/** 0x800ae50c / 0x800ae5a8: it goes back (-1) or on (1) */
	void Jump(int32 Way) { (Way < 0 ? BackJump : OnJump) = 0; }
	/** 0x800ae324: every frame, before anything else has moved */
	void Update();
	/** as far from their places as their page */
	void Draw(FSD2MenuCanvas& C, FIntPoint By) const;

private:
	uint8 Count = 0;
	int32 BackJump = INDEX_NONE, OnJump = INDEX_NONE;
	uint32 BackColour = 0, OnColour = 0;

	void DrawOne(FSD2MenuCanvas& C, const FSD2MenuPictureLook& Arrow, uint32 Colour, FIntPoint At) const;
};

/** Lines that are away while a page moves, and come back out of the dark (EXE/0004 0x800b5ae4): half of the time nothing, half of it brighter and brighter. */
struct PRJSD_API FSD2MenuLineFade
{
	void Start(int32 InFrames) { T = 0; Frames = InFrames; }
	void Hide() { T = -1; Frames = 0; }
	void Update() { T += T >= 0 && T <= Frames * 2 + 1 ? 1 : 0; }
	/** false: they are not there */
	bool IsVisible() const { return T > Frames || Frames == INDEX_NONE; }
	FColor Of(const FColor& Colour) const;

private:
	int32 T = 0, Frames = INDEX_NONE;
};
