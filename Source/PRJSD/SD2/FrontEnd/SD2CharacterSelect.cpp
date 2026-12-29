// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2CharacterSelect.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2RosterData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Match/SD2Rankings.h"
#include "SD2/Wrestler/SD2Locomotion.h"
#include "Algo/Count.h"
#include "Algo/AllOf.h"
#include "Algo/AnyOf.h"

using namespace SD2Menu;

namespace
{
	/** the arrow pulse (FUN_800b37cc): 4 k brighter, k = triangle of the frame counter, period 32 */
	uint32 PulseUp(const FColor& C, int32 Frame)
	{
		const int32 F = Frame & 31;
		const int32 K = 4 * (F <= 15 ? F : 31 - F);
		return Word(FColor(FMath::Min(255, C.R + K), FMath::Min(255, C.G + K), FMath::Min(255, C.B + K)));
	}
}

// ================================================================================================================ model

int32 FSD2CharSelect::IndexOfChar(int32 CharId) const
{
	return Entries.IndexOfByPredicate([CharId](const FSD2CsEntry& E) { return E.CharId == CharId; });
}

bool FSD2CharSelect::Listed(int32 Index) const
{
	return Entries.IsValidIndex(Index) && Entries[Index].bListed && (Rules.Only.IsEmpty() || Rules.Only.Contains(Entries[Index].CharId)) && !Rules.Away.Contains(Entries[Index].CharId);
}

bool FSD2CharSelect::Selectable(int32 Index, int32 Slot) const
{
	if (!Listed(Index))
	{
		return false;
	}
	for (int32 s = 0; s < 4; ++s)
	{
		if (s != Slot && CurIndex[s] == Index)
		{
			return false;                     // another panel has him: nobody is picked twice
		}
		const USD2WrestlerData* Other = s != Slot && Rules.bOnePersonOnce && Entries.IsValidIndex(CurIndex[s]) ? Entries[CurIndex[s]].Wrestler : nullptr;
		if (Other && Other->Relations.OtherNames.Contains(Entries[Index].Wrestler))
		{
			return false;
		}
	}
	return true;
}

TArray<int32> FSD2CharSelect::ListRows(const FSD2CsPanel& P, int32 Before, int32 Rows) const
{
	auto Walk = [this](int32 I, int32 Dir)
	{
		int32 Guard = Entries.Num();
		do { I = Wrap(I + Dir); } while (!Listed(I) && --Guard > 0);
		return I;
	};
	int32 I = P.Index;
	for (int32 k = 0; k < Before; ++k)
	{
		I = Walk(I, -1);
	}
	if (Before < 0)
	{
		I = Walk(I, 1);
	}
	TArray<int32> Out;
	for (int32 r = 0; r < Rows; ++r)
	{
		Out.Add(I);
		I = Walk(I, 1);
	}
	return Out;
}

bool FSD2CharSelect::Load(const FSD2MenuArt& InArt, const FSD2SelectLook& InLook)
{
	if (Look)
	{
		return true;
	}
	const USD2RosterData* Roster = USD2GameData::GetRoster();
	if (!Roster || Roster->Wrestlers.IsEmpty())
	{
		UE_LOG(LogTemp, Error, TEXT("SD2: no character select without a roster (DA_SD2_Game)"));
		return false;
	}
	Art = &InArt;
	Entries.Reset();
	for (const FSD2RosterEntry& R : Roster->Wrestlers)
	{
		const USD2WrestlerData* W = R.Wrestler;
		if (!W)
		{
			continue;
		}
		FSD2CsEntry& E = Entries.AddDefaulted_GetRef();
		E.Wrestler = W;
		E.CharId = W->Number;
		E.Name = W->DisplayName;
		E.Special = W->SpecialMoveName;
		E.Feet = W->HeightFeet;
		E.Inches = W->HeightInches;
		E.Lbs = W->WeightPounds;
		E.bListed = Roster->CanBePicked(R);
		E.bPlayable = W->IsPlayable();
		if (E.bListed)
		{
			Art->Load(W->Portrait);          // (it must not come up a frame late when the cursor moves)
		}
	}
	auto Numbers = [](const TArray<TObjectPtr<USD2WrestlerData>>& List)
	{
		TArray<int32> Out;
		for (const TObjectPtr<USD2WrestlerData>& W : List)
		{
			Out.Add(W ? W->Number : -1);
		}
		return Out;
	};
	FirstPicks = Numbers(Roster->FirstPicks);
	FirstPicksWithoutSecond = Numbers(Roster->FirstPicksWithoutSecond);
	Look = &InLook;
	return true;
}

void FSD2CharSelect::SetHeader(const FString& Title, const FString& WhoPlays, UTexture2D* Picture)
{
	HeaderTitle = Title;
	HeaderPlayers = WhoPlays;
	HeaderPicture = Picture;
}

