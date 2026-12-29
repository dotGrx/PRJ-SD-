// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/FrontEnd/SD2ProgramFlow.h"
#include "SD2PpvScreens.generated.h"

class USD2PpvScreensData;
class USD2PpvSubsystem;
class USD2SeasonScreensData;
struct FSD2PpvMenuLook;

/** The screens of CREATE A P.P.V., and what lies behind them. */
UENUM()
enum class ESD2PpvScreen : uint8
{
	None, FirstMenu,
	/** a P.P.V. is made there, and then it is held */
	Card,
	Rankings,
	/** a match is made in the menus of the exhibition, or it is held */
	Maker, Match,
	MainMenu
};

/** what all of its screens work with */
struct PRJSD_API FSD2PpvContext : public FSD2ProgramContext
{
	const USD2PpvScreensData* Look = nullptr;
	/** the card is that of a season's show */
	const USD2SeasonScreensData* Season = nullptr;
	USD2PpvSubsystem* Ppv = nullptr;
	/** which row of the first menu the ball is on when it comes */
	int32 MenuCursor = 0;
};

/** A screen of CREATE A P.P.V. It begins when it is made; once it knows what comes behind it, it is over. */
class PRJSD_API FSD2PpvScreen
{
public:
	explicit FSD2PpvScreen(FSD2PpvContext& InCtx) : Ctx(InCtx) {}
	virtual ~FSD2PpvScreen() = default;

	/** one menu frame */
	virtual bool Tick(FSD2MenuCanvas& C) = 0;
	virtual FString DebugState() const = 0;

	/** None while it is there */
	ESD2PpvScreen Next = ESD2PpvScreen::None;

protected:
	FSD2PpvContext& Ctx;
};

/** CREATE A P.P.V., AUDIENCE RANKING, SAVE & EXIT (cppvtop, 0x800b2fc4 .. 0x800b3ad4). Its name falls down the side before anything else is there. */
class PRJSD_API FSD2PpvMenu : public FSD2PpvScreen
{
public:
	explicit FSD2PpvMenu(FSD2PpvContext& InCtx);
	virtual bool Tick(FSD2MenuCanvas& C) override;
	virtual FString DebugState() const override;

private:
	enum class EPhase : uint8 { NameFalls, RowsCome, Waits, RowsLeave };
	EPhase Phase = EPhase::NameFalls;
	int32 PhaseFrame = 0;
	/** how far the rows still are from their places (FSD2MenuRowsLook::GetHeight) */
	int32 Open = 0;
	int32 Cursor = 0;
	/** how long it has been there: what pulses goes by it */
	int32 Frames = 0;
	TSharedPtr<class FSD2MenuHeaderObj> Name;
	TArray<TSharedPtr<FSD2MenuSprite>> Balls;
	TSharedPtr<FSD2MenuSprite> Glow;
	TSharedPtr<FSD2MenuBar> Line;

	const FSD2PpvMenuLook& Look() const;
	void Go(EPhase NewPhase) { Phase = NewPhase; PhaseFrame = 0; }
	void DrawRows(FSD2MenuCanvas& C);
	void Input();
	void Move(int32 By);
};

/**
 *  CREATE A P.P.V. (EXE/0003, main loop 0x800a628c, RE/ppv_findings.md): a star opens over its first menu, from there to the card or to AUDIENCE RANKING. Over the
 *  card the star closes for a match, for the menus in which one is made, and it opens over the card again behind them. Its song is heard all the time.
 */
class PRJSD_API FSD2PpvFlow : public FSD2ProgramFlow
{
public:
	FSD2PpvContext Ctx;
	TUniquePtr<FSD2PpvScreen> Screen;

	void Begin(const FSD2MenuArt& Art, const USD2PpvScreensData& Look, const USD2SeasonScreensData& Season, USD2PpvSubsystem& Ppv, ESD2PpvScreen First);
	virtual FSD2ProgramContext& GetContext() override { return Ctx; }
	virtual void GoOn(const UObject& From) override;
	/** which screen it is, None between them */
	ESD2PpvScreen GetScreen() const { return Phase == EPhase::Screen ? Now : ESD2PpvScreen::None; }
	/** it is finished, because a match is made now (USD2PpvSubsystem::Making) */
	bool IsMakingAMatch() const { return IsFinished() && Now == ESD2PpvScreen::Maker; }
	virtual FString DebugState() const override;

protected:
	virtual void OnOpened() override;
	virtual void OnClosed() override;
	virtual bool TickScreen(FSD2MenuCanvas& C) override;

private:
	/** the screen that is there, or the one that comes when the star has opened or closed */
	ESD2PpvScreen Now = ESD2PpvScreen::None;

	void Show(ESD2PpvScreen Which);
	/** a star closes: to the main menu, or into a match */
	void Leave(ESD2PpvScreen For);
};

/** The widget of its screens. */
UCLASS()
class PRJSD_API USD2PpvWidget : public USD2ProgramWidget
{
	GENERATED_BODY()

public:

	USD2PpvWidget(const FObjectInitializer& ObjectInitializer);

	/** false: the game has no P.P.V. to create */
	bool Begin(ESD2PpvScreen First = ESD2PpvScreen::FirstMenu);
	const FSD2PpvFlow& GetFlow() const { return Flow; }
	/** the menus in which a match is made for it */
	FSD2MenuFlow::FPart GetMaker() const;
	virtual FString GetStageName() const override { return TEXT("ppv"); }

private:

	FSD2PpvFlow Flow;
};
