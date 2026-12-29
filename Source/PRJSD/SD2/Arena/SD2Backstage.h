// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SD2/Arena/SD2ArenaTypes.h"
#include "SD2/Core/SD2PsxCanvas.h"
#include "SD2Backstage.generated.h"

struct FSD2Fighter;
class USD2ArenaCatalog;
class UProceduralMeshComponent;
class UMaterialInstanceDynamic;

/**
 *  A way out of the arena or area the match is in (RE/arena_findings.md 11.5), while the rules let it leave the ring (C0: HARDCORE,
 *  ANYWHERE FALL, I QUIT). The stage build makes one per exit of the arena's data (FUN_800341D0 -> FUN_80031B30); each frame it counts
 *  the men on the floor near it (FUN_80031C64). After a while it opens (FUN_80031E10: the arrows change), and a man there who walks into
 *  the wall with the stick toward the exit, or crashes into it (0x298 frame 1 facing it), takes the match through
 *  (ASD2MatchGameMode::ChangeStage). The times and distances: USD2ArenaCatalog::ExitRules.
 */
struct PRJSD_API FSD2ExitTrigger
{
	int32 X = 0, Y = 0, Z = 0;                       // +0x18, +0x1A, +0x16
	int32 Side = 0;                                  // +0x2C: ESD2RingSide (rotation +0x12 = Side << 10)
	int32 Dest = 0;                                  // +0x2A: the arena it leads to, by its number in the catalog
	FIntVector Arrive = FIntVector::ZeroValue;       // +0x1C / +0x1E / +0x20 -> E38 / E3C
	int32 Both = 0;                                  // +0x24: closed: frames with two there; open: frames open
	int32 Any = 0;                                   // +0x26: closed: frames with anyone there
	bool bArmed = false;                             // +0x28: it is open
	int32 ArrowClock = 0;                            // +0x2E: frames closed

	/** FUN_80031C64: the number of wrestlers within Reach of it (stops at 2) + 0x10 if one of them pushes toward the exit.
	 *  Slots = the four wrestler slots (0x80080658), null = empty */
	int32 Scan(const TArray<const FSD2Fighter*>& Slots, int32 Reach) const;

	/** FUN_80031E10, one frame. bPinCount = the referee is counting a pin (R+0x18 == 1: it closes). OutArrow = the arrow that comes out
	 *  of it on this frame, null = none. True = they go */
	bool Tick(const TArray<const FSD2Fighter*>& Slots, bool bPinCount, const FSD2ExitRules& Rules, const FSD2ExitArrowLook*& OutArrow);
};

namespace SD2Backstage
{
	/** FUN_800341D0: the exits an arena has in a match that belongs to the arena Home (DAT_80080E47). bUnlocked = DAT_80093886 & 1,
	 *  bWallBroken = its weak wall is broken through (DAT_80080E4C) */
	PRJSD_API TArray<FSD2ExitTrigger> BuildTriggers(const USD2ArenaCatalog& Catalog, int32 Arena, int32 Home, bool bUnlocked, bool bWallBroken);

	/** a frame of all of them. Men: by slot, null = empty. Shows: an arrow comes out of one. Gives the one they leave by, null = they stay */
	PRJSD_API const FSD2ExitTrigger* TickExits(TArray<FSD2ExitTrigger>& Exits, const TArray<FSD2Fighter*>& Men, bool bPinCount, const FSD2ExitRules& Rules,
		TFunctionRef<void(const FSD2ExitTrigger& Exit, const FSD2ExitArrowLook& Arrow)> Shows);

	/** FUN_80017A40: the men (by slot, null = empty) come into another area. One after the other each is put on his place there, picks his
	 *  opponent again and turns to him, in his stance. So the first of two still looks to where the second one was in the area they come from.
	 *  That area goes only then. Location: where one is who comes into the new one (FUN_80017A2C) */
	PRJSD_API void Arrive(const TArray<FSD2Fighter*>& Slots, const FIntVector& At, const FSD2ExitRules& Rules, uint8 Location);

	/** FUN_8003F258: idle / walk (0x46..0x49), the stance motions 0x6A4.., or flag 0x80000 */
	PRJSD_API bool IsFreeStanding(const FSD2Fighter& W);
}

/**
 *  An arrow at an exit (FUN_800317DC object, drawn by FUN_80031890) or a piece of its trail (FUN_80031520 / FUN_800315D4): a flat triangle
 *  on the floor that points out of the exit and moves that way. FSD2ExitArrowLook says how it looks.
 *  Draw order: an open exit's arrows go in OT (sz >> 4) - 100, a closed one's in OT 0x753, so both draw over the stage model (its records
 *  sit at the fixed far OT depth, ASD2Venue's custom depth) wherever it is, even when the floor there is under the ramp; a closed one's go
 *  under everything depth-sorted (wrestlers, ring, props), an open one's over what is less than Covers nearer. M_SD2_ExitArrow /
 *  M_SD2_ExitArrowAdd (Scripts/sd2_make_exit_assets.py) do that with the depth test off: drawn where the scene depth is the venue's custom
 *  depth, or (DepthSorted) where PixelDepth - Bias <= scene depth.
 */
UCLASS()
class PRJSD_API ASD2ExitArrow : public AActor
{
	GENERATED_BODY()

public:

	ASD2ExitArrow();

	void Init(const FSD2ExitArrowLook& InLook, const FIntVector& InAt, int32 InSide, bool bInTrail);

	/** one game frame; false = it is gone (destroy it). TrailOut gets the places of the trail pieces to spawn */
	bool GameFrame(TArray<FIntVector>& TrailOut);

	UPROPERTY(Transient)
	FSD2ExitArrowLook Look;

	int32 Side = 0;
	bool bTrail = false;
	FIntVector At = FIntVector::ZeroValue;           // position (game units): +0x18 x, +0x1A y, +0x16 z
	int32 Age = 0;                                   // arrow +0x1C / trail +0x1C

protected:

	UPROPERTY(VisibleAnywhere, Category="SD2")
	TObjectPtr<UProceduralMeshComponent> Mesh;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Mid;

	void Rebuild();
};

/** The NOW LOADING... screen of a stage change (FUN_80017A40: FUN_80013FC4 box (88, 96, 144 x 20) and the text at (96, 100)
 *  on black), on the 320 x 220 match screen */
UCLASS()
class PRJSD_API USD2StageLoadWidget : public USD2PsxCanvasWidget
{
	GENERATED_BODY()

public:

	USD2StageLoadWidget(const FObjectInitializer& ObjectInitializer);

	/** pictures (vblanks) since the change began: black, then the NOW LOADING box (FSD2ExitRules::BlackPictures, FUN_800132F0(30, 1)) */
	int32 Level = 0;

protected:

	virtual void BuildPrims(TArray<FSD2PsxPrim>& Out) const override;
};
