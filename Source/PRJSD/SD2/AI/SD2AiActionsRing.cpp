// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
//
// CPU AI wave-2 actions, in-ring offence: the corner / top-rope dive, the rope runners, the pin breaks
// (RE/ai_architecture_findings.md 3.4). Registered by SD2AiRegisterRing (SD2_AI_REGISTER(Ring)).
//
// Ported from the match overlay disassembly (RAM dump; the Ghidra listing drops arguments of FUN_8005356C /
// FUN_8005A088 here). Who creates them:
//   0x14        evaluator, target dazed / lying / on a table near (cmd param<<8 | 0x94, param 1/3/4/2/5)
//   0x1B / 0x1C evaluator, both in the ring, target running at me / rebounding off the ropes (weight 0xFFFF)
//   0x1D / 0x1E evaluator, self in the ring and target outside (FUN_800561B4 list 0x80088DCC: 0x019D / 0x019E)
//   0x27 / 0x4F override table only, requested by B_SavePartner FUN_800579C4 (handicap / free-for-all / tag;
//               in a one-on-one match the man being pinned is the AI itself, so they are never requested)

#include "SD2/AI/SD2CpuController.h"
#include "SD2/Data/SD2AiData.h"
#include "SD2/Wrestler/SD2Fighter.h"

namespace
{
	using FA = FSD2AiAction;

	/** FUN_8005A93C: +0x18 = the direction along the target's rope line toward him (target on a z side: left /
	 *  right, on an x side: down / up). Pad Down = -z, Left = -x. */
	void LineUpDir(FA& A)
	{
		const FSD2AiPerception& P = A.Ai.P;
		if (P.Side[1] & 1)
		{
			A.Dir = (int16)P.Pos[1].Z < (int16)P.Pos[0].Z ? 0 : 4;
		}
		else
		{
			A.Dir = (int16)P.Pos[1].X < (int16)P.Pos[0].X ? 2 : 6;
		}
	}

	/** 0x14 Act_ClimbCornerDive (ctor FUN_8005C008, update FUN_8005C084): run toward the target's corner
	 *  (Triangle on odd counter values; the stage ends on any abort or on the floor), walk into it (smoothed),
	 *  climb (FUN_8005C238: direction into my corner + R1 on odd match ticks) and, on the top rope, chain 1
	 *  (+0xB4 = the dive command the evaluator set: 1 X, 3 D+X, 4 L+X, 2 U+X, 5 R+X) */
	class FActCornerDive : public FA
	{
	public:
		FActCornerDive(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
		{
			Point = Ai.P.Corner[1];                                  // +0x14 (the corner he is going to)
		}
		/** FUN_8005C238: false once on the top rope (0x40000) or a table top (0x8000) */
		bool Climb()
		{
			const FSD2AiPerception& P = Ai.P;
			if (P.St[0] & (SD2State::StandsOnATable | SD2State::OnTheTopRope))
			{
				return false;
			}
			Dir = (P.Loc[0] == SD2Location::Ring ? P.Corner[0] * 2 + 1 : P.Corner[0] * 2 + 5) & 7;
			if (Ai.Shared().MatchTick & 1)
			{
				Ai.PressCommand(+ESD2CpuButtons::R1);
			}
			HoldDir((int16)Dir);
			return true;
		}
		virtual int32 Update() override
		{
			const FSD2AiPerception& P = Ai.P;
			switch (Stage)
			{
			case 0:
				SetEnds(0);                                          // he runs
				if (AbortCheck() == End || P.Loc[0] == SD2Location::Ringside)
				{
					++Stage;
					return Continue;
				}
				if (P.St[0] & SD2State::Runs)
				{
					Flag = 1;                                        // running: it ends when he stops
					return Continue;
				}
				HoldDir((P.Corner[1] * 2 + 1) & 7);
				if (Counter & 1)
				{
					Ai.PressCommand(+ESD2CpuButtons::Triangle);
				}
				return Continue;
			case 1:
				SetEnds(1);                                          // he walks into the corner
				if (AbortCheck() == End)
				{
					return End;
				}
				Dir = DirToCorner(P.Corner[1]);
				HoldDirSmoothed((int16)Dir);
				SetEnds(2);                                          // he is there (+0x14) or already up
				if (AbortCheck() == End || (P.St[0] & SD2State::OnTheTopRope))
				{
					++Stage;
				}
				return Continue;
			case 2:
				SetEnds(3);                                          // he climbs
				if (AbortCheck() == End)
				{
					return End;
				}
				return Climb() ? Continue : 1;
			default:
				return Continue;
			}
		}
	};

