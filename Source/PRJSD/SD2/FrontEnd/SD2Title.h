// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/FrontEnd/SD2MenuCommon.h"
#include "SD2Title.generated.h"

/**
 *  The title screen "PRESS START" (EXE/0006 title.cpp, FUN_800a6124; RE/menu_screens_findings.md section 2): a picture tinted
 *  by a colour that goes from one to the next (FUN_800a68b4), circuit planes flying through a tunnel towards the camera (GTE
 *  perspective, the screen centre swaying, FUN_800a7044), the logo with pulsing glows and PRESS START with its glow. Fades in;
 *  Start fades it out; after a time without Start SD2 runs its attract demo. What it is made of is data (FSD2TitleLook).
 */
class PRJSD_API FSD2TitleScreen
{
public:
	enum class EPhase : uint8 { Intro, Main, Outro, Finished };
	enum class EResult : uint8 { None, Start, Timeout };

	EPhase Phase = EPhase::Finished;
	EResult Result = EResult::None;
	int32 PhaseFrame = 0;
	int32 MainFrames = 0;                // iVar16

	void Begin(const FSD2TitleLook& InLook);
	void Tick(uint16 Held, FSD2MenuCanvas& C);
	FString DebugState() const;

	/** debug: pin the per-frame randomness (the plane respawn index adds the vblank counter) */
	int32 VBlank = 0;

private:
	/** a picture of the title; those of the background all have the colour of the moment */
	struct FPart
	{
		FSD2MenuPictureLook Where;
		uint32 Colour = SD2Menu::Full;
		bool bBackground = false;
	};
	struct FPlane { FIntVector Place = FIntVector::ZeroValue; int32 Shape = 0; };
	/** takes a part (or the background: -1) from or to its colour */
	struct FFade { int32 Part = -1; uint32 Base = 0; bool bIn = true; int32 T = 0; };

	const FSD2TitleLook* Look = nullptr;
	TArray<FPart> Parts;
	TArray<int32> LogoGlows;             // their places in Parts
	int32 PressGlow = INDEX_NONE;
	TArray<FPlane> Planes;
	TArray<FFade> Fades;
	uint32 BgColour = 0;                 // DAT_800df4f0
	bool bCycler = false;
	int32 CycleT = 0, CycleIdx = 1;
	int32 Sway = 0;                      // the angle of the tunnel's middle...
	FIntPoint Middle = FIntPoint::ZeroValue;   // ...and where it is (GTE OFX / OFY, FUN_800badd8)
	uint8 RndIdx = 0;                    // 0x800DF408
	uint8 LogoPulse = 0x80, PressPulse = 0x80;
	uint16 PrevHeld = 0;

	void UpdateObjects();
	void Draw(FSD2MenuCanvas& C) const;
	void StartFades(bool bIn);
	/** a colour V / 4096 as bright */
	static uint32 Scale(uint32 Base, int32 V);
	/** where a point of the tunnel is on the screen; returns how far away it is */
	int32 Project(const FIntVector& V, int32& OutX, int32& OutY) const;
};

/** the title widget */
UCLASS()
class PRJSD_API USD2TitleWidget : public USD2MenuScreenWidget
{
	GENERATED_BODY()

public:

	USD2TitleWidget(const FObjectInitializer& ObjectInitializer);

	void Begin();
	void GameFrame(uint16 Pad);
	const FSD2TitleScreen& GetTitle() const { return Title; }
	FSD2TitleScreen& GetMutableTitle() { return Title; }

private:

	FSD2TitleScreen Title;
};
