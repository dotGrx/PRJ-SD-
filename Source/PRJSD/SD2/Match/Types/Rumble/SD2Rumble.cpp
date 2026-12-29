// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Match/Types/Rumble/SD2Rumble.h"
#include "SD2/Core/SD2Rng.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/Data/SD2RosterData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Match/SD2MatchSetup.h"
#include "SD2/Match/Types/Rumble/SD2RumbleFeature.h"
#include "SD2/Wrestler/SD2Fighter.h"

// ---------------------------------------------------------------------------------------------- who comes when

void FSD2RumbleDraw::Draw(const USD2MatchTypeData& InType, TArray<FSD2MatchEntrant>& Places, FSD2Rng& Rng)
{
	const USD2RosterData* Roster = USD2GameData::GetRoster();
	Draw(InType, Places, Rng, [Roster](const USD2WrestlerData& W) { return Roster->CanBePicked(&W); });
}

void FSD2RumbleDraw::Draw(const USD2MatchTypeData& InType, TArray<FSD2MatchEntrant>& Places, FSD2Rng& Rng,
	TFunctionRef<bool(const USD2WrestlerData&)> MayTakePart)
{
	Reset();
	const USD2RumbleFeature* Feature = InType.FindFeature<USD2RumbleFeature>();
	const USD2RosterData* Roster = USD2GameData::GetRoster();
	if (!Feature || !Roster)
	{
		UE_LOG(LogTemp, Error, TEXT("SD2: %s can't be drawn, it is no royal rumble"), *InType.GetName());
		return;
	}
	Type = &InType;
	const int32 NumMen = FMath::Max(Feature->Entrants, Places.Num());
	Order.SetNum(NumMen);
	PlayersMen.SetNum(SD2::NumPads);

	// the men on the places first
	for (int32 i = 0; i < Places.Num(); ++i)
	{
		FSD2MatchEntrant& P = Places[i];
		const USD2WrestlerData* Man = P.Wrestler.LoadSynchronous();
		if (Man && PlayersMen.IsValidIndex(P.PadSlot))
		{
			PlayersMen[P.PadSlot] = Man;
		}
		if (!Man || P.EntryNumber < 0)
		{
			continue;
		}
		if (P.EntryNumber == 0)
		{
			int32 n = Rng.Next() % NumMen;
			while (Order[n])
			{
				n = Rng.Next() % NumMen;
			}
			Order[n] = Man;
		}
		else if (P.EntryNumber <= Places.Num())
		{
			P.EntryNumber = i + 1;                                   // whoever starts keeps his place
			Order[i] = Man;
		}
		else
		{
			Order[FMath::Min(P.EntryNumber, NumMen) - 1] = Man;       // (even if a drawn one is there already)
		}
	}

	// then the others, from the last number to the first, out of everybody who may take part
	TArray<const USD2WrestlerData*> ByNumber;
	for (int32 n = 0; n < Roster->GetNumNumbers(); ++n)
	{
		const int32 Number = Roster->GetNumber(n);
		const USD2WrestlerData* W = Roster->FindByNumber(Number);
		ByNumber.SetNumZeroed(FMath::Max(ByNumber.Num(), Number + 1));
		ByNumber[Number] = W && MayTakePart(*W) ? W : nullptr;
	}
	// (the random numbers come again after 256: who has not been drawn by then never is)
	for (int32 Tries = 0; Tries < 256 && ByNumber.Num() > 0; ++Tries)
	{
		const USD2WrestlerData* W = ByNumber[Rng.Next() % ByNumber.Num()];
		const int32 Free = Order.FindLast(nullptr);
		if (W && Free == INDEX_NONE)
		{
			break;                                                   // (SD2 sees that all are there when it has drawn one more)
		}
		if (W && !Order.Contains(W))
		{
			Order[Free] = W;
			Tries = 0;
		}
	}
	Order.Remove(nullptr);                                           // (the roster may have fewer wrestlers than there are numbers)

	// the places are those of the men who start; a player who comes in later has nobody yet
	for (int32 i = 0; i < Places.Num(); ++i)
	{
		FSD2MatchEntrant& P = Places[i];
		const USD2WrestlerData* Man = Order.IsValidIndex(i) ? Order[i].Get() : nullptr;
		P.Wrestler = const_cast<USD2WrestlerData*>(Man);
		P.PadSlot = PadOf(Man);
		P.Role = ESD2MatchRole::Wrestler;
		P.Team = i;
		P.TitleFlags = 0;
		P.StartStock = InType.StartSpecials;
		P.MaxStock = InType.MaxSpecials;
	}
}

void FSD2RumbleDraw::TakeBack(TArray<FSD2MatchEntrant>& Places) const
{
	for (int32 i = 0; i < Places.Num(); ++i)
	{
		const USD2WrestlerData* Man = PlayersMen.IsValidIndex(i) ? PlayersMen[i].Get() : nullptr;
		Places[i].PadSlot = Man ? i : INDEX_NONE;
		if (Man)
		{
			Places[i].Wrestler = const_cast<USD2WrestlerData*>(Man);
		}
	}
}

