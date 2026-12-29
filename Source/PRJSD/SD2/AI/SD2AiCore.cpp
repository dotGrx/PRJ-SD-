// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
//
// CPU AI core: the AI object and its tick (AI_Ctor FUN_80054300, AI_Tick FUN_800544BC), the slots and factories,
// the action base (FUN_80059C94, abort check FUN_8005A1BC), the pad output (FUN_80053268 / FUN_8005333C), the
// pre-update triggers (FUN_80053B40) and the behaviour watchers of a one-on-one match
// (RE/ai_architecture_findings.md 1, 2.4..2.6, 3.1, 3.2).

#include "SD2/AI/SD2CpuController.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Data/SD2AiData.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Wrestler/SD2Locomotion.h"
#include "SD2/Match/SD2Match.h"
#include "SD2/Arena/SD2Prop.h"
#include "SD2/Match/Types/HellInACell/SD2Cell.h"

// ---- action registry ------------------------------------------------------------------------------------------

FSD2AiActionRegistry& FSD2AiActionRegistry::Get()
{
	static FSD2AiActionRegistry R;
	static bool bInit = false;
	if (!bInit)
	{
		bInit = true;
		// one line per actions file
		SD2_AI_REGISTER(Core)
		SD2_AI_REGISTER(Ring)
		SD2_AI_REGISTER(Outside)
		SD2_AI_REGISTER(Cell)
		SD2_AI_REGISTER(Ladder)
		SD2_AI_REGISTER(Referee)
		SD2_AI_REGISTER(Team)
	}
	return R;
}

void FSD2AiActionRegistry::RegisterAction(uint8 Id, FSD2AiActionFactory Factory)
{
	if (Id < 128)
	{
		Actions[Id] = Factory;
	}
}

void FSD2AiActionRegistry::RegisterOverride(uint8 Id, FSD2AiActionFactory Factory)
{
	if (Id < 128)
	{
		Overrides[Id] = Factory;
	}
}

TUniquePtr<FSD2AiAction> FSD2AiActionRegistry::MakeAction(FSD2CpuController& Ai, uint8 Id) const
{
	if (Id == 0)
	{
		return nullptr;
	}
	if (Id < 128 && Actions[Id])
	{
		return TUniquePtr<FSD2AiAction>(Actions[Id](Ai, Id));
	}
	if (Id >= 128 || !bLogged[0][Id])
	{
		bLogged[0][Id & 127] = true;
		UE_LOG(LogTemp, Display, TEXT("SD2 AI: action 0x%02X not ported (no object, it ends at once)"), Id);
	}
	return nullptr;
}

TUniquePtr<FSD2AiAction> FSD2AiActionRegistry::MakeOverride(FSD2CpuController& Ai, uint8 Id) const
{
	if (Id == 0)
	{
		return nullptr;
	}
	if (Id < 128 && Overrides[Id])
	{
		return TUniquePtr<FSD2AiAction>(Overrides[Id](Ai, Id));
	}
	if (Id >= 128 || !bLogged[1][Id])
	{
		bLogged[1][Id & 127] = true;
		UE_LOG(LogTemp, Display, TEXT("SD2 AI: override 0x%02X not ported (dropped)"), Id);
	}
	return nullptr;
}

// ---- slots ----------------------------------------------------------------------------------------------------

void FSD2AiSlot::Make(FSD2CpuController& Ai, uint8 Id)
{
	// FUN_80059250: the old object is deleted first
	Obj.Reset();
	Obj = FSD2AiActionRegistry::Get().MakeAction(Ai, Id);
}

bool FSD2AiSlot::Run(FSD2CpuController& Ai)
{
	// FUN_800597D0 (also the sub-action slots: a chained sub-action sets the AI's +0xBC too)
	if (!Obj)
	{
		return false;
	}
	const int32 R = Obj->Update();
	if (R == FSD2AiAction::Continue)
	{
		return true;
	}
	if (R == FSD2AiAction::End)
	{
		Obj.Reset();
		return false;
	}
	Ai.ActionId = (uint8)R;
	Make(Ai, (uint8)R);
	return true;
}

// ---- action base ----------------------------------------------------------------------------------------------

FSD2AiAction::FSD2AiAction(FSD2CpuController& InAi, uint8 InId)
	: Ai(InAi), Id(InId)
{
	SubA = new FSD2AiSlot();                                         // +0xC / +0x10 (FUN_800591D4)
	SubB = new FSD2AiSlot();
	if (const FSD2CpuActionLimit* Limit = GetLimit())
	{
		Frames = Limit->Frames;
		for (const TPair<ESD2CpuRule, int32>& Longer : Limit->FramesLonger)
		{
			Frames += Ai.HasRule(Longer.Key) ? Longer.Value : 0;
		}
		Counter = Frames + (Limit->FramesMore > 0 ? Ai.Shared().Rng.Next() % (Limit->FramesMore + 1) : 0);
		Every = Limit->Every;
		DownCooldown = Limit->NearCountsAfter;
	}
	SetEnds(0);
}

const FSD2CpuActionLimit* FSD2AiAction::GetLimit() const
{
	return FSD2CpuController::Data().Limits.Find((ESD2CpuAction)Id);
}

void FSD2AiAction::SetEnds(int32 Step)
{
	const FSD2CpuActionLimit* Limit = GetLimit();
	AbortMask = Limit && Limit->Ends.IsValidIndex(Step) ? Limit->Ends[Step].GetBits() : 0;
}

FSD2AiAction::~FSD2AiAction()
{
	delete SubA;
	delete SubB;
}

void FSD2AiAction::HoldDir(int32 D)
{
	if (D != -1)
	{
		Ai.Buttons |= SD2Ai::DirPad(D);
	}
}

void FSD2AiAction::HoldDirSmoothed(int32 D)
{
	// FUN_8005A138
	const uint16 U = (uint16)D;
	if (LastDir == ((U - 1) & 7) || LastDir == ((U + 1) & 7))
	{
		if (Hold != 0)
		{
			--Hold;
			Ai.Buttons |= SD2Ai::DirPad((int16)LastDir);
			return;
		}
		Hold = Ai.Senses().KeepsHisWayFor;
	}
	LastDir = U;
	Ai.Buttons |= SD2Ai::DirPad((int16)U);
}

int32 FSD2AiAction::DirToCorner(int32 C) const
{
	return SD2Ai::AngleToDir8((SD2Ai::CornerAngle(C, Ai.P.Pos[0]) + 0x2000) & 0xFFF);   // FUN_8005A0B8
}

