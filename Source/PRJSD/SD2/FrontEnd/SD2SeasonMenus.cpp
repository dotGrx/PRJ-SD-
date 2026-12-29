// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2SeasonMenus.h"
#include "SD2/Data/SD2SeasonScreensData.h"
#include "SD2/Match/SD2MatchSetup.h"
#include "SD2/Save/SD2SaveSubsystem.h"
#include "SD2/Season/SD2SeasonSubsystem.h"
#include "SD2/Wrestler/SD2Locomotion.h"

/** the show that comes, as the menus write it */
static FString WriteDate(const FSD2SeasonContext& Ctx)
{
	return Ctx.Season->State.bBegun ? Ctx.Look->Date.Write(Ctx.Season->State.Year, Ctx.Season->State.Month, Ctx.Season->GetWeek()) : FString();
}

/** a list of the season begins: columns that are still outside come in with their sound */
static void BeginList(FSD2SeasonContext& Ctx, FSD2ListMenu& List, const FString& SideHeader)
{
	if (Ctx.Bg->Slide != 0)
	{
		Ctx.Play(ESD2MenuSound::Drum);
	}
	List.Begin(Ctx, SideHeader, List.Items.IndexOfByPredicate([](const FSD2ListItem& Item) { return (Item.Flags & 4) == 0; }));
}

/** ...and every frame it waits takes a number */
static void TickList(FSD2SeasonContext& Ctx, FSD2ListMenu& List, FSD2MenuCanvas& C)
{
	if (List.Phase == FSD2ListMenu::EPhase::Main)
	{
		Ctx.Rand();
	}
	Ctx.Read();
	List.Tick(Ctx, C);
}

// ================================================================================================================ the first menu

FSD2SeasonFirstMenu::FSD2SeasonFirstMenu(FSD2SeasonContext& InCtx) : FSD2SeasonScreen(InCtx)
{
	const FSD2SeasonFirstMenuLook& Look = Ctx.Look->FirstMenu;
	const bool bBegun = Ctx.Season->State.bBegun;
	Ctx.Bg->Prompts = ESD2MenuPrompts::OnTheRightNoBack;
	for (const FSD2SeasonRow& Row : Look.Rows)
	{
		List.Items.Add({ Row.Opens == ESD2SeasonEntry::Continue && !bBegun ? 4 : Row.Opens == ESD2SeasonEntry::NewGame && bBegun ? 8 : 0, Row.Name });
	}
	List.TypeName = Look.Title;
	List.FallingName = Ctx.Look->Name;
	List.Note = WriteDate(Ctx);
	List.NoteLook = &Look.Date;
	List.bNoWayBack = true;
	BeginList(Ctx, List, FString());
}

bool FSD2SeasonFirstMenu::Tick(FSD2MenuCanvas& C)
{
	const FSD2SeasonFirstMenuLook& Look = Ctx.Look->FirstMenu;
	if (List.Phase != FSD2ListMenu::EPhase::Asks)
	{
		TickList(Ctx, List, C);
		if (List.Phase == FSD2ListMenu::EPhase::Asks && !Box.Open((*Ctx.Art)->MessageBox, Look.AskToStartAnew, Ctx.Sounds))
		{
			List.Leave(Look.AnsweredFrames);                              // (nothing to ask)
		}
		if (List.Phase == FSD2ListMenu::EPhase::Finished)
		{
			switch (Look.Rows[List.Cursor].Opens)
			{
			case ESD2SeasonEntry::Continue:
				Ctx.Season->bBeginsAnew = false;
				Next = ESD2SeasonScreen::Menu;
				if (Ctx.Season->IsShowOn())
				{
					// it was left in the middle of a show
					Ctx.Song = Ctx.GetShowsSong();
					Next = ESD2SeasonScreen::Card;
				}
				break;
			case ESD2SeasonEntry::NewGame:
				Ctx.Season->bBeginsAnew = true;
				Next = ESD2SeasonScreen::EnterPlayers;
				break;
			case ESD2SeasonEntry::Saves:
				Next = ESD2SeasonScreen::Saves;
				break;
			default:
				Next = ESD2SeasonScreen::MainMenu;
				break;
			}
		}
		return true;
	}
	Ctx.Read();
	Box.Tick(Ctx.Pad.Edge(), Ctx.Sounds);
	Ctx.World.Frame();
	Box.Draw(C);
	if (!Box.IsOpen())
	{
		if (Box.GetAnswer() == 0)
		{
			List.Leave(Look.AnsweredFrames);
		}
		else
		{
			List.Stay();
		}
	}
	return true;
}

