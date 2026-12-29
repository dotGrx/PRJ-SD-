// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Match/Types/Continuous/SD2ContinuousMatch.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Match/Types/Continuous/SD2ContinuousFeatures.h"
#include "SD2/Match/SD2Match.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Core/SD2Rng.h"
#include "SD2/Motion/SD2MotionPlayer.h"
#include "SD2/Wrestler/SD2Locomotion.h"

void FSD2ContinuousMatch::Eliminate(FSD2ContinuousMatch* Match, FSD2Fighter& F, const TArray<FSD2Fighter*>& Fighters, const FSD2MatchRules& Rules)
{
	// FUN_8004F1B0 (not B8): A6 = 4; in a gauntlet his stun ends too (he gets up at once); FUN_8004DF30: everybody looks for a target
	// again (nobody may go for him now); then the message over the running match and one more win / elimination on the first counter
	F.MatchRole = SD2Role::Beaten;
	if (Rules.bSlobber)
	{
		F.Stun = 0;
	}
	for (FSD2Fighter* G : Fighters)
	{
		if (G)
		{
			G->ResolveTarget();
		}
	}
	if (Match && (Rules.bSlobber || Rules.bElimination))
	{
		Match->Msg = 0;
		++Match->Falls[0];
		Match->Kind = F.Decided == SD2Defeat::GaveUp ? ESD2MatchResult::Submission : F.Decided == SD2Defeat::Pinned ? ESD2MatchResult::Pinfall : ESD2MatchResult::KnockOut;
	}
}

void FSD2ContinuousMatch::TickMessage()
{
	bMessageShown = Msg >= 1;
	if (Msg < 0)
	{
		return;
	}
	const USD2MatchEndData* Data = USD2GameData::GetMatchEnd();
	const FSD2ResultMessage* M = Data ? Data->Find(Kind) : nullptr;
	auto Play = [&](int32 Frame)
	{
		for (int32 i = 0; M && OnSound && i < M->SoundsDuringMatch.Num(); ++i)
		{
			const FSD2TimedSound& S = M->SoundsDuringMatch[i];
			if (S.Frame == Frame)
			{
				OnSound(S.Sound, S.Volume);
			}
		}
	};
	if (Msg == 0)
	{
		Play(0);
	}
	++Msg;
	if (M && Msg <= Data->FramesDuringMatch && Loading == 0)
	{
		Play(Msg);
	}
	else
	{
		Msg = -1;                                                // (NOW LOADING cuts it)
	}
}

TConstArrayView<FSD2HudPicture> FSD2ContinuousMatch::GetPictures() const
{
	const USD2MatchEndData* Data = bMessageShown ? USD2GameData::GetMatchEnd() : nullptr;
	const FSD2ResultMessage* M = Data ? Data->Find(Kind) : nullptr;
	return M ? TConstArrayView<FSD2HudPicture>(M->Pictures) : TConstArrayView<FSD2HudPicture>();
}

int32 FSD2ContinuousMatch::FallsLeader() const
{
	// FUN_800196C8: the first slot with the most falls; -1 when another slot has as many
	int32 Best = 0, Ties = 0, Slot = 0;
	for (int32 i = 0; i < 4; ++i)
	{
		const int32 V = Falls[i];
		if (i == 0 || V > Best)
		{
			Best = V;
			Ties = 0;
			Slot = i;
		}
		else if (V == Best)
		{
			++Ties;
		}
	}
	return Ties < 1 ? Slot : -1;
}

bool FSD2ContinuousMatch::ScoreFall(FSD2Referee& Ref, const TArray<FSD2Fighter*>& Fighters, const FSD2MatchRules& Rules)
{
	// FUN_800199CC, CB without CC: 0x8008BDA4 = the result, the message from frame 0; BF: the winner's fall (not for a
	// double count-out, 7); else CA: the winner holds the title (every other slot 0); the result back to 0, every A7 0
	const ESD2MatchResult R = Ref.Result;
	if (R == ESD2MatchResult::None || R == ESD2MatchResult::TimeUp)
	{
		return false;
	}
	Kind = R;
	Msg = 0;
	const int32 B0 = Ref.Winner;
	if (Rules.bFallsScore)
	{
		if (R != ESD2MatchResult::DoubleCountOut && B0 >= 0 && B0 < 4)
		{
			++Falls[B0];
		}
	}
	else if (Rules.bTitleHolder)
	{
		FMemory::Memzero(Falls);
		if (B0 >= 0 && B0 < 4)
		{
			Falls[B0] = 1;
		}
	}
	Ref.Result = ESD2MatchResult::None;
	Ref.Winner = Ref.Loser = -1;
	for (FSD2Fighter* F : Fighters)
	{
		if (F)
		{
			F->Decided = SD2Defeat::None;                         // A7 (A8 stays)
		}
	}
	return true;
}

bool FSD2ContinuousMatch::TickLoading(const FSD2Fighter* Opponent)
{
	// FUN_800199CC under CC: (W[1]+0xA4 & 0xFFFF00) == 0x40100 -> 0x80080E48 = 3; 2 and 1 draw NOW LOADING; 1 -> 0 loads
	bLoadingShown = Loading == 1 || Loading == 2;
	if (Loading == 0)
	{
		if (Opponent && Opponent->Location == SD2Location::Ringside && Opponent->MatchRole == SD2Role::Beaten)
		{
			Loading = 3;
		}
		return false;
	}
	if (Loading == 1)
	{
		Loading = 0;
		return true;
	}
	--Loading;
	return false;
}

int32 FSD2ContinuousMatch::PickOpponent(FSD2Rng& Rng, TSet<int32>& InOutSent, int32 PlayerChar, const TArray<int32>& Roster)
{
	int32 Greatest = 0;
	for (const int32 Number : Roster)
	{
		Greatest = FMath::Max(Greatest, Number);
	}
	const int32 Mask = int32(FMath::RoundUpToPowerOfTwo(uint32(Greatest) + 1)) - 1;
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		for (int32 Try = 0; Try < 0x100; ++Try)
		{
			int32 Id = Rng.Next();
			if (Mask > 0xFF)
			{
				Id |= Rng.Next() << 8;                           // (a roster with numbers SD2 has no byte for)
			}
			Id &= Mask;
			if (!Roster.Contains(Id) || InOutSent.Contains(Id))
			{
				continue;
			}
			InOutSent.Add(Id);
			if (Id != PlayerChar)
			{
				return Id;
			}
		}
		// FUN_800165BC: 256 draws without a free one -> the mask is cleared and it starts over (SD2 recurses; a second
		// failure here means nobody but the player exists)
		InOutSent.Reset();
	}
	return -1;
}
