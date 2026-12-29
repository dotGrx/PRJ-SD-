// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
//
// CPU AI wave-2 actions, outside the ring: leaving the ring, the floor chases and orbits, the reach-in from the floor,
// weapons (fetch, pin with item, throw)
// (RE/ai_architecture_findings.md 3.4). Registered by SD2AiRegisterOutside (SD2_AI_REGISTER(Outside)).
//
// Every class cites its SD2 constructor / update (factory FUN_80059250 = jump table 0x80012400, override factory
// FUN_80059900 = 0x80012560; the update is vtable +0x14 read from the RAM dumps). Stage navigation (the NavLookup /
// PathClear region tables of stages 3/4/7/0xF) is the controller's; on stage 0 NavLookup is always -1.
// Notes: RE/ai_port_notes.md section 8.

#include "SD2/AI/SD2CpuController.h"
#include "SD2/Data/SD2AiData.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Wrestler/SD2Locomotion.h"
#include "SD2/Arena/SD2Prop.h"

namespace
{
	using FA = FSD2AiAction;

	/** the shorter way round the ring from where he is to that side */
	uint8 OrbitBit(const FSD2CpuController& Ai, int32 Side)
	{
		return SD2Ai::WayRound(Ai.P.Corner[0], Side);
	}

	/** FUN_8003ABDC on a copy of a pos record (+6 z, +8 x): rotate by quadrant Q (the callers pass -side) */
	void RotateQuadrant(int32 Q, int32& X, int32& Z)
	{
		const int32 Z0 = (int16)Z, X0 = (int16)X;
		if (Q == 2 || Q == -2)
		{
			X = -X0;
			Z = -Z0;
		}
		else if (Q == 1 || Q == -3)
		{
			X = Z0;
			Z = -X0;
		}
		else if (Q == 3 || Q == -1)
		{
			X = -Z0;
			Z = X0;
		}
		X = (int16)X;
		Z = (int16)Z;
	}

	/** FUN_80053D38: a location byte is outside (not the ring 0, not the cage top 10) */
	uint8 IsOutsideLoc(uint8 Loc)
	{
		return (Loc == SD2Location::Ring || Loc == SD2Location::CellRoof) ? 0 : 1;
	}

	/** FUN_80050F0C: an item the AI goes for: resting / standing */
	bool UsableWeapon(const FSD2Prop* Pr)
	{
		return Pr && !Pr->Rules.bIgnoredByCpu && Pr->IsAtRest();
	}

	/** the item's position record +0xA0 (+2 facing, +6 z, +8 x): its body centre */
	FSD2AiPosRec ItemRec(const FSD2Prop& Pr)
	{
		FSD2AiPosRec R;
		R.Facing = Pr.Facing & 0xFFF;
		R.Z = (int16)Pr.Centre.Z;
		R.X = (int16)Pr.Centre.X;
		return R;
	}

	/** FUN_80053268 called again from inside an action: pad[slot] holds the base already, so the base keeps its own
	 *  Start / Select (or a human tag partner's apron bits) and this tick's AI buttons are dropped */
	void PadBaseAgain(FSD2CpuController& Ai)
	{
		const uint16 Slot = Ai.Base;
		Ai.Base = Slot & (SD2Pad::Select | SD2Pad::Start);
		if (Ai.P.Body[0].bHumanSlot && (Ai.P.St[0] & (SD2State::OnTheApron | SD2State::ReachesForTheTag)))
		{
			Ai.Base = (Ai.P.Side[0] & 1) ? (Slot & (SD2Pad::Up | SD2Pad::Down | SD2Pad::L2 | SD2Pad::R1 | SD2Pad::Cross | SD2Pad::Select | SD2Pad::Start)) : (Slot & (SD2Pad::Right | SD2Pad::Left | SD2Pad::L2 | SD2Pad::R1 | SD2Pad::Cross | SD2Pad::Select | SD2Pad::Start));
		}
		Ai.Buttons = 0;
	}

