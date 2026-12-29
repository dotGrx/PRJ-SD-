// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Match/SD2Match.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Data/SD2CrowdData.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2SoundData.h"
#include "SD2/Data/SD2StateMotions.h"
#include "SD2/Match/Types/Continuous/SD2ContinuousMatch.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Core/SD2Math.h"
#include "Algo/Find.h"

void FSD2Referee::Tick(const TArray<FSD2Fighter*>& Fighters, const FSD2MatchRules& Rules)
{
	// FUN_8004EF40: +0x28 = some slot is a special referee (setup +1 == 1), every tick
	Wrestlers = Fighters;
	bSpecial = false;
	for (const FSD2Fighter* F : Fighters)
	{
		bSpecial |= F && F->ControlType == ESD2MatchRole::Referee;
	}
	ShownClock = Clock;
	if (Result != ESD2MatchResult::None)
	{
		return;
	}
	if (Rules.Minutes > 0 && Clock >= Rules.Minutes * FramesAMinute)
	{
		bClockStopped = true;                                    // (nobody can win in this frame any more)
		Count = 0;
		SetResult(ESD2MatchResult::TimeUp, -1, -1);
		return;
	}
	if (JudgeFouls(Fighters, Rules))
	{
		bClockStopped |= !Rules.bContinuous;
		return;
	}
	switch (State)
	{
	case SD2RefereeState::Watches: Watch(Fighters, Rules); break;
	case SD2RefereeState::CountsAPin: CountPin(Fighters, Rules); break;
	case SD2RefereeState::CountsOut: CountOut(Fighters, Rules); break;
	default: State = SD2RefereeState::Watches; break;
	}
	bClockStopped |= Result != ESD2MatchResult::None && !Rules.bContinuous;
	Clock += bClockStopped ? 0 : 1;
}

bool FSD2Referee::JudgeFouls(const TArray<FSD2Fighter*>& Fighters, const FSD2MatchRules& Rules)
{
	auto IsLegal = [](const FSD2Fighter* F) { return F && F->MatchRole == SD2Role::Legal && F->ControlType == ESD2MatchRole::Wrestler; };
	FSD2Fighter* const* Beaten = Algo::FindByPredicate(Fighters, [&IsLegal](const FSD2Fighter* F) { return IsLegal(F) && F->Decided; });
	const bool bMessage = Continuous && Continuous->Msg >= 0;                              // (the last fall is still being announced)
	for (FSD2Fighter* F : Fighters)
	{
		if (!F || F->Foul == ESD2Foul::None)
		{
			continue;
		}
		const ESD2Foul What = F->Foul;
		const FSD2Fighter* Victim = Fighters.IsValidIndex(F->FoulAgainst) ? Fighters[F->FoulAgainst] : nullptr;
		F->Foul = ESD2Foul::None;
		F->FoulAgainst = -1;
		if (!Rules.bDisqualification || Beaten || bMessage)
		{
			continue;                                            // (who was beaten before it is beaten)
		}
		// his side loses; the man it was done to wins, or whoever is in the match for the other side
		const FSD2Fighter* Loses = IsLegal(F) ? F : nullptr;
		const FSD2Fighter* Wins = IsLegal(Victim) && Victim->TeamId() != F->TeamId() ? Victim : nullptr;
		for (const FSD2Fighter* G : Fighters)
		{
			if (IsLegal(G))
			{
				(G->TeamId() == F->TeamId() ? Loses : Wins) = G->TeamId() == F->TeamId() ? (Loses ? Loses : G) : (Wins ? Wins : G);
			}
		}
		if (!Wins || !Loses)
		{
			continue;
		}
		EndCount();
		State = SD2RefereeState::Watches;
		UE_LOG(LogTemp, Display, TEXT("SD2: W%d is disqualified: W%d %s"), Loses->Index, F->Index, What == ESD2Foul::WithAThing ? TEXT("has used a thing")
			: What == ESD2Foul::Interference ? TEXT("has interfered") : TEXT("has attacked the referee"));
		SetResult(ESD2MatchResult::Disqualification, Wins->Index, Loses->Index);
		return true;
	}
	return false;
}

