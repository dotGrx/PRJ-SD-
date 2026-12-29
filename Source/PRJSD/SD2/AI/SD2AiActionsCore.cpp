// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
//
// CPU AI wave-1 actions (RE/ai_architecture_findings.md 3.4): the press / mash family (incl. the reversal 0x54),
// the struggle 0x53, the in-ring movement (circle, approach, back off, sidestep, corner, centre, runs, stop),
// the grapples (grab then press / whip), the ground approach and the pin, the finisher override 0x4A, entering the
// ring (count-out return 0x1F) and the target switch 0x25. Registered by SD2AiRegisterCore (SD2_AI_REGISTER(Core)).

#include "SD2/AI/SD2CpuController.h"
#include "SD2/Data/SD2AiData.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Wrestler/SD2Locomotion.h"

namespace
{
	using FA = FSD2AiAction;

	/** FUN_8003F990: in the grapple hold (800 / 900, selector 0) */
	bool InHold(const FSD2AiBody& B)
	{
		return B.Sel == 0 && (B.Motion == SD2::Motions().Holds.Whip || B.Motion == SD2::Motions().Holds.WhipFromBehind);
	}

	/** 1 / 0x54 / 0x56 / 0x58 Act_Press (FUN_8005A9A0 / FUN_8005AA70): press +0xB4 once when the counter runs out, or again and again */
	class FActPress : public FA
	{
	public:
		using FA::FA;
		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				return End;
			}
			if (Counter == 0 || (Every != 0 && Counter % Every == 0))
			{
				Ai.PressCommand(Ai.Param);
			}
			return Continue;
		}
	};

	/** 2 Act_Mash5 (FUN_8005AADC / FUN_8005AB50): +0xB4 again and again (strike flurry) */
	class FActMash5 : public FA
	{
	public:
		using FA::FA;
		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				return End;
			}
			if (Every != 0 && Counter % Every == 0)
			{
				Ai.PressCommand(Ai.Param);
				++Stage;
			}
			return Continue;
		}
	};

	/** 3 / 0x57 Act_MashX5 (FUN_8005ABD4 / FUN_8005AC98): +0xB4 on odd counter values (5 presses on alternate ticks), 0x57 after a wait */
	class FActMashX5 : public FA
	{
	public:
		using FA::FA;
		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				return End;
			}
			if (Counter < Frames && (Counter & 1))
			{
				Ai.PressCommand(Ai.Param);
			}
			return Continue;
		}
	};

	/** 0x53 Act_Struggle (FUN_8005AD00 / FUN_8005AD74); lying: hold the direction to the corner opposite the
	 *  target's; stunned: Circle on even / Cross on odd match ticks (fresh presses for the 2/256 recovery lottery) */
	class FActStruggle : public FA
	{
	public:
		using FA::FA;
		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				return End;
			}
			if (Ai.P.St[0] & (SD2State::FaceUp | SD2State::FaceDown))
			{
				Dir = DirToCorner((Ai.P.Corner[1] + 2) & 3);
				HoldDir((int16)Dir);
			}
			if (Ai.P.Body[0].Stun > 0)
			{
				Ai.PadOr((Ai.Shared().MatchTick & 1) ? SD2Pad::Cross : SD2Pad::Circle);
			}
			return Continue;
		}
	};

	/** 4 Act_CircleTarget (FUN_8005AE34 / FUN_8005AECC): the target's sector + 2, smoothed */
	class FActCircle : public FA
	{
	public:
		FActCircle(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
		{
			Dir = (SD2Ai::AngleToDir8(Ai.P.Angle) + 2) & 7;
		}
		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				return End;
			}
			HoldDirSmoothed((int16)Dir);
			return Continue;
		}
	};

	/** 5 Act_Approach (FUN_8005AF10 / FUN_8005AFDC): toward the target, from afar until somebody is near; nav says run -> 0xA; cage -> 4 */
	class FActApproach : public FA
	{
	public:
		FActApproach(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
		{
			if (((uint16)Ai.P.Dist > Ai.Reach().Near || (Ai.P.St[0] & SD2State::HasAThing)) && Ai.OverrideRun != +ESD2CpuAction::BreakThePin && Ai.OverrideRun != +ESD2CpuAction::SaveThePartner)
			{
				DownCooldown = 0;
				SetEnds(1);
			}
		}
		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				return End;
			}
			Dir = Ai.NavLookup();
			if (Dir == -1)
			{
				Dir = SD2Ai::AngleToDir8(Ai.P.Angle);
			}
			if (Dir >= 10)
			{
				return +ESD2CpuAction::RunAtTheTarget;
			}
			if (Ai.P.Body[0].bCage)
			{
				return +ESD2CpuAction::CircleTheTarget;
			}
			HoldDirSmoothed((int16)Dir);
			return Continue;
		}
	};

	/** 6 / 7 Act_BackOff / Act_Sidestep (FUN_8005B094.. / FUN_8005B178..): away (+4, smoothed) / aside (-2) */
	class FActBackOffSide : public FA
	{
	public:
		using FA::FA;
		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				return End;
			}
			const int32 S = SD2Ai::AngleToDir8(Ai.P.Angle);
			if (Id == +ESD2CpuAction::BackOff)
			{
				Dir = (S + 4) & 7;
				HoldDirSmoothed((int16)Dir);
			}
			else
			{
				Dir = (S - 2) & 7;
				HoldDir((int16)Dir);
			}
			return Continue;
		}
	};

	/** 8 Act_ToCorner (FUN_8005B25C / FUN_8005B2E4): to my nearest corner */
	class FActToCorner : public FA
	{
	public:
		FActToCorner(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
		{
			Point = Ai.P.Corner[0];
		}
		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				return End;
			}
			Dir = DirToCorner((int16)Point);
			HoldDirSmoothed((int16)Dir);
			return Continue;
		}
	};

	/** 9 Act_ToCentre (FUN_8005B344 / FUN_8005B41C): toward the centre, RAND % 3 sector wobble */
	class FActToCentre : public FA
	{
	public:
		FActToCentre(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
		{
			Dir = SD2Ai::AngleToDir8(SD2Ai::AngleToMiddle(Ai.P.Pos[0]));
			const int32 C = Ai.Shared().Rng.Mod3();
			if (C == 0) ++Dir;
			else if (C == 1) --Dir;
			Dir &= 7;
		}
		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				return End;
			}
			HoldDirSmoothed((int16)Dir);
			return Continue;
		}
	};

	/** 0xA Act_RunToTarget (FUN_8005B460 / FUN_8005B4D4): Triangle on odd ticks to run, then the
	 *  running Square on a striking target; abort -> 0xE (stop running) */
	class FActRunToTarget : public FA
	{
	public:
		using FA::FA;
		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				return +ESD2CpuAction::StopRunning;
			}
			int32 D = Ai.NavLookup();
			if (D < 10)
			{
				if (D != -1)
				{
					return +ESD2CpuAction::GoToTheTarget;
				}
			}
			else
			{
				D -= 10;
			}
			if (!(Ai.P.St[0] & SD2State::Runs))
			{
				HoldDir((int16)D);
				if ((Counter & 1) == 0)
				{
					return Continue;
				}
				Ai.PressCommand(+ESD2CpuButtons::Triangle);
			}
			else
			{
				if (RunAttackRoll())
				{
					if (Ai.P.St[1] & SD2State::Strikes) Ai.PressCommand(+ESD2CpuButtons::Square);
					if (Ai.P.St[1] & SD2State::Reaches) return +ESD2CpuAction::StopRunning;
				}
				Flag = 1;
			}
			return Continue;
		}
	};

	/** 0xB Act_RunPress (FUN_8005B5F0 / FUN_8005B664): Triangle until running, then near enough chain 1
	 *  (+0xB4 = the running attack) */
	class FActRunPress : public FA
	{
	public:
		using FA::FA;
		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				return +ESD2CpuAction::StopRunning;
			}
			if (!(Ai.P.St[0] & SD2State::Runs))
			{
				if (Flag != 0 || (Counter & 1) == 0)
				{
					return Continue;
				}
				Ai.PressCommand(+ESD2CpuButtons::Triangle);
				return Continue;
			}
			if (RunAttackRoll())
			{
				if (Ai.P.St[1] & SD2State::Strikes) Ai.PressCommand(+ESD2CpuButtons::Square);
				if (Ai.P.St[1] & SD2State::Reaches) return +ESD2CpuAction::StopRunning;
			}
			Flag = 1;
			SetEnds(1);
			if ((uint16)Ai.P.Dist >= Ai.Reach().RunningStrike)
			{
				return Continue;
			}
			if (Ai.P.Body[0].Motion != SD2::Motions().Run.Charges)
			{
				return +ESD2CpuAction::Press;
			}
			return Continue;
		}
	};

	/** 0xC / 0x4B Act_StepAsidePress (FUN_8005B780 / FUN_8005B870): two taps aside, then (neutral) chain 1 */
	class FActStepAsidePress : public FA
	{
	public:
		FActStepAsidePress(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
		{
			Dir = SD2Ai::AngleToDir8(Ai.P.Pos[0].Facing);
			Dir = (TargetFacingAway(0x800) ? Dir + 2 : Dir - 2) & 7;
		}
		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				return End;
			}
			if ((uint32)Stage < 2)
			{
				if ((Counter & 1) == 0)
				{
					return Continue;
				}
				HoldDir((int16)Dir);
				++Stage;
			}
			else if (Stage == 2 && (Ai.P.St[0] & SD2State::Stands))
			{
				return +ESD2CpuAction::Press;
			}
			return Continue;
		}
	};

	/** 0xE Act_StopRun (FUN_8005BAD0 / FUN_8005BB30): Triangle on odd match ticks while running; waits on a rebound */
	class FActStopRun : public FA
	{
	public:
		using FA::FA;
		virtual int32 Update() override
		{
			const uint32 S = Ai.P.St[0];
			if (S & (SD2State::OffTheRopes | SD2State::PushesOffTheRopes))
			{
				return Continue;
			}
			if (!(S & SD2State::Runs))
			{
				return End;
			}
			if (Ai.Shared().MatchTick & 1)
			{
				Ai.PressCommand(+ESD2CpuButtons::Triangle);
			}
			return Continue;
		}
	};

	/** 0xF / 0x10 Act_ApproachLyingPress (FUN_8005BB98 / FUN_8005BC60): sub +0xC = 0x28 / 0x29 (to the head / feet
	 *  side), then sub +0x10 = approach 5, then chain 0x56 (delayed press of +0xB4) */
	class FActApproachLyingPress : public FA
	{
	public:
		FActApproachLyingPress(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
		{
			SubB->Make(Ai, 5);
			SubA->Make(Ai, Id == +ESD2CpuAction::GoToTheHeadAndPress ? +ESD2CpuAction::GoToTheHead : +ESD2CpuAction::GoToTheLegs);
		}
		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				return End;
			}
			if (Stage == 0)
			{
				if (!SubA->Run(Ai))
				{
					++Stage;
				}
			}
			else if (Stage == 1 && !SubB->Run(Ai))
			{
				++Stage;
				return +ESD2CpuAction::WaitAndPress;
			}
			return Continue;
		}
	};

	/** 0x11 Act_Pin (FUN_8005BCFC / FUN_8005BD90): approach (5), then chain 1 with +0xB4 = 0x11 (D + Circle cover);
	 *  drops a carried item with R1; I QUIT (C2) -> 0x26 (fetch the microphone); the casket (C8) ends it; needs falls (B4) and both legal, no rope break */
	class FActPin : public FA
	{
	public:
		FActPin(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
		{
			SubA->Make(Ai, 5);
			SubB->Make(Ai, 1);
		}
		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				return End;
			}
			const FSD2AiMatchSetup& S = Ai.Shared().Setup;
			const FSD2AiPerception& P = Ai.P;
			if (!S.bIQuit)
			{
				if (P.St[0] & SD2State::HasAThing)
				{
					Ai.PressCommand(+ESD2CpuButtons::R1);
					SubB->Run(Ai);
				}
			}
			else if (!(P.St[0] & SD2State::HasAThing))
			{
				return +ESD2CpuAction::FetchAThing;
			}
			if ((S.Falls != ESD2FallRule::None || S.bIQuit) && (S.Falls != ESD2FallRule::InTheRing || P.Loc[0] == SD2Location::Ring) && P.Body[0].Role == SD2Role::Legal && P.Body[1].Role == SD2Role::Legal
				&& (!P.Body[1].bAtRopes || !S.bRopeBreaks))
			{
				if (!SubA->Run(Ai))
				{
					Ai.Param = +ESD2CpuButtons::Cover;
					return +ESD2CpuAction::Press;
				}
				return Continue;
			}
			return End;
		}
	};

	/** 0x12 / 0x13 Act_ApproachDelayed (FUN_8005BF00 / FUN_8005BFBC): approach (5) then chain 0x56 / 0x57 */
	class FActApproachDelayed : public FA
	{
	public:
		FActApproachDelayed(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
		{
			SubA->Make(Ai, 5);
			Stage = Id == +ESD2CpuAction::GoWaitAndPress ? +ESD2CpuAction::WaitAndPress : +ESD2CpuAction::WaitAndPressFiveTimes;                        // +0x28 holds the chain id
		}
		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				return End;
			}
			return SubA->Run(Ai) ? Continue : Stage;
		}
	};

	/** 0x15..0x18 / 0x1A / 0x2A / 0x50 Act_GrappleThen (FUN_80060114 / FUN_80060334): Circle (grab), then in the hold
	 *  the whip direction (+0x32) and +0x30 on odd ticks (0x2A every tick); ends back in neutral */
	class FActGrappleThen : public FA
	{
	public:
		int32 Cmd = +ESD2CpuButtons::None;                                               // +0x30
		uint16 GDir = 0xFFFF;                                        // +0x32

		FActGrappleThen(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
		{
			const FSD2AiPerception& P = Ai.P;
			FSD2Rng& Rng = Ai.Shared().Rng;
			switch (Id)
			{
			case 0x15:                                               // my own side's rope
				GDir = (uint16)(((P.Side[0] + 2) * 2) & 7);
				break;
			case 0x16:                                               // a corner (tag: my team's corner)
			{
				const int32 Team = P.Body[0].Team;
				if (Ai.Shared().Setup.bTag && P.TeamCount[Team & 3] == 2)
				{
					GDir = (uint16)(Ai.Shared().Setup.Tag.CornerOf(Team) * 2 + 1);
				}
				else
				{
					GDir = (uint16)(((P.Corner[0] + 2) * 2 + 1) & 7);
				}
				break;
			}
			case 0x17:                                               // my quadrant's rope
				GDir = (uint16)(P.Side[0] << 1);
				break;
			case 0x50:
			case 0x2A:
				Cmd = Ai.Param;
				break;
			case 0x1A:
				if (P.Loc[0] == SD2Location::Ringside)
				{
					const int32 S2 = P.Side[0] * 2;
					GDir = (uint16)((Rng.Coin() == 0 ? S2 + 2 : S2 - 2) & 6);
				}
				else
				{
					GDir = (uint16)(Rng.Next() & 7);
				}
				break;
			case 0x18:
				if (P.Loc[0] == SD2Location::Ringside)
				{
					GDir = (uint16)SD2Ai::AngleToDir8(SD2Ai::AngleToMiddle(Ai.P.Pos[0]));
				}
				else
				{
					GDir = (uint16)(Rng.Next() & 7);
				}
				break;
			default:
				break;
			}
		}
		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				return End;
			}
			if (Stage == 0)
			{
				Ai.PressCommand(+ESD2CpuButtons::WhipCircle);
				++Stage;
				return Continue;
			}
			if (Stage != 1)
			{
				return Continue;
			}
			if (InHold(Ai.P.Body[0]))
			{
				HoldDir((int16)GDir);
				if ((Counter & 1) || Id == +ESD2CpuAction::GrappleForTheMatch)
				{
					Ai.PressCommand((uint16)Cmd);
				}
			}
			return (Ai.P.St[0] & (SD2State::Stands | SD2State::Walks)) ? End : Continue;
		}
	};

	/** 0x1F Act_EnterRing (FUN_8005C938 / FUN_8005CA64): on the floor walk to my side's apron, R1 (or Triangle) at the
	 *  apron box on odd ticks, holding the direction into the ring (through the gap between the announce tables).
	 *  HELL IN A CELL (C9): he has longer, and the walk is a door hunt: the ctor asks for the doors, the nearest first (SD2's table
	 *  0x80088E00 [my side * 16 + my corner * 4 + i]), and for the first one knocked out (DAT_80080E41) makes the way round the ring
	 *  0x2C / 0x2D toward it in sub slot +0xC; stage 0 walks that way every tick and moves on only before the middle of my side with my
	 *  side's door out. With no door out there is no way: he waits there until his time is up */
	class FActEnterRing : public FA
	{
	public:
		int32 Range = 0;                                             // +0x30

		FActEnterRing(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
		{
			Range = Ai.Reach().Apron;
			if (Ai.Shared().Setup.bCell)
			{
				Range = Ai.Reach().CellDoorway;
				// his own side, the one round his corner (corner c lies between the sides c and c + 1), the one round the other, the far one
				const int32 Side = Ai.P.Side[0] & 3, Corner = Ai.P.Corner[0] & 3, Round = Corner == Side ? 1 : 3;
				for (const int32 Next : { 0, Round, 4 - Round, 2 })
				{
					const int32 Door = (Side + Next) & 3;
					if (Ai.CellDoorOut(Door))
					{
						SubA->Make(Ai, SD2Ai::WayRound(Corner, Door) ? +ESD2CpuAction::WalkRoundTheOtherWay : +ESD2CpuAction::WalkRoundOneWay);
						break;
					}
				}
			}
		}
		virtual int32 Update() override
		{
			if (AbortCheck() == End || Ai.P.Loc[0] != SD2Location::Ringside)
			{
				return End;
			}
			const FSD2AiPerception& P = Ai.P;
			const bool bCell = Ai.Shared().Setup.bCell;
			if (Stage == 0)
			{
				if (bCell)
				{
					SubA->Run(Ai);
				}
				const int32 C = ApronApproachDir();
				if (-Range < C && C < Range)
				{
					if (!bCell || Ai.CellDoorOut(P.Side[0]))
					{
						++Stage;
					}
				}
				else if (!bCell)
				{
					HoldDir((int16)Dir);
				}
			}
			if (Stage == 1)
			{
				if (P.Body[0].bApron && (Counter & 1))
				{
					const bool bRoll = !Ai.IsCountedOutSoon() && !(P.St[0] & SD2State::HasAThing)
						&& !(P.St[1] & SD2State::Pins) && (Ai.Shared().Rng.Coin() == 0 || P.Body[0].Role != SD2Role::Legal);
					Ai.PressCommand(bRoll ? +ESD2CpuButtons::R1Again : +ESD2CpuButtons::Triangle);
				}
				Dir = (P.Side[0] * 2 + 4) & 7;
				AvoidTables(Dir, 5, 3);
				HoldDir((int16)Dir);
			}
			return Continue;
		}
	};

	/** 0x25 Act_SwitchTarget (FUN_8005D274 / FUN_8005D2D4): R2 on odd match ticks until W+0x328 == +0xC2 */
	class FActSwitchTarget : public FA
	{
	public:
		using FA::FA;
		virtual int32 Update() override
		{
			const FSD2Fighter* W = Ai.FighterAt(Ai.SwitchSlot);
			if (!W || (uint8)(W->MatchRole - 4) <= 1 || Ai.P.Body[1].Slot == Ai.SwitchSlot || !(W->Flags & 1))
			{
				return End;
			}
			if (Ai.Shared().MatchTick & 1)
			{
				Ai.PressCommand(+ESD2CpuButtons::R2);
			}
			return Continue;
		}
	};

	/** 0x28 / 0x29 Act_ToLyingSide (FUN_8005E37C / FUN_8005E420): to the head (0x28) / feet (0x29) side of a lying
	 *  target; there it ends */
	class FActToLyingSide : public FA
	{
	public:
		int32 Side = 0;                                              // +0x30

		FActToLyingSide(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
		{
			Side = Id == +ESD2CpuAction::GoToTheHead ? 1 : 0;
		}
		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				return End;
			}
			Dir = SD2Ai::AngleToDir8(Ai.P.Angle);
			const uint32 T = Ai.P.St[1];
			if (T & SD2State::FaceUp)
			{
				Dir = (((int32)TargetFacingAway(0x800) == Side) ? Dir + 2 : Dir - 2) & 7;
			}
			else if (T & SD2State::FaceDown)
			{
				Dir = (((int32)TargetFacingAway(0x800) != Side) ? Dir + 2 : Dir - 2) & 7;
			}
			HoldDir((int16)Dir);
			return Continue;
		}
	};

	/** override 0x4A Ovr_Finisher (FUN_8005F960 / FUN_8005F9DC): +0xB4 = 0x1D (L1) through sub 3, wait for the
	 *  special motion (W+0x1F4) to start and end, then the follow-up (weapon / ladder / cage by rule, or the pin) */
	class FOvrFinisher : public FA
	{
	public:
		FOvrFinisher(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
		{
			SubA->Make(Ai, 3);
		}
		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				return End;
			}
			FSD2AiBody& Me = Ai.P.Body[0];
			switch (Stage)
			{
			case 0:
				Ai.Param = +ESD2CpuButtons::L1;
				SubA->Run(Ai);
				break;
			case 1:
				if (Me.SpecialMotion == -1)
				{
					return End;                                      // the finisher did not start
				}
				SetEnds(1);
				break;
			case 2:
				if (Me.SpecialMotion == Me.Motion)
				{
					return Continue;
				}
				Me.SpecialMotion = -1;
				if (Ai.GetSelf())
				{
					Ai.GetSelf()->SpecialMotion = -1;
				}
				SetEnds(0);
				break;
			case 3:
			{
				const FSD2AiMatchSetup& S = Ai.Shared().Setup;
				uint8 Follow;
				if (S.bIQuit) Follow = +ESD2CpuAction::FetchAThing;
				else if (S.bLadder) Follow = +ESD2CpuAction::ClimbTheLadder;
				else if (S.bCage && !S.bCell)
				{
					Follow = +ESD2CpuAction::ClimbTheCage;
					SetEnds(1);
				}
				else
				{
					if (S.bCasket || S.bTables || (S.bCell && Ai.P.Loc[0] != SD2Location::Ring))
					{
						return End;
					}
					if ((Ai.P.St[0] & (SD2State::Stands | SD2State::Walks)) && Ai.P.B2)
					{
						SubA->Make(Ai, 0x11);                        // pin him
						++Stage;
					}
					return Ai.P.B1 ? End : Continue;
				}
				SubA->Make(Ai, Follow);
				break;
			}
			case 4:
				return SubA->Run(Ai) ? Continue : End;
			default:
				return Continue;
			}
			++Stage;
			return Continue;
		}
	};
}