	/** 0xD / 0x55 Act_CrossRopes (FUN_8005B918 / FUN_8005B9E4): walk to my own (0xD) / the target's (0x55) side's
	 *  ropes, R1 there on odd counter values (Triangle while carrying); ends outside, on the count
	 *  or when his time is up. HELL IN A CELL (C9, read before the abort check): in the ring it chains 0x3C at
	 *  once (run out through a door, SD2AiActionsCell.cpp), on the floor / the roof it goes on (the roof edge's R1 is the
	 *  climb down 0x688); otherwise no ring exits (BC == 1) / cage (BB): ends at once */
	class FActCrossRopes : public FA
	{
	public:
		FActCrossRopes(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
		{
			Dir = (Id == +ESD2CpuAction::LeaveTheRing ? Ai.P.Side[0] : Ai.P.Side[1]) << 1;
		}
		virtual int32 Update() override
		{
			const FSD2AiMatchSetup& S = Ai.Shared().Setup;
			if (S.bCell)
			{
				if (Ai.P.Loc[0] == SD2Location::Ring)
				{
					return +ESD2CpuAction::RunOutOfTheCell;                                         // out of the cell through a door
				}
			}
			else if (S.bNoExits || S.bCage)
			{
				return End;
			}
			if (AbortCheck() == End)
			{
				return End;
			}
			if (AtRopeEdge() && (Counter & 1))
			{
				Ai.PressCommand((Ai.P.St[0] & SD2State::HasAThing) ? +ESD2CpuButtons::Triangle : +ESD2CpuButtons::R1Again);
			}
			HoldDir((int16)Dir);
			return Continue;
		}
	};

	/** 0x2C / 0x2D Act_OrbitWalk (FUN_8005E4FC / FUN_8005E5AC): walk round the ring on the floor, side by side
	 *  (+0x28 = the side I am on, +0x34 = -1 / +1 the way round, +0x30 = the hysteresis of the line along the
	 *  apron); no abort check: it ends with its owner */
	class FActOrbitWalk : public FA
	{
	public:
		bool bOutFirst = true;                                       // +0x30
		int32 Way = 0;                                               // +0x34

		FActOrbitWalk(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
		{
			Stage = Ai.P.Side[0];
			Way = Id == +ESD2CpuAction::WalkRoundOneWay ? -1 : 1;
		}
		virtual int32 Update() override
		{
			const FSD2AiPerception& P = Ai.P;
			int32 X = P.Pos[0].X, Z = P.Pos[0].Z;
			RotateQuadrant(-Stage, X, Z);
			Dir = ((Stage + Way) & 3) << 1;
			const FSD2AiRingside& R = Ai.Ringside();
			if (-X * Way > R.TurnsAt)
			{
				Stage = (Stage + Way) & 3;                               // past the corner: the next side
			}
			bOutFirst = -Z < (bOutFirst ? R.WalksOut : R.WalksNearest);
			if (bOutFirst)
			{
				Dir = Stage << 1;                                        // too close to the apron: step away first
			}
			if ((int16)P.Pos[0].Z > R.ComesBackFrom)
			{
				Dir = 0;
			}
			AvoidTables(4, Dir - Way, Dir - Way);
			HoldDir((int16)Dir);
			return Continue;
		}
	};

	/** 0x2E / 0x2F Act_OrbitRun (FUN_8005E6F0 / FUN_8005E798): run round the ring on the floor: Triangle on the
	 *  second tick of a clear straight to start, Triangle at a turn to stop */
	class FActOrbitRun : public FA
	{
	public:
		int32 Way = 0;                                               // +0x30
		int32 Go = 0;                                                // +0x34

		FActOrbitRun(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
		{
			Stage = Ai.P.Side[0];
			Way = Id == +ESD2CpuAction::RunRoundOneWay ? -1 : 1;
		}
		virtual int32 Update() override
		{
			const FSD2AiPerception& P = Ai.P;
			int32 X = P.Pos[0].X, Z = P.Pos[0].Z;
			RotateQuadrant(-Stage, X, Z);
			Go = 1;
			Dir = ((Stage + Way) & 3) << 1;
			const FSD2AiRingside& R = Ai.Ringside();
			if (-X * Way > R.TurnsAt)
			{
				if (!(P.St[0] & SD2State::Runs))
				{
					Go = -1;
				}
				else
				{
					Ai.PressCommand(+ESD2CpuButtons::Triangle);                               // running into the turn: stop
					Flag = 0;
				}
				Stage = (Stage + Way) & 3;
			}
			if (-Z < R.RunsNearest)
			{
				Go = -1;
				Dir = Stage << 1;
			}
			if ((int16)P.Pos[0].Z > R.ComesBackFrom)
			{
				Dir = 0;
				Go = -1;
			}
			if (AvoidTables(4, Dir - Way, Dir - Way))
			{
				Go = -1;
			}
			if (!(P.St[0] & SD2State::Runs) && Go == 1)
			{
				if (Flag == 1)
				{
					Ai.PressCommand(+ESD2CpuButtons::Triangle);
				}
				Flag = 1;
			}
			HoldDir((int16)Dir);
			return Continue;
		}
	};