FString FSD2RumbleDraw::Describe() const
{
	return FString::JoinBy(Order, TEXT(", "), [this](const TObjectPtr<const USD2WrestlerData>& W)
	{
		const int32 Pad = PadOf(W);
		return Pad >= 0 ? FString::Printf(TEXT("%s (pad %d)"), *GetNameSafe(W), Pad) : GetNameSafe(W);
	});
}

// ---------------------------------------------------------------------------------------------- while it runs

void FSD2Rumble::Begin(int32 InStarters, int32 InToCome)
{
	Starters = InStarters;
	ToCome = FMath::Max(0, InToCome);
	CameIn = 0;
	Countdown = -1;
	Place = 0;
	FMemory::Memzero(Cursors);
	Shown = Next = FPicture();
	Shown.Entrant = Starters;
}

FSD2Fighter* FSD2Rumble::TakePad(TConstArrayView<FSD2Fighter*> Men, TArrayView<int32> PadOfPlace, int32 Place, int32 Pad)
{
	FSD2Fighter* Man = Men[Place];
	for (int32 i = 0; i < Men.Num() && Man->PadIndex != Pad; ++i)
	{
		if (Men[i] && Men[i]->PadIndex == Pad)
		{
			Swap(Man->PadIndex, Men[i]->PadIndex);                   // W+0xAB
			if (PadOfPlace.IsValidIndex(Place) && PadOfPlace.IsValidIndex(i))
			{
				Swap(PadOfPlace[Place], PadOfPlace[i]);              // setup +3: the next man on this place gets it
			}
			return Men[i];
		}
	}
	return nullptr;
}

void FSD2Rumble::GiveToPlayer(TConstArrayView<FSD2Fighter*> Men, TArrayView<int32> PadOfPlace, int32 Place, int32 Pad)
{
	Men[Place]->bHuman = true;
	if (FSD2Fighter* Other = TakePad(Men, PadOfPlace, Place, Pad))
	{
		Other->bHuman = false;
	}
}

void FSD2Rumble::TickPlayers(TConstArrayView<FSD2Fighter*> Men, const FSD2MatchPads& Pads, TArrayView<int32> PadOfPlace)
{
	for (int32 Pad = 0; Pad < SD2::NumPads; ++Pad)
	{
		// the plates stand two and two; the cursor goes on every frame the button is held (0x80010298)
		int32& Cursor = Cursors[Pad];
		const int32 Row = Cursor / 2, Column = Cursor % 2;
		const uint16 Held = Pads.GetPlayersHeld(Pad);
		if (Held & SD2Pad::Down)
		{
			Cursor += 2 * (1 - Row);
		}
		else if (Held & SD2Pad::Left)
		{
			Cursor -= Column;
		}
		else if (Held & SD2Pad::Up)
		{
			Cursor -= 2 * Row;
		}
		else if (Held & SD2Pad::Right)
		{
			Cursor += 1 - Column;
		}
		// but whoever has a man stays with him
		for (int32 i = 0; i < Men.Num(); ++i)
		{
			if (Men[i] && Men[i]->bHuman && Men[i]->PadIndex == Pad)
			{
				Cursor = i;
			}
		}
		FSD2Fighter* Man = Men.IsValidIndex(Cursor) ? Men[Cursor] : nullptr;
		if (Man && !Man->bHuman && Man->EntryTimer == 0 && (Pads.GetPlayersPressed(Pad) & SD2Pad::Select))
		{
			Man->bHuman = true;
			TakePad(Men, PadOfPlace, Cursor, Pad);
		}
	}
}

bool FSD2Rumble::TickCountdown(const USD2RumbleFeature& Feature, TArray<int32>& ThrownOut, FSD2Rng& Rng)
{
	constexpr int32 Second = 30;
	Shown = Next;
	Shown.Entrant = Starters + CameIn;
	Next = FPicture();
	if (Countdown < 0)
	{
		if (ThrownOut.Num() > 0 && IsMoreToCome())
		{
			Countdown = (Feature.CountsFrom + 1) * Second - 1;
			Place = ThrownOut[0];
			ThrownOut.RemoveAt(0);
		}
		return false;
	}
	if (Countdown == 0)
	{
		Countdown = -1;
		++CameIn;
		return true;
	}
	auto Play = [this](int32 Sound, int32 Volume)
	{
		if (OnSound)
		{
			OnSound(Sound, Volume);
		}
	};
	Next.Count = Countdown / Second;
	for (const FSD2TimedSound& S : Feature.Sounds)
	{
		if (S.Frame == Countdown)
		{
			Play(S.Sound, S.Volume);
		}
	}
	if (Countdown % Second == Second - 1)
	{
		// (a number is drawn for the last one too)
		const int32 Louder = Rng.Next() * Feature.CountVolumeByChance / 256;
		Play(Feature.CountSound.Sound, Next.Count == 0 ? Feature.LastCountVolume : Feature.CountSound.Volume + Louder);
	}
	if (Countdown == Feature.MusicFadesAt && OnFadeMusic)
	{
		OnFadeMusic();
	}
	--Countdown;
	Next.bLoading = Countdown < Feature.LoadingFrames;
	return false;
}