void FSD2Referee::Watch(const TArray<FSD2Fighter*>& Fighters, const FSD2MatchRules& Rules)
{
	// anyone outside starts the ring-out count (only from here: a pin count is never interrupted)
	if (WatchMen(Fighters, Rules) && Rules.bRingOutCount && OutsideScan(Fighters) > 0)
	{
		State = SD2RefereeState::CountsOut;
		Frames = 0;
	}
}

bool FSD2Referee::WatchMen(const TArray<FSD2Fighter*>& Fighters, const FSD2MatchRules& Rules)
{
	// FUN_8004F1B0. The casket's lid closed on a man (0x675): the man he was after has beaten him
	const USD2StateMotions& Mo = SD2::Motions();
	int32 Legal = 0;
	for (FSD2Fighter* F : Fighters)
	{
		if (F && F->MatchRole == SD2Role::Legal)
		{
			++Legal;
			if (!F->Decided && F->Runner.Id == Mo.Casket.Closed)
			{
				F->Decide(SD2Defeat::KnockedOut, F->TargetSlot);
			}
		}
	}

	// over the top rope: everybody has come and one man is left
	for (int32 i = 0; i < Fighters.Num() && Rules.bOverTheTop && !bMoreToCome && Legal == 1; ++i)
	{
		if (Fighters[i] && Fighters[i]->MatchRole == SD2Role::Legal && !Fighters[i]->Decided)
		{
			SetResult(ESD2MatchResult::Prize, i, i);
			return false;
		}
	}

	// the first beaten man ends the match when two are left or one decision is enough; in a gauntlet only the player's defeat does
	const bool bEnds = Legal == 2 || Rules.bFirstFallWins || Rules.bHandicap || Rules.bTitleHolder;
	for (int32 i = 0; i < Fighters.Num() && bEnds && !(Rules.bSlobber && i > 0); ++i)
	{
		const FSD2Fighter* F = Fighters[i];
		if (!F || !F->Decided || F->MatchRole != SD2Role::Legal)
		{
			continue;
		}
		switch (F->Decided)
		{
		case SD2Defeat::KnockedOut: SetResult(ESD2MatchResult::KnockOut, F->DecidedBy, i); break;
		case SD2Defeat::GaveUp: SetResult(ESD2MatchResult::Submission, F->DecidedBy, i); break;
		case SD2Defeat::Pinned:
			CallPin(SD2::Fight().Referee.PinAt);                                          // (one tick after the count reached it)
			EndCount();
			SetResult(ESD2MatchResult::Pinfall, F->DecidedBy, i);
			break;
		case SD2Defeat::Prize: SetResult(ESD2MatchResult::Prize, F->DecidedBy, i); break;
		default: SetResult(ESD2MatchResult::Special, F->DecidedBy, i); break;
		}
		return false;
	}

	// otherwise he is out and the match goes on without him (Decided stays: he lies until his stun is over, then he leaves the ring)
	for (FSD2Fighter* F : Fighters)
	{
		if (!F || !F->Decided || F->MatchRole != SD2Role::Legal)
		{
			continue;
		}
		if (Rules.bOverTheTop)
		{
			F->MatchRole = SD2Role::Out;
			continue;
		}
		if (F->Decided == SD2Defeat::Pinned)
		{
			CallPin(SD2::Fight().Referee.PinAt);
			EndCount();
		}
		FSD2ContinuousMatch::Eliminate(Continuous, *F, Fighters, Rules);
	}

	// a pin hold starts the count when a fall counts there: other teams, both legal men (FUN_8004F128); otherwise the pinned man gets up
	for (int32 i = 0; i < Fighters.Num(); ++i)
	{
		FSD2Fighter* P = Fighters[i];
		if (!P || (P->Flags & SD2Flags::HoldEnded) != SD2Flags::PinHold)
		{
			continue;
		}
		const bool bCounts = P->Partner && P->TeamId() != P->Partner->TeamId() && P->MatchRole == SD2Role::Legal && P->Partner->MatchRole == SD2Role::Legal
			&& (Rules.Falls == ESD2FallRule::Anywhere || (Rules.Falls == ESD2FallRule::InTheRing && P->Location == SD2Location::Ring));
		if (bCounts)
		{
			State = SD2RefereeState::CountsAPin;
			Pinner = i;
			Frames = 0;
			return false;
		}
		if (P->Partner)
		{
			P->Partner->Stun = 0;
		}
	}
	return true;
}