bool FSD2AiAction::TargetDownNear(int32 D)
{
	// FUN_80059FE0
	if ((uint16)DownCooldown != 0)
	{
		--DownCooldown;
		return false;
	}
	const FSD2AiPerception& P = Ai.P;
	if ((uint16)P.Dist < D && P.Loc[0] == P.Loc[1] && (P.St[1] & SD2State::DoesNothing))
	{
		return true;
	}
	return (uint16)P.DistOther < D && P.Loc[0] == P.Loc[2] && (P.St[2] & SD2State::DoesNothing);
}

bool FSD2AiAction::AtRopeEdge() const
{
	// FUN_80059D98
	const FSD2AiPerception& P = Ai.P;
	if ((P.Loc[0] == SD2Location::Ring || P.Loc[0] == SD2Location::CellRoof) && P.Body[0].bRope)
	{
		return true;
	}
	return P.Loc[0] == SD2Location::Ringside && P.Body[0].bApron;
}

int32 FSD2AiAction::ApronApproachDir()
{
	// FUN_80059E0C
	const FSD2AiPerception& P = Ai.P;
	if ((P.Side[0] & 1) == 0)
	{
		const int32 C = (int16)P.Pos[0].X;
		if (C < 0)
		{
			Dir = 6;
		}
		else
		{
			Dir = 2;
		}
		AvoidTables(Dir, 5, 3);
		return C;
	}
	const int32 C = (int16)P.Pos[0].Z;
	Dir = C < 0 ? 4 : 0;
	return C;
}

bool FSD2AiAction::AvoidTables(int32 InTheGap, int32 BehindLeft, int32 BehindRight)
{
	// FUN_80059EAC. A tag match has no tables: SD2 then looks into an empty slot (address 0x20, which is 0) and takes it for one that
	// stands - he goes the same way
	const FSD2AiRingside& R = Ai.Ringside();
	const int32 X = (int16)Ai.P.Pos[0].X;
	if ((int16)Ai.P.Pos[0].Z > -R.BehindTheTable)
	{
		return false;
	}
	const bool bLeft = X < 0;
	const FSD2Fighter* Me = Ai.GetSelf();
	const FSD2Prop* Table = Me ? Me->ThingInSlot(bLeft ? R.TableLeft : R.TableRight) : nullptr;
	if (Table && (Table->Flags & SD2Flags::NoCollide))
	{
		return false;                                                // in pieces
	}
	const bool bBehind = FMath::Abs(X) > R.TableGap;
	Dir = !bBehind ? InTheGap : bLeft ? BehindLeft : BehindRight;
	return bBehind;
}

bool FSD2AiAction::RunAttackRoll()
{
	// FUN_80059F54
	return (Ai.P.St[1] & (SD2State::Strikes | SD2State::Reaches)) && Ai.Roll(Ai.Senses().AnswersAtARun.GetWeight()) && (uint16)Ai.P.Dist < Ai.Reach().RunningAnswer;
}

bool FSD2AiAction::TargetFacingAway(int32 Range) const
{
	return (uint32)((int16)Ai.P.Angle - (int16)Ai.P.Pos[1].Facing & 0xFFF) < (uint32)Range;   // FUN_8005A918
}

int32 FSD2AiAction::RelBearing4(const FSD2AiBody& A, const FSD2AiBody& B)
{
	// FUN_8005A888: anchors (+0x14A z, +0x14C x), B's facing
	const int32 At = FSD2Locomotion::RAtan2((int16)A.AnchorZ - (int16)B.AnchorZ, (int16)A.AnchorX - (int16)B.AnchorX);
	const uint32 U = (uint32)(-(int32)(int16)B.Facing - At + 0x1C00) & 0xFFF;
	if (U - 0x300 > 0xA00)
	{
		return 0;
	}
	if (U < 0x500)
	{
		return 3;
	}
	return U < 0x900 ? 2 : 1;
}

namespace
{
	FSD2Fighter* CornerOccupant(const FSD2CpuController& Ai, int32 Corner)
	{
		// FUN_80045564: the first wrestler in a corner (AC & 0x20) whose +0x1F9 is that corner
		for (int32 s = 0; s < 4; ++s)
		{
			FSD2Fighter* W = Ai.FighterAt(s);
			if (W && (W->Flags & SD2Flags::Corner) && W->CornerIdx == Corner)
			{
				return W;
			}
		}
		return nullptr;
	}

	bool UsableWeapon(const FSD2Prop* Pr)
	{
		// FUN_80050F0C
		return Pr && !Pr->Rules.bIgnoredByCpu && Pr->IsAtRest();
	}
}