FString FSD2SeasonFirstMenu::DebugState() const
{
	return TEXT("first menu: ") + List.DebugState() + (Box.IsOpen() ? TEXT(" | ") + Box.DebugState() : FString());
}

// ================================================================================================================ SAVE DATA

FSD2SeasonSaves::FSD2SeasonSaves(FSD2SeasonContext& InCtx) : FSD2SeasonScreen(InCtx)
{
	Ctx.World.Reset();
	Ctx.Bg->Header = Ctx.Look->Name;
	Ctx.Bg->Prompts = ESD2MenuPrompts::None;
	Page.Begin(*Ctx.Art, (*Ctx.Art)->Options.Saves, *Ctx.Season->GetGameInstance()->GetSubsystem<USD2SaveSubsystem>());
	Page.Pad = Ctx.Pad;
}

bool FSD2SeasonSaves::Tick(FSD2MenuCanvas& C)
{
	const bool bDrew = Page.Tick(Ctx.Held[0], *Ctx.Bg, C);
	Ctx.Sounds.Append(Page.Sounds);
	Ctx.Pad = Page.Pad;
	if (Page.Phase == FSD2RulesScreen::EPhase::Finished)
	{
		Next = ESD2SeasonScreen::FirstMenu;
	}
	return bDrew;
}

// ================================================================================================================ ENTER PLAYERS

FSD2SeasonPlayers::FSD2SeasonPlayers(FSD2SeasonContext& InCtx) : FSD2SeasonScreen(InCtx)
{
	Ctx.Bg->Prompts = ESD2MenuPrompts::OnTheRight;
	for (const FSD2SeasonPlayersRow& Row : Ctx.Look->EnterPlayers.Rows)
	{
		// everybody needs a pad; the first one is there, somebody has come here with it
		const int32 Needs = ((1 << Row.Players) - 1) & ~1;
		List.Items.Add({ (Ctx.Connected & Needs) == Needs ? 0 : 4, Row.Name });
	}
	List.TypeName = Ctx.Look->EnterPlayers.Title;
	BeginList(Ctx, List, Ctx.Look->Name);
}

bool FSD2SeasonPlayers::Tick(FSD2MenuCanvas& C)
{
	TickList(Ctx, List, C);
	if (List.Phase == FSD2ListMenu::EPhase::Finished)
	{
		if (List.Result == SD2Pad::Triangle)
		{
			// back to the menu it came from
			Next = Ctx.Season->bBeginsAnew ? ESD2SeasonScreen::FirstMenu : ESD2SeasonScreen::Menu;
			return true;
		}
		Ctx.NumPlayers = Ctx.Look->EnterPlayers.Rows[List.Cursor].Players;
		if (Ctx.NumPlayers == 0)
		{
			Ctx.Season->GetRules().Enter({}, {});
		}
		Next = Ctx.NumPlayers == 0 ? ESD2SeasonScreen::Menu : ESD2SeasonScreen::ChooseTheMen;
	}
	return true;
}

// ================================================================================================================ choosing the men

FSD2SeasonSelect::FSD2SeasonSelect(FSD2SeasonContext& InCtx) : FSD2SeasonScreen(InCtx)
{
	Ctx.StopSong();
}

