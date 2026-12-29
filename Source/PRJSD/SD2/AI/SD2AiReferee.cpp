// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
//
// CPU AI of the SPECIAL REFEREE (control type W+0x47C == 1, profile COM/(CHAR+0x167 + 100)): his watcher list
// FUN_80056D34 and the overrides 0x30..0x36 (RE/special_referee_findings.md "CPU referee"; addresses from the match
// overlay, RE/dumps/special_ref/ref_match.ram with RE/tools/ramdis.py). Ground truth: the recomp captures
// RE/dumps/special_ref/cap/demo_1.jsonl (ONE REFEREE) / demo_2.jsonl (TWO REFEREES), replayed by TestAiReferee.

#include "SD2/AI/SD2CpuController.h"
#include "SD2/Arena/SD2ArenaData.h"
#include "SD2/Data/SD2AiData.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Match/SD2Match.h"
#include "SD2/Core/SD2Original.h"

namespace
{
	/** FUN_8003F948(id): the first slot whose wrestler is in motion Id, -1 none */
	int32 SlotInMotion(const FSD2CpuController& Ai, int32 Id)
	{
		for (int32 s = 0; s < 4; ++s)
		{
			const FSD2Fighter* W = Ai.FighterAt(s);
			if (W && W->Runner.Id == Id)
			{
				return s;
			}
		}
		return -1;
	}

	/** FUN_8003F910 on the referee himself: nothing counted yet, or he is the one counting (W+0x57C == 1) */
	bool MayCountOut(const FSD2CpuController& Ai)
	{
		const FSD2Fighter* Self = Ai.GetSelf();
		const bool bPort = !SD2::HasOriginalFaults() && Self && Self->Referee;
		return bPort ? Self->Referee->MayCountOut(*Self) : Ai.RefCount() == 0 || (Self && Self->RefCounting == 1);
	}

	/** B_RefPin 0x80058BCC (ctor 0x80058B6C, vtable 0x80011BFC): a pin is being counted (R.state 1), nobody slaps it yet
	 *  (no one in 0xBE), no grudge running (+0xC4 0), in the ring when falls count only there (B4 1), standing / walking
	 *  (+0x5C & 3), his target a wrestler of another team: no favourite (+0x34) -> 0x34; his target pinning (+0x60 & 0x4000000) ->
	 *  0x35 (slowly); the other man or the partner pinning -> 0x33 (fast). The chances: Referee in DA_SD2_AI */
	class FRefPin : public FSD2AiBehaviour
	{
	public:
		virtual void Tick(FSD2CpuController& Ai) override
		{
			const FSD2AiPerception& P = Ai.P;
			if (SlotInMotion(Ai, SD2::Motions().Referee.CountsAPin) != -1 || Ai.RefCooldown != 0)
			{
				return;
			}
			if (Ai.Shared().Setup.Falls == ESD2FallRule::InTheRing && P.Loc[0] != SD2Location::Ring)
			{
				return;
			}
			if (!(P.St[0] & (SD2State::Stands | SD2State::Walks)) || P.Body[1].ControlType == ESD2MatchRole::Referee || P.Body[0].Team == P.Body[1].Team || Ai.RefState() != SD2RefereeState::CountsAPin)
			{
				return;
			}
			const FSD2AiReferee& D = Ai.Data().Referee;
			if (Ai.FavSlot < 0)
			{
				if (Ai.Roll(D.Counts.GetWeight()))
				{
					Ai.OverrideReq = +ESD2CpuAction::CountThePin;
				}
			}
			else if (!(P.St[1] & SD2State::Pins))
			{
				if (((P.St[2] & SD2State::Pins) || (P.St[3] & SD2State::Pins)) && Ai.Roll(D.CountsFast.GetWeight()))
				{
					Ai.OverrideReq = +ESD2CpuAction::CountThePinFast;
				}
			}
			else if (Ai.Roll(D.CountsSlowly.GetWeight()))
			{
				Ai.OverrideReq = +ESD2CpuAction::CountThePinSlowly;
			}
		}
		virtual const TCHAR* Name() const override { return TEXT("RefPin"); }
	};

