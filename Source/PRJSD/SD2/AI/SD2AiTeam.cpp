// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
//
// The CPU with a partner, beside the ring and in an over the top rope match: the watchers of FUN_80056814 (tag, rumble) and
// FUN_80056BE8 (a man who is not in the match) and the actions only they start: 0x38 / 0x39 to his place beside the ring,
// 0x45 the hand held out on the apron, 0x46 onto the apron, 0x47 / 0x48 off it, 0x49 out of the way of a tagged partner,
// 0x52 to his corner to tag. The places and numbers are in DA_SD2_AI (RE/tag_match_findings.md 13, manager_findings.md 4,
// royal_rumble_findings.md 5).

#include "SD2/AI/SD2CpuController.h"
#include "SD2/Data/SD2AiData.h"
#include "SD2/Match/SD2Match.h"
#include "SD2/Wrestler/SD2Fighter.h"

namespace
{
	using FA = FSD2AiAction;

	/** bits of a man's state word (W+0x224, AI+0x5C..) */
	enum ETeamState : uint32
	{
		TS_Free = 3,                                                 // he stands or walks
		TS_Carries = 0x800,
		TS_InRopes = 0x80,
		TS_OnApron = 0x20000000,                                     // he waits on the apron...
		TS_ReachesOut = 0x40000000,                                  // ...and holds out his hand
		TS_AtTheApron = TS_OnApron | TS_ReachesOut,
		TS_Illegal = 0x80000000,                                     // he is in the ring and should not be
		TS_InTrouble = 0x1EA0FA7F,                                   // something is being done to him, or he lies there (FUN_80056FA0)
	};

	template <class T>
	bool AnyMan(const FSD2CpuController& Ai, T&& Is)
	{
		for (int32 s = 0; s < 4; ++s)
		{
			const FSD2Fighter* W = Ai.FighterAt(s);
			if (W && Is(*W))
			{
				return true;
			}
		}
		return false;
	}

	/** FUN_80056F48 (the other way round): a legal man is on the floor */
	bool IsLegalManOutside(const FSD2CpuController& Ai)
	{
		return AnyMan(Ai, [](const FSD2Fighter& W) { return W.Location == SD2Location::Ringside && W.MatchRole == SD2Role::Legal; });
	}

	/** FUN_80056FA0: a legal man on the floor is in trouble */
	bool IsLegalManInTroubleOutside(const FSD2CpuController& Ai)
	{
		return AnyMan(Ai, [](const FSD2Fighter& W) { return W.MatchRole == SD2Role::Legal && W.Location == SD2Location::Ringside && (W.StateWord & TS_InTrouble); });
	}

	/** where he waits beside the ring; the men of a battle royal have their own ways (rule C4) */
	const FSD2RingsidePlace* PlaceOf(const FSD2CpuController& Ai)
	{
		const USD2AiData& D = USD2AiData::Get();
		const TArray<FSD2RingsidePlace>& Places = Ai.Shared().Setup.bElimination ? D.BattleRoyalPlaces : D.TeamPlaces;
		return Places.IsValidIndex(Ai.P.Body[0].Team) ? &Places[Ai.P.Body[0].Team] : nullptr;
	}

	/** his team's corner of the ring */
	int32 OwnCorner(const FSD2CpuController& Ai)
	{
		return Ai.Shared().Setup.Tag.CornerOf(Ai.P.Body[0].Team);
	}

	// ---------------------------------------------------------------------------------------- watchers: tag

	/** FUN_80057120: the other opponent instead of this one */
	class FRetargetTag : public FSD2AiBehaviour
	{
	public:
		virtual void Tick(FSD2CpuController& Ai) override
		{
			if (Ai.RetargetAllowed() && !LeavesHisPartner(Ai) && (AreBothAway(Ai) || IsOtherCloser(Ai) || IsOtherInTheFight(Ai)))
			{
				Ai.SetTargetRequest(Ai.P.Body[2].Slot);
			}
		}
		virtual const TCHAR* Name() const override { return TEXT("RetargetTag"); }