int32 FSD2AiAction::AbortCheck()
{
	// FUN_8005A1BC, in its order
	FSD2CpuController& A = Ai;
	const FSD2AiPerception& P = A.P;
	const FSD2AiDistances& D = A.Reach();
	const FSD2AiSenses& N = A.Senses();
	const uint32 S = P.St[0], T = P.St[1];
	auto Ends = [this](ESD2CpuEnd Which) { return (AbortMask >> (uint8)Which & 1) != 0; };
	if (Ends(ESD2CpuEnd::SomebodyIsNear) && TargetDownNear(D.Near)) return End;
	if (Ends(ESD2CpuEnd::HeStandsBeforeHisTarget) && (uint16)P.Dist < D.VeryNear && P.FacingTarget == 1) return End;
	if (Ends(ESD2CpuEnd::TheyAreApart) && P.Out[0] != P.Out[1]) return End;
	if (Ends(ESD2CpuEnd::TheyAreTogether) && P.Loc[0] == P.Loc[1]) return End;
	if (Ends(ESD2CpuEnd::HeIsInside) && P.Out[0] == 0) return End;
	if (Ends(ESD2CpuEnd::TimeIsUp))
	{
		if (Counter == 0) return End;
		--Counter;
	}
	if (Ends(ESD2CpuEnd::SomethingIsInHisWay) && (P.Body[0].bWall || P.Body[0].b162 || P.Body[0].bRope)) return End;   // +0x161..+0x163
	if (Ends(ESD2CpuEnd::HeIsAtTheCorner) && SD2Ai::CornerDist((int16)Point, P.Pos[0]) < (P.Out[0] == 0 ? D.Corner : D.CornerOutside)) return End;
	if (Ends(ESD2CpuEnd::TargetLeftTheLadder) && !SD2::Motions().Ladder.AtTheTop.Has(P.Body[1].Motion)) return End;
	if (Ends(ESD2CpuEnd::HeStoppedRunning))
	{
		if ((S & (SD2State::Runs | SD2State::OffTheRopes | SD2State::PushesOffTheRopes)) == 0 && Flag == 1) return End;
		if (P.Body[0].Motion == SD2::Motions().Ladder.ClimbsUp) return End;
	}
	if (Ends(ESD2CpuEnd::TargetIsDown) && (T & (SD2State::FaceUp | SD2State::FaceDown | SD2State::LiesOnATable | SD2State::InTheCasket)) && !(T & SD2State::SitsInTheCorner)) return End;
	if (Ends(ESD2CpuEnd::TargetIsHeld) && (T & SD2State::IsHeld)) return End;
	if (Ends(ESD2CpuEnd::TargetIsNotInFront) && !SD2Ai::IsFacing(P.Pos[0], P.Pos[1], N.InFront)) return End;
	if (Ends(ESD2CpuEnd::TargetIsNotStraightAhead) && !SD2Ai::IsFacing(P.Pos[0], P.Pos[1], N.StraightAhead)) return End;
	if (Ends(ESD2CpuEnd::HeIsNotFree) && (S & (SD2State::Stands | SD2State::Walks | SD2State::HasAThing)) == 0) return End;
	if (Ends(ESD2CpuEnd::TargetHasRecovered) && P.B2 == 0) return End;
	if (Ends(ESD2CpuEnd::HeIsHit) && ((S & SD2State::IsHit) || P.Body[0].HitFlag != 0)) return End;
	if (Ends(ESD2CpuEnd::SomebodyIsVeryNear) && TargetDownNear(D.VeryNear)) return End;
	if (Ends(ESD2CpuEnd::TargetLeftTheRingside) && !A.IsWithoutARing())      // (SD2 looks where its ring would be there too)
	{
		// the target's record rotated by -(target's side) (FUN_8003ABDC): too far along the side, or too far away from it
		const FSD2AiRingside& R = A.Ringside();
		const int32 Z = (int16)P.Pos[1].Z, X = (int16)P.Pos[1].X;
		const int32 Along = P.Side[1] == 0 ? X : P.Side[1] == 1 ? -Z : P.Side[1] == 2 ? -X : Z;
		const int32 Outwards = P.Side[1] == 0 ? -Z : P.Side[1] == 1 ? -X : P.Side[1] == 2 ? Z : X;
		if (FMath::Abs(Along) > R.BesideHalf || Outwards > R.BesideOut) return End;
	}
	if (Ends(ESD2CpuEnd::HeLeftTheCorner) && (S & (SD2State::Stands | SD2State::Walks)) && SD2Ai::CornerDist(P.Corner[0], P.Pos[0]) > D.CornerLeft) return End;
	if (Ends(ESD2CpuEnd::TheCornerIsTaken))
	{
		const FSD2Fighter* Occupant = CornerOccupant(A, P.Corner[1]);
		if (Occupant && Occupant != A.GetSelf()) return End;
	}
	if (Ends(ESD2CpuEnd::TheThingIsGone) && !UsableWeapon(Weapon)) return End;
	if (Ends(ESD2CpuEnd::TargetIsFar) && (uint16)P.Dist > D.Far) return End;
	if (Ends(ESD2CpuEnd::HisSeriesIsOver) && P.Body[0].ComboStep == 0 && Stage != 0) return End;
	if (Ends(ESD2CpuEnd::HeIsOutside) && P.Out[0] == 1) return End;
	if (Ends(ESD2CpuEnd::HeIsNotInTheRing) && P.Loc[0] != SD2Location::Ring) return End;
	if (Ends(ESD2CpuEnd::HeIsAtTheHead) || Ends(ESD2CpuEnd::HeIsAtTheLegs))
	{
		// a man on his back has his head behind him (2), one on his face before him (0)
		const int32 Where = RelBearing4(P.Body[0], P.Body[1]);
		const bool bHead = (Where == 2 && (T & SD2State::FaceUp)) || (Where == 0 && (T & SD2State::FaceDown));
		const bool bLegs = (Where == 0 && (T & SD2State::FaceUp)) || (Where == 2 && (T & SD2State::FaceDown));
		if ((bHead && Ends(ESD2CpuEnd::HeIsAtTheHead)) || (bLegs && Ends(ESD2CpuEnd::HeIsAtTheLegs))) return End;
	}
	if (Ends(ESD2CpuEnd::HeHasAThing) && (S & (SD2State::HasAThing | SD2State::PicksUp))) return End;
	if (Ends(ESD2CpuEnd::TheRefereeCounts) && A.IsCountedOutSoon()) return End;
	if (Ends(ESD2CpuEnd::AnAttackIsComing) && A.Roll(N.NoticesAnAttack.GetWeight()) && A.ReversalOpportunity())
	{
		A.RevLatchGrab = 0;
		A.RevLatchStrike = 0;
		return End;
	}
	return Continue;
}

// ---- pad output -----------------------------------------------------------------------------------------------

