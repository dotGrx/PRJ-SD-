// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2ManagerPages.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Data/SD2FontData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Match/SD2MatchSetup.h"
#include "SD2/Wrestler/SD2Locomotion.h"

using Entry = ESD2TeamEntry;
using Page = ESD2TeamPage;
using Sound = ESD2MenuSound;

// ================================================================================================================ MANAGERS

FSD2ManagersPage::FSD2ManagersPage(FSD2TeamsContext& InCtx) : FSD2TeamMenuPage(InCtx, InCtx.Look->Headings.Managers, InCtx.Look->Menus.Managers)
{
	List.Begin(Look().PairList, Ctx.Edited.Pairs.Num(), 0);
	Slide.From = Look().PairList.ComesFrom;
	List.Take(false);
}

void FSD2ManagersPage::MarkWords()
{
	MarkNowhere(Entry::New, Ctx.Edited.FreePair() == INDEX_NONE || !Ctx.IsAManagerLeft());
}

void FSD2ManagersPage::Input(uint16 Edge, int32 Way)
{
	if (Way != 0)
	{
		List.HasButtons() ? List.Go(Way, Ctx.Sounds) : Menu.Go(Way, Ctx.Sounds);
	}
	if (List.HasButtons())
	{
		if (Edge & (SD2Pad::Cross | SD2Pad::Triangle))
		{
			List.Take(false);
			BrightenMenu();
			Ctx.Play(Edge & SD2Pad::Cross ? Sound::Select : Sound::Back);
		}
	}
	else if (Edge & SD2Pad::Cross)
	{
		Ctx.Play(Sound::Select);
		switch (GetEntry())
		{
		case Entry::List:
			List.Take(true);
			DarkenMenu();
			break;
		case Entry::New:
			// first the one, then the other
			Ctx.Pair = Ctx.Edited.FreePair();
			Ctx.bNew = Ctx.bBoth = true;
			GoOn(Page::Wrestler);
			break;
		case Entry::Edit: GoOn(Page::ChoosePair); break;
		default: GoOn(Page::MainMenu); break;
		}
	}
	else if (Edge & SD2Pad::Triangle)
	{
		Ctx.Play(Sound::Back);
		GoBack(Page::MainMenu);
	}
}

void FSD2ManagersPage::Draw(FSD2MenuCanvas& C)
{
	List.Draw(C, Slide, [this, &C](int32 i, FIntPoint At) { SD2TeamDraw::Pair(C, Look().PairInAList, Ctx.Edited.Pairs[i], i, At, false); });
}

// ================================================================================================================ NEW, EDIT

FSD2PairPage::FSD2PairPage(FSD2TeamsContext& InCtx)
	: FSD2TeamMenuPage(InCtx, InCtx.bNew ? InCtx.Look->Headings.New : InCtx.Look->Headings.Edit, InCtx.bNew ? InCtx.Look->Menus.NewPair : InCtx.Look->Menus.OldPair)
{
	if (Ctx.bBoth)
	{
		// 0x800c3aa4: both were chosen one after the other, so it can be kept
		PutCursor(Entry::Decision);
		Ctx.bBoth = false;
	}
}

void FSD2PairPage::MarkWords()
{
	if (Ctx.bNew)
	{
		MarkNowhere(Entry::Decision, !Ctx.GetPair().IsThere());
		return;
	}
	MarkNowhere(Entry::Manager, !Ctx.IsAManagerLeft());
}

