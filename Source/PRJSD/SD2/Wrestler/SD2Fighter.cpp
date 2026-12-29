// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Wrestler/SD2FighterMath.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Core/SD2Rng.h"
#include "SD2/Arena/SD2Arena.h"
#include "SD2/Arena/SD2RingSim.h"
#include "SD2/Match/SD2Match.h"
#include "SD2/Arena/SD2Prop.h"
#include "SD2/Match/Types/HellInACell/SD2Cell.h"
#include "SD2/AI/SD2CpuController.h"
#include "SD2/Match/Types/Hardcore/SD2Hardcore.h"
#include "SD2/Match/Types/Continuous/SD2ContinuousMatch.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2ItemData.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/Data/SD2MoveData.h"
#include "SD2/Data/SD2MovesetData.h"
#include "SD2/Data/SD2StateMotions.h"
#include "SD2/Data/SD2WrestlerData.h"

namespace
{
	int16 ReadS16(const uint8* P) { return (int16)(P[0] | (P[1] << 8)); }
	uint16 ReadU16(const uint8* P) { return (uint16)(P[0] | (P[1] << 8)); }

}

using namespace SD2Fight;

void FSD2Fighter::SetCharacter(const USD2WrestlerData& W, const FSD2Costume* Costume)
{
	Costume = Costume ? Costume : W.FindCostume(false);
	const FSD2CombatData& Data = FSD2CombatData::Get();
	FSD2CombatData::Get().EnsureLoaded();
	CharId = W.Number;
	Moveset.Reset();
	OwnAttrs.Reset();
	if (W.Moveset)
	{
		Moveset = W.Moveset->ToSlots();
		for (int32 Slot = 0; Slot < Moveset.Num(); ++Slot)
		{
			// a move that is not in the move library, or not with these values, still does what its asset says
			const FSD2MoveSlot* S = W.Moveset->GetSlot(Slot);
			if (S && S->Move && S->Move->bHasCombat)
			{
				const FSD2MoveAttr Mine = S->Move->Combat.ToAttr(S->Move->Motion);
				FSD2MoveAttr Known;
				if (!Data.FindMoveAttr(Mine.Id, Known) || !(Known == Mine))
				{
					OwnAttrs.Add(Mine.Id, Mine);
				}
			}
		}
	}
	BoneOffsets = Costume ? Costume->BoneOffsets : TArray<FIntVector>();
	BodyScale = W.BodyScale;
	CpuProfile = W.CpuProfile;
	CpuProfileAsReferee = W.CpuProfileAsReferee;
	HardcoreWeapon = W.HardcoreWeapon;
	for (int32 c = 0; c < 4; ++c)
	{
		Offence[c] = (uint8)W.Offence.Get((ESD2MoveStyle)c);
		Defence[c] = (uint8)W.Defence.Get((ESD2MoveStyle)c);
	}
	Extra = Costume ? Costume->Extra : ESD2BodyExtra::None;
	PartLoad231 = Extra == ESD2BodyExtra::ElbowPad ? 1 : Extra == ESD2BodyExtra::SockPuppet ? 10 : 0;         // FUN_8003E244: W+0x231
	PartRule234 = W.bCreated ? 1 : 0;                                                                        // W+0x234
	bPartB06Gives8 = W.bOwnFaceWhenShouting;
	bWomansWalk = W.bFemale;
}

bool FSD2Fighter::FindMoveAttr(int32 Id, FSD2MoveAttr& Out) const
{
	if (const FSD2MoveAttr* Mine = OwnAttrs.Find(Id))
	{
		Out = *Mine;
		return true;
	}
	return FSD2CombatData::Get().FindMoveAttr(Id, Out);
}

void FSD2Fighter::ApplyRuleMovesetPatches()
{
	// FUN_8001611C under BC or C1: a move that would take both men over the ropes is replaced (0x162A, 0x1627 in the corner
	// slots). What a cage takes away is its feature's business (USD2CageFeature::MoveSwaps)
	const USD2MoveLibrary* Moves = USD2GameData::GetMoves();
	if (!Moves || (!MatchRules().bNoExits && !MatchRules().bTag))
	{
		return;
	}
	for (int32& Id : Moveset)
	{
		const USD2MoveData* Move = Moves->FindMove(Id);
		if (Move && Move->InsteadInsideTheRing)
		{
			Id = Move->InsteadInsideTheRing->Motion;
		}
	}
}

void FSD2Fighter::BeginHurt(int32 By)
{
	for (int32 k = 0; k < int32(UE_ARRAY_COUNT(Hp)); ++k)
	{
		Hp[k] = HpMax[k] = (int16)FMath::Max(1, HpMax[k] - FMath::Max(By, 0));
	}
}

void FSD2Fighter::StartCellWinPose(int32 Pose)
{
	Partner = this;
	Opponent = nullptr;
	AlignTask = FAlignTask();
	Location = SD2Location::Ringside;
	// 0x8C6 (C9): its start sets A4 = the anchor's dominant side; 0x8C5 (result 4, the cage escape): A4 is still the side he
	// climbed (the climb motions keep it), its 54 03 puts him 4000 out on that side facing the cage
	PlayMotion(Pose);
	GroundAnchor();
}

void FSD2Fighter::Init(int32 X, int32 Z, int32 Facing)
{
	FSD2MotionLibrary::Get().EnsureLoaded();
	FSD2CombatData::Get().EnsureLoaded();
	Random.Initialize(0x5D2 + Index * 7919);

	Loco = FSD2Locomotion();
	Loco.X = X;
	Loco.Z = Z;
	Loco.Facing = (int16)Facing;
	AnchorY = SD2::MatY;
	Location = SD2Location::Ring;
	BaseFlags = Flags = SD2Flags::Solid;
	Stun = 0;
	StunPower = 0;
	Deeds = FSD2MatchDeeds();
	LastHitAttr = FSD2MoveAttr();
	LastAttacker = -1;                                           // FUN_80050468: damage +0x28 = -1, +0x2C = 0
	HitFlag = 0;
	StateWord = 0;
	SpecialMotion = -1;
	StickDir = -1;
	for (int32 k = 0; k < 4; ++k)
	{
		Hp[k] = HpMax[k] = (int16)SD2::Fight().Health.EachPart;  // FUN_80050468
	}
	RefCounting = 0;                                             // FUN_8003EC64: W+0x57C = 0
	Foul = ESD2Foul::None;
	FoulAgainst = DefendsWith = -1;
	R2Held = 0;
	HurtVolumes.Reset();
	AttackVolumes.Reset();
	BodyBottom = 0;
	Touched = FSD2TouchList();
	bAtRopes = false;
	TargetAngle = TargetDist = 0;
	ReverseTimer = -1;                                           // FUN_8003EC64: +0x350 = -1, +0x206 = 0xFF,
	BlockCooldown = -1;                                          // the stick history bzero'd (FUN_80041158)
	FMemory::Memzero(StickHist);

	FMemory::Memzero(PartVariant);                              // FUN_8003E244: cur / saved 0 at load
	PartRule230 = 0;
	PartRule231 = PartLoad231;
	++PartChanges;

	Partner = this;
	bWhipped = false;
	CornerRun = -1;
	PressLatch = 0;
	TapDir = -1;
	TapTimer = 1;
	HandOver = -1;
	TableFacing = -1;
	FinisherTimer = 0;
	TakeStance();
	UpdateSide();
	MeasureTarget();
	if (Opponent && Opponent->Opponent == this)
	{
		Opponent->MeasureTarget();
	}
}

void FSD2Fighter::DropPose()
{
	// what a man is when he has just been made: his stance is started, but no frame of it seen, every joint is straight
	const USD2StateMotions& Mo = SD2::Motions();
	Runner = FSD2MotionRunner();
	Runner.Pose.BodyScale = BodyScale;
	PlayMotion(Moveset.Num() > 0 ? Move(ESD2MoveSlot::Idle) : Mo.Feet.Stance);
	UpdateWorldBones();
	UpdateRadius();
	UpdateSpheres();
}

void FSD2Fighter::InheritFrom(const FSD2Fighter& Before)
{
	for (FVector& T : BoneT)
	{
		T = FVector::ZeroVector;
	}
	Centre = Before.Centre;                                      // W+0x12C
	RopeSide = Before.RopeSide;                                  // W+0xA4
	GrabDir = Before.GrabDir;                                    // W+0x34C
	TurnOverMove = Before.TurnOverMove;                          // W+0x360
	CornerIdx = 0;                                               // W+0x1F9: cleared, his first turn finds it out
}

void FSD2Fighter::TakeStance()
{
	DropPose();
	// settle the pose so the first frame is not a blend from the zero pose
	for (int32 i = 0; i < 40; ++i)
	{
		Runner.Tick(this);
	}
	Runner.Pose.AnchorStepX = Runner.Pose.AnchorStepZ = 0;
	UpdateWorldBones();
	UpdateRadius();
	UpdateSpheres();
}

int32 FSD2Fighter::Move(ESD2MoveSlot Slot) const
{
	return Moveset.IsValidIndex((int32)Slot) ? Moveset[(int32)Slot] : 0;
}

int32 FSD2Fighter::DrawOne(const TArray<int32>& List)
{
	return List.IsEmpty() ? 0 : List[Rand() % List.Num()];
}

int32 FSD2Fighter::Rand()
{
	if (SharedRng)
	{
		return SharedRng->Next();                                // RAND(): 0x800850F0[0x8008BE20++]
	}
	return Random.RandRange(0, 255);
}

const FSD2MatchRules& FSD2Fighter::MatchRules() const
{
	return Rules ? *Rules : FSD2MatchRules::Default();
}

bool FSD2Fighter::ReachesRopes()
{
	// FUN_8004F668: the box around the hurt volumes reaches past a rope line
	if (Location != SD2Location::Ring || !MatchRules().bRopeBreaks)
	{
		return false;
	}
	TArray<FSD2Sphere> Body;
	BuildBodySpheres(Body);
	NoteBodyBottom(Body);
	for (const FSD2Sphere& S : Body)
	{
		if (FMath::Max(FMath::Abs(S.Center.X), FMath::Abs(S.Center.Z)) + S.Radius > SD2::Places().RopeBreak)
		{
			return true;
		}
	}
	return false;
}

bool FSD2Fighter::IsDown() const
{
	const USD2StateMotions& Mo = SD2::Motions();
	const int32 Id = Runner.Id;
	return State == ESD2FighterState::Down || Mo.Down.Lies.Has(Id) || Id == Mo.Down.HitOnHisBack || Id == Mo.Down.HitOnHisFront || Id == Mo.Down.HitOnHisKnees
		|| Mo.Down.Sells.Has(Id);                        // selling on the mat
}

int32 FSD2Fighter::LyingPose() const
{
	// FUN_8003F738: the height is relative to the place's floor: the ring's mat, the cage's roof; on a lower level it is that floor outright
	const int32 Threshold = GroundOf(Location) - (Location == SD2Location::Pit ? 0 : (BodyScale * 25) >> 7);
	const bool bSell = SD2::Motions().Down.Sells.Has(Runner.Id);
	if (!bSell && (BoneT[0].Y <= Threshold || BoneT[4].Y <= Threshold))
	{
		return 0;                                            // pelvis or head still up: not lying
	}
	// the pelvis' z axis (0, 0, -0x1000) turned into the world: pointing down = face up
	return BoneR[0].M[5] > 0 ? 1 : 2;
}

bool FSD2Fighter::IsFaceUp() const
{
	// FUN_8003F14C: the pelvis says face up, or he is in the face-up lying motions whatever the pelvis says
	const USD2StateMotions& Mo = SD2::Motions();
	return LyingPose() == 1 || Runner.Id == Mo.Down.OnHisBack || Runner.Id == Mo.Down.HitOnHisBack;
}

bool FSD2Fighter::IsFaceDown() const
{
	// FUN_8003F1A4
	const USD2StateMotions& Mo = SD2::Motions();
	return LyingPose() == 2 || Runner.Id == Mo.Down.OnHisFront || Runner.Id == Mo.Down.HitOnHisFront;
}

bool FSD2Fighter::IsGroundTarget() const
{
	const USD2StateMotions& Mo = SD2::Motions();
	const int32 Id = Runner.Id;
	return IsFaceUp() || IsFaceDown() || Id == Mo.Down.OnHisKnees || Id == Mo.Down.HitOnHisKnees || (Id == Mo.Down.UpFromHisFront && (Flags & SD2Flags::LiesStill));
}

int32 FSD2Fighter::BrokenParts() const
{
	int32 N = 0;
	for (int32 k = 0; k < 4; ++k)
	{
		N += Hp[k] < 1 ? 1 : 0;
	}
	return N;
}

int32 FSD2Fighter::HealthLevel() const
{
	int32 Sum = 0, Max = 0;
	for (int32 k = 0; k < 4; ++k)
	{
		Sum += Hp[k];
		Max += HpMax[k];
	}
	Sum = FMath::Max(0, Sum);
	return 5 - FMath::Min(5, Sum * 6 / FMath::Max(1, Max));
}

int32 FSD2Fighter::IdleMotion() const
{
	const USD2StateMotions& Mo = SD2::Motions();
	if (BrokenParts() > 0 && FSD2MotionLibrary::Get().Exists(Mo.Feet.HurtStance, 0, 0))
	{
		return Mo.Feet.HurtStance;
	}
	return Moveset.Num() > 0 ? Move(ESD2MoveSlot::Idle) : Mo.Feet.Stance;
}