void FSD2Referee::SetResult(ESD2MatchResult InResult, int32 InWinner, int32 InLoser)
{
	Result = InResult;
	Winner = InWinner;
	Loser = InLoser;
	Event(TEXT("Result"), (int32)Result);
}

void FSD2Referee::Say(const FSD2SoundCue& Cue) const
{
	if (OnSound && Cue.Sound > 0)
	{
		OnSound(Cue.Sound, Cue.Volume);
	}
}

void FSD2Referee::SayNumber(int32 Number) const
{
	const TArray<FSD2SoundCue>& Counts = USD2SoundBank::Get().Counts;
	if (Counts.IsValidIndex(Number - 1))
	{
		Say(Counts[Number - 1]);
	}
}

void FSD2Referee::CallPin(int32 Number)
{
	Event(TEXT("Count"), Number);
	SayNumber(Number);
	Say(USD2SoundBank::Get().PinSlap);
}

int32 FSD2Referee::OutsideScan(const TArray<FSD2Fighter*>& Fighters)
{
	// FUN_8004F9D8: an active wrestler off the ring (Location != 0; the apron is 0) is counted; each new one
	// restarts the count from 0
	int32 N = 0;
	for (int32 i = 0; i < 4; ++i)
	{
		const FSD2Fighter* F = Fighters.IsValidIndex(i) ? Fighters[i] : nullptr;
		if (!F || !(F->BaseFlags & SD2Flags::Solid) || F->Location == SD2Location::Ring || F->MatchRole != SD2Role::Legal) // (A6 != 0: a referee)
		{
			bOut[i] = false;
			continue;
		}
		if (!bOut[i])
		{
			Frames = 0;
			Count = 0;
		}
		bOut[i] = true;
		++N;
	}
	return N;
}

void FSD2Referee::CountOut(const TArray<FSD2Fighter*>& Fighters, const FSD2MatchRules& Rules)
{
	// FUN_8004FA80: one count every 4 s with its call; everyone back in ends it. In SD2 nothing pauses it, and who is beaten or pinned
	// meanwhile has to wait: the count can still win. Here that comes first
	if (!SD2::HasOriginalFaults() && !WatchMen(Fighters, Rules))
	{
		const bool bPinned = State == SD2RefereeState::CountsAPin;
		EndCount();
		State = bPinned ? State : SD2RefereeState::Watches;
		return;
	}
	if (OutsideScan(Fighters) == 0)
	{
		EndCount();
		State = SD2RefereeState::Watches;
		return;
	}
	if (!bSpecial)
	{
		++Frames;
		Count = Frames / FMath::Max(1, SD2::Fight().Referee.RingOutCount);   // (a special referee counts by hand: 0xBF)
	}
	if (Count != ShownCount && Count != 0)
	{
		Event(TEXT("RingOutCount"), Count);
		SayNumber(Count);
	}
	ShownCount = Count;
	if (Count != SD2::Fight().Referee.RingOutAt)
	{
		return;
	}
	// the last one: the first active man still in the ring wins (RING-OUT); nobody in -> double count-out
	State = SD2RefereeState::Watches;
	Winner = Loser = -1;
	// a team with a man outside can't win (W+0x482); the winner is a legal man (A6 == 0, never a special referee)
	TSet<int32> TeamOut;
	for (int32 i = 0; i < FMath::Min(Fighters.Num(), 4); ++i)
	{
		if (Fighters[i] && (Fighters[i]->BaseFlags & SD2Flags::Solid) && bOut[i])
		{
			TeamOut.Add(Fighters[i]->TeamId());
		}
	}
	for (int32 i = 0; i < FMath::Min(Fighters.Num(), 4); ++i)
	{
		const FSD2Fighter* F = Fighters[i];
		if (F && (F->BaseFlags & SD2Flags::Solid) && !bOut[i] && !TeamOut.Contains(F->TeamId()) && F->MatchRole == SD2Role::Legal)
		{
			Winner = i;
			break;
		}
	}
	if (Winner >= 0)
	{
		for (int32 i = 0; i < FMath::Min(Fighters.Num(), 4); ++i)
		{
			const FSD2Fighter* F = Fighters[i];
			if (F && (F->BaseFlags & SD2Flags::Solid) && bOut[i] && i != Winner && F->MatchRole == SD2Role::Legal && F->TeamId() != Fighters[Winner]->TeamId())
			{
				Loser = i;
				break;
			}
		}
	}
	Result = Winner >= 0 ? ESD2MatchResult::RingOut : ESD2MatchResult::DoubleCountOut;
	Event(TEXT("Result"), (int32)Result);
	EndCount();
}

