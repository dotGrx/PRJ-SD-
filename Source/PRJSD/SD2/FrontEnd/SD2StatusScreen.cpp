// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2StatusScreen.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2RosterData.h"
#include "SD2/Data/SD2SeasonScreensData.h"
#include "SD2/Data/SD2TitleData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Match/SD2MatchSetup.h"
#include "SD2/Season/SD2SeasonSubsystem.h"
#include "SD2/Wrestler/SD2Locomotion.h"

using namespace SD2Menu;

static void DrawHead(FSD2MenuCanvas& C, const FSD2StatusHeadLook& Look)
{
	C.Text(Look.TitleLook, Look.Title);
	C.Rect(Look.Line);
}

static void DrawArrows(FSD2MenuCanvas& C, const FSD2MenuArrowsLook& Look, bool bBack, bool bOn, int32 Frame)
{
	const uint32 Colour = (Look.Speed ? Pulse(Look.Colour, Frame * Look.Speed) : Word(Look.Colour)) | (Look.bGlow ? Semi : 0);
	if (bBack)
	{
		C.Sprite(Look.Back, Colour);
	}
	if (bOn)
	{
		C.Sprite(Look.On, Colour);
	}
}

/** Offset goes on by Speed until it is a whole step; +1 or -1 then: the first row is another one now */
static int32 Scroll(int32& Offset, int32& Speed, int32 Step)
{
	Offset += Speed;
	if (Speed == 0 || FMath::Abs(Offset) < Step)
	{
		return 0;
	}
	const int32 By = Speed > 0 ? -1 : 1;
	Offset = Speed = 0;
	return By;
}

// ================================================================================================================ the list

FSD2StatusList::FSD2StatusList(FSD2SeasonContext& InCtx) : FSD2SeasonScreen(InCtx)
{
	const FSD2StatusListLook& Look = Ctx.Look->Status.List;
	const FSD2SeasonState& State = Ctx.Season->State;
	Ctx.Bg->bGlobe = false;
	Ctx.Bg->Header = Ctx.Look->Name;
	Ctx.Bg->Prompts = ESD2MenuPrompts::OnTheRight;
	if (const USD2RosterData* Roster = USD2GameData::GetRoster())
	{
		for (const FSD2RosterEntry& Entry : Roster->Wrestlers)
		{
			const USD2WrestlerData* W = Entry.Wrestler;
			if (!W || Entry.bHidden || !Ctx.Season->GetRules().IsUnlocked(W->Number))
			{
				continue;
			}
			FMan& M = Men.AddDefaulted_GetRef();
			M.Number = W->Number;
			M.Name = W->DisplayName;
			M.Colour = Word(State.IsPlayers(W->Number) ? (*Ctx.Art)->GetPlayerColour(State.Players.Find(W->Number))
				: FSD2StatusCard::Collect(Ctx, W->Number, false).IsEmpty() ? Look.Name.Colour : Look.SomebodysColour);
		}
	}
	// a page of names, the last one is full
	const int32 Cursor = FMath::Clamp(Ctx.StatusCursor, 0, FMath::Max(0, Men.Num() - 1));
	Top = Cursor < LastTop() ? Cursor / Look.Shown * Look.Shown : LastTop();
	Row = Cursor - Top;
	Glow = Ctx.World.Sprite(Look.Glow.Picture, Semi);
	Glow->bVisible = false;
}

int32 FSD2StatusList::LastTop() const
{
	return FMath::Max(0, Men.Num() - Ctx.Look->Status.List.Shown);
}