uint16 SD2Ai::CommandButtons(uint16 Cmd, FSD2Rng& Rng, int32 StickDir, uint32 TargetFlags)
{
	// FUN_8005333C
	switch ((ESD2CpuButtons)Cmd)
	{
	case ESD2CpuButtons::Cross: return SD2Pad::Cross;
	case ESD2CpuButtons::CrossUp: case ESD2CpuButtons::StrikeUp: return SD2Pad::Up | SD2Pad::Cross;
	case ESD2CpuButtons::CrossDown: case ESD2CpuButtons::StrikeDown: return SD2Pad::Down | SD2Pad::Cross;
	case ESD2CpuButtons::CrossLeft: case ESD2CpuButtons::StrikeLeft: return SD2Pad::Left | SD2Pad::Cross;
	case ESD2CpuButtons::CrossRight: case ESD2CpuButtons::StrikeRight: return SD2Pad::Right | SD2Pad::Cross;
	case ESD2CpuButtons::CrossSideways: return Rng.Coin() ? (SD2Pad::Left | SD2Pad::Cross) : (SD2Pad::Right | SD2Pad::Cross);
	case ESD2CpuButtons::CrossUpOrDown: return Rng.Coin() ? (SD2Pad::Up | SD2Pad::Cross) : (SD2Pad::Down | SD2Pad::Cross);
	case ESD2CpuButtons::CrossAnyWay:
	{
		const int32 R = Rng.Next() % 3;
		if (R == 1) return Rng.Coin() ? (SD2Pad::Left | SD2Pad::Cross) : (SD2Pad::Right | SD2Pad::Cross);
		if (R == 2) return Rng.Coin() ? (SD2Pad::Up | SD2Pad::Cross) : (SD2Pad::Down | SD2Pad::Cross);
		return SD2Pad::Cross;
	}
	case ESD2CpuButtons::Circle: case ESD2CpuButtons::WhipCircle: case ESD2CpuButtons::HoldCircle: return SD2Pad::Circle;
	case ESD2CpuButtons::CircleUp: return SD2Pad::Up | SD2Pad::Circle;
	case ESD2CpuButtons::CircleDown: case ESD2CpuButtons::Cover: return SD2Pad::Down | SD2Pad::Circle;
	case ESD2CpuButtons::CircleLeft: return SD2Pad::Left | SD2Pad::Circle;
	case ESD2CpuButtons::CircleRight: return SD2Pad::Right | SD2Pad::Circle;
	case ESD2CpuButtons::CircleSideways: return Rng.Coin() ? (SD2Pad::Left | SD2Pad::Circle) : (SD2Pad::Right | SD2Pad::Circle);
	case ESD2CpuButtons::CircleUpOrDown: return Rng.Coin() ? (SD2Pad::Up | SD2Pad::Circle) : (SD2Pad::Down | SD2Pad::Circle);
	case ESD2CpuButtons::CircleAnyWay:
		if (Rng.Coin()) return Rng.Coin() ? (SD2Pad::Up | SD2Pad::Circle) : (SD2Pad::Down | SD2Pad::Circle);
		return Rng.Coin() ? (SD2Pad::Left | SD2Pad::Circle) : (SD2Pad::Right | SD2Pad::Circle);
	case ESD2CpuButtons::Taunt: return Rng.Coin() ? (SD2Pad::Left | SD2Pad::L2) : SD2Pad::L2;
	case ESD2CpuButtons::Reversal:
		if (!(TargetFlags & SD2Flags::Unreversible))
		{
			return DirPad((StickDir + 1) & 7) | SD2Pad::Square;                // Square + the stick history's next direction
		}
		return SD2Pad::Square;
	case ESD2CpuButtons::Triangle: return SD2Pad::Triangle;
	case ESD2CpuButtons::Square: return SD2Pad::Square;
	case ESD2CpuButtons::R1: case ESD2CpuButtons::R1Again: return SD2Pad::R1;
	case ESD2CpuButtons::R2: return SD2Pad::R2;
	case ESD2CpuButtons::L1: return SD2Pad::L1;
	case ESD2CpuButtons::StrikeDownLeft: return SD2Pad::Down | SD2Pad::Left | SD2Pad::Cross;
	case ESD2CpuButtons::StrikeUpLeft: return SD2Pad::Up | SD2Pad::Left | SD2Pad::Cross;
	case ESD2CpuButtons::StrikeUpRight: return SD2Pad::Up | SD2Pad::Right | SD2Pad::Cross;
	case ESD2CpuButtons::StrikeDownRight: return SD2Pad::Right | SD2Pad::Down | SD2Pad::Cross;
	default: return 0;
	}
}

void FSD2CpuController::PressCommand(uint16 Cmd)
{
	LastCommand = Cmd;
	Buttons |= SD2Ai::CommandButtons(Cmd, Shared().Rng, P.Body[0].StickDir, P.Body[1].Flags);
}

void FSD2CpuController::PadBase()
{
	// FUN_80053268: Start / Select from the slot; a human tag partner's d-pad passes through on the apron
	Base = SlotPad & (SD2Pad::Select | SD2Pad::Start);
	if (P.Body[0].bHumanSlot && (P.St[0] & (SD2State::OnTheApron | SD2State::ReachesForTheTag)))
	{
		Base = (P.Side[0] & 1) ? (SlotPad & (SD2Pad::Up | SD2Pad::Down | SD2Pad::L2 | SD2Pad::R1 | SD2Pad::Cross | SD2Pad::Select | SD2Pad::Start)) : (SlotPad & (SD2Pad::Right | SD2Pad::Left | SD2Pad::L2 | SD2Pad::R1 | SD2Pad::Cross | SD2Pad::Select | SD2Pad::Start));
	}
	Buttons = 0;
	Pad = Base;
	bPadWritten = true;
}

// ---- behaviours (one-on-one list, FUN_80056814) ---------------------------------------------------------------

namespace
{
	bool IsEnemyNotRef(const FSD2CpuController& Ai, int32 Slot)
	{
		// FUN_80057EFC
		const FSD2Fighter* W = Ai.FighterAt(Slot);
		return Ai.P.Body[0].LastAttacker != -1 && W && W->TeamId() != Ai.P.Body[0].Team && W->ControlType != ESD2MatchRole::Referee;
	}

	bool IsEnemyHumanRef(const FSD2CpuController& Ai, int32 Slot)
	{
		// FUN_80057F60 (where that is a foul he takes no revenge on him)
		const FSD2Fighter* W = Ai.FighterAt(Slot);
		return !Ai.HasRule(ESD2CpuRule::Disqualification) && Ai.P.Body[0].LastAttacker != -1 && W && W->TeamId() != Ai.P.Body[0].Team && W->ControlType == ESD2MatchRole::Referee && W->bHuman;
	}

	/** B_TargetSingle FUN_80057DC8: the attacker W+0x90 (an enemy) or the first live opponent */
	class FTargetSingle : public FSD2AiBehaviour
	{
	public:
		virtual void Tick(FSD2CpuController& Ai) override
		{
			if (!Ai.RetargetAllowed())
			{
				return;
			}
			const int32 Hint = Ai.P.Body[0].LastAttacker;
			if (IsEnemyNotRef(Ai, Hint) || IsEnemyHumanRef(Ai, Hint))
			{
				Ai.SetTargetRequest(Hint);
				return;
			}
			for (int32 s = 0; s < 4; ++s)
			{
				const FSD2Fighter* W = Ai.FighterAt(s);
				if (W && W != Ai.GetSelf() && (W->Flags & 1) && W->TeamId() != Ai.P.Body[0].Team && W->MatchRole == SD2Role::Legal)
				{
					Ai.SetTargetRequest(s);
					return;
				}
			}
		}
		virtual const TCHAR* Name() const override { return TEXT("TargetSingle"); }
	};

