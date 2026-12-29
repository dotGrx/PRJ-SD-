// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2StablePages.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Data/SD2EntranceData.h"
#include "SD2/Data/SD2FontData.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2RosterData.h"
#include "SD2/Data/SD2TeamData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Match/SD2MatchSetup.h"
#include "SD2/Wrestler/SD2Locomotion.h"

using Entry = ESD2TeamEntry;
using Page = ESD2TeamPage;
using Sound = ESD2MenuSound;

/** a name above a list, and what is chosen of it */
static void DrawNameAbove(const FSD2TeamsContext& Ctx, FSD2MenuCanvas& C, const FSD2TeamSlide& Slide)
{
	const FSD2Stable& S = Ctx.Edited.Stables[Ctx.Stable];
	SD2TeamDraw::StableName(C, Ctx.Look->StableName, S.FirstLine, S.SecondLine, Ctx.Look->StableName.Name.Colour, Ctx.Look->Places.StableName, &Slide);
}

/** a stable but this one with that name (0x800b9770, 0x800b9560) */
static bool IsNameUsed(const FSD2Teams& Teams, const FSD2Stable& Stable, int32 But)
{
	for (int32 i = 0; i < Teams.Stables.Num(); ++i)
	{
		if (i != But && Teams.Stables[i].IsThere() && Teams.Stables[i].GetName() == Stable.GetName())
		{
			return true;
		}
	}
	return false;
}

// ================================================================================================================ STABLES

FSD2StablesPage::FSD2StablesPage(FSD2TeamsContext& InCtx) : FSD2TeamMenuPage(InCtx, InCtx.Look->Headings.Stables, InCtx.Look->Menus.Stables)
{
	Ctx.bAtTheEntrance = false;
	List.Begin(Look().StableList, Ctx.Edited.Stables.Num(), Ctx.Stable);
	List.Take(false);
}

void FSD2StablesPage::MarkWords()
{
	const bool bFull = Ctx.Edited.FreeStable() == INDEX_NONE;
	MarkNowhere(Entry::New, bFull);
	MarkNowhere(Entry::ReadyMade, bFull);
}

void FSD2StablesPage::Input(uint16 Edge, int32 Way)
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
			Ctx.Stable = List.GetIndex();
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
			// 0x800ba0ec: what isn't chosen is the first there is of it
			Ctx.Stable = Ctx.Edited.FreeStable();
			Ctx.bNew = true;
			GoOn(Page::Stable, [this]()
			{
				const USD2TeamLibrary* Library = USD2GameData::GetTeams();
				FSD2Stable& S = Ctx.GetStable() = FSD2Stable();
				S.Movie = Library->Movies.Num() > 0 ? Library->Movies[0].Movie : nullptr;
				S.Entrance = Library->Moves.Num() > 0 ? Library->Moves[0].Entrance : nullptr;
			});
			break;
		case Entry::ReadyMade: GoOn(Page::ReadyMade); break;
		case Entry::Edit: GoOn(Page::ChooseStable); break;
		default: GoOn(Page::MainMenu); break;
		}
	}
	else if (Edge & SD2Pad::Triangle)
	{
		Ctx.Play(Sound::Back);
		GoBack(Page::MainMenu);
	}
}

void FSD2StablesPage::Draw(FSD2MenuCanvas& C)
{
	List.Draw(C, Slide, [this, &C](int32 i, FIntPoint At) { SD2TeamDraw::Stable(C, Look().Stable, Ctx.Edited.Stables[i], i, At, false); });
}

// ================================================================================================================ SELECT EDIT, SUPERSTARS

FSD2StableChoicePage::FSD2StableChoicePage(FSD2TeamsContext& InCtx, bool bInReadyMade)
	: FSD2TeamMenuPage(InCtx, bInReadyMade ? InCtx.Look->Headings.ReadyMade : InCtx.Look->Headings.Choose, InCtx.Look->Menus.Taken), bReadyMade(bInReadyMade)
{
	List.Begin(Look().StableList, bReadyMade ? USD2GameData::GetTeams()->Teams.Num() : Ctx.Edited.Stables.Num(), bReadyMade ? 0 : Ctx.Stable);
	DarkenMenu();
}

const USD2TeamData* FSD2StableChoicePage::GetReadyMade(int32 Index) const
{
	const USD2TeamLibrary* Library = USD2GameData::GetTeams();
	return Library->Teams.IsValidIndex(Index) ? Library->Teams[Index] : nullptr;
}

bool FSD2StableChoicePage::CanBeTaken(int32 Index) const
{
	return bReadyMade ? Ctx.GetSaved().Knows(GetReadyMade(Index)) : Ctx.Edited.Stables[Index].IsThere();
}