	/** 0x21 Act_OrbitOutside (FUN_8005CCCC / FUN_8005CD5C): a walking orbit (sub 0x2C / 0x2D by a coin
	 *  in the constructor); back in the ring -> chain 4 (circle) */
	class FActOrbitOutside : public FA
	{
	public:
		FActOrbitOutside(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
		{
			SubA->Make(Ai, (uint8)(Ai.Shared().Rng.Coin() + 0x2C));
		}
		virtual int32 Update() override
		{
			if (Ai.P.Loc[0] != SD2Location::Ringside)
			{
				return +ESD2CpuAction::CircleTheTarget;
			}
			if (AbortCheck() == End)
			{
				return End;
			}
			return SubA->Run(Ai) ? Continue : End;
		}
	};

	/** 0x22 Act_ChaseOutside (FUN_8005CDD0 / FUN_8005CE68): a clear path (FUN_80053618) -> approach (sub 5,
	 *  held on for a while after the path closes), the ring in the way -> orbit toward his side; back in
	 *  the ring -> chain 5 */
	class FActChaseOutside : public FA
	{
	public:
		uint8 Hold30 = 0;                                            // +0x30

		FActChaseOutside(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
		{
			if ((uint16)Ai.P.Dist > Ai.Reach().Near)
			{
				DownCooldown = 0;
			}
		}
		virtual int32 Update() override
		{
			if (Ai.P.Loc[0] != SD2Location::Ringside)
			{
				return +ESD2CpuAction::GoToTheTarget;
			}
			if (AbortCheck() == End)
			{
				return End;
			}
			if (Ai.PathClear(Ai.P.Pos[1]))
			{
				Hold30 = (uint8)Ai.Senses().GoesStraightFor;
				if (Stage != 5)
				{
					SubA->Make(Ai, 5);
					Stage = 5;
				}
			}
			else if (Hold30 == 0)
			{
				if ((uint32)(Stage - +ESD2CpuAction::WalkRoundOneWay) > 1)
				{
					Stage = +ESD2CpuAction::WalkRoundOneWay + OrbitBit(Ai, Ai.P.Side[1]);
					SubA->Make(Ai, (uint8)Stage);
				}
				SubA->Run(Ai);
				return Continue;
			}
			else
			{
				--Hold30;
			}
			return SubA->Run(Ai) ? Continue : End;
		}
	};

	/** 0x23 Act_FleeOutside (FUN_8005CF90 / FUN_8005D00C): an orbit the longer way until he
	 *  is on the opposite side of the ring; back in the ring -> chain 6 (back off) */
	class FActFleeOutside : public FA
	{
	public:
		using FA::FA;
		virtual int32 Update() override
		{
			const FSD2AiPerception& P = Ai.P;
			if (P.Loc[0] != SD2Location::Ringside)
			{
				return +ESD2CpuAction::BackOff;
			}
			if (AbortCheck() == End)
			{
				return End;
			}
			if (P.Side[1] == ((P.Side[0] + 2) & 3))
			{
				return End;
			}
			if ((uint32)(Stage - +ESD2CpuAction::WalkRoundOneWay) > 1)
			{
				Stage = OrbitBit(Ai, P.Side[1]) ? +ESD2CpuAction::WalkRoundOneWay : +ESD2CpuAction::WalkRoundTheOtherWay;
				SubA->Make(Ai, (uint8)Stage);
			}
			SubA->Run(Ai);
			return Continue;
		}
	};

	/** 0x24 Act_RunChaseOutside (FUN_8005D0DC / FUN_8005D160): a clear path -> run at him (sub 10) until
	 *  that ends, the ring in the way -> run round it (sub +0x10 = 0x2E / 0x2F); abort or done -> chain 0xE (stop
	 *  running); back in the ring -> chain 10 */
	class FActRunChaseOutside : public FA
	{
	public:
		FActRunChaseOutside(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
		{
			SubA->Make(Ai, 10);
		}
		virtual int32 Update() override
		{
			if (Ai.P.Loc[0] != SD2Location::Ringside)
			{
				return +ESD2CpuAction::RunAtTheTarget;
			}
			if (AbortCheck() == End)
			{
				return +ESD2CpuAction::StopRunning;
			}
			if (Ai.P.St[0] & SD2State::Runs)
			{
				Flag = 1;
			}
			if (Ai.PathClear(Ai.P.Pos[1]))
			{
				if (Stage != 0)
				{
					return +ESD2CpuAction::StopRunning;
				}
				return SubA->Run(Ai) ? Continue : 0xE;
			}
			if ((uint32)(Stage - +ESD2CpuAction::RunRoundOneWay) > 1)
			{
				Stage = +ESD2CpuAction::RunRoundOneWay + OrbitBit(Ai, Ai.P.Side[1]);
				SubB->Make(Ai, (uint8)Stage);
			}
			SubB->Run(Ai);
			return Continue;
		}
	};