void FSD2CharSelect::Begin(const TArray<FSD2CsPlace>& Places, const FSD2CsRules& InRules, const FSD2Rankings& Rankings)
{
	for (FSD2CsEntry& E : Entries)
	{
		E.bChampion = Rankings.IsChampion(E.CharId);
	}
	Phase = EPhase::Intro;
	Result = EResult::None;
	PhaseFrame = 0;
	Sounds.Reset();
	bBox = false;
	Rules = InRules;
	Bg.bGlobe = false;
	Bg.Columns = FSD2MenuBackground::EColumns::SlideIn;      // (FUN_800b5148: from where they are, FUN_800aa814 only moves their pictures)
	NumPanels = 0;
	for (int32 s = 0; s < 4; ++s)
	{
		Panels[s] = FSD2CsPanel();
		Panels[s].Slot = s;
		Panels[s].bUsed = Places.IsValidIndex(s) && Places[s].Pad != FSD2CsPlace::Nobody;
		NumPanels += Panels[s].bUsed ? 1 : 0;
		CurIndex[s] = -1;
	}
	const bool bSecondFree = FirstPicks.IsValidIndex(1) && Listed(IndexOfChar(FirstPicks[1]));
	const TArray<int32>& First = bSecondFree || FirstPicksWithoutSecond.IsEmpty() ? FirstPicks : FirstPicksWithoutSecond;
	for (FSD2CsPanel& P : Panels)
	{
		if (!P.bUsed)
		{
			continue;
		}
		const FSD2CsPlace& Place = Places[P.Slot];
		// where it stands (FUN_800b162c, FUN_800b4bcc: a compact panel without a neighbour is in the middle; FUN_800b622c too),
		// and the way it comes from (FUN_800b1670: the right ones from the left)
		const bool bRight = (P.Slot & 1) != 0;
		const bool bAlone = !Panels[P.Slot ^ 1].bUsed;
		P.X = NumPanels == 1 ? Look->OneX : IsMulti() && bAlone ? Look->AloneX : bRight ? Look->RightX : Look->LeftX;
		P.X += (bRight ? -1 : 1) * Look->SlideSpeed * Look->SlideFrames;
		P.Y = !IsMulti() ? Look->Y : (P.Slot & 2) ? Look->BelowY : Look->AboveY;
		// FUN_800b10ac: the last pick with his specials, if he is still to be had
		const int32 Last = IndexOfChar(Place.CharId);
		const bool bLast = Listed(Last) || (Rules.bOnFromTheLastPick && Last != INDEX_NONE);
		P.Index = P.Home = FMath::Max(0, bLast ? Last : First.IsValidIndex(P.Slot) ? IndexOfChar(First[P.Slot]) : 0);
		P.Start = FMath::Clamp(Rules.Step != ESD2SelectStep::Specials ? Rules.Start : bLast ? Place.Start : 0, 0, 5);
		P.Max = FMath::Clamp(Rules.Step != ESD2SelectStep::Specials ? Rules.Max : bLast ? Place.Max : 2, 0, 5);
		P.Decision = Look->DecisionFrames;
		P.Tag = FMath::Clamp(Place.Pad, 0, int32(FSD2CsPlace::Computer));
		P.Latch = P.LastPressed = Pads[P.Slot].Held & (SD2Pad::Cross | SD2Pad::Triangle);   // a button still held does nothing
	}
	Chain(Places);
	Sounds.Add(ESD2MenuSound::Whoosh);                        // FUN_800d4c2c(0x5D)
}

void FSD2CharSelect::Chain(const TArray<FSD2CsPlace>& Places)
{
	auto Link = [this](int32& Tail, int32 J)
	{
		Panels[Tail].Next = J;
		Panels[J].Prev = Tail;
		Tail = J;
	};
	TArray<int32, TInlineAllocator<4>> Used;
	for (const FSD2CsPanel& P : Panels)
	{
		if (P.bUsed)
		{
			Used.Add(P.Slot);
		}
	}
	if (Used.IsEmpty())
	{
		CancelPanel = 0;
		return;
	}
	CancelPanel = Used[0];
	if (!IsMulti())
	{
		// FUN_800b4388: the second panel has a player of its own, or player 1 fills it after his own
		const bool bSecondPlayer = Used.Num() > 1 && Places[Used[1]].Pad == 1;
		if (Used.Num() > 1 && !bSecondPlayer)
		{
			int32 Tail = Used[0];
			Link(Tail, Used[1]);
		}
		Activate(Panels[Used[0]], 0);
		if (bSecondPlayer)
		{
			Activate(Panels[Used[1]], 1);
		}
		return;
	}
	// FUN_800b558c: for each pad 3..0, a panel of that pad with no previous panel is activated with it; the other panels of
	// that pad follow it, then the COM panels of its team; after pad 0 every COM panel left joins the last chain (with no
	// player at all the first panel heads it - and becomes its own previous panel, as SD2 links it)
	int32 Humans = 0;
	int32 Tail = -1;
	for (int32 Pad = 3; Pad >= 0; --Pad)
	{
		for (const int32 i : Used)
		{
			if (Places[i].Pad != Pad || Panels[i].Prev >= 0)
			{
				continue;
			}
			++Humans;
			Activate(Panels[i], Pad);
			Tail = i;
			for (const int32 j : Used)
			{
				if (j != i && Places[j].Pad == Pad)
				{
					Link(Tail, j);
				}
			}
			for (const int32 j : Used)
			{
				if (j != i && Panels[j].Prev < 0 && Places[i].Team == Places[j].Team && Places[j].Pad == FSD2CsPlace::Computer)
				{
					Link(Tail, j);
				}
			}
		}
	}
	if (Tail < 0)
	{
		Tail = Used[0];
	}
	for (const int32 j : Used)
	{
		if (Places[j].Pad == FSD2CsPlace::Computer && Panels[j].Prev < 0)
		{
			Link(Tail, j);
		}
	}
	for (const int32 i : Used)
	{
		if (Places[i].Pad == 0 && Panels[i].Prev < 0)
		{
			CancelPanel = i;
			break;
		}
	}
	if (Humans == 0)
	{
		Activate(Panels[Used[0]], 0);                      // nobody plays: pad 0 drives the chain from the first panel
	}
}