void FSD2SeasonSelect::Begin()
{
	const FSD2SeasonSelectLook& Look = Ctx.Look->Select;
	const USD2SeasonSubsystem& Season = *Ctx.Season;
	Ctx.World.Reset();
	Ctx.Song = Look.Music;
	if (!Select.Load(*Ctx.Art, Look.Look))
	{
		return;
	}
	Select.FirstPicks.Reset();
	Select.FirstPicksWithoutSecond.Reset();
	for (const TSoftObjectPtr<USD2WrestlerData>& W : Look.FirstMen)
	{
		Select.FirstPicks.Add(FSD2SeasonRules::NumberOf(W));
	}
	TArray<FSD2CsPlace> Places;
	for (int32 i = 0; i < Ctx.NumPlayers; ++i)
	{
		FSD2CsPlace& P = Places.AddDefaulted_GetRef();
		P.Pad = i;
		P.CharId = Season.State.Players[i];
	}
	FSD2CsRules Rules;
	Rules.Step = ESD2SelectStep::Nothing;
	Rules.Start = Look.StartSpecials;
	Rules.Max = Look.MaxSpecials;
	Rules.Only = Season.GetRules().MenToChoose();
	Rules.bOnFromTheLastPick = true;
	Rules.bOnePersonOnce = true;
	Select.SetHeader(Ctx.Look->Name, FString(), nullptr);
	Select.WatchPads(Ctx.Held);
	Select.Begin(Places, Rules, Season.GetSetup().GetRankings());
	Ctx.Sounds.Append(Select.Sounds);
	// the background just goes on, without its globe and the name at its side
	Select.Bg = *Ctx.Bg;
	Select.Bg.bGlobe = false;
	Select.Bg.Header.Reset();
	Select.Bg.Prompts = ESD2MenuPrompts::Below;
}

void FSD2SeasonSelect::Leave()
{
	*Ctx.Bg = Select.Bg;
	Ctx.Bg->bGlobe = true;
	Ctx.Bg->Header = Ctx.Look->Name;
	Ctx.Song = Ctx.Look->Music;
	Next = ESD2SeasonScreen::EnterPlayers;
	if (Select.Result == FSD2CharSelect::EResult::Done)
	{
		TArray<int32> Men;
		for (int32 i = 0; i < Ctx.NumPlayers; ++i)
		{
			const FSD2CsEntry* Man = Select.EntryOf(Select.Panels[i]);
			Men.Add(Man ? Man->CharId : FSD2SeasonRules::Nobody);
		}
		const TArray<int32> Created = Ctx.Season->State.Created;
		Ctx.Season->GetRules().Enter(Men, Created);
		Next = ESD2SeasonScreen::Menu;
	}
}

bool FSD2SeasonSelect::Tick(FSD2MenuCanvas& C)
{
	if (!bBegun)
	{
		Begin();
		bBegun = true;
	}
	if (!Select.Look)
	{
		Next = ESD2SeasonScreen::EnterPlayers;                             // (there is nobody to choose)
		return false;
	}
	Select.Tick(Ctx.Held);
	Select.Draw(C);
	Ctx.Sounds.Append(Select.Sounds);
	if (Select.Phase == FSD2CharSelect::EPhase::Finished)
	{
		Leave();
	}
	return true;
}

// ================================================================================================================ the season's menu

FSD2SeasonMenu::FSD2SeasonMenu(FSD2SeasonContext& InCtx) : FSD2SeasonScreen(InCtx)
{
	const FSD2SeasonMenuLook& Look = Ctx.Look->Menu;
	Ctx.Bg->Header = Ctx.Look->Name;
	Ctx.Bg->Prompts = ESD2MenuPrompts::None;
	Ctx.Song = Ctx.Look->Music;
	Ctx.Season->BeginIfWanted();
	Date = WriteDate(Ctx);
	TArray<UTexture2D*> Words;
	for (const FSD2SeasonWord& Word : Look.Words)
	{
		Words.Add(Word.Label);
	}
	Menu.Build(Ctx.World, Look.Column.Balls, Words, Look.Column.Place, Look.Column.Step, Look.Column.Depth);
	Menu.Cursor = Words.IsValidIndex(Ctx.Season->MenuCursor) ? Ctx.Season->MenuCursor : 0;
	Menu.FlyIn(Ctx.World, Look.Column.FlyFrames, Ctx.Sounds);
}