	/** 0x26 Act_FetchWeapon (FUN_8005D88C over FUN_8005D380 / update FUN_8005D4A4): the nearest usable item of the
	 *  item slots (FUN_8005D3F0; I QUIT, rule C2: slot 0 = the microphone); walk to it: out through my side's ropes, back in through
	 *  sub 0x1F, round the ring when the ring is in the way; beside it (PickUp) stop (FUN_80053268) and press
	 *  +0x30 (R1, pick up) on odd counter values when idle. Ends carrying, when it is gone, when his time is up. Stage 0 has no usable item (steps / announce tables only): it ends on its first update */
	class FActFetchWeapon : public FA
	{
	public:
		uint16 Cmd = +ESD2CpuButtons::R1;                                           // +0x30
		uint8 ItemLoc = 0;                                           // +0x32 item +0x19
		uint8 ItemOut = 0;                                           // +0x33 FUN_80053D38(item +0x19)
		uint16 ItemSide = 0;                                         // +0x34 FUN_80038D04(item record)
		uint16 ItemAngle = 0;                                        // +0x36
		uint8 Hold30 = 0;                                            // +0x38

		FActFetchWeapon(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
		{
			SubA->Make(Ai, 0x1F);                                    // FUN_8005D380
			const FSD2AiMatchSetup& S = Ai.Shared().Setup;
			const FSD2Fighter* Me = Ai.GetSelf();
			if (!S.bIQuit)
			{
				// FUN_8005D3F0: the nearest usable item (strictly nearer wins, slot order) to my pelvis
				int32 Best = MAX_int32;
				for (const FSD2Prop* Pr : FSD2Prop::BySlot(Me ? Me->Props : nullptr))
				{
					if (UsableWeapon(Pr))
					{
						const int32 D = SD2::Dist((int16)Pr->Centre.X, (int16)Pr->Centre.Z, (int16)Ai.P.Pos[0].X, (int16)Ai.P.Pos[0].Z);
						if (D < Best)
						{
							Weapon = Pr;
							Best = D;
						}
					}
				}
			}
			else if (const FSD2Prop* Mic = Me ? Me->ThingInSlot(0) : nullptr; UsableWeapon(Mic))
			{
				Weapon = Mic;                                    // I QUIT: item slot 0, the microphone (RE/i_quit_findings.md)
			}
			if (Weapon)
			{
				ItemSide = SD2Ai::RingSide(ItemRec(*Weapon));
				ItemLoc = Weapon->Location;
				ItemOut = IsOutsideLoc(Weapon->Location);
			}
			if (Ai.P.Body[0].Role != SD2Role::Legal && S.bIQuit)
			{
				Counter = 0;
			}
		}
		virtual int32 Update() override
		{
			const FSD2AiPerception& P = Ai.P;
			int32 D = 0;
			if (Weapon)
			{
				ItemAngle = (uint16)((0x1C00 - FSD2Locomotion::RAtan2((int16)Weapon->Z - (int16)P.Pos[0].Z, (int16)Weapon->X - (int16)P.Pos[0].X)) & 0xFFF);
				D = SD2::Dist((int16)Weapon->X, (int16)Weapon->Z, (int16)P.Pos[0].X, (int16)P.Pos[0].Z);
			}
			if (AbortCheck() == End)
			{
				return End;
			}
			// in the ring, the item outside: out through my side's ropes
			if (P.Out[0] == 0 && ItemOut == 1)
			{
				if (Ai.Shared().Setup.bCell)
				{
					return End;
				}
				if (AtRopeEdge())
				{
					HoldDir((int16)(P.Side[0] << 1));
					if (Counter & 1)
					{
						Ai.PressCommand(+ESD2CpuButtons::R1Again);
					}
				}
				else
				{
					HoldDirSmoothed((int16)SD2Ai::AngleToDir8(ItemAngle));
				}
			}
			// outside, the item in the ring: back in (sub 0x1F)
			if (P.Out[0] == 1 && ItemOut == 0)
			{
				SubA->Run(Ai);
			}
			// both in the ring
			if (P.Out[0] == 0 && ItemOut == 0)
			{
				HoldDirSmoothed((int16)SD2Ai::AngleToDir8(ItemAngle));
			}
			// both outside
			if (ItemOut == 1 && P.Out[0] == 1)
			{
				int32 Walk = -1;
				bool bWalk = true;
				if (ItemLoc == SD2Location::Ringside && P.Loc[0] == SD2Location::Ringside)
				{
					if (Ai.PathClear(ItemRec(*Weapon)))
					{
						Hold30 = (uint8)Ai.Senses().GoesStraightFor;
						Walk = SD2Ai::AngleToDir8(ItemAngle);
					}
					else if (Hold30 == 0)
					{
						if ((uint32)(Stage - +ESD2CpuAction::WalkRoundOneWay) > 1)
						{
							Stage = +ESD2CpuAction::WalkRoundOneWay + OrbitBit(Ai, ItemSide);
							SubA->Make(Ai, (uint8)Stage);
						}
						SubA->Run(Ai);
						bWalk = false;
					}
					else
					{
						--Hold30;
						Walk = SD2Ai::AngleToDir8(ItemAngle);
					}
				}
				else
				{
					// FUN_8005383C(AI, AI+0x78, item+0xA0) toward the item (stage region tables; -1 on the ring stages)
					Dir = Weapon ? Ai.NavLookup(ItemRec(*Weapon)) : -1;
					if (Dir == -1)
					{
						Walk = SD2Ai::AngleToDir8(ItemAngle);
					}
					else if (Dir > 9)
					{
						bWalk = false;
						if (P.St[0] & (SD2State::Stands | SD2State::Walks))
						{
							HoldDir((int16)(Dir - 10));
							if (Counter & 1)
							{
								Ai.PressCommand(+ESD2CpuButtons::Triangle);
							}
							return Continue;
						}
					}
					else
					{
						Walk = (int16)Dir;
					}
				}
				if (bWalk)
				{
					HoldDirSmoothed((int16)Walk);
				}
			}
			// beside it: stop there, and pick it up from idle on odd counter values
			if (D >= Ai.Reach().PickUp)
			{
				return Continue;
			}
			if (ItemLoc == P.Loc[0])
			{
				PadBaseAgain(Ai);
			}
			if (!(P.St[0] & SD2State::Stands) || ItemLoc != P.Loc[0] || !(Counter & 1))
			{
				return Continue;
			}
			Ai.PressCommand(Cmd);
			return Continue;
		}
	};