void FSD2CharSelect::Activate(FSD2CsPanel& P, int32 Pad)
{
	// FUN_800b2cd4: the cursor stays where it was; if somebody took that wrestler, it goes back to the place's own one and
	// from there on to the first who is free
	if (!Selectable(P.Index, P.Slot))
	{
		P.Index = P.Home;
		for (int32 Guard = Entries.Num(); !Selectable(P.Index, P.Slot) && Guard > 0; --Guard)
		{
			P.Index = Wrap(P.Index + 1);
		}
	}
	CurIndex[P.Slot] = P.Index;
	P.Pad = Pad;
	P.bActive = true;
	P.State = FSD2CsPanel::List;
	P.bDecision = false;
	P.bDim = false;
	// the number of his place, or the first one behind it that is free
	P.EntryNumber = P.Slot;
	NextEntry(P, 1);
}

void FSD2CharSelect::NextEntry(FSD2CsPanel& P, int32 Dir)
{
	// FUN_800b1c3c: two men can't come in with the same number, but any of them can have his drawn (0)
	auto Taken = [this, &P]()
	{
		for (const FSD2CsPanel& O : Panels)
		{
			if (O.Slot != P.Slot && O.EntryNumber > 0 && O.EntryNumber == P.EntryNumber)
			{
				return true;
			}
		}
		return false;
	};
	const int32 N = FMath::Max(Rules.NumEntries, 4) + 1;
	do { P.EntryNumber = (P.EntryNumber + Dir + N) % N; } while (Taken());
}

void FSD2CharSelect::Step(FSD2CsPanel& P, int32 Dir)
{
	// FUN_800b21d0: one entry up / down (wrapping), skipping entries that cannot be picked
	Sounds.Add(ESD2MenuSound::Move);
	int32 Guard = Entries.Num();
	do { P.Index = Wrap(P.Index + Dir); } while (!Selectable(P.Index, P.Slot) && --Guard > 0);
}

void FSD2CharSelect::TakeBack(FSD2CsPanel& P)
{
	P.State = Rules.Step == ESD2SelectStep::Specials ? FSD2CsPanel::MaxRow : Rules.Step == ESD2SelectStep::EntryNumber ? FSD2CsPanel::Entry : FSD2CsPanel::List;
	P.Lock = Look->WaitFrames;
	P.bDecision = false;
	P.bDim = false;
}