void FSD2Referee::CountPin(const TArray<FSD2Fighter*>& Fighters, const FSD2MatchRules& Rules)
{
	// FUN_8004F724
	FSD2Fighter* P = Fighters.IsValidIndex(Pinner) ? Fighters[Pinner] : nullptr;
	if (!P || (P->Flags & SD2Flags::HoldEnded) != SD2Flags::PinHold || !P->Partner)
	{
		EndCount();
		State = SD2RefereeState::Watches;
		return;
	}
	FSD2Fighter& V = *P->Partner;
	if (V.ReachesRopes())                                        // (as he lies now, not as at the head of his handler)
	{
		EndCount();
		State = SD2RefereeState::Watches;
		Say(USD2SoundBank::Get().RopeBreak);
		Event(TEXT("RopeBreak"), Pinner);
		P->Flags |= SD2Flags::HoldEnded;
		return;
	}
	const FSD2RefereeRules& Rule = SD2::Fight().Referee;
	if (!bSpecial)
	{
		++Frames;
		Count = (Frames + Rule.PinStartsWith) / FMath::Max(1, Rule.PinCount);   // (a special referee slaps the count himself: 0xBE)
	}
	if (!P->bPinArmed && !bSpecial)
	{
		// no big hit behind this pin: he always kicks out, at the last count at the latest
		if (Count == Rule.PinAt || (Count == Rule.PinAt - 1 && P->Rand() < Rule.KicksOutAtTwo))
		{
			EndCount();
			State = SD2RefereeState::Watches;
			Say(USD2SoundBank::Get().KickOut);
			Event(TEXT("KickOut"), Pinner);
			P->Flags |= SD2Flags::HoldEnded;
			return;
		}
	}
	else if (Count == Rule.PinAt)
	{
		V.Decide(SD2Defeat::Pinned, P->Index);                   // pinfall (the next Watch calls it)
		State = SD2RefereeState::Watches;
		P->Flags |= SD2Flags::HoldEnded;
		return;
	}
	if (Count != ShownCount && Count != 0)
	{
		CallPin(Count);
	}
	ShownCount = Count;
}

void FSD2Referee::EndCount()
{
	// FUN_8004EF00: the count display goes away (the frames stay: who starts the next count sets them)
	Count = 0;
	ShownCount = 0;
	for (FSD2Fighter* F : Wrestlers)
	{
		if (F)
		{
			F->RefCounting = 0;                                  // every W+0x57C = 0
		}
	}
	Event(TEXT("CountEnd"), 0);
}

bool FSD2Referee::MayCountOut(const FSD2Fighter& W) const
{
	// FUN_8003F910. With two referees one counts at a time (in SD2 both can, and their counts add up)
	bool bAnother = false;
	for (const FSD2Fighter* F : Wrestlers)
	{
		bAnother |= F && F != &W && F->RefCounting == 1 && !SD2::HasOriginalFaults();
	}
	return (Count == 0 && !bAnother) || W.RefCounting == 1;
}