	/** override 0x3E Ovr_LadderFetch (FUN_80060B5C over FUN_8005D380, vtable 0x80011E64; the factory case 0x80059A8C),
	 *  requested by B_LadderWatch (0x80058604, rule C7) while the target is on the ladder (0x640..0x642): the weapon
	 *  fetch's update FUN_8005D4A4 with the item = item slot 0 (the ladder; no usable test), +0x30 = 9: walk to its foot
	 *  the same way (out / in through the ropes, round the ring), beside it stop and press Circle on odd counter
	 *  values when idle on its level (the grapple 0xDC at the standing ladder: the ladder falls 0x647, the man on top
	 *  0x294). It ends as soon as the target is off the ladder, not when the ladder stands. */
	class FOvrLadderFetch : public FActFetchWeapon
	{
	public:
		FOvrLadderFetch(FSD2CpuController& InAi, uint8 InId) : FActFetchWeapon(InAi, InId)
		{
			const FSD2Fighter* Me = Ai.GetSelf();
			Weapon = Me ? Me->ThingInSlot(0) : nullptr;
			if (Weapon)
			{
				ItemSide = SD2Ai::RingSide(ItemRec(*Weapon));
				ItemLoc = Weapon->Location;
				ItemOut = IsOutsideLoc(Weapon->Location);
			}
			Counter = Weapon ? Frames : 0;                              // (SD2 always has slot 0 under C7)
			Cmd = +ESD2CpuButtons::Circle;
		}
	};

