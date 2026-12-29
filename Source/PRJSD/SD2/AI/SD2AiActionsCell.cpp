// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
//
// CPU AI actions of the cage / HELL IN A CELL matches (rules BB / C9; RE/hell_in_a_cell_findings.md "CPU AI",
// RE/ai_port_notes.md section 11). Registered by SD2AiRegisterCell (SD2_AI_REGISTER(Cell)).
//
// Factory (jump table 0x80012400 / override table 0x80012560, read from RE/dumps/cell/cell_match.ram):
//   action 0x3F, 0x4C -> FUN_8005FC24 (update FUN_8005FC94, vtable 0x80011F3C): climb the cage / the cell
//   action 0x3C       -> FUN_800608D8 (update FUN_80060948, vtable 0x80011E94): out of the cell through a door
//   action 0x3D       -> FUN_80060A8C (update FUN_80060AF4, vtable 0x80011E7C): the ladder-top grab (EvalLadderTop 0x093D)
//   override 0x4D     -> FUN_8005FE70 (update FUN_8005FEDC, vtable 0x80011F24): pull the cage climber down
//   action 0x3A / 0x3B and override 0x3E are the LADDER / TLC TITLE match's (rule C7): SD2AiActionsLadder.cpp /
//   SD2AiActionsOutside.cpp; action 0x3E / 0x4D and override 0x3A..0x3D / 0x3F / 0x4C have no class.

#include "SD2/AI/SD2CpuController.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Data/SD2AiData.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Wrestler/SD2Locomotion.h"

namespace
{
	using FA = FSD2AiAction;

