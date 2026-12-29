// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Match/SD2MatchEnding.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Match/SD2MatchRules.h"
#include "SD2/Motion/SD2MotionPlayer.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Wrestler/SD2Locomotion.h"

void FSD2DecisionBell::Tick(TFunctionRef<void(const FSD2TimedSound&)> Play)
{
	const USD2MatchEndData* Data = USD2GameData::GetMatchEnd();
	for (int32 i = Ages.Num() - 1; i >= 0; --i)
	{
		++Ages[i];
		bool bMore = false;
		for (int32 s = 0; Data && s < Data->Bell.Num(); ++s)
		{
			const FSD2TimedSound& S = Data->Bell[s];
			if (S.Frame == Ages[i])
			{
				Play(S);
			}
			bMore |= S.Frame > Ages[i];
		}
		if (!bMore)
		{
			Ages.RemoveAt(i);
		}
	}
}

void FSD2MatchEnding::Begin(ESD2MatchResult Result, bool bInSilent)
{
	Phase = EPhase::Message;
	Frames = 0;
	Reason = Result;
	bSilent = bInSilent;
}

bool FSD2MatchEnding::IsOver(uint16 Pressed) const
{
	const USD2MatchEndData* Data = USD2GameData::GetMatchEnd();
	switch (Phase)
	{
	case EPhase::Message:
	{
		// (FUN_80018520 and the others: a pass of their loops is one game frame, the pads are read at its end)
		const FSD2ResultMessage* M = Data ? Data->Find(Reason) : nullptr;
		const int32 Left = M ? M->Delay + M->Frames + 1 - Frames : 0;
		return Left <= 0 || (Left < M->LastFramesToSkip && (Pressed & SD2Pad::Start));
	}
	case EPhase::BetweenScreens:
		return true;
	case EPhase::Winners:
	{
		if (!Data || Winners.IsEmpty() || (Frames >= Data->FirstFrameToSkip && (Pressed & (SD2Pad::Start | SD2Pad::Circle | SD2Pad::Cross))))
		{
			return true;
		}
		// (the first man's counts, whoever poses with him)
		return Data->EndsWithThePose(Winners[0]->Runner.Id) ? Winners[0]->Runner.IsPastEnd() : Frames >= Data->LongestFrames;
	}
	default:
		return false;
	}
}

void FSD2MatchEnding::PutInTheMiddle(FSD2Fighter& F, int32 Corner)
{
	// anchor (W+0x144) zero but for its y, the pelvis over it, on the mat; idle; nobody to look at. The pose plays its own ropes
	// and turnbuckles for the corner
	F.Partner = &F;
	F.DebugPlace(0, 0, 0);
	if (F.Move(ESD2MoveSlot::Idle))
	{
		F.PlayMotion(F.Move(ESD2MoveSlot::Idle));
	}
	F.Opponent = nullptr;
	F.RopeSide = Corner;
	F.CornerIdx = Corner;
}

void FSD2MatchEnding::BeginWinners(TConstArrayView<FSD2Fighter*> BySlot, int32 Winner, ESD2MatchResult Result, const FSD2MatchRules& Rules)
{
	Phase = EPhase::Winners;
	Frames = 0;
	Winners.Reset();
	FSD2Fighter* First = BySlot.IsValidIndex(Winner) ? BySlot[Winner] : nullptr;
	for (FSD2Fighter* F : BySlot)
	{
		if (!F)
		{
			continue;
		}
		F->bMatchOver = true;
		F->bHuman = true;                                        // (no computer player moves anybody now)
		if (F != First)
		{
			F->StartPlain(0);
			F->Flags &= ~SD2Flags::Solid;                        // neither in the way nor drawn
		}
	}
	const USD2MatchEndData* Data = USD2GameData::GetMatchEnd();
	if (!First || !Data)
	{
		return;
	}
	Winners.Add(First);
	for (FSD2Fighter* F : BySlot)
	{
		if (F && F != First && F->TeamId() == First->TeamId() && F->ControlType == ESD2MatchRole::Wrestler)
		{
			Winners.Add(F);                                      // (whoever was the legal man; not a manager or who ran in)
		}
	}
	const int32 Corner = First->Rand() & 3;
	if (Result == ESD2MatchResult::Special || Rules.bCell)
	{
		// from where he is: the pose itself takes him to the floor outside
		First->StartCellWinPose(Result == ESD2MatchResult::Special ? Data->EscapePose : Data->CellPose);
		return;
	}
	const bool bTogether = Winners.Num() > 1 && FSD2MotionLibrary::Get().Exists(Data->TeamPose, 0, Winners.Num() - 1);
	for (int32 k = 0; k < Winners.Num(); ++k)
	{
		FSD2Fighter& F = *Winners[k];
		PutInTheMiddle(F, Corner);
		const int32 Own = F.Move(ESD2MoveSlot::VictoryPose);
		if (bTogether)
		{
			F.React(Data->TeamPose, 0, k);
		}
		else if (Own && FSD2MotionLibrary::Get().Exists(Own & 0x7FFF, 0, 0))
		{
			F.StartPlain(Own);
		}
	}
}

void FSD2MatchEnding::Tick(TFunctionRef<void(const FSD2TimedSound&)> Play)
{
	++Frames;
	const USD2MatchEndData* Data = Phase == EPhase::Message && !bSilent ? USD2GameData::GetMatchEnd() : nullptr;
	if (const FSD2ResultMessage* M = Data ? Data->Find(Reason) : nullptr)
	{
		for (const FSD2TimedSound& S : M->Sounds)
		{
			if (S.Frame == Frames)
			{
				Play(S);
			}
		}
	}
}

TConstArrayView<FSD2HudPicture> FSD2MatchEnding::GetPictures() const
{
	const USD2MatchEndData* Data = USD2GameData::GetMatchEnd();
	if (Data && Winners.Num() > 0)
	{
		return MakeArrayView(&Data->WinnerPicture, 1);
	}
	// (the frame of the decision itself is shown without them)
	const FSD2ResultMessage* M = Data && !IsMatchOn() ? Data->Find(Reason) : nullptr;
	return M && Frames > M->Delay + 1 ? TConstArrayView<FSD2HudPicture>(M->Pictures) : TConstArrayView<FSD2HudPicture>();
}
