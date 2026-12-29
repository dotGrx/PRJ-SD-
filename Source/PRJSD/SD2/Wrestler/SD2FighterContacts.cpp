// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
//
// What happens when bodies meet: the frame's hit volumes and late step, the body push, and the contact callbacks with their strikes,
// grabs, counters, reactions and damage. Who comes when: FSD2ObjectPass.

#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Wrestler/SD2FighterMath.h"
#include "SD2/AI/SD2CpuController.h"
#include "SD2/Arena/SD2Arena.h"
#include "SD2/Arena/SD2Prop.h"
#include "SD2/Arena/SD2RingSim.h"
#include "SD2/Match/SD2Match.h"
#include "SD2/Match/Types/Continuous/SD2ContinuousMatch.h"
#include "SD2/Match/Types/HellInACell/SD2Cell.h"
#include "SD2/Data/SD2InputData.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Data/SD2StateMotions.h"

namespace SD2Fight
{
	int32 FirstPartTouched(const TArray<FSD2Sphere>& Hurt, const TArray<FSD2Sphere>& Atk, FVector& OutContact)
	{
		for (int32 VP = 0; VP < 6; ++VP)
		{
			int32 NV = 0;
			for (const FSD2Sphere& B : Hurt) NV += B.Part == VP;
			if (!NV)
			{
				continue;
			}
			for (int32 AP = 0; AP < 6; ++AP)
			{
				for (const FSD2Sphere& B : Hurt)
				{
					if (B.Part != VP) continue;
					for (const FSD2Sphere& A : Atk)
					{
						const double R = A.Radius + B.Radius;
						if (A.Part == AP && FMath::Abs(A.Center.X - B.Center.X) <= R && FMath::Abs(A.Center.Y - B.Center.Y) <= R
							&& FMath::Abs(A.Center.Z - B.Center.Z) <= R)
						{
							const FVector Sum = A.Center + B.Center;
							OutContact = NV == 1 ? B.Center
								: FVector(FMath::FloorToDouble(Sum.X * 0.5), FMath::FloorToDouble(Sum.Y * 0.5), FMath::FloorToDouble(Sum.Z * 0.5));
							return VP;
						}
					}
				}
			}
		}
		return -1;
	}

	int32 ReactionRevClass(int32 R)
	{
		const FSD2Reaction* E = FSD2CombatData::Get().FindReaction(R);
		return !E ? -1 : E->Counter == ESD2CounterKind::Plain ? 255 : (int32)E->Counter;
	}

	int32 PickOne(FSD2Fighter& F, const TArray<int32>& List, int32 N)
	{
		N = FMath::Clamp(N, 0, List.Num());
		return N > 0 ? List[F.Rand() % N] : 0;
	}
}

using namespace SD2Fight;

// ------------------------------------------------------------------------------------------ shapes

namespace
{
	/** FUN_80040608 (the wrestler's volumes, built once at the match start from CHAR +0x102 = W+0x212): the point
	 *  tables @0x80088A58 / @0x80088AC8 are scaled by the body scale (bigger and smaller alike), the radii (bytes
	 *  @0x8008C034 hurt, @0x8008C03C attack) only grow with it: r * max(scale, 0x1000) >> 12. The bones' matrices carry the
	 *  scale too, so the points end up scaled twice, as in the game */
	FIntVector ScalePoint(const FIntVector& P, int32 Scale)
	{
		return FIntVector((P.X * Scale) >> 12, (P.Y * Scale) >> 12, (P.Z * Scale) >> 12);
	}
	float ScaleRadius(float R, int32 Scale)
	{
		return (float)(((int32)R * FMath::Max(Scale, 4096)) >> 12);
	}
}

void FSD2Fighter::BuildBodySpheres(TArray<FSD2Sphere>& Out) const
{
	for (const FSD2HitShape& S : FSD2CombatData::Get().Tuning.HurtShapes)
	{
		for (const FIntVector& P : S.Points)
		{
			FSD2Sphere Sp;
			Sp.Center = Transform(BoneR[S.Bone], BoneT[S.Bone], ScalePoint(P, BodyScale));
			Sp.Radius = ScaleRadius((float)S.Radius, BodyScale);
			Sp.Part = (uint8)S.Part;
			Out.Add(Sp);
		}
	}
}

void FSD2Fighter::BuildAttackSpheres(TArray<FSD2Sphere>& Out) const
{
	BuildAttackSpheresMask(Out, AttackMask);
}

void FSD2Fighter::BuildAttackSpheresMask(TArray<FSD2Sphere>& Out, uint8 InMask) const
{
	// FUN_80041958: a mirrored motion swaps the left / right arm and leg volumes (its keys play on the other side's limbs)
	const int32 Mask = Runner.Pose.bMirror ? (InMask & ~0x3C) | ((InMask & 0x14) << 1) | ((InMask & 0x28) >> 1) : InMask;
	for (const FSD2HitShape& S : FSD2CombatData::Get().Tuning.AttackShapes)
	{
		if (!(Mask & (1 << (int32)S.Part)))
		{
			continue;
		}
		for (const FIntVector& P : S.Points)
		{
			FSD2Sphere Sp;
			Sp.Center = Transform(BoneR[S.Bone], BoneT[S.Bone], ScalePoint(P, BodyScale));
			Sp.Radius = ScaleRadius((float)S.Radius, BodyScale);
			Sp.Part = (uint8)S.Part;
			Out.Add(Sp);
		}
	}
}

void FSD2Fighter::BuildGrabSpheres(int32 Kind, TArray<FSD2Sphere>& Out) const
{
	const FSD2CombatData& D = FSD2CombatData::Get();
	if (!D.Tuning.GrabReaches.IsValidIndex(Kind - 1))
	{
		return;
	}
	for (const FIntVector& G : D.Tuning.GrabReaches[Kind - 1].Points)
	{
		int32 X, Z;
		RotateXZ(Loco.Facing, G.X, G.Z, X, Z);
		FSD2Sphere Sp;
		Sp.Center = FVector(Loco.X + X, AnchorY + G.Y, Loco.Z + Z);
		Sp.Radius = ScaleRadius((float)D.GrabRadius, BodyScale);     // the reach points are the fixed table, unscaled
		Sp.Part = (uint8)ESD2HitPart::LeftArm;
		Out.Add(Sp);
	}
}

// ------------------------------------------------------------------------------------------ the end of a frame

void FSD2Fighter::BuildVolumes()
{
	// FUN_80040B74, from the bones of this frame's handler: nobody can hit a man with flag 4; in a reach window the attack is the four
	// reach points alone, else the parts the motion's 57 named; a run is an attack with every part
	const USD2StateMotions& Mo = SD2::Motions();
	HurtVolumes.Reset();
	AttackVolumes.Reset();
	if (!(Flags & SD2Flags::Grappled))
	{
		BuildBodySpheres(HurtVolumes);
		NoteBodyBottom(HurtVolumes);
	}
	if (Runner.Id == Mo.Run.Runs)
	{
		AttackMask |= 0x3F;
		Flags |= SD2Flags::Attacking;
	}
	if (const int32 Reach = ActiveGrabKind())
	{
		BuildGrabSpheres(Reach, AttackVolumes);
	}
	else if (Flags & SD2Flags::Attacking)
	{
		BuildAttackSpheres(AttackVolumes);
	}
}

void FSD2Fighter::LateStep()
{
	// FUN_80041958, after everybody's handler and the push
	const USD2StateMotions& Mo = SD2::Motions();
	if (Flags & SD2Flags::Solid)
	{
		if (TickSpecial())
		{
			SpecialMotion = Runner.Id;                           // W+0x1F4 (the CPU's finisher override waits on it)
			--SpecialStock;
			++Deeds.SpecialsUsed;
			Notify(TEXT("Finisher"), Runner.Id);
		}
		else if (Mo.Carry.Walks.Has(Runner.Id))
		{
			TryIQuitMic();
		}
	}
	NoteState(false);
	if (MatchRole == SD2Role::Beaten)
	{
		SpecialMeter = SpecialStock = SpecialMaxStock = 0;
	}
	TickDamage();
	BuildVolumes();
	if (Flags & SD2Flags::Solid)
	{
		UpdateLocation();
		if (BoneT[0].Y > SD2::MatY || BoneT[30].Y > -SD2::Fight().Flight.OverTheTopFoot)
		{
			CheckThrownOut();
		}
		Drawn.Floor = FVector(Centre.X, GroundOf(Location), Centre.Z);
	}
}

