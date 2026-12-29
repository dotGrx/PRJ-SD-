// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2TeamScreens.h"
#include "SD2/Data/SD2FontData.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2RosterData.h"
#include "SD2/Data/SD2TeamData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/FrontEnd/SD2ManagerPages.h"
#include "SD2/FrontEnd/SD2StablePages.h"
#include "SD2/Match/SD2MatchSetup.h"
#include "SD2/Save/SD2SaveSubsystem.h"
#include "SD2/Wrestler/SD2Locomotion.h"
#include "Engine/GameInstance.h"

using namespace SD2Menu;

const FSD2Teams& FSD2TeamsContext::GetSaved() const
{
	return Setup->GetTeams();
}

TArray<const USD2WrestlerData*> FSD2TeamsContext::GetPeople() const
{
	TArray<const USD2WrestlerData*> Out;
	const USD2RosterData* Roster = USD2GameData::GetRoster();
	for (const FSD2RosterEntry& E : Roster ? Roster->Wrestlers : TArray<FSD2RosterEntry>())
	{
		if (Roster->CanBePicked(E))
		{
			Out.Add(E.Wrestler);
		}
	}
	return Out;
}

bool FSD2TeamsContext::CanManage(const USD2WrestlerData* Man) const
{
	return !Setup->GetRankings().IsRanked(Man->Number);
}

bool FSD2TeamsContext::IsAManagerLeft() const
{
	return GetPeople().ContainsByPredicate([this](const USD2WrestlerData* W) { return CanManage(W) && !GetSaved().ManOf(W); });
}

bool FSD2TeamsContext::IsInAnotherPair(const USD2WrestlerData* Man, bool bAsManager) const
{
	const TArray<FSD2ManagerPair>& Pairs = GetSaved().Pairs;
	for (int32 i = 0; Man && i < Pairs.Num(); ++i)
	{
		if (i != Pair && (bAsManager ? Pairs[i].Manager : Pairs[i].Wrestler).LoadSynchronous() == Man)
		{
			return true;
		}
	}
	return false;
}

void FSD2TeamsContext::Keep()
{
	Setup->EditTeams() = Edited;
	Setup->GetGameInstance()->GetSubsystem<USD2SaveSubsystem>()->Autosave();
}

void FSD2TeamsContext::Forget()
{
	Edited = GetSaved();
}

// ================================================================================================================ a page with a menu

FSD2TeamMenuPage::FSD2TeamMenuPage(FSD2TeamsContext& InCtx, const FString& InHeading, const TArray<FSD2TeamWord>& InWords, bool bHeadingIsHeard) : FSD2TeamPage(InCtx)
{
	Ctx.World.Reset();
	Ctx.World.Objects.Add(Ctx.SideName);
	const FSD2TeamPageLook& L = Look().Page;
	BuildWords(InWords);
	Menu.FlyIn(Ctx.World, L.Column.FlyFrames, Ctx.Sounds);
	Heading = Ctx.World.Spawn<FSD2MenuText>();
	Heading->Font = L.Heading.Font;
	Heading->Text = InHeading;
	Heading->Y = L.Heading.Place.Y;
	Heading->Z = L.Heading.Depth;
	Heading->Colour = Word(L.Heading.Colour);
	Ctx.World.Tween(Heading, FSD2MenuTween::EWhat::X, -WidthOf(Heading->Font, Heading->Text), L.Heading.Place.X, L.MoveFrames);
	Slide.From = L.From;
	Slide.To = L.To;
	Slide.Frames = L.MoveFrames;
	Slide.Way = FSD2TeamSlide::EWay::Comes;
	if (bHeadingIsHeard)
	{
		Ctx.Play(ESD2MenuSound::Whoosh);
	}
}

