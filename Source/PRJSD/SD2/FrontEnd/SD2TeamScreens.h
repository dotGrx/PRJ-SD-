// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2TeamScreensData.h"
#include "SD2/FrontEnd/SD2ProgramFlow.h"
#include "SD2/FrontEnd/SD2TeamLists.h"
#include "SD2/Teams/SD2Teams.h"
#include "SD2TeamScreens.generated.h"

class USD2MatchSetupSubsystem;
class USD2TeamLibrary;
class USD2WrestlerData;

/** The pages of CREATE A STABLE and CREATE A MANAGER. Those that work on a stable or a pair are the same for a new one and for one that is changed. */
UENUM()
enum class ESD2TeamPage : uint8
{
	None,
	Stables,
	/** what the stable has, and one page for each part of it */
	Stable, Name, Members, Movies, Moves, BreakUp,
	/** which one is changed, and which of the ready-made ones comes back */
	ChooseStable, ReadyMade,
	Managers,
	Pair, Wrestler, Manager, ChoosePair,
	MainMenu
};

/** what all of the pages work with */
struct PRJSD_API FSD2TeamsContext : public FSD2ProgramContext
{
	const USD2TeamScreensData* Look = nullptr;
	USD2MatchSetupSubsystem* Setup = nullptr;
	/** what is worked on: DECISION makes it the game's (0x800f7fa0, 0x800f8310) */
	FSD2Teams Edited;
	/** the places that are worked on (0x801002f4, 0x801002f8) */
	int32 Stable = 0, Pair = 0;
	/** it is a new one */
	bool bNew = false;
	/** the words of ENTRANCE stand there when the stable's page comes back (0x80100454, 0x80100484) */
	bool bAtTheEntrance = false;
	/** both of a new pair are chosen, one after the other (0x801004ac) */
	bool bBoth = false;
	/** the name that falls down the side; it stays there */
	TSharedPtr<FSD2MenuHeaderObj> SideName;

	FSD2Stable& GetStable() { return Edited.Stables[Stable]; }
	FSD2ManagerPair& GetPair() { return Edited.Pairs[Pair]; }
	const FSD2Teams& GetSaved() const;
	/** everybody one can choose, by their names */
	TArray<const USD2WrestlerData*> GetPeople() const;
	/** 0x800c7c20: who has no place in the rankings can be a manager */
	bool CanManage(const USD2WrestlerData* Man) const;
	/** 0x800c31c4: somebody who can be one is nobody's manager yet */
	bool IsAManagerLeft() const;
	/** 0x800c311c, 0x800c3170: a pair but the one that is worked on has them */
	bool IsInAnotherPair(const USD2WrestlerData* Man, bool bAsManager) const;
	/** what was worked on is the game's now, and it is saved; or it is lost */
	void Keep();
	void Forget();
};

/** A page. It begins when it is made; once it knows what comes behind it, it is over. */
class PRJSD_API FSD2TeamPage
{
public:
	explicit FSD2TeamPage(FSD2TeamsContext& InCtx) : Ctx(InCtx) {}
	virtual ~FSD2TeamPage() = default;

	/** one menu frame */
	virtual void Tick(FSD2MenuCanvas& C) = 0;
	virtual FString DebugState() const = 0;

	/** None while it is there */
	ESD2TeamPage Next = ESD2TeamPage::None;

protected:
	FSD2TeamsContext& Ctx;
};

/** A page with a heading, a column of words beside balls, and what it shows between them. The words come and go, everything else slides up from below. */
class PRJSD_API FSD2TeamMenuPage : public FSD2TeamPage
{
public:
	virtual void Tick(FSD2MenuCanvas& C) override;
	virtual FString DebugState() const override;

protected:
	FSD2TeamMenuPage(FSD2TeamsContext& InCtx, const FString& InHeading, const TArray<FSD2TeamWord>& InWords, bool bHeadingIsHeard = true);

	const TArray<FSD2TeamWord>* Words = nullptr;
	FSD2BallMenu Menu;
	FSD2TeamSlide Slide;

