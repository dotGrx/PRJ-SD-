// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
//
// CPU AI perception: AI_Perceive FUN_800528E4 and its helpers, the AI's geometry
// (RE/ai_architecture_findings.md 2.2, 2.3, 5).

#include "SD2/AI/SD2CpuController.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Arena/SD2ArenaData.h"
#include "SD2/Arena/SD2RingSim.h"
#include "SD2/Data/SD2AiData.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Wrestler/SD2Locomotion.h"
#include "SD2/Arena/SD2Prop.h"

namespace
{
	const uint16 PadTableWide[4096] =                              // 0x80088DE0.. (RE/tools/export_ai_padwide.py)
	{
#include "SD2/AI/SD2AiPadTableWide.inl"
	};

	/** 0x8008668C */
	int32 CornerX(int32 Corner) { return (Corner & 3) >= 2 ? SD2::Places().Ropes : -SD2::Places().Ropes; }
	int32 CornerZ(int32 Corner) { return (Corner & 3) == 1 || (Corner & 3) == 2 ? SD2::Places().Ropes : -SD2::Places().Ropes; }

}

int32 SD2Ai::AngleToDir8(int32 Angle)
{
	// FUN_8005A088: 0x100 + 0x200 steps
	const int32 A = Angle & 0xFFFF;
	int32 D = 0, Lim = 0x100;
	while (D < 9 && A >= Lim)
	{
		++D;
		Lim += 0x200;
	}
	return D & 7;
}

bool SD2Ai::IsFacing(const FSD2AiPosRec& A, const FSD2AiPosRec& B, int32 Range)
{
	// FUN_800531DC
	const int32 At = FSD2Locomotion::RAtan2(B.Z - A.Z, B.X - A.X);
	const int32 U = (((0x1C00 - At) & 0xFFF) + (0x800 - A.Facing)) & 0xFFF;
	return 0x800 - Range < U && U < Range + 0x800;
}

uint8 SD2Ai::DamageLevel(const int16 Hp[4])
{
	// FUN_800530A8
	const FSD2AiSenses& N = FSD2CpuController::Senses();
	auto Count = [&](int32 Lim) { int32 N = 0; for (int32 k = 0; k < 4; ++k) N += Hp[k] < Lim ? 1 : 0; return N; };
	uint8 L = Count(N.HurtBelow) > 1 ? 1 : 0;
	if (Count(N.BadlyHurtBelow) > 1) L = 2;
	if (Count(N.NearlyBeatenBelow) > 1 || Count(N.OnePartBelow) > 0) L = 3;
	return L;
}

uint8 SD2Ai::RingSide(const FSD2AiPosRec& R)
{
	// FUN_80038D04: 0 -z, 1 -x, 2 +z, 3 +x
	const int32 AZ = FMath::Abs(R.Z), AX = FMath::Abs(R.X);
	if (AX < AZ)
	{
		return R.Z > 0 ? 2 : 0;
	}
	return R.X > 0 ? 3 : 1;
}

uint8 SD2Ai::NearestCorner(const FSD2AiPosRec& R)
{
	// FUN_80038CCC: 0 (-x,-z), 1 (-x,+z), 2 (+x,+z), 3 (+x,-z)
	if (R.X < 1)
	{
		return R.Z > 0 ? 1 : 0;
	}
	return R.Z > 0 ? 2 : 3;
}

int32 SD2Ai::RopeDist(int32 Side, const FSD2AiPosRec& R)
{
	switch (Side & 3)
	{
	case 0: return SD2::Places().Ropes + (int16)R.Z;
	case 1: return SD2::Places().Ropes + (int16)R.X;
	case 2: return SD2::Places().Ropes - (int16)R.Z;
	default: return SD2::Places().Ropes - (int16)R.X;
	}
}

int32 SD2Ai::AngleToMiddle(const FSD2AiPosRec& R)
{
	return (0x1C00 - FSD2Locomotion::RAtan2(-(int16)R.Z, -(int16)R.X)) & 0xFFF;
}

uint8 SD2Ai::WayRound(int32 Corner, int32 Side)
{
	const int32 Ahead = (Side - Corner) & 3;                         // corner c lies between the sides c and c + 1
	return Ahead == 1 || Ahead == 2 ? 1 : 0;
}

