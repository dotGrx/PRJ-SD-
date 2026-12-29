// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Wrestler/SD2CombatData.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2MoveData.h"
#include "SD2/Data/SD2StateMotions.h"
#include "Algo/BinarySearch.h"

namespace
{
	uint32 FlagsOf(const FSD2MotionRule& R)
	{
		return (R.bPassesRopes ? SD2Flags::RopePass : 0) | (R.bNoBoundary ? SD2Flags::NoBoundary : 0) | (R.bNoBodyPush ? SD2Flags::Corner : 0)
			| (R.bImmovable ? SD2Flags::Immovable : 0) | (R.bStunFrozen ? SD2Flags::StunFrozen : 0) | (R.bCannotBeCountered ? SD2Flags::Unreversible : 0)
			| (R.bCanCounter ? SD2Flags::Reversible : 0) | (R.bHeld ? SD2Flags::Grappled : 0) | (R.bFalls ? SD2Flags::Ballistic : 0);
	}
}

FSD2CombatData& FSD2CombatData::Get()
{
	static FSD2CombatData Data;
	return Data;
}

bool FSD2CombatData::EnsureLoaded()
{
	if (bLoaded && Revision == USD2DataAsset::GetRevision())
	{
		return MoveAttrs.Num() > 0;
	}
	bLoaded = true;
	Revision = USD2DataAsset::GetRevision();
	MoveAttrs.Reset();
	MissingAttrs.Reset();
	ReactionIndex.Reset();
	ComboFrames.Reset();
	Tuning = FTuning();
	GrabRadius = 0;
	Flags[0].Init(0, NumMotionIds);
	Flags[1].Init(0, NumMotionIds);
	States.Init(0, NumMotionIds);
	AllStates = SD2State::IsHit;

	if (const USD2MoveLibrary* Moves = USD2GameData::GetMoves())
	{
		for (const USD2MoveData* M : Moves->Moves)
		{
			if (M && M->bHasCombat)
			{
				MoveAttrs.Add(M->Combat.ToAttr(M->Motion));
			}
		}
		for (const FSD2MotionCombat& M : Moves->OtherMotions)
		{
			MoveAttrs.Add(M.Combat.ToAttr(M.Motion));
		}
		MoveAttrs.StableSort([](const FSD2MoveAttr& A, const FSD2MoveAttr& B) { return A.Id < B.Id; });
	}
	if (const USD2CombatTuning* T = USD2GameData::GetCombat())
	{
		Tuning.StickRules = T->StickRules;
		Tuning.HoldRules = T->HoldRules;
		Tuning.WalkRules = T->WalkRules;
		Tuning.LongWeaponSwings = T->LongWeaponSwings;
		Tuning.RunStep = T->RunStep;
		Tuning.HeadTurn = T->HeadTurn;
		Tuning.HurtShapes = T->HurtShapes;
		Tuning.AttackShapes = T->AttackShapes;
		Tuning.GrabReaches = T->GrabReaches;
		Tuning.DamageByAbility = T->DamageByAbility;
		Tuning.WhipStun = T->WhipStun;
		Tuning.SideHits = T->SideHitMotions;
		Tuning.Knockdowns = T->KnockdownMotions;
		Tuning.FrontHits = T->FrontHitMotions;
		Tuning.WholeRingFinishers = T->WholeRingFinishers;
		Tuning.Reactions = T->Reactions;
		Tuning.Sparks = T->Sparks;
		Tuning.Rules = T->Rules;
		Tuning.BlowOfAThing = T->BlowOfAThing.ToAttr(0);
		for (const FSD2MotionCombat& M : T->MissingRecords)
		{
			MissingAttrs.Add(M.Motion, M.Combat.ToAttr(M.Motion));
		}
		for (const FSD2MissingHit& M : T->MissingHits)
		{
			Tuning.MissingHits.Add(M.Motion, M.Frame);
		}
		Tuning.ShovedOff = T->ShovedOff.ToAttr(SD2::Motions().Air.FliesBack);
		for (const FSD2HitShape& S : Tuning.AttackShapes)
		{
			if (S.Part == ESD2HitPart::LeftArm)
			{
				GrabRadius = S.Radius;
				break;
			}
		}
		for (const FSD2MotionRule& R : T->MotionRules)
		{
			for (int32 Id = FMath::Max(0, R.FirstMotion); Id <= FMath::Min(R.LastMotion, NumMotionIds - 1); ++Id)
			{
				Flags[1][Id] |= FlagsOf(R);
				if (!R.bOnlyBackstage)
				{
					Flags[0][Id] |= FlagsOf(R);
				}
			}
		}
		for (int32 i = 0; i < Tuning.Reactions.Num(); ++i)
		{
			ReactionIndex.Add(Tuning.Reactions[i].Motion, i);
			if (States.IsValidIndex(Tuning.Reactions[i].Motion))
			{
				States[Tuning.Reactions[i].Motion] |= SD2State::IsHit;
			}
		}
		for (const FSD2ComboWindow& W : T->ComboWindows)
		{
			ComboFrames.Add(W.Motion, W.Frame);
		}
	}
	for (const FSD2StateRule& S : SD2::Motions().States)
	{
		AllStates |= SD2State::Of(S.State);
		for (const FSD2MotionRange& R : S.Motions.Ranges)
		{
			for (int32 Id = FMath::Max(0, R.First); Id <= FMath::Min(R.Last, NumMotionIds - 1); ++Id)
			{
				States[Id] |= SD2State::Of(S.State);
			}
		}
	}
	if (MoveAttrs.IsEmpty() || Tuning.HurtShapes.IsEmpty())
	{
		UE_LOG(LogTemp, Error, TEXT("SD2: no moves or no combat tables in the game data (DA_SD2_Game)"));
	}
	return MoveAttrs.Num() > 0;
}