int32 FSD2Fighter::StunKind() const
{
	// FUN_80049094: hits on a downed or dazed wrestler do damage but add no stun
	const USD2StateMotions& Mo = SD2::Motions();
	const int32 Id = Runner.Id;
	return Mo.Corner.BackToIt.Has(Id) || Mo.Corner.FaceToIt.Has(Id) || Id == Mo.Corner.Sits || Mo.Ropes.Hanging.Has(Id) || IsGroundTarget() ? 0 : 1;
}

void FSD2Fighter::PlaySound(int32 Id, int32 Volume)
{
	if (Id > 0 && OnSound)
	{
		OnSound(Id, Volume);
	}
}

void FSD2Fighter::PlaySound(const FSD2SoundCue& Cue)
{
	PlaySound(Cue.Sound, Cue.Volume);
}

FSD2Prop* FSD2Fighter::Carried() const
{
	for (FSD2Body* B : Links)
	{
		FSD2Prop* T = B->AsThing();
		if (T && T->Carrier == this)
		{
			return T;
		}
	}
	return nullptr;
}

void FSD2Fighter::PlayMotion(int32 Id, int32 Var, int32 Sel, int32 StartFrame)
{
	// FUN_8003BA9C: he lets go of whoever and whatever he was linked to, his flags are his own again (FUN_8003EEDC), then the motion starts. Bit 15 of a
	// moveset's number plays it mirrored
	const bool bMirror = (Id & 0x8000) != 0;
	const int32 WasId = Runner.Id, WasVar = Runner.Var, WasSel = Runner.Sel, WasFrame = Runner.Frame;
	const bool bWasMirror = Runner.Pose.bMirror;
	Unlink();
	Flags = BaseFlags;
	AttackMask = 0;
	DefendsWith = (Id & 0x7FFF) == DefendsWith ? DefendsWith : -1;
	Runner.Pose.bMirror = bMirror;
	Runner.Pose.bIgnoreRootY = Runner.Pose.bRootYUnscaled = false;
	Runner.Start(Id & 0x7FFF, Var, Sel, StartFrame);
	StartMotion();
	if (Runner.Id != WasId || Runner.Var != WasVar || Runner.Sel != WasSel || Runner.Pose.bMirror != bWasMirror || StartFrame + 1 < WasFrame)
	{
		++MotionStarts;                                          // a new motion, or the same one again from the top
	}
	UpdateState();
}

void FSD2Fighter::StartMotion()
{
	// FUN_8004AA4C, in its order. It runs at the start of a motion, and as a whole again when the motion goes on to another variant (events
	// 5A / 34). It may change the motion or start another one instead
	const USD2StateMotions& Mo = SD2::Motions();
	const FSD2MotionLibrary& Lib = FSD2MotionLibrary::Get();
	const FSD2CombatData& Data = FSD2CombatData::Get();
	int32& Id = Runner.Id;
	int32& Var = Runner.Var;
	const int32 Sel = Runner.Sel;

	if (bEntrance)
	{
		// FUN_800B2728: an entrance only has the pose, the changing parts and the cameras
		if (Lib.IsAnchorTrack(Id, Var, Sel))
		{
			CommitRoot();
		}
		if (!OnStoryEvent || Lib.Exists(Id, 0, 0))               // (800c7c64: what is no motion of the scene leaves him as he is)
		{
			Runner.Pose.bIgnoreRootY = Runner.Pose.bRootYUnscaled = false;
			ResetParts();
		}
		StartTracks();
		return;
	}
	if (Id == Mo.Table.ClimbsUp || Id == Mo.Backstage.ClimbsUp)
	{
		TableFacing = -1;
	}
	if (IsStanding() || Id == Mo.Air.Lands || IsGroundTarget())
	{
		CheckThrownOut();
	}
	if (StartsFromBody(Id))
	{
		if (Runner.PrevId == Mo.Ropes.ComesOff)
		{
			Location = SD2Location::Ring;                        // fresh off a rebound: still in the ring
		}
		else
		{
			RebaseState();
		}
	}
	if ((Id == Mo.Carry.IntoTheRing || Id == Mo.Carry.OutOfTheRing) && Cell && !Cell->DoorOpen(*this, RopeSide))
	{
		Id = Mo.Carry.Stands;                                    // the cell's door is shut there: he just stands with the thing
	}
	if (Var == SD2Variant::TakeOff)
	{
		TakeOff();
		return;
	}
	if (Var == SD2Variant::Flies)
	{
		FlyOn();
		return;
	}
	if (Var == SD2Variant::HeGivesUp && ((Sel == 1 && !Decided) || (Sel == 0 && Partner && !Partner->Decided)))
	{
		Var = SD2Variant::HeDoesNot;
	}
	if (Cell)
	{
		// his side is his anchor's. A run into the apron at a closed door climbs the wall, a man slid at it crashes into it
		RopeSide = FSD2Cell::DominantSide(Loco.X, Loco.Z);
		if (Id == Mo.Ropes.RunsIn && !Cell->DoorOpen(*this, RopeSide))
		{
			Notify(TEXT("CellClimbUp"), RopeSide);
			StartPlain(Mo.Cell.ClimbsUp);
			return;
		}
		if (Id == Mo.Ropes.SlidesIn && !Cell->DoorOpen(*this, RopeSide))
		{
			Notify(TEXT("WallCrash"));
			CommitRoot();
			StartPlain(Mo.Run.HitsAWall);
			return;
		}
	}
	if (Id == Mo.Air.FliesBack && -BoneR[0].M[5] >= 0x100)
	{
		Var = 1;                                                 // FUN_8003F818: knocked away leaning, he lands on his face
	}
	if (Var == 0 || Var == 7 || Id < SD2MotionNumber::FirstMove)
	{
		Flags |= Data.MotionFlags(Id, IsBackstage());
	}
	if ((Id == Mo.Down.UpFromHisBack || Id == Mo.Down.UpFromHisFront) && IsHeldDownByDive())
	{
		// a finisher dive is coming down on him (B0 0x800000): getting up puts him back down
		const int32 Down = Id == Mo.Down.UpFromHisBack ? 0 : 2;
		Notify(TEXT("HeldDown"), Id);
		Stun = SD2::Fight().Stun.UnderADive;
		StartPlain(Down);
		return;
	}
	AimLyingBody();
	if (IsRunning())
	{
		BlockedFrames = 0;
	}
	NoteState(true);
	Touched.Clear();                                             // (the volumes of this frame stay: FUN_80040B74 rebuilds them)
	ResetParts();
	StartApronMotion();
	ComboStep = 0;
	if (Data.Tuning.WholeRingFinishers.Contains(Id))
	{
		RopeSide = 0;
	}

	// badly hurt, he may lie clutching the injured part; else a stunned man landing on his back may sell it first, a start of its own
	if (Id == Mo.Down.OnHisBack && Stun > 0 && !Decided && !IsHeldDownByDive() && Runner.PrevId != Mo.Down.HitOnHisBack && !Clutch())
	{
		const FSD2SellRules& Sells = SD2::Fight().Sells;
		const int32 R = Rand();
		int32 Sell = -1;
		if (R < Sells.Short) Sell = Mo.Down.SellsShort[Rand() % Mo.Down.SellsShort.Num()];
		else if (R < Sells.Short + Sells.Long && Stun > Sells.LongerThan) Sell = Mo.Down.SellsLong[Rand() % Mo.Down.SellsLong.Num()];
		if (Sell >= 0)
		{
			StartPlain(Sell);
			return;
		}
	}
	if (Id == Mo.Down.OnHisFront && Runner.PrevId != Mo.Down.HitOnHisFront)
	{
		Clutch();
	}
	if (Flags & SD2Flags::RopePass)
	{
		Flags = (RopeSide & 1) ? (Flags | SD2Flags::RopeIsX) : (Flags & ~SD2Flags::RopeIsX);
	}
	if (Flags & SD2Flags::Ballistic)
	{
		Runner.Pose.bIgnoreRootY = true;
	}
	TakeMoveRecord();
	Notify(TEXT("MotionStart"), Id);
	if (Crowd && Sel == 0)
	{
		Crowd->Excite(*this);
	}
	StartTracks();
	if (FSD2Prop* Mic = Id == Mo.Holds.AsksAtHisHead || Id == Mo.Holds.AsksAtHisLegs ? ThingInSlot(0) : nullptr)
	{
		Link(*Mic);                                              // it stays with him while he holds it out
	}
	if (Lib.IsAnchorTrack(Id, Var, Sel))
	{
		CommitRoot();                                            // FUN_8002BEE8
	}
	if (!StartWithThing() || Sel != 0)
	{
		return;
	}
	if (Var == 0 && bWomansWalk && Mo.Feet.Walks.Has(Id))
	{
		Var = 1;
	}
	if (Var == 0 && Mo.Moves.Dives.Has(Id))
	{
		AimDive();
	}
	else if (Id == Mo.Ropes.ComesOff && bWhipped && Stun == 0)
	{
		bWhipped = false;                                        // the ropes give him his feet back
	}
	else if (Id == Mo.Cage.ShakenOff)
	{
		TumbleVY = SD2::Fight().Flight.OffTheCageDown;           // off the cage, back toward the ring
		CageStepZ = SD2::Fight().Flight.OffTheCageOut;
	}
}

bool FSD2Fighter::StartsFromBody(int32 Id)
{
	// these start from where the body is, on that place's ground
	const USD2StateMotions& Mo = SD2::Motions();
	return Mo.Air.FromTheBody.Has(Id);
}

void FSD2Fighter::CheckThrownOut()
{
	// FUN_8004DF94: over the top rope to the floor is the end of a man in a match with that rule; everybody looks for a new target
	if (Decided || !MatchRules().bOverTheTop || Location != SD2Location::Ringside || bMatchOver || EntryTimer != 0)
	{
		return;
	}
	Decided = SD2Defeat::OverTheTop;
	MatchRole = SD2Role::Out;
	Flags |= SD2Flags::Grappled;
	if (Referee)
	{
		Referee->ThrownOut.Add(Index);
	}
	Notify(TEXT("ThrownOut"), Index);
	for (FSD2Fighter* F : Everyone)
	{
		F->ResolveTarget();
	}
}

void FSD2Fighter::TakeOff()
{
	// variant 110, a throw's take-off: the grapple's link ends (bodies push again), he can be hit and may leave the ring. Without exits (and
	// not over the top) a man thrown anywhere but off the cell's roof stays inside
	Notify(TEXT("Takeoff"), Runner.Id);
	Unlink();
	Flags &= ~SD2Flags::Grappled;
	const FSD2MatchRules& Match = MatchRules();
	if (Match.bNoExits && Location != SD2Location::CellRoof && !Match.bOverTheTop)
	{
		Flags &= ~SD2Flags::NoBoundary;
	}
	else
	{
		Flags |= SD2Flags::NoBoundary;
	}
}

void FSD2Fighter::FlyOn()
{
	// variant 111, in the air: the anchor goes under the pelvis and flies on with its last step, falling; the root's height keys are
	// ignored from here (the one pose is held)
	Notify(TEXT("Flight"), Runner.Id);
	CommitRoot();
	TumbleVel = FIntVector(FMath::RoundToInt(PelvisVel.X), 0, FMath::RoundToInt(PelvisVel.Z));
	TumbleVY = FMath::Max(0, FMath::RoundToInt(PelvisVel.Y));
	SetGround(EvalGround());
	CheckThrownOut();
	Runner.Pose.SetRootY(Runner.Pose.RootTarget.Y + TumbleVY);
	Runner.Pose.RootN = Runner.Pose.RootK = 0;
	Runner.Pose.bIgnoreRootY = true;
	Flags |= SD2Flags::Ballistic;
	TumbleVY += SD2::Fight().Flight.Falls;
	Loco.X += TumbleVel.X;
	Loco.Z += TumbleVel.Z;
}

void FSD2Fighter::AimLyingBody()
{
	// a man lying on the mat gets his facing along his body before the new motion plays - head along it face down, behind it face up - with
	// the root turned back so nothing moves. Coming out of a mat sell (0x1C2..0x1C9), for a pair's victim and the reactions; not out of the
	// get-up 0x14 (RE/pickup_sell_capture.md)
	const USD2StateMotions& Mo = SD2::Motions();
	const int32 Lying = LyingPose();
	const bool bFromSell = Mo.Down.Sells.Has(Runner.PrevId) && Runner.Var == 0;
	if (Runner.PrevId == Mo.Down.UpFromHisBack || (Lying != 1 && Lying != 2)
		|| !(bFromSell || IsReactionTableId(Runner.Id) || (Runner.Sel == 1 && Runner.Var == 0)))
	{
		return;
	}
	const int32 HeadBearing = FSD2Locomotion::AngleToward(FMath::RoundToInt(BoneT[0].X), FMath::RoundToInt(BoneT[0].Z),
		FMath::RoundToInt(BoneT[4].X), FMath::RoundToInt(BoneT[4].Z));
	const int32 Want = Lying == 2 ? HeadBearing : HeadBearing + 0x800;
	TurnBase(((Want - Loco.Facing + 0x2800) & 0xFFF) - 0x800);   // (the bones stay as they were posed until his next step)
}

void FSD2Fighter::ResetParts()
{
	// hands and face back to default (the right arm never, the right hand not while the sock is on); the motion's B0 events set them again
	for (int32 G = 0; G < 8; ++G)
	{
		if (G == 6 || (G == 7 && PartRule230))
		{
			continue;
		}
		PartVariant[G + 8] = PartVariant[G];
		PartVariant[G] = 0;
	}
	++PartChanges;
}