int32 SD2Ai::CornerAngle(int32 C, const FSD2AiPosRec& R)
{
	// FUN_80038C3C
	return FSD2Locomotion::RAtan2(R.Z - CornerZ(C), CornerX(C) - R.X) - 0x400;
}

int32 SD2Ai::CornerDist(int32 C, const FSD2AiPosRec& R)
{
	return Dist(CornerX(C), CornerZ(C), R.X, R.Z);   // FUN_80038C84
}

uint16 SD2Ai::Situation(uint32 SelfSt, uint32 TargetSt, int32 SelfMotion, bool bPinnedByAnyone)
{
	uint16 Sit = 1;
	if ((SelfSt & (SD2State::Stands | SD2State::Walks | SD2State::StandsOnATable | SD2State::OnTheTopRope)) || SelfMotion == SD2::Motions().Ladder.OnTop)
	{
		const uint32 T = TargetSt;
		Sit = (T & (SD2State::Dazed | SD2State::OnTheRopes)) ? 4 : (T & (SD2State::DazedInTheCorner | SD2State::SitsInTheCorner)) ? 8 : (T & (SD2State::FaceUp | SD2State::FaceDown)) ? 0x10 : (T & SD2State::LiesOnATable) ? 0x80 : (T & SD2State::InTheCasket) ? 0x100 : 2;
		if (T & (SD2State::IsHeld | SD2State::Pins))
		{
			Sit = 2;
		}
	}
	if (SelfSt & SD2State::Helpless)
	{
		Sit = 0x20;
	}
	if ((SelfSt & SD2State::Busy) || SelfMotion == SD2::Motions().Holds.FromTheWhipByCross)
	{
		Sit = 0x40;
	}
	if (bPinnedByAnyone)
	{
		Sit = 0x20;
	}
	return Sit;
}

uint16 SD2Ai::DirPad(int32 D)
{
	using namespace SD2Pad;
	static const uint16 Pad[8] = { Down, Down | Left, Left, Up | Left, Up, Up | Right, Right, Down | Right };   // 0x80088DE0
	return (D >= 0 && D < 8) ? Pad[D] : 0;
}

uint16 SD2Ai::DirPadRaw(int32 Index)
{
	// FUN_8005A0FC: no range check in SD2 (the index is a short, -1 = nothing)
	return (Index >= 0 && Index < 4096) ? PadTableWide[Index] : 0;
}

// ---------------------------------------------------------------------------------------------------------------

void FSD2AiBody::Sample(FSD2Fighter& W)
{
	F = &W;
	Slot = W.Index;
	Team = W.TeamId();
	Loc = W.Location;
	Role = W.MatchRole;
	Motion = W.Runner.Id;
	Sel = W.Runner.Sel;
	Frame = W.Runner.Frame;
	St = W.StateWord;
	Flags = W.Flags;
	Stun = W.Stun;
	Rev = W.ReverseTimer;
	Facing = W.Loco.Facing;
	PelvisX = FMath::RoundToInt(W.BoneT[0].X);
	PelvisZ = FMath::RoundToInt(W.BoneT[0].Z);
	AnchorX = W.Loco.X;
	AnchorZ = W.Loco.Z;
	TargetSlot = W.Opponent ? W.Opponent->Index : -1;
	PairedSlot = W.Partner ? W.Partner->Index : -1;
	OppAngle = (int16)W.TargetAngle;                             // both as he saw them in his own last frame, before his step
	OppDist = W.TargetDist;
	for (int32 k = 0; k < 4; ++k)
	{
		Hp[k] = W.Hp[k];
	}
	bApron = W.bApronContact;
	bWall = W.WallId != 0;
	b162 = false;
	bRope = W.bRopeContact;
	bCage = W.bRoofHoleContact;                                   // +0x164 (FUN_800366C8, roof broken)
	bAtRopes = W.IsAtRopes();
	StickDir = W.StickDir;
	ComboStep = W.ComboStep;
	SpecialMotion = W.SpecialMotion;
	bSpecialReady = W.bSpecialReady;
	HitFlag = W.HitFlag;
	LastAttacker = W.LastAttacker;
	ControlType = W.ControlType;
	bHuman = W.bHuman;
	bHumanSlot = W.bHumanSlot;
	bHasTheMicrophone = W.Carried() && W.Carried()->Rules.bForIQuit;
	bPutsItDown = W.Carried() && W.Carried()->Rules.bPutDownByCpu;
}