void FSD2StatusList::Draw(FSD2MenuCanvas& C)
{
	// StatusList_draw 0x800bbf44
	const FSD2StatusListLook& Look = Ctx.Look->Status.List;
	DrawHead(C, Ctx.Look->Status.Head);
	Glow->Colour = Grey((*Ctx.Art)->Glow.GetBrightness(Frame), Semi);
	for (const FSD2MenuBarLook& Bar : Look.Bars)
	{
		C.Rect(Bar);
	}
	DrawArrows(C, Look.Arrows, Top != 0, Top != LastTop(), Frame);
	Top += Scroll(Offset, Speed, Look.Step);
	const int32 Inside = C.Prims.Num();
	C.Text(Look.Count, FString::Printf(TEXT("%2d/%2d"), Top + Row + 1, Men.Num()));
	const int32 First = Look.Name.Place.Y + Offset + (Open > 0 ? (Look.FlyFrames - Open) * Look.FlySpeed : 0);
	for (int32 i = 0; i < Men.Num(); ++i)
	{
		const int32 Y = First + (i - Top) * Look.Step;
		C.Text(Look.Name.Font, Men[i].Name, Look.Name.Place.X, Y, Men[i].Colour, Look.Name.Depth);
		C.Sprite(i == Top + Row ? Look.ChosenBall : Look.Ball.Picture, Look.Ball.Place.X, Y + Look.Ball.Place.Y, Plain, Look.Ball.Depth);
	}
	C.Clip(Inside, Look.Window);
	if (Open == 0 && Speed == 0)
	{
		const int32 Y = Look.Name.Place.Y + Offset + Row * Look.Step;
		Glow->Put(Look.Glow.Place.X, Y + Look.Glow.Place.Y, Look.Glow.Depth);
		Ctx.Underline(C, Look.Underline, Look.UnderlinePulse, Y);
	}
	Ctx.World.Frame();
	++Frame;
}

void FSD2StatusList::Go(int32 By)
{
	// the cursor goes to the next name; at the edge the names move instead. No sound where there is no more
	const FSD2StatusListLook& Look = Ctx.Look->Status.List;
	if (Row + By >= 0 && Row + By < FMath::Min(Look.Shown, Men.Num()))
	{
		Row += By;
		Ctx.World.Ghost(*Glow, 0);
		Ctx.World.Ghost(*Glow, By * (Look.Step / 2));
	}
	else if (By > 0 ? Top < LastTop() : Top > 0)
	{
		Speed = -By * Look.Step / Look.ScrollFrames;
	}
	else
	{
		return;
	}
	Ctx.Play(ESD2MenuSound::Move);
}

void FSD2StatusList::Input()
{
	const uint16 Pressed = Ctx.Pad.EdgeRepeat();
	if (Pressed & SD2Pad::Triangle || Men.IsEmpty())
	{
		Ctx.StatusCursor = 0;
		bBack = true;
		Phase = EPhase::Closes;
		Ctx.Play(ESD2MenuSound::Back);
	}
	else if (Ctx.Pad.Edge() & SD2Pad::Cross)
	{
		Ctx.StatusCursor = Top + Row;
		Ctx.StatusMan = Men[Top + Row].Number;
		Phase = EPhase::Closes;
		Ctx.Play(ESD2MenuSound::Select);
	}
	if (Speed == 0 && Pressed & (SD2Pad::Down | SD2Pad::Up))
	{
		Go(Pressed & SD2Pad::Down ? 1 : -1);
	}
	if (Phase == EPhase::Closes)
	{
		Glow->bVisible = false;
		PhaseFrame = 0;
	}
}

bool FSD2StatusList::Tick(FSD2MenuCanvas& C)
{
	const FSD2StatusListLook& Look = Ctx.Look->Status.List;
	Ctx.Read();
	switch (Phase)
	{
	case EPhase::Opens:
		Open = PhaseFrame < Look.FlyFrames ? PhaseFrame + 1 : 0;
		Draw(C);
		if (++PhaseFrame >= Look.FlyFrames + Look.RestFrames)
		{
			Open = 0;
			Glow->bVisible = true;
			Phase = EPhase::Waits;
		}
		break;
	case EPhase::Waits:
		// what the buttons do is seen in the next picture
		Draw(C);
		Input();
		break;
	case EPhase::Closes:
		// (back to the menu they start a frame further up)
		Open = Look.FlyFrames - PhaseFrame + (bBack ? 1 : 0);
		Draw(C);
		if (++PhaseFrame >= Look.FlyFrames)
		{
			Ctx.World.Reset();
			Ctx.Bg->bGlobe = true;
			Next = bBack ? ESD2SeasonScreen::Menu : ESD2SeasonScreen::StatusMan;
		}
		break;
	}
	return true;
}