void FSD2Fighter::StartApronMotion()
{
	// a tag partner between the floor, the apron and the ring: who is steered by the pad, and the side he waits at
	const USD2StateMotions& Mo = SD2::Motions();
	int32& Id = Runner.Id;
	if ((Id == Mo.Apron.StepsOneWay || Id == Mo.Apron.StepsTheOtherWay) && bHumanSlot)
	{
		bHuman = true;
	}
	if (Mo.Apron.Waits.Has(Id))
	{
		const FVector C = BodyCentre();
		RopeSide = FSD2RingSim::NearestSide(FMath::RoundToInt(C.X), FMath::RoundToInt(C.Z));
		if (Id == Mo.Apron.WaitsAtTheSides)
		{
			Location = SD2Location::Ring;
			Id = (RopeSide & 1) ? Mo.Apron.WaitsAtTheSides : Mo.Apron.WaitsFrontOrBack;
		}
		else if (RopeSide & 1)
		{
			RopeSide = RopeSide == 1 ? 2 : 0;
		}
		HandOver = HandOver == 0 ? -1 : HandOver;
		bHuman = false;
	}
	else if (Id == Mo.Apron.ReachesForTheTag && Runner.Var == 1 && TagPartner)
	{
		// he reaches for the tag on the side his partner comes from
		const int32 A = RelativeAngle(Loco.Facing, BodyCentre(), TagPartner->BodyCentre());
		if ((uint32)(A - 0x100) < 0xE01)
		{
			Runner.Var = A > 0x800 ? 2 : 3;
		}
	}
}

bool FSD2Fighter::Clutch()
{
	// FUN_8004A984: the injured part in his hands, no mashing out of it
	const FSD2SellRules& Sells = SD2::Fight().Sells;
	const int32 Broken = BrokenParts();
	if (Stun <= Sells.LongerThan || Decided || IsHeldDownByDive() || Broken <= 0 || !(Rand() & 1) || StunPower < Sells.ClutchesFrom)
	{
		return false;
	}
	Runner.Var = 1;
	StunPower += Broken * Sells.ClutchStrength;
	return true;
}

void FSD2Fighter::TakeMoveRecord()
{
	// the move's record as it counts for this start (variant 0, both men)
	const USD2StateMotions& Mo = SD2::Motions();
	if (Runner.Sel > 1 || Runner.Var != 0)
	{
		return;
	}
	const int32 Id = Runner.Id;
	FSD2MoveAttr Found;
	if (!FindMoveAttr(Id, Found))
	{
		Attr.Extra = (Attr.Extra & ~0x3Fu) | 0x1F;
		return;
	}
	Attr = Found;
	if (Mo.Moves.AllDives.Has(Id))
	{
		Attr.Flags |= 0x8;                                       // dives: heavy
	}
	Attr.Flags &= ~(0x4 | 0x70);                                 // a knock-out and the full stun only for finishers
	if (Attr.IsSubmission())
	{
		Attr.Extra &= ~0x3Fu;                                    // holds: no sparks, no stun of their own
	}
	if (Moveset.Num() > 0 && Id == Move(ESD2MoveSlot::Signature))
	{
		Attr.SetStunPower(Attr.StunPower() + 10);                // his signature move
	}
	if (FinisherTimer == SD2::Fight().Special.FinisherShows)
	{
		// his finisher, just started: can knock out (not a hold), the full stun, stun power + 10
		if (!Attr.IsSubmission())
		{
			Attr.Flags |= 0x4;
		}
		Attr.Flags = (uint16)((Attr.Flags & ~0x70) | 0x10);
		Attr.SetStunPower(Attr.StunPower() + 10);
	}
	if (Runner.Sel == 0 && Attr.IsSubmission())
	{
		Flags = (Flags & ~SD2Flags::HoldEnded) | SD2Flags::SubHold;
	}
	if (MatchRole != SD2Role::Legal && !Mo.Moves.DoubleTeams.Has(Id))
	{
		Attr.SetStunPower(0);                                    // what a man who is not legal does knocks nobody out
	}
}

void FSD2Fighter::AimDive()
{
	// every dive starts facing its target, by the angle of the last frame; back-first dives (0xE10..0xE41) turn their back to him. No target,
	// a gauntlet, or from the ring at a man outside the cage: into the ring along the corner's diagonal. Over the top he stays inside: a
	// target out of the ring's quarter only turns him along that rope
	const USD2StateMotions& Mo = SD2::Motions();
	const FSD2MatchRules& Match = MatchRules();
	const int32 Corner = CornerIdx * 0x400;
	const int32 U = (TargetAngle - Corner) & 0xFFF;
	int32 F;
	if (!Opponent || Match.bSlobber || (Match.bCage && Location == SD2Location::Ring && Opponent->Location != SD2Location::Ring))
	{
		F = Corner + 0xA00;
	}
	else if (!Match.bOverTheTop || (uint32)(U - 0x800) < 0x401)
	{
		F = TargetAngle;
	}
	else
	{
		F = Corner + ((uint32)(U - 0x201) < 0x7C3 ? 0x800 : 0xC00);
	}
	if (Mo.Moves.BackFirstDives.Has(Runner.Id))
	{
		F += 0x800;
	}
	Loco.Facing = (int16)F;
}

bool FSD2Fighter::StartWithThing()
{
	// what the thing in his slot (+0x33E) does at this start; false: he started something else. The variant of all these motions is the
	// thing's class
	const USD2StateMotions& Mo = SD2::Motions();
	int32& Id = Runner.Id;
	int32& Var = Runner.Var;
	const int32 Sel = Runner.Sel;
	FSD2Prop* I = SlotProp;
	const bool bThroughTable = Mo.Table.Through.Has(Id);
	if (bThroughTable && Sel == 1)
	{
		// the man who goes through it: his attacker's take, and the table plays its own part
		Var = Partner->Runner.Var;
		if (I)
		{
			Loco.X = I->X;
			Loco.Z = I->Z;
			I->Start(Id, Var, 2);
			Partner->Link(*I);
		}
		return true;
	}
	if (Sel != 0)
	{
		return true;
	}

	if (Id == Mo.Carry.Takes)
	{
		// he takes it if it is still the nearest one to be had, else he grabs at nothing (whose it is for the contacts changes only
		// when he has it in his hands)
		if (!I || NearestPickable() != I)
		{
			StartPlain(Mo.Feet.GrabsAtNothing);
			return false;
		}
		Loco.Facing = (int16)PickFacing;
		Var = I->Class;
		I->Start(Id, Var, 1);
		Link(*I);
		I->Carrier = this;
		return true;
	}
	if (bThroughTable)
	{
		// it breaks, or it may hold: anywhere else a coin decides, in a TABLE match he must be hurt first
		const FSD2Prop* T = Partner ? Partner->SlotProp : nullptr;
		if (T)
		{
			Var = T->Class;
			if (T->Rules.bWoodenTable)
			{
				bool bHolds;
				if (!MatchRules().bTables)
				{
					bHolds = (Rand() & 1) != 0;
				}
				else
				{
					const bool bBreaks = Partner->BrokenParts() > 0 && (Rand() & 1);
					bHolds = !(bBreaks && TeamId() != Partner->TeamId());
				}
				if (bHolds)
				{
					Var += FSD2Prop::TakeInWhichItHolds;
				}
			}
		}
		return true;
	}
	if (!I)
	{
		return true;
	}

	if (Mo.Table.On.Has(Id))
	{
		// on a table: lying, getting off, standing on it, a dive onto it
		if (Id == Mo.Table.DivedThrough)
		{
			I->Start(Id, 5, 1);
		}
		Var = I->Class;
		Loco.X = I->X;
		Loco.Z = I->Z;
	}
	else if (Mo.Casket.In.Has(Id))
	{
		// the casket: he falls in over the long side or from an end
		I->Holder = this;
		Var = I->Class;
		I->AttachBone = 0xFE;
		if (Mo.Casket.ItMoves.Has(Id))
		{
			I->Start(Id, Var, 1);
		}
		Link(*I);
		if (Id == Mo.Casket.FallsIn)
		{
			const int32 B = RelativeAngle(I->Facing, I->Centre, Centre);
			const bool bEnd = (uint32)(B - 0x201) < 0x3FF || (uint32)(B - 0xA01) < 0x3FF;
			if (bEnd)
			{
				Id = Mo.Casket.FallsInFromTheEnd;
			}
			TakeEndOf(*I, bEnd);
		}
		else
		{
			Loco.X = I->X;
			Loco.Z = I->Z;
		}
	}
	else if (Mo.Carry.TakesPart.Has(Id))
	{
		// in his hands: it plays its own part of his motion
		I->Holder = this;
		Var = I->Class;
		I->Start(Id, Var, 1);
		Link(*I);
		I->Carrier = this;
		I->AttachBone = 0xFF;
		I->bHitSomething = false;
		I->Location = Location;
	}
	else if (Mo.Ladder.UpWithIt.Has(Id))
	{
		// up a ladder
		I->Holder = this;
		Var = I->Class;
		I->AttachBone = 0xFE;
		Link(*I);
		if (Id == Mo.Ladder.ClimbsUp)
		{
			TakeEndOf(*I, false);
			if (Opponent && Mo.Ladder.Up.Has(Opponent->Runner.Id))
			{
				Loco.Facing = (int16)(Opponent->Loco.Facing + 0x800);   // the other side is taken
			}
		}
		else
		{
			Loco.X = I->X;
			Loco.Z = I->Z;
		}
	}
	return true;
}

void FSD2Fighter::TakeEndOf(const FSD2Prop& T, bool bAlongX)
{
	auto DistTo = [&](int32 At)
	{
		const FIntVector P = Whole(FSD2MotionPose::MulPoint(T.ModelR, T.ModelT, bAlongX ? FIntVector(At, 0, 0) : FIntVector(0, 0, At)));
		const int32 DX = P.X - Loco.X, DY = P.Y - AnchorY, DZ = P.Z - Loco.Z;
		return SD2::Sqrt(DX * DX + DY * DY + DZ * DZ);
	};
	const int32 End = SD2::Fight().Reach.EndOfAThing;
	const bool bNear = DistTo(End) < DistTo(-End);
	Loco.X = T.X;
	AnchorY = T.Y;
	Loco.Z = T.Z;
	Loco.Facing = (int16)(T.Facing + (bNear ? 0 : 0x800));
}

void FSD2Fighter::BackToIdle()
{
	PlayMotion(IdleMotion(), 0, 0, 1);                             // FUN_8003FE10
}

void FSD2Fighter::UpdateState()
{
	const USD2StateMotions& Mo = SD2::Motions();
	const int32 Id = Runner.Id;
	const bool bInMove = State == ESD2FighterState::Paired && Partner && Partner != this && Partner->Partner == this
		&& Partner->State == ESD2FighterState::Paired;
	State = (uint32)Id < 3 || Mo.Down.Sells.Has(Id) ? ESD2FighterState::Down
		: Id == Mo.Feet.Guards && Runner.Var == 0 ? ESD2FighterState::Blocking
		: Id == Mo.Run.Runs || Mo.Feet.Walks.Has(Id) || Mo.Feet.Stances.Has(Id) ? ESD2FighterState::Free
		: bInMove ? ESD2FighterState::Paired
		: ESD2FighterState::Action;
}

bool FSD2Fighter::NearDownOpponent() const
{
	// FUN_8003F510: opponent lying (or slumped in a corner, or on the announce table 0x672 / 0x674, 0x673 / 0x677 from
	// their frame 1), same location, within 2500 units
	const USD2StateMotions& Mo = SD2::Motions();
	if (!Opponent)
	{
		return false;
	}
	const int32 OM = Opponent->Runner.Id;
	const bool bTable = Mo.Casket.LiesReady.Has(OM) || (Mo.Casket.FallsReady.Has(OM) && Opponent->Runner.Frame >= 1);
	return (Opponent->IsGroundTarget() || OM == Mo.Corner.Sits || bTable) && Opponent->Location == Location
		&& SD2::Dist3(BodyCentre(), Opponent->BodyCentre()) < SD2::Fight().Reach.ManDown;
}

bool FSD2Fighter::OnApron() const
{
	// FUN_8003F8A4: in the ring state but the body centre is outside the rope square
	const USD2StateMotions& Mo = SD2::Motions();
	const FVector C = BodyCentre();
	return Location == SD2Location::Ring && Runner.Id != Mo.Ropes.ComesOff && Runner.Id != Mo.Ropes.PushesOff && FMath::Max(FMath::Abs(C.X), FMath::Abs(C.Z)) > SD2::Places().Ropes;
}

void FSD2Fighter::MeasureTarget()
{
	// FUN_8003EF80's tail: +0x320 the angle to him, +0x322 the distance, pelvis to pelvis, as of the last motion step
	TargetAngle = TargetDist = 0;
	if (Opponent)
	{
		const int32 X = FMath::RoundToInt(BoneT[0].X), Z = FMath::RoundToInt(BoneT[0].Z);
		const int32 OX = FMath::RoundToInt(Opponent->BoneT[0].X), OZ = FMath::RoundToInt(Opponent->BoneT[0].Z);
		TargetAngle = FSD2Locomotion::AngleToward(X, Z, OX, OZ);
		TargetDist = SD2::Dist(X, Z, OX, OZ);
	}
}