// ------------------------------------------------------------------------------------------ crowd

void FSD2Crowd::Excite(const FSD2Fighter& W)
{
	// strikes are the motions 3000..3999 (FUN_8003F484), falls those of the reaction table (0x800888D0)
	const USD2StateMotions& Mo = SD2::Motions();
	const USD2CrowdData* Data = USD2GameData::GetCrowd();
	const int32 Id = W.Runner.Id;
	if (Data)
	{
		Impulse = FMath::Max(Impulse, Mo.Moves.Strikes.Has(Id) ? Data->ByAStrike : Data->Reversals.Contains(Id) ? Data->ByAReversal
			: FSD2Fighter::IsReactionTableId(Id) ? Data->ByAFall : 0);
	}
}

void FSD2Crowd::Tick(int32 MatchClock)
{
	const USD2CrowdData* Data = USD2GameData::GetCrowd();
	if (!Data || Data->Moods.Num() == 0 || Data->Noises.Num() == 0)
	{
		return;
	}
	if (Excitement.Num() != Data->Noises.Num())
	{
		Excitement.Init(Data->ExcitedAtFirst, Data->Noises.Num());
		Volumes.Init(0, Data->Noises.Num());
		NextSwell = Data->SwellsEvery;
		NextShout = Data->ShoutsEvery;
	}
	for (int32 k = 0; k < FMath::Min(4, Data->Waves.Num()); ++k)
	{
		Phases[k] += Data->Waves[k];
	}
	int32& Excited = Excitement[0];
	const FSD2CrowdMood& Mood = Data->Moods[State];
	for (int32 k = 0; k < Excitement.Num(); ++k)
	{
		Excitement[k] -= Excitement[k] > Mood.CalmsDownTo ? Data->Noises[k].CalmsBy : 0;
	}
	while (State + 1 < Data->Moods.Num() && Excited > Data->Moods[State].NextAbove)
	{
		++State;
	}
	Level = Data->Moods[State].Volume;
	for (int32 k = 0; k < Excitement.Num(); ++k)
	{
		const FSD2CrowdNoise& Noise = Data->Noises[k];
		const int32 Stir = Impulse / Data->StirsUpBy;
		Excitement[k] = FMath::Min(Excitement[k] + Stir + (Noise.bStirsMore ? Impulse / (2 * Data->StirsUpBy) : 0), Noise.Most);
	}
	Impulse = FMath::Max(0, Impulse - (Impulse > Data->StirEndsSlowlyFrom ? Data->StirFades : 1));
	auto Cos = [](int32 Angle) { int32 S, C; SD2::SinCos(Angle, S, C); return C; };
	auto Sin = [](int32 Angle) { int32 S, C; SD2::SinCos(Angle, S, C); return S; };
	for (int32 k = 0; k < Volumes.Num(); ++k)
	{
		const FSD2CrowdNoise& Noise = Data->Noises[k];
		const int32 Wave = (Cos(Phases[0]) / 2 + Cos(Phases[1] + Noise.WavesAhead) + Cos(Phases[2]) + Sin(Phases[3])) >> 10;
		Volumes[k] = FMath::Min(100, Wave / Noise.WavesDividedBy + Excitement[k] / Noise.LouderPer + Noise.Volume);
	}
	if (MatchClock == Data->SetsInAt && OnSetsIn)
	{
		OnSetsIn();
	}
	auto NowAndThen = [&](int32& Next, const FSD2SoundCue& Cue, int32 Every, int32 SoonerPer)
	{
		if (--Next <= 0)
		{
			if (OnSound)
			{
				OnSound(Cue.Sound, Volumes[0] * Cue.Volume / 100);
			}
			Next = Every - Excited / SoonerPer;
		}
	};
	NowAndThen(NextSwell, Data->Swell, Data->SwellsEvery, Data->SwellsSoonerPer);
	NowAndThen(NextShout, Data->Shout, Data->ShoutsEvery, Data->ShoutsSoonerPer);
}