FString FSD2StatusList::DebugState() const
{
	static const TCHAR* Names[] = { TEXT("Opens"), TEXT("Waits"), TEXT("Closes") };
	return FString::Printf(TEXT("status list %s/%d cursor %d (%s) top %d offset %d"), Names[int32(Phase)], PhaseFrame, Top + Row, Men.IsValidIndex(Top + Row) ? *Men[Top + Row].Name : TEXT("-"),
		Top, Offset);
}

// ================================================================================================================ a man's card

TArray<FSD2StatusCard::FPair> FSD2StatusCard::Collect(const FSD2SeasonContext& Ctx, int32 Man, bool bWithPlayer)
{
	const FSD2StatusWords& Words = Ctx.Look->Status.Man.Words;
	const FSD2SeasonState& State = Ctx.Season->State;
	const FSD2Rankings& Rankings = Ctx.Season->GetSetup().GetRankings();
	const USD2TitleLibrary* Titles = USD2GameData::GetTitles();
	auto NameOf = [Titles](int32 Title) { const USD2TitleData* T = Titles ? Titles->Find(Title) : nullptr; return T ? T->DisplayName : FString(); };
	TArray<FPair> Out;
	if (bWithPlayer && State.IsPlayers(Man))
	{
		Out.Add({ FString::Format(*Words.Player, FStringFormatNamedArguments({ { TEXT("Player"), State.Players.Find(Man) + 1 } })), Words.UnderPlayer });
	}
	// the titles from the least important one on, then the teams
	for (int32 t = Rankings.Tables.Num() - 1; t >= 0; --t)
	{
		const int32 Place = Rankings.Tables[t].PlaceOf(Man);
		if (Place == 0 || Place == 1)
		{
			Out.Add({ NameOf(Rankings.Tables[t].Title), Place == 0 ? Words.Champion : Words.Contender });
		}
	}
	if (!Rankings.TagTeams.IsEmpty() && Rankings.TagTeams[0].Has(Man))
	{
		Out.Add({ NameOf(Rankings.TeamTitle()), Words.TeamChampion });
	}
	if (State.KingOfTheRing == Man)
	{
		Out.Add({ Words.KingOfTheRing, Words.Winner });
	}
	if (State.RumbleWinner == Man)
	{
		Out.Add({ Words.RoyalRumble, Words.Winner });
	}
	for (const FSD2SeasonOffice& Office : Ctx.Season->GetData()->Offices)
	{
		if (!Office.Holder.IsNull() && FSD2SeasonRules::NumberOf(Office.Holder) == Man)
		{
			const USD2WrestlerData* W = Office.Holder.LoadSynchronous();
			Out.Add({ Office.Name, W ? W->DisplayName : FString() });
		}
	}
	return Out;
}

FSD2StatusCard::FSD2StatusCard(FSD2SeasonContext& InCtx) : FSD2SeasonScreen(InCtx)
{
	const FSD2StatusManLook& Look = Ctx.Look->Status.Man;
	const USD2RosterData* Roster = USD2GameData::GetRoster();
	const USD2WrestlerData* W = Roster ? Roster->FindByNumber(Ctx.StatusMan) : nullptr;
	Name = W ? W->DisplayName : FString();
	Ctx.Bg->Header = Ctx.Look->Name;
	Ctx.Bg->Prompts = ESD2MenuPrompts::OnTheRightNoBack;
	Pairs = Collect(Ctx, Ctx.StatusMan, true);
	if (Pairs.IsEmpty())
	{
		Pairs.Add({ Look.Words.Nothing, Look.Words.UnderNothing });
	}
	Offset = Look.From;
}

