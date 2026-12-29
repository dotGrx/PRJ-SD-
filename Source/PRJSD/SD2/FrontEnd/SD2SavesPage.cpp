// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2SavesPage.h"
#include "SD2/Data/SD2RosterData.h"
#include "SD2/Data/SD2SeasonScreensData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Save/SD2SaveGames.h"
#include "SD2/Save/SD2SaveSubsystem.h"

void FSD2SavesPage::Begin(const FSD2MenuArt& InArt, const FSD2SavesLook& InLook, USD2SaveSubsystem& InSaves)
{
	Saves = &InLook;
	Games = &InSaves;
	State = EState::None;
	Box = FSD2MenuBox();
	Revision = INDEX_NONE;
	Mine = InLook.Look.Pages[0];
	Mine.Rows.Reset();
	for (const FSD2RulesRow& Row : InLook.Look.Pages[0].Rows)
	{
		for (int32 i = 1; i < (Row.Rule == ESD2RulesRow::SaveSlot ? Games->NumSlots() : 2); ++i)
		{
			FSD2RulesRow& New = Mine.Rows.Add_GetRef(Row);
			New.Name = FString::Format(*Row.Name, FStringFormatNamedArguments{ { TEXT("Number"), i } });
		}
	}
	for (int32 i = 0; i < Mine.Rows.Num(); ++i)
	{
		// (so that it is always on the page)
		Mine.Rows[i].Popup = i < Mine.Rows.Num() / 2 ? ESD2PopupSide::Below : ESD2PopupSide::Above;
	}
	Start(InArt, InLook.Look, Mine);
	Refresh();
	while (Cursor < Rows.Num() - 1 && IsFixed(Cursor))
	{
		++Cursor;
	}
	Show();
}

int32 FSD2SavesPage::SlotOf(int32 Row) const
{
	if (!Mine.Rows.IsValidIndex(Row))
	{
		return INDEX_NONE;
	}
	const ESD2RulesRow Rule = Mine.Rows[Row].Rule;
	return Rule == ESD2RulesRow::Autosave ? USD2SaveSubsystem::AutosaveSlot : Rule != ESD2RulesRow::SaveSlot ? INDEX_NONE
		: 1 + Row - Mine.Rows.IndexOfByPredicate([](const FSD2RulesRow& Each) { return Each.Rule == ESD2RulesRow::SaveSlot; });
}

TArray<FSD2SavesPage::EAction> FSD2SavesPage::ActionsOf(int32 Of) const
{
	if (Of == INDEX_NONE || Of == USD2SaveSubsystem::AutosaveSlot)
	{
		return {};
	}
	TArray<EAction> There = { EAction::Save };
	const FSD2SaveSlot& Is = Games->GetSlot(Of);
	if (Is.Game)
	{
		There.Add(EAction::Load);
	}
	if (!Is.IsEmpty())
	{
		There.Add(EAction::Delete);
	}
	return There;
}

void FSD2SavesPage::NameValues(FRow& Row)
{
	Row.Names.Reset();
	for (const EAction Each : ActionsOf(SlotOf(int32(&Row - Rows.GetData()))))
	{
		Row.Names.Add(Each == EAction::Save ? Saves->Save : Each == EAction::Load ? Saves->Load : Saves->Delete);
	}
}

void FSD2SavesPage::Refresh()
{
	if (Revision == Games->GetRevision())
	{
		return;
	}
	Revision = Games->GetRevision();
	const USD2SeasonScreensData* Season = (*Art)->Season.LoadSynchronous();
	Said.Reset();
	for (int32 i = 0; i < Rows.Num(); ++i)
	{
		FString& Says = Said.AddDefaulted_GetRef();
		if (const int32 Of = SlotOf(i); Of != INDEX_NONE)
		{
			const FSD2SaveSlot& Is = Games->GetSlot(Of);
			const FSD2SaveSummary* About = Is.Game ? &Is.Game->Summary : nullptr;
			Says = Is.bDamaged ? Saves->Damaged : !About ? Saves->Empty : !About->bSeason || !Season ? Saves->NoSeason
				: Season->Date.Write(About->Year, About->Month, About->Week).TrimStartAndEnd().ToUpper();       // (the values' font has no others)
		}
		NameValues(Rows[i]);
	}
}