		/** FUN_800571A4: he is after his own partner -> the first man of another team who is not a partner on the apron */
		static bool LeavesHisPartner(FSD2CpuController& Ai)
		{
			if (Ai.P.Body[3].Slot != Ai.P.Body[1].Slot)
			{
				return false;
			}
			for (int32 s = 0; s < 4; ++s)
			{
				const FSD2Fighter* W = Ai.FighterAt(s);
				if (W && W->TeamId() != Ai.P.Body[0].Team && W->MatchRole != SD2Role::NotLegal)
				{
					Ai.SetTargetRequest(s);
					return true;
				}
			}
			return false;
		}

	private:
		static bool IsNear(int32 Dist) { return (uint16)Dist <= USD2AiData::Get().Tag.FightDistance; }

		/** FUN_80057254 */
		static bool AreBothAway(const FSD2CpuController& Ai)
		{
			const FSD2AiPerception& P = Ai.P;
			const int32 Away = USD2AiData::Get().Tag.FightDistance;
			if ((uint16)P.Dist < Away || (uint16)P.DistOther < Away)
			{
				return false;
			}
			return Ai.IsTwoOnTwo() ? (uint16)P.Dist >= (uint16)P.DistOther : P.Body[2].Role == SD2Role::Legal;
		}

		/** FUN_80057304 */
		static bool IsOtherCloser(const FSD2CpuController& Ai)
		{
			const FSD2AiPerception& P = Ai.P;
			return IsNear(P.Dist) && IsNear(P.DistOther) && (P.Loc[1] != P.Loc[2] || (!(P.St[2] & TS_AtTheApron) && (uint16)P.DistOther <= (uint16)P.Dist))
				&& P.Loc[2] == P.Loc[0];
		}

		/** FUN_8005738C */
		static bool IsOtherInTheFight(const FSD2CpuController& Ai)
		{
			return IsNear(Ai.P.DistOther) && !(Ai.P.St[2] & TS_AtTheApron);
		}
	};

	/** FUN_80057430: off to his corner to tag (0x52), or out of the ring when his partner holds out his hand (0x49) */
	class FTagOut : public FSD2AiBehaviour
	{
	public:
		virtual void Tick(FSD2CpuController& Ai) override
		{
			const FSD2AiPerception& P = Ai.P;
			if (Ai.OverrideReq != 0 || P.Body[3].Team != P.Body[0].Team)
			{
				return;
			}
			if ((P.St[3] & TS_ReachesOut) && (P.St[0] & TS_Free) && !Ai.ReversalOpportunity())
			{
				Ai.OverrideReq = +ESD2CpuAction::GoToThePartner;
				return;
			}
			const FSD2AiTagPlay& Tag = USD2AiData::Get().Tag;
			Chance += P.Body[0].HitFlag ? Tag.TagChancePerHit : 0;
			Chance += P.Body[1].HitFlag ? Tag.TagChancePerHit : 0;
			if ((P.St[0] & TS_Free) && (P.St[3] & TS_OnApron))
			{
				++Waited;
			}
			if (Waited > Tag.TagWait)
			{
				Waited = 0;
				Chance += Tag.TagChancePerWait;
				if (Ai.Shared().Rng.Next() % 100 < Chance)
				{
					Chance = 0;
					Ai.OverrideReq = +ESD2CpuAction::Tag;
				}
			}
		}
		virtual const TCHAR* Name() const override { return TEXT("TagOut"); }

	private:
		int32 Chance = 0;                                            // +8
		int32 Waited = 0;                                            // +10
	};