void FSD2Fighter::SwitchTarget()
{
	// R2 = the next target slot; held more than 10 frames, every frame the last of the next three slots that is nearer than the current
	// target
	if (PadPressed & SD2Pad::R2)
	{
		++TargetSlot;
		ResolveTarget();
		R2Held = 1;
	}
	else if (!(PadHeld & SD2Pad::R2))
	{
		R2Held = 0;
	}
	else if (R2Held > SD2::Fight().Times.TargetHeld && Opponent)
	{
		MeasureTarget();
		const int32 Now = TargetDist;
		int32 Keep = TargetSlot;
		for (int32 k = 0; k < 3; ++k)
		{
			++TargetSlot;
			ResolveTarget();
			if (Opponent && TargetDist < Now)
			{
				Keep = TargetSlot;
			}
		}
		TargetSlot = Keep;
		ResolveTarget();
	}
	else
	{
		++R2Held;
	}
}

void FSD2Fighter::TurnToTarget()
{
	const USD2StateMotions& Mo = SD2::Motions();
	if (!Opponent)
	{
		return;
	}
	if (Flags & SD2Flags::Homing)
	{
		// homing dives (event 51 12) turn toward his pelvis, the back-first ones their back
		int32 T = FSD2Locomotion::AngleToward(Loco.X, Loco.Z, FMath::RoundToInt(Opponent->BoneT[0].X), FMath::RoundToInt(Opponent->BoneT[0].Z));
		if (Mo.Moves.DivesTurnedRound.Has(Runner.Id))
		{
			T += 0x800;
		}
		Loco.Facing = FSD2Locomotion::TurnToward(Loco.Facing, T, SD2::Fight().Turns.InADive);
	}
	else if (Flags & SD2Flags::TurnToTarget)
	{
		// (event 51 1D, the first frames of a strike, walking) to the angle of the last frame; to his rope side while he is on the cage wall
		const bool bCage = Opponent->IsCageClimbing();
		Loco.Facing = FSD2Locomotion::TurnToward(Loco.Facing, bCage ? Opponent->RopeSide << 10 : TargetAngle, bCage ? SD2::Fight().Turns.ToTheCage : SD2::Fight().Turns.ToHisMan);
	}
}

void FSD2Fighter::Think(uint16 Held, uint16 Pressed)
{
	// FUN_8004117C, in its order (the rest of his frame: LateStep; who comes when: FSD2ObjectPass)
	const USD2StateMotions& Mo = SD2::Motions();
	PadHeld = Held;
	PadPressed = Pressed;                                        // (kept for the winner screen's skip buttons)
	ExtraSteps = 0;                                              // W+0x1F8 (the cage climb's mash sets it)
	// not there (AC bit 0: the losers on the winner screen, FUN_800186A0; a man who comes later): he stays as he is, nobody sees him
	if (!(Flags & SD2Flags::Solid))
	{
		return;
	}
	UpdateSide();
	FinisherTimer = FMath::Max(0, FinisherTimer - 1);
	bAtRopes = ReachesRopes();                                   // +0x202: the referee and the holds read this one
	TurnToTarget();
	if (Runner.Var != SD2Variant::TakeOff)
	{
		Runner.Pose.RootScale = 0;                               // the take-off aim only stretches the take-off
	}
	// a standing strike (3000..3299, 0xF0A..0xF6D) at variant 0 and an item swing (0x5E8..0x5EB) turn to him on their first frames
	if (Runner.Sel == 0 && ((Runner.Var == 0 && (Mo.Moves.StandingStrikes.Has(Runner.Id) || Mo.Moves.GroundStrikes.Has(Runner.Id)))
		|| Mo.Carry.Swings.Has(Runner.Id)))
	{
		if (Runner.Frame < SD2::Fight().Times.StrikeTurns)
		{
			Flags |= SD2Flags::TurnToTarget;
		}
		else if (Runner.Frame == SD2::Fight().Times.StrikeTurns)
		{
			Flags &= ~SD2Flags::TurnToTarget;
		}
	}
	if (Decided && MatchRole == SD2Role::Beaten && Location == SD2Location::Ring)
	{
		PadHeld = PadPressed = 0;                                // beaten and still in the ring
	}
	SwitchTarget();
	StickDir = FSD2Locomotion::PadDirection(PadHeld);               // W+0x334, and the history +0x378..0x397
	for (int32 k = 31; k > 0; --k)
	{
		StickHist[k] = StickHist[k - 1];
	}
	StickHist[0] = (int8)StickDir;

	TickMotionLogic();

	ResolveTarget();
	UpdateRadius();
	// the motion steps 1 + W+0x1F8 times (the cage climb's mash), each followed by the bones and the spheres; a step that changed it ends
	// the loop. The bones stand on the anchor as it was BEFORE the track's own step of this frame (FUN_80020CF0)
	const int32 SteppedMotion = Runner.Id;
	for (int32 Step = 0; ; ++Step)
	{
		Runner.Tick(this);
		const FVector OldPelvis = BoneT[0];
		UpdateWorldBones();
		PelvisVel = BoneT[0] - OldPelvis;                        // FUN_8003BDC0
		UpdateSpheres();
		ApplyAnchorSteps();
		if (Step >= ExtraSteps || Runner.Id != SteppedMotion)
		{
			break;
		}
	}
	TurnHead();
	UpdateState();
	FramesPastEnd = (State == ESD2FighterState::Action || State == ESD2FighterState::Paired) && Runner.IsPastEnd() && Runner.Var != SD2Variant::Flies
		? FramesPastEnd + 1 : 0;
	if (FramesPastEnd > 30)
	{
		// a guard, not the game's: a motion that ended a second ago and that nothing follows
		Notify(TEXT("Stuck"), Runner.Id);
		BackToIdle();
	}
	if (MatchRole == SD2Role::Out)
	{
		BodyRadius = SphereR[0] = SphereR[1] = SphereR[2] = 0;   // out of the match: nobody bumps into him
	}
	TickRopeTracks();
	ResolveParts();
}

void FSD2Fighter::TurnHead()
{
	// FUN_8004117C, when the bones stand: on his feet, waiting on the apron or on the top of something (0x628) he looks at his opponent,
	// up or down to that man's pelvis, to the side only while he does not walk. The head's own matrix turns, so its hit volume does too
	const USD2StateMotions& Mo = SD2::Motions();
	if (!Opponent)
	{
		return;
	}
	const bool bWaiting = Mo.Apron.Waits.Has(Runner.Id);        // FUN_8003F390
	if (!IsOnHisFeet() && !bWaiting && Runner.Id != Mo.Table.Stands)
	{
		HeadYaw = HeadPitch = 0;
		return;
	}
	const FSD2HeadTurn& Turn = FSD2CombatData::Get().Tuning.HeadTurn;
	const bool bWalks = Mo.Feet.Walks.Has(Runner.Id);
	const int32 Pitch = FSD2Locomotion::RAtan2(Whole(Opponent->BoneT[0]).Y - Whole(BoneT[0]).Y, TargetDist);
	const int32 Way = (TargetAngle - Loco.Facing) & 0xFFF;
	const int32 Yaw = bWalks ? 0 : Way > 0x800 ? Way - 0x1000 : Way;
	HeadYaw = FSD2Locomotion::TurnToward((int16)HeadYaw, FMath::Clamp(Yaw, -Turn.Aside, Turn.Aside), Turn.Rate);
	HeadPitch = FSD2Locomotion::TurnToward((int16)HeadPitch, FMath::Clamp(Pitch, -Turn.UpAndDown, Turn.UpAndDown), Turn.Rate);
	LookWhereHeLooks();
}

void FSD2Fighter::LookWhereHeLooks()
{
	int32 SX, CX, SY, CY;
	SD2::SinCos(-HeadYaw, SX, CX);
	SD2::SinCos(HeadPitch, SY, CY);
	FSD2Mat3 Look;                                               // FUN_80023CF4: round the neck, then up
	Look.M[0] = CY;               Look.M[1] = 0;  Look.M[2] = SY;
	Look.M[3] = (SX * SY) >> 12;  Look.M[4] = CX; Look.M[5] = -((SX * CY) >> 12);
	Look.M[6] = -((CX * SY) >> 12); Look.M[7] = SX; Look.M[8] = (CX * CY) >> 12;
	BoneR[4] = FSD2MotionPose::Mul(BoneR[4], Look);
	Drawn.Locals[4] = FSD2MotionPose::Mul(Drawn.Locals[4], Look);
}

bool FSD2Fighter::TickSpecial()
{
	// FUN_8004E1EC: the finisher (moveset slot 3) fits the situation by its id range
	const USD2StateMotions& Mo = SD2::Motions();
	const FSD2SpecialRules& Rule = SD2::Fight().Special;
	bSpecialReady = false;
	FSD2Fighter* T = Opponent;
	if (!T || SpecialStock < 1 || T->Decided || !Moveset.IsValidIndex(3))
	{
		return false;
	}
	const int32 F = Move(ESD2MoveSlot::Finisher);
	const FVector Me = BodyCentre(), Him = T->BodyCentre();
	const int32 Dist = TargetDist;   // +0x322
	const int32 Rel = RelativeAngle(T->Loco.Facing, Him, Me);                           // where I am around him
	const bool bPressed = (PadPressed & SD2Pad::L1) != 0;
	auto Paired = [&]
	{
		FinisherTimer = Rule.FinisherShows;
		StartPaired(T, F);
		T->SpecialBurnWindow = Rule.TimeToCounter;
		if (const USD2MoveLibrary* Moves = USD2GameData::GetMoves(); const USD2MoveData* Move = Moves ? Moves->FindMove(F) : nullptr)
		{
			// FUN_8004E1EC asks for his body only: SD2's Rock throws a pad again that he has thrown before
			const bool bWearsIt = Extra != ESD2BodyExtra::ElbowPad || PartRule231 == PartLoad231 || SD2::HasOriginalFaults();
			ThrowsOff = Move->ThrowsOff.Wears != ESD2BodyExtra::None && Move->ThrowsOff.Wears == Extra && bWearsIt ? Move : nullptr;
		}
		return true;
	};
	if (!IsOnHisFeet())
	{
		// off the top turnbuckle: a dive on a man lying (or selling) in the ring
		if (!Mo.Corner.OnTop.Has(Runner.Id))
		{
			return false;
		}
		const int32 M = T->Runner.Id;
		if (!Mo.Moves.DivesOntoLyingMen.Has(F) || T->Location != SD2Location::Ring || !(Mo.Down.Lies.Has(M) || Mo.Down.Sells.Has(M)) || Dist < Rule.DiveFrom || Dist > Rule.DiveTo)
		{
			return false;
		}
		if (bPressed)
		{
			FinisherTimer = Rule.FinisherShows;
			StartPlain(F);
			T->SpecialBurnWindow = Rule.TimeToCounter;
			T->Divers.Add({ this, F });                          // FUN_800475B0: he stays down for it
			T->BaseFlags |= SD2Flags::HeldDown;
			return true;
		}
	}
	else if (const TArray<int32>& WholeRing = FSD2CombatData::Get().Tuning.WholeRingFinishers; WholeRing.Contains(F))
	{
		// one at a time, both in the ring, on a man lying face up, from his head end
		for (const FSD2Fighter* W : Everyone)
		{
			if (W && WholeRing.Contains(W->Runner.Id))
			{
				return false;
			}
		}
		if (Location != SD2Location::Ring || T->Location != SD2Location::Ring || Dist > Rule.Reach || T->Runner.Id != Mo.Down.OnHisBack || (uint32)(Rel - 0x481) >= 0x700)
		{
			return false;
		}
		if (bPressed)
		{
			return Paired();
		}
	}
	else if (Mo.Moves.HeadFinishers.Has(F) || Mo.Moves.LegFinishers.Has(F))
	{
		// a downed-man finisher: 0x173E.. from his head end, 0x17D4.. from his feet (FUN_8004E05C)
		const bool bHeadMove = Mo.Moves.HeadFinishers.Has(F);
		bool bAtHead = (uint32)(Rel - 0x481) < 0x700;
		if (!T->IsFaceUp())
		{
			bAtHead = !bAtHead;
		}
		if (Location != T->Location || Dist > Rule.Reach || (T->Runner.Id != Mo.Down.OnHisBack && T->Runner.Id != Mo.Down.OnHisFront) || (bAtHead ? !bHeadMove : !Mo.Moves.LegFinishers.Has(F)))
		{
			return false;
		}
		GroundGrabFaceUp = T->IsFaceUp() || T->Runner.Id == Mo.Corner.Sits;
		if (bPressed)
		{
			return Paired();
		}
	}
	else if (Mo.Moves.FrontFinishers.Has(F))
	{
		// on a dazed man (motion 3), face to face
		if (Location != T->Location || Dist > Rule.Reach || T->Runner.Id != Mo.Feet.Dazed || (uint32)(Rel - 0x300) < 0xA00)
		{
			return false;
		}
		if (bPressed)
		{
			return Paired();
		}
	}
	else
	{
		// on a dazed man from behind
		if (!Mo.Moves.RearFinishers.Has(F) || Location != T->Location || Dist > Rule.Reach || T->Runner.Id != Mo.Feet.Dazed || (uint32)(Rel - 0x501) > 0x5FE)
		{
			return false;
		}
		if (bPressed)
		{
			return Paired();
		}
	}
	bSpecialReady = true;                                            // FUN_8004E0D4: the corner icon flashes
	return false;
}