bool FSD2SavesPage::Tick(uint16 Held, FSD2MenuBackground& Bg, FSD2MenuCanvas& C)
{
	Refresh();
	if (State == EState::None)
	{
		FSD2RulesScreen::Tick(Held, Bg, C);
		DrawDetails(C);
		return true;
	}
	Sounds.Reset();
	Pad.Read(Held);
	Frame(Bg, C);
	DrawDetails(C);
	if (State == EState::Works)
	{
		if (Worked->IsSet())
		{
			Say();
		}
		return true;
	}
	Box.Tick(Pad.Edge(), Sounds);
	Box.Draw(C);
	if (!Box.IsOpen())
	{
		if (State == EState::Asks && Box.GetAnswer() == 0)
		{
			Do();
		}
		else
		{
			State = EState::None;
		}
	}
	return true;
}

void FSD2SavesPage::Changed(const FRow& Row)
{
	const int32 Which = Row.Value;
	Slot = SlotOf(Cursor);
	Rows[Cursor].Value = 0;                                                // (the next pop-up begins with the first one again)
	const TArray<EAction> There = ActionsOf(Slot);
	if (!There.IsValidIndex(Which))
	{
		return;
	}
	Action = There[Which];
	const FSD2MenuMessage& Asks = Action == EAction::Load ? Saves->AskToLoad : Action == EAction::Delete ? Saves->AskToDelete : Saves->AskToOverwrite;
	if ((Action == EAction::Save && Games->GetSlot(Slot).IsEmpty()) || !Box.Open(Saves->Window, Asks, Sounds))
	{
		Do();
		return;
	}
	State = EState::Asks;
}

void FSD2SavesPage::Do()
{
	State = EState::Works;
	Worked = MakeShared<TOptional<bool>>();
	switch (Action)
	{
	case EAction::Save: Games->Save(Slot, [Out = Worked](bool bWorked) { *Out = bWorked; }); break;
	case EAction::Load: *Worked = Games->Load(Slot); break;
	default: *Worked = Games->Delete(Slot); break;
	}
}

void FSD2SavesPage::Say()
{
	// (that a game is gone can be seen)
	const FSD2MenuMessage* What = !Worked->GetValue() ? &Saves->Failed : Action == EAction::Save ? &Saves->Saved : Action == EAction::Load ? &Saves->Loaded : nullptr;
	State = What && Box.Open(Saves->Window, *What, Sounds) ? EState::Says : EState::None;
}

void FSD2SavesPage::DrawDetails(FSD2MenuCanvas& C) const
{
	const int32 Of = Phase == EPhase::Main ? SlotOf(Cursor) : INDEX_NONE;
	const USD2GameSave* Game = Of != INDEX_NONE ? Games->GetSlot(Of).Game.Get() : nullptr;
	if (!Game)
	{
		return;
	}
	const FDateTime& T = Game->Summary.Time;
	auto Two = [](int32 Number) { return FString::Printf(TEXT("%02d"), Number); };
	C.Text(Saves->TimeText, FString::Format(*Saves->Time, FStringFormatNamedArguments{ { TEXT("Year"), T.GetYear() }, { TEXT("Month"), Two(T.GetMonth()) },
		{ TEXT("Day"), Two(T.GetDay()) }, { TEXT("Hour"), Two(T.GetHour()) }, { TEXT("Minute"), Two(T.GetMinute()) } }));
	if (Game->Summary.bSeason)
	{
		const USD2RosterData* Roster = USD2GameData::GetRoster();
		const FString Men = FString::JoinBy(Game->Summary.Players, *Saves->Between, [Roster](int32 Man)
		{
			const USD2WrestlerData* W = Roster ? Roster->FindByNumber(Man) : nullptr;
			return W ? W->DisplayName : FString();
		});
		C.Text(Saves->PlayersText, Men.IsEmpty() ? Saves->Nobody : Men);
	}
}

FString FSD2SavesPage::DebugState() const
{
	static const TCHAR* Names[] = { TEXT("-"), TEXT("asks"), TEXT("works"), TEXT("says") };
	return FSD2RulesScreen::DebugState() + FString::Printf(TEXT(" slot=%d says=[%s] state=%s"), SlotOf(Cursor), *FString::Join(Said, TEXT("|")), Names[int32(State)])
		+ (Box.IsOpen() ? TEXT(" ") + Box.DebugState() : FString());
}