	/** B_RefCountOut 0x80058A8C (ctor 0x80058A2C, vtable 0x80011C14): a count-out running (R.state 4), he in the ring and no
	 *  grudge, and he may count (FUN_8003F910): no favourite -> 0x31; his target alone outside -> 0x30;
	 *  the other man outside (or both) -> 0x32 (slowly) */
	class FRefCountOut : public FSD2AiBehaviour
	{
	public:
		virtual void Tick(FSD2CpuController& Ai) override
		{
			const FSD2AiPerception& P = Ai.P;
			if (Ai.RefCooldown != 0 || P.Loc[0] != SD2Location::Ring || Ai.RefState() != SD2RefereeState::CountsOut || !MayCountOut(Ai))
			{
				return;
			}
			uint8 Id = 0x32;
			if (Ai.FavSlot < 0)
			{
				Id = 0x31;
			}
			else if (!(P.Loc[1] == SD2Location::Ringside && P.Loc[2] == SD2Location::Ringside))
			{
				if (P.Loc[1] == SD2Location::Ringside)
				{
					Id = 0x30;
				}
				else if (P.Loc[2] != SD2Location::Ringside)
				{
					return;
				}
			}
			Ai.OverrideReq = Id;
		}
		virtual const TCHAR* Name() const override { return TEXT("RefCountOut"); }
	};

	/** B_RefTrack 0x80058E14 (ctor FUN_80058D44: +0xC4 = 0, its sub-watcher B_Finisher 0x800582A0): while the grudge runs
	 *  (+0xC4 > 0, one less every tick) the finisher watcher works for him; a hit from a man of another team (W+0x90) turns
	 *  him on that man: +0x34 = him (a wrestler, control 0), +0xC4 = FightsBackFor, retarget (FUN_80053D58: action 0x25 = R2), no
	 *  override. W+0x90 is cleared every tick */
	class FRefTrack : public FSD2AiBehaviour
	{
	public:
		explicit FRefTrack(FSD2CpuController& Ai)
		{
			Ai.RefCooldown = 0;
		}
		virtual void Tick(FSD2CpuController& Ai) override
		{
			const FSD2AiPerception& P = Ai.P;
			if (Ai.RefCooldown != 0)
			{
				if (--Ai.RefCooldown == 0 && !SD2::HasOriginalFaults())
				{
					Ai.FavSlot = FavBefore;                          // all is forgiven (SD2: he counts slowly against that man to the end of the match)
				}
				if (P.Body[0].bSpecialReady && P.Body[0].Team != P.Body[1].Team)
				{
					Ai.OverrideReq = +ESD2CpuAction::Finisher;                           // B_Finisher
				}
			}
			FSD2Fighter* Self = Ai.GetSelf();
			const int32 Hint = Self ? Self->LastAttacker : Ai.P.Body[0].LastAttacker;
			if (Hint != -1)
			{
				LastHint = Hint;                                     // (+0x0C of the watcher)
				const FSD2Fighter* A = Ai.FighterAt(Hint);
				const bool bOwn = Hint == P.Body[0].Slot || (A && A->TeamId() == P.Body[0].Team);
				if (!bOwn && A)
				{
					if (A->ControlType == ESD2MatchRole::Wrestler)
					{
						FavBefore = Ai.RefCooldown == 0 ? Ai.FavSlot : FavBefore;
						Ai.FavSlot = Hint;
					}
					Ai.RefCooldown = Ai.Data().Referee.FightsBackFor;
					Ai.SetTargetRequest(Hint);
					Ai.OverrideReq = 0;
				}
			}
			if (Self)
			{
				Self->LastAttacker = -1;
			}
			Ai.P.Body[0].LastAttacker = -1;
		}
		virtual const TCHAR* Name() const override { return TEXT("RefTrack"); }
		int32 LastHint = -1;
		int32 FavBefore = -1;
	};

	/** TWO REFEREES 0x80059084 (ctor 0x80059024, vtable 0x80011BB4): standing / walking while somebody slaps a count (0xBE)
	 *  -> override 0x27 (run in on the counting referee: FOvrBreakPin's referee path) */
	class FRefStopOtherCount : public FSD2AiBehaviour
	{
	public:
		virtual void Tick(FSD2CpuController& Ai) override
		{
			if ((Ai.P.St[0] & (SD2State::Stands | SD2State::Walks)) && SlotInMotion(Ai, SD2::Motions().Referee.CountsAPin) != -1)
			{
				Ai.OverrideReq = +ESD2CpuAction::BreakThePin;
			}
		}
		virtual const TCHAR* Name() const override { return TEXT("RefStopOtherCount"); }
	};