	/** FUN_800577C0: the partner on the apron: down to the floor to help (0x47), a grab over the ropes, his hand (0x45) */
	class FApronPartner : public FSD2AiBehaviour
	{
	public:
		virtual void Tick(FSD2CpuController& Ai) override
		{
			const FSD2AiPerception& P = Ai.P;
			if (!(P.St[0] & TS_OnApron))
			{
				return;
			}
			if (IsLegalManInTroubleOutside(Ai))
			{
				Ai.ActionId = +ESD2CpuAction::LeaveTheApronAndWalk;
				Ai.ActionSlot.Make(Ai, 0x47);
			}
			if (P.Body[0].bHumanSlot)
			{
				return;                                              // (a player's man between two tags: the player does it)
			}
			const FSD2AiTagPlay& Tag = USD2AiData::Get().Tag;
			if ((P.St[1] & TS_Free) && (uint16)P.Dist < Tag.ApronGrabWithin && (uint16)P.DistPartner >= Tag.ApronGrabPartnerWithin && Ai.Roll(Tag.ApronGrab.GetWeight()))
			{
				Ai.Param = +ESD2CpuButtons::Cross;
				Ai.OverrideReq = +ESD2CpuAction::Press;
				return;
			}
			if (P.Body[3].HitFlag == 0)
			{
				return;
			}
			Chance += P.Body[3].HitFlag * Tag.ReachChancePerHit;
			if (Ai.Shared().Rng.Next() % 100 < Chance)
			{
				Chance = 0;
				Ai.OverrideReq = +ESD2CpuAction::ReachForTheTag;
			}
		}
		virtual const TCHAR* Name() const override { return TEXT("ApronPartner"); }

	private:
		int32 Chance = 0;                                            // +8
	};

	/** FUN_80057664: not the legal man: out of the ring after a while (over the ropes 0xD, onto the apron 0x46), outside to his place */
	class FIllegalReturn : public FSD2AiBehaviour
	{
	public:
		virtual void Tick(FSD2CpuController& Ai) override
		{
			const FSD2AiPerception& P = Ai.P;
			if (Ai.OverrideReq != 0 || P.Body[0].Role == SD2Role::Legal)
			{
				return;
			}
			if (P.St[0] & TS_Illegal)
			{
				const FIntPoint& After = USD2AiData::Get().Tag.LeavesAfter;
				Wait = Ai.Shared().Rng.Coin() ? After.Y : After.X;
			}
			else if (Wait != 0)
			{
				--Wait;
			}
			else if (!IsLegalManOutside(Ai) && (P.St[0] & TS_Free))
			{
				if (P.Loc[0] == SD2Location::Ring)
				{
					Ai.OverrideReq = Ai.Shared().Setup.bNoExits ? +ESD2CpuAction::GetOnTheApron : +ESD2CpuAction::LeaveTheRing;
				}
				else if (P.Loc[0] == SD2Location::Ringside)
				{
					Ai.OverrideReq = +ESD2CpuAction::TakeHisPlace;
				}
			}
		}
		virtual const TCHAR* Name() const override { return TEXT("IllegalReturn"); }

	private:
		int32 Wait = 0;                                              // +8
	};

	// ---------------------------------------------------------------------------------------- watchers: a man who is not in the match

	/** FUN_80058844 */
	class FPartnerRetarget : public FSD2AiBehaviour
	{
	public:
		virtual void Tick(FSD2CpuController& Ai) override
		{
			if (Ai.OverrideReq != 0 || !Ai.RetargetAllowed() || FRetargetTag::LeavesHisPartner(Ai))
			{
				return;
			}
			if (IsLegalManInTroubleOutside(Ai))
			{
				Tag.Tick(Ai);
			}
			else if ((uint16)Ai.P.DistOther < (uint16)Ai.P.Dist)
			{
				Ai.SetTargetRequest(Ai.P.Body[2].Slot);
			}
		}
		virtual const TCHAR* Name() const override { return TEXT("PartnerRetarget"); }

	private:
		FRetargetTag Tag;                                            // +8
	};