	/** B_TargetNearest FUN_80057B74 (free-for-all / tag rules / rumble) */
	class FTargetNearest : public FSD2AiBehaviour
	{
	public:
		virtual void Tick(FSD2CpuController& Ai) override
		{
			if (!Ai.RetargetAllowed())
			{
				return;
			}
			const FSD2AiPerception& P = Ai.P;
			int32 Slot = P.Body[0].LastAttacker;
			if (Slot == -1)
			{
				int32 Pick = P.Sorted[0];
				for (int32 i = 0; i < 3; ++i)
				{
					const FSD2AiBody& B = P.Body[P.Sorted[i]];
					if (B.Role == SD2Role::Legal && (P.Body[0].Role == SD2Role::Beaten || (P.SortedSt[i] & (SD2State::FaceUp | SD2State::FaceDown)) == 0))
					{
						Pick = P.Sorted[i];
						break;
					}
				}
				Slot = P.Body[Pick].Slot;
			}
			Ai.SetTargetRequest(Slot);
		}
		virtual const TCHAR* Name() const override { return TEXT("TargetNearest"); }
	};

	/** B_TargetHandicap FUN_80057CD8: on a one-man team, the attacker or the nearest */
	class FTargetHandicap : public FSD2AiBehaviour
	{
	public:
		virtual void Tick(FSD2CpuController& Ai) override
		{
			if (!Ai.RetargetAllowed())
			{
				return;
			}
			const FSD2AiPerception& P = Ai.P;
			if (P.TeamCount[P.Body[0].Team & 3] < 2)
			{
				const int32 Hint = P.Body[0].LastAttacker;
				Ai.SetTargetRequest(Hint == -1 ? P.Body[P.Sorted[0]].Slot : Hint);
			}
		}
		virtual const TCHAR* Name() const override { return TEXT("TargetHandicap"); }
	};

	/** B_IQuitItem FUN_800580CC (ctor 0x8005806C, rule C2 = I QUIT, not the casket - the casket match is C8 and has no
	 *  behaviour of its own; RE/casket_match_findings.md 1): carrying (St 0x800) and neutral (St & 3): the microphone
	 *  (item type 8, slot 0) -> override 0x20 (hold it to him: D + Circle) when he is down (target St & 0x30); any other
	 *  item -> action 0x4E (throw it away) at once (FUN_80059250) */
	class FIQuitItem : public FSD2AiBehaviour
	{
	public:
		virtual void Tick(FSD2CpuController& Ai) override
		{
			const FSD2AiPerception& P = Ai.P;
			if (!(P.St[0] & SD2State::HasAThing) || !(P.St[0] & (SD2State::Stands | SD2State::Walks)))
			{
				return;
			}
			if (P.Body[0].bHasTheMicrophone)
			{
				if (P.St[1] & (SD2State::FaceUp | SD2State::FaceDown))
				{
					Ai.OverrideReq = +ESD2CpuAction::GoToTheTargetAndCover;
				}
			}
			else
			{
				Ai.ActionId = +ESD2CpuAction::ThrowTheThing;
				Ai.ActionSlot.Make(Ai, 0x4E);
			}
		}
		virtual const TCHAR* Name() const override { return TEXT("IQuitItem"); }
	};

	/** B_DropItem 0x800586C0: carrying, and the target on a table (C6) / the cage top (C9), or a thing he does not keep (item 0x29) -> R1.
	 *  With disqualifications he keeps none */
	class FDropItem : public FSD2AiBehaviour
	{
	public:
		virtual void Tick(FSD2CpuController& Ai) override
		{
			const FSD2AiPerception& P = Ai.P;
			const FSD2AiMatchSetup& S = Ai.Shared().Setup;
			if (!(P.St[0] & SD2State::HasAThing))
			{
				return;
			}
			if (((P.St[1] & SD2State::LiesOnATable) && S.bTables) || (P.Loc[1] == SD2Location::CellRoof && S.bCell) || P.Body[0].bPutsItDown || S.bDisqualification)
			{
				Ai.Param = +ESD2CpuButtons::R1;
				Ai.OverrideReq = +ESD2CpuAction::Press;
			}
		}
		virtual const TCHAR* Name() const override { return TEXT("DropItem"); }
	};

	/** B_CageClimbWatch 0x80058030 (ctor FUN_80057FD0, rule BB: CAGE and HELL IN A CELL): the target climbs the cage
	 *  (W+0x224 & 0x400000, motions 0x60E..0x61A) while I stand / walk (& 3) -> override 0x4D (pull him down). The cell's
	 *  own climb 0x687 is not a cage-climb motion, so in HELL IN A CELL it never fires */
	class FCageClimbWatch : public FSD2AiBehaviour
	{
	public:
		virtual void Tick(FSD2CpuController& Ai) override
		{
			if ((Ai.P.St[1] & SD2State::OnLadderOrCage) && (Ai.P.St[0] & (SD2State::Stands | SD2State::Walks)))
			{
				Ai.OverrideReq = +ESD2CpuAction::PullTheClimberDown;
			}
		}
		virtual const TCHAR* Name() const override { return TEXT("CageClimbWatch"); }
	};

	/** B_LadderWatch 0x80058604 (ctor FUN_800585A4, vtable 0x80011C74; rule C7: LADDER and TLC TITLE): I stand / walk
	 *  (+0x5C & 3) and the target is on the ladder (W+0x216: 0x640 on top, 0x641 climbing, 0x642 grabbing at the prize)
	 *  -> override 0x3E (to the ladder, Circle at its foot: the grapple that knocks it over). Recomp rec_ladder_cpu1:
	 *  ovr 0x3E and the CPU's 0xDC at the ladder's foot while the other man reaches for the belt */
	class FLadderWatch : public FSD2AiBehaviour
	{
	public:
		virtual void Tick(FSD2CpuController& Ai) override
		{
			const uint16 M = (uint16)Ai.P.Body[1].Motion;
			if ((Ai.P.St[0] & (SD2State::Stands | SD2State::Walks)) && SD2::Motions().Ladder.AtTheTop.Has(M))
			{
				Ai.OverrideReq = +ESD2CpuAction::KnockTheTargetOffTheLadder;
			}
		}
		virtual const TCHAR* Name() const override { return TEXT("LadderWatch"); }
	};

	/** B_Finisher 0x800582A0: SMACKDOWN prompt (W+0x1F2 == 1) and the target on the other team -> override 0x4A */
	class FFinisher : public FSD2AiBehaviour
	{
	public:
		virtual void Tick(FSD2CpuController& Ai) override
		{
			if (Ai.P.Body[0].bSpecialReady && Ai.P.Body[0].Team != Ai.P.Body[1].Team)
			{
				Ai.OverrideReq = +ESD2CpuAction::Finisher;
			}
		}
		virtual const TCHAR* Name() const override { return TEXT("Finisher"); }
	};