void FSD2Fighter::EndAttack()
{
	// FUN_80041100: no attack volume for the rest of this frame; flag 0x10 itself stays until the next motion
	AttackVolumes.Reset();
	Touched.Clear();
}

// ------------------------------------------------------------------------------------------ collision

void FSD2Fighter::ResolveCollisions(const TArray<FSD2Fighter*>& Men, const TArray<FSD2Prop*>& Things)
{
	// the bodies in the order the game has them: what stands in the arena, the things in the order they were made, the men
	const FSD2Arena* Area = nullptr;
	for (const FSD2Fighter* F : Men)
	{
		Area = Area ? Area : F->Arena;
	}
	const TArray<FSD2Obstacle>& Obstacles = (Area ? *Area : FSD2Arena::Default()).Obstacles;
	TArray<FSD2Body> Fixed;
	Fixed.SetNum(Obstacles.Num());
	TArray<FSD2Body*> Bodies;
	for (int32 i = 0; i < Obstacles.Num(); ++i)
	{
		FSD2Body& B = Fixed[i];
		B.Flags = SD2Flags::Solid | SD2Flags::Immovable;
		B.Centre = B.Spheres[0] = Obstacles[i].Center;
		B.BodyRadius = B.SphereR[0] = Obstacles[i].Radius;
		B.NumSpheres = 1;
		Bodies.Add(&B);
	}
	for (FSD2Prop* P : Things)
	{
		if (P)
		{
			P->Arena = P->Arena ? P->Arena : Area;
			Bodies.Add(P);
		}
	}
	for (FSD2Fighter* F : Men)
	{
		Bodies.Add(F);
	}
	Bodies.StableSort([](const FSD2Body& A, const FSD2Body& B) { return A.Entered < B.Entered; });
	FSD2Body::Resolve(Bodies);
}

// ------------------------------------------------------------------------------------------ contacts

int32 FSD2Fighter::ActiveGrabKind() const
{
	// FUN_80040B74 builds the volumes after the motion step, from the frame just played (+0x21E == Runner.Frame)
	const USD2StateMotions& Mo = SD2::Motions();
	const FSD2FightTimes& Times = SD2::Fight().Times;
	const int32 F = Runner.Frame;
	if (Runner.Id == Mo.Feet.Reaches && During(Times.Reaches, F)) return 1;
	if (Runner.Id == Mo.Feet.ReachesDown && During(Times.ReachesDown, F)) return 2;
	if (Runner.Id == Mo.Run.Reaches && During(Times.ReachesOnTheRun, F)) return 3;
	return 0;
}

bool FSD2Fighter::IsApronMotion(int32 Id)
{
	const USD2StateMotions& Mo = SD2::Motions();
	return Mo.Apron.HasNoHold.Has(Id);   // FUN_8003F6B8
}

bool FSD2Fighter::WaitsOnTheApron() const
{
	return SD2::Motions().Apron.NotFilmed.Has(Runner.Id);
}

void FSD2Fighter::StartPlain(int32 Id)
{
	// FUN_8003FD78: a motion of his own (the start itself still knows who he was in a move with)
	PlayMotion(Id);
	Partner = this;
	UpdateState();
}

void FSD2Fighter::React(int32 Id, int32 Var, int32 Sel, int32 StartFrame)
{
	// FUN_8003FDB0
	PlayMotion(Id, Var, Sel, StartFrame);
}

void FSD2Fighter::SetPushVelocity(const FVector* From)
{
	// W+0x1E4 = Ry(toward the point + 0x800) (0, 0, -50): away from it; without a point the way it looks
	const FVector C = BodyCentre();
	const int32 Toward = From ? FSD2Locomotion::AngleToward(FMath::RoundToInt(C.X), FMath::RoundToInt(C.Z), FMath::RoundToInt(From->X),
		FMath::RoundToInt(From->Z)) : 0;
	TumbleVel = FIntVector::ZeroValue;
	RotateXZ((Toward + 0x800) & 0xFFF, 0, -SD2::Fight().Flight.KnockedAway, TumbleVel.X, TumbleVel.Z);
}

void FSD2Fighter::SetKnockBack(const FVector* From)
{
	// FUN_80045C34 + FUN_80045B3C, before 0x294: carried away, falling. Too far out a man in the ring or on the cell roof
	// goes down to the floor all the same
	CommitRoot();
	SetPushVelocity(From);
	TumbleVY = 0;
	CageStepZ = SD2::Fight().Flight.OffTheCageOut;
	const FVector C = BodyCentre();
	if ((Location == SD2Location::Ring || Location == SD2Location::CellRoof) && FMath::Max(FMath::Abs(C.X), FMath::Abs(C.Z)) > SD2::Places().FallsOut)
	{
		Location = SD2Location::Ringside;
	}
	SetGround(GroundOf(Location));
}

void FSD2Fighter::FallBack()
{
	const USD2StateMotions& Mo = SD2::Motions();
	SetKnockBack(nullptr);
	StartPlain(Mo.Air.FliesBack);
}

void FSD2Fighter::SetGround(int32 Y)
{
	// the anchor at this height and the pelvis where it was: what is left of its height key is dropped
	AnchorY = Y;
	Runner.Pose.SetRootY(Whole(BoneT[0]).Y - Y);
}

void FSD2Fighter::RebaseTo(int32 Y)
{
	// FUN_8003BBBC: the anchor under the pelvis at this height
	CommitRoot();
	SetGround(Y);
}

void FSD2Fighter::Sparks(const FVector& At, int32 Count)
{
	// FUN_8002CDA4: every spark takes four numbers of the match's table, for its way and its colour
	const int32 N = FMath::Clamp(Count, 0, FSD2CombatData::Get().Tuning.Sparks.Most);
	for (int32 i = 0; i < 4 * N; ++i)
	{
		Rand();
	}
	if (SharedRng)
	{
		SharedRng->SparkDraws += 4 * N;
	}
	if (OnSparks)
	{
		OnSparks(At, N);
	}
}

int32 FSD2Fighter::SparksOf(const FSD2MoveAttr& A)
{
	const FSD2SparkRule& Rule = FSD2CombatData::Get().Tuning.Sparks;
	return Rule.Fewest + Rule.PerStrength * A.Spark();
}

void FSD2Fighter::HitSparks(const FSD2Fighter& V, const FVector& At)
{
	// the worse off he is, the more (FUN_800506D0, @0x8008C0AC); my move's record keeps the new strength
	const FSD2SparkRule& Rule = FSD2CombatData::Get().Tuning.Sparks;
	int32 Sum = 0, Max = 0, Condition = 0;
	for (int32 k = 0; k < 4; ++k)
	{
		Sum += V.Hp[k];
		Max += V.HpMax[k];
	}
	const int32 Percent = FMath::Max(0, Sum) * 100 / FMath::Max(1, Max);
	while (Rule.WorseBelow.IsValidIndex(Condition) && Percent < Rule.WorseBelow[Condition])
	{
		++Condition;
	}
	Attr.SetSpark(FMath::Max(0, Attr.Spark() + (Rule.StrengthByCondition.IsValidIndex(Condition) ? Rule.StrengthByCondition[Condition] : 0)));
	Sparks(At, SparksOf(Attr));
}

void FSD2Fighter::BreakPin(FSD2Fighter& Pinner, const FVector& At)
{
	// nobody is hurt: the man under him is free
	Sparks(At, SparksOf(Attr));
	PlaySound(Attr.HitSound);
	(Pinner.Partner ? *Pinner.Partner : Pinner).Stun = 0;
	NoteFoul(Pinner);
	Notify(TEXT("PinBroken"), Pinner.Index);
}