void FSD2CharSelect::UpdatePanel(FSD2CsPanel& P)
{
	// FUN_800b1c90
	++P.Frame;
	if (P.Lock > 0)
	{
		--P.Lock;
		return;
	}
	constexpr uint16 Buttons = SD2Pad::Cross | SD2Pad::Triangle;
	const FSD2MenuPad& Pad = Pads[FMath::Clamp(P.Pad, 0, 3)];
	uint16 H = Pad.Held, Pr = Pad.EdgeRepeat();
	if (P.Latch != 0 && P.Latch == (Pad.Held & Buttons))
	{
		H = Pr = 0;                                        // Cross / Triangle kept held: no input this frame
	}
	P.Latch = Pad.Held & Buttons;
	P.LastPressed = 0;
	if (!P.bActive || P.State == FSD2CsPanel::Empty)
	{
		return;
	}
	P.LastPressed = Pr;
	switch (P.State)
	{
	case FSD2CsPanel::List:                                // FUN_800b21d0
	{
		const bool bMoved = (Pr & (SD2Pad::Up | SD2Pad::Down)) != 0;
		if (bMoved)
		{
			Step(P, (Pr & SD2Pad::Up) ? -1 : 1);
		}
		if (Pr & SD2Pad::Cross)
		{
			// port: an entry without a body or a moveset cannot be confirmed (SD2 has no such case)
			const FSD2CsEntry* E = EntryOf(P);
			if (E && Available(*E))
			{
				Sounds.Add(ESD2MenuSound::Select);
				P.State = Rules.Step == ESD2SelectStep::Specials ? FSD2CsPanel::StartRow : Rules.Step == ESD2SelectStep::EntryNumber ? FSD2CsPanel::Entry : FSD2CsPanel::Decided;
				P.Lock = Look->WaitFrames;
			}
		}
		else if (Pr & SD2Pad::Triangle)
		{
			Sounds.Add(ESD2MenuSound::Back);
			if (P.Prev >= 0)
			{
				// FUN_800b2b2c: this panel empties; the previous one gets the pad back in its list, cursor kept
				CurIndex[P.Slot] = -1;
				P.State = FSD2CsPanel::Empty;
				P.bDecision = false;
				P.bDim = false;
				Activate(Panels[P.Prev], P.Pad);
				P.bActive = false;
			}
			// (without one the screen's cancel test leaves the screen)
		}
		if (bMoved)
		{
			CurIndex[P.Slot] = P.Index;
		}
		break;
	}
	case FSD2CsPanel::StartRow:                            // FUN_800b2438
	case FSD2CsPanel::MaxRow:                              // FUN_800b25c8
	{
		const bool bStart = P.State == FSD2CsPanel::StartRow;
		int32& V = bStart ? P.Start : P.Max;
		if (!(H & (SD2Pad::Up | SD2Pad::Down)))
		{
			if (Pr & SD2Pad::Right)
			{
				if (++V < 6) Sounds.Add(ESD2MenuSound::Move); else V = 5;
			}
			if (Pr & SD2Pad::Left)
			{
				if (--V < 0) V = 0; else Sounds.Add(ESD2MenuSound::Move);
			}
			if (P.Start > P.Max && !SD2::HasOriginalFaults())
			{
				(bStart ? P.Max : P.Start) = V;                  // he can't start with more than he can have: the other one follows
			}
		}
		if (!(H & (SD2Pad::Right | SD2Pad::Left)))
		{
			const uint16 Fwd = bStart ? uint16(SD2Pad::Down | SD2Pad::Cross) : uint16(SD2Pad::Cross);
			const uint16 Back = bStart ? uint16(SD2Pad::Triangle) : uint16(SD2Pad::Up | SD2Pad::Triangle);
			if (Pr & Fwd)
			{
				Sounds.Add(ESD2MenuSound::Select);
				P.Lock = Look->WaitFrames;
				P.State = bStart ? FSD2CsPanel::MaxRow : FSD2CsPanel::Decided;
				if (!bStart)
				{
					P.Decision = Look->DecisionFrames;
				}
			}
			else if (Pr & Back)
			{
				Sounds.Add(ESD2MenuSound::Back);
				P.LastPressed = 0;
				P.Lock = Look->WaitFrames;
				P.State -= 1;
			}
		}
		break;
	}
	case FSD2CsPanel::Entry:                               // FUN_800b2780
	{
		if (!(H & (SD2Pad::Up | SD2Pad::Down)))
		{
			for (const TPair<uint16, int32> Way : { TPair<uint16, int32>(SD2Pad::Right, 1), TPair<uint16, int32>(SD2Pad::Left, -1) })
			{
				if (Pr & Way.Key)
				{
					NextEntry(P, Way.Value);
					Sounds.Add(ESD2MenuSound::Move);
				}
			}
		}
		if (!(H & (SD2Pad::Right | SD2Pad::Left)))
		{
			if (Pr & SD2Pad::Cross)
			{
				Sounds.Add(ESD2MenuSound::Select);
				P.Decision = Look->DecisionFrames;
				P.Lock = Look->WaitFrames;
				P.State = FSD2CsPanel::Decided;
			}
			else if (Pr & SD2Pad::Triangle)
			{
				// (SD2 keeps the press here: with three or four panels the cancel test sees it and leaves the screen)
				Sounds.Add(ESD2MenuSound::Back);
				P.Lock = Look->WaitFrames;
				P.State = FSD2CsPanel::List;
			}
		}
		break;
	}
	case FSD2CsPanel::Decided:                             // DECISION! (FUN_800b2edc + the dimming)
	{
		if (P.Decision != 0)
		{
			const int32 T = --P.Decision;
			const TArray<int32>& Bounce = Look->DecisionBounce;
			P.DecisionOff = Bounce.IsValidIndex(T) ? Bounce[T] : (T - Bounce.Num()) * Look->DecisionSpeed;
			P.bDecision = true;
		}
		if (Pr & SD2Pad::Triangle)
		{
			Sounds.Add(ESD2MenuSound::Back);
			TakeBack(P);
			P.Decision = Look->DecisionFrames;
			P.LastPressed = 0;
			break;
		}
		if (P.Decision == Look->DarkFrames)
		{
			P.bDim = true;                                         // labels and portrait to the dim colours
		}
		if (P.Decision == 0)
		{
			// (a match that asks nothing doesn't set the timer again: a wrestler picked a second time is done at once)
			P.State = FSD2CsPanel::Done;
		}
		break;
	}
	case FSD2CsPanel::Done:                                // hand the pad to the next panel, or wait for the others
	{
		P.bStored = true;
		P.StoredStart = P.Start;
		P.StoredMax = P.Max;
		if (P.Next >= 0)
		{
			Activate(Panels[P.Next], P.Pad);
			P.bActive = false;
		}
		else if (Pr & SD2Pad::Triangle)
		{
			if (Look->bTakingBackIsHeard)
			{
				Sounds.Add(ESD2MenuSound::Back);
			}
			TakeBack(P);
			if (Rules.Step != ESD2SelectStep::Specials)
			{
				P.Decision = Look->DecisionFrames;
			}
			P.LastPressed = 0;
		}
		break;
	}
	default:
		break;
	}
}

