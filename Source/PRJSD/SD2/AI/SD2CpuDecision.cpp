// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
//
// How a computer player decides (evaluator FUN_8005543C, vtable 0x80011E34; RE/ai_architecture_findings.md 3.3). What there is to choose from
// in which situation, and in which order, is in the behaviour trees BT_SD2_Decide and below; here is what one option goes through, and what the
// trees get to see.

#include "SD2/AI/SD2CpuController.h"
#include "SD2/Data/SD2AiData.h"
#include "SD2/Wrestler/SD2Fighter.h"

TFunction<void(FSD2CpuController&)> FSD2CpuController::Decider;

namespace
{
	ESD2CpuPlace PlaceOfLocation(uint8 Location)
	{
		return Location == SD2Location::Ring ? ESD2CpuPlace::InTheRing : Location == SD2Location::Ringside ? ESD2CpuPlace::AtRingside : Location == SD2Location::CellRoof ? ESD2CpuPlace::OnTheCell : ESD2CpuPlace::Backstage;
	}

	ESD2CpuSituation SituationOf(uint16 Bits)
	{
		switch (Bits)
		{
		case 0x20: return ESD2CpuSituation::SelfDown;
		case 0x40: return ESD2CpuSituation::SelfBusy;
		case 2: return ESD2CpuSituation::TargetStands;
		case 4: return ESD2CpuSituation::TargetDazed;
		case 8: return ESD2CpuSituation::TargetInTheCorner;
		case 0x10: return ESD2CpuSituation::TargetDown;
		case 0x80: return ESD2CpuSituation::TargetOnATable;
		case 0x100: return ESD2CpuSituation::TargetInTheCasket;
		default: return ESD2CpuSituation::SelfNotReady;
		}
	}
}

FString FSD2CpuController::GetProfileName() const
{
	return GetNameSafe(Profile);
}

uint16 FSD2CpuController::GetChance(FName Name) const
{
	const uint8* Row = Profile ? Profile->FindRowUnchecked(Name) : nullptr;
	return Row ? reinterpret_cast<const FSD2AiChance*>(Row)->GetWeight() : 0;
}

bool FSD2CpuController::Roll(uint16 Weight)
{
	const int32 Chance = (Weight >> ((P.DamageLevel & 3) << 2)) & 15;
	if (Chance == 15)
	{
		return true;                                                 // (SD2: only the weight 0xFFFF; no other has a 15)
	}
	const int32 OutOf256 = USD2AiData::Get().GetOdds(Difficulty, Chance);
	return OutOf256 != 0 && (Shared().Rng.Rand() & 0xFF) < OutOf256;  // rand() = LCG 0x80091528
}

bool FSD2CpuController::IsRuledOut(const FSD2CpuOption& Option) const
{
	if (Option.bEmptyHands && (P.St[0] & SD2State::HasAThing))
	{
		return true;
	}
	if (KeepsHisHandsOff() && !USD2AiData::Get().Outsider.DoesNoHarm.Contains(Option.Action))
	{
		return true;
	}
	const FSD2CpuActionLimit* Limit = USD2AiData::Get().Limits.Find(Option.Action);
	if (!Limit)
	{
		return false;
	}
	const ESD2CpuPlace Place = PlaceOfLocation(P.Loc[0]);
	auto IsOn = [this](ESD2CpuRule Rule) { return HasRule(Rule); };
	return (Limit->OnlyWith.Num() > 0 && !Limit->OnlyWith.ContainsByPredicate(IsOn)) || Limit->NeverWith.ContainsByPredicate(IsOn)
		|| (Limit->OnlyFrom.Num() > 0 && !Limit->OnlyFrom.Contains(Place)) || Limit->NeverFrom.Contains(Place);
}

bool FSD2CpuController::Choose(const FSD2CpuOption& Option)
{
	if (ActionId != 0 || IsRuledOut(Option))
	{
		return false;
	}
	++OptionsTried;
	if (!Roll(Option.Chance.IsNone() ? Option.ForAll.GetWeight() : GetChance(Option.Chance)))
	{
		return false;
	}
	const FSD2CpuActionLimit* Limit = USD2AiData::Get().Limits.Find(Option.Action);
	const bool bInstead = Limit && Limit->IfNotReversible != ESD2CpuAction::None && (P.Body[1].Flags & SD2Flags::Unreversible);
	ActionId = (uint8)(bInstead ? Limit->IfNotReversible : Option.Action);
	Param = (uint16)Option.Buttons;
	return true;
}