void FSD2Fighter::GainSpecial(int32 Dealt)
{
	// FUN_8004580C: only damage dealt fills the meter; the excess is lost
	const FSD2SpecialRules& Rule = SD2::Fight().Special;
	int32 G = ((Dealt * 100 / FMath::Max(1, Rule.Damage)) * SD2::Pick(Rule.Speeds, MeterSpeed)) >> 1;       // 0x8008C07C
	if (G == 0)
	{
		G = 1;
	}
	if (SpecialStock < SpecialMaxStock)
	{
		SpecialMeter += G;
		if (SpecialMeter >= Rule.Full)
		{
			SpecialMeter = 0;
			++SpecialStock;
			Notify(TEXT("SpecialStocked"), SpecialStock);
		}
	}
}

void FSD2Fighter::ApplyAnchorSteps()
{
	// root motion of an anchor track: Ry(facing) (x, 0, z) >> 2 per frame goes into the anchor (FUN_80020CF0)
	FSD2MotionPose& P = Runner.Pose;
	if (P.AnchorStepX != 0 || P.AnchorStepZ != 0)
	{
		int32 DX, DZ;
		RotateXZ(Loco.Facing, P.AnchorStepX, P.AnchorStepZ, DX, DZ);   // (a mirrored track's x is negated in its root keys)
		Loco.X += DX >> 2;
		Loco.Z += DZ >> 2;
	}
	P.AnchorStepX = P.AnchorStepZ = 0;
}

void FSD2Fighter::TickDamage()
{
	// FUN_800504F4, in the late step: one frame off the stun; any fresh d-pad / face button press is a small lottery for an instant
	// recovery (of the pad words the handler saw)
	const USD2StateMotions& Mo = SD2::Motions();
	if (!(Flags & SD2Flags::StunFrozen) && Stun > 0)
	{
		--Stun;
	}
	if (Stun > 0 && (PadPressed & 0xF0F0) && !((Runner.Id == Mo.Down.OnHisBack || Runner.Id == Mo.Down.OnHisFront) && Runner.Var == 1) && !(bWhipped && IsRunning()) && Rand() < SD2::Fight().Stun.ShakenOff)
	{
		Stun = 0;
	}
	// hurt parts creep back toward 0 (never above: a broken part stays broken)
	for (int32 k = 0; k < 4; ++k)
	{
		if (Hp[k] < 0 && Rand() < SD2::Fight().Health.CreepsBack)
		{
			++Hp[k];
		}
	}
}

// ------------------------------------------------------------------------------------------ special referee / multi-man
// (RE/special_referee_findings.md)

namespace
{
	/** 0x80080658[slot]: the match's wrestler in that slot (Everyone holds them in slot order, Index = slot) */
	FSD2Fighter* FighterInSlot(const TArray<FSD2Fighter*>& Everyone, int32 Slot)
	{
		for (FSD2Fighter* F : Everyone)
		{
			if (F && F->Index == Slot)
			{
				return F;
			}
		}
		return nullptr;
	}

	/** FUN_8003F948(id): the first slot in motion Id, -1 none */
	int32 SlotInMotion(const TArray<FSD2Fighter*>& Everyone, int32 Id)
	{
		for (int32 s = 0; s < 4; ++s)
		{
			const FSD2Fighter* F = FighterInSlot(Everyone, s);
			if (F && F->Runner.Id == Id)
			{
				return s;
			}
		}
		return -1;
	}
}

void FSD2Fighter::ResolveTarget()
{
	// FUN_8003EF80: W+0x324 &= 3 -> the wrestler there if he exists, is not me, is active (AC bit 0) and still in the match
	// (A6 != 5, and A6 != 4 unless I am out too); else the next slot, 5 tries, then no target (W+0x324 = my slot)
	for (int32 Tries = 0; ; ++Tries)
	{
		TargetSlot &= 3;
		FSD2Fighter* T = FighterInSlot(Everyone, TargetSlot);
		if (T && TargetSlot != Index && (T->Flags & SD2Flags::Solid) && T->MatchRole != SD2Role::Out && (T->MatchRole != SD2Role::Beaten || MatchRole == SD2Role::Beaten))
		{
			Opponent = T;
			break;
		}
		++TargetSlot;
		if (Tries + 1 > 4)
		{
			Opponent = nullptr;
			TargetSlot = Index;
			break;
		}
	}
	MeasureTarget();
}

void FSD2Fighter::TargetFirstEnemy()
{
	// FUN_80015FA0: W+0x328 / +0x31C = the first slot of another team, W+0x324 = its slot
	for (int32 s = 0; s < 4; ++s)
	{
		FSD2Fighter* F = FighterInSlot(Everyone, s);
		if (F && F->TeamId() != TeamId())
		{
			Opponent = Partner = F;
			TargetSlot = s;
			return;
		}
	}
}

void FSD2Fighter::EndRefereeCountOnHit()
{
	// FUN_80045CF0 / FUN_80049198 / FUN_8004CA5C / FUN_8004DBC8: a hit on a man counting (W+0x57C) -> FUN_8004EF00
	if (RefCounting != 0 && Referee)
	{
		Referee->EndCount();
	}
}

int32 FSD2Fighter::EvalGround()
{
	// FUN_80045938: location (from the body) and its ground height
	UpdateLocation();
	return GroundOf(Location);
}

void FSD2Fighter::NoteBodyBottom(const TArray<FSD2Sphere>& Body)
{
	// FUN_8001CC14 / FUN_8001CD30: each part's lowest point plus its radius, of all of them the lowest
	BodyBottom = -30000;
	for (const FSD2Sphere& S : Body)
	{
		BodyBottom = FMath::Max(BodyBottom, FMath::FloorToInt32(S.Center.Y + S.Radius));
	}
}

bool FSD2Fighter::IsAirborne() const
{
	const int32 G = GroundOf(Location);
	const FSD2FlightRules& Rule = SD2::Fight().Flight;
	return BoneT[0].Y < G - Rule.HipsInTheAir && BoneT[24].Y < G - Rule.FeetInTheAir && BoneT[30].Y < G - Rule.FeetInTheAir;
}

int32 FSD2Fighter::PickMoveShot()
{
	const FSD2MotionLibrary& Lib = FSD2MotionLibrary::Get();
	const int32 Id = Runner.Id, Var = Runner.Var;
	if (!Lib.Exists(Id, Var, 50) || (!bEntrance && Id >= SD2MotionNumber::FirstShow))
	{
		return -1;
	}
	if (!bEntrance && !bMatchOver)
	{
		// with the option on, when two men are there (not one who comes later) or in a tag match, not on the floor outside the ring,
		// and a move on somebody only between men who are both in the match. (In a double team one is not: SD2 never shows the shots it has for them)
		const bool bDoubleTeam = SD2::Motions().Moves.DoubleTeams.Has(Id) && !SD2::HasOriginalFaults();
		int32 There = 0;
		for (const FSD2Fighter* W : Everyone)
		{
			There += (W->Flags & SD2Flags::Solid) && W->ControlType != ESD2MatchRole::ComesLater ? 1 : 0;
		}
		if (!bCameraAngles || (There != 2 && !MatchRules().bTag) || Location == SD2Location::Ringside
			|| (Lib.Exists(Id, Var, 1) && !bDoubleTeam && (MatchRole != SD2Role::Legal || (Partner && Partner->MatchRole != SD2Role::Legal))))
		{
			return -1;
		}
	}
	int32 Shots[5], N = 0;
	for (int32 Sel = 50; Sel < 55; ++Sel)
	{
		if (Lib.Exists(Id, Var, Sel))
		{
			Shots[N++] = Sel;
		}
	}
	return Shots[Rand() % N];
}

void FSD2Fighter::StartTracks()
{
	// FUN_800472D4, only the attacker's track: the motion's pulls on the ropes (one task per track; a new variant's come on top, the old
	// ones run out on their own), then its cameras
	if (Runner.Sel != 0)
	{
		return;
	}
	// (in an entrance tracks 10 / 11 are lights; not from a dive off something else than the turnbuckle)
	if ((!bEntrance || OnStoryEvent) && !(Flags & SD2Flags::FromAHeight))
	{
		const FSD2MotionLibrary& Lib = FSD2MotionLibrary::Get();
		for (int32 Code = 10; Code <= 41; ++Code)
		{
			if ((Code <= 21 || Code >= 30) && Lib.Exists(Runner.Id, Runner.Var, Code))
			{
				FRopeTrack T;
				T.Id = Runner.Id;
				T.Var = Runner.Var;
				T.Code = Code;
				T.Corner = CornerIdx;
				T.Side = RopeSide;
				RopeTracks.Add(T);
			}
		}
	}
	if (OnStoryEvent)
	{
		return;                                                  // a scene has its own cameras
	}
	const int32 Shot = PickMoveShot();                           // (drawn whether a camera is there or not)
	if (OnMotionCamera)
	{
		OnMotionCamera(Runner.Id, Runner.Var, Shot);
	}
}

void FSD2Fighter::TickAlignTask()
{
	// FUN_8004972C / FUN_800494F4: the mover goes half way to the spot each frame and turns; the last frame
	// snaps. The reference turns toward the bearing at the same rate.
	FAlignTask& T = AlignTask;
	if (!T.Mover || !T.Anchor || T.Frames <= 0)
	{
		return;
	}
	FSD2Fighter& M = *T.Mover;
	FSD2Fighter& R = *T.Anchor;
	const int32 Bearing = (T.bFromAnchorFacing ? R.Loco.Facing : T.Bearing + T.DirOffset) & 0xFFF;
	int32 S, C;
	SD2::SinCos(Bearing, S, C);
	const int32 TX = R.Loco.X + ((S * T.Dist) >> 12);
	const int32 TZ = R.Loco.Z + ((C * T.Dist) >> 12);
	const int32 TF = (Bearing + T.FacingOffset) & 0xFFF;
	--T.Frames;
	if (T.Frames == 0)
	{
		M.Loco.X = TX;
		M.Loco.Z = TZ;
		M.Loco.Facing = (int16)TF;
		if (T.bTurnAnchor && !T.bFromAnchorFacing) R.Loco.Facing = (int16)Bearing;
		T.Mover = nullptr;
	}
	else
	{
		M.Loco.X = (M.Loco.X + TX) / 2;
		M.Loco.Z = (M.Loco.Z + TZ) / 2;
		M.Loco.Facing = FSD2Locomotion::TurnToward(M.Loco.Facing, TF, T.TurnRate);
		if (T.bTurnAnchor && !T.bFromAnchorFacing) R.Loco.Facing = FSD2Locomotion::TurnToward(R.Loco.Facing, Bearing, T.TurnRate);
	}
}

void FSD2Fighter::ResolveParts()
{
	for (int32 G = 0; G < 8; ++G)
	{
		if (PartAvailable[G] != 0 && !IsPartShown(G))
		{
			PartVariant[G] = PartVariant[G + 8];                  // written back, as the game does
		}
	}
}

bool FSD2Fighter::bSnapEntranceParts = true;

void FSD2Fighter::EnterStage(bool bOwnSize)
{
	// FUN_800B21A8 makes the men of an entrance anew: at the origin on a floor of height 0, with nobody to look at, every joint straight.
	// But in a team's own entrance they have the size the motions were made with
	bEntrance = true;
	Partner = this;
	Opponent = nullptr;
	RopeTracks.Reset();
	AlignTask = FAlignTask();
	Loco = FSD2Locomotion();
	AnchorY = 0;
	Location = SD2Location::Ring;
	BodyScale = bOwnSize ? BodyScale : 0x1000;
	Runner = FSD2MotionRunner();
	Runner.Pose.BodyScale = BodyScale;
	UpdateWorldBones();
	UpdateRadius();
	UpdateSpheres();
}

void FSD2Fighter::StartEntrancePart(int32 Id, int32 Track)
{
	PlayMotion(Id, 0, Track);
	Runner.Pose.bSnapNextKeys = bSnapEntranceParts;
}

void FSD2Fighter::EntranceThink()
{
	PadHeld = PadPressed = 0;
	Runner.Tick(this);
	const FVector OldPelvis = BoneT[0];
	UpdateWorldBones();
	PelvisVel = BoneT[0] - OldPelvis;
	UpdateSpheres();
	ApplyAnchorSteps();
	TickAlignTask();
	TickDivers();
	ResolveParts();
}

void FSD2Fighter::BeginStoryPart(int32 Id, int32 Track, const FIntVector& At, int32 Facing, bool bOnTheMat)
{
	// 800c7b50: the joints go on from where they are, only the place is another one
	PlayMotion(Id, 0, Track);
	Location = bOnTheMat ? SD2Location::Ring : SD2Location::Backstage;
	Loco.X = At.X;
	Loco.Z = At.Z;
	Loco.Facing = Facing;
	AnchorY = At.Y + (bOnTheMat ? SD2::MatY : 0);
	Runner.Pose.Step();
	UpdateWorldBones();
}

void FSD2Fighter::StoryThink()
{
	Runner.Tick(this);
	UpdateWorldBones();
	UpdateSpheres();
	TickRopeTracks();
}

bool FSD2Fighter::IsReactionTableId(int32 Id)
{
	return FSD2CombatData::Get().FindReaction(Id) != nullptr;
}

int32 FSD2Fighter::TouchParts(const TArray<FSD2Sphere>& Hurt, const TArray<FSD2Sphere>& Atk, FVector& OutContact)
{
	return FirstPartTouched(Hurt, Atk, OutContact);
}

bool FSD2Fighter::IsCarryMotion(int32 Id)
{
	const USD2StateMotions& Mo = SD2::Motions();
	return Mo.Carry.InHands.Has(Id);
}