void FSD2TeamMenuPage::BuildWords(const TArray<FSD2TeamWord>& InWords)
{
	const FSD2BallColumnLook& Column = Look().Page.Column;
	Words = &InWords;
	TArray<UTexture2D*> Labels;
	for (const FSD2TeamWord& Word : InWords)
	{
		Labels.Add(Word.Label);
	}
	Menu.Build(Ctx.World, Column.Balls, Labels, Column.Place, Column.Step, Column.Depth);
}

void FSD2TeamMenuPage::PutCursor(ESD2TeamEntry Entry)
{
	const int32 Item = Words->IndexOfByPredicate([Entry](const FSD2TeamWord& W) { return W.Opens == Entry; });
	Menu.Cursor = FMath::Max(0, Item);
	Menu.Layout();
}

void FSD2TeamMenuPage::MarkNowhere(ESD2TeamEntry Entry, bool bNowhere)
{
	const int32 Item = Words->IndexOfByPredicate([Entry](const FSD2TeamWord& W) { return W.Opens == Entry; });
	if (Item != INDEX_NONE)
	{
		Menu.Mark(Item, bNowhere ? FSD2BallMenu::EMark::Nowhere : FSD2BallMenu::EMark::None, Look().Page.NowhereColour);
	}
}

void FSD2TeamMenuPage::DarkenMenu()
{
	Menu.Darken(Look().Page.Column.DarkBallColour, Look().Page.Column.DarkWordColour);
}

void FSD2TeamMenuPage::ReplaceWords(const TArray<FSD2TeamWord>& InWords)
{
	Ctx.World.Objects.RemoveAll([this](const TSharedPtr<FSD2MenuObject>& O) { return O != Ctx.SideName && O != Heading; });
	BuildWords(InWords);
	MarkWords();
}

void FSD2TeamMenuPage::Leave(ESD2TeamPage To, bool bBack, TFunction<void()> Then)
{
	GoesTo = To;
	bGoesBack = bBack;
	Left = MoveTemp(Then);
}

void FSD2TeamMenuPage::ChangeWords(const TArray<FSD2TeamWord>& InWords)
{
	NewWords = &InWords;
	Menu.FlyOut(Look().Page.Column.FlyFrames, Ctx.Sounds);
	Go(EPhase::WordsLeave);
}

void FSD2TeamMenuPage::Say(const FSD2MenuMessage& Message, TFunction<void(bool)> Then)
{
	if (Box.Open(Look().Messages.Window, Message, Ctx.Sounds))
	{
		// (it is there in this frame already)
		Answered = MoveTemp(Then);
		Go(EPhase::Asks);
		Box.Tick(0, Ctx.Sounds);
	}
}

void FSD2TeamMenuPage::Tick(FSD2MenuCanvas& C)
{
	Ctx.Read();
	const FSD2TeamPageLook& L = Look().Page;
	if (Phase == EPhase::Comes && PhaseFrame == 0)
	{
		MarkWords();
	}
	else if (Phase == EPhase::Leaves && PhaseFrame == 0)
	{
		Menu.FlyOut(L.Column.FlyFrames, Ctx.Sounds);
		Ctx.World.Tween(Heading, FSD2MenuTween::EWhat::X, Heading->X, bGoesBack ? -L.HeadingOutside - WidthOf(Heading->Font, Heading->Text) : L.HeadingTo, L.MoveFrames);
		Slide.Way = FSD2TeamSlide::EWay::Leaves;
	}
	else if (Phase == EPhase::WordsLeave && PhaseFrame == L.OutFrames)
	{
		ReplaceWords(*NewWords);
		Menu.FlyIn(Ctx.World, L.Column.FlyFrames, Ctx.Sounds);
		Go(EPhase::WordsCome);
	}
	if (Phase == EPhase::Waits && Answered)
	{
		const TFunction<void(bool)> Then = MoveTemp(Answered);
		Answered = nullptr;
		Then(Box.GetAnswer() == 0);
	}
	else if (Phase == EPhase::Waits)
	{
		const uint16 Again = Ctx.Pad.EdgeRepeat();
		Input(Ctx.Pad.Edge(), (Again & SD2Pad::Down ? 1 : 0) - (Again & SD2Pad::Up ? 1 : 0));
	}
	else if (Phase == EPhase::Asks)
	{
		Box.Tick(Ctx.Pad.Edge(), Ctx.Sounds);
	}
	Slide.T = Phase == EPhase::Comes || Phase == EPhase::Leaves ? PhaseFrame : Slide.T;
	Menu.Pulse();
	Update();
	Ctx.World.Frame();
	Draw(C);
	if (Phase == EPhase::Asks)
	{
		Box.Draw(C, false);
	}
	++PhaseFrame;
	OnFrameDrawn();
}