FSD2Fighter* FSD2CpuController::FighterAt(int32 Slot) const
{
	if (!Self || Slot < 0)
	{
		return nullptr;
	}
	if (Self->Index == Slot)
	{
		return Self;
	}
	for (FSD2Fighter* W : Self->Everyone)
	{
		if (W && W->Index == Slot)
		{
			return W;
		}
	}
	if (Self->Opponent && Self->Opponent->Index == Slot)
	{
		return Self->Opponent;
	}
	return nullptr;
}

bool FSD2CpuController::IsFreeForAll() const
{
	// FUN_800541C4: every team < 2 members and >= 3 wrestlers
	const uint8* N = P.TeamCount;
	return N[0] < 2 && N[1] < 2 && N[2] < 2 && N[3] < 2 && N[0] + N[1] + N[2] + N[3] >= 3;
}

bool FSD2CpuController::IsTwoOnTwo() const
{
	return P.TeamCount[0] == 2 && P.TeamCount[1] == 2 && !Shared().Setup.bTag; // FUN_80054234
}

void FSD2CpuController::SampleBodies()
{
	// FUN_800528E4, first half: team counts (FUN_80054154), target +0x28 = W+0x328, other +0x2C / partner +0x30
	FSD2Fighter* Target = Self->Opponent;
	TArray<FSD2Fighter*> Slots;
	Slots.SetNumZeroed(4);
	for (int32 s = 0; s < 4; ++s)
	{
		Slots[s] = FighterAt(s);
	}
	FMemory::Memzero(P.TeamCount);
	for (FSD2Fighter* W : Slots)
	{
		if (W && W->ControlType == ESD2MatchRole::Wrestler)
		{
			++P.TeamCount[W->TeamId() & 3];
		}
	}

	if (!Target)
	{
		return;
	}
	FSD2Fighter* Other = nullptr;
	FSD2Fighter* Partner = nullptr;
	const FSD2AiMatchSetup& S = Shared().Setup;
	if (!S.bElimination && !S.bOverTheTop && !IsFreeForAll())
	{
		if (!S.bHandicap || S.bTag)
		{
			for (FSD2Fighter* W : Slots)
			{
				if (W && W != Self && (W != Target || W->TeamId() == Self->TeamId()) && (W->Flags & 1))
				{
					(W->TeamId() == Self->TeamId() ? Partner : Other) = W;
				}
			}
		}
		else
		{
			for (FSD2Fighter* W : Slots)
			{
				if (W && W != Self && W != Target)
				{
					if (!Other) Other = W;
					else if (!Partner) Partner = W;
				}
			}
		}
	}
	else
	{
		uint32 U = (uint32)(Self->Index + 1) & 3;
		if (Target && (int32)U == Target->Index)
		{
			Partner = Slots[(U + 1) & 3];
			Other = Slots[(U + 2) & 3];
		}
		else
		{
			Partner = Slots[U];
			U = (U + 1) & 3;
			if (Target && (int32)U == Target->Index)
			{
				U = (U + 1) & 3;
			}
			Other = Slots[U];
		}
	}

	P.Body[0].Sample(*Self);
	P.Body[1].Sample(*Target);
	P.bHasOther = Other != nullptr;
	P.bHasPartner = Partner != nullptr;
	if (Other) P.Body[2].Sample(*Other); else P.Body[2] = P.Body[1];
	if (Partner) P.Body[3].Sample(*Partner); else P.Body[3] = P.Body[0];
}