bool FSD2Fighter::TryIQuitMic()
{
	// FUN_80046D3C (from FUN_80041958 while carrying, 0x5DE / 0x5DF..0x5E2): under C2 with the item of slot 0 (the
	// microphone) in my hands, Circle at my target (+0x328) when he is not linked to anything, not grappled, in the match
	// (A6 0), down (FUN_8003F14C / FUN_8003F1A4 / 2 / 0x15 with 0x2000 / 0x1EA), on my level and within 2000 (+0x322)
	const USD2StateMotions& Mo = SD2::Motions();
	FSD2Fighter* T = Opponent;
	if (!MatchRules().bIQuit || !T || !SlotProp || SlotProp->Slot != 0)
	{
		return false;
	}
	if (T->IsLinked() || (T->Flags & SD2Flags::Grappled) || T->MatchRole != SD2Role::Legal)
	{
		return false;
	}
	// where I stand round him (from his facing): his head end -> 0x3ED, his legs -> 0x451 (face down the other way)
	const FVector Me = BodyCentre(), Him = T->BodyCentre();
	const int32 Rel = RelativeAngle(T->Loco.Facing, Him, Me);
	bool bHead = (uint32)(Rel - 0x481) < 0x700;
	if (!T->IsFaceUp())
	{
		bHead = !bHead;
	}
	if (!(PadPressed & SD2Pad::Circle) || !T->IsGroundTarget() || T->Location != Location)
	{
		return false;
	}
	const int32 Dist = TargetDist;   // +0x322
	if (Dist > SD2::Fight().Reach.Microphone)
	{
		return false;
	}
	T->Stun = 0;
	GroundGrabFaceUp = T->IsFaceUp() || T->Runner.Id == Mo.Corner.Sits;   // +0x35C
	const int32 Id = bHead ? Mo.Holds.AsksAtHisHead : Mo.Holds.AsksAtHisLegs;
	Notify(TEXT("IQuitAsk"), Id);
	StartPaired(T, Id);
	return true;
}

bool FSD2Fighter::RoofEdgeThrow(const FSD2Fighter& V) const
{
	// 0x8004D0D4: in the frame of V's side (A4: his anchor's dominant side under C9) V's anchor is past -2200 (at the edge),
	// the attacker's anchor lies inward of his (bearing 0x681..0x97F) and V faces inward (his facing 0x681..0x97F)
	const int32 Side = FSD2Cell::DominantSide(V.Loco.X, V.Loco.Z);
	int32 VX, VZ, AX, AZ;
	FSD2RingSim::ToSideFrame(Side, V.Loco.X, V.Loco.Z, VX, VZ);
	FSD2RingSim::ToSideFrame(Side, Loco.X, Loco.Z, AX, AZ);
	if (VZ >= -SD2::Places().AtTheRopes)
	{
		return false;
	}
	const int32 B = (0x1C00 - FSD2Locomotion::RAtan2(AZ - VZ, AX - VX)) & 0xFFF;
	const int32 F = (V.Loco.Facing - Side * 0x400) & 0xFFF;
	return (uint32)(B - 0x681) < 0x2FF && (uint32)(F - 0x681) < 0x2FF && FSD2MotionLibrary::Get().Exists(SD2::Motions().Cell.ThrownOffTheRoof, 0, 1);
}

bool FSD2Fighter::TryRoofCrash()
{
	// FUN_800400A8 event 0x56, after the damage: on the cell roof, a standing grapple (5000..5199, 0x14B4..0x1517) whose
	// victim's body is within +-1299 of the roof centre (both axes), RAND() < 0x20: both anchors to (0, 0) facing 0, the
	// pair plays 0x68A (through the roof into the ring: attacker track 0, victim track 1); the roof breaks (DAT_80080E45 =
	// 1) and the hatch item drops into the ring (location 0, 0x5EC)
	const USD2StateMotions& Mo = SD2::Motions();
	FSD2Fighter* V = Partner;
	const int32 M = Runner.Id;
	if (Location != SD2Location::CellRoof || !V || !Mo.Moves.BreakTheRoof.Has(M))
	{
		return false;
	}
	const FIntVector C = Whole(V->BodyCentre());
	if ((uint32)(C.Z + 0x513) >= 0xA27 || (uint32)(C.X + 0x513) >= 0xA27 || Rand() >= SD2::Fight().Odds.RoofBreaks)
	{
		return false;
	}
	for (FSD2Fighter* F : { this, V })
	{
		++F->Placements;
		F->Loco.X = 0;
		F->Loco.Z = 0;
		F->Loco.Facing = 0;
		F->AlignTask = FAlignTask();
	}
	StartPaired(V, Mo.Cell.ThroughTheRoof);                                       // FUN_8003FEFC
	for (FSD2Fighter* F : { this, V })
	{
		// (the anchors stay at the centre: a motion-start rebase must not put them back under the pelvis; the victim's facing
		// is whatever the start's re-aim of a lying man made it, the recomp's 0x808)
		F->Loco.X = 0;
		F->Loco.Z = 0;
	}
	const bool bBroke = Cell && Cell->BreakRoof();
	Notify(TEXT("CellRoofCrash"), bBroke ? 1 : 0);
	return true;
}

int32 FSD2Fighter::NearestCorner() const
{
	return CornerIdx;
}

FSD2Fighter* FSD2Fighter::CornerOccupant(int32 Corner) const
{
	// FUN_80045564: the first wrestler in a corner motion (flag 0x20) in that quadrant
	for (FSD2Fighter* F : Everyone)
	{
		if (F && (F->Flags & SD2Flags::Corner) && F->CornerIdx == Corner)
		{
			return F;
		}
	}
	if (Everyone.Num() == 0)
	{
		for (const FSD2Fighter* F : { this, (const FSD2Fighter*)Opponent })
		{
			if (F && (F->Flags & SD2Flags::Corner) && F->CornerIdx == Corner)
			{
				return const_cast<FSD2Fighter*>(F);
			}
		}
	}
	return nullptr;
}

namespace
{
	/** the corner (0x8008668C), or its post: (x, z) that far out */
	FIntPoint CornerAt(int32 Corner, int32 Out)
	{
		return FIntPoint((Corner & 3) >= 2 ? Out : -Out, (Corner & 3) == 1 || (Corner & 3) == 2 ? Out : -Out);
	}
}

int32 FSD2Fighter::DistToCorner() const
{
	// FUN_80038C84 from the body centre
	const FIntVector C = Whole(BodyCentre());
	const FIntPoint P = CornerAt(CornerIdx, SD2::Places().Ropes);
	return SD2::Dist(P.X, P.Y, C.X, C.Z);
}

int32 FSD2Fighter::DistToPost() const
{
	// FUN_80038D50: the post
	const FIntVector C = Whole(BodyCentre());
	const FIntPoint P = CornerAt(CornerIdx, SD2::Places().Edge);
	return SD2::Dist(P.X, P.Y, C.X, C.Z);
}

int32 FSD2Fighter::AimAtCorner(int32 Corner, int32 X, int32 Z)
{
	// FUN_80038C3C: the facing that looks from (x, z) at corner point P[c]
	const FIntPoint P = CornerAt(Corner, SD2::Places().Ropes);
	return FSD2Locomotion::AngleToward(X, Z, P.X, P.Y);
}

void FSD2Fighter::TickRopeTracks()
{
	// FUN_80038DA0 / FUN_80038E50: each track keys a (down, inward) push that is held on the rope at
	// the wrestler's root, projected onto that rope
	if (!Ring || RopeTracks.Num() == 0)
	{
		return;
	}
	const FSD2MotionLibrary& Lib = FSD2MotionLibrary::Get();
	const int32 RX = FMath::RoundToInt(BodyCentre().X), RZ = FMath::RoundToInt(BodyCentre().Z);
	// a task dies once its wrestler leaves the motion it was made for, or its track has no frame left. In a scene (800bd9c0) only the track counts,
	// and not even that in the last part
	RopeTracks.RemoveAll([&](const FRopeTrack& T)
	{
		return (!OnStoryEvent && Runner.Id != T.Id) || (!bHoldsTheRopes && T.Frame >= Lib.NumFrames(T.Id, T.Var, T.Code));
	});
	for (FRopeTrack& T : RopeTracks)
	{
		int32 Len = 0;
		const uint8* C = Lib.GetFrame(T.Id, T.Var, T.Code, T.Frame, Len);
		++T.Frame;
		for (int32 P = 0; C && P < Len;)
		{
			const uint8 B = C[P];
			if (B & 0x80)
			{
				// commands: 01 f = go to frame f, 5A v = go on in variant v
				const int32 N = B & 0x7F;
				if (N >= 2 && P + 2 < Len && C[P + 1] == 0x01)
				{
					T.Frame = C[P + 2];
				}
				else if (N >= 2 && P + 2 < Len && C[P + 1] == 0x5A)
				{
					T.Var = C[P + 2];
					T.Frame = 0;
				}
				P += 1 + N;
			}
			else if ((B >> 6) == 0)
			{
				if (P + 3 > Len) break;
				T.StartA = T.CurA; T.StartB = T.CurB;
				T.TgtA = (int8)C[P + 1];
				T.TgtB = (int8)C[P + 2];
				T.Dur = (B & 0x3F) + 1;
				T.K = 0;
				P += 3;
			}
			else
			{
				if (P + 4 > Len) break;
				auto S11 = [](int32 V) { return (V & 0x400) ? V - 0x800 : V; };
				T.StartA = T.CurA; T.StartB = T.CurB;
				T.Dur = C[P + 1];
				T.TgtA = S11(((B & 7) << 8) | C[P + 2]);
				T.TgtB = S11((((B >> 3) & 7) << 8) | C[P + 3]);
				T.K = 0;
				P += 4;
			}
		}
		if (T.K < T.Dur)                                         // (the key's own frame still shows where it starts)
		{
			const int32 Part = (T.K << 12) / T.Dur;
			++T.K;
			T.CurA = T.StartA + (((T.TgtA - T.StartA) * Part) >> 12);
			T.CurB = T.StartB + (((T.TgtB - T.StartB) * Part) >> 12);
		}
		else
		{
			T.CurA = T.TgtA;
			T.CurB = T.TgtB;
		}

		if (T.Code <= 21)
		{
			const int32 Side = (T.Side + (T.Code - 10) / 3) & 3;
			int32 Along, LZ;
			FSD2RingSim::ToSideFrame(Side, RX, RZ, Along, LZ);
			Ring->Excite(Side, (T.Code - 10) % 3, Along, T.CurA, T.CurB);
		}
		else
		{
			Ring->ExciteTurnbuckle((T.Corner + (T.Code - 30) / 3) & 3, (T.Code - 30) % 3, T.CurA);
		}
	}
}

void FSD2Fighter::SnapToRopes(int32 Mode)
{
	// event 0x54 (FUN_8003AC64): the anchor goes on a line of side RopeSide (in that side's frame) with a set facing; the root
	// offset starts and ends where the body is, seen from there, so the body itself does not move
	//   0/1 rope line facing the rope / the ring centre, 2/3 floor beside the ring facing out / in,
	//   4/5 the corner's point facing the post / the ring, 6/7 further out, 8/9 rope line beside the corner
	if (IsBackstage() || (uint32)Mode > 9)
	{
		return;                                                  // no ring there
	}
	const FSD2RingPlaces& Places = SD2::Places();
	int32 Quarter = RopeSide & 3, LX, LZ, Turn = (Mode & 1) ? 0x800 : 0;
	if (Mode == 4 || Mode == 5)
	{
		if (Flags & SD2Flags::FromAHeight)
		{
			return;
		}
		Quarter = CornerIdx & 3;
		LX = LZ = -Places.Ropes;
		Turn += 0x200;
	}
	else
	{
		FSD2RingSim::ToSideFrame(Quarter, Loco.X, Loco.Z, LX, LZ);
		LZ = -SD2::Pick(Places.Lines, Mode == 2 || Mode == 3 ? 1 : Mode == 6 || Mode == 7 ? 2 : 0);
		if (Mode >= 8)
		{
			LX = CornerIdx == Quarter ? -Places.LineBeside : Places.LineBeside;            // the corner he is nearest to
		}
	}
	FSD2RingSim::ToSideFrame((4 - Quarter) & 3, LX, LZ, Loco.X, Loco.Z);
	Loco.Facing = WrapAngle(Quarter * 0x400 + Turn);

	FSD2MotionPose& P = Runner.Pose;
	const FIntVector W = Whole(BoneT[0]);
	int32 RootX, RootZ;
	RotateXZ(-Loco.Facing, W.X - Loco.X, W.Z - Loco.Z, RootX, RootZ);
	P.Root.X = P.RootStart.X = P.RootTarget.X = RootX;
	P.Root.Z = P.RootStart.Z = P.RootTarget.Z = RootZ;
}

void FSD2Fighter::UpdateWorldBones()
{
	const FSD2MotionPose& P = Runner.Pose;
	P.WorldBones(BoneOffsets, Base(), Loco.Facing, BoneR, BoneT);
	Drawn.Base = Base();
	Drawn.Facing = Loco.Facing;
	for (int32 b = 0; b < 32; ++b)
	{
		Drawn.Locals[b] = P.Locals[b];
	}
	Drawn.Root = P.GameRoot();
	Drawn.Motion = Runner.Id;
	Drawn.MotionStarts = MotionStarts;
	Drawn.Placements = Placements;
}

