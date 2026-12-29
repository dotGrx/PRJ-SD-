// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Core/SD2PsxCanvas.h"
#include "SD2/Data/SD2HudData.h"
#include "SD2/Input/SD2Pads.h"
#include "SD2/Match/SD2MatchRules.h"

/** What the HUD shows in one frame: USD2HudWidget reads it off the match. */
struct PRJSD_API FSD2HudState
{
	/** who is on a place of the match */
	struct FMan
	{
		bool bHere = false;                          // AC bit 0
		int32 Role = 0;                              // SD2Role
		FString Name;
		int32 Meter = 0;                             // of 100
		int32 Specials = 0;
		bool bReady = false;                         // he can do his finisher now
		bool bHuman = false;
		int32 Pad = 0;
		bool bComesIn = false;                       // he is on his way to the ring
		int32 Falls = 0;                             // FSD2ContinuousMatch::Falls
	};
	TArray<FMan, TInlineAllocator<4>> Men;
	FSD2MatchRules Rules;

	/** counts its own frames (0x8008BD7C) */
	int32 Frame = 0;
	/** the clock of the match (0x8008BD90), and what the referee's clock shows of it */
	int32 Clock = 0;
	int32 ShownClock = 0;

	bool bPlates = false;
	bool bClock = false;                             // and the count

	/** the referee's count: the number, and how many frames ago he said it (-1: he does not count) */
	int32 Count = 0;
	int32 CountAge = -1;
	bool bCountsRingOut = false;

	/** frames since SMACKDOWN! began to fly across the screen, 0: it does not */
	int32 FlyBy = 0;
	/** NOW LOADING */
	bool bLoading = false;
	/** SLOBBER KNOCKER, the last screen: how many he has beaten, -1: it is not on */
	int32 Beaten = -1;
	/** what is said when somebody has won */
	TArray<FSD2HudPicture, TInlineAllocator<2>> Pictures;

	/** ROYAL RUMBLE: how many have come in, and the seconds until the next one does; -1: nothing of it */
	int32 Entrants = -1;
	int32 Countdown = -1;
	/** the place whose plate each player's cursor is on, -1: there is no such player */
	int32 Cursors[SD2::NumPads] = { -1, -1, -1, -1 };
};

/** Draws the HUD (DA_SD2_Hud) the way SD2 does: everything it says is a primitive of the canvas. */
class PRJSD_API FSD2HudPainter
{
public:

	FSD2HudPainter(const USD2HudData& InLook, TArray<FSD2PsxPrim>& InOut) : Look(InLook), Out(InOut) {}

	/** all of a match */
	void Match(const FSD2HudState& Now);

	/** FUN_80019144: name, meter, saved finishers, and what some matches have besides */
	void Plate(const FSD2HudState& Now, int32 Place);
	/** FUN_8004EC4C */
	void Clock(const FSD2HudState& Now);
	/** FUN_8004EBA8, FUN_8004E8DC */
	void Count(const FSD2HudState& Now);
	/** FUN_8004E14C */
	void FlyBy(int32 Frame);
	/** FUN_80013FC4 and a text: NOW LOADING */
	void Loading();
	/** FUN_800199CC under B8: the seconds until the next man comes in */
	void Countdown(int32 Seconds);
	/** FUN_800186A0 under CC */
	void Beaten(int32 Men);

private:

	/** how deep everything lies: SD2's ordering table */
	enum EDepth : int32 { Front = 0, OnThePlate = 1, ThePlate = 2, MeterFull = 3, MeterEmpty = 4, WindowEdge = 10, WindowFill = 11 };

	const USD2HudData& Look;
	TArray<FSD2PsxPrim>& Out;
	/** the side of the window it is drawn on (FSD2PsxPrim::Anchor) */
	float Side = 0.0f;

	void On(ESD2HudSide Where);
	void Picture(UTexture2D* Texture, const FIntPoint& Corner, int32 Depth, const FColor& Colour = FColor(128, 128, 128));
	void Box(const FIntPoint& Corner, const FIntPoint& Size, const FColor& Colour, int32 Depth, bool bHalf = false);
	void Text(const USD2FontData* Font, const FString& Text, const FIntPoint& Corner, int32 Depth, const FColor& Colour = FColor(128, 128, 128));
	/** FUN_8004E8DC without its labels */
	void Number(const USD2FontData* Font, int32 N, const FIntPoint& Middle, const FColor& Colour = FColor(128, 128, 128));
	void Window(const FSD2HudWindow& W);

	/** FUN_80019144 under B8: who plays him, and who could take him over */
	void Players(const FSD2HudState& Now, int32 Place, const FSD2HudPlate& P);
};