void FSD2CpuController::PerceiveFromBodies()
{
	// FUN_800528E4, second half
	for (int32 i = 0; i < 4; ++i)
	{
		const FSD2AiBody& B = P.Body[i];
		P.St[i] = B.St;
		P.Pos[i].Facing = B.Facing & 0xFFF;                          // FUN_800531A4
		P.Pos[i].Z = (int16)B.PelvisZ;
		P.Pos[i].X = (int16)B.PelvisX;
		P.Loc[i] = B.Loc;
	}
	P.SortedSt[0] = P.St[1];
	P.SortedSt[1] = P.St[2];
	P.SortedSt[2] = P.St[3];
	P.Side[0] = SD2Ai::RingSide(P.Pos[0]);
	P.Side[1] = SD2Ai::RingSide(P.Pos[1]);
	P.Side[2] = SD2Ai::RingSide(P.Pos[3]);
	P.Corner[0] = SD2Ai::NearestCorner(P.Pos[0]);
	P.Corner[1] = SD2Ai::NearestCorner(P.Pos[1]);
	P.Corner[2] = SD2Ai::NearestCorner(P.Pos[2]);
	P.Out[0] = (P.Loc[0] != SD2Location::Ring && P.Loc[0] != SD2Location::CellRoof) ? 1 : 0; // FUN_80053D38
	P.Out[1] = (P.Loc[1] != SD2Location::Ring && P.Loc[1] != SD2Location::CellRoof) ? 1 : 0;
	P.Angle = (P.Body[0].OppAngle + 0x2000) & 0xFFF;
	P.Dist = P.Body[0].OppDist & 0xFFFF;
	P.DistOther = SD2::Dist(P.Pos[0].X, P.Pos[0].Z, P.Pos[2].X, P.Pos[2].Z) & 0xFFFF;
	P.DistPartner = SD2::Dist(P.Pos[0].X, P.Pos[0].Z, P.Pos[3].X, P.Pos[3].Z) & 0xFFFF;
	P.Sorted[0] = 1; P.Sorted[1] = 2; P.Sorted[2] = 3;
	P.SortedDist[0] = P.Dist; P.SortedDist[1] = P.DistOther; P.SortedDist[2] = P.DistPartner;
	if (!P.bHasPartner)
	{
		P.Sorted[2] = 1;                                             // partner = self: the third entry is the target
		P.SortedDist[2] = P.Body[0].OppDist & 0xFFFF;
	}
	for (bool bSwapped = true; bSwapped;)
	{
		bSwapped = false;
		for (int32 i = 0; i < 2; ++i)
		{
			if (P.SortedDist[i + 1] < P.SortedDist[i])
			{
				Swap(P.SortedDist[i], P.SortedDist[i + 1]);
				Swap(P.SortedSt[i], P.SortedSt[i + 1]);
				Swap(P.Sorted[i], P.Sorted[i + 1]);
				bSwapped = true;
			}
		}
	}

	// situation +0xBE; someone pinning me (their 0x4000000, their +0x31C == me) -> 0x20
	const int32 Me = P.Body[0].Slot;
	bool bPinned = false;
	for (int32 i = 1; i < 4; ++i)
	{
		bPinned |= (P.St[i] & SD2State::Pins) && P.Body[i].PairedSlot == Me && !(i == 3 && !P.bHasPartner);
	}
	P.Situation = SD2Ai::Situation(P.St[0], P.St[1], P.Body[0].Motion, bPinned);

	const uint32 T = P.St[1];
	P.B1 = (T & SD2State::CanBeHit) != 0 || T == 0;
	if ((T & SD2State::IsHeld) || ((T & SD2State::Strikes) && P.Body[0].Rev < Senses().AttacksAStrikerFrom)
		|| ((T & SD2State::Reaches) && (int16)P.Body[1].Frame < Senses().AttacksAReacherFrom))
	{
		P.B1 = 0;
	}
	P.B2 = !(T & (SD2State::IsHeld | SD2State::Pins)) && (T & (SD2State::FaceUp | SD2State::FaceDown | SD2State::LiesOnATable | SD2State::InTheCasket)) && P.Body[1].Stun > 0;
	P.B0 = !(T & (SD2State::IsHeld | SD2State::Pins)) && (T & SD2State::OnHisFeet);
	if (RetargetCooldown != 0)
	{
		--RetargetCooldown;
	}
	++AiTicks;
	P.DamageLevel = SD2Ai::DamageLevel(P.Body[1].Hp);
	P.FacingTarget = SD2Ai::IsFacing(P.Pos[0], P.Pos[1], Senses().Faces);
	P.TargetFacing = SD2Ai::IsFacing(P.Pos[1], P.Pos[0], Senses().NotBehind);
}