void FSD2Fighter::UpdateRadius()
{
	// FUN_8004117C, before the motion step: big men are wider, a man attacking (or running) is slimmer
	const USD2StateMotions& Mo = SD2::Motions();
	const int32 Id = Runner.Id;
	const FSD2BodyRules& Rule = SD2::Fight().Body;
	int32 R = Rule.Usual;
	if (Flags & SD2Flags::SmallBody) R = Rule.Small;
	if (Mo.Ropes.Hanging.Has(Id)) R = Rule.Hanging;
	if (BodyScale > 0x1000) R = (R * ((BodyScale + 0x3000) >> 2)) >> 12;
	if (Id == Mo.Run.TripsOverHim) R = Rule.Tripping;
	if (Flags & SD2Flags::Attacking) R = Rule.Striking;
	BodyRadius = SphereR[0] = R;
	SphereR[1] = R - 10;
	SphereR[2] = R - Rule.LegsLess;
}

void FSD2Fighter::UpdateSpheres()
{
	// FUN_80048588, whole units: three body spheres from the bones; the first is the body centre (+0x132)
	const FIntVector B0 = Whole(BoneT[0]), B2 = Whole(BoneT[2]), B3 = Whole(BoneT[3]), B4 = Whole(BoneT[4]), B21 = Whole(BoneT[21]),
		B27 = Whole(BoneT[27]);
	auto Mean = [](const FIntVector& S, int32 N) { return FVector((double)(S.X / N), (double)(S.Y / N), (double)(S.Z / N)); };
	Spheres[0] = Mean(B0 * 2 + B4 + B21 + B27, 5);
	Spheres[1] = Mean(B2 * 2 + B3, 3);
	Spheres[2] = Mean(B0 + B21 * 2 + B27 * 2, 5);
	Centre = Spheres[0];
	NumSpheres = 3;

	// the thing he carries or swings needs room too
	const FSD2Prop* I = SlotProp;
	if (!I || !IsLinkedTo(I) || Runner.Var != I->Class || !SD2::Motions().Carry.InTheWay.Has(Runner.Id))
	{
		return;
	}
	const TArray<FSD2CarryBall>& Balls = I->Rules.CarryBalls;
	for (int32 k = 0; k < FMath::Min(Balls.Num(), 2); ++k)
	{
		FVector P = FSD2MotionPose::MulPoint(I->ModelR, I->ModelT, Balls[k].At);
		if (Balls[k].Height != 0)
		{
			P.Y = Balls[k].Height;
		}
		Spheres[k == 0 ? 3 : 2] = P;
	}
	if (Balls.Num() > 0)
	{
		SphereR[3] = Balls[0].Radius;
		NumSpheres = 4;
	}
}

uint8 FSD2Fighter::LocationFor(int32 Id, int32 Var) const
{
	// FUN_80045938 from the body centre: in the ring (incl. the apron), on the cell roof, on the floor or backstage
	const USD2StateMotions& Mo = SD2::Motions();
	const FVector C = BodyCentre();
	if (IsBackstage())
	{
		return FloorLocationAt(C.X, C.Z);
	}
	const bool bMat = FMath::Max(FMath::Abs(C.X), FMath::Abs(C.Z)) <= SD2::Places().Edge || Mo.Ropes.StillInTheRing.Has(Id);
	return (Id == Mo.Feet.Reaches && Var == 1) ? 1 : bMat ? RingOrRoof() : 1;
}

void FSD2Fighter::UpdateLocation()
{
	// only the state changes here; the anchor height moves with events 4F, rebases and falls
	Location = LocationFor(Runner.Id, Runner.Var);
}

void FSD2Fighter::UpdateSide()
{
	// FUN_8004117C's head: +0x1F9 the corner he is in, +0xA4 the nearest ropes unless he works a particular rope
	if (bMatchOver)
	{
		return;
	}
	const FVector C = BodyCentre();
	CornerIdx = C.X < 1.0 ? (C.Z > 0 ? 1 : 0) : (C.Z > 0 ? 2 : 3);
	if (!(Flags & (SD2Flags::RopePass | SD2Flags::NoBoundary)))
	{
		RopeSide = FSD2RingSim::NearestSide(FMath::RoundToInt(C.X), FMath::RoundToInt(C.Z));
	}
}

bool FSD2Fighter::IsBackstage() const
{
	return Arena && Arena->IsBackstage();
}

uint8 FSD2Fighter::FloorLocationAt(double X, double Z) const
{
	return IsBackstage() ? Arena->BackstageLocation(X, Z) : 1;
}

int32 FSD2Fighter::GroundOf(uint8 InLocation) const
{
	return InLocation == SD2Location::CellRoof ? FSD2Cell::RoofY : FloorAt(InLocation);
}

uint8 FSD2Fighter::RingOrRoof() const
{
	// FUN_80045938 inside the ring box: with C9 a pelvis above -4300 (-0x10CC) is on the cell roof (10, ground -4700)
	return (MatchRules().bCell && BoneT[0].Y < FSD2Cell::RoofPelvisY) ? 10 : 0;
}

void FSD2Fighter::CommitRoot()
{
	// FUN_8003BB74: the anchor goes under the pelvis of the last evaluated pose (not anchor + root: an event
	// that moved the anchor since, like the authored 52 at the end of a dive's landing, is undone), the root
	// offset restarts from zero
	Loco.X = FMath::RoundToInt(BoneT[0].X);
	Loco.Z = FMath::RoundToInt(BoneT[0].Z);
	Runner.Pose.CommitRootXZ();
}

void FSD2Fighter::RebaseState()
{
	// FUN_800489A0: location from the body, anchor under the root on its ground
	Location = LocationFor(Runner.Id, Runner.Var);
	RebaseTo(GroundOf(Location));
}

void FSD2Fighter::GroundAnchor()
{
	// FUN_80045AD8: anchor y = the ground of the location byte as it stands (mat -1200 / floor 0 / ...), nothing else
	AnchorY = GroundOf(Location);
}

void FSD2Fighter::TickDivers()
{
	// FUN_80047680, after the body push: over when the diver does something else or this man is beaten
	for (int32 i = 0; i < Divers.Num(); ++i)
	{
		BaseFlags |= SD2Flags::HeldDown;
		if (Divers[i].Man->Runner.Id != Divers[i].Finisher || Decided)
		{
			BaseFlags &= ~SD2Flags::HeldDown;
			Divers.RemoveAt(i--);
		}
	}
}

void FSD2Fighter::TurnBase(int32 Delta)
{
	// FUN_8003AE90: the facing turns and the root joint turns back, so the body does not move
	Loco.Facing = WrapAngle(Loco.Facing + Delta);
	Runner.Pose.RotateRootY(-Delta);
}

void FSD2Fighter::Rebase(int32 X, int32 Y, int32 Z, int32 FacingDelta)
{
	// events 0x52 / 0x4F: anchor += Ry(facing) (x, z) (+ y for 0x4F, the drops / climbs through the ropes); the root offset restarts
	// from zero (y compensated); facing += delta
	int32 DX, DZ;
	RotateXZ(Loco.Facing, X, Z, DX, DZ);
	Loco.X += DX;
	Loco.Z += DZ;
	if (Y != 0)
	{
		AnchorY += Y;
		Runner.Pose.ShiftRootY(-Y);
	}
	Runner.Pose.CommitRootXZ();
	TurnBase(FacingDelta);
}

bool FSD2Fighter::Align(int32 Mode)
{
	// event 0x5C (FUN_800489DC): the wrestler whose track carries the event eases into a fixed spot
	// relative to the partner (the reference), who turns to face along the bearing; mode 4 is the other
	// way round. Most modes first put the partner's anchor under his pelvis on this wrestler's ground
	FSD2Fighter* P = Partner;
	if (!P)
	{
		return false;
	}
	auto ShareGround = [&]
	{
		P->RebaseTo(AnchorY);
		P->Location = Location;
	};

	// FUN_80049624: 8 frames, both turn at 0xC0
	FAlignTask T;
	T.Mover = this;
	T.Anchor = P;
	T.FacingOffset = 0x800;
	T.Dist = -1500;
	T.Frames = 8;
	// FUN_8004945C: 4 frames, in front of him or behind him by his facing, which stays; the mover turns at 0x100
	auto ByHisFacing = [&T](int32 Dist, int32 FacingOffset)
	{
		T.bFromAnchorFacing = true;
		T.bTurnAnchor = false;
		T.TurnRate = 0x100;
		T.Frames = 4;
		T.Dist = Dist;
		T.FacingOffset = FacingOffset;
	};
	switch (Mode)
	{
	case 0:    RebaseState(); ShareGround(); break;
	case 1:    RebaseState(); ShareGround(); T.DirOffset = 0x800; T.FacingOffset = 0; T.Dist = 1000; break;
	case 2:    RebaseState(); ShareGround(); T.Dist = -1000; break;
	case 4:    RebaseState(); ShareGround(); T.Mover = P; T.Anchor = this; T.Dist = -1499; break;
	case 5:    RebaseState(); ShareGround(); ByHisFacing(0, 0); break;                // the dives' cover (0x534): both share one anchor
	case 6:    P->Location = Location; ByHisFacing(-1500, 0x800); break;
	case 0x14: T.bFromAnchorFacing = true; break;
	case 0x15: T.bFromAnchorFacing = true; T.FacingOffset = 0; T.Dist = 1500; break;
	case 0x1E: P->CommitRoot(); ByHisFacing(0, 0); break;                             // onto his spot on the table
	case 0xA: case 0xB: case 0xC: case 0xD:
	{
		// downed grabs: 1500 behind (A, D: same facing) or in front of the lying man (B, C: facing him); A and B only for a man
		// lying face up, C and D face down
		ShareGround();
		if ((Mode <= 0xB) != GroundGrabFaceUp)
		{
			// he's lying the other way round: turn him over first (rolled up from behind / in front, or turned
			// face down), then the move restarts at the turn-over's frame 18 (TickTurnOver)
			const USD2StateMotions& Mo = SD2::Motions();
			TurnOverMove = Runner.Id;
			StartPaired(P, Mode <= 0xB ? Mo.Holds.OntoHisBack[Mode - 0xA] : Mo.Holds.OntoHisFront[Mode - 0xC], 0);
			if (SlotProp && (TurnOverMove == Mo.Holds.AsksAtHisHead || TurnOverMove == Mo.Holds.AsksAtHisLegs))
			{
				Link(*SlotProp);                                 // the microphone comes along
				P->Link(*SlotProp);
			}
			Notify(TEXT("TurnOver"), TurnOverMove);
			return true;
		}
		const bool bInFront = Mode == 0xB || Mode == 0xC;
		ByHisFacing(bInFront ? -1500 : 1500, bInFront ? 0x800 : 0);
		break;
	}
	case 0xF: case 0x10:
	{
		// fixed finisher positions: both anchors are set on the mat at fixed ring spots so the
		// move's run lines up with the ropes (0xF: the People's Elbow, the attacker at z +750 and the man at
		// z -750, both facing -z toward the -z ropes, rope side 0; 0x10: both at x 1500 / 0, z -1500 facing +x)
		auto Place = [](FSD2Fighter& F, int32 X, int32 Z, int32 Facing)
		{
			++F.Placements;
			F.Loco.X = X;
			F.Loco.Z = Z;
			F.Loco.Facing = (int16)Facing;
			F.AnchorY = SD2::MatY;
		};
		RopeSide = 0;
		if (Mode == 0xF)
		{
			Place(*this, 0, 750, 0);
			Place(*P, 0, -750, 0);
		}
		else
		{
			Place(*this, 1500, -1500, 0x400);
			Place(*P, 0, -1500, 0x400);
		}
		Notify(TEXT("FinisherPlace"), Mode);
		return false;
	}
	case 8: case 9:
	{
		// pulled to the ropes from the floor: back on the mat, level with the man outside, on the rope line
		RebaseTo(SD2::MatY);
		int32 PX, PZ, OX, OZ;
		FSD2RingSim::ToSideFrame(RopeSide, P->Loco.X, P->Loco.Z, PX, PZ);
		FSD2RingSim::ToSideFrame(RopeSide, Loco.X, Loco.Z, OX, OZ);
		FSD2RingSim::ToSideFrame((4 - RopeSide) & 3, PX, OZ, Loco.X, Loco.Z);
		SnapToRopes(Mode == 8 ? 0 : 1);
		return false;
	}
	default:   return false;
	}
	const FVector A = T.Anchor->BodyCentre(), M = T.Mover->BodyCentre();
	T.Bearing = FSD2Locomotion::AngleToward(FMath::RoundToInt(A.X), FMath::RoundToInt(A.Z), FMath::RoundToInt(M.X), FMath::RoundToInt(M.Z));
	AlignTask = T;
	return false;
}