void FSD2TeamMenuPage::OnFrameDrawn()
{
	const FSD2TeamPageLook& L = Look().Page;
	switch (Phase)
	{
	case EPhase::Comes:
		if (PhaseFrame >= L.InFrames)
		{
			Slide.Way = FSD2TeamSlide::EWay::Stands;
			Go(EPhase::Waits);
		}
		break;
	case EPhase::WordsCome:
		// (0x800ba3b0: the frame in which the old words began to leave is still to be drawn)
		if (PhaseFrame > L.InFrames)
		{
			Go(EPhase::Waits);
		}
		break;
	case EPhase::Asks:
		if (!Box.IsOpen())
		{
			Go(EPhase::Waits);
		}
		break;
	case EPhase::Leaves:
		if (PhaseFrame >= L.OutFrames)
		{
			if (Left)
			{
				Left();
			}
			Next = GoesTo;
		}
		break;
	default:
		break;
	}
	if (Phase == EPhase::Waits && GoesTo != ESD2TeamPage::None)
	{
		Go(EPhase::Leaves);
	}
}

FString FSD2TeamMenuPage::DebugState() const
{
	static const TCHAR* Names[] = { TEXT("Comes"), TEXT("Waits"), TEXT("WordsLeave"), TEXT("WordsCome"), TEXT("Asks"), TEXT("Leaves") };
	return FString::Printf(TEXT("'%s' %s/%d cursor %d (%s)"), *Heading->Text, Names[int32(Phase)], PhaseFrame, Menu.Cursor, *StaticEnum<ESD2TeamEntry>()->GetNameStringByValue(int64(GetEntry())))
		+ (Phase == EPhase::Asks ? TEXT(" | ") + Box.DebugState() : FString());
}

// ================================================================================================================ the way through the pages

void FSD2TeamsFlow::Begin(const FSD2MenuArt& Art, const USD2TeamScreensData& Look, USD2MatchSetupSubsystem& Setup, FSD2Rng& Rng, bool bManagers)
{
	Reset(Art, Rng);
	Ctx.Look = &Look;
	Ctx.Setup = &Setup;
	Ctx.Forget();
	Ctx.Stable = Ctx.Pair = 0;
	Ctx.bNew = Ctx.bAtTheEntrance = Ctx.bBoth = false;
	Ctx.SideName.Reset();
	Ctx.Song = Look.Music;
	Ctx.FadeFrames = Look.FadeFrames;
	Ctx.World.Reset();
	Ctx.World.OwnBackground = &Look.Background;
	Page.Reset();
	Bg.Start(Look.Background);
	Bg.Prompts = ESD2MenuPrompts::OnTheRight;
	Bg.Frame = Look.PulseAhead;
	Now = bManagers ? ESD2TeamPage::Managers : ESD2TeamPage::Stables;
	MoveStar(false);
}

int32 FSD2TeamsFlow::GetStarFrames() const
{
	return Phase == EPhase::Closes ? Ctx.Look->StarOutFrames : Ctx.Look->StarInFrames;
}