void FSD2CharSelect::UpdatePanels()
{
	for (FSD2CsPanel& P : Panels)
	{
		if (P.bUsed)
		{
			UpdatePanel(P);
		}
	}
}

bool FSD2CharSelect::HasMustInclude() const
{
	return Rules.MustInclude < 0 || Algo::AnyOf(Panels, [this](const FSD2CsPanel& P)
	{
		const FSD2CsEntry* E = EntryOf(P);
		return E && E->CharId == Rules.MustInclude;
	});
}

void FSD2CharSelect::WatchPads(TConstArrayView<uint16> Held)
{
	for (int32 i = 0; i < UE_ARRAY_COUNT(Pads); ++i)
	{
		Pads[i].Read(Held.IsValidIndex(i) ? Held[i] : 0);
	}
}

void FSD2CharSelect::Tick(TConstArrayView<uint16> Held)
{
	Sounds.Reset();

	Bg.Update((*Art)->Background);

	switch (Phase)
	{
	case EPhase::Intro:
	case EPhase::Outro:
	{
		// FUN_800b2a74 / FUN_800b2ad0: the left panels from the right, the right ones from the left. The pads are not read:
		// what is pressed meanwhile and kept is a new press in the first frame behind it
		const int32 Dir = Phase == EPhase::Intro ? -Look->SlideSpeed : Look->SlideSpeed;
		for (FSD2CsPanel& P : Panels)
		{
			P.X += (P.Slot & 1) ? -Dir : Dir;
			P.Lock = Look->WaitFrames;
		}
		UpdatePanels();
		if (++PhaseFrame >= Look->SlideFrames)
		{
			Phase = Phase == EPhase::Intro ? EPhase::Main : EPhase::Finished;
			PhaseFrame = 0;
		}
		break;
	}
	case EPhase::Main:
	{
		// FUN_800b4388 / FUN_800b558c: the tests see last frame's states; this frame still updates and draws, then the
		// screen leaves
		WatchPads(Held);
		++PhaseFrame;
		if (bBox)
		{
			if (Box.IsOpen())
			{
				Box.Tick(Pads[0].Edge(), Sounds);
				for (FSD2CsPanel& P : Panels)
				{
					++P.Frame;                                      // (0x8010D7AC: nothing else moves behind the box)
				}
				break;
			}
			bBox = false;
			TakeBackLast();
			UpdatePanels();
			break;
		}
		const FSD2CsPanel& C = Panels[CancelPanel];
		const uint16 Pressed = IsMulti() ? C.LastPressed : Pads[0].EdgeRepeat();
		if ((Pressed & SD2Pad::Triangle) && C.State == FSD2CsPanel::List)
		{
			Result = EResult::Cancelled;
		}
		if (Algo::AllOf(Panels, [](const FSD2CsPanel& P) { return !P.bUsed || P.State == FSD2CsPanel::Done; }))
		{
			if (HasMustInclude())
			{
				Result = EResult::Done;
			}
			else
			{
				Result = EResult::None;
				Sounds.Add(ESD2MenuSound::Toggle);
				bBox = Box.Open((*Art)->MessageBox, Look->ChampionMissing, Sounds);
				if (bBox)
				{
					Box.Tick(0, Sounds);
					for (FSD2CsPanel& P : Panels)
					{
						++P.Frame;
					}
					break;
				}
				TakeBackLast();
			}
		}
		UpdatePanels();
		if (Result != EResult::None)
		{
			Phase = EPhase::Outro;
			PhaseFrame = 0;
		}
		break;
	}
	case EPhase::Finished:
		break;
	}
}

void FSD2CharSelect::TakeBackLast()
{
	// the last panel of player 1 (FUN_800b297c)
	FSD2CsPanel* P = &Panels[CancelPanel];
	while (P->Next >= 0)
	{
		P = &Panels[P->Next];
	}
	if (P->State == FSD2CsPanel::Decided || P->State == FSD2CsPanel::Done)
	{
		TakeBack(*P);
	}
}