void FSD2StableChoicePage::Take()
{
	if (!bReadyMade)
	{
		Ctx.Play(Sound::Select);
		Ctx.bNew = false;
		GoOn(Page::Stable);
		return;
	}
	// 0x800bf8fc: it isn't there already, neither with its men nor with its name
	const FSD2Stable& Wanted = GetReadyMade(List.GetIndex())->Stable;
	const bool bExists = Ctx.GetSaved().Stables.ContainsByPredicate([&Wanted](const FSD2Stable& S) { return S.Members.Num() == Wanted.Members.Num() && S.HasAllOf(Wanted); });
	if (bExists || IsNameUsed(Ctx.GetSaved(), Wanted, INDEX_NONE))
	{
		Say(bExists ? Look().Messages.Exists : Look().Messages.ItsNameIsUsed, [this](bool)
		{
			List.Take(true);
			DarkenMenu();
		});
		return;
	}
	Ctx.Stable = Ctx.Edited.FreeStable();
	Ctx.GetStable() = Wanted;
	Ctx.Keep();
	Ctx.Play(Sound::Select);
	GoOn(Page::Stables);
}

void FSD2StableChoicePage::Input(uint16 Edge, int32 Way)
{
	if (Way != 0)
	{
		List.HasButtons() ? List.Go(Way, Ctx.Sounds) : Menu.Go(Way, Ctx.Sounds);
	}
	if (Edge & SD2Pad::Start)
	{
		// (0x800bd5e0 doesn't look whether there is a stable at all, and goes on with the one before: RE/original_bugs.md P19)
		if (!SD2::HasOriginalFaults())
		{
			if (!CanBeTaken(List.GetIndex()))
			{
				Ctx.Play(Sound::No);
				return;
			}
			Ctx.Stable = bReadyMade ? Ctx.Stable : List.GetIndex();
		}
		List.Take(false);
		BrightenMenu();
		Ctx.Play(Sound::Move);
	}
	else if (Edge & SD2Pad::Cross)
	{
		if (!List.HasButtons())
		{
			Take();
			return;
		}
		Ctx.Stable = bReadyMade ? Ctx.Stable : List.GetIndex();
		if (CanBeTaken(List.GetIndex()))
		{
			List.Take(false);
			BrightenMenu();
			Ctx.Play(Sound::Toggle);
		}
		else
		{
			Ctx.Play(Sound::No);
		}
	}
	else if (Edge & SD2Pad::Triangle)
	{
		Ctx.Play(Sound::Back);
		if (List.HasButtons())
		{
			GoBack(Page::Stables);
			return;
		}
		List.Take(true);
		DarkenMenu();
	}
}

void FSD2StableChoicePage::Draw(FSD2MenuCanvas& C)
{
	List.Draw(C, Slide, [this, &C](int32 i, FIntPoint At)
	{
		const USD2TeamData* Team = bReadyMade ? GetReadyMade(i) : nullptr;
		SD2TeamDraw::Stable(C, Look().Stable, Team ? Team->Stable : Ctx.Edited.Stables[i], i, At, false, !Team || CanBeTaken(i));
	});
}

// ================================================================================================================ NEW, EDIT

FSD2StablePage::FSD2StablePage(FSD2TeamsContext& InCtx)
	: FSD2TeamMenuPage(InCtx, InCtx.bNew ? InCtx.Look->Headings.New : InCtx.Look->Headings.Edit,
		InCtx.bAtTheEntrance ? InCtx.Look->Menus.Entrance : InCtx.bNew ? InCtx.Look->Menus.NewStable : InCtx.Look->Menus.OldStable)
{
}

void FSD2StablePage::MarkWords()
{
	// a new one can't be kept without members, an old one has nobody to leave it
	const bool bIsEmpty = !Ctx.GetStable().IsThere();
	if (!Ctx.bAtTheEntrance)
	{
		MarkNowhere(Ctx.bNew ? Entry::Decision : Entry::BreakUp, bIsEmpty);
	}
}

void FSD2StablePage::Input(uint16 Edge, int32 Way)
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
	if (Edge & SD2Pad::Cross)
	{
		Choose();
	}
	else if (Edge & SD2Pad::Triangle)
	{
		Ctx.Play(Sound::Back);
		if (Ctx.bAtTheEntrance)
		{
			Ctx.bAtTheEntrance = false;
			ChangeWords(MainWords());
			return;
		}
		GoBack(Page::Stables, [this]() { Ctx.Forget(); });
	}
}