	/** TWO REFEREES 0x80059144 (ctor 0x800590E4, vtable 0x80011B9C): no override, no grudge, not switching (0x25) -> back on
	 *  the opposing wrestler: slot 1 from an even slot, slot 0 from an odd one (FUN_80053D58) */
	class FRefKeepTarget : public FSD2AiBehaviour
	{
	public:
		virtual void Tick(FSD2CpuController& Ai) override
		{
			if (Ai.OverrideReq == 0 && Ai.RefCooldown == 0 && Ai.ActionId != +ESD2CpuAction::SwitchTheTarget)
			{
				Ai.SetTargetRequest((Ai.P.Body[0].Slot & 1) == 0 ? 1 : 0);
			}
		}
		virtual const TCHAR* Name() const override { return TEXT("RefKeepTarget"); }
	};

	/** B_RefPosition 0x80058FB4 (ctor 0x80058F54, vtable 0x80011BCC; disassembled): no override asked, no grudge,
	 *  standing / walking: on the floor -> 0x1F (back into the ring), else 0x36 (to the corner away from them) unless he is
	 *  switching targets (0x25) */
	class FRefPosition : public FSD2AiBehaviour
	{
	public:
		virtual void Tick(FSD2CpuController& Ai) override
		{
			if (Ai.OverrideReq != 0 || Ai.RefCooldown != 0 || !(Ai.P.St[0] & (SD2State::Stands | SD2State::Walks)))
			{
				return;
			}
			if (Ai.P.Loc[0] == SD2Location::Ringside)
			{
				Ai.OverrideReq = +ESD2CpuAction::EnterTheRing;
			}
			else if (Ai.ActionId != +ESD2CpuAction::SwitchTheTarget)
			{
				Ai.OverrideReq = +ESD2CpuAction::WaitAsTheReferee;
			}
		}
		virtual const TCHAR* Name() const override { return TEXT("RefPosition"); }
	};

	/** overrides 0x30 / 0x31 / 0x32, the count-out calls (ctor FUN_8005E95C, vtable 0x8001205C, update FUN_8005EA14; 0x34
	 *  bytes): +0x30 = Every, +0x32 / +0x33 = where his target / the other man were (AI+0x6D / +0x6E). Each tick (no abort check): in the
	 *  ring, no grudge, the two still where they were -> L2 (cmd 0x12) again and again from the first tick on; else it ends */
	class FOvrRefCountOut : public FSD2AiAction
	{
	public:
		FOvrRefCountOut(FSD2CpuController& InAi, uint8 InId) : FSD2AiAction(InAi, InId)
		{
			LocTarget = Ai.P.Loc[1];
			LocOther = Ai.P.Loc[2];
		}
		virtual int32 Update() override
		{
			const FSD2AiPerception& P = Ai.P;
			if (P.Loc[0] != SD2Location::Ring || Ai.RefCooldown != 0 || P.Loc[1] != LocTarget || P.Loc[2] != LocOther)
			{
				return End;
			}
			if (Every != 0 && Counter % Every == 0)
			{
				Ai.PressCommand(+ESD2CpuButtons::Taunt);
			}
			++Counter;
			return Continue;
		}
		uint8 LocTarget = 0;          // +0x32
		uint8 LocOther = 0;           // +0x33
	};

	/** overrides 0x33 / 0x34 / 0x35, the pin slaps (ctor FUN_8005EABC, vtable 0x80012044, update FUN_8005EB54): +0x30 = Every.
	 *  While the pin is counted (R.state 1) and he is not grappled (+0x5C & 0x100000): L2 (cmd 0x12) again and again from the first tick on
	 *  (his 0xBE takes them: the slap, "the next slap" from frame 16, the 3 at count 2); else it ends */
	class FOvrRefPinCount : public FSD2AiAction
	{
	public:
		using FSD2AiAction::FSD2AiAction;
		virtual int32 Update() override
		{
			if (Ai.RefState() != SD2RefereeState::CountsAPin || (Ai.P.St[0] & SD2State::IsHit))
			{
				return End;
			}
			if (Every != 0 && Counter % Every == 0)
			{
				Ai.PressCommand(+ESD2CpuButtons::Taunt);
			}
			++Counter;
			return Continue;
		}
	};

