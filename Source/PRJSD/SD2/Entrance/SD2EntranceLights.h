// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Core/SD2Rng.h"
#include "SD2/Motion/SD2MotionPlayer.h"

class USD2EntranceLibrary;
struct FSD2Fighter;
struct FSD2LightScript;

/**
 *  The entrance program's lighting (EXE/0000, RE/entrance_lighting_findings.md), one tick per movie frame. Its numbers are
 *  in USD2EntranceLibrary:
 *  - the default rig = the match's stage-0 rig (0x800A1224): key A, key B, a fill from below and ambient; the light script
 *    (events 6B key / 6C ambient) lerps key and ambient;
 *  - point lights: event 13 on tracks 10 and 11 (invisible emitters on member 0's anchor) registers a coloured light at the
 *    emitter for n ticks; a wrestler takes the nearest two in reach: the nearest replaces the fill, the second key B;
 *  - photo flashes (64..67): a random one-tick white light from a random direction, replacing the fill;
 *  - 1B / 1C fade key and ambient to black / back to the default; 26 is a one-tick grey screen tile.
 *  Everything a model sees on a tick was registered on the tick before.
 */
struct PRJSD_API FSD2EntranceLights : public ISD2MotionEvents
{
	struct FPoint
	{
		FVector Pos = FVector::ZeroVector;           // PS1 world, snapshot of the emitter when registered
		int32 Rgb[3] = { 0, 0, 0 };                  // bytes (c5 << 3)
	};

	// ---- the state to show this tick
	int32 Key[3] = { 0x600, 0x600, 0x600 };          // LCM columns 0 / 1 (both keys), per channel
	int32 Ambient[3] = { 0x30, 0x30, 0x30 };         // back colour bytes
	bool bFlash = false;                             // a camera's: white
	FVector FlashDir = FVector::ZeroVector;          // PS1, points at the light (|L| ~ 2.05 x 4096)
	TArray<FPoint> Lit;                              // what glows this tick (whom it lights, USD2ModelLight knows)
	int32 TileGrey = -1;                             // 26 v: grey 0..248 this tick (50 % blend), -1 none

	/** the entrance program has the match's random table (0x800E8490) with an index of its own (0x800EC7D4): the flashes come from it, and
	 *  which of its cameras a motion gets. It carries on from entrance to entrance */
	FSD2Rng Rng;

	/** what the next tick will show: the angle of a flash, -1 = none (0x800EC784), and what glows */
	int32 GetNextFlash() const { return PendingFlashAngle; }
	const TArray<FPoint>& GetNextLit() const { return Shown; }

	/** a team's entrance starts: the default rig, its light script, no lights */
	void Begin(const USD2EntranceLibrary* Library, int32 ScriptNumber);

	/** the emitters of motion Id begin (FUN_800B0AC8). SD2 makes those of the FIRST motion anew at every part (FUN_800B0FB0),
	 *  the ones that are still running go on */
	void StartEmitters(int32 Id);

	/** one tick: what shows now (from the last tick), then the script, the emitter, the flash object */
	void Tick(const FSD2Fighter& Member0);

	/** events seen on the wrestler's own track this tick (64..67 flash level, 26 tile, 1B / 1C fades) */
	void OnFlashEvent(int32 Level);
	void OnTileEvent(int32 V) { PendingTile = V; }
	void OnFadeEvent(bool bToBlack, int32 N);

	// ISD2MotionEvents: the emitter's track (13 c1 c2 n)
	virtual bool HandleMotionEvents(const uint8* Record, int32 Length) override;

private:
	struct FLerp
	{
		int32 S[3] = { 0, 0, 0 }, E[3] = { 0, 0, 0 };
		int32 N = 0, K = 0;
		bool bActive = false;
	};
	struct FRegistered
	{
		FVector Pos = FVector::ZeroVector;
		int32 C1[3] = { 0, 0, 0 }, C2[3] = { 0, 0, 0 }, Step[3] = { 0, 0, 0 };
		int32 N = 1, J = 0;
	};
	const USD2EntranceLibrary* Data = nullptr;
	const FSD2LightScript* Script = nullptr;
	int32 Tick0 = 0;                                 // entrance tick (the script's frame)
	FLerp KeyLerp, AmbientLerp;
	TArray<FRegistered> Registered;                  // alive (max 11)
	TArray<FPoint> Shown;                            // what the registry held at the end of last tick

	TArray<FSD2MotionRunner> Emitters;
	FVector EmitterPos = FVector::ZeroVector;        // of the one that is running its events

	// flash object (FUN_800B4BB8)
	int32 FlashTimer = 0, FlashLevel = 0;
	int32 PendingFlashAngle = -1;
	int32 PendingTile = -1;

	static void LerpStep(FLerp& L, int32 Out[3]);
	void SetDefault(int32 OutKey[3], int32 OutAmbient[3]) const;
};