void FSD2PairPage::Input(uint16 Edge, int32 Way)
{
	if (Way != 0)
	{
		Menu.Go(Way, Ctx.Sounds);
	}
	if ((Edge & SD2Pad::Start) && !Menu.IsNowhere(Menu.Num() - 1))
	{
		PutCursor(Entry::Decision);
		Ctx.Play(Sound::Move);
	}
	if (Edge & SD2Pad::Triangle)
	{
		Ctx.Play(Sound::Back);
		GoBack(Page::Managers, [this]() { Ctx.Forget(); });
	}
	else if (Edge & SD2Pad::Cross)
	{
		switch (GetEntry())
		{
		case Entry::Wrestler:
		case Entry::Manager:
			Ctx.Play(Sound::Select);
			GoOn(GetEntry() == Entry::Wrestler ? Page::Wrestler : Page::Manager);
			break;
		case Entry::BreakUp:
			Say(Look().Messages.AskToBreakUp, [this](bool bYes)
			{
				if (bYes)
				{
					// (it is still seen while it goes)
					GoOn(Page::Managers, [this]()
					{
						Ctx.GetPair() = FSD2ManagerPair();
						Ctx.Keep();
					});
				}
			});
			break;
		default:
			Decide();
			break;
		}
	}
}

void FSD2PairPage::Decide()
{
	const FSD2TeamMessages& Messages = Look().Messages;
	const FSD2ManagerPair& Mine = Ctx.GetPair();
	const FSD2MenuMessage* Wrong = Mine.Wrestler.IsNull() ? &Messages.NoWrestler : Mine.Manager.IsNull() ? &Messages.NoManager
		: Ctx.IsInAnotherPair(Mine.Wrestler.LoadSynchronous(), false) ? &Messages.HasAManager : Ctx.IsInAnotherPair(Mine.Manager.LoadSynchronous(), true) ? &Messages.ManagesAnother : nullptr;
	if (Wrong)
	{
		Say(*Wrong);
		return;
	}
	Ctx.Play(Sound::Select);
	Ctx.Keep();
	GoOn(Page::Managers);
}

void FSD2PairPage::Draw(FSD2MenuCanvas& C)
{
	const FIntPoint At = Look().Places.Pair;
	SD2TeamDraw::Pair(C, Look().Pair, Ctx.GetPair(), Ctx.Pair, FIntPoint(At.X, Slide.Of(At.Y)), true);
}

// ================================================================================================================ SELECT SUPERSTAR, SELECT MANAGER

FSD2PairPersonPage::FSD2PairPersonPage(FSD2TeamsContext& InCtx, bool bInManager)
	: FSD2TeamMenuPage(InCtx, bInManager ? InCtx.Look->Headings.Manager : InCtx.Look->Headings.Wrestler, InCtx.Look->Menus.Taken), bManager(bInManager)
{
	People = Ctx.GetPeople().FilterByPredicate([this](const USD2WrestlerData* W) { return Ctx.CanManage(W) == bManager; });
	Before = Mine();
	List.Begin(Look().People, People.Num(), 0);
	DarkenMenu();
}

void FSD2PairPersonPage::Input(uint16 Edge, int32 Way)
{
	if (Way != 0)
	{
		List.HasButtons() ? List.Go(Way, Ctx.Sounds) : Menu.Go(Way, Ctx.Sounds);
	}
	auto GoToTheMenu = [this](Sound Heard)
	{
		List.Take(false);
		BrightenMenu();
		Ctx.Play(Heard);
	};
	if (Edge & SD2Pad::Start)
	{
		GoToTheMenu(Sound::Move);
	}
	else if (Edge & SD2Pad::Cross)
	{
		if (!List.HasButtons())
		{
			if (Mistaken)
			{
				Mine() = *Mistaken;
			}
			Ctx.Play(Sound::Select);
			GoOn(!bManager && Ctx.bBoth ? Page::Manager : Page::Pair);
			return;
		}
		// (0x800c4798 also refuses who is in this pair already. And it writes before it looks: who was refused is in the pair now, or nobody if they were its own: RE/original_bugs.md P18)
		const USD2WrestlerData* Man = People.IsValidIndex(List.GetIndex()) ? People[List.GetIndex()] : nullptr;
		const bool bIsMine = Man && Mine().LoadSynchronous() == Man;
		if (!Man || IsTaken(Man) || (bIsMine && SD2::HasOriginalFaults()))
		{
			if (SD2::HasOriginalFaults())
			{
				Mistaken = bIsMine ? TSoftObjectPtr<USD2WrestlerData>() : TSoftObjectPtr<USD2WrestlerData>(FSoftObjectPath(Man));
			}
			Ctx.Play(Sound::No);
			return;
		}
		Mistaken.Reset();
		Mine() = const_cast<USD2WrestlerData*>(Man);
		GoToTheMenu(Sound::Toggle);
	}
	else if (Edge & SD2Pad::Triangle)
	{
		Ctx.Play(Sound::Back);
		if (!List.HasButtons())
		{
			List.Take(true);
			DarkenMenu();
			return;
		}
		Mine() = Before;
		Ctx.bBoth = false;
		GoBack(Page::Pair);
	}
}