bool FSD2Fighter::HandleMotionEvents(const uint8* R, int32 L)
{
	const USD2StateMotions& Mo = SD2::Motions();
	int32 P = 0;
	while (P < L)
	{
		const uint8 Op = R[P];
		auto Need = [&](int32 N) { return P + N <= L; };

		if (OnStoryEvent && OnStoryEvent(R + P))
		{
			P += EventLength(Op);
			continue;
		}
		if (Op >= 0xC0)
		{
			const FSD2SoundCue Heard = USD2SoundBank::Get().OfMotion(Op - 0xC0, Location);
			PlaySound(Heard);
			Notify(TEXT("Sound"), Heard.Sound);
			P += 1;
			continue;
		}
		if (Op >= 0xB1 && Op <= 0xB8)
		{
			// FUN_8003AF0C: group (Op - 0xB1) back to its default; B7 / B8 default to 0xC for some wrestlers, group 6
			// to 0xB for others
			const int32 G = Op - 0xB1;
			uint8 V = 0;
			if (PartRule230 != 0 && (G == 6 || G == 7)) V = 0xC;
			if (PartRule231 == 2 && G == 6) V = 0xB;
			PartVariant[G + 8] = PartVariant[G];
			PartVariant[G] = V;
			++PartChanges;
			Notify(TEXT("PartVariant"), (G << 8) | V);
			P += 1;
			continue;
		}

		switch (Op)
		{
		// ---- flow: these restart the frame fetch (handler returns 0)
		case 0x01:
			if (!Need(2)) return true;
			Runner.Frame = R[P + 1];
			return false;
		case 0x0A:
			if (!Need(3)) return true;
			Runner.Frame = R[P + 1] | (R[P + 2] << 8);
			return false;
		case 0x02:
			if (!Need(3)) return true;
			PlayMotion(R[P + 1], 0, 0, R[P + 2]);
			return false;
		case 0x03:
		case 0x31:
			if (!Need(3)) return true;
			PlayMotion(ReadU16(R + P + 1));
			return false;
		case 0x30:
			if (!Need(2)) return true;
			PlayMotion(R[P + 1]);
			return false;
		case 0x32:
			if (!Need(4)) return true;
			PlayMotion(ReadU16(R + P + 1), R[P + 3]);
			return false;
		case 0x33:
			if (!Need(5)) return true;
			PlayMotion(ReadU16(R + P + 1), R[P + 3], R[P + 4]);
			return false;
		case 0x34:
			Runner.Var += 1;
			Runner.Frame = 0;
			StartMotion();
			return false;
		case 0x53:
			if (!Need(3)) return true;
			PlayMotion(R[P + 1], 0, R[P + 2], R[P + 2]);
			return false;
		case 0x5A:
			if (!Need(2)) return true;
			Runner.Var = R[P + 1];
			Runner.Frame = 0;
			StartMotion();
			return false;
		case 0x42:
			if (!Need(2)) return true;
			if (Opponent && R[P + 1] > 0)
			{
				// take-off aim (FUN_800400A8): stretch the jump's root motion to reach the opponent
				const FIntVector Him = Whole(Opponent->BoneT[0]);
				Runner.Pose.RootScale = FMath::Clamp((int16)((SD2::Dist(Loco.X, Loco.Z, Him.X, Him.Z) << 12) / (R[P + 1] * 100)), 0x800, 0x1400);
			}
			P += 2;
			break;
		case 0x58:
		case 0x59:
			if (bEntrance)
			{
				PlayMotion(Mo.Down.OnHisBack);                                   // the entrance bank's short default clip
				return false;
			}
			BackToIdle();
			if (Op == 0x59)
			{
				Runner.Frame = 0;
			}
			return false;
		case 0x6E:
			if (!Need(3)) return true;
			Runner.Id = ReadU16(R + P + 1);
			Runner.Frame = 0;
			if (Partner)
			{
				Partner->Runner.Id = Runner.Id;
				Partner->Runner.Frame = 0;
			}
			return false;

		// ---- placement
		case 0x52:
			if (!Need(6)) return true;
			// FUN_8003B4E8: a mirrored motion negates the x and the turn
			Rebase(Runner.Pose.bMirror ? -ReadS16(R + P + 1) : ReadS16(R + P + 1), 0, ReadS16(R + P + 3),
				Runner.Pose.bMirror ? -(R[P + 5] * 16) : R[P + 5] * 16);
			Notify(TEXT("Rebase"));
			P += 6;
			break;
		case 0x4F:
		{
			if (!Need(8)) return true;
			// commit root motion including height (drops to the floor / climbs to the mat), then
			// re-evaluate the location and settle on its ground when close
			const int32 RX = ReadS16(R + P + 1);
			Rebase(Runner.Pose.bMirror ? -RX : RX, ReadS16(R + P + 3), ReadS16(R + P + 5), Runner.Pose.bMirror ? -(R[P + 7] * 16) : R[P + 7] * 16);
			const int32 Ground = EvalGround();                   // (from the body centre of the last frame)
			CheckThrownOut();
			if (FMath::Abs(AnchorY - Ground) < 100)
			{
				AnchorY = Ground;
			}
			P += 8;
			break;
		}
		case 0x00:
			CommitRoot();
			P += 1;
			break;
		case 0x09:
			if (!Need(2)) return true;
			CommitRoot();
			TurnBase(R[P + 1] << 4);
			P += 2;
			break;
		case 0x5C:
			if (!Need(2)) return true;
			Notify(TEXT("Align"), R[P + 1]);
			if (Align(R[P + 1]))
			{
				return false;                                // restarted as a turn-over
			}
			P += 2;
			break;

		// ---- attack window / damage / stun
		case 0x57:
			if (!Need(2)) return true;
			AttackMask = R[P + 1];
			Flags |= SD2Flags::Attacking;
			Touched.Clear();
			Notify(TEXT("AttackBegin"), AttackMask);
			P += 2;
			break;
		case 0x5E:
			Flags &= ~(SD2Flags::Attacking | 0x2u | SD2Flags::SmallBody);
			Touched.Clear();
			Notify(TEXT("AttackEnd"));
			P += 1;
			break;
		case 0x56:
			// FUN_80049198(W, partner); a solo motion (crashing into a wall / the steps) damages the wrestler himself. In a double team it can
			// stand in the track of one of the other two: the partner of both is the man whose move it is, and he hurts his victim (in SD2 they hurt him)
			if (Runner.Sel != 0 && Partner && Partner->Partner && SD2::Motions().Moves.DoubleTeams.Has(Runner.Id) && !SD2::HasOriginalFaults())
			{
				Partner->GrappleDamage(*Partner->Partner);
			}
			else
			{
				GrappleDamage(Partner ? *Partner : *this);
			}
			Notify(TEXT("GrappleDamage"), Attr.Id);
			if (TryRoofCrash())
			{
				return false;                                    // FUN_800400A8 returns 0: the pair restarted as 0x68A
			}
			P += 1;
			break;
		case 0x5F:
			if (!Need(2)) return true;
			Stun += R[P + 1];
			Notify(TEXT("StunAdded"), R[P + 1]);
			P += 2;
			break;

		// ---- ring
		case 0x60: case 0x61: case 0x62: case 0x63:
			if (Ring && InRing())
			{
				Ring->MatImpact(Op - 0x60);                  // FUN_800396B8: mat bounce, big ones pluck the ropes
			}
			if (Location == SD2Location::CellRoof && Cell)
			{
				Cell->ShakeRoof();                           // FUN_80034174: the cell roof shakes (40 ticks)
			}
			Notify(TEXT("MatImpact"), Op - 0x60);
			P += 1;
			break;
		case 0x54:
			if (!Need(2)) return true;
			SnapToRopes(R[P + 1]);
			Notify(TEXT("Snap"), R[P + 1]);
			P += 2;
			break;
		case 0x50:
			if (!Need(2)) return true;
			Flags &= ~(1u << (R[P + 1] & 31));
			if (R[P + 1] == 0x10)
			{
				Unlink();                                        // from his partner, from the thing in his hands
			}
			P += 2;
			break;
		case 0x51:
			if (!Need(2)) return true;
			Flags |= 1u << (R[P + 1] & 31);
			if (R[P + 1] == 0x1A || R[P + 1] == 0x19)
			{
				// FUN_8003B0AC: 51 1A sets +0x114 bit 1 (bit 4 off), 51 19 sets bits 1 and 4 - either way bit 1 is on, so the
				// root height keys play unscaled (FUN_800204B4) until the next motion start
				Runner.Pose.bRootYUnscaled = true;
			}
			P += 2;
			break;

		// ---- recognised, no effect in this port yet
		case 0x64: case 0x65: case 0x66: case 0x67:
			if (bEntrance)
			{
				if (OnEntranceEvent) OnEntranceEvent(Op, Op - 0x64);   // flashes on the wrestler (FUN_800B4BB8)
			}
			else if (Ring)
			{
				Ring->CameraFlash(Op - 0x64);                // the crowd's camera flashes
			}
			Notify(TEXT("CameraFlash"), Op - 0x64);
			P += 1;
			break;
		case 0x69:
			// Mankind's Mr. Socko on / off
			if (PartRule230)
			{
				PartRule230 = 0;
			}
			else
			{
				PartRule230 = 1;
				PartRule231 = 10;
			}
			++PartChanges;
			P += 1;
			break;
		case 0x6A:
			// The Rock throws his elbow pad (People's Elbow): his right arm stays bare from now on
			if (PartRule231 == 1)
			{
				PartRule231 = 2;
			}
			P += 1;
			break;
		case 0x6D:
			Flags |= SD2Flags::StrikesOn;                               // FUN_8001D0EC
			P += 1;
			break;
		case 0x0E: case 0x68:
			P += 1;
			break;
		case 0xB0:
		{
			// FUN_8003CB78: B0 xy -> group y, variant from the table @0x80086BB8 by x (6: face 8 only for one head
			// model); the sock (group 7 = 0xC), the thrown pad (group 6 = 0xB) and a CAW's claw (3 -> 0) override
			if (!Need(2)) return true;
			static const uint8 Table[16] = { 0, 1, 2, 3, 4, 6, 0, 5, 5, 7, 8, 0, 47, 69, 68, 49 };
			const int32 G = R[P + 1] & 0xF;
			const int32 X = R[P + 1] >> 4;
			uint8 V = X == 6 ? (bPartB06Gives8 ? 8 : 0) : Table[X];
			if (PartRule230 && G == 7) V = 0xC;
			if (PartRule231 == 2 && G == 6) V = 0xB;
			if ((G == 5 || G == 7) && PartRule234 && V == 3) V = 0;
			if (G < 8)
			{
				PartVariant[G + 8] = PartVariant[G];
				PartVariant[G] = V;
			}
			++PartChanges;
			Notify(TEXT("PartVariant"), (G << 8) | V);
			P += 2;
			break;
		}
		case 0x1B: case 0x1C: case 0x26:
			if (!Need(2)) return true;
			if (bEntrance && OnEntranceEvent)
			{
				OnEntranceEvent(Op, R[P + 1]);
			}
			P += 2;
			break;
		case 0x06: case 0x17:
		case 0x5B:
			P += 2;
			break;
		case 0x0D: case 0x21:
			P += 3;
			break;
		case 0x14: case 0x15: case 0x18: case 0x1E: case 0x27:
			P += 4;
			break;
		case 0x19: case 0x1F: case 0x55:
			P += 5;
			break;
		case 0x13: case 0x1A:
			P += 6;
			break;
		default:
			return true;                                   // unknown record: skip the rest of it
		}
	}
	return true;
}

void FSD2Fighter::DebugPlace(int32 X, int32 Z, int32 Facing, bool bOnTop)
{
	++Placements;
	Runner.Pose.CommitRootXZ();
	Loco.X = X;
	Loco.Z = Z;
	Loco.Facing = (int16)(Facing & 0xFFF);
	AnchorY = SD2::MatY;                                         // (off the cell roof: the place is the ring / the floor)
	UpdateWorldBones();
	UpdateSpheres();
	UpdateLocation();
	const int32 Y = bOnTop ? SD2::MatY - 1000 : GroundOf(Location);
	AnchorY = Y;                                                 // the body stands on the new ground
	AlignTask = FAlignTask();
	UpdateWorldBones();
	UpdateSpheres();
	UpdateLocation();
	UpdateSide();
	bAtRopes = ReachesRopes();
	MeasureTarget();
	if (Opponent && Opponent->Opponent == this)
	{
		Opponent->MeasureTarget();                               // he looks at the new place too
	}
}

void FSD2Fighter::PutAt(const FIntVector& At, int32 InFacing)
{
	++Placements;
	Loco.X = At.X;
	AnchorY = At.Y;
	Loco.Z = At.Z;
	Loco.Facing = (int16)(InFacing & 0xFFF);
	// FUN_80048588: his motion goes one step on, and one that moves his anchor takes him along; then his hips are the anchor, upright
	Runner.Pose.Step();
	UpdateWorldBones();
	UpdateSpheres();
	ApplyAnchorSteps();
	const SD2::FFixedMatrix Upright = SD2::RotMatrixXYZ(0, Loco.Facing, 0);
	for (int32 i = 0; i < 9; ++i)
	{
		BoneR[0].M[i] = Upright.R[i / 3][i % 3];
	}
	BoneT[0] = FVector(Loco.X, AnchorY, Loco.Z);
	if (MatchRole != SD2Role::Legal && ControlType != ESD2MatchRole::Referee)
	{
		Flags &= ~SD2Flags::Solid;
		BaseFlags &= ~SD2Flags::Solid;
	}
}

void FSD2Fighter::DebugPlaceRoof(int32 X, int32 Z, int32 Facing)
{
	// testing: standing on the cell roof (location 10, ground -4700)
	DebugPlace(X, Z, Facing);
	AnchorY = FSD2Cell::RoofY;
	Location = SD2Location::CellRoof;
	UpdateWorldBones();
	UpdateSpheres();
	UpdateLocation();
	UpdateSide();
	MeasureTarget();
}

FString FSD2Fighter::DebugString() const
{
	static const TCHAR* States[] = { TEXT("Free"), TEXT("Block"), TEXT("Action"), TEXT("Paired"), TEXT("Down") };
	return FString::Printf(TEXT("%s mot=%x/%d/%d f=%d x=%d z=%d y=%d loc=%d face=%d root=(%.0f,%.0f) hits=%d grabs=%d stun=%d"),
		States[(int32)State], Runner.Id, Runner.Var, Runner.Sel, Runner.Frame, Loco.X, Loco.Z, AnchorY, Location, Loco.Facing,
		RootWorld().X, RootWorld().Z, HitsLanded, GrapplesLanded, Stun);
}