void FSD2Fighter::NoteFoul(const FSD2Fighter& V, bool bWithAThing)
{
	if (!MatchRules().bDisqualification || Foul != ESD2Foul::None || ControlType == ESD2MatchRole::Referee || (DefendsWith >= 0 && !bWithAThing))
	{
		return;
	}
	if (V.ControlType == ESD2MatchRole::Referee)
	{
		Foul = Opponent == &V ? ESD2Foul::AttackOnTheReferee : ESD2Foul::None;             // (not who only happens to stand there)
	}
	else if (V.ControlType == ESD2MatchRole::Wrestler && V.TeamId() != TeamId())
	{
		Foul = ControlType == ESD2MatchRole::Manager ? ESD2Foul::Interference : bWithAThing ? ESD2Foul::WithAThing : ESD2Foul::None;
	}
	FoulAgainst = Foul != ESD2Foul::None ? V.Index : -1;
}

void FSD2Fighter::CountReversal(int32 Id)
{
	++ReversalsLanded;
	LastReversal = DefendsWith = Id;
	Notify(TEXT("Reversal"), Id);
}

void FSD2Fighter::OnTouch(FSD2Fighter& V, const FVector& Contact, uint8 Parts)
{
	// FUN_8004CA5C: my attack volume touched him. The attack is not switched off by it: everybody it reaches is hit once per window
	const USD2StateMotions& Mo = SD2::Motions();
	if (Decided || !(Flags & V.Flags & SD2Flags::Solid) || ((Flags | V.Flags) & SD2Flags::Grappled))
	{
		return;
	}
	if (Runner.Id == Mo.Run.Runs)
	{
		OnRunInto(V);
		return;
	}
	const uint32 Hold = V.Flags & SD2Flags::HoldEnded;
	if (Hold == SD2Flags::PinHold)
	{
		BreakPin(V, Contact);
		return;
	}
	if (Hold)
	{
		return;                                                  // holding a submission: nothing breaks it
	}
	bool bRev = V.IsReversing() && V.Location == Location && !(Flags & SD2Flags::Unreversible);
	const int32 M = Runner.Id;
	if (M == Mo.Feet.Reaches || M == Mo.Run.Reaches || M == Mo.Feet.ReachesDown)
	{
		// a reach goes to the grabs, only with this motion's own record (+0x44: loaded at a variant-0 start)
		if (Attr.Id == M)
		{
			if (M == Mo.Feet.Reaches)
			{
				OnGrabContact(V, bRev, Parts);
			}
			else if (V.Location == Location)
			{
				if (M == Mo.Run.Reaches) OnRunningGrabContact(V, bRev); else OnGroundGrabContact(V, bRev);
			}
		}
		return;
	}

	const FVector Me = BodyCentre();
	const int32 Rel = RelativeAngle(V.Loco.Facing, V.BodyCentre(), Me);
	const bool bBehind = (uint32)(Rel - 0x400) < 0x801;
	const int32 VM = V.Runner.Id;
	if (((VM == Mo.Feet.Guards && V.Runner.Var == 0) || Mo.Feet.GuardStruck.Contains(VM)) && !bBehind)
	{
		V.StartPlain(Mo.Feet.GuardStruck[Rand() % Mo.Feet.GuardStruck.Num()]);
		HitSparks(V, Contact);
		ShakePad(ESD2PadShake::Hits);
		V.ShakePad(ESD2PadShake::IsHit);
		Notify(TEXT("Blocked"), V.Index);
		return;
	}

	LastContact = Contact;
	LastHitAngle = Rel;
	LastHitParts = Parts;
	int32 Reaction = V.PickReaction(Contact, Me, Parts, Attr.IsHeavy(), this);
	if (Reaction < 0)
	{
		return;
	}
	if (Reaction == Mo.Casket.Closed)
	{
		bRev = false;
	}
	if (bRev)
	{
		StrikeReversal(V, Reaction, bBehind);
		return;
	}
	if (TryStrikePairing(V, Reaction, bBehind))
	{
		++HitsLanded;
		return;
	}
	// an edge stagger on the cell roof is, one time in two, a fall off it
	if ((Reaction == Mo.Cell.AtTheEdgeFacingIn || Reaction == Mo.Cell.AtTheEdgeFacingOut) && (Rand() & 1))
	{
		V.Location = SD2Location::Ringside;
		V.SetKnockBack(&Me);
		Reaction = Mo.Air.FliesBack;
		Notify(TEXT("CellRoofFall"), V.Index);
	}
	const int32 Kind = V.StunKind();
	V.CommitRoot();
	GainSpecial(DealDamage(V, Parts, Kind));
	V.EndRefereeCountOnHit();
	ShakePad(ESD2PadShake::Hits);
	V.ShakePad(ESD2PadShake::IsHit);
	HitSparks(V, Contact);
	PlaySound(Attr.HitSound);
	if (V.KnockOutRoll())
	{
		V.Decide(SD2Defeat::KnockedOut, Index);
	}
	// C6 (TABLE): a dive that puts the man lying on a table through it decides him, on any table
	if (MatchRules().bTables && Reaction == Mo.Table.DivedThrough)
	{
		V.Decide(SD2Defeat::KnockedOut, Index);
		Notify(TEXT("TableWin"), V.Index);
	}
	if (V.Decided)
	{
		// he has lost: the reaction table's second motion, he goes down instead of staggering
		V.EndAttack();
		const FSD2Reaction* Known = FSD2CombatData::Get().FindReaction(Reaction);
		if (Known && Known->MotionWhenBeaten > 0)
		{
			Reaction = Known->MotionWhenBeaten;
		}
	}
	int32 Var = 0;
	if (Reaction == Mo.Hits.ToTheLeft || Reaction == Mo.Hits.ToTheRight)
	{
		const int32 Take = RandomVariant(Reaction);              // always drawn; a hard hit shows the second
		Var = Attr.IsHeavy() ? 1 : FMath::Max(0, Take);
	}
	++HitsLanded;
	Notify(TEXT("HitLanded"), Reaction);
	V.React(Reaction, Var, 0);
}

void FSD2Fighter::OnRunInto(FSD2Fighter& V)
{
	// a runner's whole body is an attack, but it does no damage: head-on both bounce off, over a man lying face down he trips
	const USD2StateMotions& Mo = SD2::Motions();
	auto Ahead = [](const FSD2Fighter& X, const FSD2Fighter& Y)
	{
		const int32 A = RelativeAngle(X.Loco.Facing, X.BodyCentre(), Y.BodyCentre());      // FUN_8003CAF0(X, Y, 0x180)
		return A < 0x180 || A > 0xE80;
	};
	const bool bMine = Ahead(*this, V), bHis = Ahead(V, *this);
	const bool bTap = V.IsReversing() && V.Location == Location && !(Flags & SD2Flags::Unreversible) && V.Runner.Id == Mo.Feet.Guards && V.Runner.Var == 2;
	if (V.Runner.Id == Mo.Run.Runs && bMine && bHis)
	{
		EndAttack();
		V.EndAttack();
		StartPlain(Mo.Run.Collide);
		V.React(Mo.Run.Collide, 0, 1);
	}
	else if (V.Runner.Id == Mo.Down.OnHisKnees && bMine)
	{
		EndAttack();
		StartPlain(Mo.Run.TripsOverHim);
		V.React(Mo.Run.TripsOverHim, 0, 1);
	}
	else if (bTap && bMine && bHis)
	{
		StartPaired(&V, Mo.Counters.Charge);                                  // he counters the run
		NoteReversal(V, Mo.Counters.Charge);
		CommitRoot();
		V.CommitRoot();
	}
}