	/** B_SavePartner FUN_800579C4: a pin is being counted -> break it up (0x27) / save a team-mate (0x4F) */
	class FSavePartner : public FSD2AiBehaviour
	{
	public:
		virtual void Tick(FSD2CpuController& Ai) override
		{
			if (Ai.RefState() != SD2RefereeState::CountsAPin)
			{
				return;
			}
			const FSD2AiPerception& P = Ai.P;
			const FSD2AiMatchSetup& S = Ai.Shared().Setup;
			auto PairedOf = [&](const FSD2AiBody& B) -> const FSD2Fighter* { return Ai.FighterAt(B.PairedSlot); };
			if (!S.bTag && !Ai.IsTwoOnTwo())
			{
				if (!(P.St[0] & (SD2State::Stands | SD2State::Walks)))
				{
					return;
				}
				uint32 St;
				if (!S.bHandicap)
				{
					if (Ai.IsFreeForAll())
					{
						Ai.OverrideReq = +ESD2CpuAction::BreakThePin;
						return;
					}
					if (P.Loc[0] != P.Loc[3])
					{
						return;
					}
					const FSD2Fighter* Pinner = PairedOf(P.Body[3]);
					St = Pinner ? Pinner->StateWord : 0;
				}
				else
				{
					St = P.St[1];
				}
				if (St & SD2State::Pins)
				{
					Ai.OverrideReq = +ESD2CpuAction::BreakThePin;
				}
				return;
			}
			if (!P.bHasPartner)
			{
				return;
			}
			const FSD2Fighter* PartnerPaired = PairedOf(P.Body[3]);
			if (PartnerPaired && (PartnerPaired->StateWord & SD2State::Pins))
			{
				Ai.OverrideReq = +ESD2CpuAction::BreakThePin;
			}
			else if (P.St[3] & SD2State::Pins)
			{
				Ai.OverrideReq = +ESD2CpuAction::SaveThePartner;
			}
		}
		virtual const TCHAR* Name() const override { return TEXT("SavePartner"); }
	};

	/** B_CountOut 0x80058344 (rule B7): on the floor, the referee counting (state 4) as far as ReturnsAtCount -> back in */
	class FCountOut : public FSD2AiBehaviour
	{
	public:
		virtual void Tick(FSD2CpuController& Ai) override
		{
			const FSD2AiPerception& P = Ai.P;
			if (P.Loc[0] != SD2Location::Ringside || P.Body[0].Role != SD2Role::Legal)
			{
				return;
			}
			if (!Ai.IsCountedOutSoon())
			{
				return;
			}
			if (P.St[0] & (SD2State::Stands | SD2State::Walks))
			{
				Ai.OverrideReq = +ESD2CpuAction::EnterTheRing;                               // enter the ring
			}
			else if (P.Body[0].Motion == SD2::Motions().Table.Stands)
			{
				Ai.Param = +ESD2CpuButtons::R1Again;                                     // off the table: R1
				Ai.OverrideReq = +ESD2CpuAction::Press;
			}
		}
		virtual const TCHAR* Name() const override { return TEXT("CountOut"); }
	};
}

void FSD2CpuController::BuildBehaviours()
{
	// FUN_800565C0 by control type: 0 FUN_80056814, 1 FUN_80056D34 (special referee), 2/3 FUN_80056BE8
	Behaviours.Reset();
	const FSD2AiMatchSetup& S = Shared().Setup;
	const ESD2MatchRole Ctl = Self ? Self->ControlType : P.Body[0].ControlType;
	BuiltForType = Ctl;
	if (Ctl == ESD2MatchRole::Referee)
	{
		SD2AiBuildRefereeBehaviours(*this);                         // FUN_80056D34 (SD2AiReferee.cpp)
		return;
	}
	if (Ctl != ESD2MatchRole::Wrestler)
	{
		Behaviours.Add(SD2AiMakeTeamWatch(ESD2AiTeamWatch::PartnerRetarget));
		Behaviours.Add(SD2AiMakeTeamWatch(ESD2AiTeamWatch::EntryTimer));
		if (!KeepsHisHandsOff())
		{
			Behaviours.Add(MakeUnique<FFinisher>());
		}
		Behaviours.Add(SD2AiMakeTeamWatch(ESD2AiTeamWatch::DropWeapon));
		if (!KeepsHisHandsOff())
		{
			Behaviours.Add(MakeUnique<FSavePartner>());
		}
		return;
	}
	if (!S.bTag && !IsTwoOnTwo())
	{
		if (!S.bElimination && !S.bOverTheTop && !IsFreeForAll())
		{
			if (S.bHandicap) Behaviours.Add(MakeUnique<FTargetHandicap>());
			else Behaviours.Add(MakeUnique<FTargetSingle>());
		}
		else
		{
			Behaviours.Add(MakeUnique<FTargetNearest>());
		}
	}
	else
	{
		for (ESD2AiTeamWatch Which : { ESD2AiTeamWatch::RetargetTag, ESD2AiTeamWatch::TagOut, ESD2AiTeamWatch::ApronPartner, ESD2AiTeamWatch::IllegalReturn })
		{
			Behaviours.Add(SD2AiMakeTeamWatch(Which));
		}
	}
	if (S.bCage) Behaviours.Add(MakeUnique<FCageClimbWatch>());
	if (S.bIQuit) Behaviours.Add(MakeUnique<FIQuitItem>());      // I QUIT (the casket match, C8, adds none)
	Behaviours.Add(MakeUnique<FDropItem>());
	if (S.bLadder) Behaviours.Add(MakeUnique<FLadderWatch>());  // LADDER / TLC TITLE
	if (S.bOverTheTop) Behaviours.Add(SD2AiMakeTeamWatch(ESD2AiTeamWatch::Rumble));
	Behaviours.Add(MakeUnique<FFinisher>());
	Behaviours.Add(MakeUnique<FSavePartner>());
	if (S.bRingOutCount) Behaviours.Add(MakeUnique<FCountOut>());
}

// ---- the match and the AI object --------------------------------------------------------------------------------

