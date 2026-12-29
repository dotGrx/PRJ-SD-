// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/FrontEnd/SD2CardVersus.h"
#include "SD2/FrontEnd/SD2CardView.h"
#include "SD2/FrontEnd/SD2NameEntry.h"
#include "SD2/FrontEnd/SD2PpvGraph.h"
#include "SD2/FrontEnd/SD2PpvScreens.h"

struct FSD2PpvCardLook;
struct FSD2PpvWord;
struct FSD2SeasonCardLook;
enum class ESD2PpvEntry : uint8;

/**
 *  The card of a P.P.V. (cppv, 0x800ab634 .. 0x800b2000). While it is made its menu leads to its matches, each of which is made in the menus of the exhibition,
 *  to its name and to DECISION, with which it begins. Then it is a show like those of the season: from match to match, each of them held or skipped. What
 *  is done with the P.P.V. is USD2PpvSubsystem's business.
 */
class PRJSD_API FSD2PpvCard : public FSD2PpvScreen
{
public:
	explicit FSD2PpvCard(FSD2PpvContext& InCtx);
	virtual bool Tick(FSD2MenuCanvas& C) override;
	virtual FString DebugState() const override;

private:
	enum class EPhase : uint8
	{
		/** the matches come from below, then its name falls in while the menu opens */
		Rolls, NameFalls,
		/** a match has been made or held: the star opens over it */
		StarOpens, MenuOpens,
		/** the menu has the buttons, or the list of matches, or a question */
		Waits, List, Asks,
		/** CLEAR ALL: the matches fall */
		RowsFall,
		/** the card's last frame before what was chosen begins to happen */
		Decided,
		MenuCloses,
		/** its name is written instead of the matches */
		Names,
		/** on to the match that comes */
		Moves,
		/** the card's last frame before the VS screen, and that screen */
		BeforeVersus, Versus,
		/** over the card, before a match is made */
		StarCloses,
		/** it is over: what the audience thought */
		Rated
	};
	EPhase Phase = EPhase::Rolls;
	int32 PhaseFrame = 0;

	/** the matches */
	FSD2CardView View;
	FSD2BallMenu Menu;
	const TArray<FSD2PpvWord>* Words = nullptr;
	/** what the menu closes for, and what the question is about */
	ESD2PpvEntry Chosen;
	FSD2MenuBox Box;
	TSharedPtr<FSD2MenuHeaderObj> Name;
	FSD2CardVersus Vs;
	FSD2NameEntry NameEntry;
	FSD2PpvGraph Graph;
	/** what the audience thought is there instead of the matches */
	bool bIsRated = false;
	/** nothing goes up beside the matches */
	bool bStripIsGone = false;

	const FSD2PpvCardLook& Look() const;
	/** what it has from the season's card */
	const FSD2SeasonCardLook& CardLook() const;
	void Go(EPhase NewPhase) { Phase = NewPhase; PhaseFrame = 0; }
	/** it is still made, no show is on */
	bool IsMade() const;

	// ---- what is drawn (0x800ae7d4)
	void DrawCard(FSD2MenuCanvas& C);
	void DrawName(FSD2MenuCanvas& C) const;
	FSD2CardView::EMode GetMode() const;
	/** the colours of the rows and lines while the buttons go through a P.P.V. that is made, or those of a show */
	void SetColours(bool bMaking);

	// ---- the way through it
	void OpenMenu(const TArray<FSD2PpvWord>& InWords, ESD2PpvEntry First);
	/** the menu of the show, as far as it has got */
	void OpenTheShowsMenu();
	void CloseMenu();
	void ShowPrompts();
	void DropName();
	void NameIsWritten();
	/** a question or a message; false: there is none */
	bool Ask(const struct FSD2MenuMessage& Message, ESD2PpvEntry About);
	void Input();
	void Choose(ESD2PpvEntry Entry);
	void ListInput();
	void Answered();
	/** how long the menu closes for what was chosen */
	int32 GetCloseFrames() const;
	void MenuIsGone();
	void VersusIsOver();
	void OnFrameDrawn();
};