void FSD2StablePage::Choose()
{
	if (GetEntry() == Entry::Decision && !Ctx.bAtTheEntrance)
	{
		Decide();
		return;
	}
	Ctx.Play(Sound::Select);
	switch (GetEntry())
	{
	case Entry::Name: GoOn(Page::Name); break;
	case Entry::Members: GoOn(Page::Members); break;
	case Entry::BreakUp: GoOn(Page::BreakUp); break;
	case Entry::Movies: GoOn(Page::Movies); break;
	case Entry::Moves: GoOn(Page::Moves); break;
	default:
		// ENTRANCE, and the DECISION behind it
		Ctx.bAtTheEntrance = GetEntry() == Entry::Entrance;
		ChangeWords(Ctx.bAtTheEntrance ? Look().Menus.Entrance : MainWords());
		break;
	}
}

void FSD2StablePage::Decide()
{
	const FSD2TeamMessages& Messages = Look().Messages;
	const FSD2Stable& Mine = Ctx.GetStable();
	if (Mine.Members.Num() < FSD2Stable::FewestMembers)
	{
		if (Ctx.bNew)
		{
			Say(Messages.TooFewMembers);
			return;
		}
		Say(Messages.AskToDelete, [this](bool bYes)
		{
			if (bYes)
			{
				// 0x800b9168. (It is still seen while it goes)
				GoOn(Page::Stables, [this]()
				{
					Ctx.GetStable() = FSD2Stable();
					Ctx.Keep();
				});
			}
		});
		return;
	}
	for (int32 i = 0; i < Ctx.GetSaved().Stables.Num(); ++i)
	{
		// 0x800b95f8: all of them are together in another one
		if (i != Ctx.Stable && Ctx.GetSaved().Stables[i].HasAllOf(Mine))
		{
			Say(Messages.InAnotherStable);
			return;
		}
	}
	if (IsNameUsed(Ctx.GetSaved(), Mine, Ctx.Stable))
	{
		Say(Messages.NameIsUsed);
		return;
	}
	Ctx.Play(Sound::Select);
	Ctx.Keep();
	GoOn(Page::Stables);
}

void FSD2StablePage::Draw(FSD2MenuCanvas& C)
{
	// (it is one thing here: all of it goes with its place)
	const FIntPoint At = Look().Places.Stable;
	SD2TeamDraw::Stable(C, Look().Stable, Ctx.GetStable(), Ctx.Stable, FIntPoint(At.X, Slide.Of(At.Y)), true);
}

// ================================================================================================================ ENTER A NAME

FSD2StableNamePage::FSD2StableNamePage(FSD2TeamsContext& InCtx) : FSD2TeamPage(InCtx)
{
	Ctx.World.Reset();
	Ctx.World.Objects.Add(Ctx.SideName);
	Ctx.Bg->Prompts = ESD2MenuPrompts::None;
	// (0x800c87a0 also takes the blanks behind the name of a ready-made one, and has no room for another letter then: RE/original_bugs.md P21)
	const FSD2Stable& S = Ctx.GetStable();
	NameEntry.Begin(Ctx.Look->NameEntry, SD2::HasOriginalFaults() ? S.FirstLine + S.SecondLine : S.GetName(), 2 * FSD2Stable::LettersInLine, Ctx.Sounds);
}

void FSD2StableNamePage::Tick(FSD2MenuCanvas& C)
{
	Ctx.Read();
	const bool bWasOver = NameEntry.IsOver();
	NameEntry.Tick(Ctx.Pad, C, Ctx.Sounds);
	Ctx.World.Frame();
	if (bWasOver)
	{
		// (a frame with nothing on it lies between it and the stable)
		if (NameEntry.IsTaken())
		{
			Ctx.GetStable().SetName(NameEntry.GetName());
		}
		Next = Page::Stable;
	}
}

// ================================================================================================================ SELECT MEMBERS

FSD2StableMembersPage::FSD2StableMembersPage(FSD2TeamsContext& InCtx) : FSD2TeamMenuPage(InCtx, InCtx.Look->Headings.Members, InCtx.Look->Menus.Members)
{
	People = Ctx.GetPeople();
	for (const TSoftObjectPtr<USD2WrestlerData>& Man : Ctx.GetStable().Members)
	{
		Members.Add(Man.LoadSynchronous());
	}
	Members.SetNum(FSD2Stable::MostMembers);
	List.Begin(Look().People, People.Num(), 0);
	List.Take(false);
}