FString FSD2CharSelect::DebugState() const
{
	static const TCHAR* PhaseNames[] = { TEXT("Intro"), TEXT("Main"), TEXT("Outro"), TEXT("Finished") };
	FString S = FString::Printf(TEXT("phase=%s result=%d"), PhaseNames[int32(Phase)], int32(Result));
	for (const FSD2CsPanel& P : Panels)
	{
		if (!P.bUsed)
		{
			continue;
		}
		const FSD2CsEntry* E = EntryOf(P);
		S += FString::Printf(TEXT(" | p%d state=%d idx=%d char=%d '%s' row=%s start=%d max=%d x=%d lock=%d dec=%d"),
			P.Slot, P.State, P.Index, E ? E->CharId : -1, E ? *E->Name : TEXT(""), E ? *GetNameSafe(E->Wrestler) : TEXT("-"),
			P.Start, P.Max, P.X, P.Lock, P.Decision);
		if (IsMulti())
		{
			S += FString::Printf(TEXT(" y=%d pad=%d tag=%d act=%d next=%d prev=%d"), P.Y, P.Pad, P.Tag, P.bActive ? 1 : 0, P.Next, P.Prev);
		}
		if (Rules.Step == ESD2SelectStep::EntryNumber)
		{
			S += FString::Printf(TEXT(" entry=%d"), P.EntryNumber);
		}
	}
	return bBox ? S + TEXT(" | ") + Box.DebugState() : S;
}

// ================================================================================================================ picture

/** FUN_800b0f44: a line, a core of three pixels and what shines behind it (Glow pixels to both sides), both half transparent */
static void SD2SelectLine(FSD2MenuCanvas& C, const FSD2SelectDepths& Z, const FSD2SelectLine& Line, FIntPoint From, const FColor& Colour, const FColor& GlowColour, int32 Glow)
{
	const FIntPoint P = From + Line.Start;
	const int32 Length = Line.Length + 1, Wide = 2 * Glow + 3;
	const FIntPoint Core = Line.bDown ? FIntPoint(3, Length) : FIntPoint(Length, 3);
	const FIntPoint Shine = Line.bDown ? FIntPoint(Wide, Length + 3) : FIntPoint(Length + 3, Wide);
	const FIntPoint CoreAt = Line.bDown ? P - FIntPoint(1, 0) : P - FIntPoint(0, 1);
	const FIntPoint ShineAt = Line.bDown ? P - FIntPoint(Glow + 1, 2) : P - FIntPoint(2, Glow + 1);
	C.Rect(CoreAt.X, CoreAt.Y, Core.X, Core.Y, Word(Colour, Semi), Z.Lines);
	if (Glow > 0)
	{
		C.Rect(ShineAt.X, ShineAt.Y, Shine.X, Shine.Y, Word(GlowColour, Semi), Z.LineGlow);
	}
}