int32 FSD2Fighter::DealDamage(FSD2Fighter& V, uint8 Mask, int32 Kind, const FSD2MoveAttr* Use)
{
	const FSD2MoveAttr& A0 = Use ? *Use : Attr;
	NoteFoul(V);
	// FUN_80050BA0: body-part damage scaled by the stats of the move's category, then the stun
	static const uint8 PartMask[4] = { 0x01, 0x02, 0x0C, 0x30 };   // head, body, arms, legs (@0x8008C0C8)

	++V.Deeds.HitsTaken;
	++V.HitFlag;                                                    // damage +0x2C (W+0x94), +0x28 (W+0x90) = attacker
	V.LastAttacker = Index;
	const int32 C = A0.Category();
	const int32 M = Use ? 100 : FSD2CombatData::Get().DamagePercent(Offence[C], V.Defence[C]);       // @0x80088D64
	V.LastHitAttr = A0;
	int32 Dealt = 0;
	for (int32 k = 0; k < 4; ++k)
	{
		if (Mask & PartMask[k])
		{
			const int32 Part = A0.PartDamage(k);
			int32 Dmg = Part * M / 100;
			if (Dmg == 0 && Part != 0)
			{
				Dmg = 1;
			}
			Dealt += Dmg;
			V.Hp[k] = (int16)(V.Hp[k] - Dmg);
		}
		V.Hp[k] = (int16)FMath::Max<int32>(V.Hp[k], SD2::Fight().Health.Lowest);
	}

	// stun: none, a light or a hard one (always hard for the finisher), more per broken part, none for a downed / dazed
	// victim or a 0-spark grapple (holds); capped here only
	const FSD2StunRules& Rule = SD2::Fight().Stun;
	const int32 K = Kind == 2 ? 1 : Kind;
	const int32 R = Rand();
	int32 Add;
	if (R < Rule.NoStun && !A0.IsFullStun()) Add = 0;
	else if (R < Rule.NoStun + Rule.LightBlow && !A0.IsFullStun()) Add = K * Rule.Light;
	else Add = K * Rule.Hard;
	Add += V.BrokenParts() * Rule.PerBrokenPart;
	if (A0.Spark() == 0 && Kind == 2)
	{
		Add = 0;
	}
	V.Stun = FMath::Min(Rule.Most, V.Stun + Add * K);
	V.StunPower = A0.StunPower();
	return Dealt;
}

bool FSD2Fighter::DamageRoll(int32 P)
{
	// FUN_80050858 on this wrestler's damage: chance (p * stun power - weakest part hp) / 100
	P *= StunPower;
	int32 Weakest = FMath::Min(FMath::Min<int32>(Hp[0], Hp[1]), FMath::Min<int32>(Hp[2], Hp[3]));
	Weakest = FMath::Max(0, Weakest);
	if (!(Weakest < P))
	{
		return false;
	}
	return Rand() * 100 < (P - Weakest) * 256;
}

bool FSD2Fighter::KnockOutRoll()
{
	// FUN_80050A24: a quarter of the successes double the stun and stun power instead; the knock-out
	// itself needs a finisher (KO-capable)
	if (!FallsCount() || !DamageRoll(BrokenParts() + 1))
	{
		return false;
	}
	if (Rand() % FMath::Max(1, SD2::Fight().Odds.KnockOutPutOffOneIn) == 0)
	{
		StunPower <<= 1;
		Stun <<= 1;
		return false;
	}
	return LastHitAttr.IsKOCapable() && MatchRules().bKnockOuts;
}

bool FSD2Fighter::FallsCount() const
{
	// FUN_80050A24 / FUN_80050920 eligibility: the man he was last in a move with is of another team (+0x31C, FUN_8003EF18: not after a motion
	// of his own, so a strike knocks out only a man who has not moved since a grapple), still in the match (A6 0), CA: the title holder only
	// (0x800963B4[W+0x318]), and falls count where he is
	const ESD2FallRule Falls = MatchRules().Falls;
	return Partner && Partner->TeamId() != TeamId() && MatchRole == SD2Role::Legal && (!MatchRules().bTitleHolder || IsTitleHolder())
		&& (Falls == ESD2FallRule::Anywhere || (Falls == ESD2FallRule::InTheRing && Location == SD2Location::Ring));
}

bool FSD2Fighter::IsTitleHolder() const
{
	// CA (TIME LIMIT TITLE): 0x800963B4[slot] != 0 - the match loop's holder array (FSD2ContinuousMatch::Falls). As long as nobody has the
	// title everybody can be beaten for it (in SD2 nobody: without the champion in it nobody could win the match)
	if (!Referee || !Referee->Continuous || Index < 0 || Index >= UE_ARRAY_COUNT(Referee->Continuous->Falls))
	{
		return false;
	}
	bool bVacant = !SD2::HasOriginalFaults();
	for (const int32 Falls : Referee->Continuous->Falls)
	{
		bVacant &= Falls == 0;
	}
	return bVacant || Referee->Continuous->Falls[Index] != 0;
}

void FSD2Fighter::GrappleDamage(FSD2Fighter& V)
{
	// event 0x56, FUN_80049198
	const USD2StateMotions& Mo = SD2::Motions();
	V.EndRefereeCountOnHit();
	if (V.Flags & SD2Flags::SpecialBurned)
	{
		V.Stun = 0;                                              // he spent a special on it: nothing
		V.StunPower = 0;
		V.Flags &= ~SD2Flags::StunFrozen;
		return;
	}
	const int32 Dealt = DealDamage(V, 0xFF, 2);
	if (&V != this)
	{
		GainSpecial(Dealt);
	}
	ShakePad(ESD2PadShake::Hits);
	V.ShakePad(ESD2PadShake::IsHit);                             // (himself, when he falls on nothing: the stronger one stays)
	V.Flags &= ~SD2Flags::StunFrozen;
	if (Attr.IsSubmission() && V.ReachesRopes())                 // (as he lies now, not as at the head of his handler)
	{
		// rope break: the hold keeps playing but does nothing more
		V.Stun = 0;
		V.StunPower = 0;
		PlaySound(USD2SoundBank::Get().RopeBreak);
		Notify(TEXT("RopeBreak"));
		return;
	}
	if (V.KnockOutRoll())
	{
		V.StunPower *= 2;
		V.Stun *= 2;
		V.Decide(SD2Defeat::KnockedOut, Index);
	}
	// FUN_80050920: rolled by every grapple while no count runs; only a hold makes him tap (in SD2 a man whose own last move could knock out
	// went down as a knock-out)
	if (V.FallsCount() && MatchRules().bSubmissions && !(Referee && Referee->State != SD2RefereeState::Watches) && V.DamageRoll(V.BrokenParts() + 1)
		&& Attr.IsSubmission())
	{
		V.Decide(SD2::HasOriginalFaults() && V.Attr.IsKOCapable() ? SD2Defeat::KnockedOut : SD2Defeat::GaveUp, Index);
	}
	// C6 (TABLE): the victim of a table spot that breaks a wooden table is decided at once, falls or not
	if (MatchRules().bTables && Mo.Table.Through.Has(V.Runner.Id) && V.Runner.Var < FSD2Prop::TakeInWhichItHolds
		&& V.SlotProp && V.SlotProp->Rules.bWoodenTable)
	{
		V.Decide(SD2Defeat::KnockedOut, Index);
		Notify(TEXT("TableWin"), V.Index);
	}
	bPinArmed = false;
	if (V.DamageRoll(2 * V.BrokenParts() + 2))
	{
		V.Stun += SD2::Fight().Stun.BigHold;                                         // big hit: also arms a pin
		bPinArmed = true;
	}
}

void FSD2Fighter::CrashInto(int32 Motion)
{
	// (SD2 took whatever record he had last, that of a move of his own as a rule)
	if (FSD2MoveAttr Found; !SD2::HasOriginalFaults() && FindMoveAttr(Motion, Found))
	{
		Attr = Found;
	}
	GrappleDamage(*this);
}

