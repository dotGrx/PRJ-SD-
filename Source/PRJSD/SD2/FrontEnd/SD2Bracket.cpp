// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2Bracket.h"
#include "SD2/Data/SD2FontData.h"
#include "SD2/Data/SD2TournamentData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Match/Types/Tournament/SD2Tournament.h"
#include "SD2/Wrestler/SD2Locomotion.h"

using namespace SD2Menu;

namespace
{
	using EMove = FSD2MenuTween::EWhat;
}

void FSD2BracketScreen::Begin(const FSD2MenuArt& InArt, const FSD2Tournament& T, FIntPoint InNews, bool bInNew, FSD2MenuBackground& Bg)
{
	bNew = bInNew;
	bPlayersMatch = T.IsPlayersMatch();
	bOnlyToLookAt = false;
	PlayerTags = T.GetData() ? T.GetData()->Look.PlayerTags : TArray<TSoftObjectPtr<UTexture2D>>();
	Bg.Prompts = ESD2MenuPrompts::BelowNoBack;               // FUN_800A58EC: X: SELECT, and the tree in place of the right column
	Bg.bGlobe = true;
	Bg.bRightColumn = false;
	Build(InArt, T, InNews);
}

void FSD2BracketScreen::BeginToLookAt(const FSD2MenuArt& InArt, const FSD2Tournament& T, FIntPoint InNews, TConstArrayView<TSoftObjectPtr<UTexture2D>> InPlayerTags,
	FSD2MenuBackground& Bg)
{
	bNew = bPlayersMatch = false;
	bOnlyToLookAt = true;
	PlayerTags = InPlayerTags;
	Bg.Prompts = ESD2MenuPrompts::BelowNoBack;               // 0x800d4578: the prompt comes up, both columns stay
	Bg.FadePromptsIn();
	Build(InArt, T, InNews);
}

void FSD2BracketScreen::Build(const FSD2MenuArt& InArt, const FSD2Tournament& T, FIntPoint InNews)
{
	Art = &InArt;
	Data = T.GetData();
	News = InNews;
	Result = EResult::None;
	Sounds.Reset();
	World.Reset();
	World.Look = &**Art;
	Men.Reset();
	Plates.Reset();
	LosersPlates.Reset();
	Items.Reset();
	if (!Data || !T.IsRunning())
	{
		Result = EResult::Back;
		Go(EPhase::Finished);
		return;
	}
	const FSD2BracketLook& L = Data->Look;
	const FIntPoint Pair = T.GetPair();
	// made in the order SD2 makes them in: the names, the title, the lines, the tree, the tags, the menu
	Men.SetNum(T.Men.Num());
	for (int32 k = 0; k < Men.Num(); ++k)
	{
		FSD2MenuText& Name = *(Men[k].Name = World.Spawn<FSD2MenuText>());
		const bool bDark = T.Men[k].bOut && k != News.Y;     // (whoever has just lost goes dark in a moment)
		Name.Font = L.NameFont;
		Name.Text = T.Men[k].Wrestler ? T.Men[k].Wrestler->DisplayName : FString();
		Name.X = L.NamesEnd.X - WidthOf(L.NameFont, Name.Text);
		Name.Y = L.NamesEnd.Y + L.NameStep * k;
		Name.Z = DepthNames;
		Name.Colour = Word(bDark ? L.NameColourOut : L.NameColour);
	}
	Title = World.Spawn<FSD2MenuText>();
	Title->Font = L.TitleFont;
	Title->Text = Data->Title;
	Title->X = L.TitlePlace.X;
	Title->Y = L.TitlePlace.Y;
	Title->Z = DepthTitle;
	Title->Colour = Word(L.TitleColour);
	for (int32 k = 0; k < Men.Num(); ++k)
	{
		FSD2MenuBar& Under = *(Men[k].Underline = World.Spawn<FSD2MenuBar>());
		const FSD2MenuText& Name = *Men[k].Name;
		Under.X = Name.X - L.UnderlineLonger;
		Under.Y = Name.Y + L.UnderlineBelow;
		Under.W = L.NamesEnd.X - Name.X + 2 * L.UnderlineLonger;
		Under.H = L.LineThickness;
		Under.Z = DepthUnderlines;
		Under.Colour = Word(T.Men[k].bOut ? L.UnderlineColourOut : k == Pair.X || k == Pair.Y ? L.UnderlineColourNext : L.UnderlineColour);
	}
	Line = World.Spawn<FSD2MenuBar>();
	Line->Y = L.LineHeight;
	Line->W = ScreenWidth;
	Line->H = L.LineThickness;
	Line->Z = DepthLine;
	Line->Colour = Word(L.LineColour);
	for (const FSD2BracketNode& Node : Data->Nodes)
	{
		Plates.Add(World.Sprite(Art->Load(Node.Picture), Node.Place.X, Node.Place.Y, Node.Depth));
	}
	for (int32 k = 0; k < Men.Num(); ++k)
	{
		const FSD2TournamentMan& M = T.Men[k];
		const int32 Wins = T.GetWins(k) - (k == News.X ? 1 : 0);        // (his tag is still where he came from)
		const FSD2BracketNode* Node = Data->FindNode(k, Wins);
		const FSD2BracketNode* Next = Data->FindNode(k, Wins + 1);
		const FIntPoint On = M.Pad >= 0 ? L.PlayerTagPlace : L.ComputerTagPlace;
		const FIntPoint At = (Node ? Node->Place : FIntPoint::ZeroValue) + On;
		const TSoftObjectPtr<UTexture2D> Picture = M.Pad < 0 ? L.ComputerTag : PlayerTags.IsValidIndex(M.Pad) ? PlayerTags[M.Pad] : nullptr;
		Men[k].Tag = World.Sprite(Art->Load(Picture), At.X, At.Y, DepthTags);
		if (k == News.X && Next)
		{
			WinnersNextPlace = Next->Place + On;
		}
		if (!M.bOut)
		{
			continue;
		}
		// the plates he has stood on: gone, or about to go
		for (int32 n = 0; n <= Wins; ++n)
		{
			const TSharedPtr<FSD2MenuSprite> Plate = Plates[Data->Paths[k].Nodes[n]];
			if (k == News.Y)
			{
				LosersPlates.Add(Plate);
			}
			else
			{
				Plate->bVisible = false;
			}
		}
		Men[k].Tag->bVisible = k == News.Y;
	}
	Go(EPhase::FlyIn);
	if (bOnlyToLookAt)
	{
		return;
	}
	Items = T.IsOver() ? TArray<EResult>({ EResult::Exit }) : TArray<EResult>({ EResult::Match, EResult::Skip, EResult::Exit });
	TArray<UTexture2D*> Words;
	for (const EResult Item : Items)
	{
		Words.Add(Art->Load(Item == EResult::Match ? L.MatchLabel : Item == EResult::Skip ? L.SkipLabel : L.ExitLabel));
	}
	Menu.Build(World, (*Art)->BallMenu, Words, L.MenuPlace, FIntPoint(L.MenuStep, 0), DepthMenu);
	Menu.Cursor = T.bSkipped && !T.IsOver() ? Items.Find(EResult::Skip) : 0;
	Menu.Layout();
}