void FSD2StatusCard::Draw(FSD2MenuCanvas& C)
{
	// Status_draw 0x800bb380
	const FSD2StatusManLook& Look = Ctx.Look->Status.Man;
	DrawHead(C, Ctx.Look->Status.Head);
	C.TextAt(Look.Name, Name, Look.Name.Place.X - (WidthOf(Look.Name.Font, Name) >> 1));
	DrawArrows(C, Look.Arrows, Top > 0, Top + Look.Shown < Pairs.Num(), 0);
	Top += Scroll(Offset, Speed, Look.Step);
	const int32 Inside = C.Prims.Num();
	int32 Y = Offset - Top * Look.Step;
	auto Over = [&] // (Status_line 0x800bb78c)
	{
		if (Look.Line.Place.Y + Y < Look.LineEnd)
		{
			C.Rect(Look.Line, FIntPoint(0, Y));
		}
	};
	auto Line = [&](const FSD2MenuTextLook& Where, const FString& Text)
	{
		if (Text.TrimStartAndEnd().IsEmpty() && !SD2::HasOriginalFaults())
		{
			return;                                              // (SD2 shows the backing of a line without words)
		}
		const FIntPoint At(Where.Place.X, Where.Place.Y + Y);
		C.Text(Where.Font, Text, At.X, At.Y, Word(Where.Colour), Where.Depth);
		C.Rect(At.X + Look.Backing.Place.X, At.Y + Look.Backing.Place.Y, WidthOf(Where.Font, Text) + Look.Backing.Size.X, Look.Backing.Size.Y,
			Word(Look.Backing.Colour, Look.Backing.bHalfTransparent ? Semi : 0), Look.Backing.Depth);
	};
	for (const FPair& Pair : Pairs)
	{
		if (Look.Line.Place.Y + Y >= ScreenHeight)
		{
			break;
		}
		Over();
		if (C.Shows(Look.Ball.Place.Y + Y, SizeOf(Look.Ball.Picture).Y))
		{
			C.Sprite(Look.Ball.Picture, Look.Ball.Place.X, Look.Ball.Place.Y + Y, Plain, Look.Ball.Depth);
		}
		Line(Look.First, Pair.First);
		Line(Look.Second, Pair.Second);
		Y += Look.Step;
	}
	Over();
	C.Clip(Inside, Look.Window);
	Ctx.World.Frame();
}

bool FSD2StatusCard::Tick(FSD2MenuCanvas& C)
{
	const FSD2StatusManLook& Look = Ctx.Look->Status.Man;
	Ctx.Read();
	Draw(C);
	switch (Phase)
	{
	case EPhase::Opens:
		Offset -= Look.InSpeed;
		if (Offset < 0)
		{
			Offset = 0;
			Phase = EPhase::Waits;
		}
		break;
	case EPhase::Waits:
	{
		const uint16 Pressed = Speed == 0 ? Ctx.Pad.EdgeRepeat() : 0;
		if (Ctx.Pad.Edge() & SD2Pad::Cross)
		{
			Phase = EPhase::Closes;
			Ctx.Play(ESD2MenuSound::Select);
		}
		if (Pressed & SD2Pad::Down)
		{
			Speed = Top + Look.Shown < Pairs.Num() ? -Look.Step / Look.ScrollFrames : 0;
		}
		else if (Pressed & SD2Pad::Up)
		{
			Speed = Top > 0 ? Look.Step / Look.ScrollFrames : 0;
		}
		if (Pressed & (SD2Pad::Down | SD2Pad::Up) && Speed != 0)
		{
			Ctx.Play(ESD2MenuSound::Move);
		}
		break;
	}
	case EPhase::Closes:
		Speed = 0;
		Offset += Look.OutSpeed;
		if (Offset - Top * Look.Step >= Look.From)
		{
			Ctx.World.Reset();
			Next = ESD2SeasonScreen::StatusList;
		}
		break;
	}
	if (Phase == EPhase::Closes)
	{
		Speed = 0;
	}
	return true;
}

FString FSD2StatusCard::DebugState() const
{
	static const TCHAR* Names[] = { TEXT("Opens"), TEXT("Waits"), TEXT("Closes") };
	const FString All = FString::JoinBy(Pairs, TEXT(", "), [](const FPair& P) { return P.First + TEXT(" / ") + P.Second; });
	return FString::Printf(TEXT("status card %s of %s top %d offset %d: %s"), Names[int32(Phase)], *Name, Top, Offset, *All);
}