	/** override 0x36, positioning (ctor FUN_8005EBF4, vtable 0x8001202C, update FUN_8005ECB8; 0x30 bytes): +0x14 = the corner from the byte
	 *  table 0x80088E40 (stage 0xF: 0x80088E50) [his target's corner AI+0x76 * 4 + the other man's AI+0x77] - the corner away
	 *  from both; each tick toward it (FUN_8005A0B8), held smoothed (FUN_8005A138). The table: RefereeCorners of the arena or of
	 *  DA_SD2_AI */
	class FOvrRefPosition : public FSD2AiAction
	{
	public:
		FOvrRefPosition(FSD2CpuController& InAi, uint8 InId) : FSD2AiAction(InAi, InId)
		{
			const USD2ArenaData* Arena = Ai.Shared().Setup.Arena;
			const TArray<FSD2RefereeCorners>& Corners = Arena && Arena->RefereeCorners.Num() > 0 ? Arena->RefereeCorners : USD2AiData::Get().RefereeCorners;
			const int32 His = Ai.P.Corner[1] & 3;
			Point = Corners.IsValidIndex(His) ? (int32)Corners[His].For(Ai.P.Corner[2]) : 0;
		}
		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				return End;
			}
			Dir = DirToCorner(Point);
			HoldDirSmoothed(Dir);
			return Continue;
		}
	};
}

void SD2AiBuildRefereeBehaviours(FSD2CpuController& Ai)
{
	// FUN_80056D34: RefPin, RefCountOut, RefTrack; with two referees (FUN_80054270 == 2: two slots of control type 1) +0x34 =
	// the opposing wrestler (team 0 -> slot 1, else slot 0) and the two TWO REFEREES watchers; RefPosition last
	Ai.Behaviours.Add(MakeUnique<FRefPin>());
	Ai.Behaviours.Add(MakeUnique<FRefCountOut>());
	Ai.Behaviours.Add(MakeUnique<FRefTrack>(Ai));
	int32 Refs = 0;
	for (int32 s = 0; s < 4; ++s)
	{
		const FSD2Fighter* W = Ai.FighterAt(s);
		Refs += W && W->ControlType == ESD2MatchRole::Referee ? 1 : 0;
	}
	if (Refs == 2)
	{
		Ai.FavSlot = (Ai.GetSelf() ? Ai.GetSelf()->TeamId() : Ai.P.Body[0].Team) == 0 ? 1 : 0;
		Ai.Behaviours.Add(MakeUnique<FRefStopOtherCount>());
		Ai.Behaviours.Add(MakeUnique<FRefKeepTarget>());
	}
	Ai.Behaviours.Add(MakeUnique<FRefPosition>());
}

bool SD2AiRefereeLoadOverride(FSD2AiAction& A, const TArray<uint8>& Hex)
{
	if (Hex.Num() < 0x34 || A.Id < 0x30 || A.Id > 0x36)
	{
		return false;
	}
	auto U16 = [&Hex](int32 O) { return (int32)(Hex[O] | Hex[O + 1] << 8); };
	auto S16 = [&U16](int32 O) { return (int32)(int16)U16(O); };
	A.Counter = (int32)((uint32)U16(0) | (uint32)U16(2) << 16);
	if (A.Id <= 0x32)
	{
		FOvrRefCountOut& C = static_cast<FOvrRefCountOut&>(A);
		C.Every = U16(0x30);
		C.LocTarget = Hex[0x32];
		C.LocOther = Hex[0x33];
	}
	else if (A.Id <= 0x35)
	{
		A.Every = U16(0x30);
	}
	else
	{
		A.Point = U16(0x14);
		A.DownCooldown = U16(0x16);
		A.Dir = S16(0x18);
		A.LastDir = (uint16)U16(0x1C);
		A.Hold = S16(0x1E);
		A.Flag = S16(0x20);
		A.AbortMask = (uint32)U16(0x24) | (uint32)U16(0x26) << 16;
	}
	return true;
}

void SD2AiRegisterReferee(FSD2AiActionRegistry& R)
{
	// only in the override table 0x80012560 (the action table's entries for them are the default 0x800597B8)
	for (uint8 Id = 0x30; Id <= 0x32; ++Id)
	{
		R.RegisterOverride(Id, &FSD2AiActionRegistry::New<FOvrRefCountOut>);
	}
	for (uint8 Id = 0x33; Id <= 0x35; ++Id)
	{
		R.RegisterOverride(Id, &FSD2AiActionRegistry::New<FOvrRefPinCount>);
	}
	R.RegisterOverride(+ESD2CpuAction::WaitAsTheReferee, &FSD2AiActionRegistry::New<FOvrRefPosition>);
}
