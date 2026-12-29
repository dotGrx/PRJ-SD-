// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/FrontEnd/SD2Bracket.h"
#include "SD2/FrontEnd/SD2CardVersus.h"
#include "SD2/FrontEnd/SD2CardView.h"
#include "SD2/FrontEnd/SD2SeasonScreens.h"

struct FSD2SeasonCard;
struct FSD2SeasonCardLook;
struct FSD2SeasonWord;
struct FSD2Tournament;
enum class ESD2SeasonEntry : uint8;

/** The picture of the show that begins (PrepareShow 0x800aed50); behind it everything is booked. */
class PRJSD_API FSD2SeasonShowPicture : public FSD2SeasonScreen
{
public:
	explicit FSD2SeasonShowPicture(FSD2SeasonContext& InCtx);
	virtual bool Tick(FSD2MenuCanvas& C) override;
	virtual FString DebugState() const override;

private:
	UTexture2D* Picture = nullptr;
	int32 Frame = 0;
};

/**
 *  The card of a show (CardScreen_* 0x800cf118 .. 0x800d49a4): its matches one above the other, the last one on top. A new card rolls up to
 *  its first match and the show's name falls in; later a star opens over the match that has just been held. The menu leads through the list
 *  of matches, to the next one, which can be wrestled or skipped, and out of the show after the last one. The VS screen and the tree of a
 *  tournament belong to the card, it is there again behind them. What all this does to the season is FSD2SeasonShow's business.
 */
class PRJSD_API FSD2SeasonCardScreen : public FSD2SeasonScreen
{
public:
	explicit FSD2SeasonCardScreen(FSD2SeasonContext& InCtx);
	virtual bool Tick(FSD2MenuCanvas& C) override;
	virtual FString DebugState() const override;

private:
	enum class EPhase : uint8
	{
		/** the tournament's tree, before its first match and after each one */
		Tree,
		/** a new card comes from below, then the show's name falls in while the menu opens */
		Rolls, NameFalls,
		StarOpens, MenuOpens,
		/** the menu has the buttons, or the list of matches, or the question whether a match shall be skipped */
		Waits, List, Asks,
		MenuCloses,
		/** on to the match that comes */
		Moves,
		/** the card's last frame before the VS screen, the screen itself, and what comes behind it */
		BeforeVersus, Versus, AfterVersus,
		/** a scene is due, or the match itself; before a scene the star closes over the card */
		SceneComes, MatchComes, StarCloses,
		/** the show is over */
		Leaves, Ends
	};
	EPhase Phase = EPhase::Rolls;
	int32 PhaseFrame = 0;

	/** the matches */
	FSD2CardView View;
	FSD2BallMenu Menu;
	const TArray<FSD2SeasonWord>* Words = nullptr;
	ESD2SeasonEntry Chosen;
	FSD2MenuBox Box;
	TSharedPtr<FSD2MenuHeaderObj> Name;
	FSD2CardVersus Vs;
	FSD2BracketScreen Bracket;
	/** the VS screen is there, behind the pause before it */
	bool bVersusIsOn = false;
	/** a scene has led straight to the VS screen: the card hasn't been seen before it */
	bool bNotSeenYet = false;

	const FSD2SeasonCardLook& Look() const;
	const FSD2SeasonCard& Card() const;
	void Go(EPhase NewPhase) { Phase = NewPhase; PhaseFrame = 0; }

	// ---- what is drawn (0x800d1bc0)
	void DrawCard(FSD2MenuCanvas& C);
	void DrawSide(FSD2MenuCanvas& C) const;
	/** what the card is about now */
	FSD2CardView::EMode GetMode() const;

	// ---- the way through it
	void OpenMenu(const TArray<FSD2SeasonWord>& InWords, ESD2SeasonEntry First);
	void OpenTheNextMenu();
	void CloseMenu();
	void ShowSelect();
	void Input();
	void ListInput();
	void MenuIsGone();
	/** the match that has been held stands in the middle, or the one that still comes when it was broken off or left; the menu opens again */
	void ShowMatch(bool bStar);
	void ToVersus();
	void VersusIsOver(bool bBack);
	bool TickVersus(FSD2MenuCanvas& C);
	bool GoOnBehindVersus();
	void BeginTree();
	bool TickTree(FSD2MenuCanvas& C);
	/** the tournament as far as its matches on the card have been held; who has won the last one, who has lost it */
	FIntPoint MakeTournament(FSD2Tournament& T) const;
	bool IsTournaments(int32 Match) const;
	void OnFrameDrawn();
};