void FSD2BracketScreen::FlyIn()
{
	// FUN_800BC318: the title from the left, the names from below, the rest from the right
	const int32 Frames = Data->Look.FlyFrames;
	auto FromX = [&](const TSharedPtr<FSD2MenuPlaced>& O, int32 X) { World.Tween(O, EMove::X, X, O->X, Frames); };
	auto FromY = [&](const TSharedPtr<FSD2MenuPlaced>& O, int32 Y) { World.Tween(O, EMove::Y, Y, O->Y, Frames); };
	FromX(Title, -WidthOf(Title->Font, Title->Text));
	FromX(Line, ScreenWidth);
	for (const FMan& M : Men)
	{
		FromY(M.Name, ScreenHeight);
		FromY(M.Underline, ScreenHeight);
	}
	for (const TSharedPtr<FSD2MenuSprite>& Plate : Plates)
	{
		FromX(Plate, ScreenWidth);
	}
	for (const FMan& M : Men)
	{
		FromX(M.Tag, ScreenWidth);
	}
	if (!bOnlyToLookAt)
	{
		Menu.FlyIn(World, Frames, Sounds);
	}
	Sounds.Add(ESD2MenuSound::Whoosh);                          // (with a menu twice: its own and the tree's)
}

void FSD2BracketScreen::MoveOn()
{
	// FUN_800BC658
	if (!Men.IsValidIndex(News.X) || !Men.IsValidIndex(News.Y))
	{
		return;
	}
	const FSD2BracketLook& L = Data->Look;
	const TSharedPtr<FSD2MenuSprite> Winner = Men[News.X].Tag;
	const FIntPoint To = WinnersNextPlace;
	const int32 Frames = L.TagFrames;
	World.Tween(Winner, EMove::X, Winner->X, To.X, Frames)->Then = [Winner, To, Frames](FSD2MenuWorld& Wd)
	{
		Wd.Tween(Winner, EMove::Y, Winner->Y, To.Y, Frames);
	};
	World.Tween(Men[News.Y].Name, EMove::Grey, L.NameColour.R, L.NameColourOut.R, L.FadeFrames);
	World.Tween(Men[News.Y].Tag, EMove::FadeOut, 0x80, 0, L.FadeFrames);
	for (const TSharedPtr<FSD2MenuSprite>& Plate : LosersPlates)
	{
		World.Tween(Plate, EMove::FadeOut, 0x80, 0, L.FadeFrames);
	}
}