void FSD2SeasonMenu::Input()
{
	Ctx.Rng->Rand();
	Ctx.Rand();
	Ctx.Read();
	if (Ctx.Pad.Edge() & SD2Pad::Triangle)
	{
		Ctx.Play(ESD2MenuSound::No);
	}
	if (Ctx.Pad.EdgeRepeat() & SD2Pad::Up)
	{
		Menu.Go(-1, Ctx.Sounds);
	}
	if (Ctx.Pad.EdgeRepeat() & SD2Pad::Down)
	{
		Menu.Go(1, Ctx.Sounds);
	}
	if (Ctx.Pad.Edge() & SD2Pad::Cross)
	{
		Ctx.Play(ESD2MenuSound::Select);
		Phase = EPhase::Closes;
	}
}

void FSD2SeasonMenu::Leave()
{
	const ESD2SeasonEntry Opens = Ctx.Look->Menu.Words[Menu.Cursor].Opens;
	// it is remembered where the ball was, but for the way back to the first menu
	Ctx.Season->MenuCursor = Opens == ESD2SeasonEntry::FirstMenu ? 0 : Menu.Cursor;
	Ctx.Season->GetRules().LeaveMenu();
	Ctx.World.Reset();
	switch (Opens)
	{
	case ESD2SeasonEntry::EnterPlayers: Next = ESD2SeasonScreen::EnterPlayers; break;
	case ESD2SeasonEntry::FirstMenu: Next = ESD2SeasonScreen::FirstMenu; break;
	case ESD2SeasonEntry::Show: Next = ESD2SeasonScreen::ShowPicture; break;
	case ESD2SeasonEntry::Status: Next = ESD2SeasonScreen::StatusList; break;
	case ESD2SeasonEntry::BeltRecords: Next = ESD2SeasonScreen::BeltRecords; break;
	case ESD2SeasonEntry::Rankings: Next = ESD2SeasonScreen::Rankings; break;
	default: Next = ESD2SeasonScreen::Menu; break;
	}
}

bool FSD2SeasonMenu::Tick(FSD2MenuCanvas& C)
{
	const FSD2SeasonMenuLook& Look = Ctx.Look->Menu;
	switch (Phase)
	{
	case EPhase::Opens:
		Ctx.Read();
		Menu.Pulse();
		Ctx.World.Frame();
		if (++PhaseFrame >= Look.Column.WaitFrames)
		{
			Ctx.Bg->Prompts = ESD2MenuPrompts::OnTheRightNoBack;
			Ctx.Bg->FadePromptsIn();
			Phase = EPhase::Waits;
		}
		break;
	case EPhase::Waits:
		// the buttons come first, then what they have done is drawn
		Input();
		C.Text(Look.Date, Date);
		Menu.Pulse();
		Ctx.World.Frame();
		if (Phase == EPhase::Closes)
		{
			PhaseFrame = 0;
			Ctx.Bg->FadePromptsOut();
			Menu.FlyOut(Look.Column.FlyFrames, Ctx.Sounds);
		}
		break;
	case EPhase::Closes:
		Menu.Pulse();
		Ctx.World.Frame();
		if (++PhaseFrame >= Look.Column.WaitFrames)
		{
			Ctx.Bg->FadePromptsIn();
			Leave();
		}
		break;
	}
	return true;
}

FString FSD2SeasonMenu::DebugState() const
{
	static const TCHAR* Names[] = { TEXT("Opens"), TEXT("Waits"), TEXT("Closes") };
	return FString::Printf(TEXT("season menu %s/%d cursor %d%s"), Names[int32(Phase)], PhaseFrame, Menu.Cursor, *Date);
}
