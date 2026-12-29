// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"

/**
 *  The ring's moving parts, ported from the game (see RE/ring_ropes_findings.md):
 *  - ropes (FUN_80037A6C): 4 sides x 3 ropes, each with up to two contact slots that ring down as a
 *    damped half-sine; the rope is piecewise linear between the turnbuckle ends and the slots
 *  - turnbuckles (FUN_80037CBC): vertical wobble per pad
 *  - mat bounce (FUN_800396B8 / FUN_800397B8): impact bounce of the mat, big impacts pluck every rope
 *  One Tick per 30 Hz game frame. PS1 units; rope displacement a = down, b = toward the ring centre.
 */
struct FSD2RingSim
{
	static constexpr int32 NumSides = 4;
	static constexpr int32 NumRopes = 3;
	static constexpr int32 NumSegments = 6;          // rope object [0]
	static constexpr int32 SegmentLength = 926;      // rope object [1]

	struct FSlot
	{
		int32 Count = 0;           // half cycles left (0x78 when excited)
		uint16 Phase = 0;
		int32 Index = 0;           // rope vertex 1..6
		int32 CurB = 0, CurA = 0;  // displacement now
		int32 AmpB = 0, AmpA = 0;  // amplitude << 4
	};

	struct FRope
	{
		bool bPushed[2] = { false, false };
		FSlot Slot[2];
	};

	struct FTurnbuckle
	{
		uint16 Phase = 0;
		int32 Count = 0;
		int32 Cur = 0;
		int32 Amp = 0;
	};

	FRope Ropes[NumSides * NumRopes];                // index side * 3 + rope
	FTurnbuckle Turnbuckles[NumSides * NumRopes];    // index corner * 3 + rope

	/** mat impact: power p (0..3) and the two countdowns of FUN_800396B8 (gp+0x2F4 mat bounce, gp+0x2F8 skirt flap);
	 *  the ring's creation (FUN_800393F4 -> FUN_80039730) leaves both at 0 */
	int32 ImpactPower = 0;
	int32 BounceTicks = 0;
	int32 FlapTicks = 0;

	/** current mat surface offset (down, PS1 units); DAT_8008BF88 = MatOffset - 1200 */
	int32 MatOffset = 0;

	// ---- apron skirt (FUN_800397B8 second half + FUN_8003A478; RE/ring_ropes_findings.md "Apron skirt")
	// Each side is 16 x 4 quads on a 17 x 5 vertex grid: column v = 0..16 at side-local x = -3200 + 400 v, row r = 0..4 at
	// y = -1200 + 300 r, z = -3200 (+z = toward the ring centre). The same state drives all four sides.
	static constexpr int32 SkirtRows = 5;
	static constexpr int32 SkirtColumns = 17;
	static constexpr int32 SkirtPhases = 16;

	/** ripple counters per vertex row (0x80086A84): an impact sets -1, -6, -11, -16, -21; +2 per frame while < 29, the
	 *  row shows ripple table entry c once c >= 0 (it runs down the skirt, one row every 2.5 frames) */
	int32 SkirtRow[SkirtRows] = { 30, 30, 30, 30, 30 };

	/** column phases (0x80086B3C, 12-bit): while FlapTicks counts down the first 8 turn forward and the last 8 back by
	 *  0x28 + 4 t per frame. They never reset, so the pleats keep the last flap's shape */
	int32 SkirtPhase[SkirtPhases] = { 0, 1536, 3072, 512, 2048, 3596, 1024, 2560, 0, 1536, 3072, 512, 1536, 2560, 3072, 3596 };

	/** this frame's skirt rows (after Tick): colour (one channel, GT4 vertex colour: 0x40 = texture x 0.5) and the
	 *  outward bulge (PS1 units, rows 1..4 of columns 2..15) */
	int32 SkirtRowColour[SkirtRows] = { 0x40, 0x40, 0x40, 0x40, 0x40 };
	int32 SkirtRowBulge[SkirtRows] = { 0, 0, 0, 0, 0 };

	/** the stage's light flicker this frame (0x8008BED8 = (cos a + cos b + cos c + sin d) / 64, set by the venue): the
	 *  skirt gets flicker >> 5 brighter (clamped with the flash term to 0..32) */
	int32 Flicker = 0;

	/** One skirt vertex this frame: side 0..3, column 0..16, row 0..4 -> its offset in the side's frame (DZ toward the ring
	 *  centre, DY down, PS1 units) and its vertex colour (one channel, 0x80 = texture x 1) */
	void SkirtVertex(int32 Side, int32 Column, int32 Row, int32& OutDZ, int32& OutDY, int32& OutColour) const;

	/** the flash / flicker brightness of a skirt side (0..32) */
	int32 SkirtLight(int32 Side) const;

	FSD2RingSim();

	/** a ring that has just been built: nothing of it moves (the pleats of the skirt, the crowd's flashes and the light are not its own) */
	void Rest();

	/** One game frame */
	void Tick();

	/** FUN_800389DC: push rope (side, rope) at `Along` (rope-local x) by (a down, b inward). b == 10000 plucks. */
	void Excite(int32 Side, int32 Rope, int32 Along, int32 A, int32 B);

	/** FUN_80038B8C: kick a turnbuckle pad vertically */
	/** motion events 0x64..0x67 (FUN_8003B0AC): the crowd's camera flashes for 30 / 40 / 50 / 60 frames
	 *  (0x8008BEDE timer, 0x8008BEE0 level), played by the venue */
	void CameraFlash(int32 Level);
	int32 FlashTimer = 0;
	int32 FlashLevel = 0;

	/** this frame's flash light yaw (0x8008BEDC, 12-bit), -1 = none: set by the venue. The apron turned away from it gets brighter */
	int32 LightYaw = -1;

	void ExciteTurnbuckle(int32 Corner, int32 Rope, int32 V);

	/** FUN_800396B8: something hit the mat with power p (event 0x60 + p); p >= 2 plucks all ropes */
	void MatImpact(int32 Power);

	/** Displacement (a, b) of every rope vertex 0..6 (the game's draw-time control points, FUN_80037E68) */
	void RopePoints(int32 Side, int32 Rope, FIntPoint OutAB[NumSegments + 1]) const;

	/** Vertical offset of a turnbuckle pad */
	int32 TurnbuckleOffset(int32 Corner, int32 Rope) const { return Turnbuckles[Corner * NumRopes + Rope].Cur; }

	/** FUN_80038D04: the side whose ropes are nearest to a ring position */
	static int32 NearestSide(int32 X, int32 Z);

	/** Position rotated into side s's frame (that side's ropes are at local z = -SD2::Places().Ropes) */
	static void ToSideFrame(int32 Side, int32 X, int32 Z, int32& OutX, int32& OutZ);

private:

	int32 Rand();
	int32 RandIndex = 0;
};
