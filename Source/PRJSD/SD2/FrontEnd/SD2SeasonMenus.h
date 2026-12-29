// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/FrontEnd/SD2CharacterSelect.h"
#include "SD2/FrontEnd/SD2SavesPage.h"
#include "SD2/FrontEnd/SD2SeasonScreens.h"

/** The season's first menu (State0_FirstMenu 0x800aa87c, FirstMenu_* 0x800b5d70): the season that has begun, a new one, or out again. */
class PRJSD_API FSD2SeasonFirstMenu : public FSD2SeasonScreen
{
public:
	explicit FSD2SeasonFirstMenu(FSD2SeasonContext& InCtx);
	virtual bool Tick(FSD2MenuCanvas& C) override;
	virtual FString DebugState() const override;

private:
	FSD2ListMenu List;
	/** a new season would end the old one */
	FSD2MenuBox Box;
};

/** SAVE DATA behind the first menu: another season can go on from there */
class PRJSD_API FSD2SeasonSaves : public FSD2SeasonScreen
{
public:
	explicit FSD2SeasonSaves(FSD2SeasonContext& InCtx);
	virtual bool Tick(FSD2MenuCanvas& C) override;
	virtual FString DebugState() const override { return Page.DebugState(); }

private:
	FSD2SavesPage Page;
};

/** ENTER PLAYERS (the same class of the original, SeasonMain's state 3): how many play */
class PRJSD_API FSD2SeasonPlayers : public FSD2SeasonScreen
{
public:
	explicit FSD2SeasonPlayers(FSD2SeasonContext& InCtx);
	virtual bool Tick(FSD2MenuCanvas& C) override;
	virtual FString DebugState() const override { return List.DebugState(); }

private:
	FSD2ListMenu List;
};

/** The players choose their men (State4_ChooseMen 0x800aa45c): the character select, everybody with their own pad on their own panel. */
class PRJSD_API FSD2SeasonSelect : public FSD2SeasonScreen
{
public:
	explicit FSD2SeasonSelect(FSD2SeasonContext& InCtx);
	virtual bool Tick(FSD2MenuCanvas& C) override;
	virtual FString DebugState() const override { return TEXT("select: ") + Select.DebugState(); }

private:
	FSD2CharSelect Select;
	bool bBegun = false;

	void Begin();
	void Leave();
};

/** The season's menu (State1_SeasonMenu 0x800aa2f8, SeasonMenu_* 0x800b375c): a column of balls, and the date of the show that comes. */
class PRJSD_API FSD2SeasonMenu : public FSD2SeasonScreen
{
public:
	explicit FSD2SeasonMenu(FSD2SeasonContext& InCtx);
	virtual bool Tick(FSD2MenuCanvas& C) override;
	virtual FString DebugState() const override;

private:
	enum class EPhase : uint8 { Opens, Waits, Closes };
	EPhase Phase = EPhase::Opens;
	int32 PhaseFrame = 0;
	FSD2BallMenu Menu;
	FString Date;

	void Input();
	void Leave();
};