void FSD2CharSelect::DrawPanel(FSD2MenuCanvas& C, const FSD2CsPanel& P, const FSD2SelectPanel& Panel) const
{
	const FSD2SelectColours& Mine = Look->Players[P.Slot];
	const FIntPoint At(P.X, P.Y);
	const uint32 Label = Word(P.bDim ? Mine.DoneColour : Mine.Colour);
	const bool bDone = P.State == FSD2CsPanel::Done;
	const uint32 Text = Word(bDone ? Look->DoneColour : Look->TextColour);
	const FSD2CsEntry* E = EntryOf(P);
	auto Sprite = [&C, At](UTexture2D* Picture, FIntPoint Place, uint32 Colour, int32 Z)
	{
		// (what a panel doesn't show is outside on the right)
		if (At.X + Place.X < ScreenWidth)
		{
			C.Sprite(Picture, At.X + Place.X, At.Y + Place.Y, Colour, Z);
		}
	};

	// frame (FUN_800b3100 / FUN_800b4c58): one while the list is up, one behind it; the boxes of START and MAX
	for (const FSD2SelectLine& L : P.State <= FSD2CsPanel::List ? Panel.ListFrame : Panel.Frame)
	{
		SD2SelectLine(C, Look->Depths, L, At, Mine.LineColour, Mine.LineGlowColour, Panel.LineGlow);
	}
	for (int32 Row = 0; Row < 2; ++Row)
	{
		for (const FSD2SelectLine& L : Panel.Box)
		{
			SD2SelectLine(C, Look->Depths, L, At + FIntPoint(0, Panel.BoxStep * Row), Mine.LineColour, Mine.LineGlowColour, Panel.LineGlow);
		}
	}

	// labels (FUN_800b1670): 1P..4P / COM, START, MAX, SPECIAL MOVE
	const bool bComputer = P.Tag == FSD2CsPlace::Computer;
	Sprite(bComputer ? Panel.ComputerTag : Panel.PlayerTags.IsValidIndex(P.Tag) ? Panel.PlayerTags[P.Tag] : nullptr,
		bComputer ? Panel.ComputerTagPlace : Panel.PlayerTagPlace, Label | Semi, Panel.TagDepth);
	Sprite(Look->StartLabel, Panel.StartLabel, Label | Semi, Look->Depths.Labels);
	Sprite(Look->MaxLabel, Panel.MaxLabel, Label | Semi, Look->Depths.Labels);
	Sprite(Look->SpecialLabel, Panel.SpecialLabel, Label | Semi, Look->Depths.Labels);

	// the stored specials
	for (int32 Row = 0; Row < 2; ++Row)
	{
		for (int32 k = (Row == 0 ? P.Start : P.Max) - 1; k >= 0; --k)
		{
			const FIntPoint Orb = At + Panel.Orbs + FIntPoint(Panel.OrbStep.X * k, Panel.OrbStep.Y * Row);
			C.Sprite(Look->OrbGlow, Orb.X - Look->OrbGlowMargin, Orb.Y - Look->OrbGlowMargin, Word(Look->OrbGlowColour, Semi), Look->Depths.OrbGlow);
			C.Sprite(Look->Orb, Orb.X, Orb.Y, Text, Look->Depths.Labels);
		}
	}

	// the arrows of what is being chosen (FUN_800b2f94), pulsing, and the lit label of START / MAX
	const bool bList = P.State == FSD2CsPanel::List;
	const FSD2SelectArrows* Arrows = bList ? &Panel.ListArrows : P.State == FSD2CsPanel::StartRow ? &Panel.StartArrows : P.State == FSD2CsPanel::MaxRow ? &Panel.MaxArrows
		: P.State == FSD2CsPanel::Entry ? &Panel.EntryArrows : nullptr;
	if (Arrows)
	{
		const uint32 Colour = PulseUp(Mine.Colour, P.Frame);
		C.Sprite(bList ? Look->ArrowUp : Look->ArrowLeft, At.X + Arrows->Back.X, At.Y + Arrows->Back.Y, Colour, Look->Depths.Labels);
		C.Sprite(bList ? Look->ArrowDown : Look->ArrowRight, At.X + Arrows->On.X, At.Y + Arrows->On.Y, Colour, Look->Depths.Labels);
	}
	if (P.State == FSD2CsPanel::StartRow)
	{
		Sprite(Look->StartLabelLit, Panel.StartLabelLit, Plain, Look->Depths.Labels);
	}
	else if (P.State == FSD2CsPanel::MaxRow)
	{
		Sprite(Look->MaxLabelLit, Panel.MaxLabelLit, Plain, Look->Depths.Labels);
	}
	if (P.State == FSD2CsPanel::Empty || !E)
	{
		return;
	}

	// the portrait, the special move. Port: a wrestler who can't be chosen has the portrait of a panel that is done
	C.Quad(Art->Load(E->Wrestler->Portrait), At.X + Panel.Portrait.X, At.Y + Panel.Portrait.Y, Look->PortraitSize.X, Look->PortraitSize.Y,
		P.bDim || !Available(*E) ? Word(Look->PortraitDoneColour) : Full, Look->Depths.Portrait);
	C.Text(Look->TextFont, E->Special, At.X + Panel.SpecialText.X, At.Y + Panel.SpecialText.Y, Text, Look->Depths.Texts);

	if (bList)
	{
		// the list (FUN_800b32e4, FUN_800b4dbc); champions in the panel's colour. A list that begins behind the cursor is a row
		// shorter when there are not more men than rows. Port: who can't be chosen is as dark as a panel that is done
		const int32 NumOnly = Algo::CountIf(Rules.Only, [this](int32 Man) { return !Rules.Away.Contains(Man); });
		const TArray<int32> Rows = ListRows(P, Panel.ListBefore, Panel.ListRows - (Panel.ListBefore < 0 && NumOnly > 0 && NumOnly <= Panel.ListRows ? 1 : 0));
		for (int32 r = 0; r < Rows.Num(); ++r)
		{
			const FSD2CsEntry& R = Entries[Rows[r]];
			const bool bCursor = r == Panel.ListBefore;
			const FColor& Colour = !Available(R) ? Look->DoneColour : R.bChampion ? Mine.Colour : bCursor ? Look->ListCursorColour : Look->ListColour;
			C.Text(Look->ListFont, R.Name, At.X + Panel.List.X, At.Y + Panel.List.Y + Panel.ListStep * r, Word(Colour), bCursor ? Look->Depths.Texts : Look->Depths.List);
		}
	}
	else if (Rules.Step == ESD2SelectStep::EntryNumber)
	{
		// the number he comes in with: 1st, 2nd, 3rd, 4th ..., ?? while it is to be drawn
		const int32 Number = P.EntryNumber, Last = (Number / 10) % 10 == 1 ? 0 : Number % 10;
		const TCHAR* Ending = Last == 1 ? TEXT("st") : Last == 2 ? TEXT("nd") : Last == 3 ? TEXT("rd") : TEXT("th");
		Sprite(Look->EntryLabel, Panel.EntryLabel, Plain, Look->Depths.Labels);
		C.Text(Look->NumberFont, Number > 0 ? FString::FromInt(Number) + Ending : FString(TEXT("??")), At.X + Panel.EntryText.X, At.Y + Panel.EntryText.Y, Text, Look->Depths.Texts);
	}
	else
	{
		const bool bKnown = E->Feet > 0 || E->Lbs > 0;
		Sprite(Look->HeightLabel, Panel.HeightLabel, Label, Look->Depths.Labels);
		Sprite(Look->WeightLabel, Panel.WeightLabel, Label, Look->Depths.Labels);
		C.Text(Look->NumberFont, bKnown ? FString::Printf(TEXT("%d'%02d\""), E->Feet, E->Inches) : FString(TEXT("???")), At.X + Panel.HeightText.X, At.Y + Panel.HeightText.Y, Text, Look->Depths.Texts);
		C.Text(Look->NumberFont, bKnown ? FString::Printf(TEXT("%03d"), E->Lbs) : FString(TEXT("???")), At.X + Panel.WeightText.X, At.Y + Panel.WeightText.Y, Text, Look->Depths.Texts);
	}
	C.Text(Look->TextFont, E->Name, At.X + Panel.Name.X - (Panel.bNameEndsThere ? WidthOf(Look->TextFont, E->Name) : 0), At.Y + Panel.Name.Y,
		Word(bDone ? Look->DoneColour : E->bChampion ? Mine.Colour : Look->NameColour), Look->Depths.Texts);

	// DECISION! slides in and bounces (FUN_800b2edc)
	if (P.bDecision && P.State >= FSD2CsPanel::Decided)
	{
		Sprite(Look->Decision, Panel.Decision - FIntPoint((P.Slot & 1) ? -P.DecisionOff : P.DecisionOff, 0), Word(Look->DecisionColour), Look->Depths.Texts);
	}
}

