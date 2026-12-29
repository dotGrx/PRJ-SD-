// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/FrontEnd/SD2ProgramFlow.h"
#include "SD2SeasonScreens.generated.h"

class USD2SeasonScreensData;
struct FSD2SeasonProgramLook;
class USD2SeasonSubsystem;
class USoundBase;

/** The screens of the season, and the main menu that lies behind them. */
UENUM()
enum class ESD2SeasonScreen : uint8
{
	None, FirstMenu, Saves, EnterPlayers, ChooseTheMen, Menu,
	/** STATUS: everybody, and the card of one of them */
	StatusList, StatusMan,
	/** programs of their own, with a background and a song of their own: a star between them and the season */
	BeltRecords, Rankings,
	/** the show that comes: its picture, then its card */
	ShowPicture, Card,
	/** a scene is due, or a match (FSD2SeasonShow::GetStep) */
	Scene, Match,
	MainMenu
};

/** what all screens of the season work with */
struct PRJSD_API FSD2SeasonContext : public FSD2ProgramContext
{
	const USD2SeasonScreensData* Look = nullptr;
	USD2SeasonSubsystem* Season = nullptr;
	/** where BELT RECORDS and RANKINGS lead back to: the season's menu, or the main menu when they are opened from there */
	ESD2SeasonScreen Home = ESD2SeasonScreen::Menu;
	/** how many play: whoever chooses the men after ENTER PLAYERS */
	int32 NumPlayers = 0;
	/** STATUS: whose card it is, and where the cursor was on the list */
	int32 StatusMan = INDEX_NONE;
	int32 StatusCursor = 0;

	/** PlaySong(-1) 0x800af2d0: the song fades, and everything stands still until it is over */
	void StopSong();

	/** the song of the show that is on */
	USoundBase* GetShowsSong() const;

	/** what a man is called, whoever it is; somebody nobody knows has no name */
	FString NameOf(int32 Man) const;
};

/** A screen of the season. It begins when it is made; once it knows what comes behind it, it is over. */
class PRJSD_API FSD2SeasonScreen
{
public:
	explicit FSD2SeasonScreen(FSD2SeasonContext& InCtx) : Ctx(InCtx) {}
	virtual ~FSD2SeasonScreen() = default;

	/** one menu frame; false: nothing was drawn, the picture stays */
	virtual bool Tick(FSD2MenuCanvas& C) = 0;
	virtual FString DebugState() const = 0;

	/** None while it is there */
	ESD2SeasonScreen Next = ESD2SeasonScreen::None;

protected:
	FSD2SeasonContext& Ctx;
};

/**
 *  SEASON (EXE/0002 SeasonMain 0x800a984c, RE/season_screens_findings.md): a star opens over the background, then one screen follows the
 *  other. On the way out the song fades and the star closes. The season is saved by itself whenever a screen begins (USD2SaveSubsystem::Autosave).
 */
class PRJSD_API FSD2SeasonFlow : public FSD2ProgramFlow
{
public:
	FSD2SeasonContext Ctx;
	TUniquePtr<FSD2SeasonScreen> Screen;

	/** First: the screen that comes when the star has opened; Home: see FSD2SeasonContext */
	void Begin(const FSD2MenuArt& Art, const USD2SeasonScreensData& Look, USD2SeasonSubsystem& Season, ESD2SeasonScreen First, ESD2SeasonScreen Home = ESD2SeasonScreen::Menu);
	virtual FSD2ProgramContext& GetContext() override { return Ctx; }
	virtual void GoOn(const UObject& From) override;
	/** which screen it is, None between them */
	ESD2SeasonScreen GetScreen() const { return Phase == EPhase::Screen ? Now : ESD2SeasonScreen::None; }
	virtual FString DebugState() const override;

protected:
	virtual int32 GetStarFrames() const override;
	virtual void OnOpened() override;
	virtual void OnClosed() override;
	virtual bool TickScreen(FSD2MenuCanvas& C) override;

private:
	/** the screen that is there, or the one that comes when the star has opened or closed */
	ESD2SeasonScreen Now = ESD2SeasonScreen::None;

	/** the look of BELT RECORDS and RANKINGS; none for the screens of the season itself */
	const FSD2SeasonProgramLook* ProgramOf(ESD2SeasonScreen Which) const;
	/** whose background it is; none: the season's */
	const FSD2SeasonProgramLook* Own = nullptr;
	/** a new background with its song, and the star that opens over it; then this screen */
	void Open(ESD2SeasonScreen First);
	void Show(ESD2SeasonScreen Which);
	/** a star closes: to the main menu, into a match, into a program of its own or back out of it */
	void Leave(ESD2SeasonScreen For);
	/** a scene comes, or a match: they are in another level */
	void GoElsewhere();
};

/** The widget of the season's screens. */
UCLASS()
class PRJSD_API USD2SeasonWidget : public USD2ProgramWidget
{
	GENERATED_BODY()

public:

	USD2SeasonWidget(const FObjectInitializer& ObjectInitializer);

	/** false: the game has no season */
	bool Begin(ESD2SeasonScreen First = ESD2SeasonScreen::FirstMenu, ESD2SeasonScreen Home = ESD2SeasonScreen::Menu);
	virtual FString GetStageName() const override { return TEXT("season"); }

private:

	FSD2SeasonFlow Flow;
};