void SD2AiRegisterCore(FSD2AiActionRegistry& R)
{
	using Reg = FSD2AiActionRegistry;
	for (uint8 Id : { 0x01, 0x54, 0x56, 0x58 }) R.RegisterAction(Id, &Reg::New<FActPress>);
	R.RegisterAction(+ESD2CpuAction::KeepPressing, &Reg::New<FActMash5>);
	for (uint8 Id : { 0x03, 0x57 }) R.RegisterAction(Id, &Reg::New<FActMashX5>);
	R.RegisterAction(+ESD2CpuAction::CircleTheTarget, &Reg::New<FActCircle>);
	R.RegisterAction(+ESD2CpuAction::GoToTheTarget, &Reg::New<FActApproach>);
	for (uint8 Id : { 0x06, 0x07 }) R.RegisterAction(Id, &Reg::New<FActBackOffSide>);
	R.RegisterAction(+ESD2CpuAction::GoToACorner, &Reg::New<FActToCorner>);
	R.RegisterAction(+ESD2CpuAction::GoToTheMiddle, &Reg::New<FActToCentre>);
	R.RegisterAction(+ESD2CpuAction::RunAtTheTarget, &Reg::New<FActRunToTarget>);
	R.RegisterAction(+ESD2CpuAction::RunAtTheTargetAndPress, &Reg::New<FActRunPress>);
	for (uint8 Id : { 0x0C, 0x4B }) R.RegisterAction(Id, &Reg::New<FActStepAsidePress>);
	R.RegisterAction(+ESD2CpuAction::StopRunning, &Reg::New<FActStopRun>);
	for (uint8 Id : { 0x0F, 0x10 }) R.RegisterAction(Id, &Reg::New<FActApproachLyingPress>);
	R.RegisterAction(+ESD2CpuAction::Pin, &Reg::New<FActPin>);
	for (uint8 Id : { 0x12, 0x13 }) R.RegisterAction(Id, &Reg::New<FActApproachDelayed>);
	for (uint8 Id : { 0x15, 0x16, 0x17, 0x18, 0x1A, 0x2A, 0x50 }) R.RegisterAction(Id, &Reg::New<FActGrappleThen>);
	R.RegisterAction(+ESD2CpuAction::EnterTheRing, &Reg::New<FActEnterRing>);
	R.RegisterAction(+ESD2CpuAction::SwitchTheTarget, &Reg::New<FActSwitchTarget>);
	for (uint8 Id : { 0x28, 0x29 }) R.RegisterAction(Id, &Reg::New<FActToLyingSide>);
	R.RegisterAction(+ESD2CpuAction::Struggle, &Reg::New<FActStruggle>);

	// override table 0x80012560 (same classes)
	for (uint8 Id : { 0x01, 0x54 }) R.RegisterOverride(Id, &Reg::New<FActPress>);
	R.RegisterOverride(+ESD2CpuAction::WhipIntoTheNearestRopes, &Reg::New<FActGrappleThen>);
	R.RegisterOverride(+ESD2CpuAction::EnterTheRing, &Reg::New<FActEnterRing>);
	R.RegisterOverride(+ESD2CpuAction::Finisher, &Reg::New<FOvrFinisher>);
}