void FSD2CharSelect::DrawHeader(FSD2MenuCanvas& C, const FSD2SelectPanel& Panel) const
{
	// FUN_800b4754 / FUN_800b5e58 / FUN_800b6958: the dark areas behind the lists (they come and go with their panels; none
	// with one wrestler, the lower one only with four), the line, then FUN_800b47d0: the match type and who plays
	auto Backing = [&](int32 i, const FSD2SelectBacking& B) { C.Rect(Panels[i].X + B.Corner.X, B.Corner.Y, B.Size.X, B.Size.Y, Semi, Look->Depths.Backings); };
	if (SD2::HasOriginalFaults())
	{
		for (const FSD2SelectBacking& B : Panel.Backings)
		{
			if (NumPanels != 1 && (B.Panel == 0 || NumPanels != 3))
			{
				Backing(B.Panel, B);
			}
		}
	}
	else
	{
		// (SD2 forgets the lists beside those)
		for (int32 i = 0; i < NumPanels; ++i)
		{
			if (const int32 b = Panel.Backings.FindLastByPredicate([i](const FSD2SelectBacking& B) { return B.Panel <= i; }); b != INDEX_NONE)
			{
				Backing(i, Panel.Backings[b]);
			}
		}
	}
	C.Rect(0, Look->LineHeight - 1, ScreenWidth + 1, 3, Word(Look->LineColour, Look->bLineIsHalfTransparent ? Semi : 0), Look->Depths.Lines);
	C.Text(Look->Title, HeaderTitle);
	C.TextAt(Look->WhoPlays, HeaderPlayers, FMath::Min(Look->WhoPlays.Place.X, ScreenWidth - Look->WhoPlaysMargin - WidthOf(Look->WhoPlays.Font, HeaderPlayers)));
}

void FSD2CharSelect::Draw(FSD2MenuCanvas& C) const
{
	const FSD2SelectPanel& Panel = IsMulti() ? Look->SmallPanel : Look->Panel;
	Bg.Draw((*Art)->Background, C);
	for (const FSD2CsPanel& P : Panels)
	{
		if (P.bUsed)
		{
			DrawPanel(C, P, Panel);
		}
	}
	if (const FSD2MenuBox* Message = GetBox())
	{
		Message->Draw(C);                                   // a message: the screen's own drawing stops, its objects stay
	}
	else
	{
		DrawHeader(C, Panel);
	}
	C.Sprite(HeaderPicture, Look->PicturePlace.X, Look->PicturePlace.Y, Plain, Look->Depths.Labels);
}

// ================================================================================================================ widget

USD2CharacterSelectWidget::USD2CharacterSelectWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void USD2CharacterSelectWidget::PlaySounds()
{
	for (const ESD2MenuSound Id : Model.Sounds)
	{
		PlayMenuSound(Id);
	}
}

void USD2CharacterSelectWidget::Begin(const TArray<FSD2CsPlace>& Places, const FSD2CsRules& Rules, const FSD2Rankings& Rankings)
{
	if (LoadArt() && Model.Load(Art, Art->Select))
	{
		Model.Begin(Places, Rules, Rankings);
		PlaySounds();
	}
}

void USD2CharacterSelectWidget::GameFrame(TConstArrayView<uint16> Pads)
{
	if (Model.Look)
	{
		Model.Tick(Pads);
		PlaySounds();
	}
}

void USD2CharacterSelectWidget::SetHeader(const FString& Title, const FString& Label1, const FString& Label2, const TSoftObjectPtr<UTexture2D>& Picture)
{
	Model.SetHeader(Title, Label1 + Label2, Art.Load(Picture));
}

FString USD2CharacterSelectWidget::DumpPrims() const
{
	FSD2MenuCanvas C;
	if (Model.Look)
	{
		Model.Draw(C);
	}
	return Describe(C);
}

void USD2CharacterSelectWidget::BuildPrims(TArray<FSD2PsxPrim>& Out) const
{
	if (Model.Look)
	{
		FSD2MenuCanvas C;
		Model.Draw(C);
		AddFrame(Out, C);
	}
}