	/** the buttons of a frame: new ones, and up and down (also when they are held) */
	virtual void Input(uint16 Edge, int32 Way) = 0;
	/** every frame, when the buttons are through */
	virtual void Update() {}
	virtual void Draw(FSD2MenuCanvas& C) = 0;
	/** the words are new: which of them lead nowhere now? */
	virtual void MarkWords() {}

	ESD2TeamEntry GetEntry() const { return (*Words)[Menu.Cursor].Opens; }
	/** the cursor on this word, wherever it was */
	void PutCursor(ESD2TeamEntry Entry);
	void MarkNowhere(ESD2TeamEntry Entry, bool bNowhere);
	/** the menu gives the buttons to something beside it, or gets them back */
	void DarkenMenu();
	void BrightenMenu() { Menu.Brighten(); }
	/** the page goes: on to this one, or back to it. Then: when nothing of it is seen any more */
	void GoOn(ESD2TeamPage To, TFunction<void()> Then = nullptr) { Leave(To, false, MoveTemp(Then)); }
	void GoBack(ESD2TeamPage To, TFunction<void()> Then = nullptr) { Leave(To, true, MoveTemp(Then)); }
	/** other words take the place of these: they fly away, or they are gone at once */
	void ChangeWords(const TArray<FSD2TeamWord>& InWords);
	void ReplaceWords(const TArray<FSD2TeamWord>& InWords);
	/** a window comes up; what is behind it waits. Then: when it is gone, and was the answer yes? */
	void Say(const FSD2MenuMessage& Message, TFunction<void(bool)> Then = nullptr);

	const USD2TeamScreensData& Look() const { return *Ctx.Look; }

private:
	enum class EPhase : uint8 { Comes, Waits, WordsLeave, WordsCome, Asks, Leaves };
	EPhase Phase = EPhase::Comes;
	int32 PhaseFrame = 0;
	TSharedPtr<FSD2MenuText> Heading;
	const TArray<FSD2TeamWord>* NewWords = nullptr;
	FSD2MenuBox Box;
	TFunction<void(bool)> Answered;
	/** it knows where it goes: this frame is its last one before it leaves */
	ESD2TeamPage GoesTo = ESD2TeamPage::None;
	bool bGoesBack = false;
	TFunction<void()> Left;

	void Go(EPhase NewPhase) { Phase = NewPhase; PhaseFrame = 0; }
	void BuildWords(const TArray<FSD2TeamWord>& InWords);
	void Leave(ESD2TeamPage To, bool bBack, TFunction<void()> Then);
	void OnFrameDrawn();
};

/**
 *  CREATE A STABLE and CREATE A MANAGER (EXE/0009, main loop 0x800a5c58, RE/stable_manager_findings.md): a star opens over the first page of one of them, and one page leads
 *  to the next until the star closes again.
 */
class PRJSD_API FSD2TeamsFlow : public FSD2ProgramFlow
{
public:
	FSD2TeamsContext Ctx;
	TUniquePtr<FSD2TeamPage> Page;

	void Begin(const FSD2MenuArt& Art, const USD2TeamScreensData& Look, USD2MatchSetupSubsystem& Setup, FSD2Rng& Rng, bool bManagers);
	virtual FSD2ProgramContext& GetContext() override { return Ctx; }
	virtual void GoOn(const UObject& From) override {}
	/** which page it is, None between them */
	ESD2TeamPage GetPage() const { return Phase == EPhase::Screen ? Now : ESD2TeamPage::None; }
	virtual FString DebugState() const override;

protected:
	virtual int32 GetStarFrames() const override;
	virtual void OnOpened() override;
	virtual void OnClosed() override;
	virtual bool TickScreen(FSD2MenuCanvas& C) override;

private:
	ESD2TeamPage Now = ESD2TeamPage::None;

	void Show(ESD2TeamPage Which);
};

/** The widget of both. */
UCLASS()
class PRJSD_API USD2TeamsWidget : public USD2ProgramWidget
{
	GENERATED_BODY()

public:

	USD2TeamsWidget(const FObjectInitializer& ObjectInitializer);

	/** false: the game has no stables or no managers */
	bool Begin(bool bManagers, FSD2Rng& Rng);
	const FSD2TeamsFlow& GetFlow() const { return Flow; }
	virtual FString GetStageName() const override { return TEXT("teams"); }

private:

	FSD2TeamsFlow Flow;
};