	/** 0x3F / 0x4C Act_ClimbCage (FUN_8005FC24 / FUN_8005FC94).
	 *  Stage 0: 0x3F ends at once in the ring (AI+0xBC == 0x3F and self location 0); R1 at the rope / apron edge on odd
	 *  counter values (FUN_80059D98); hold toward my side's ropes (ring) or, on the floor, along the apron (FUN_80059E0C)
	 *  until near enough to the side's middle, then into the ring ((side * 2 + 4) & 6; an odd steering direction from
	 *  the announce tables' detour is kept). Once the state word shows a cage climb (W+0x224 & 0x400000: motions
	 *  0x60E..0x61A, steel cage only - the cell's own climb 0x687 is not among them) nothing ends it any more and stage 1
	 *  mashes the direction toward the side (every 5 - difficulty match ticks: ClimbsEvery) until the climb is over. */
	class FActClimbCage : public FA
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
			if (Ai.ActionId == +ESD2CpuAction::ClimbTheCell && P.Loc[0] == SD2Location::Ring)
			{
				return End;
			}
			if (Stage == 0)
			{
				// (SD2 goes to a door that is out, walks in through it, runs out again, and so on, while his man stands on the roof)
				const int32 FromTheMiddle = P.Loc[0] == SD2Location::Ringside ? ApronApproachDir() : 0;
				const bool bBeforeADoor = P.Loc[0] == SD2Location::Ringside && P.Loc[1] == SD2Location::CellRoof && Ai.Shared().Setup.bCell && Ai.CellDoorOut(P.Side[0])
					&& FMath::Abs(FromTheMiddle) < Ai.Reach().BesideADoor && !SD2::HasOriginalFaults();
				if (AtRopeEdge() && (Counter & 1) && !bBeforeADoor)
				{
					Ai.PressCommand(+ESD2CpuButtons::R1Again);
				}
				int32 D;
				if (P.Loc[0] == SD2Location::Ring)
				{
					D = P.Side[0] << 1;
				}
				else if (bBeforeADoor && !(Dir & 1))
				{
					D = (Dir + 4) & 7;                               // away from its middle, then up beside it
				}
				else
				{
					const int32 C = ApronApproachDir();
					D = (FMath::Abs(C) < Ai.Reach().Apron && !(Dir & 1)) ? ((P.Side[0] * 2 + 4) & 6) : (int16)Dir;
				}
				HoldDir(D);
				if (!(P.St[0] & SD2State::OnLadderOrCage))
				{
					return Continue;
				}
				SetEnds(1);
				++Stage;
				return Continue;
			}
			if (Stage != 1)
			{
				return Continue;
			}
			if (!(P.St[0] & SD2State::OnLadderOrCage))
			{
				return End;
			}
			const TArray<FSD2CpuOdds>& Levels = Ai.Data().Odds;
			if (Levels.IsValidIndex(Ai.Difficulty) && Ai.Shared().MatchTick % FMath::Max(1, Levels[Ai.Difficulty].ClimbsEvery) != 0)
			{
				return Continue;
			}
			HoldDir(P.Side[0] << 1);
			return Continue;
		}
	};

	/** 0x3C Act_CellRunOut (FUN_800608D8 / FUN_80060948). Stage 0: walk to the ring centre (HoldDirSmoothed of the angle to (0, 0)); stage 1
	 *  (one tick): hold away from the target's side ((his side * 2 + 4) & 6) and press Triangle (run); from then on, while running: +0x20 = 1
	 *  and on odd counter values near my side's rope line Square (the charge 0x33: at a door the fighter crashes out through it, 0x686).
	 *  Evaluator: EvalCage(0) (target on the roof) and EvalSelfInTgtOut's list (0xBC); also the C9 chain of 0xD / 0x55 in the ring. */
	class FActCellRunOut : public FA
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
			if (Stage == 0)
			{
				HoldDirSmoothed((int16)SD2Ai::AngleToDir8(SD2Ai::AngleToMiddle(P.Pos[0])));
				if (SD2::Dist(0, 0, (int16)P.Pos[0].X, (int16)P.Pos[0].Z) < Ai.Reach().Middle)
				{
					++Stage;
				}
			}
			else if (Stage == 1)
			{
				HoldDir((P.Side[1] * 2 + 4) & 6);
				Ai.PressCommand(+ESD2CpuButtons::Triangle);
				++Stage;
			}
			if (P.St[0] & SD2State::Runs)
			{
				if ((Counter & 1) && SD2Ai::RopeDist(P.Side[0], P.Pos[0]) < Ai.Reach().CellDoor)
				{
					Ai.PressCommand(+ESD2CpuButtons::Square);
				}
				Flag = 1;
			}
			return Continue;
		}
	};

	/** 0x3D Act_LadderGrab (FUN_80060A8C / FUN_80060AF4), proposed only by EvalLadderTop (FUN_8005623C: cmd 0x093D, the
	 *  CPU on the ladder top 0x640): no abort check; not near (VeryNear) the ring centre it ORs "the direction" of the raw
	 *  12-bit angle to the centre into the pad (SD2 passes the angle, not AngleToDir8 of it, to FUN_8005A0FC: the u16 at
	 *  0x80088DE0 + 2 * angle, far past the 8-entry d-pad table - SD2AiPadTableWide.inl, so a ladder set up far from the
	 *  centre gets whatever bits lie there), then chains action 1 at once: press +0xB4 = 9, Circle = the grab 0x642 (with
	 *  a stick 0x643, the leap off). Recomp rec_ladder_cpu1: 0x641 -> 0x640, act 1 par 9 btn 0x20 -> 0x642. */
	class FActToCentrePress : public FA
	{
	public:
		FActToCentrePress(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
		{
			Dir = -1;
		}
		virtual int32 Update() override
		{
			const FSD2AiPerception& P = Ai.P;
			if (SD2::Dist(0, 0, (int16)P.Pos[0].X, (int16)P.Pos[0].Z) > Ai.Reach().VeryNear)
			{
				const int32 Angle = SD2Ai::AngleToMiddle(P.Pos[0]);
				Ai.Buttons |= SD2::HasOriginalFaults() ? SD2Ai::DirPadRaw((int16)Angle) : SD2Ai::DirPad(SD2Ai::AngleToDir8(Angle));   // he leaps toward it
			}
			return +ESD2CpuAction::Press;
		}
	};

	/** override 0x4D Ovr_PullDownClimber (FUN_8005FE70 / FUN_8005FEDC), requested by B_CageClimbWatch (0x80058030, rule
	 *  BB) when the target climbs the cage (W+0x224 & 0x400000) and I stand / walk. +0x30 = his side at the request;
	 *  no abort check. Ends when he no longer climbs or changed side. d = my distance to that side's rope line: PullDown ->
	 *  Left / Right + Cross on odd match ticks (cmd 6); Climber -> walk to that side; farther: walking -> hold the side
	 *  and Triangle on odd match ticks (until +0x20), running -> +0x20 = 1 (SD2 has a Cross under 2000 there too: he is never that near). */
	class FOvrPullDownClimber : public FA
	{
	public:
		int32 HisSide = 0;                                           // +0x30

		FOvrPullDownClimber(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
		{
			HisSide = Ai.P.Side[1];
		}
		virtual int32 Update() override
		{
			const FSD2AiPerception& P = Ai.P;
			if (!(P.St[1] & SD2State::OnLadderOrCage) || HisSide != P.Side[1])
			{
				return End;
			}
			const bool bOdd = (Ai.Shared().MatchTick & 1) != 0;
			const int32 D = SD2Ai::RopeDist(HisSide, P.Pos[0]);
			if (D <= Ai.Reach().Climber)
			{
				if (D < Ai.Reach().PullDown)
				{
					if (bOdd)
					{
						Ai.PressCommand(+ESD2CpuButtons::CrossSideways);
					}
				}
				else
				{
					HoldDir(P.Side[1] << 1);
				}
				return Continue;
			}
			if (!(P.St[0] & SD2State::Runs))
			{
				if (Flag == 0)
				{
					HoldDir(P.Side[1] << 1);
					if (bOdd)
					{
						Ai.PressCommand(+ESD2CpuButtons::Triangle);
					}
				}
				return Continue;
			}
			Flag = 1;
			return Continue;
		}
	};
}

void SD2AiRegisterCell(FSD2AiActionRegistry& R)
{
	using Reg = FSD2AiActionRegistry;
	for (uint8 Id : { 0x3F, 0x4C }) R.RegisterAction(Id, &Reg::New<FActClimbCage>);
	R.RegisterAction(+ESD2CpuAction::RunOutOfTheCell, &Reg::New<FActCellRunOut>);
	R.RegisterAction(+ESD2CpuAction::GoToTheMiddleAndPress, &Reg::New<FActToCentrePress>);
	R.RegisterOverride(+ESD2CpuAction::PullTheClimberDown, &Reg::New<FOvrPullDownClimber>);
}