	/** FUN_80058978: out of the ring at the start; later he may stay in it for a while, then he goes again */
	class FEntryTimer : public FSD2AiBehaviour
	{
	public:
		FEntryTimer() : Left(USD2AiData::Get().Outsider.StaysFor) {}
		virtual void Tick(FSD2CpuController& Ai) override
		{
			const FSD2AiOutsider& D = USD2AiData::Get().Outsider;
			if (Ai.IsWithoutARing())
			{
				return;                                              // (there is no ring to leave: he fights on)
			}
			if (Ai.AiTicks < (uint32)D.LeavesFor)
			{
				Ai.OverrideReq = +ESD2CpuAction::LeaveTheRing;
				return;
			}
			if (Ai.P.Loc[0] == SD2Location::Ringside)
			{
				Left = D.StaysFor;
			}
			bool bDrops = Ai.ActionId == +ESD2CpuAction::EnterTheRing;                       // not back into the ring...
			if (!bDrops && Ai.P.Loc[0] == SD2Location::Ring && Left != 0)
			{
				--Left;
				bDrops = Ai.ActionId == +ESD2CpuAction::LeaveTheRing;                         // ...and not out of it before his time is over
			}
			if (bDrops)
			{
				Ai.ActionId = 0;
				Ai.ActionSlot.Make(Ai, 0);
			}
		}
		virtual const TCHAR* Name() const override { return TEXT("EntryTimer"); }

	private:
		int32 Left;                                                  // +8
	};

	/** FUN_800581D8: he throws a weapon away when his target is in the ring */
	class FDropWeapon : public FSD2AiBehaviour
	{
	public:
		virtual void Tick(FSD2CpuController& Ai) override
		{
			const FSD2AiPerception& P = Ai.P;
			if (P.Loc[0] == SD2Location::Ringside && P.Loc[1] == SD2Location::Ring && (P.St[0] & TS_Carries) && (P.St[0] & TS_Free))
			{
				Ai.ActionId = +ESD2CpuAction::ThrowTheThing;
				Ai.ActionSlot.Make(Ai, 0x4E);
			}
		}
		virtual const TCHAR* Name() const override { return TEXT("DropWeapon"); }
	};

	// ---------------------------------------------------------------------------------------- watchers: over the top rope

	/** FUN_80058454: a man near his own ropes is thrown (0x17), a man hanging in them is hit; fresh from the entrance he is ready */
	class FRumble : public FSD2AiBehaviour
	{
	public:
		virtual void Tick(FSD2CpuController& Ai) override
		{
			const FSD2AiPerception& P = Ai.P;
			const FSD2AiRumble& D = USD2AiData::Get().Rumble;
			const bool bNear = (P.St[0] & TS_Free) && (uint16)P.Dist < D.Within;
			if (bNear && P.B0 == 1 && Ai.NearOwnRopes() && Ai.Roll(D.Throws.GetWeight()))
			{
				Ai.OverrideReq = +ESD2CpuAction::WhipIntoTheNearestRopes;
				return;
			}
			if (bNear && (P.St[1] & TS_InRopes) && Ai.Roll(D.Throws.GetWeight()))
			{
				Ai.Param = +ESD2CpuButtons::Cross;
				Ai.OverrideReq = +ESD2CpuAction::Press;
				return;
			}
			if (Ai.AiTicks < (uint32)D.ReadyFor && Ai.ReversalOpportunity())
			{
				Ai.Param = +ESD2CpuButtons::Reversal;
				Ai.OverrideReq = +ESD2CpuAction::Reverse;
			}
		}
		virtual const TCHAR* Name() const override { return TEXT("Rumble"); }
	};

	// ---------------------------------------------------------------------------------------- actions