void FSD2StableMembersPage::MarkWords()
{
	int32 PlaceOf = 0;
	for (int32 i = 0; i < Words->Num(); ++i)
	{
		if ((*Words)[i].Opens == Entry::Place)
		{
			Menu.Mark(i, Members[PlaceOf++] ? FSD2BallMenu::EMark::None : FSD2BallMenu::EMark::Empty, Look().Page.EmptyColour);
		}
	}
}

void FSD2StableMembersPage::Input(uint16 Edge, int32 Way)
{
	if (Way != 0)
	{
		List.HasButtons() ? List.Go(Way, Ctx.Sounds) : Menu.Go(Way, Ctx.Sounds);
	}
	auto BackToTheMenu = [this]()
	{
		List.Take(false);
		BrightenMenu();
	};
	if (Edge & SD2Pad::Start)
	{
		BackToTheMenu();
		PutCursor(Entry::Decision);
		Ctx.Play(Sound::Move);
	}
	else if (Edge & SD2Pad::Cross)
	{
		if (List.HasButtons())
		{
			const USD2WrestlerData* Man = People[List.GetIndex()];
			if (Members.Contains(Man))
			{
				Ctx.Play(Sound::No);
				return;
			}
			Members[Menu.Cursor] = Man;
			BackToTheMenu();
			MarkWords();
			Ctx.Play(Sound::Toggle);
			return;
		}
		switch (GetEntry())
		{
		case Entry::Place:
			List.Take(true);
			DarkenMenu();
			Ctx.Play(Sound::Toggle);
			break;
		case Entry::Decision:
			Ctx.Play(Sound::Select);
			GoOn(Page::Stable, [this]()
			{
				// 0x800b9250: nobody's place is left out
				TArray<TSoftObjectPtr<USD2WrestlerData>>& Got = Ctx.GetStable().Members;
				Got.Reset();
				for (const USD2WrestlerData* Man : Members)
				{
					if (Man)
					{
						Got.Add(const_cast<USD2WrestlerData*>(Man));
					}
				}
			});
			break;
		default:
			Ctx.Play(Sound::Back);
			GoOn(Page::Stable);
			break;
		}
	}
	else if (Edge & SD2Pad::Triangle)
	{
		Ctx.Play(Sound::Back);
		if (List.HasButtons())
		{
			BackToTheMenu();
			return;
		}
		GoBack(Page::Stable);
	}
}

void FSD2StableMembersPage::Draw(FSD2MenuCanvas& C)
{
	DrawNameAbove(Ctx, C, Slide);
	const FSD2TeamChoiceLook& L = Look().People;
	List.Draw(C, Slide, [this, &C, &L](int32 i, FIntPoint At, int32 Light)
	{
		SD2TeamDraw::Text(C, L.Name, People[i]->DisplayName, At, SD2TeamDraw::Lit(L.Name.Colour, Light));
		SD2TeamDraw::Picture(C, L.RowBall, At);
		if (Members.Contains(People[i]))
		{
			SD2TeamDraw::Picture(C, L.Mark, At);
		}
	});
}

// ================================================================================================================ MOVIES, MOVES

FSD2StableEntrancePage::FSD2StableEntrancePage(FSD2TeamsContext& InCtx, bool bInMovies)
	: FSD2TeamMenuPage(InCtx, bInMovies ? InCtx.Look->Headings.Movies : InCtx.Look->Headings.Moves, InCtx.Look->Menus.Taken), bMovies(bInMovies)
{
	const USD2RosterData* Roster = USD2GameData::GetRoster();
	auto Add = [this, Roster](int32 Index, const FString& Name, const TArray<TSoftObjectPtr<USD2WrestlerData>>& Needs)
	{
		const bool bWaits = Needs.ContainsByPredicate([Roster](const TSoftObjectPtr<USD2WrestlerData>& W) { return !Roster->CanBePicked(W.LoadSynchronous()); });
		Items.Add({ Index, Name, Needs.Num() > 0, !bWaits });
	};
	const USD2TeamLibrary* Library = USD2GameData::GetTeams();
	for (int32 i = 0; bMovies && i < Library->Movies.Num(); ++i)
	{
		Add(i, Library->Movies[i].Name, Library->Movies[i].Needs);
	}
	for (int32 i = 0; !bMovies && i < Library->Moves.Num(); ++i)
	{
		Add(i, Library->Moves[i].Name, Library->Moves[i].Needs);
	}
	List.Begin(Look().EntranceParts, Items.Num(), 0);
	DarkenMenu();
}