bool FSD2Fighter::TryStrikePairing(FSD2Fighter& V, int32 Reaction, bool bBehind)
{
	// FUN_8004CA5C: some strikes become paired moves when they touch the right target
	const USD2StateMotions& Mo = SD2::Motions();
	if (V.Location != Location)
	{
		return false;
	}
	const FSD2MotionLibrary& Lib = FSD2MotionLibrary::Get();
	const FSD2Reaction* Known = FSD2CombatData::Get().FindReaction(Reaction);
	const bool bAir = V.IsAirborne(), bLying = V.IsGroundTarget();
	const int32 Id = Runner.Id;
	if (Id == Mo.Run.Charges && Known && Known->bCanBeTackled && !bAir && !bLying)
	{
		// the Square charge: a takedown
		int32 Down = Mo.Counters.TakedownFromBehind;
		if (Mo.Corner.BackToIt.Has(V.Runner.Id)) Down = Mo.Counters.TakedownInTheCorner;
		else if (!bBehind) Down = V.IsRunning() ? Mo.Counters.TakedownOfARunner : Mo.Moves.Strikes.Has(V.Runner.Id) ? DrawOne(Mo.Counters.TakedownOfAStriker)
			: Mo.Counters.Takedown;
		StartPaired(&V, Down);
		return true;
	}
	if (Attr.Id != Id)
	{
		return false;                                            // not this motion's own record
	}
	const FVector Me = BodyCentre(), Him = V.BodyCentre();
	const bool bFrontV = !((uint32)(RelativeAngle(V.Loco.Facing, Him, Me) - 0x300) < 0xA01);
	const bool bFrontA = !((uint32)(RelativeAngle(Loco.Facing, Me, Him) - 0x300) < 0xA01);
	const bool bStanding = !bAir && !bLying && !(V.Flags & SD2Flags::Corner);
	auto Has = [&](int32 PV) { return Lib.Exists(Id, PV, 0) && Lib.Exists(Id, PV, 1); };
	auto Pair = [&](int32 PV)
	{
		// my anchor under my pelvis (a diver is no longer on the turnbuckle), the pair, then both on their ground
		CommitRoot();
		StartPaired(&V, Id, PV);
		GroundAnchor();
		V.GroundAnchor();
		Notify(TEXT("StrikePair"), (Id << 8) | PV);
		return true;
	};
	if (Has(10) && bFrontV && bFrontA && bStanding && Known && Known->Stagger == ESD2Stagger::Front)
	{
		return Pair(10);
	}
	if (Has(20) && bFrontA && V.Runner.Id == Mo.Corner.Sits)
	{
		Pair(20);
		Flags |= SD2Flags::NoBoundary | SD2Flags::Corner;
		V.Flags |= SD2Flags::NoBoundary | SD2Flags::Corner;
		return true;
	}
	if ((Has(30) || Has(40)) && V.IsFaceUp())
	{
		// on a man lying face up: by where my feet are round him
		const FIntVector A1 = Whole(BoneT[1]), V1 = Whole(V.BoneT[1]);
		if (SD2::Dist(A1.X, A1.Z, V1.X, V1.Z) <= SD2::Fight().Reach.StruckDown)
		{
			const FIntVector F24 = Whole(BoneT[24]), F30 = Whole(BoneT[30]);
			const FVector Feet((F24.X + F30.X) >> 1, (F24.Y + F30.Y) >> 1, (F24.Z + F30.Z) >> 1);
			const int32 Bearing = RelativeAngle(V.Loco.Facing, Him, Feet);
			if (Has(30) && Bearing <= 0x7FF)
			{
				return Pair(30);
			}
			if (Has(40) && Bearing >= 0x801)
			{
				return Pair(40);
			}
		}
	}
	if (Has(50) && bFrontV && bFrontA && bStanding && BoneT[0].Y < V.BoneT[0].Y)
	{
		return Pair(50);
	}
	return false;
}

void FSD2Fighter::StrikeReversal(FSD2Fighter& V, int32 Reaction, bool bBehind)
{
	// FUN_8004CA5C's counter branch: the strike is cancelled, the counter comes from the reaction's class; then a man running at him, then a
	// charge (both only in front)
	const USD2StateMotions& Mo = SD2::Motions();
	EndAttack();
	int32 Id = Mo.Counters.Hold;
	switch (ReactionRevClass(Reaction))
	{
	case 0:
		if (bBehind)
		{
			Id = Mo.Counters.FromBehind;
		}
		else
		{
			if (AttackMask & 0x30) Id = Mo.Counters.Kick;            // (attack parts 4 / 5: the feet)
			if (Mo.Moves.RunningStrikes.Has(Runner.Id)) Id = Mo.Counters.Strike;
		}
		break;
	case 1: Id = Mo.Down.Rolls; break;                           // down: he rolls out of the way
	case 2: Id = Mo.Casket.GetsOut; break;
	case 3: Id = Mo.Table.GetsOff; break;                        // on the announce table: rolls off it
	default: break;
	}
	if (V.IsRunning() && !bBehind) Id = Mo.Counters.Runner;
	if (Runner.Id == Mo.Run.Charges && !bBehind) Id = Mo.Counters.Charge;

	if (Id == Mo.Down.Rolls)
	{
		V.StartRoll();
		V.CountReversal(Id);
	}
	else
	{
		V.StartPlain(Id);
		if (!Mo.Moves.CountersForTwo.Has(Id))
		{
			V.CountReversal(Id);
		}
		else if (Id == Mo.Counters.Hold && Location == SD2Location::CellRoof && RoofEdgeThrow(V))
		{
			// on the cell roof, he at the edge with his back to it: he throws the attacker off the roof
			StartPaired(&V, Mo.Cell.ThrownOffTheRoof);
			NoteReversal(V, Mo.Cell.ThrownOffTheRoof);
			Notify(TEXT("CellRoofThrown"), Mo.Cell.ThrownOffTheRoof);
		}
		else
		{
			StartReversal(V, Id);
			CommitRoot();
			V.CommitRoot();
		}
	}
	V.Stun = 0;
}

int32 FSD2Fighter::RandomVariant(int32 Id)
{
	const int32 N = FSD2MotionLibrary::Get().NumVariants(Id, 0);
	return N > 0 ? Rand() % N : -1;
}