bool FSD2CpuController::ReversalOpportunity()
{
	// FUN_80053DD0
	const uint32 T = P.St[1], S = P.St[0];
	const FSD2AiBody& Me = P.Body[0];
	const FSD2AiBody& Him = P.Body[1];
	if ((T & SD2State::HasAThing) && Him.Motion != SD2::Motions().Carry.StrikesDown) return false;
	if (S & SD2State::HasAThing) return false;
	if (S & (SD2State::OnTheApron | SD2State::ReachesForTheTag)) return false;
	if ((S & SD2State::CaughtStriking) && Me.Frame == Senses().CountersACounterAt) return true;
	if (Me.Motion == SD2::Motions().Holds.FromTheWhipByCross && Me.Frame == Senses().CountersOutOfAWhipAt) return true;
	if (P.Dist >= Reach().Reverse) return false;
	if (Me.Rev != -1) return false;
	if (!(Me.Flags & SD2Flags::Reversible)) return false;
	if (T & SD2State::Strikes)
	{
		const uint32 TF = Him.Flags;
		if (TF & (SD2Flags::Attacking | SD2Flags::StrikesOn))
		{
			if (RevLatchStrike == 0)
			{
				RevLatchStrike = 1;
				return true;
			}
		}
		else if (RevLatchStrike == 1 && !((uint32)Me.Rev < (uint32)SD2::Fight().Times.ReversalWorks && (Me.Flags & SD2Flags::Reversible)))   // FUN_80049E88(self)
		{
			RevLatchStrike = 0;
		}
	}
	else
	{
		RevLatchStrike = 0;
	}
	if (!(T & SD2State::Reaches) || (int16)Him.Frame > Senses().ReversesAReachUntil)
	{
		RevLatchGrab = 0;
		return false;
	}
	if (RevLatchGrab)
	{
		return false;
	}
	RevLatchGrab = 1;
	return true;
}

bool FSD2CpuController::NearOwnRopes() const
{
	// FUN_800540E4 / FUN_8005356C
	const FSD2AiMatchSetup& S = Shared().Setup;
	if (!S.bOverTheTop && S.bNoExits)
	{
		return false;
	}
	return SD2Ai::RopeDist(P.Side[0], P.Pos[0]) < (S.bOverTheTop ? Reach().RopesOverTheTop : Reach().Ropes);
}

namespace
{
	/** the way an arena's map has from one point to another as SD2's table entry: -1 straight, 0..7 walk, 10..17 run; false: there is none */
	bool NavEntry(const USD2ArenaData* Arena, const FSD2AiPosRec& From, const FSD2AiPosRec& To, int32& Out)
	{
		// s16 compares of the pos record (+6 z, +8 x)
		const int32 A = Arena ? Arena->RegionOf((int16)From.X, (int16)From.Z) : INDEX_NONE;
		const int32 B = Arena ? Arena->RegionOf((int16)To.X, (int16)To.Z) : INDEX_NONE;
		if (A == INDEX_NONE || B == INDEX_NONE || !Arena->CpuMap[A].Ways.IsValidIndex(B))
		{
			return false;
		}
		const ESD2CpuWay Way = Arena->CpuMap[A].Ways[B];
		Out = Way == ESD2CpuWay::Straight ? -1 : Way < ESD2CpuWay::RunDown ? (int32)Way - (int32)ESD2CpuWay::WalkDown : 10 + (int32)Way - (int32)ESD2CpuWay::RunDown;
		return true;
	}
}

namespace
{
	/** a man of his is pushed by a wall there */
	bool IsAtAWall(const FSD2Fighter& Man, int32 X, int32 Z)
	{
		const TArray<FSD2Boundary>* Walls = Man.Arena->SelectList(Man.Location, Man.Flags, X);
		FIntVector Push = FIntVector::ZeroValue;
		uint8 Wall = 0, Apron = 0;
		for (int32 i = 0; Walls && i < Walls->Num(); ++i)
		{
			(*Walls)[i].Push(FVector(X, 0, Z), Push, Wall, Apron);
		}
		return Push != FIntVector::ZeroValue;
	}
}

bool FSD2CpuController::IsWithoutARing() const
{
	return Self && Self->Arena && Self->Arena->IsBackstage() && !SD2::HasOriginalFaults();
}

bool FSD2CpuController::KnowsNoWay() const
{
	return IsWithoutARing() && (!Shared().Setup.Arena || Shared().Setup.Arena->CpuMap.Num() == 0);
}