void FSD2BracketScreen::FlyOut()
{
	// FUN_800BC470: the title up, the rest down, the menu to the right
	const int32 Frames = Data->Look.FlyFrames;
	auto ToY = [&](const TSharedPtr<FSD2MenuPlaced>& O, int32 Y) { World.Tween(O, EMove::Y, O->Y, Y, Frames); };
	auto Down = [&](const TSharedPtr<FSD2MenuPlaced>& O) { ToY(O, O->Y + ScreenHeight); };
	ToY(Title, Data->Look.FliesUpTo);
	ToY(Line, Data->Look.FliesUpTo);
	for (const FMan& M : Men)
	{
		Down(M.Name);
		Down(M.Underline);
	}
	for (const TSharedPtr<FSD2MenuSprite>& Plate : Plates)
	{
		Down(Plate);
	}
	for (const FMan& M : Men)
	{
		Down(M.Tag);
	}
	if (!bOnlyToLookAt)
	{
		Menu.FlyOut(Frames, Sounds);
	}
}

void FSD2BracketScreen::Input()
{
	const uint16 Edge = Pad.Edge(), Again = Pad.EdgeRepeat();
	if (bOnlyToLookAt)
	{
		if (Edge & SD2Pad::Cross)
		{
			Sounds.Add(ESD2MenuSound::Select);
			Leave(EResult::Exit);
		}
		return;
	}
	if (Again & SD2Pad::Left)
	{
		Menu.Go(-1, Sounds);
	}
	if (Again & SD2Pad::Right)
	{
		Menu.Go(1, Sounds);
	}
	if (Edge & SD2Pad::Cross)
	{
		const EResult Item = Items[Menu.Cursor];
		if (Item == EResult::Skip && bPlayersMatch && Box.Open((*Art)->MessageBox, Data->Look.SkipQuestion, Sounds))
		{
			Go(EPhase::Question);
		}
		else
		{
			Sounds.Add(ESD2MenuSound::Select);
			Leave(Item);
		}
	}
	if (Edge & SD2Pad::Triangle)
	{
		Sounds.Add(ESD2MenuSound::Back);
		if (bNew)
		{
			Leave(EResult::Back);
		}
		else
		{
			Menu.Cursor = Items.Num() - 1;                   // EXIT
			Menu.Layout();
		}
	}
}

bool FSD2BracketScreen::Tick(uint16 Held, FSD2MenuBackground& Bg, FSD2MenuCanvas& C)
{
	Sounds.Reset();
	World.C = &C;
	World.Bg = &Bg;
	Pad.Read(Held);
	if (Phase == EPhase::Finished)
	{
		return false;
	}
	if (PhaseFrame == 0)
	{
		switch (Phase)
		{
		case EPhase::FlyIn: FlyIn(); break;
		case EPhase::Moves: MoveOn(); break;
		case EPhase::FlyOut: FlyOut(); break;
		default: break;
		}
	}
	// FUN_800BCDAC: the glow gets its next colour after everything is drawn
	World.Frame();
	++PhaseFrame;
	if (Phase == EPhase::Question)
	{
		// FUN_800C4798: the window has the pad, the glow stands still meanwhile
		Box.Tick(Pad.Edge(), Sounds);
		Box.Draw(C);
		if (!Box.IsOpen())
		{
			if (Box.GetAnswer() == 0)
			{
				Leave(EResult::Skip);
			}
			else
			{
				Go(EPhase::Main);
			}
		}
		return true;
	}
	if (!bOnlyToLookAt)
	{
		Menu.Pulse();
	}
	const FSD2BracketLook& L = Data->Look;
	switch (Phase)
	{
	case EPhase::FlyIn:
		if (PhaseFrame >= L.FlyFrames)
		{
			Go(EPhase::Moves);
		}
		break;
	case EPhase::Moves:
		if (PhaseFrame >= FMath::Max(2 * L.TagFrames, L.FadeFrames))
		{
			Go(EPhase::Main);
		}
		break;
	case EPhase::Main:
		Input();
		break;
	case EPhase::FlyOut:
		if (PhaseFrame >= L.FlyFrames + 2)
		{
			Bg.bRightColumn = true;
			Go(EPhase::Finished);
		}
		break;
	default:
		break;
	}
	return true;
}

FString FSD2BracketScreen::DebugState() const
{
	static const TCHAR* Phases[] = { TEXT("FlyIn"), TEXT("Moves"), TEXT("Main"), TEXT("Question"), TEXT("FlyOut"), TEXT("Finished") };
	static const TCHAR* Results[] = { TEXT("none"), TEXT("match"), TEXT("skip"), TEXT("exit"), TEXT("back") };
	const FString S = FString::Printf(TEXT("bracket phase=%s frame=%d cursor=%d of %d result=%s news=%d,%d"), Phases[int32(Phase)], PhaseFrame,
		Menu.Cursor, Items.Num(), Results[int32(Result)], News.X, News.Y);
	return Phase == EPhase::Question ? S + TEXT(" | ") + Box.DebugState() : S;
}