bool FSD2CombatData::FindMoveAttr(int32 Id, FSD2MoveAttr& Out) const
{
	const int32 i = Algo::LowerBoundBy(MoveAttrs, Id, &FSD2MoveAttr::Id);
	if (!MoveAttrs.IsValidIndex(i) || MoveAttrs[i].Id != Id)
	{
		const FSD2MoveAttr* Missing = SD2::HasOriginalFaults() ? nullptr : MissingAttrs.Find(Id);
		Out = Missing ? *Missing : Out;
		return Missing != nullptr;
	}
	Out = MoveAttrs[i];
	return true;
}

int32 FSD2CombatData::MissingHitAt(int32 Id) const
{
	const int32* Frame = SD2::HasOriginalFaults() ? nullptr : Tuning.MissingHits.Find(Id);
	return Frame ? *Frame : INDEX_NONE;
}

uint32 FSD2CombatData::MotionFlags(int32 Id, bool bBackstage) const
{
	const TArray<uint32>& F = Flags[bBackstage ? 1 : 0];
	return F.IsValidIndex(Id) ? F[Id] : 0;
}

const FSD2StickRule& FSD2CombatData::Stick(int32 Dir) const
{
	static const FSD2StickRule Nothing;
	return Tuning.StickRules.IsValidIndex(Dir + 1) ? Tuning.StickRules[Dir + 1] : Nothing;
}

const FSD2FightRules& SD2::Fight()
{
	return FSD2CombatData::Get().Tuning.Rules;
}

const FSD2HoldRule& FSD2CombatData::Hold(int32 Latched) const
{
	static const FSD2HoldRule Nothing;
	return Tuning.HoldRules.IsEmpty() ? Nothing : Tuning.HoldRules[FMath::Clamp(Latched, 0, Tuning.HoldRules.Num() - 1)];
}

const FSD2WalkRule& FSD2CombatData::Walk(int32 Dir, int32 LookAngle) const
{
	static const FSD2WalkRule Nothing;
	const int32 Way = (((Dir << 9) - LookAngle + 0x2200) >> 10) & 3;
	return Tuning.WalkRules.IsValidIndex(Way) ? Tuning.WalkRules[Way] : Nothing;
}

const FSD2Reaction* FSD2CombatData::FindReaction(int32 Id) const
{
	const int32* i = ReactionIndex.Find(Id);
	return i ? &Tuning.Reactions[*i] : nullptr;
}

int32 FSD2CombatData::DamagePercent(int32 Offence, int32 Defence) const
{
	const TArray<FSD2DamageRow>& T = Tuning.DamageByAbility;
	if (T.IsEmpty())
	{
		return 100;
	}
	const TArray<int32>& Row = T[T.IsValidIndex(Offence - 1) ? Offence - 1 : 0].Percent;
	return Row.IsEmpty() ? 100 : Row[Row.IsValidIndex(Defence - 1) ? Defence - 1 : 0];
}