FSD2AiMatchSetup FSD2AiMatchSetup::FromRules(const FSD2MatchRules& Rules, int32 InDifficulty)
{
	FSD2AiMatchSetup S;
	S.Falls = Rules.Falls;
	S.bRopeBreaks = Rules.bRopeBreaks;
	S.bRingOutCount = Rules.bRingOutCount;
	S.bOverTheTop = Rules.bOverTheTop;
	S.bCage = Rules.bCage;
	S.bNoExits = Rules.bNoExits || Rules.bCell;                     // FUN_80013A60: the cell forces it
	S.bTag = Rules.bTag;
	S.Tag = Rules.Tag;
	S.bIQuit = Rules.bIQuit;
	S.bHandicap = Rules.bHandicap;
	S.bElimination = Rules.bElimination;
	S.bTables = Rules.bTables;
	S.bLadder = Rules.bLadder;
	S.bCasket = Rules.bCasket;
	S.bCell = Rules.bCell;
	S.bDisqualification = Rules.bDisqualification;
	S.Difficulty = (uint8)FMath::Clamp(InDifficulty, 0, 2);
	return S;
}


FSD2CpuController::FSD2CpuController()
{
	OwnShared = MakeUnique<FSD2AiShared>();
	SharedPtr = OwnShared.Get();
}

FSD2CpuController::~FSD2CpuController()
{
	// the action objects reference this controller: delete them first
	ActionSlot.Obj.Reset();
	OverrideSlot.Obj.Reset();
}

void FSD2CpuController::SetShared(FSD2AiShared* InShared)
{
	SharedPtr = InShared ? InShared : OwnShared.Get();
	bBehavioursBuilt = false;
}

void FSD2CpuController::InitDetached(const UDataTable* InProfile, int32 InDifficulty)
{
	Profile = InProfile;
	Difficulty = FMath::Clamp(InDifficulty, 0, 2);
	Shared().Setup.Difficulty = (uint8)Difficulty;
	ActionSlot.Obj.Reset();
	OverrideSlot.Obj.Reset();
	RetargetCooldown = Senses().PicksHisTargetEvery;                 // FUN_80054300
	ActionId = OverrideReq = OverrideRun = 0;
	HitLatch = 0;
	RevLatchGrab = RevLatchStrike = 0;                               // FUN_80052844
	AiTicks = 0;
	Param = Buttons = Base = 0;
}

void FSD2CpuController::Init(FSD2Fighter& InSelf, const UDataTable* InProfile, int32 InDifficulty)
{
	Self = &InSelf;
	const USD2AiData& Data = USD2AiData::Get();
	const UDataTable* Own = InSelf.ControlType == ESD2MatchRole::Referee && !InProfile ? InSelf.CpuProfileAsReferee : InSelf.CpuProfile;   // FUN_8001611C: a special referee loads COM/(CHAR+0x167 + 100)
	const bool bOutsider = InSelf.ControlType == ESD2MatchRole::Manager || InSelf.ControlType == ESD2MatchRole::ComesLater;
	InitDetached(bOutsider ? Data.OutsiderProfile.Get() : InProfile ? InProfile : Own ? Own : Data.DefaultProfile.Get(), InDifficulty);   // FUN_800548D0: *(0x8008BDA8) = COM/0200
	FavSlot = -1;
	P = FSD2AiPerception();
	P.Body[0].Sample(InSelf);
	bBehavioursBuilt = false;
}

const USD2AiData& FSD2CpuController::Data()
{
	return USD2AiData::Get();
}

const FSD2AiDistances& FSD2CpuController::Reach()
{
	return Data().Distances;
}

const FSD2AiSenses& FSD2CpuController::Senses()
{
	return Data().Senses;
}

const FSD2AiRingside& FSD2CpuController::Ringside()
{
	return Data().Ringside;
}

bool FSD2CpuController::HasRule(ESD2CpuRule Rule) const
{
	const FSD2AiMatchSetup& S = Shared().Setup;
	switch (Rule)
	{
	case ESD2CpuRule::Tables: return S.bTables;
	case ESD2CpuRule::Ladder: return S.bLadder;
	case ESD2CpuRule::Casket: return S.bCasket;
	case ESD2CpuRule::Cage: return S.bCage;
	case ESD2CpuRule::Cell: return S.bCell;
	case ESD2CpuRule::Disqualification: return S.bDisqualification;
	}
	return false;
}

bool FSD2CpuController::KeepsHisHandsOff() const
{
	return HasRule(ESD2CpuRule::Disqualification) && (Self ? Self->ControlType : P.Body[0].ControlType) == ESD2MatchRole::Manager;
}

int32 FSD2CpuController::RefState() const
{
	return Shared().Referee ? Shared().Referee->State : 0;
}

int32 FSD2CpuController::RefCount() const
{
	return Shared().Referee ? Shared().Referee->Count : 0;
}

bool FSD2CpuController::IsCountedOutSoon() const
{
	return RefState() == SD2RefereeState::CountsOut && RefCount() >= (Shared().Setup.bRingOutCount ? Senses().ReturnsAtCount : 0);
}

void FSD2CpuController::AckHitFlag()
{
	// FUN_800542C0: W+0x94 two-tick latch
	const int32 Hit = Self ? Self->HitFlag : P.Body[0].HitFlag;
	if (Hit != 0)
	{
		if (HitLatch == 1)
		{
			if (Self) Self->HitFlag = 0;
			P.Body[0].HitFlag = 0;
			HitLatch = 0;
		}
		else
		{
			HitLatch = 1;
		}
	}
}

bool FSD2CpuController::ShouldRun()
{
	// FUN_80054028
	const bool bHuman = Self->bHuman;
	const FSD2Fighter* Target = Self->Opponent;
	if (Self->ControlType == ESD2MatchRole::ComesLater)
	{
		if (bHuman || !(Self->Flags & 1) || !Target)
		{
			return false;
		}
	}
	else if (bHuman || !Target)
	{
		ActionId = 0;
		OverrideReq = 0;
		return false;
	}
	if (Shared().MatchTick < Senses().WakesAfter)
	{
		PadBase();
		return false;
	}
	return true;
}

void FSD2CpuController::BeginTick(uint16 BasePad)
{
	SlotPad = BasePad;
	Pad = BasePad;
	bPadWritten = false;
	bRun = false;
	bTickDone = true;
	OptionsTried = 0;
	if (!Self)
	{
		return;
	}
	if (!bBehavioursBuilt || BuiltForType != Self->ControlType)
	{
		SampleBodies();                                              // team counts for the list builder
		BuildBehaviours();
		bBehavioursBuilt = true;
	}
	AckHitFlag();
	if (!ShouldRun())
	{
		return;
	}
	SampleBodies();
	PerceiveFromBodies();
	PadBase();
	bRun = true;
	bTickDone = false;
}