int32 FSD2Fighter::PickReaction(const FVector& Contact, const FVector& From, uint8 Parts, bool bHeavy, FSD2Fighter* By)
{
	// FUN_8004BF50 on the man who is hit, in its branch order; it changes him (his rope side, his place, the way he is carried off).
	// From = the attacker's body centre, or the middle of the item's attack box. By = the attacker, null for an item
	const USD2StateMotions& Mo = SD2::Motions();
	FSD2Fighter& Dice = By ? *By : *this;
	const FSD2CombatData::FTuning& Tables = FSD2CombatData::Get().Tuning;
	const FSD2FightOdds& Odds = SD2::Fight().Odds;
	const FSD2MatchRules& Ru = MatchRules();
	const bool bExits = !Ru.bNoExits || Ru.bOverTheTop;          // the reactions that leave the ring
	const int32 M = Runner.Id;
	const FVector C = BodyCentre();
	const int32 CX = FMath::RoundToInt(C.X), CZ = FMath::RoundToInt(C.Z);
	auto FallToFloor = [&]
	{
		Location = IsBackstage() ? Location : 1;
		SetKnockBack(&From);
		return Mo.Air.FliesBack;
	};
	const bool bRunning = IsRunning();
	if (bRunning)
	{
		EndAttack();
	}
	const uint32 Hold = Flags & SD2Flags::HoldEnded;
	if (Hold == SD2Flags::PinHold || Hold == SD2Flags::HoldEnded)
	{
		return -1;
	}
	// dazed with the back to the buckle: a quarter goes over the top
	if (Mo.Corner.BackToIt.Has(M) || (M == Mo.Corner.BigHit && !IsAirborne()))
	{
		if (bExits && Dice.Rand() < Odds.CornerOverTheTop)
		{
			RopeSide = FSD2RingSim::NearestSide(CX, CZ);
			return Mo.Ropes.KnockedOver;
		}
		if (Dice.Rand() < Odds.CornerSmallHit) return Mo.Corner.SmallHit;
		return Dice.Rand() < Odds.CornerSlumps ? Mo.Corner.SlumpsDown : Mo.Corner.BigHit;
	}
	if (Mo.Corner.FaceToIt.Has(M))
	{
		if (bExits && Dice.Rand() < Odds.CornerOverTheTop) return Mo.Ropes.FallsThrough;   // (his rope side stays)
		return Dice.DrawOne(Mo.Corner.HitsFromBehind);
	}
	// climbers
	if (M == Mo.Corner.ClimbsBackwards) return Mo.Corner.HitsItBackFirst;
	if (M == Mo.Corner.ClimbsUp) return Runner.Var == 0 ? Mo.Corner.HitsItBackFirst : FallToFloor();
	// a partner on the apron
	if (Mo.Apron.HitThere.Has(M))
	{
		return Ru.bNoExits ? Mo.Apron.Hits.Last() : Dice.DrawOne(Mo.Apron.Hits);
	}
	// hanging on the ropes
	if (Mo.Ropes.Hanging.Has(M))
	{
		const bool bNoWayOut = Ru.bCell ? !(Cell && Cell->DoorOpen(*this, RopeSide)) : Ru.bNoExits && !Ru.bOverTheTop;
		const int32 Stays = Dice.Rand();
		if (!bNoWayOut && Stays >= (Ru.bOverTheTop ? Odds.RopesHoldOverTheTop : Odds.RopesHold)) return Mo.Ropes.KnockedOver;
		return (Dice.Rand() < Odds.RopesHitThere || bNoWayOut) ? Mo.Ropes.HitThere : Mo.Ropes.FallsOver;
	}
	if (M == Mo.Corner.Sits) return Dice.DrawOne(Mo.Corner.HitsWhileSitting);
	if (M == Mo.Corner.OnTopFacingIn || M == Mo.Corner.Taunts) return Ru.bOverTheTop ? FallToFloor() : Dice.DrawOne(Mo.Corner.KnockedOff);
	if (M == Mo.Corner.OnTopFacingOut) return Mo.Corner.KnockedOffBackwards;
	if (Mo.Cage.Climbing.Has(M)) return Mo.Cage.ShakenOff;
	if (Mo.Down.RisesFromHisBack.Has(M) || Mo.Down.RisesFromHisFront.Has(M))
	{
		SetPushVelocity(&From);                                  // getting up: carried on
		return Mo.Down.RisesFromHisFront.Has(M) ? Mo.Down.HitRisingFromHisFront : Mo.Down.HitRisingFromHisBack;
	}
	if (Mo.Casket.CanBeClosed.Has(M))
	{
		return Dice.Rand() >= SD2::Pick(SD2::Fight().Casket.Closes, FSD2Casket::HealthLevel5(*this)) ? Mo.Casket.Hit : Mo.Casket.Closed;
	}
	if (M == Mo.Table.Lies)
	{
		// on a table: it holds, unless a dive of another team puts him through it
		return !By || !(By->Flags & SD2Flags::Unreversible) || By->TeamId() == TeamId() ? Mo.Table.Hit : Mo.Table.DivedThrough;
	}
	if (M == Mo.Ladder.Lies) return Dice.DrawOne(Mo.Ladder.HitsUnderIt);
	if (OnApron())
	{
		if (bExits) return FallToFloor();
		SetKnockBack(&From);
		return Mo.Air.FliesBack;
	}
	if (IsFaceUp()) return Mo.Down.HitOnHisBack;
	if (IsFaceDown()) return Mo.Down.HitOnHisFront;
	if (M == Mo.Down.OnHisKnees || M == Mo.Down.HitOnHisKnees) return Mo.Down.HitOnHisKnees;
	if (IsAirborne() || M == Mo.Air.FliesBack || Runner.Var == SD2Variant::TakeOff || Runner.Var == SD2Variant::Flies)
	{
		SetKnockBack(&From);
		return Mo.Air.FliesBack;
	}
	if (Location == SD2Location::Ring && Ring && DistToCorner() < SD2::Fight().Reach.Corner && !CornerOccupant(CornerIdx))
	{
		// near a free corner: into the buckle, back first or face first
		const int32 Rel = (CornerIdx * 0x400 - Loco.Facing + 0x2200) & 0xFFF;
		return (uint32)(Rel - 0x400) < 0x801 ? Mo.Corner.HitsItBackFirst : Mo.Corner.HitsItFaceFirst;
	}
	if ((Location == SD2Location::Ring && Ring) || Location == SD2Location::CellRoof)
	{
		// near the ropes of his side, hit from across the ring: into them; on the cell roof he teeters at the edge
		int32 VX, VZ, FX, FZ;
		FSD2RingSim::ToSideFrame(RopeSide, CX, CZ, VX, VZ);
		FSD2RingSim::ToSideFrame(RopeSide, FMath::RoundToInt(From.X), FMath::RoundToInt(From.Z), FX, FZ);
		const int32 B = (0x1C00 - FSD2Locomotion::RAtan2(FZ - VZ, FX - VX)) & 0xFFF;
		if (VZ < -SD2::Places().AtTheRopes && (uint32)(B - 0x681) < 0x2FF)
		{
			if (Location == SD2Location::CellRoof)
			{
				return (uint32)(((Loco.Facing - RopeSide * 0x400) & 0xFFF) - 0x401) > 0x802 ? Mo.Cell.AtTheEdgeFacingOut : Mo.Cell.AtTheEdgeFacingIn;
			}
			if (!bExits) return Mo.Ropes.Caught;
			return Dice.Rand() < Odds.CaughtInTheRopes ? Mo.Ropes.Caught : Mo.Ropes.KnockedOver;
		}
	}
	const int32 Rel = RelativeAngle(Loco.Facing, C, From);
	if (!bRunning && (Parts & 0x10)) return Mo.Hits.LeftLeg;
	if (!bRunning && (Parts & 0x20)) return Mo.Hits.RightLeg;
	if ((uint32)(Rel - 0x200) < 0xC01)
	{
		// from the side or behind
		if (Rel < 0x5DC) return Mo.Hits.ToTheRight;
		if (Rel > 0xA24) return Mo.Hits.ToTheLeft;
		return bHeavy ? Mo.Hits.FromBehind : PickOne(Dice, Tables.SideHits, Tables.SideHits.Num());
	}
	if (bRunning)
	{
		if (Parts & 0x32) return Mo.Hits.RunnerTripped;
		return Dice.DrawOne(Mo.Hits.RunnerDown);
	}
	if (Mo.Hits.Staggers.Has(M)) return Mo.Hits.FallsStaggering;
	if (Mo.Hits.KnockedDown.Has(M) || bHeavy)
	{
		return PickOne(Dice, Tables.Knockdowns, Tables.Knockdowns.Num() - (bHeavy ? 1 : 0));   // a hard hit never takes the last
	}
	if (Parts & 2) return Dice.DrawOne(Mo.Hits.Body);
	const int32 Front = PickOne(Dice, Tables.FrontHits, Tables.FrontHits.Num());
	const int32 Hit = Dice.Rand() % FMath::Max(1, Odds.StaggersOneIn) == 0 ? Mo.Hits.FallsStaggering : Front;
	// (+0x2F) the first two strikes of a combo always give the same, so the chain connects; the draws are made all the same
	return By && (By->ComboStep == 1 || By->ComboStep == 2) ? Mo.Hits.InACombo : Hit;
}

void FSD2Fighter::StartPaired(FSD2Fighter* V, int32 Id, int32 ForceVar, bool bDraw)
{
	// FUN_8003FF1C: attacker track 0, victim track 1 of one motion, linked (no push between them, pushes shared), neither can be hit.
	// Variant 0 always draws for the other take
	const FSD2MotionLibrary& Lib = FSD2MotionLibrary::Get();
	int32 Var = FMath::Max(0, ForceVar);
	if (Var == 0 && bDraw && (Rand() & 1) && Lib.Exists(Id, SD2Variant::OtherTake, 0))
	{
		Var = SD2Variant::OtherTake;
	}
	Partner = V;
	V->Partner = this;
	PlayMotion(Id, Var, 0);
	V->PlayMotion(Id, Var, 1);
	Link(*V);
	Flags |= SD2Flags::Grappled;
	V->Flags |= SD2Flags::Grappled;
	EndAttack();
	V->EndAttack();
	State = V->State = ESD2FighterState::Paired;
	if (Pass)
	{
		Pass->PairStarted(*this, *V);
	}
	++GrapplesLanded;
}

void FSD2Fighter::Whip(FSD2Fighter& V, int32 Id)
{
	// FUN_80045E0C: he is sent running, stunned by how hurt he is
	const USD2StateMotions& Mo = SD2::Motions();
	StartPaired(&V, Id);
	V.bWhipped = true;
	V.PressLatch = 0;
	V.Loco.RunLock = SD2::Fight().Times.CannotStop;
	V.Stun = FSD2CombatData::Get().WhipStun(V.HealthLevel()) + (Id == Mo.Holds.WhipFromBehind ? SD2::Fight().Stun.WhipFromBehind : SD2::Fight().Stun.Whip);
	if (Id == Mo.Holds.Whip)
	{
		PressLatch = 0;
	}
}

