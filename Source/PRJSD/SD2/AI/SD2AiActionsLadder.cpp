// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
//
// CPU AI actions of the LADDER and TLC TITLE matches (rule C7: the ladder 0x35 is item slot 0, the prize hangs over the
// ring centre; RE/ladder_tlc_findings.md "CPU AI", RE/ai_port_notes.md). Registered by SD2AiRegisterLadder
// (SD2_AI_REGISTER(Ladder)).
//
// Factory (jump table 0x80012400, RE/dumps/cell/cell_match.ram; the AI overlay is the same in every match):
//   action 0x3A -> FUN_8006056C (update FUN_800605DC, vtable 0x80011EC4): get the ladder up near the centre and climb it
//   action 0x3B -> FUN_800606F8 (update FUN_80060768, vtable 0x80011EAC): carry it to its spot and set it up (R1, 0x648)
// The rest of the ladder AI: override 0x3E (SD2AiActionsOutside.cpp, FUN_80060B5C over the weapon fetch's update),
// B_LadderWatch 0x80058604 (SD2AiCore.cpp), EvalLadderTop FUN_8005623C (SD2AiEvaluator.cpp), Act 0x3D the grab
// (SD2AiActionsCell.cpp), ProposeFilter (0x3A / 0x3B only under C7), Ovr_Finisher's C7 follow-up 0x3A.

#include "SD2/AI/SD2CpuController.h"
#include "SD2/Data/SD2AiData.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Wrestler/SD2Locomotion.h"
#include "SD2/Core/SD2Math.h"
#include "SD2/Arena/SD2Prop.h"

namespace
{
	using FA = FSD2AiAction;

	/** DAT_80080668[0]: item slot 0 (the ladder under C7) */
	const FSD2Prop* ItemSlot0(const FSD2CpuController& Ai)
	{
		const FSD2Fighter* Me = Ai.GetSelf();
		return Me ? Me->ThingInSlot(0) : nullptr;
	}

	/** item +0x18A as SD2 compares it (lying or standing) */
	int32 ItemMotion(const FSD2Prop* L)
	{
		return L ? (int32)(uint16)L->Runner.Id : -1;
	}