void FSD2CpuController::RunPreTriggers()
{
	if (!bRun || bTickDone)
	{
		return;
	}
	// FUN_80053B40
	if (ActionId == 0)
	{
		if ((P.St[0] & (SD2State::Runs | SD2State::Reaches | SD2State::IsWhipped)) == SD2State::Runs)
		{
			ActionId = +ESD2CpuAction::StopRunning;                                          // running on my own: stop
			ActionSlot.Make(*this, +ESD2CpuAction::StopRunning);
		}
		if (ActionId == 0 && (P.St[0] & SD2State::OnTheTopRope))
		{
			// on the top rope: Down + Cross dive, or R1 (climb down) when far or nothing to hit (+0xB1 / +0xB2)
			Param = ((uint16)P.Dist >= Reach().Far || (P.B1 == 0 && P.B2 == 0)) ? +ESD2CpuButtons::R1 : +ESD2CpuButtons::CrossDown;
			ActionId = +ESD2CpuAction::Press;
			ActionSlot.Make(*this, +ESD2CpuAction::Press);
		}
	}
	if ((P.St[1] & SD2State::ClimbsTheCorner) && P.Loc[0] == SD2Location::Ring && ActionId == 0 && Roll(Senses().RunsAtAClimber.GetWeight()))
	{
		ActionId = +ESD2CpuAction::RunAtTheTargetAndPress;                                              // target climbing a corner: run at him + Cross
		Param = +ESD2CpuButtons::Cross;
		ActionSlot.Make(*this, +ESD2CpuAction::RunAtTheTargetAndPress);
	}
	// FUN_80053C60: tag legal man / rumble entrant entering the ring becomes type 2
	if (Self && P.Loc[0] == SD2Location::Ringside && ((Shared().Setup.bElimination && Self->MatchRole == SD2Role::Beaten && Self->ControlType == ESD2MatchRole::Wrestler) || Self->ControlType == ESD2MatchRole::ComesLater))
	{
		Self->ControlType = ESD2MatchRole::Manager;
		P.Body[0].ControlType = ESD2MatchRole::Manager;
		BuildBehaviours();
		Profile = USD2AiData::Get().OutsiderProfile;
	}
}

void FSD2CpuController::MakeOverride(uint8 Id, bool bChained)
{
	// FUN_80059900: only when the id differs from the running one
	if (OverrideRun == Id)
	{
		return;
	}
	OverrideSlot.Obj.Reset();
	if (!bChained)
	{
		OverrideRun = Id;
	}
	OverrideSlot.Obj = FSD2AiActionRegistry::Get().MakeOverride(*this, Id);
	if (!OverrideSlot.Obj && Id != 0)
	{
		OverrideReq = OverrideRun = 0;                               // port safety: an unported override is dropped
	}
}

void FSD2CpuController::RunBehaviours()
{
	if (!bRun || bTickDone)
	{
		return;
	}
	for (TUniquePtr<FSD2AiBehaviour>& B : Behaviours)
	{
		B->Tick(*this);
	}
	if (OverrideReq)
	{
		MakeOverride(OverrideReq, false);
		if (OverrideReq)
		{
			ActionId = 0;                                            // a requested override kills the action
			ActionSlot.Make(*this, +ESD2CpuAction::None);
		}
	}
}

bool FSD2CpuController::OverrideSlotRun()
{
	// FUN_80059BCC
	if (!OverrideSlot.Obj)
	{
		return false;
	}
	const int32 R = OverrideSlot.Obj->Update();
	if (R == FSD2AiAction::Continue)
	{
		return true;
	}
	if (R == FSD2AiAction::End)
	{
		OverrideSlot.Obj.Reset();
		OverrideReq = OverrideRun = 0;
		return false;
	}
	OverrideReq = (uint8)R;                                          // chained: created now, +0xBB keeps the old id
	MakeOverride((uint8)R, true);
	return true;
}

bool FSD2CpuController::RunOverride()
{
	if (!bRun || bTickDone)
	{
		return false;
	}
	if (OverrideSlotRun())
	{
		Pad = Base | Buttons;
		bTickDone = true;
		return true;
	}
	return false;
}

bool FSD2CpuController::RunAction()
{
	if (!bRun || bTickDone)
	{
		return false;
	}
	if (ActionSlot.Run(*this))
	{
		Pad = Base | Buttons;
		bTickDone = true;
		return true;
	}
	ActionId = 0;                                                    // it has ended: the head of FUN_8005543C
	return false;
}

uint16 FSD2CpuController::EndTick()
{
	bTickDone = true;
	if (SharedPtr == OwnShared.Get())
	{
		OwnShared->EndFrame();                                       // private globals: count our own match ticks
	}
	return Pad;
}

uint16 FSD2CpuController::Tick(uint16 BasePad)
{
	BeginTick(BasePad);
	RunPreTriggers();
	RunBehaviours();
	if (!RunOverride() && !RunAction())
	{
		Evaluate();
	}
	return EndTick();
}

void FSD2CpuController::SetTargetRequest(int32 Slot)
{
	// FUN_80053D58
	RetargetCooldown = Senses().PicksHisTargetEvery;
	if (Self) Self->LastAttacker = -1;
	P.Body[0].LastAttacker = -1;
	if (P.Body[1].Slot != Slot)
	{
		ActionId = +ESD2CpuAction::SwitchTheTarget;
		ActionSlot.Make(*this, +ESD2CpuAction::SwitchTheTarget);
		SwitchSlot = (uint8)Slot;
	}
}

bool FSD2CpuController::RetargetAllowed()
{
	// FUN_80057018
	if (P.Body[0].Team == P.Body[1].Team && ActionId != +ESD2CpuAction::SwitchTheTarget)
	{
		RetargetCooldown = 0;
	}
	if (P.Body[0].LastAttacker != -1)
	{
		if (P.Body[0].LastAttacker == P.Body[0].Slot)
		{
			if (Self) Self->LastAttacker = -1;
			P.Body[0].LastAttacker = -1;
		}
		RetargetCooldown = 0;
	}
	return OverrideReq == 0 && RetargetCooldown == 0;
}

bool FSD2CpuController::CellDoorOut(int32 Side) const
{
	if (Self && Self->Cell)
	{
		return Self->Cell->Door[Side & 3] != 0;
	}
	return Shared().CellDoors[Side & 3] != 0;
}