void FSD2Fighter::KnockOff(FSD2Fighter& V)
{
	// FUN_80045CF0: a man in the air, on the apron or on the cage is shoved away from my anchor
	const USD2StateMotions& Mo = SD2::Motions();
	const FVector From(Loco.X, AnchorY, Loco.Z);
	V.SetKnockBack(&From);
	V.StartPlain(Mo.Air.FliesBack);
	GainSpecial(DealDamage(V, 0xFF, 1, &FSD2CombatData::Get().Tuning.ShovedOff));
	V.EndRefereeCountOnHit();
	ShakePad(ESD2PadShake::Hits);
	V.ShakePad(ESD2PadShake::IsHit);
	Sparks(BoneT[11], FSD2CombatData::Get().Tuning.Sparks.Most);
	PlaySound(USD2SoundBank::Get().ShovedOff);
}

bool FSD2Fighter::StartReversal(FSD2Fighter& V, int32 Id)
{
	// one of the counter's variants at random (variant 0 can still turn into the take 200); the countered man plays track 0
	StartPaired(&V, Id, FMath::Max(0, RandomVariant(Id)));
	NoteReversal(V, Id);
	return true;
}

void FSD2Fighter::NoteReversal(FSD2Fighter& V, int32 Id)
{
	--GrapplesLanded;                                            // a counter is not a move this side landed
	++V.ReversalsLanded;
	V.LastReversal = V.DefendsWith = Id;
	V.Notify(TEXT("Reversal"), Id);
}

void FSD2Fighter::OnGrabContact(FSD2Fighter& V, bool bRev, uint8 Parts)
{
	// FUN_80045EC8 (my reach 0xDC touched him), in the game's order
	const USD2StateMotions& Mo = SD2::Motions();
	const FSD2MatchRules& Ru = MatchRules();
	const int32 M = V.Runner.Id;
	const int32 Dir = FMath::Clamp(GrabDir, 0, 4);
	const FSD2HoldRule& Way = FSD2CombatData::Get().Hold(Dir);
	const bool bRun = V.IsRunning();
	const int32 Rel = RelativeAngle(V.Loco.Facing, V.BodyCentre(), BodyCentre());
	const bool bBehind = (uint32)(Rel - 0x401) < 0x800;
	if (V.IsGroundTarget() || (V.Flags & SD2Flags::NotToBeGrabbed) || M == Mo.Corner.Sits || (Parts & 0xC))
	{
		return;                                                  // lying, slumped, or only his arm was touched
	}
	if (Location == SD2Location::Ringside)
	{
		if (Mo.Corner.FaceToIt.Has(M))
		{
			return;
		}
		if (Runner.Var == 1 && V.Location == SD2Location::Ring && !V.OnApron())
		{
			// reaching in from the floor: pulled to the ropes, or out to the floor with the stick
			const bool bOut = Dir != 0 && MatchRole != SD2Role::Beaten;
			V.RopeSide = RopeSide;
			StartPaired(&V, bBehind ? (bOut ? Mo.Holds.PullsOutFromBehind : Mo.Holds.PullsToTheRopesFromBehind) : (bOut ? Mo.Holds.PullsOut : Mo.Holds.PullsToTheRopes));
			V.RebaseTo(AnchorY);                                 // his '5C 08 / 09' puts him back on the mat at the rope
			return;
		}
	}
	const FVector MyAnchor(Loco.X, AnchorY, Loco.Z);
	if (Location == SD2Location::Ring && M == Mo.Corner.ClimbsUp)
	{
		// a climber: yanked back into the corner, or shoved off the ropes to the floor
		if (V.Runner.Var == 0)
		{
			V.StartPlain(Mo.Corner.HitsItBackFirst);
		}
		else if (V.Runner.Var == 1)
		{
			V.Location = SD2Location::Ringside;
			V.SetKnockBack(&MyAnchor);
			V.StartPlain(Mo.Air.FliesBack);
		}
		else
		{
			StartPaired(&V, Mo.Holds.Superplex);
		}
		return;
	}
	if (M == Mo.Apron.ReachesForTheTag)
	{
		V.StartPlain(Mo.Apron.Hits.Last());
		return;
	}
	if (IsApronMotion(M))
	{
		V.RebaseState();
		V.FallBack();                                            // off the apron, no damage, wherever I am
		return;
	}
	if (Location == SD2Location::Ring)
	{
		if (M == Mo.Corner.OnTopFacingIn || M == Mo.Corner.Taunts || M == Mo.Corner.OnTopFacingOut || (V.Flags & SD2Flags::OffTheTop))
		{
			StartPaired(&V, Mo.Holds.Superplex);                             // superplex off the top
			return;
		}
		if (Mo.Corner.BackToIt.Has(M))
		{
			// back to the buckle
			if (bRev)
			{
				StartReversal(V, Mo.Counters.Corner);
				V.Stun = 0;
			}
			else if (Dir != 0)
			{
				if (!DoubleTeam(V, Dir))
				{
					StartPaired(&V, Move(Way.InTheCorner));
				}
			}
			else
			{
				Whip(V, Mo.Holds.Whip);
			}
			return;
		}
		if (Mo.Corner.FaceToIt.Has(M))
		{
			if (bRev)
			{
				StartReversal(V, Mo.Counters.FromBehind);
				V.Stun = 0;
				return;
			}
			if (Dir == 0)
			{
				Whip(V, Mo.Holds.WhipFromBehind);                // its stun and its run, then the move all the same
			}
			StartPaired(&V, Move(Way.InTheCornerFromBehind));
			return;
		}
		if (Mo.Ropes.Hanging.Has(M))
		{
			// hanging on the ropes: I work the same rope
			RopeSide = V.RopeSide;
			if (bRev)
			{
				const int32 Over = Ru.bNoExits ? Mo.Counters.Grapple : Mo.Counters.OverTheRopes;
				StartPaired(&V, Over);
				NoteReversal(V, Over);
				V.Stun = 0;
			}
			else if (Dir != 0 && (SD2::HasOriginalFaults() || Move(ESD2MoveSlot::RopeGrapple) != Mo.Holds.Whip))
			{
				StartPaired(&V, Move(ESD2MoveSlot::RopeGrapple));    // (inside a cage it is the whip: a real one, SD2 only played its motion)
			}
			else
			{
				Whip(V, Mo.Holds.Whip);
			}
			return;
		}
	}
	if (V.Location != Location)
	{
		return;
	}
	if (M == Mo.Table.Lies)
	{
		// lying on a table: through it, one way without the stick (W+0x334, now), another with it, or a powerbomb if he knows that move
		SlotProp = V.SlotProp;
		StartPaired(&V, StickDir < 0 ? Mo.Table.Slammed : Moveset.Contains(Mo.Table.PowerbombMove) ? Mo.Table.Powerbombed : Mo.Table.Thrown);
		Flags |= SD2Flags::NoCollide;
		return;
	}
	if (!Mo.Cage.Climbing.Has(M))
	{
		const bool bApron = V.OnApron();
		if (!bApron && !V.IsAirborne())
		{
			if (bBehind)
			{
				if (bRev)
				{
					StartReversal(V, Mo.Counters.FromBehind);
					V.Stun = 0;
				}
				else if (Dir != 0)
				{
					StartPaired(&V, Move(Way.FromBehind));
				}
				else
				{
					Whip(V, Mo.Holds.Whip);
				}
				return;
			}
			const int32 Id = bRun ? Move(Way.OnARunner) : Dir == 0 ? Mo.Holds.Whip : Move(M == Mo.Feet.Dazed ? Way.OnADazedMan : Way.FromTheFront);
			if (Id != Mo.Holds.Whip)
			{
				const FSD2MotionLibrary& Lib = FSD2MotionLibrary::Get();
				if (!bRev)
				{
					StartPaired(&V, Id);
				}
				else if (Lib.Exists(Id, 90, 0) && Lib.Exists(Id, 90, 1))
				{
					StartPaired(&V, Id, 90);                     // the move's own reversal take (his stun kept)
					NoteReversal(V, Id);
				}
				else
				{
					StartReversal(V, bRun ? Mo.Counters.Runner : Mo.Counters.Grapple);
					V.Stun = 0;
				}
				return;
			}
			if (bRev)
			{
				// the whip reversed: I am the one sent into the ropes
				StartPaired(&V, Mo.Holds.WhipTurnedRound);
				NoteReversal(V, Mo.Holds.WhipTurnedRound);
				bWhipped = true;
				PressLatch = 0;
				Loco.RunLock = SD2::Fight().Times.CannotStop;
				Stun = FSD2CombatData::Get().WhipStun(HealthLevel()) + SD2::Fight().Stun.WhipTurnedRound;
				CornerRun = V.CornerRun;
				V.Stun = 0;
			}
			else
			{
				Whip(V, Mo.Holds.Whip);
			}
			return;
		}
		if (bApron && (!Ru.bNoExits || Ru.bOverTheTop))
		{
			V.Location = SD2Location::Ringside;
		}
	}
	KnockOff(V);
}