int32 FSD2CpuController::WayPastTheWalls(const FSD2AiPosRec& To) const
{
	// straight, else the direction nearest to it in which a step or two are free
	constexpr int32 Step = 200;
	const FVector2D At((int16)P.Pos[0].X, (int16)P.Pos[0].Z), Goal((int16)To.X, (int16)To.Z);
	if (FVector2D::Distance(At, Goal) < Step)
	{
		return -1;
	}
	const int32 Angle = (0x1C00 - FSD2Locomotion::RAtan2((int32)(Goal.Y - At.Y), (int32)(Goal.X - At.X))) & 0xFFF;
	const int32 Straight = SD2Ai::AngleToDir8(Angle) & 7;
	const int32 Near = ((Angle - Straight * 0x200 + 0x800) & 0xFFF) >= 0x800 ? 1 : -1;      // the neighbour on the goal's side first
	for (const int32 Turn : { 0, Near, -Near, 2 * Near, -2 * Near })
	{
		static const FIntPoint Ways[8] = { { 0, -1 }, { -1, -1 }, { -1, 0 }, { -1, 1 }, { 0, 1 }, { 1, 1 }, { 1, 0 }, { 1, -1 } };
		const FIntPoint Way = Ways[(Straight + Turn) & 7];
		if (!IsAtAWall(*Self, (int32)At.X + Step * Way.X, (int32)At.Y + Step * Way.Y))
		{
			return Turn == 0 ? -1 : (Straight + Turn) & 7;
		}
	}
	return -1;
}

bool FSD2CpuController::PathClear(const FSD2AiPosRec& To) const
{
	// FUN_80053618(AI, To): the arena's map (-1 = clear), the ring's test without one
	int32 Entry = 0;
	if (NavEntry(Shared().Setup.Arena, P.Pos[0], To, Entry))
	{
		return Entry == -1;
	}
	if (KnowsNoWay())
	{
		// an area without a map (SD2 looks for its ring there): nothing but walls can be in the way
		const FIntPoint A((int16)P.Pos[0].X, (int16)P.Pos[0].Z), B((int16)To.X, (int16)To.Z);
		constexpr int32 Parts = 16;
		for (int32 i = 1; i < Parts; ++i)
		{
			if (IsAtAWall(*Self, A.X + (B.X - A.X) * i / Parts, A.Y + (B.Y - A.Y) * i / Parts))
			{
				return false;
			}
		}
		return true;
	}
	const FSD2AiRingside& R = Ringside();
	const int32 FZ = (int16)P.Pos[0].Z, FX = (int16)P.Pos[0].X, TZ = (int16)To.Z, TX = (int16)To.X;
	auto SameSide = [&R](int32 Mine, int32 His) { return Mine > R.SameSideFrom && His > R.SameSideTo; };
	if (!SameSide(FZ, TZ) && !SameSide(-FZ, -TZ) && !SameSide(FX, TX) && !SameSide(-FX, -TX))
	{
		return false;                                                // the ring is in the way
	}
	if (TZ > R.RampFrom && FMath::Abs(TX) < R.RampHalf)
	{
		return FMath::Abs(FX) <= R.RampEnd;
	}
	return TZ >= -R.TableFrom || FMath::Abs(TX) >= R.TableHalf || FMath::Abs(FX) <= R.TableHalf;
}

int32 FSD2CpuController::NavLookup(const FSD2AiPosRec& To) const
{
	// FUN_8005383C(AI, AI+0x78, To); -1 without a map
	int32 Entry = -1;
	const USD2ArenaData* Arena = Shared().Setup.Arena;
	const bool bTable = NavEntry(Arena, P.Pos[0], To, Entry);
	static const bool bLog = FParse::Param(FCommandLine::Get(), TEXT("SD2AiNavLog"));   // probes: every lookup
	if (bLog && bTable)
	{
		UE_LOG(LogTemp, Display, TEXT("SD2AINAV %s act %x from (%d, %d) r%d to (%d, %d) r%d -> %d"), *Arena->GetName(), ActionId,
			(int16)P.Pos[0].X, (int16)P.Pos[0].Z, Arena->RegionOf((int16)P.Pos[0].X, (int16)P.Pos[0].Z), (int16)To.X, (int16)To.Z,
			Arena->RegionOf((int16)To.X, (int16)To.Z), Entry);
	}
	return bTable ? Entry : KnowsNoWay() ? WayPastTheWalls(To) : -1;
}