void FSD2StableEntrancePage::Input(uint16 Edge, int32 Way)
{
	if (Way != 0)
	{
		List.HasButtons() ? List.Go(Way, Ctx.Sounds) : Menu.Go(Way, Ctx.Sounds);
	}
	const bool bIsThere = Items.IsValidIndex(List.GetIndex()) && Items[List.GetIndex()].bIsThere;
	if (Edge & SD2Pad::Start)
	{
		List.Take(false);
		BrightenMenu();
		Ctx.Play(Sound::Move);
	}
	else if ((Edge & SD2Pad::Cross) && !bIsThere)
	{
		Ctx.Play(Sound::No);
	}
	else if (Edge & SD2Pad::Cross)
	{
		if (List.HasButtons())
		{
			List.Take(false);
			BrightenMenu();
			Ctx.Play(Sound::Toggle);
			return;
		}
		const USD2TeamLibrary* Library = USD2GameData::GetTeams();
		const int32 Index = Items[List.GetIndex()].Index;
		if (bMovies)
		{
			Ctx.GetStable().Movie = Library->Movies[Index].Movie;
		}
		else
		{
			Ctx.GetStable().Entrance = Library->Moves[Index].Entrance;
		}
		Ctx.Play(Sound::Select);
		GoOn(Page::Stable);
	}
	else if (Edge & SD2Pad::Triangle)
	{
		Ctx.Play(Sound::Back);
		if (List.HasButtons())
		{
			GoBack(Page::Stable);
			return;
		}
		List.Take(true);
		DarkenMenu();
	}
}

void FSD2StableEntrancePage::Draw(FSD2MenuCanvas& C)
{
	DrawNameAbove(Ctx, C, Slide);
	const FSD2TeamChoiceLook& L = Look().EntranceParts;
	List.Draw(C, Slide, [this, &C, &L](int32 i, FIntPoint At, int32 Light)
	{
		const FItem& Item = Items[i];
		SD2TeamDraw::Text(C, L.Name, Item.bIsThere ? Item.Name : Look().LockedName, At, SD2TeamDraw::Lit(Item.bSpecial ? L.SpecialColour : L.Name.Colour, Light));
		SD2TeamDraw::Picture(C, L.RowBall, At);
	});
}

// ================================================================================================================ BREAK UP

FSD2StableBreakUpPage::FSD2StableBreakUpPage(FSD2TeamsContext& InCtx) : FSD2TeamMenuPage(InCtx, InCtx.Look->Headings.BreakUp, InCtx.Look->Menus.BreakUp, false)
{
	List.Begin(Look().LeavingMembers, Ctx.GetStable().Members.Num(), 0);
	List.Take(false);
}

void FSD2StableBreakUpPage::Input(uint16 Edge, int32 Way)
{
	if (Way != 0)
	{
		Step == EStep::Who ? List.GoRound(Way) : Menu.Go(Way, Ctx.Sounds);
	}
	auto MakeSure = [this](Sound Heard)
	{
		Step = EStep::Sure;
		List.Take(false);
		ReplaceWords(Look().Menus.Taken);
		BrightenMenu();
		Ctx.Play(Heard);
	};
	if ((Edge & SD2Pad::Start) && Step != EStep::How)
	{
		MakeSure(Sound::Move);
	}
	else if (Edge & SD2Pad::Cross)
	{
		if (Step == EStep::Who)
		{
			MakeSure(Sound::Toggle);
		}
		else if (Step == EStep::Sure)
		{
			Ctx.Play(Sound::Select);
			GoOn(Page::Stable, [this]() { Ctx.GetStable().Members.RemoveAt(List.GetIndex()); });
		}
		else if (GetEntry() == Entry::One)
		{
			Step = EStep::Who;
			List.Take(true);
			DarkenMenu();
			Ctx.Play(Sound::Toggle);
		}
		else
		{
			Ctx.Play(Sound::Toggle);
			const bool bAll = GetEntry() == Entry::Everybody;
			GoOn(Page::Stable, [this, bAll]()
			{
				if (bAll)
				{
					Ctx.GetStable().Members.Reset();
				}
			});
		}
	}
	else if (Edge & SD2Pad::Triangle)
	{
		Ctx.Play(Sound::Back);
		GoBack(Page::Stable);
	}
}

void FSD2StableBreakUpPage::Draw(FSD2MenuCanvas& C)
{
	DrawNameAbove(Ctx, C, Slide);
	const FSD2TeamChoiceLook& L = Look().LeavingMembers;
	List.Draw(C, Slide, [this, &C, &L](int32 i, FIntPoint At, int32 Light)
	{
		const USD2WrestlerData* Man = Ctx.GetStable().Members[i].LoadSynchronous();
		SD2TeamDraw::Text(C, L.Name, Man ? Man->DisplayName : FString(), At, SD2TeamDraw::Lit(L.Name.Colour, Light));
	});
}