void FSD2Fighter::OnRunningGrabContact(FSD2Fighter& V, bool bRev)
{
	// FUN_80046F2C (the running grab 0x35, same place); his stun is kept in every case
	const USD2StateMotions& Mo = SD2::Motions();
	const int32 M = V.Runner.Id;
	if (V.IsGroundTarget() || (V.Flags & SD2Flags::NotToBeGrabbed) || M == Mo.Corner.Sits || V.IsAirborne() || IsApronMotion(M) || V.OnApron() || (Location == SD2Location::Ring && M == Mo.Corner.ClimbsUp))
	{
		return;
	}
	const int32 Rel = RelativeAngle(V.Loco.Facing, V.BodyCentre(), BodyCentre());
	if ((uint32)(Rel - 0x401) < 0x800)
	{
		if (bRev) StartReversal(V, Mo.Counters.FromBehind); else StartPaired(&V, Move(ESD2MoveSlot::RunningRearGrapple));
		return;
	}
	if (bRev) StartReversal(V, V.IsRunning() ? Mo.Counters.Runner : Mo.Counters.Strike); else StartPaired(&V, Move(FSD2CombatData::Get().Hold(GrabDir).OnTheRun));
}

void FSD2Fighter::OnGroundGrabContact(FSD2Fighter& V, bool bRev)
{
	// FUN_80046924 (the ground grab 0xDD, same place): the move by side (head or feet) and direction
	const USD2StateMotions& Mo = SD2::Motions();
	const int32 M = V.Runner.Id;
	if (!(V.IsGroundTarget() || M == Mo.Corner.Sits) || (V.Flags & SD2Flags::NotToBeGrabbed) || IsApronMotion(M) || V.OnApron())
	{
		return;
	}
	const int32 Saved = V.Stun;
	V.Stun = 0;
	const bool bFaceUp = V.IsFaceUp();
	GroundGrabFaceUp = bFaceUp || M == Mo.Corner.Sits;                     // +0x35C
	int32 Id = Mo.Counters.LyingAtTheLegs;
	const FSD2HoldRule& Way = FSD2CombatData::Get().Hold(GrabDir);
	if (M == Mo.Corner.Sits)
	{
		if (!bRev)
		{
			StartPaired(&V, Move(Way.SittingInTheCorner));
			return;
		}
	}
	else
	{
		auto Flat = [](const FVector& A, const FVector& B)
		{
			const FIntVector P = Whole(A), Q = Whole(B);
			return SD2::Dist(P.X, P.Z, Q.X, Q.Z);
		};
		const int32 ToHead = Flat(BoneT[0], V.BoneT[4]);
		const bool bHead = !(Flat(BoneT[0], V.BoneT[24]) < ToHead || Flat(BoneT[0], V.BoneT[30]) < ToHead);
		const int32 Dir = FMath::Clamp(GrabDir, 0, 4);
		if (Dir == 1)
		{
			bRev = false;                                        // a cover can't be countered, and he keeps his stun
			V.Stun = Saved;
		}
		if (!bRev)
		{
			if (Dir == 0)
			{
				Id = bFaceUp ? (bHead ? Mo.Holds.LiftsByTheHead : Mo.Holds.LiftsByTheLegs)
					: (bHead ? Mo.Holds.LiftsByTheHeadFaceDown : Mo.Holds.LiftsByTheLegsFaceDown);
				V.Stun = Saved;
			}
			else
			{
				Id = Move(bHead ? Way.AtTheHead : Way.AtTheLegs);
			}
			StartPaired(&V, Id);
			bPinArmed = false;                                   // A9, every ground grab
			if (Dir == 1)
			{
				// the cover: this roll decides whether the count can reach 3
				V.Flags &= ~SD2Flags::StunFrozen;
				if (V.DamageRoll(2 * V.BrokenParts() + 2))
				{
					V.Stun = SD2::Fight().Stun.Cover;
					bPinArmed = true;
				}
			}
			return;
		}
		Id = bHead ? Mo.Counters.LyingAtTheHead : Mo.Counters.LyingAtTheLegs;
	}
	StartPaired(&V, Id);
	NoteReversal(V, Id);
	V.Stun = 0;
}

FSD2MoveAttr FSD2Fighter::ItemRecord()
{
	return FSD2CombatData::Get().Tuning.BlowOfAThing;
}

void FSD2Fighter::TakeItemHit(FSD2Fighter* By, const FVector& Contact, uint8 Parts, const FVector* From)
{
	// FUN_8004DBC8: an item's attack volume touched him. From = the middle of that volume, By = who holds or threw it
	if (Decided || !(Flags & SD2Flags::Solid) || (Flags & SD2Flags::Grappled))
	{
		return;
	}
	if ((Flags & SD2Flags::HoldEnded) == SD2Flags::PinHold)
	{
		BreakPin(*this, Contact);                                // FUN_8004DB30, with his own record
		if (By)
		{
			By->NoteFoul(*this, true);
		}
		return;
	}
	const USD2StateMotions& Mo = SD2::Motions();
	const FVector ItsPlace = From ? *From : Contact;
	const FSD2MoveAttr Item = ItemRecord();
	const int32 Reaction = PickReaction(Contact, ItsPlace, Parts, SD2::HasOriginalFaults() ? Attr.IsHeavy() : Item.IsHeavy(), nullptr); // (SD2: as heavy as his own last move)
	if (Reaction < 0)
	{
		return;
	}
	if (IsReversing())
	{
		// in his window: standing he blocks it from the front, down he rolls away
		const int32 Class = ReactionRevClass(Reaction);
		const int32 Rel = RelativeAngle(Loco.Facing, BodyCentre(), ItsPlace);
		if (Class == 0 && (uint32)(Rel - 0x400) > 0x800)
		{
			StartPlain(Mo.Feet.GuardStruck[0]);
			CountReversal(Mo.Feet.GuardStruck[0]);
			return;
		}
		if (Class == 1)
		{
			StartRoll();
			CountReversal(Mo.Down.Rolls);
			return;
		}
	}
	const int32 Kind = StunKind();
	CommitRoot();
	if (By)
	{
		By->NoteFoul(*this, true);
	}
	const int32 Dealt = (By ? By : this)->DealDamage(*this, Parts ? Parts : 0x3, Kind, &Item);
	LastAttacker = By ? By->Index : 5;                           // (5 = a thing nobody swings)
	EndRefereeCountOnHit();
	if (By)
	{
		++By->HitsLanded;
		if (!By->Decided)
		{
			By->GainSpecial(Dealt);
		}
	}
	ShakePad(ESD2PadShake::IsHit);                               // (his who swings it: TickSwing)
	Sparks(Contact, FSD2CombatData::Get().Tuning.Sparks.PerStrength * Item.Spark());
	if (Reaction == Mo.Hits.ToTheLeft || Reaction == Mo.Hits.ToTheRight)
	{
		RandomVariant(Reaction);                                 // a take is drawn here too, but always the first is shown
	}
	Notify(TEXT("ItemHit"), Reaction);
	StartPlain(Reaction);
}

int32 FSD2Fighter::SelectReactionForTest(const FSD2Fighter& Victim, const FVector& Contact, uint8 Parts, int32& OutVar, int32& OutRopeSide)
{
	FSD2Fighter V = Victim;                                      // a copy: the pick changes him
	V.Pass = nullptr;
	V.OnNotify = nullptr;
	V.OnSound = nullptr;
	const int32 R = V.PickReaction(Contact, BodyCentre(), Parts, Attr.IsHeavy(), this);
	OutVar = V.Location != Victim.Location ? 1 : 0;
	OutRopeSide = V.RopeSide != Victim.RopeSide ? V.RopeSide : -1;
	return R;
}