	/** 0x1B Act_EvadeRunner (FUN_8005C2E8 / FUN_8005C364): while the runner comes nearly at me hold the
	 *  direction 90 degrees off his line; returns 0 (ends, no evaluator this tick) when he runs straight at me */
	class FActEvadeRunner : public FA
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
			const FSD2AiSenses& N = Ai.Senses();
			int32 Off = ((int32)(uint16)P.Angle - (int32)(int16)P.Pos[1].Facing + 0x800) & 0xFFF;   // 0: he runs straight at me
			Off = Off > 0x800 ? Off - 0x1000 : Off;
			if (Off < N.StraightAhead && Off > -N.StraightAhead)
			{
				return 0;
			}
			if (FMath::Abs(Off) < N.Faces)
			{
				Dir = (SD2Ai::AngleToDir8(P.Angle) + (Off < 0 ? -2 : 2)) & 7;
				HoldDir((int16)Dir);
			}
			return Continue;
		}
	};

	/** 0x1C Act_LineUpRunner (FUN_8005C434 / FUN_8005C4AC): step across the line of a man rebounding
	 *  off the ropes while he comes past me, not too near and not too far away */
	class FActLineUpRunner : public FA
	{
	public:
		using FA::FA;
		virtual int32 Update() override
		{
			const FSD2AiPerception& P = Ai.P;
			LineUpDir(*this);
			const int32 D = FMath::Abs((Dir & 2) ? (int16)P.Pos[0].X - (int16)P.Pos[1].X : (int16)P.Pos[0].Z - (int16)P.Pos[1].Z);
			if (AbortCheck() == End || D < Ai.Reach().BesideTheRunner || D > Ai.Reach().Near)
			{
				return End;
			}
			HoldDir((int16)Dir);
			return Continue;
		}
	};

	/** 0x1D Act_RopeRunSquare (FUN_8005C564 / FUN_8005C5E0) and 0x1E Act_RopeRunStrike (FUN_8005C76C / FUN_8005C7E8), target outside (it
	 *  ends when they are in the same place): line up with him, 0x1D walks away from his side (RunUp), Triangle (run), Square near his ropes
	 *  (RopeStrike), chain 1 (+0xB4) at them (RopeJump); 0x1E walks to his side's ropes, Triangle, chain 1. Not lined up at the Triangle ->
	 *  back to stage 0. An abort chains 0xE (stop running). */
	class FActRopeRun : public FA
	{
	public:
		using FA::FA;
		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				return +ESD2CpuAction::StopRunning;
			}
			const FSD2AiPerception& P = Ai.P;
			const FSD2AiDistances& D = Ai.Reach();
			const int32 DX = FMath::Abs((int16)P.Pos[0].X - (int16)P.Pos[1].X), DZ = FMath::Abs((int16)P.Pos[0].Z - (int16)P.Pos[1].Z);
			const int32 Q = P.Side[1];
			const int32 ToHisRopes = SD2Ai::RopeDist(Q, P.Pos[0]);
			const bool bLined = DX < D.InLine || DZ < D.InLine;
			switch (Stage)
			{
			case 0:
				LineUpDir(*this);
				if (bLined)
				{
					++Stage;
				}
				HoldDir((int16)Dir);
				return Continue;
			case 1:
				if (Id == +ESD2CpuAction::RunTheRopes)
				{
					Dir = ((Q + 6) & 3) << 1;                        // away from his side: a run-up
					if (ToHisRopes > D.RunUp)
					{
						++Stage;
					}
				}
				else
				{
					Dir = Q << 1;                                    // to his side's ropes
					if (ToHisRopes < D.RopeJump)
					{
						++Stage;
					}
				}
				HoldDir((int16)Dir);
				return Continue;
			case 2:
				if (bLined)
				{
					Ai.PressCommand(+ESD2CpuButtons::Triangle);
					++Stage;
				}
				else
				{
					Stage = 0;
				}
				return Continue;
			case 3:
				if (Id == +ESD2CpuAction::RunTheRopesAndStrike)
				{
					return ToHisRopes < D.RopeJump ? +ESD2CpuAction::Press : Continue;
				}
				if (ToHisRopes < D.RopeStrike)
				{
					Ai.PressCommand(+ESD2CpuButtons::Square);
					++Stage;
				}
				return Continue;
			case 4:
				return (Id == +ESD2CpuAction::RunTheRopes && ToHisRopes < D.RopeJump) ? +ESD2CpuAction::Press : Continue;
			default:
				return Continue;
			}
		}
	};

	/**
	 *  Pin-break overrides, base FUN_8005D9C0 (+0x30 = the man to go after, Stage +0x28 = the sub-action id
	 *  running in SubA +0x0C). Every tick, in this order (each step only when nothing runs, Stage == 0):
	 *    FUN_8005DA34 reaching for a tag (st 0x40000000), not a human slot: R1 through sub 1
	 *    FUN_8005DAB4 my target is not him: switch target (sub 0x25, +0xC2 = his slot)
	 *    FUN_8005DB20 on the apron (st 0x20000000): step in (0x48 when he is in the ring or the target is in
	 *                 motion 0x7A, 0x47 when he is on the floor)
	 *    FUN_8005DBD0 not where he is: enter the ring (0x1F) / leave it (0x55)
	 *    FUN_8005DC58 standing on a table (st 0x8000): Cross presses (sub 3, +0xB4 = 1)
	 *    the class's attack step (FUN_8005DCC0 / FUN_8005DE5C)
	 *    FUN_8005DFC8 run SubA; when it is done Stage = 0
	 */
	class FOvrPinSave : public FA
	{
	public:
		const FSD2Fighter* Pinner = nullptr;                         // +0x30

		using FA::FA;

		void Steps()
		{
			const FSD2AiPerception& P = Ai.P;
			if (Stage == 0 && (P.St[0] & SD2State::ReachesForTheTag) && !P.Body[0].bHumanSlot)
			{
				Ai.Param = +ESD2CpuButtons::R1;
				SubA->Make(Ai, 1);
				Stage = 1;
			}
			if (Stage == 0 && P.Body[1].Slot != Pinner->Index)
			{
				Ai.SwitchSlot = (uint8)Pinner->Index;
				SubA->Make(Ai, 0x25);
				Stage = +ESD2CpuAction::SwitchTheTarget;
			}
			if (Stage == 0 && (P.St[0] & SD2State::OnTheApron))
			{
				if (Pinner->Location == SD2Location::Ring || P.Body[1].Motion == SD2::Motions().Apron.StepsOneWay)
				{
					Sub(+ESD2CpuAction::LeaveTheApron);
				}
				else if (Pinner->Location == SD2Location::Ringside)
				{
					Sub(+ESD2CpuAction::LeaveTheApronAndWalk);
				}
			}
			if (Stage == 0 && P.Loc[0] != Pinner->Location)
			{
				if (P.Loc[0] == SD2Location::Ringside)
				{
					Sub(+ESD2CpuAction::EnterTheRing);
				}
				else if (P.Loc[0] == SD2Location::Ring)
				{
					Sub(+ESD2CpuAction::LeaveTowardsTheTarget);
				}
			}
			if (Stage == 0 && (P.St[0] & SD2State::StandsOnATable))
			{
				Ai.Param = +ESD2CpuButtons::Cross;
				Sub(+ESD2CpuAction::PressFiveTimes);
			}
		}

		/** a sub-action id into Stage and SubA */
		void Sub(uint8 SubId)
		{
			Stage = SubId;
			SubA->Make(Ai, SubId);
		}

		/** the attack steps' common gates: same location as him, me idle / walking, he is my target */
		bool AttackGates() const
		{
			const FSD2AiPerception& P = Ai.P;
			return P.Loc[0] == Pinner->Location && (P.St[0] & (SD2State::Stands | SD2State::Walks)) && P.Body[1].Slot == Pinner->Index;
		}

		/** FUN_8005DFC8 */
		void RunSub()
		{
			if (!SubA->Run(Ai))
			{
				Stage = 0;
			}
		}
	};

	/** override 0x27 Ovr_BreakPin (ctor FUN_8005E004, update FUN_8005E124): the man in a pin hold (a special
	 *  referee: the other referee); attack step FUN_8005DCC0: near (carrying: PinWalk) and facing ->
	 *  Cross (sub 1), near not facing -> back off (6, PinBackOff) / approach (5); farther (PinWalk, or the other man
	 *  PinOther) -> approach (5, floor 0x22); else run (0xA, floor 0x24); those two are re-made every tick.
	 *  Ends when the referee stops counting (state != 1). */
	class FOvrBreakPin : public FOvrPinSave
	{
	public:
		FOvrBreakPin(FSD2CpuController& InAi, uint8 InId) : FOvrPinSave(InAi, InId)
		{
			const bool bRefAi = SelfControlType() == ESD2MatchRole::Referee;
			for (int32 s = 0; s < 4; ++s)
			{
				const FSD2Fighter* W = Ai.FighterAt(s);
				if (!W)
				{
					continue;
				}
				if (bRefAi ? (W != Ai.GetSelf() && W->ControlType == ESD2MatchRole::Referee) : (W->StateWord & SD2State::Pins) != 0)
				{
					Pinner = W;
					break;
				}
			}
		}
		ESD2MatchRole SelfControlType() const
		{
			return Ai.GetSelf() ? Ai.GetSelf()->ControlType : Ai.P.Body[0].ControlType;
		}
		virtual int32 Update() override
		{
			if (SelfControlType() == ESD2MatchRole::Referee)
			{
				// FUN_8003F948(0xBE): someone in motion 0xBE
				bool bAny = false;
				for (int32 s = 0; s < 4 && !bAny; ++s)
				{
					const FSD2Fighter* W = Ai.FighterAt(s);
					bAny = W && W->Runner.Id == SD2::Motions().Referee.CountsAPin;
				}
				if (!bAny || !Pinner)                                // !Pinner: port safety (SD2 reads through null)
				{
					return End;
				}
			}
			else if (!Pinner || Ai.RefState() != SD2RefereeState::CountsAPin)
			{
				return End;
			}
			Steps();
			Attack();
			RunSub();
			return Continue;
		}
		/** FUN_8005DCC0 */
		void Attack()
		{
			FSD2CpuController& A = Ai;
			const FSD2AiPerception& P = A.P;
			if (!AttackGates())
			{
				return;
			}
			const FSD2AiDistances& D = A.Reach();
			const uint16 Dist = (uint16)P.Dist;
			if (Dist <= D.PinWalk || (uint16)P.DistOther <= D.PinOther)
			{
				const bool bNear = Dist <= ((P.St[0] & SD2State::HasAThing) ? D.PinWalk : D.Near);
				if (bNear)
				{
					if (P.FacingTarget == 1)
					{
						if (Stage != 1)
						{
							A.Param = +ESD2CpuButtons::Cross;
							Sub(+ESD2CpuAction::Press);
						}
					}
					else if (Dist <= D.PinBackOff)
					{
						if (Stage != 6)
						{
							Sub(+ESD2CpuAction::BackOff);
						}
					}
					else if (Stage != 5)
					{
						Sub(+ESD2CpuAction::GoToTheTarget);
					}
					return;
				}
				Sub(P.Loc[0] == SD2Location::Ringside ? +ESD2CpuAction::FollowOutside : +ESD2CpuAction::GoToTheTarget);
				return;
			}
			Sub(P.Loc[0] == SD2Location::Ringside ? +ESD2CpuAction::RunAfterTheTargetOutside : +ESD2CpuAction::RunAtTheTarget);
		}
	};

	/** override 0x4F Ovr_SaveTeamMate (ctor FUN_8005E1EC, update FUN_8005E2F0): the first enemy who is not the man
	 *  my partner is paired with (and has role 1, or rule C1 off); attack step FUN_8005DE5C: near -> sub 1
	 *  with +0xB4 = 0x10 (Circle + a coin direction); nearer than PinWalk (or my partner is) -> approach (5; floor
	 *  0x22 when the path is blocked); else running Circle (0xB, +0xB4 = 9; floor 0x24 when blocked). */
	class FOvrSaveTeamMate : public FOvrPinSave
	{
	public:
		FOvrSaveTeamMate(FSD2CpuController& InAi, uint8 InId) : FOvrPinSave(InAi, InId)
		{
			const FSD2Fighter* Me = Ai.GetSelf();
			const FSD2Fighter* PartnerPaired = Ai.FighterAt(Ai.P.Body[3].PairedSlot);   // (+0x30)->+0x31C
			const bool bC1 = Ai.Shared().Setup.bTag;
			for (int32 s = 0; s < 4; ++s)
			{
				const FSD2Fighter* W = Ai.FighterAt(s);
				if (W && W != Me && W != PartnerPaired && W->TeamId() != Ai.P.Body[0].Team && (W->MatchRole == SD2Role::NotLegal || !bC1))
				{
					Pinner = W;
					break;
				}
			}
		}
		virtual int32 Update() override
		{
			if (!Pinner || Ai.RefState() != SD2RefereeState::CountsAPin)
			{
				return End;
			}
			Steps();
			Attack();
			RunSub();
			return Continue;
		}
		/** FUN_8005DE5C */
		void Attack()
		{
			FSD2CpuController& A = Ai;
			const FSD2AiPerception& P = A.P;
			if (!AttackGates())
			{
				return;
			}
			const FSD2AiDistances& D = A.Reach();
			const uint16 Dist = (uint16)P.Dist;
			if (Dist <= D.PinWalk || (uint16)P.DistPartner <= D.PinWalk)
			{
				if (Dist <= D.Near)
				{
					if (Stage != 1)
					{
						A.Param = +ESD2CpuButtons::CircleAnyWay;
						Sub(+ESD2CpuAction::Press);
					}
					return;
				}
				if (Stage == 0)
				{
					Sub((P.Loc[0] == SD2Location::Ringside && !A.PathClear(P.Pos[1])) ? +ESD2CpuAction::FollowOutside : +ESD2CpuAction::GoToTheTarget);
				}
				return;
			}
			if (Stage != 0)
			{
				return;
			}
			if (P.Loc[0] == SD2Location::Ringside && !A.PathClear(P.Pos[1]))
			{
				Sub(+ESD2CpuAction::RunAfterTheTargetOutside);
				return;
			}
			A.Param = +ESD2CpuButtons::Circle;
			Sub(+ESD2CpuAction::RunAtTheTargetAndPress);
		}
	};
}

void SD2AiRegisterRing(FSD2AiActionRegistry& R)
{
	using Reg = FSD2AiActionRegistry;
	// action table 0x80012400 (FUN_80059250)
	R.RegisterAction(+ESD2CpuAction::DiveOffTheCorner, &Reg::New<FActCornerDive>);
	R.RegisterAction(+ESD2CpuAction::GetOutOfTheRunnersWay, &Reg::New<FActEvadeRunner>);
	R.RegisterAction(+ESD2CpuAction::WaitInTheRunnersWay, &Reg::New<FActLineUpRunner>);
	for (uint8 Id : { 0x1D, 0x1E }) R.RegisterAction(Id, &Reg::New<FActRopeRun>);
	// override table 0x80012560 (FUN_80059900): of this file's ids only the pin breaks are in it
	R.RegisterOverride(+ESD2CpuAction::BreakThePin, &Reg::New<FOvrBreakPin>);
	R.RegisterOverride(+ESD2CpuAction::SaveThePartner, &Reg::New<FOvrSaveTeamMate>);
}