void FSD2CpuController::StartChosen()
{
	if (!bRun || bTickDone)
	{
		return;
	}
	bTickDone = true;
	if (ActionId == 0)
	{
		return;                                                      // the pad stays the base
	}
	ActionSlot.Make(*this, ActionId);                                // first update next tick ...
	const FSD2CpuActionLimit* Limit = USD2AiData::Get().Limits.Find((ESD2CpuAction)ActionId);
	if (Limit && Limit->bAtOnce)
	{
		ActionSlot.Run(*this);                                       // ... except the reversal: Square now
		Pad = Base | Buttons;
	}
}

void FSD2CpuController::Evaluate()
{
	if (!bRun || bTickDone)
	{
		return;
	}
	EvaluateForTest();
	StartChosen();
}

uint8 FSD2CpuController::EvaluateForTest()
{
	ActionId = 0;
	OptionsTried = 0;
	if (Decider)
	{
		Decider(*this);
	}
	return ActionId;
}

void FSD2CpuController::GetView(FSD2CpuView& Out) const
{
	const uint32 Me = P.St[0], Him = P.St[1];
	Out.bPlays = bRun && !bTickDone;
	Out.ForcedAction = OverrideSlot.Obj ? (ESD2CpuAction)OverrideSlot.Obj->Id : ESD2CpuAction::None;
	Out.Action = (ESD2CpuAction)(ActionSlot.Obj ? ActionSlot.Obj->Id : ActionId);
	Out.ActionButtons = (ESD2CpuButtons)(uint8)Param;
	Out.Difficulty = Difficulty;
	Out.Pad = Pad;

	Out.Situation = SituationOf(P.Situation);
	Out.Distance = (uint16)P.Dist;
	Out.Angle = P.Angle;
	Out.bFacesTarget = P.FacingTarget != 0;
	Out.bTargetInFront = SD2Ai::IsFacing(P.Pos[0], P.Pos[1], Senses().NotBehind);
	Out.bTargetFacesHim = P.TargetFacing != 0;
	Out.bWayIsClear = PathClear(P.Pos[1]);

	Out.bSelfFree = !(P.Situation & 0x61);
	Out.SelfPlace = PlaceOfLocation(P.Loc[0]);
	Out.bSelfOutside = P.Out[0] != 0;
	Out.bSelfCarries = (Me & 0x800) != 0;
	Out.bSelfOnTheLadder = P.Body[0].Motion == SD2::Motions().Ladder.OnTop;
	Out.bSelfOnATable = P.Body[0].Motion == SD2::Motions().Table.Stands;
	Out.bSelfNearTheRopes = NearOwnRopes();

	Out.TargetPlace = PlaceOfLocation(P.Loc[1]);
	Out.bTargetOutside = P.Out[1] != 0;
	Out.TargetDamage = P.DamageLevel;
	Out.bTargetCanBeHit = P.B1 != 0;
	Out.bTargetCanBeGrabbed = P.B0 != 0;
	Out.bTargetStunned = P.B2 != 0;
	Out.bTargetOnTheLadder = P.Body[1].Motion == SD2::Motions().Ladder.OnTop;
	Out.bTargetSitsInTheCorner = (Him & SD2State::SitsInTheCorner) != 0;
	Out.bTargetRuns = (Him & SD2State::Runs) != 0;
	Out.bTargetWhipped = (Him & SD2State::IsWhipped) != 0;
	Out.bTargetOffTheRopes = (Him & (SD2State::OffTheRopes | SD2State::PushesOffTheRopes)) != 0;
	// FUN_800556A0 (0x800558A0): his heading against mine, V < 0xE00 || V < 0x200 || V - 0x601 < 0x3FF = V < 0xE00
	const uint32 V = ((int32)(int16)P.Pos[1].Facing - (int32)(int16)P.Pos[0].Facing + 0x800) & 0xFFF;
	Out.bTargetRunsHisWay = Out.bTargetRuns && Out.bTargetWhipped && V < 0xE00;
}