void FSD2PairPersonPage::Draw(FSD2MenuCanvas& C)
{
	const FIntPoint Pair = Look().Places.PairAboveAList;
	SD2TeamDraw::Pair(C, Look().Pair, Ctx.GetPair(), Ctx.Pair, FIntPoint(Pair.X, Slide.Of(Pair.Y)), true);
	const FSD2TeamChoiceLook& L = Look().People;
	List.Draw(C, Slide, [this, &C, &L](int32 i, FIntPoint At, int32 Light)
	{
		// 0x800b4bac: another pair's, or this one's
		const USD2WrestlerData* Man = People[i];
		const bool bIsTaken = IsTaken(Man);
		SD2TeamDraw::Text(C, L.Name, Man->DisplayName, At, SD2TeamDraw::Lit(bIsTaken ? L.SpecialColour : L.Name.Colour, Light));
		SD2TeamDraw::Picture(C, L.RowBall, At);
		if (!bIsTaken && Mine().LoadSynchronous() == Man)
		{
			SD2TeamDraw::Picture(C, L.Mark, At);
		}
	});
}

// ================================================================================================================ SELECT EDIT

FSD2PairChoicePage::FSD2PairChoicePage(FSD2TeamsContext& InCtx) : FSD2TeamMenuPage(InCtx, InCtx.Look->Headings.Choose, InCtx.Look->Menus.Taken)
{
	List.Begin(Look().PairsToChoose, Ctx.Edited.Pairs.Num(), Ctx.Pair);
	DarkenMenu();
}

void FSD2PairChoicePage::Input(uint16 Edge, int32 Way)
{
	if (Way != 0)
	{
		List.HasButtons() ? List.Go(Way, Ctx.Sounds) : Menu.Go(Way, Ctx.Sounds);
	}
	if ((Edge & (SD2Pad::Start | SD2Pad::Cross)) && List.HasButtons())
	{
		// (0x800c59a4: START goes on without a look at the pair, and changes the one before: RE/original_bugs.md P19)
		if (!(Edge & SD2Pad::Start) || !SD2::HasOriginalFaults())
		{
			Ctx.Pair = List.GetIndex();
			if (!Ctx.GetPair().IsThere())
			{
				Ctx.Play(Sound::No);
				return;
			}
		}
		List.Take(false);
		BrightenMenu();
		Ctx.Play(Edge & SD2Pad::Start ? Sound::Move : Sound::Toggle);
	}
	else if (Edge & SD2Pad::Start)
	{
		Ctx.Play(Sound::Move);
	}
	else if (Edge & SD2Pad::Cross)
	{
		Ctx.Play(Sound::Select);
		Ctx.bNew = Ctx.bBoth = false;
		GoOn(Page::Pair);
	}
	else if (Edge & SD2Pad::Triangle)
	{
		Ctx.Play(Sound::Back);
		if (List.HasButtons())
		{
			GoBack(Page::Managers);
			return;
		}
		List.Take(true);
		DarkenMenu();
	}
}

void FSD2PairChoicePage::Draw(FSD2MenuCanvas& C)
{
	const FSD2TeamChoiceLook& L = Look().PairsToChoose;
	List.Draw(C, Slide, [this, &C, &L](int32 i, FIntPoint At, int32 Light)
	{
		SD2TeamDraw::Pair(C, Look().PairInAList, Ctx.Edited.Pairs[i], i, At, false, Light);
		SD2TeamDraw::Picture(C, L.RowBall, At);
	});
}