	/** 0x37 Act_ReachIn (FUN_8005ED18 / FUN_8005ED8C): on the floor, him in the ring (EvalSelfOutTgtIn +0x31E):
	 *  walking along my side of the ring to line up with him, then toward the ring; Circle (the
	 *  grab through the ropes, 0xDC var 1) whenever he is near; ends when we are on the same level.
	 *  Not a tag action: SD2 proposes it in every match */
	class FActReachIn : public FA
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
			const bool bOdd = (P.Side[0] & 1) != 0;
			const int32 Mine = bOdd ? (int16)P.Pos[0].Z : (int16)P.Pos[0].X;
			const int32 His = bOdd ? (int16)P.Pos[1].Z : (int16)P.Pos[1].X;
			if (FMath::Abs(Mine - His) < Ai.Reach().InLine)
			{
				Dir = ((P.Side[0] + 2) * 2) & 7;                         // lined up: toward the ring
			}
			else if (His < Mine)
			{
				Dir = bOdd ? 0 : 2;
			}
			else
			{
				Dir = bOdd ? 4 : 6;
			}
			AvoidTables(Dir, 5, 3);
			HoldDir((int16)Dir);
			if ((uint16)P.Dist < Ai.Reach().Near)
			{
				Ai.PressCommand(+ESD2CpuButtons::Circle);
			}
			return Continue;
		}
	};

	/** override 0x20 Ovr_PinWithItem (FUN_8006042C / FUN_800604C0): approach (sub 5), then +0xB4 = 0x11 (D + Circle
	 *  cover) through sub 1; ends when not neutral or he is no longer down and stunned.
	 *  Requested only by the I QUIT behaviour (rule C2, FUN_800580CC: carrying the microphone, item type 8, target lying) */
	class FOvrPinWithItem : public FA
	{
	public:
		FOvrPinWithItem(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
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
			if (Stage == 0 && !SubA->Run(Ai))
			{
				++Stage;
			}
			if (Stage == 1)
			{
				Ai.Param = +ESD2CpuButtons::Cover;
				if (!SubB->Run(Ai))
				{
					++Stage;
				}
			}
			return Continue;
		}
	};

	/** 0x4E Act_ThrowItem (FUN_80060028 / FUN_80060098): on odd counter values the direction to him +
	 *  Square (throw the carried item). Started by the I QUIT (FUN_800580CC: any item but the microphone) and partner (FUN_800581D8) behaviours */
	class FActThrowItem : public FA
	{
	public:
		using FA::FA;
		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				return End;
			}
			if (Counter & 1)
			{
				HoldDir((int16)SD2Ai::AngleToDir8(Ai.P.Angle));
				Ai.PressCommand(+ESD2CpuButtons::Square);
			}
			return Continue;
		}
	};
}

void SD2AiRegisterOutside(FSD2AiActionRegistry& R)
{
	using Reg = FSD2AiActionRegistry;
	// action table 0x80012400 (FUN_80059250)
	for (uint8 Id : { 0x0D, 0x55 }) R.RegisterAction(Id, &Reg::New<FActCrossRopes>);
	R.RegisterAction(+ESD2CpuAction::WalkRoundTheRing, &Reg::New<FActOrbitOutside>);
	R.RegisterAction(+ESD2CpuAction::FollowOutside, &Reg::New<FActChaseOutside>);
	R.RegisterAction(+ESD2CpuAction::WalkAwayOutside, &Reg::New<FActFleeOutside>);
	R.RegisterAction(+ESD2CpuAction::RunAfterTheTargetOutside, &Reg::New<FActRunChaseOutside>);
	R.RegisterAction(+ESD2CpuAction::FetchAThing, &Reg::New<FActFetchWeapon>);
	R.RegisterAction(+ESD2CpuAction::ReachIn, &Reg::New<FActReachIn>);
	for (uint8 Id : { 0x2C, 0x2D }) R.RegisterAction(Id, &Reg::New<FActOrbitWalk>);
	for (uint8 Id : { 0x2E, 0x2F }) R.RegisterAction(Id, &Reg::New<FActOrbitRun>);
	R.RegisterAction(+ESD2CpuAction::ThrowTheThing, &Reg::New<FActThrowItem>);

	// override table 0x80012560 (FUN_80059900): 0xD cross the ropes, 0x20 pin with item, 0x3E the ladder (C7)
	R.RegisterOverride(+ESD2CpuAction::LeaveTheRing, &Reg::New<FActCrossRopes>);
	R.RegisterOverride(+ESD2CpuAction::GoToTheTargetAndCover, &Reg::New<FOvrPinWithItem>);
	R.RegisterOverride(+ESD2CpuAction::KnockTheTargetOffTheLadder, &Reg::New<FOvrLadderFetch>);
}