void FSD2TeamsFlow::Show(ESD2TeamPage Which)
{
	Now = Which;
	Page.Reset();
	Bg.bGlobe = true;
	Bg.Prompts = ESD2MenuPrompts::OnTheRight;
	switch (Which)
	{
	case ESD2TeamPage::Stables: Page = MakeUnique<FSD2StablesPage>(Ctx); break;
	case ESD2TeamPage::Stable: Page = MakeUnique<FSD2StablePage>(Ctx); break;
	case ESD2TeamPage::Name: Page = MakeUnique<FSD2StableNamePage>(Ctx); break;
	case ESD2TeamPage::Members: Page = MakeUnique<FSD2StableMembersPage>(Ctx); break;
	case ESD2TeamPage::Movies:
	case ESD2TeamPage::Moves: Page = MakeUnique<FSD2StableEntrancePage>(Ctx, Which == ESD2TeamPage::Movies); break;
	case ESD2TeamPage::BreakUp: Page = MakeUnique<FSD2StableBreakUpPage>(Ctx); break;
	case ESD2TeamPage::ChooseStable:
	case ESD2TeamPage::ReadyMade: Page = MakeUnique<FSD2StableChoicePage>(Ctx, Which == ESD2TeamPage::ReadyMade); break;
	case ESD2TeamPage::Managers: Page = MakeUnique<FSD2ManagersPage>(Ctx); break;
	case ESD2TeamPage::Pair: Page = MakeUnique<FSD2PairPage>(Ctx); break;
	case ESD2TeamPage::Wrestler:
	case ESD2TeamPage::Manager: Page = MakeUnique<FSD2PairPersonPage>(Ctx, Which == ESD2TeamPage::Manager); break;
	case ESD2TeamPage::ChoosePair: Page = MakeUnique<FSD2PairChoicePage>(Ctx); break;
	default:
		// 0x800aacc4: its name goes before the star closes
		Ctx.World.Reset();
		Ctx.SideName.Reset();
		Ctx.Song = nullptr;
		MoveStar(true);
		return;
	}
	Go(EPhase::Screen);
}

void FSD2TeamsFlow::OnOpened()
{
	Ctx.World.Reset();
	Ctx.SideName = MakeShared<FSD2MenuHeaderObj>();
	Ctx.SideName->Start(Ctx.World.GetBackground(), Now == ESD2TeamPage::Managers ? Ctx.Look->ManagersName : Ctx.Look->StablesName);
	Show(Now);
}

void FSD2TeamsFlow::OnClosed()
{
	Ctx.World.Reset();
	Ctx.Song = (*Ctx.Art)->MenuMusic;
	Go(EPhase::Finished);
}

bool FSD2TeamsFlow::TickScreen(FSD2MenuCanvas& C)
{
	C.bCutsAtTheEdge = true;
	Page->Tick(C);
	if (const ESD2TeamPage Next = Page->Next; Next != ESD2TeamPage::None)
	{
		Show(Next);
	}
	return true;
}

FString FSD2TeamsFlow::DebugState() const
{
	return FString::Printf(TEXT("teams %s stable %d pair %d%s"), *DescribePhase(), Ctx.Stable, Ctx.Pair, Ctx.bNew ? TEXT(" new") : TEXT(""))
		+ (Phase == EPhase::Screen && Page ? TEXT(" | ") + Page->DebugState() : FString());
}

// ================================================================================================================ the widget

USD2TeamsWidget::USD2TeamsWidget(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	Program = &Flow;
}

bool USD2TeamsWidget::Begin(bool bManagers, FSD2Rng& Rng)
{
	const USD2TeamScreensData* Look = LoadArt() ? Art.LoadTeams() : nullptr;
	const USD2TeamLibrary* Library = USD2GameData::GetTeams();
	USD2MatchSetupSubsystem* Setup = GetGameInstance() ? GetGameInstance()->GetSubsystem<USD2MatchSetupSubsystem>() : nullptr;
	if (!Look || !Library || !Setup)
	{
		return false;
	}
	Flow.Begin(Art, *Look, *Setup, Rng, bManagers);
	Blank();                                                              // (nothing of the visit before)
	return true;
}
