// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/FrontEnd/SD2MenuCommon.h"
#include "SD2/FrontEnd/SD2MenuScreens.h"
#include "SD2/Input/SD2Pads.h"
#include "SD2ProgramFlow.generated.h"

class USoundBase;

/** What the parts of the front end that are a program of their own on the disc (the season, CREATE A P.P.V.) work with, all of their screens. */
struct PRJSD_API FSD2ProgramContext : public FSD2MenuContext
{
	/** the buttons of the four pads in this frame, and which of them are plugged in (bit n = pad n) */
	uint16 Held[SD2::NumPads] = {};
	int32 Connected = 1;
	/** what is to be heard; none: silence */
	USoundBase* Song = nullptr;
	/** how long a song fades that ends, in frames */
	int32 FadeFrames = 0;
	/** begins in this frame and is heard once, whatever the song does */
	USoundBase* Jingle = nullptr;
	/** for so many frames nothing is drawn and no button counts */
	int32 Wait = 0;

	/** the menus listen to the first pad */
	void Read() { Pad.Read(Held[0]); }
};

/**
 *  The way through the screens of such a program: a star opens over its background, then one screen follows the other, and a star closes over the last one. When it
 *  is finished the main menu comes, or another level where it goes on.
 */
class PRJSD_API FSD2ProgramFlow
{
public:
	virtual ~FSD2ProgramFlow() = default;

	enum class EPhase : uint8 { Opens, Screen, Closes, Finished };

	EPhase Phase = EPhase::Finished;
	int32 PhaseFrame = 0;
	FSD2MenuBackground Bg;

	virtual FSD2ProgramContext& GetContext() = 0;
	const FSD2ProgramContext& GetContext() const { return const_cast<FSD2ProgramFlow*>(this)->GetContext(); }

	/** one menu frame with the buttons of the pads and those that are plugged in; false: nothing was drawn, the picture stays */
	bool Tick(TConstArrayView<uint16> Pads, int32 Connected, FSD2MenuCanvas& C);

	/** the main menu can come */
	bool IsFinished() const { return Phase == EPhase::Finished && GetContext().Wait == 0; }
	/** it goes on in another level (GoOn), not with the main menu */
	bool GoesOn() const { return IsFinished() && bGoesOn; }
	virtual void GoOn(const UObject& From) = 0;

	virtual FString DebugState() const = 0;

protected:
	bool bGoesOn = false;

	void Go(EPhase Next) { Phase = Next; PhaseFrame = 0; }
	/** everything as it is when the program is loaded */
	void Reset(const FSD2MenuArt& Art, FSD2Rng& Rng);
	void MoveStar(bool bCloses);
	/** how long the star takes that is on its way */
	virtual int32 GetStarFrames() const;
	virtual void OnOpened() = 0;
	virtual void OnClosed() = 0;
	/** EPhase::Screen: the screen that is there draws its frame */
	virtual bool TickScreen(FSD2MenuCanvas& C) = 0;
	/** "phase=Opens/3 wait=0" */
	FString DescribePhase() const;
};

/** The widget of such a program: runs its screens (GameFrame, 60 Hz) and draws them. */
UCLASS(Abstract)
class PRJSD_API USD2ProgramWidget : public USD2MenuScreenWidget
{
	GENERATED_BODY()

public:

	USD2ProgramWidget(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer) {}

	const FSD2ProgramFlow& GetProgram() const { return *Program; }
	FSD2ProgramFlow& GetProgram() { return *Program; }

	/** one menu frame. Pad 1 leads through the menus, each player chooses with their own; bit n of Connected = pad n is plugged in */
	void GameFrame(TConstArrayView<uint16> Pads, int32 Connected);
	FSD2MenuBackground& GetBackground() { return GetProgram().Bg; }
	/** what is to be heard now, and in how many seconds the song before it fades when there is none */
	USoundBase* GetSong() const { return GetProgram().GetContext().Song; }
	float GetFadeSeconds() const { return GetProgram().GetContext().FadeFrames / 60.0f; }
	/** its random numbers go on by the number of the picture (0x800a9574), as those of the other menus do */
	void EndOfFrame(uint8 Picture);
	FString GetDebugState() const;
	/** what the front end calls it (ASD2FrontEndGameMode::GetStage) */
	virtual FString GetStageName() const { return FString(); }

protected:

	/** the way through its screens; who derives from this has one */
	FSD2ProgramFlow* Program = nullptr;

private:

	/** how many frames have drawn something, for tests */
	int32 Drawn = 0;
};