	/** 0x3A Act_LadderClimb (FUN_8006056C / FUN_800605DC).
	 *  * the ladder (slot 0) lying (0x5DC): chain 0x26 (fetch the nearest usable item: the ladder in LADDER);
	 *  * in the ring carrying (+0x5C & 0x800): chain 0x3B (to the spot, set it up);
	 *  * not standing (0x5DD): end; standing too far from the ring centre: chain 0x26 (pick it up again);
	 *  * else press Triangle (cmd 0x15: run, no stick - the run faces the target) on the first tick and R1 (0x19) on the
	 *    second; while running (+0x5C & 4) +0x20 = 1, so the abort ends it when the run stops; a run blocked by the
	 *    standing ladder is the climb 0x641 (the fighter's run tail; one motion, no mash), which also ends it.
	 *  On the top (0x640) the evaluator's EvalLadderTop proposes the grab (0x093D). */
	class FActLadderClimb : public FA
	{
	public:
		using FA::FA;
		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				return End;
			}
			const FSD2AiPerception& P = Ai.P;
			const FSD2Prop* L = ItemSlot0(Ai);
			if (!L)
			{
				return End;                                          // (SD2 always has the ladder in slot 0 under C7)
			}
			const int32 M = ItemMotion(L);
			if (M == SD2::Motions().Things.Rests)
			{
				return +ESD2CpuAction::FetchAThing;
			}
			if (P.Loc[0] == SD2Location::Ring && (P.St[0] & SD2State::HasAThing))
			{
				return +ESD2CpuAction::SetUpTheLadder;
			}
			if (M != SD2::Motions().Things.Stands)
			{
				return End;
			}
			if (SD2::Dist((int16)L->X, (int16)L->Z, 0, 0) > Ai.Reach().Ladder)   // FUN_80023594(item +0xA8, +0xA6, 0, 0)
			{
				return +ESD2CpuAction::FetchAThing;
			}
			if (Stage == 0)
			{
				Ai.PressCommand(+ESD2CpuButtons::Triangle);
				++Stage;
			}
			else if (Stage == 1)
			{
				Ai.PressCommand(+ESD2CpuButtons::R1);
				++Stage;
			}
			if (P.St[0] & SD2State::Runs)
			{
				Flag = 1;
			}
			return Continue;
		}
	};

	/** 0x3B Act_LadderSetUp (FUN_800606F8 / FUN_80060768). The spot: so far (Ladder) from the ring centre on the far side from the target (the
	 *  local point (0, 0, -0x6A4) turned by the GTE Y matrix FUN_80023B18 of facing 0x1C00 - atan2(-his z, -his x), the facing from him toward
	 *  the centre). Stage 0: walk there (AngleToDir8 + the smoothed hold); there R1 (cmd 0x19: the set-up 0x648, the ladder stands 1632 ahead of
	 *  him - the carry walk faces the target, so it stands between the spot and him, near the centre), from now on only the time ends it,
	 *  next stage. Then wait for the ladder to stand (0x5DD) and for me to stand / walk (& 3): chain 0x3A (run into it = climb). */
	class FActLadderSetUp : public FA
	{
	public:
		int32 SpotX = 0, SpotZ = 0;                                  // local_18[0] / local_14 (rebuilt every tick)

		using FA::FA;

		/** the spot of this tick (FUN_80060768's first lines) */
		static void Spot(const FSD2AiPerception& P, int32& OutX, int32& OutZ)
		{
			const int32 A = FSD2Locomotion::RAtan2(-(int32)(int16)P.Pos[1].Z, -(int32)(int16)P.Pos[1].X);
			int32 S = 0, C = 0;
			SD2::SinCos((0x1C00 - A) & 0xFFF, S, C);
			// FUN_80023B18 rows (c 0 s / 0 1 0 / -s 0 c) applied by MVMVA (sf 1) to (0, y, -0x6A4)
			OutX = (S * -FSD2CpuController::Reach().Ladder) >> 12;
			OutZ = (C * -FSD2CpuController::Reach().Ladder) >> 12;
		}

		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				return End;
			}
			const FSD2AiPerception& P = Ai.P;
			Spot(P, SpotX, SpotZ);
			const int32 MeX = (int16)P.Pos[0].X, MeZ = (int16)P.Pos[0].Z;
			const int32 A = FSD2Locomotion::RAtan2(SpotZ - MeZ, SpotX - MeX);
			if (Stage == 0)
			{
				if (SD2::Dist(SpotX, SpotZ, MeX, MeZ) >= Ai.Reach().Middle)
				{
					HoldDirSmoothed((int16)SD2Ai::AngleToDir8((0x1C00 - A) & 0xFFF));
					return Continue;
				}
				Ai.PressCommand(+ESD2CpuButtons::R1);
				SetEnds(1);
				++Stage;
				return Continue;
			}
			if (ItemMotion(ItemSlot0(Ai)) != SD2::Motions().Things.Stands)
			{
				return Continue;
			}
			if (P.St[0] & (SD2State::Stands | SD2State::Walks))
			{
				return +ESD2CpuAction::ClimbTheLadder;
			}
			return Continue;
		}
	};
}

void SD2AiRegisterLadder(FSD2AiActionRegistry& R)
{
	using Reg = FSD2AiActionRegistry;
	// action table 0x80012400 (FUN_80059250); 0x3A is also Ovr_Finisher's C7 follow-up (a sub-action)
	R.RegisterAction(+ESD2CpuAction::ClimbTheLadder, &Reg::New<FActLadderClimb>);
	R.RegisterAction(+ESD2CpuAction::SetUpTheLadder, &Reg::New<FActLadderSetUp>);
}