	/** 0x38 (FUN_8005EEFC / FUN_8005EF74): round the ring until he is near his place, then there (0x39) */
	class FActHeadHome : public FA
	{
	public:
		using FA::FA;
		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				return End;
			}
			const FSD2RingsidePlace* Place = PlaceOf(Ai);
			if (Place && Place->HeadsHomeFrom.Contains((ESD2RingSide)Ai.P.Side[0]))
			{
				return +ESD2CpuAction::TakeHisPlace;
			}
			if (Stage == 0)
			{
				Stage = +ESD2CpuAction::WalkRoundTheRing;
				SubA->Make(Ai, 0x21);
			}
			else
			{
				SubA->Run(Ai);
			}
			return Continue;
		}
	};

	/** 0x39 (FUN_8005F088 / FUN_8005F100): to his place beside the ring; there a tag partner climbs onto the apron (0x1F) */
	class FActTakePlace : public FA
	{
	public:
		using FA::FA;
		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				return End;
			}
			const FSD2RingsidePlace* Place = PlaceOf(Ai);
			const bool bTag = Ai.Shared().Setup.bTag;
			const ESD2RingSide Side = (ESD2RingSide)Ai.P.Side[0];
			const bool bHere = Place && Place->bStands && Place->Side == Side;
			const int32 Along = (int16)Ai.P.Pos[0].Z;
			if (bHere && Along >= Place->Between.X && Along <= Place->Between.Y)
			{
				return bTag ? 0x1F : End;                            // FUN_80053AB0
			}
			if (Stage != 0)
			{
				SubA->Run(Ai);
				return Continue;
			}
			bool bClockwise = Place && Place->ClockwiseFrom.Contains(Side);
			if (bTag && bHere && (Side == ESD2RingSide::Left ? Along > Place->Between.Y + 1 : Along < Place->Between.X - 1))
			{
				bClockwise = false;                                  // just past it: back
			}
			Stage = bClockwise ? +ESD2CpuAction::WalkRoundTheOtherWay : +ESD2CpuAction::WalkRoundOneWay;
			SubA->Make(Ai, (uint8)Stage);
			return Continue;
		}
	};

	/** 0x45 (FUN_8005F300 / FUN_8005F370): his hand held out for the tag (R1) until he takes it back */
	class FOvrReachOut : public FA
	{
	public:
		using FA::FA;
		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				Ai.Param = +ESD2CpuButtons::R1;
				return +ESD2CpuAction::Press;
			}
			const bool bReaches = (Ai.P.St[0] & TS_ReachesOut) != 0;
			if (Stage == 0)
			{
				if (bReaches)
				{
					Stage = 1;
				}
				if (Ai.Shared().MatchTick & 1)
				{
					Ai.PressCommand(+ESD2CpuButtons::R1);
				}
			}
			return Stage == 1 && !bReaches ? End : Continue;
		}
	};

	/** 0x46 (FUN_8005F438 / FUN_8005F4B8): out onto the apron in his corner (nobody may leave the ring: rule BC) */
	class FOvrToApron : public FA
	{
	public:
		FOvrToApron(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
		{
			Point = OwnCorner(Ai);
		}
		virtual int32 Update() override
		{
			if (Ai.P.Loc[0] == SD2Location::Ringside)
			{
				return +ESD2CpuAction::TakeHisPlace;
			}
			if (Ai.P.St[0] & TS_OnApron)
			{
				return End;
			}
			if (AbortCheck() == End)
			{
				// in his corner: through the ropes
				if (AtRopeEdge() && (Ai.Shared().MatchTick & 1))
				{
					Ai.PressCommand(+ESD2CpuButtons::R1Again);
				}
				HoldDir(Ai.P.Body[0].Team << 2 | 2);
				return Continue;
			}
			Dir = DirToCorner(OwnCorner(Ai));
			HoldDirSmoothed((int16)Dir);
			return Continue;
		}
	};

	/** 0x47 / 0x48 (FUN_8005F5C0 / FUN_8005F688): off the apron to the floor (and round the ring, 0x21) / into the ring */
	class FActLeaveApron : public FA
	{
	public:
		FActLeaveApron(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
		{
			Stage = Id == +ESD2CpuAction::LeaveTheApronAndWalk ? +ESD2CpuAction::WalkRoundTheRing : End;
			Dir = Id == +ESD2CpuAction::LeaveTheApronAndWalk ? Ai.P.Side[0] << 1 : (Ai.P.Side[0] + 2) * 2 & 7;
		}
		virtual int32 Update() override
		{
			if (Ai.P.St[0] & TS_Free)
			{
				return Stage;
			}
			HoldDir((int16)Dir);
			return Continue;
		}
	};

	/** 0x49 (FUN_8005F6D4 / FUN_8005F76C): his partner holds out his hand: to him, from the floor through the ring (0x1F) */
	class FOvrToPartner : public FA
	{
	public:
		FOvrToPartner(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
		{
			Point = OwnCorner(Ai);
			SubA->Make(Ai, 0x1F);
		}
		virtual int32 Update() override
		{
			if (AbortCheck() == End || !(Ai.P.St[3] & TS_ReachesOut))
			{
				return End;
			}
			if (Ai.P.Loc[0] == SD2Location::Ringside)
			{
				SubA->Run(Ai);
				return Continue;
			}
			Dir = DirToCorner((int16)Point);
			HoldDirSmoothed((int16)Dir);
			return Continue;
		}
	};

	/** 0x52 (FUN_8005F80C / FUN_8005F894): to his corner, there the tag (R1 toward his partner) */
	class FOvrTag : public FA
	{
	public:
		FOvrTag(FSD2CpuController& InAi, uint8 InId) : FA(InAi, InId)
		{
			Point = OwnCorner(Ai);
		}
		virtual int32 Update() override
		{
			if (AbortCheck() == End)
			{
				return End;
			}
			if (SD2Ai::CornerDist((int16)Point, Ai.P.Pos[0]) < Ai.Reach().Corner && (Ai.P.St[3] & TS_AtTheApron))
			{
				if (Counter & 1)
				{
					Ai.PressCommand(+ESD2CpuButtons::R1Again);
				}
				HoldDir(Ai.P.Side[2] << 1);
				return Continue;
			}
			Dir = DirToCorner((int16)Point);
			HoldDirSmoothed((int16)Dir);
			return Continue;
		}
	};
}

TUniquePtr<FSD2AiBehaviour> SD2AiMakeTeamWatch(ESD2AiTeamWatch Which)
{
	switch (Which)
	{
	case ESD2AiTeamWatch::RetargetTag: return MakeUnique<FRetargetTag>();
	case ESD2AiTeamWatch::TagOut: return MakeUnique<FTagOut>();
	case ESD2AiTeamWatch::ApronPartner: return MakeUnique<FApronPartner>();
	case ESD2AiTeamWatch::IllegalReturn: return MakeUnique<FIllegalReturn>();
	case ESD2AiTeamWatch::PartnerRetarget: return MakeUnique<FPartnerRetarget>();
	case ESD2AiTeamWatch::EntryTimer: return MakeUnique<FEntryTimer>();
	case ESD2AiTeamWatch::DropWeapon: return MakeUnique<FDropWeapon>();
	default: return MakeUnique<FRumble>();
	}
}

void SD2AiRegisterTeam(FSD2AiActionRegistry& R)
{
	using Reg = FSD2AiActionRegistry;
	R.RegisterAction(+ESD2CpuAction::HeadHome, &Reg::New<FActHeadHome>);
	R.RegisterAction(+ESD2CpuAction::TakeHisPlace, &Reg::New<FActTakePlace>);
	for (uint8 Id : { 0x47, 0x48 }) R.RegisterAction(Id, &Reg::New<FActLeaveApron>);

	R.RegisterOverride(+ESD2CpuAction::TakeHisPlace, &Reg::New<FActTakePlace>);
	R.RegisterOverride(+ESD2CpuAction::ReachForTheTag, &Reg::New<FOvrReachOut>);
	R.RegisterOverride(+ESD2CpuAction::GetOnTheApron, &Reg::New<FOvrToApron>);
	R.RegisterOverride(+ESD2CpuAction::GoToThePartner, &Reg::New<FOvrToPartner>);
	R.RegisterOverride(+ESD2CpuAction::Tag, &Reg::New<FOvrTag>);
}
