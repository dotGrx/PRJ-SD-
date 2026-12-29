// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

/**
 *  FUN_80041E10, the state machine of a wrestler: what he does in the motion he is in, once a frame before the motion steps. One
 *  function per group of motions; a group answers true when the frame is dealt with. The order is the game's.
 *  Starting a motion: StartPlain (FUN_8003FD78, a motion of his own), React (FUN_8003FDB0, keeps +0x31C), StartPaired (FUN_8003FF1C).
 *  Runner.Var / Runner.Frame written directly = the game changes them in place, nothing starts.
 */

#include "SD2/Arena/SD2Arena.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Wrestler/SD2FighterMath.h"
#include "SD2/Core/SD2Rng.h"
#include "SD2/Arena/SD2Prop.h"
#include "SD2/Arena/SD2RingSim.h"
#include "SD2/AI/SD2CpuController.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2InputData.h"
#include "SD2/Data/SD2ItemData.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Data/SD2StateMotions.h"
#include "SD2/Match/SD2Match.h"
#include "SD2/Match/Types/Hardcore/SD2Hardcore.h"
#include "SD2/Match/Types/HellInACell/SD2Cell.h"

using namespace SD2Fight;

namespace
{
	/** a - lo < n, unsigned, as the game tests its ranges */
	bool Within(int32 A, int32 Lo, uint32 N) { return (uint32)(A - Lo) < N; }

	constexpr uint16 FaceButtons = SD2Pad::Triangle | SD2Pad::Circle | SD2Pad::Cross | SD2Pad::Square;
	constexpr uint16 DPad = SD2Pad::Up | SD2Pad::Right | SD2Pad::Down | SD2Pad::Left;

	/** a man at a rope whose way is not more than this off it goes over / into it (f - 0x47D <= 0x706) */
	bool FacesApron(int32 Facing, int32 Side) { return Within((Facing - Side * 0x400) & 0xFFF, 0x47D, 0x707); }
}

// ------------------------------------------------------------------------------------------ helpers

bool FSD2Fighter::IsStanding() const
{
	const USD2StateMotions& Mo = SD2::Motions();
	return Mo.Feet.Stances.Has(Runner.Id) || (Flags & SD2Flags::FreeToMove);                                  // FUN_8003F220
}

bool FSD2Fighter::IsOnHisFeet() const
{
	const USD2StateMotions& Mo = SD2::Motions();
	return Mo.Feet.Walks.Has(Runner.Id) || IsStanding();                                                       // FUN_8003F258
}

void FSD2Fighter::NoteState(bool bNewMotion)
{
	const USD2StateMotions& Mo = SD2::Motions();
	const int32 M = Runner.Id;
	auto Put = [this](uint32 Bit, bool bOn) { StateWord = bOn ? StateWord | Bit : StateWord & ~Bit; };
	// FUN_8004A3C4: looked at every frame
	Put(SD2State::Stands, M == Mo.Carry.Stands || IsStanding());
	Put(SD2State::FaceUp, IsFaceUp());
	Put(SD2State::FaceDown, IsFaceDown() || M == Mo.Down.OnHisKnees || (M == Mo.Down.UpFromHisFront && (Flags & SD2Flags::LiesStill)) || M == Mo.Down.HitOnHisKnees);
	Put(SD2State::IsWhipped, bWhipped && (M == Mo.Carry.Runs || IsRunning()));
	Put(SD2State::IsHeld, (Flags & SD2Flags::Grappled) != 0);
	Put(SD2State::Pins, (Flags & SD2Flags::HoldEnded) == SD2Flags::PinHold);
	if (bNewMotion)
	{
		// FUN_80049EE4: what the new motion says about him, a table of the data
		const FSD2CombatData& Data = FSD2CombatData::Get();
		StateWord = (StateWord & ~Data.StatesOfMotions()) | Data.StatesOf(M);
	}
}

void FSD2Fighter::LatchGrabDir()
{
	GrabDir = FSD2CombatData::Latch(StickDir);
}

void FSD2Fighter::StepForward()
{
	int32 DX, DZ;
	RotateXZ(Loco.Facing, 0, -FSD2CombatData::Get().Tuning.RunStep, DX, DZ);
	Loco.X += DX;
	Loco.Z += DZ;
}

void FSD2Fighter::StepByStick()
{
	const FIntPoint& Step = FSD2CombatData::Get().Stick(FSD2Locomotion::PadDirection(PadHeld)).WalkStep;
	Loco.X += Step.X;
	Loco.Z += Step.Y;
}

bool FSD2Fighter::PushedBack(int32 From, uint32 Range) const
{
	// the push of the last collision pass, seen along his way: against it = he runs into something
	const int32 PX = FMath::RoundToInt(PushAccum.X), PZ = FMath::RoundToInt(PushAccum.Y);
	if (PX == 0 && PZ == 0)
	{
		return false;
	}
	int32 LX, LZ;
	RotateXZ(-Loco.Facing, PX, PZ, LX, LZ);
	return Within((0x1C00 - FSD2Locomotion::RAtan2(LZ, LX)) & 0xFFF, From, Range);
}

FIntVector FSD2Fighter::SideFrame(int32 Side) const
{
	int32 LX, LZ;
	FSD2RingSim::ToSideFrame(Side & 3, Loco.X, Loco.Z, LX, LZ);
	return FIntVector(LX, (Loco.Facing - (Side & 3) * 0x400) & 0xFFF, LZ);
}

FIntVector FSD2Fighter::CentreSideFrame(int32 Side) const
{
	const FIntVector C = Whole(BodyCentre());
	int32 LX, LZ;
	FSD2RingSim::ToSideFrame(Side & 3, C.X, C.Z, LX, LZ);
	return FIntVector(LX, (Loco.Facing - (Side & 3) * 0x400) & 0xFFF, LZ);
}

void FSD2Fighter::HitTheMat()
{
	if (Location == SD2Location::Ring && Ring)
	{
		Ring->MatImpact(3);                                      // FUN_800396B8(3)
	}
}

void FSD2Fighter::StopRun()
{
	// FUN_8003FE98
	const USD2StateMotions& Mo = SD2::Motions();
	if (Runner.Id == Mo.Run.Runs && Runner.Var == 2)
	{
		return;
	}
	CommitRoot();
	React(Mo.Run.Runs, 2, 0);
}

void FSD2Fighter::StartRoll()
{
	// FUN_80047570: 0xE0 toward the stick
	const USD2StateMotions& Mo = SD2::Motions();
	StartPlain(Mo.Down.Rolls);
	Loco.Facing = (int16)(StickDir << 9);
	PressLatch = PadPressed;
}

int32 FSD2Fighter::TopDiveMove() const
{
	return Move(FSD2CombatData::Get().Hold(FSD2CombatData::Latch(StickDir)).OffTheTop);                       // FUN_80045708
}

void FSD2Fighter::StartTopDive()
{
	// off a height, not a turnbuckle: B0 | 8 over the start (no rope / turnbuckle tracks), then he is in no corner
	BaseFlags |= SD2Flags::FromAHeight;
	StartPlain(TopDiveMove());
	Flags &= ~SD2Flags::Corner;
	BaseFlags &= ~SD2Flags::FromAHeight;
}

void FSD2Fighter::FallOff()
{
	FallBack();                                                  // FUN_80045C34(W, 0), 0x294
}

void FSD2Fighter::CrashDoor(int32 Side)
{
	// HELL IN A CELL: into the cell's door; the first time it flies out
	const USD2StateMotions& Mo = SD2::Motions();
	StartPlain(Mo.Cell.HitsTheDoor);
	const bool bKnocked = Cell && Cell->KnockDoorOut(Side);
	Notify(TEXT("CellDoorCrash"), (Side << 8) | (bKnocked ? 1 : 0));
}

FSD2Prop* FSD2Fighter::ThingInSlot(int32 InSlot) const
{
	FSD2Prop* const* Found = Props ? Props->FindByPredicate([InSlot](const FSD2Prop* P) { return P && P->Slot == InSlot && !P->bEmptySlot; }) : nullptr;
	return Found ? *Found : nullptr;
}

FSD2Prop* FSD2Fighter::NearestPickable() const
{
	// FUN_800510D0: from body centre to body centre, in his place, within reach, the first of equals
	const FVector C = BodyCentre();
	FSD2Prop* Near = nullptr;
	double Best = FMath::Square((double)SD2::Fight().Reach.Thing);
	for (FSD2Prop* P : FSD2Prop::BySlot(Props))
	{
		const double D = FVector2D(P->Centre.X - C.X, P->Centre.Z - C.Z).SizeSquared();
		if (P->IsPickable() && P->Location == Location && (D < Best || (!Near && D <= Best)))
		{
			Best = D;
			Near = P;
		}
	}
	return Near;
}

FSD2Prop* FSD2Fighter::NearestThing() const
{
	// FUN_800511F8: anything that lies or stands there, at any distance
	const FVector C = BodyCentre();
	FSD2Prop* Near = nullptr;
	double Best = 1e18;
	for (FSD2Prop* P : FSD2Prop::BySlot(Props))
	{
		const double D = FVector2D(P->Centre.X - C.X, P->Centre.Z - C.Z).SizeSquared();
		if ((P->Runner.Id == -1 || P->IsAtRest()) && P->Location == Location && D < Best && (SD2::HasOriginalFaults() || !P->IsWreck()))
		{
			Best = D;
			Near = P;
		}
	}
	return Near;
}

// ------------------------------------------------------------------------------------------ the chain

void FSD2Fighter::TickMotionLogic()
{
	TickTimers();
	if (FSD2Fighter* Him = Runner.Sel == 0 ? PairedWith() : nullptr; Him && Runner.Frame == FSD2CombatData::Get().MissingHitAt(Runner.Id))
	{
		GrappleDamage(*Him);
	}
	if (IsRunning())
	{
		TickRun();
		return;
	}
	TickRebound() || TickCarryRun() || TickReach() || TickCarryWalk() || TickSwing() || TickStanding() || TickTurnOver() || TickBlock()
		|| TickHold() || TickRoll() || TickLying() || TickFlight() || TickLadderDive() || TickTurnbuckle() || TickCounter() || TickCageWall()
		|| TickCageFall() || TickWhip() || TickOnThings() || TickLadderTop() || TickCombo() || TickApron() || TickRefereeCount() || TickLongMoves();
}

void FSD2Fighter::TickTimers()
{
	const USD2StateMotions& Mo = SD2::Motions();
	const FSD2MatchRules& Ru = MatchRules();
	if (Ru.bTag)
	{
		// a pad stays with the man who went out for a while, then the computer has him; the same for the man on the apron
		if (HandOver > 0 && --HandOver == 0)
		{
			bHuman = false;
		}
		if (MatchRole == SD2Role::NotLegal && !IsApronMotion(Runner.Id) && HandOver < 1 && bHuman && (!Referee || (Referee->State != SD2RefereeState::CountsAPin && Referee->OutsideScan(Everyone) == 0)))
		{
			bHuman = false;
		}
	}
	if (EntryTimer != 0)
	{
		// the walk to the ring: nobody touches him, his pad is dead
		constexpr uint32 Entering = SD2Flags::Grappled | SD2Flags::NoBoundary | SD2Flags::Immovable;
		--EntryTimer;
		Flags |= Entering;
		if (EntryTimer == 0)
		{
			Flags &= ~Entering;
			BaseFlags &= ~Entering;
			ReverseTimer = 0;
		}
		PadHeld = PadPressed = 0;
	}
	if (ReverseTimer >= 0 && ++ReverseTimer > SD2::Fight().Times.Reversal)
	{
		ReverseTimer = -1;
	}
	if (BlockCooldown > 0)
	{
		--BlockCooldown;
	}
	if (SpecialBurnWindow > 0)
	{
		// L1 within 20 frames of the finisher: a stored special of his own takes the sting out of it
		--SpecialBurnWindow;
		if ((PadPressed & SD2Pad::L1) && SpecialStock > 0 && !(Flags & SD2Flags::SpecialBurned))
		{
			--SpecialStock;
			Flags |= SD2Flags::SpecialBurned;
			Notify(TEXT("SpecialBurn"));
		}
	}
	const int32 Id = Runner.Id;
	if (Id != Mo.Feet.Guards && !Mo.Feet.GuardStruck.Contains(Id) && (Flags & SD2Flags::Reversible) && (PadPressed & SD2Pad::Square)
		&& ReverseTimer == -1)
	{
		ReverseTimer = 0;                                        // FUN_8004578C
	}
	if (TapTimer != 0 && --TapTimer == 0)
	{
		TapDir = -1;
	}
	if (Decided)
	{
		Flags |= SD2Flags::Grappled;                             // nobody can hit him any more
	}
}

// ------------------------------------------------------------------------------------------ running

void FSD2Fighter::TickRun()
{
	const USD2StateMotions& Mo = SD2::Motions();
	const FSD2MatchRules& Ru = MatchRules();
	if ((Flags & SD2Flags::NoBoundary) && Runner.Ticks > SD2::Fight().Times.RunIn)
	{
		Flags &= ~SD2Flags::NoBoundary;                          // (the run-in)
	}
	if (Loco.RunLock != 0)
	{
		--Loco.RunLock;
	}
	if (!bWhipped)
	{
		PressLatch |= PadPressed;
	}
	const bool bSent = bWhipped;
	if ((Runner.Id == Mo.Run.Runs && Runner.Var != 2) || Runner.Id == Mo.Run.Charges)
	{
		StepForward();
	}
	bool bBlocked = CornerRun == -1 ? PushedBack(0x581, 0x4FF) : PushedBack(0x601, 0x3FF);
	if ((Flags & SD2Flags::Immovable) && bApronContact)
	{
		bBlocked = true;
	}
	if (Runner.Var == 2)
	{
		bBlocked = false;
	}
	const int32 Side = ((Loco.Facing + 0x1200) & 0xFFF) >> 10;
	const bool bRopes = Location == SD2Location::Ring && CornerRun == -1 && bBlocked && bRopeContact && CentreSideFrame(Side).Z < -SD2::Places().AtTheRopes;

	if (bRopes && Runner.Id == Mo.Run.Charges)
	{
		// the charge into the ropes: out under the bottom one, or back off them where there is no way out
		RopeSide = Side;
		if (Ru.bCell && FSD2Cell::AtDoor(*this, Side))
		{
			CrashDoor(Side);
			return;
		}
		StartPlain(Ru.bCell || Ru.bCage || Ru.bNoExits ? Mo.Ropes.ComesOff : Mo.Ropes.RollsOut);
		return;
	}
	if (bRopes && bWhipped && Runner.Ticks < SD2::Fight().Times.AtTheRopesAtOnce && (!Ru.bNoExits || Ru.bOverTheTop || Ru.bCell))
	{
		// whipped from right in front of the ropes: over them
		RopeSide = Side;
		if (!Ru.bCell)
		{
			StartPlain(Rand() < SD2::Fight().Odds.WhippedOver ? Mo.Ropes.FallsOver : Mo.Ropes.FallsThrough);
		}
		else if (FSD2Cell::AtDoor(*this, Side))
		{
			CrashDoor(Side);
		}
		else
		{
			StartPlain(Mo.Ropes.Hangs);
		}
		Loco.RunLock = 0;
		return;
	}
	if ((PadPressed & SD2Pad::Circle) && !bSent)
	{
		LatchGrabDir();
		Touched.Clear();
		StartPlain(Mo.Run.Reaches);
		Loco.RunLock = 0;
		return;
	}
	if ((PadPressed & SD2Pad::Cross) && !bSent)
	{
		Loco.RunLock = 0;
		RunningStrike();
		return;
	}
	if (!bBlocked)
	{
		// Triangle stops him, during the first 15 frames only once they are over (0x40 = asked for)
		if (Loco.RunLock != 0x40)
		{
			if (!(PadPressed & SD2Pad::Triangle) || Loco.RunLock > 0x3F || bSent)
			{
				if ((PadPressed & SD2Pad::L2) && !bSent)
				{
					StartPlain(Mo.Run.Rolls);
				}
				else if ((PadPressed & SD2Pad::Square) && Runner.Id != Mo.Run.Charges && !bSent)
				{
					ReverseTimer = -1;
					StartPlain(Mo.Run.Charges);
				}
				return;
			}
			if (Loco.RunLock != 0)
			{
				Loco.RunLock |= 0x40;
				return;
			}
		}
		StopRun();
		return;
	}
	RunInto(bRopes, Side);
	Loco.RunLock = 0;
}

void FSD2Fighter::RunInto(bool bRopes, int32 Side)
{
	// something is in his way: a wall, the apron, a corner, the ropes, a casket, the edge of the cell's roof, a man
	const USD2StateMotions& Mo = SD2::Motions();
	const FSD2MatchRules& Ru = MatchRules();
	if (WallId != 0)
	{
		const int32 Wall = WallId;
		CommitRoot();
		if (!bWhipped)
		{
			StopRun();
		}
		else
		{
			StartPlain(Mo.Run.HitsAWall);
			Notify(TEXT("WallCrash"));
		}
		if (Wall < 3)
		{
			return;
		}
		if (Location == SD2Location::Pit)
		{
			StartPlain(Mo.Backstage.ClimbsUp);                                   // up out of the pit
			Notify(TEXT("LedgeClimb"));
		}
		else
		{
			const int32 F = (uint16)Loco.Facing;
			constexpr int32 No = 0x7FFF;
			int32 Over = No;
			if (Wall == 4) Over = 0x200;
			else if (Wall == 5) Over = -0x200;
			else if (Wall == 3 && (uint32)(F - 600) > 0xB50) Over = 0;
			else if (Wall == 6 && Within(F, 0x1A9, 0x4AF)) Over = 0x400;
			else if (Wall == 7 && Within(F, 0x9A9, 0x4AF)) Over = 0xC00;
			if (Over != No)
			{
				Loco.Facing = (int16)Over;
				StartPlain(Mo.Backstage.HopsDown);
				Notify(TEXT("LedgeHop"));
			}
		}
		Flags |= SD2Flags::NoBoundary;
		return;
	}
	if (bApronContact)
	{
		if (!FacesApron(Loco.Facing, RopeSide) || MatchRole == SD2Role::Beaten)
		{
			StopAtSecondBlock();
			return;
		}
		const bool bPost = Location == SD2Location::Ringside && DistToPost() < SD2::Fight().Reach.Post && !CornerOccupant(CornerIdx);
		StartPlain(bWhipped ? Mo.Ropes.SlidesIn : bPost && !Ru.bCell ? Mo.Corner.ClimbsFromOutside : Mo.Ropes.RunsIn);
		return;
	}
	if (Location == SD2Location::Ring && CornerRun != -1 && bRopeContact && DistToCorner() < SD2::Fight().Reach.CornerOnTheRun)
	{
		if (CornerOccupant(CornerIdx))
		{
			StopRun();
			return;
		}
		if (!bWhipped)
		{
			StartPlain(Ru.bNoExits ? Mo.Corner.ClimbsBackwards : Mo.Corner.RunsUp);               // up onto the turnbuckle
			return;
		}
		const bool bTheirCorner = Ru.bTag && CornerIdx == Ru.Tag.CornerOf(TeamId() == 0 ? 1 : 0);
		int32 Id = bTheirCorner ? Mo.Corner.HitsItBackFirst : Mo.Corner.HitsItFaceFirst;   // where the other team waits: always back first / after a short way face first
		if (!bTheirCorner && Runner.Ticks > SD2::Fight().Times.CornerFaceFirst)
		{
			Id = Mo.Corner.HitsItBackFirst;
			if (Rand() >= SD2::Fight().Odds.CornerOnHisFeet)
			{
				CrashInto(Mo.Corner.HitsItBackFirst);            // he slumps down hurt
				Id = Mo.Corner.SlumpsDown;
			}
		}
		StartPlain(Id);
		return;
	}
	if (bRopes)
	{
		RopeSide = Side;
		const FSD2FightOdds& Odds = SD2::Fight().Odds;
		const int32 R = Rand();
		if (Ru.bCell && bWhipped && FSD2Cell::AtDoor(*this, RopeSide))
		{
			CrashDoor(Side);
		}
		else if (R < (bWhipped ? Odds.WhippedThrough : 0) && !Ru.bNoExits)
		{
			StartPlain(Mo.Ropes.FallsThrough);                                    // through them
		}
		else if (R < (bWhipped ? Odds.WhippedThrough + Odds.WhippedCaught : 0) && Stun != 0)
		{
			StartPlain(Mo.Ropes.Caught);                                   // caught in them, hanging there
			Stun <<= 1;
		}
		else
		{
			StartPlain(Mo.Ropes.ComesOff);
		}
		return;
	}
	if (FSD2Prop* Near = NearestPickable(); Near && Near->Rules.Bed == ESD2ThingBed::Casket)
	{
		SlotProp = Near;
		StartPlain(Mo.Casket.FallsIn);
		Notify(TEXT("IntoCasket"), Runner.Id);
		return;
	}
	if (bWhipped && bSlantedWall && !SD2::HasOriginalFaults())
	{
		CommitRoot();
		StartPlain(Mo.Run.HitsAWall);                            // a corner of the arena is a wall too (SD2: he just stops there)
		Notify(TEXT("WallCrash"));
		return;
	}
	RopeSide = ((Loco.Facing + 0x200) & 0xFFF) >> 10;
	const FIntVector At = CentreSideFrame(RopeSide);
	if (Location == SD2Location::CellRoof && At.Z <= -SD2::Places().GoesOver && (uint32)(At.Y - 0x400) >= 0x805)
	{
		StartPlain(Mo.Cell.AtTheEdgeFacingOut);                                       // teeters at the edge of the cell's roof
		Notify(TEXT("CellRoofEdge"), Mo.Cell.AtTheEdgeFacingOut);
		return;
	}
	StopAtSecondBlock();
}

void FSD2Fighter::StopAtSecondBlock()
{
	if (++BlockedFrames > 1)
	{
		StopRun();
	}
}

void FSD2Fighter::RunningStrike()
{
	// FUN_800455D0
	const USD2StateMotions& Mo = SD2::Motions();
	CommitRoot();
	ESD2MoveSlot Slot = StickDir < 0 ? ESD2MoveSlot::RunningStrike : ESD2MoveSlot::RunningStrike2;
	if (CornerRun != -1)
	{
		const FSD2Fighter* O = CornerOccupant(CornerRun);
		if (O && O->Runner.Id == Mo.Corner.Sits)
		{
			Slot = ESD2MoveSlot::CornerRunningStrike;            // into the man slumped in that corner
		}
	}
	if (!MatchRules().bNoExits && Runner.Id == Mo.Run.Charges && CornerRun == -1 && Location == SD2Location::Ring)
	{
		const int32 Side = ((Loco.Facing + 0x200) & 0xFFF) >> 10;
		if (SideFrame(Side).Z < -SD2::Places().DivesThrough)
		{
			Slot = ESD2MoveSlot::RopeDive;                       // out through / over the ropes onto the man outside
			RopeSide = Side;
		}
	}
	StartPlain(Move(Slot));
}

bool FSD2Fighter::TickRebound()
{
	// 0x3C back off the ropes, 0x3D pushed off them
	const USD2StateMotions& Mo = SD2::Motions();
	const bool bBack = Runner.Id == Mo.Ropes.ComesOff;
	if (!bBack && Runner.Id != Mo.Ropes.PushesOff)
	{
		return false;
	}
	if (bBack)
	{
		if (bWhipped)
		{
			return true;
		}
		if (PadPressed & (SD2Pad::Cross | SD2Pad::Square | SD2Pad::Triangle))
		{
			const double Most = SD2::Places().StrikesFrom;
			BoneT[0].X = FMath::Clamp(BoneT[0].X, -Most, Most);
			BoneT[0].Z = FMath::Clamp(BoneT[0].Z, -Most, Most);
		}
	}
	if (PadPressed & SD2Pad::Cross)
	{
		if (!bBack && Runner.Frame < SD2::Fight().Times.Springboard && !MatchRules().bNoExits)
		{
			// FUN_80045510: off the ropes behind him
			RopeSide = ((Loco.Facing + 0xA00) & 0xFFF) >> 10;
			SnapToRopes(0);
			StartPlain(Move(ESD2MoveSlot::Springboard));
			return true;
		}
		RunningStrike();
	}
	else if (bBack && (PadPressed & SD2Pad::R1))
	{
		if (!MatchRules().bNoExits)
		{
			StartPlain(Mo.Ropes.RollsOut);
		}
	}
	else if (!bBack && (PadPressed & SD2Pad::Square))
	{
		StartPlain(Mo.Run.Charges);
	}
	else if (PadPressed & SD2Pad::Triangle)
	{
		StopRun();
	}
	else if (PadPressed & SD2Pad::Square)
	{
		StartPlain(Mo.Run.Charges);
	}
	return true;
}

// ------------------------------------------------------------------------------------------ with an item

bool FSD2Fighter::TickCarryRun()
{
	const USD2StateMotions& Mo = SD2::Motions();
	if (Runner.Id != Mo.Carry.Runs)
	{
		return false;
	}
	StepForward();
	const bool bBlocked = PushedBack(0x501, 0x5FF);
	const int32 Var = Runner.Var;
	if (!bRopeContact)
	{
		if (WallId > 2)
		{
			if (Location == SD2Location::Pit)
			{
				StartPlain(Mo.Carry.IntoTheRing);
			}
			else
			{
				if (WallId == 4) Loco.Facing = 0x200;
				if (WallId == 5) Loco.Facing = -0x200;
				StartPlain(Mo.Carry.OverALedge);
			}
			Flags |= SD2Flags::NoBoundary;
			return true;
		}
	}
	else
	{
		// at the ropes, facing them: over to the outside
		const FIntVector Near = SideFrame(RopeSide);
		if ((uint32)(Near.Y - 0x300) > 0xA00 && Near.Z < -SD2::Places().AtTheRopes)
		{
			StartPlain(Mo.Carry.OutOfTheRing);
			return true;
		}
		const int32 Own = ((Loco.Facing + 0x200) & 0xFFF) >> 10;
		const FIntVector At = SideFrame(Own);
		if ((uint32)(At.Y - 0x180) > 0xD00 && At.Z <= -SD2::Places().GoesOver)
		{
			RopeSide = Own;
			StartPlain(Mo.Carry.OutOfTheRing);
			return true;
		}
	}
	if (!bBlocked && !(PadPressed & SD2Pad::Triangle))
	{
		if (PadPressed & SD2Pad::Square)
		{
			React(Mo.Carry.ThrowsOnTheRun, Var, 0);
		}
		else if (PadPressed & SD2Pad::Cross)
		{
			React(Mo.Carry.SwingsOnTheRun, Var, 0);
		}
		return true;
	}
	React(Mo.Carry.Stands, Var, 0);
	if (bApronContact)
	{
		if (FacesApron(Loco.Facing, RopeSide))
		{
			StartPlain(Mo.Carry.IntoTheRing);
			Notify(TEXT("CarryIntoRing"), RopeSide);
		}
		else
		{
			React(Mo.Carry.Stands, Var, 0);
		}
		Loco.RunLock = 0;
	}
	return true;
}

bool FSD2Fighter::TickReach()
{
	const USD2StateMotions& Mo = SD2::Motions();
	if (Runner.Id != Mo.Feet.PicksUp)
	{
		return false;
	}
	if (SlotProp)
	{
		Loco.Facing = FSD2Locomotion::TurnToward(Loco.Facing, PickFacing, SD2::Fight().Turns.ToAThing);
	}
	return true;
}

bool FSD2Fighter::TickCarryWalk()
{
	const USD2StateMotions& Mo = SD2::Motions();
	const int32 Id = Runner.Id;
	if (!Mo.Carry.Walks.Has(Id))
	{
		return false;
	}
	const FSD2CombatData& Data = FSD2CombatData::Get();
	const int32 Var = Runner.Var;
	if (Id != Mo.Carry.Stands)
	{
		Flags |= SD2Flags::TurnToTarget;
	}
	if (PadPressed & SD2Pad::Triangle)
	{
		CornerRun = -1;
		if (StickDir < 0)
		{
			const int32 Aim = AimAtCorner(((TargetAngle + 0x1200) & 0xFFF) >> 10, Loco.X, Loco.Z);
			Loco.Facing = (int16)TargetAngle;
			if (Location == SD2Location::Ring && FMath::Abs(Aim - Loco.Facing) < 0x80)
			{
				Loco.Facing = (int16)Aim;
			}
		}
		else
		{
			Loco.Facing = (int16)((StickDir & 1) && Location == SD2Location::Ring ? AimAtCorner(StickDir >> 1, Loco.X, Loco.Z) : StickDir << 9);
		}
		React(Mo.Carry.Runs, Var, 0);
		return true;
	}
	if (PadPressed & SD2Pad::R1)
	{
		if (StickDir >= 0)
		{
			Loco.Facing = (int16)(StickDir << 9);
		}
		if (SlotProp && SlotProp->Rules.bIsSetUp)
		{
			StartPlain(Mo.Ladder.SetsItUp);
			Notify(TEXT("LadderSetUp"), Mo.Ladder.SetsItUp);
			return true;
		}
		if (Location == SD2Location::Ringside && MatchRules().bHardcore && SwapUnderRing())
		{
			return true;
		}
		BackToIdle();                                            // it falls from his hands
		return true;
	}
	if (PadPressed & SD2Pad::Square)
	{
		Loco.Facing = (int16)(StickDir < 0 ? TargetAngle : StickDir << 9);
		React(Mo.Carry.Throws, Var, 0);
		return true;
	}
	if (PadPressed & SD2Pad::Cross)
	{
		LatchGrabDir();
		const bool bLong = Var == 2 || Var == 6;
		React(NearDownOpponent() ? Mo.Carry.StrikesDown : Data.LongWeaponSwing(bLong ? GrabDir : 0), Var, 0);
		return true;
	}
	StepByStick();
	const int32 Dir = FSD2Locomotion::PadDirection(PadHeld);
	const int32 Want = Dir < 0 ? Mo.Carry.Stands : Data.Walk(Dir, TargetAngle).CarryWalk;
	if (Want != Id)
	{
		React(Want, Var, 0);
	}
	return true;
}

bool FSD2Fighter::SwapUnderRing()
{
	// HARDCORE: at the apron, R1 toward the ring puts the weapon under it and brings another one out (FUN_80017278)
	const USD2StateMotions& Mo = SD2::Motions();
	ApronSide = SD2Hardcore::ApronSide(Loco.X, Loco.Z);
	FSD2Prop* Old = SlotProp;
	const USD2ItemLibrary* Items = USD2GameData::GetItems();
	if (!Old || !Items || !SD2Hardcore::StickTowardRing(StickDir, ApronSide, Loco.X, Loco.Z))
	{
		return false;
	}
	FSD2Rng Local;
	Local.Index = SharedRng ? 0 : (uint8)Rand();
	const USD2ItemData* New = Items->PickRandom(SharedRng ? *SharedRng : Local, MatchRules().Stage, Items->Find(Old->Type));
	if (!New)
	{
		return false;
	}
	const int32 OldType = Old->Type;
	Old->Retype(New->Number, *this);
	PickFacing = ApronSide * 0x400 + 0x400;
	StartPlain(Mo.Carry.Takes);
	Loco.Facing = (int16)(ApronSide * 0x400 + 0x400);
	Notify(TEXT("WeaponFromUnderRing"), (OldType << 8) | New->Number);
	return true;
}

void FSD2Fighter::ShakePad(ESD2PadShake How)
{
	bPadShakes = true;
	if (OnShakePad)
	{
		OnShakePad(How);
	}
}

bool FSD2Fighter::TickSwing()
{
	const USD2StateMotions& Mo = SD2::Motions();
	if (!Mo.Carry.Swings.Has(Runner.Id) && Runner.Id != Mo.Carry.SwingsOnTheRun)
	{
		return false;
	}
	if (SlotProp && SlotProp->bHitSomething)
	{
		SlotProp->bHitSomething = false;                         // item +0x244
		ShakePad(ESD2PadShake::Hits);
	}
	return true;
}

// ------------------------------------------------------------------------------------------ on his feet (FUN_80047850)

bool FSD2Fighter::TickStanding()
{
	const USD2StateMotions& Mo = SD2::Motions();
	if (!IsOnHisFeet())
	{
		return false;
	}
	const FSD2CombatData& Data = FSD2CombatData::Get();
	if (Location == SD2Location::Ring && MatchRole == SD2Role::Beaten)
	{
		// out of the match: he walks to the nearest ropes and rolls out
		Loco.Facing = FSD2Locomotion::TurnToward(Loco.Facing, RopeSide << 10, SD2::Fight().Turns.ToTheRopes);
		if (Runner.Id != Mo.Feet.WalksAhead)
		{
			StartPlain(Mo.Feet.WalksAhead);
		}
		const FIntPoint& Step = Data.Stick(RopeSide * 2).WalkStep;
		Loco.X += Step.X;
		Loco.Z += Step.Y;
		if (bRopeContact)
		{
			StartPlain(Mo.Ropes.RollsOut);
			Decided = SD2Defeat::None;
		}
		return true;
	}

	const bool bStands = IsStanding();
	if (!bStands)
	{
		Flags |= SD2Flags::TurnToTarget;
	}
	const int32 Dir = FSD2Locomotion::PadDirection(PadHeld);
	StepByStick();
	if (Dir < 0)
	{
		if (!bStands)
		{
			BackToIdle();
		}
	}
	else
	{
		int32 Want = Data.Walk(Dir, TargetAngle).Walk;
		if (bStands)
		{
			int32 Tap = FSD2Locomotion::PadDirection(PadPressed);
			if (Tap >= 0 && TapDir == Tap)
			{
				StartPlain(Data.Walk(StickDir, Loco.Facing).QuickStep);
				Tap = -1;
				Want = Runner.Id;
			}
			TapDir = Tap;
			TapTimer = 10;
		}
		if (Want != Runner.Id)
		{
			CommitRoot();
			StartPlain(Want);
		}
	}

	if (PadPressed & SD2Pad::Square)
	{
		// the block; with the stick moved in the last frames the reversal tap, whose window FUN_8004578C has opened just now
		if (BlockCooldown > 0 || (ReverseTimer != -1 && ReverseTimer != 0))
		{
			return true;
		}
		StartPlain(Mo.Feet.Guards);
		// a tap: a direction of these three frames that has not been there all the time since the fourth
		int32 First = 0;
		while (First < 3 && StickHist[First] == -1)
		{
			++First;
		}
		for (int32 k = First + 1; First < 3 && k < 4; ++k)
		{
			if (StickHist[k] != StickHist[First])
			{
				Runner.Var = 2;
				State = ESD2FighterState::Action;
				return true;
			}
		}
		ReverseTimer = -1;
	}
	else if (PadHeld & SD2Pad::Square)
	{
		if (BlockCooldown <= 0)
		{
			StartPlain(Mo.Feet.Guards);
			ReverseTimer = -1;
		}
	}
	else if (PadPressed & SD2Pad::Circle)
	{
		StartGrab();
	}
	else if (PadPressed & SD2Pad::Cross)
	{
		StartStrike();
	}
	else if (PadPressed & SD2Pad::L2)
	{
		StartGesture();
	}
	else if (PadPressed & SD2Pad::Triangle)
	{
		StartRunning();
	}
	else if (PadPressed & SD2Pad::R1)
	{
		if (StickDir < 0)
		{
			StartPickUp();
		}
		else
		{
			LeaveOrEnter();
		}
	}
	return true;
}

void FSD2Fighter::StartGrab()
{
	const USD2StateMotions& Mo = SD2::Motions();
	PressLatch = 0;
	LatchGrabDir();
	Touched.Clear();
	if (NearDownOpponent())
	{
		StartPlain(Mo.Feet.ReachesDown);
		return;
	}
	StartPlain(Mo.Feet.Reaches);
	// from the floor at a man in the ring: in under the ropes (the reach's variant 1, changed in place)
	ApronSide = SD2Hardcore::ApronSide(Loco.X, Loco.Z);
	if (Location == SD2Location::Ringside && FMath::Abs(SideFrame(RopeSide).X) <= SD2::Places().ReachesInBeside && (!MatchRules().bCell || (Cell && Cell->DoorOpen(*this, RopeSide)))
		&& Opponent && Opponent->Location == SD2Location::Ring && SD2Hardcore::StickTowardRing(StickDir, ApronSide, Loco.X, Loco.Z))
	{
		Runner.Var = 1;
	}
}

bool FSD2Fighter::DivesDown() const
{
	// FUN_800452A0: at the edge of a height with the target below. The cell's roof: far enough out, he on the floor, and a point
	// ahead toward him outside the edge. The ledge of a backstage pit: on either side of it, he in it on the other side
	const FSD2RingPlaces& Places = SD2::Places();
	const FVector C = BodyCentre();
	if (Location == SD2Location::CellRoof)
	{
		if (!Opponent || Opponent->Location != SD2Location::Ringside || FMath::Max(FMath::Abs(C.X), FMath::Abs(C.Z)) < Places.DivesDownFrom)
		{
			return false;
		}
	}
	else if (Location == SD2Location::Backstage)
	{
		if (!Opponent || Opponent->Location != SD2Location::Pit || !HasPit())
		{
			return false;
		}
		const FSD2LowerLevel& Pit = *Arena->Lower;
		const int32 Him = Opponent->Loco.X;
		const double Along = Him < 0 ? -C.X : C.X;
		if (Him == 0 || Along < Pit.LedgeX.Min || Along > Pit.LedgeX.Max || C.Z < Pit.LedgeZ.Min || C.Z > Pit.LedgeZ.Max)
		{
			return false;
		}
	}
	else
	{
		return false;
	}
	int32 DX, DZ;
	RotateXZ(TargetAngle, 0, -Places.DivesDown, DX, DZ);
	const int32 PX = Loco.X + DX, PZ = Loco.Z + DZ;
	return FMath::Max(FMath::Abs(PX), FMath::Abs(PZ)) >= Places.Edge;
}

void FSD2Fighter::StartStrike()
{
	// FUN_800452A0
	const USD2StateMotions& Mo = SD2::Motions();
	if (DivesDown())
	{
		StartTopDive();
		Notify(TEXT("CellRoofDive"), Runner.Id);
		return;
	}
	const FSD2StickRule& Rule = FSD2CombatData::Get().Stick(StickDir);
	if (NearDownOpponent())
	{
		StartPlain(Move(Rule.GroundStrikeSlot));
		return;
	}
	if (Opponent && (Opponent->Flags & SD2Flags::HoldEnded) == SD2Flags::PinHold)
	{
		StartPlain(Mo.Feet.BreaksUpAPin);                                       // breaks up a pin
		return;
	}
	StartPlain(Move(Rule.StrikeSlot));
	if (StickDir < 0)
	{
		PressLatch = 0;
		ComboStep = 1;                                           // the first hit of a combo
	}
}

void FSD2Fighter::StartGesture()
{
	const USD2StateMotions& Mo = SD2::Motions();
	int32 Id;
	if (ControlType == ESD2MatchRole::Referee)
	{
		// a special referee: he counts, else a gesture
		if (Referee && (MatchRules().Falls == ESD2FallRule::Anywhere || Location == SD2Location::Ring))
		{
			if (Referee->State == SD2RefereeState::CountsAPin)
			{
				for (const FSD2Fighter* F : Everyone)
				{
					if (F && F->Runner.Id == Mo.Referee.CountsAPin)
					{
						return;                                  // somebody counts already
					}
				}
				StartPlain(Mo.Referee.CountsAPin);
				RefCounting = 1;
				return;
			}
			if (Referee->State == SD2RefereeState::CountsOut)
			{
				if (Referee->MayCountOut(*this))
				{
					StartPlain(Mo.Referee.CountsOut);
					RefCounting = 1;
				}
				return;
			}
		}
		Id = Mo.Referee.Gestures[FMath::Min(StickDir < 0 ? 0 : 1 + (StickDir >> 1), Mo.Referee.Gestures.Num() - 1)];
		StartPlain(Id);
	}
	else
	{
		Id = Move(StickDir < 0 ? ESD2MoveSlot::Taunt : ESD2MoveSlot::Taunt2);
		React(Id, 0, 0, Mo.Feet.ShowMotions.Has(Id) ? 0 : 1);
	}
	GainSpecial(SD2::Fight().Special.Taunt);                                              // every taunt charges the meter
	Notify(TEXT("Taunt"), Id);
}

void FSD2Fighter::StartRunning()
{
	const USD2StateMotions& Mo = SD2::Motions();
	CornerRun = -1;
	if (StickDir < 0)
	{
		Loco.Facing = (int16)TargetAngle;
		if (Location == SD2Location::Ring && Opponent && (Opponent->Flags & SD2Flags::Corner) && Opponent->Location == SD2Location::Ring)
		{
			CornerRun = (TargetAngle >> 10) & 3;                 // straight into the corner he is in
			Loco.Facing = (int16)AimAtCorner(CornerRun, Loco.X, Loco.Z);
		}
	}
	else
	{
		Loco.Facing = (int16)(StickDir << 9);
		if ((StickDir & 1) && Location == SD2Location::Ring)
		{
			CornerRun = StickDir >> 1;
			Loco.Facing = (int16)AimAtCorner(CornerRun, Loco.X, Loco.Z);
		}
	}
	PressLatch = 0;
	Loco.RunLock = SD2::Fight().Times.CannotStop;
	bWhipped = false;
	StartPlain(Mo.Run.Runs);
	if (Location != SD2Location::Ring || CornerRun != -1)
	{
		return;
	}
	RopeSide = ((Loco.Facing + 0x1200) & 0xFFF) >> 10;
	if (SideFrame(RopeSide).Z <= -SD2::Places().PushesOff)
	{
		Loco.RunLock = 0;
		StartPlain(Mo.Ropes.PushesOff);                                        // the ropes are right behind him: he pushes himself off them
	}
}

void FSD2Fighter::StartPickUp()
{
	const USD2StateMotions& Mo = SD2::Motions();
	SlotProp = NearestPickable();
	if (!SlotProp)
	{
		return;
	}
	const FIntVector C = Whole(BodyCentre());
	const FIntVector At = Whole(SlotProp->Centre);
	PickFacing = FSD2Locomotion::AngleToward(C.X, C.Z, At.X, At.Z);
	StartPlain(Mo.Feet.PicksUp);
	++Deeds.ThingsPickedUp;
	if (SlotProp->Rules.bOnShelf && SlotProp->Runner.Id != Mo.Things.Stands)
	{
		Runner.Var = 1;
	}
}

void FSD2Fighter::LeaveOrEnter()
{
	// R1 with the stick: over the ropes, up the turnbuckle, the cage, the cell, out to the apron, back in
	const USD2StateMotions& Mo = SD2::Motions();
	const FSD2MatchRules& Ru = MatchRules();
	const int32 Dir = StickDir, Side = Dir >> 1;
	const int32 Near = SD2::Places().AtTheRopes;
	const bool bAtEdge = (Dir == 0 && Loco.Z < -Near) || (Dir == 2 && Loco.X < -Near) || (Dir == 4 && Loco.Z > Near) || (Dir == 6 && Loco.X > Near);
	if (Location == SD2Location::CellRoof)
	{
		if (bAtEdge)
		{
			StartPlain(Mo.Cell.ClimbsDown);
			Notify(TEXT("CellClimbDown"), RopeSide);
		}
		return;
	}
	if (Location == SD2Location::Ring)
	{
		if (DistToCorner() < SD2::Fight().Reach.Corner && (Dir & 1) && Side == CornerIdx)
		{
			if (!CornerOccupant(CornerIdx))
			{
				StartPlain(Ru.bNoExits ? Mo.Corner.ClimbsBackwards : Mo.Corner.ClimbsUp);
			}
			return;
		}
		if (!bAtEdge)
		{
			return;
		}
		if (Ru.bCell)
		{
			RopeSide = Side;
			if (Cell && Cell->DoorOpen(*this, RopeSide))
			{
				StartPlain(Move(ESD2MoveSlot::LeaveRing));
			}
			return;
		}
		if (Ru.bCage)
		{
			StartPlain(Mo.Cage.StartsUp);
			Notify(TEXT("CageClimbStart"), RopeSide);
			return;
		}
		RopeSide = Side;
		if (!Ru.bNoExits)
		{
			StartPlain(Move(ESD2MoveSlot::LeaveRing));
		}
		if (!Ru.bTag || Side != Ru.Tag.CornerOf(TeamId()) || Ru.Tag.CornerAt(Side, Loco.X, Loco.Z) != Side)
		{
			return;
		}
		// at the place where his team waits he does something else, still in the same moment
		if (MatchRole == SD2Role::NotLegal)
		{
			StartPlain(Mo.Apron.GoesOut);                                    // the partner goes back out to his place
		}
		else if (MatchRole == SD2Role::Legal && TagPartner && TagPartner->WaitsForTheTag())
		{
			TagSwap();
		}
		return;
	}
	if (Location != SD2Location::Ringside)
	{
		return;
	}
	ApronSide = SD2Hardcore::ApronSide(Loco.X, Loco.Z);
	if (!SD2Hardcore::StickTowardRing(Dir, ApronSide, Loco.X, Loco.Z) || MatchRole == SD2Role::Beaten)
	{
		return;
	}
	if (Ru.bCell)
	{
		RopeSide = ApronSide;
		const bool bDoor = Cell && Cell->DoorOpen(*this, RopeSide);
		StartPlain(bDoor ? Move(ESD2MoveSlot::EnterRing) : Mo.Cell.ClimbsUp);
		Notify(bDoor ? TEXT("CellEnterDoor") : TEXT("CellClimbUp"), RopeSide);
		return;
	}
	if (DistToPost() < SD2::Fight().Reach.Post && !CornerOccupant(CornerIdx))
	{
		StartPlain(Mo.Corner.ClimbsFromOutside);
		return;
	}
	RopeSide = ApronSide;
	StartPlain(Move(ESD2MoveSlot::EnterRing));
	const int32 OwnCorner = Ru.Tag.CornerOf(TeamId());
	if (Ru.bTag && MatchRole == SD2Role::NotLegal && Ru.Tag.CornerAt(ApronSide, Loco.X, Loco.Z) == OwnCorner)
	{
		StartPlain(ApronSide == OwnCorner ? Mo.Apron.ClimbsUp : Mo.Apron.ClimbsRoundThePost);        // a partner climbs up to his place there, or round the post to it
	}
}

// ------------------------------------------------------------------------------------------ holds, blocks, lying

bool FSD2Fighter::TickTurnOver()
{
	// a lying man the grab found the wrong way round is turned over first; then the move he wanted
	const USD2StateMotions& Mo = SD2::Motions();
	const bool bOntoBack = Mo.Holds.OntoHisBack.Contains(Runner.Id);
	if (!bOntoBack && !Mo.Holds.OntoHisFront.Contains(Runner.Id))
	{
		return false;
	}
	GroundGrabFaceUp = bOntoBack;
	if (Runner.Sel == 0 && Runner.Frame == SD2::Fight().Times.TurnedOver && Partner)
	{
		StartPaired(Partner, TurnOverMove);
	}
	return true;
}

bool FSD2Fighter::TickBlock()
{
	const USD2StateMotions& Mo = SD2::Motions();
	const bool bTap = (PadPressed & DPad) && StickDir != -1;
	auto ReversalTap = [this]
	{
		Runner.Var = 2;
		State = ESD2FighterState::Action;
		ReverseTimer = 0;
		BlockCooldown = SD2::Fight().Times.ReversalRest;
	};
	const int32 Id = Runner.Id;
	if (Id == Mo.Feet.Guards)
	{
		if (Runner.Var == 0)
		{
			if (bTap)
			{
				Runner.Frame = 0;
				ReversalTap();
			}
			else if (!(PadHeld & SD2Pad::Square))
			{
				Runner.Frame = 0;
				Runner.Var = 1;
				State = ESD2FighterState::Action;
			}
		}
		return true;
	}
	if (Mo.Feet.GuardStruck.Contains(Id))
	{
		if (bTap)                                                // staggered by a blocked hit
		{
			StartPlain(Mo.Feet.Guards);
			ReversalTap();
		}
		return true;
	}
	if (Id == Mo.Run.TripsOverHim)
	{
		if (Runner.Sel == 0 && During(SD2::Fight().Times.AfterTheTrip, Runner.Frame))
		{
			if (PadHeld & SD2Pad::Cross)
			{
				StartPlain(Mo.Run.StrikesAfterIt);
			}
			else if (PadHeld & SD2Pad::Circle)
			{
				StartPlain(Mo.Run.GrabsAfterIt);
			}
		}
		return true;
	}
	return false;
}

bool FSD2Fighter::TickHold()
{
	// he has somebody pinned: anyone can hit him then; the pinned man's stun runs
	const uint32 Hold = Flags & SD2Flags::HoldEnded;
	if (Hold != SD2Flags::PinHold && Hold != SD2Flags::HoldEnded)
	{
		return false;
	}
	const bool bEnded = Hold == SD2Flags::HoldEnded;             // the referee has decided
	Flags = bEnded ? Flags | SD2Flags::Grappled : Flags & ~SD2Flags::Grappled;
	if (!Partner)
	{
		return true;
	}
	FSD2Fighter& V = *Partner;
	V.Flags &= ~SD2Flags::StunFrozen;
	const FSD2MatchRules& Ru = MatchRules();
	Deeds.PinsLetGo += (PadPressed & SD2Pad::R1) ? 1 : 0;
	const bool bRelease = (Ru.bTitleHolder && !V.IsTitleHolder())      // only the title holder can be pinned
		|| (PadPressed & SD2Pad::R1) || V.Stun < 1 || bEnded
		|| Ru.Falls == ESD2FallRule::None || (Ru.Falls == ESD2FallRule::InTheRing && Location != SD2Location::Ring);
	if (!bRelease)
	{
		return true;
	}
	Runner.Frame = 0;
	++Runner.Var;
	Flags = (Flags & ~SD2Flags::HoldEnded) | SD2Flags::Grappled;
	V.Runner.Var = Runner.Var;
	V.Runner.Frame = 0;
	V.Stun = 0;
	Notify(TEXT("PinRelease"), bEnded ? 1 : 0);
	return true;
}

bool FSD2Fighter::TickRoll()
{
	const USD2StateMotions& Mo = SD2::Motions();
	if (Runner.Id != Mo.Down.Rolls)
	{
		return false;
	}
	if (Runner.Frame >= SD2::Fight().Times.RollAsks)
	{
		PressLatch |= PadPressed;
	}
	if (Location == SD2Location::Ring && bRopeContact && (PressLatch & SD2Pad::R1) && !MatchRules().bCage && !MatchRules().bNoExits)
	{
		CommitRoot();
		StartPlain(Mo.Ropes.RollsOut);                                        // out under the bottom rope
	}
	return true;
}

bool FSD2Fighter::TickLying()
{
	// waiting for the stun to run out: dazed, lying, hanging in the ropes, slumped in a corner
	const USD2StateMotions& Mo = SD2::Motions();
	const int32 Id = Runner.Id;
	const bool bDown = Mo.Down.Lies.Has(Id);
	if (!bDown && Id != Mo.Feet.Dazed && Id != Mo.Ropes.Hangs && !Mo.Corner.Dazed.Has(Id))
	{
		if (Id == Mo.Feet.Reaches)
		{
			if (StickDir != -1 && Runner.Frame <= 2)
			{
				LatchGrabDir();
			}
			return true;
		}
		return Mo.Down.Rises.Has(Id);
	}
	const bool bOut = MatchRole == SD2Role::Beaten;
	const bool bAnyway = Id == Mo.Feet.Dazed || bOut || (Id == Mo.Corner.LeansOnIt && MatchRules().bElimination);
	if ((Decided && !bAnyway) || Stun > 0)
	{
		return true;
	}
	if (!bDown && Id != Mo.Corner.Sits)
	{
		BackToIdle();
		return true;
	}
	if (!bOut && StickDir != -1 && (Id == Mo.Corner.Sits || !IsHeldDownByDive()))
	{
		StartRoll();
	}
	else
	{
		StartPlain(Id == Mo.Corner.Sits ? Mo.Corner.GetsUp : Id == Mo.Down.OnHisBack ? Mo.Down.UpFromHisBack : Mo.Down.UpFromHisFront);
	}
	return true;
}

// ------------------------------------------------------------------------------------------ in the air

bool FSD2Fighter::TickFlight()
{
	const USD2StateMotions& Mo = SD2::Motions();
	FSD2MotionPose& P = Runner.Pose;
	const int32 Id = Runner.Id;
	if (Id == Mo.Down.HitRisingFromHisBack || Id == Mo.Down.HitRisingFromHisFront)
	{
		Loco.X += TumbleVel.X;
		Loco.Z += TumbleVel.Z;
		return true;
	}
	if (Id == Mo.Air.FliesBack)
	{
		P.RootN = P.RootK = 0;
		P.SetRootY(P.RootTarget.Y + TumbleVY);
		TumbleVY += SD2::Fight().Flight.Falls;
		Loco.X += TumbleVel.X;
		Loco.Z += TumbleVel.Z;
		if (P.RootTarget.Y >= 0)
		{
			CommitRoot();
			HitTheMat();
			React(Mo.Air.Lands, Runner.Var, 0);
		}
		return true;
	}
	if (Runner.Var != SD2Variant::TakeOff && Runner.Var != SD2Variant::Flies)
	{
		return false;
	}
	const bool bFalling = Runner.Var == SD2Variant::Flies;
	const int32 Pelvis = FMath::FloorToInt32(BoneT[0].Y);
	if (bFalling)
	{
		P.RootN = P.RootK = 0;
		Loco.X += TumbleVel.X;
		Loco.Z += TumbleVel.Z;
	}
	const int32 Ground = EvalGround();
	int32 Limit = Ground;
	if (bFalling)
	{
		AnchorY = Ground;
		P.SetRootY(Pelvis - Ground + TumbleVY);
		Limit = Ground - TumbleVY;
		TumbleVY += SD2::Fight().Flight.Falls;
	}
	const int32 Low = BodyBottom;
	if (Low <= Limit && Pelvis <= Limit)
	{
		return true;
	}
	if (!bFalling)
	{
		AnchorY -= Low - Ground;                                 // not through the floor before he has taken off
		return true;
	}
	AnchorY = Ground;
	CommitRoot();
	HitTheMat();
	++Runner.Var;
	CheckThrownOut();
	Runner.Frame = 0;
	Flags &= ~(SD2Flags::NoBoundary | SD2Flags::RopePass | SD2Flags::Ballistic);
	P.bIgnoreRootY = false;
	Notify(TEXT("Landing"), Runner.Id);
	return true;
}

bool FSD2Fighter::TickLadderDive()
{
	// a dive from the ladder: whoever moves it during the take-off brings him down
	const USD2StateMotions& Mo = SD2::Motions();
	if (!Mo.Moves.Dives.Has(Runner.Id) || Runner.Var != 0 || Runner.PrevId != Mo.Ladder.OnTop)
	{
		return false;
	}
	const FSD2Prop* Ladder = ThingInSlot(0);
	if (!Ladder)
	{
		return true;
	}
	const FIntVector At = Whole(Ladder->ModelT);
	if (Runner.Frame == 1)
	{
		LadderAt = FIntPoint(At.X, At.Z);
	}
	else if (Runner.Frame >= 2 && FMath::Max(FMath::Abs(LadderAt.X - At.X), FMath::Abs(LadderAt.Y - At.Z)) > SD2::Fight().Reach.LadderMoved)
	{
		FallOff();
	}
	return true;
}

bool FSD2Fighter::TickTurnbuckle()
{
	const USD2StateMotions& Mo = SD2::Motions();
	if (!Mo.Corner.OnTop.Has(Runner.Id))
	{
		return false;
	}
	if (PadPressed & SD2Pad::Cross)
	{
		StartPlain(TopDiveMove());
	}
	else if (PadPressed & SD2Pad::R1)
	{
		StartPlain(Mo.Corner.StepsDown);
	}
	else if (PadPressed & SD2Pad::L2)
	{
		StartPlain(Mo.Corner.Taunts);
		GainSpecial(SD2::Fight().Special.Taunt);
		Notify(TEXT("Taunt"), Mo.Corner.Taunts);
	}
	return true;
}

// ------------------------------------------------------------------------------------------ inside a move

bool FSD2Fighter::TickCounter()
{
	const USD2StateMotions& Mo = SD2::Motions();
	if (Runner.Id == Mo.Counters.Hold)
	{
		// the man whose hold was countered counters it in turn
		if (Runner.Sel == 0 && Runner.Frame == SD2::Fight().Counters.HoldAt && Partner && IsReversing())
		{
			FSD2Fighter& P = *Partner;
			P.StartPaired(this, Mo.Counters.Hold, Rand() < SD2::Fight().Odds.HoldCounteredOneWay ? 0 : 1);
			P.NoteReversal(*this, Mo.Counters.Hold);
		}
		return true;
	}
	if (Runner.Id == Mo.Holds.FromTheWhipByCross)
	{
		if (Runner.Sel == 1 && Runner.Frame == SD2::Fight().Counters.StrikeFromTheWhipAt && Partner && IsReversing())
		{
			FSD2Fighter& P = *Partner;
			for (FSD2Fighter* F : { this, &P })
			{
				F->Runner.Id = Mo.Counters.FromTheWhipTurnedRound;
				F->Runner.Frame = 0;
				++F->MotionStarts;
			}
			++P.GrapplesLanded;                                  // (NoteReversal takes a new pair back)
			P.NoteReversal(*this, Mo.Counters.FromTheWhipTurnedRound);
		}
		return true;
	}
	return false;
}

bool FSD2Fighter::TickWhip()
{
	// the throw into the ropes, or the man thrown has turned it round (he plays track 0 and is the one who goes)
	const USD2StateMotions& Mo = SD2::Motions();
	const int32 Id = Runner.Id;
	if (Mo.Holds.Lifts.Has(Id))
	{
		// picking a man up: Circle takes him into another hold
		PressLatch |= PadPressed;
		if (Runner.Sel == 0 && Runner.Var == 0 && (PressLatch & SD2Pad::Circle) && Runner.Frame == SD2::Fight().Counters.LiftAt && Partner)
		{
			Runner.Var = Partner->Runner.Var = 1;
			Runner.Frame = Partner->Runner.Frame = 0;
		}
		return true;
	}
	if ((Id != Mo.Holds.Whip && Id != Mo.Holds.WhipTurnedRound) || Runner.Sel != 0 || !Partner)
	{
		return false;
	}
	FSD2Fighter& V = *Partner;
	const bool bThrows = Id == Mo.Holds.Whip;
	FSD2Fighter& Whipped = bThrows ? V : *this;
	const FSD2WhipRules& Rule = SD2::Fight().Whip;
	const int32 From = bThrows ? Rule.AimFrom : 0, To = bThrows ? Rule.AimTo : Rule.AimToTurnedRound, Slide = bThrows ? Rule.IntoTheBarricadeAt : -1;
	const int32 Frame = Runner.Frame;
	PressLatch |= PadPressed;
	if (bThrows && Frame == Rule.OtherHoldAt)
	{
		const int32 Instead = (PressLatch & SD2Pad::Circle) ? Mo.Holds.FromTheWhipByCircle : (PressLatch & SD2Pad::Cross) ? Mo.Holds.FromTheWhipByCross
			: (PressLatch & SD2Pad::Square) ? Mo.Holds.FromTheWhipBySquare : 0;
		if (Instead)
		{
			StartPaired(&V, Instead);
			return true;
		}
	}
	if (Frame == From)
	{
		const FSD2Prop* Thing = NearestThing();
		if ((PadHeld & DPad) && bThrows)
		{
			WhipDir = FSD2Locomotion::PadDirection(PadHeld);
		}
		else if ((PadHeld & SD2Pad::R1) && Thing)
		{
			const FIntVector At = Whole(Thing->Centre), Me = Whole(BoneT[0]);
			WhipDir = 0x80 + (((0xC00 - FSD2Locomotion::RAtan2(At.Z - Me.Z, At.X - Me.X)) & 0xFFF) >> 5);     // at the nearest thing
		}
		else
		{
			WhipDir = ((Loco.Facing + 0x1900) & 0xFFF) >> 9;                                                  // behind him
		}
	}
	if (Frame >= From && Frame <= To)
	{
		const FIntVector Mid((Loco.X + V.Loco.X) >> 1, (AnchorY + V.AnchorY) >> 1, (Loco.Z + V.Loco.Z) >> 1);
		int32 Way;
		if (WhipDir < 0x80)
		{
			Way = WhipDir << 9;
			Whipped.CornerRun = -1;
			if (Location == SD2Location::Ring && (WhipDir & 1))
			{
				Way = AimAtCorner(WhipDir >> 1, Mid.X, Mid.Z);
				Whipped.CornerRun = WhipDir >> 1;
			}
		}
		else
		{
			Way = (WhipDir - 0x80) << 5;
		}
		Loco.Facing = FSD2Locomotion::TurnToward(Loco.Facing, Way + 0x800, SD2::Fight().Turns.InAWhip);
		int32 DX, DZ;
		RotateXZ(Loco.Facing, 0, Rule.HalfWayApart, DX, DZ);
		Loco.X = Mid.X + DX;
		Loco.Z = Mid.Z + DZ;
		RotateXZ(Loco.Facing, 0, -Rule.HalfWayApart, DX, DZ);
		V.Loco.X = Mid.X + DX;
		V.Loco.Z = Mid.Z + DZ;
		AnchorY = V.AnchorY = Mid.Y;
		V.Loco.Facing = (int16)((Loco.Facing + 0x800) & 0xFFF);
	}
	if (Frame == Slide && !(PressLatch & FaceButtons) && Location == SD2Location::Ringside)
	{
		// at the barricade: into it instead (not into the announcers' place nor up the aisle)
		const FSD2Arena& Area = Arena ? *Arena : FSD2Arena::Default();
		const FIntVector At = SideFrame(RopeSide);
		const bool bNook = RopeSide == 0 && FMath::Abs(At.X) <= Area.TablePlace;
		const bool bAisle = RopeSide == 2 && FMath::Abs(At.X) <= Area.AislePlace;
		const FSD2RingPlaces& Places = SD2::Places();
		if (FMath::Abs(At.X) <= Places.BarricadeWide && At.Z < -Places.Barricade && Within(At.Y, 0x601, 0x3FF) && !bNook && !bAisle)
		{
			CommitRoot();
			V.Loco.X = Loco.X;
			V.Loco.Z = Loco.Z;
			V.AnchorY = AnchorY;
			V.Loco.Facing = Loco.Facing;
			StartPaired(&V, Mo.Holds.WhipIntoTheBarricade);
		}
	}
	return true;
}

// ------------------------------------------------------------------------------------------ cage, tables, ladder

bool FSD2Fighter::TickCageWall()
{
	const USD2StateMotions& Mo = SD2::Motions();
	const int32 Id = Runner.Id;
	if (!Mo.Cage.OnTheWall.Has(Id) && !Mo.Cage.AtTheTop.Has(Id))
	{
		return false;
	}
	const bool bOnTop = Mo.Cage.AtTheTop.Has(Id);
	if (!bOnTop)
	{
		// he hangs on the wall, which swings
		FIntVector At = SideFrame(RopeSide);
		At.Z = (CageWalls ? CageWalls->WallWave[RopeSide & 3] : 0) - SD2::Places().OnTheCageWall;
		FSD2RingSim::ToSideFrame((4 - RopeSide) & 3, At.X, At.Z, Loco.X, Loco.Z);
	}
	if (CageWalls && FMath::Abs(CageWalls->WallShake[RopeSide & 3]) > SD2::Fight().Cage.LoseHoldAbove && (Rand() & 1))
	{
		// somebody has just crashed into it: he may lose his hold
		if (Id == Mo.Cage.OnTop)
		{
			Location = SD2Location::Ring;
			const int32 Y = FMath::FloorToInt32(BoneT[0].Y) - SD2::MatY;
			AnchorY = SD2::MatY;
			Runner.Pose.SetRootY(Y);
			StartPlain(Mo.Cage.ShakenOff);
			Flags &= ~SD2Flags::RopePass;
			Notify(TEXT("CageShakenOff"), Id);
			return true;
		}
		if (Id == Mo.Cage.OverTheTop || Id == Mo.Cage.Climbs)
		{
			StartPlain(Mo.Cage.ShakenOff);
			Notify(TEXT("CageShakenOff"), Id);
			return true;
		}
	}
	if (Id == Mo.Cage.OnTop && (PadPressed & SD2Pad::Cross))
	{
		StartTopDive();
		Notify(TEXT("CageTopDive"), Runner.Id);
		return true;
	}
	if (Id == Mo.Cage.DownTheOtherSide)
	{
		if (!Decided && Runner.Frame >= SD2::Fight().Cage.Escapes && Opponent)
		{
			Opponent->Decide(SD2Defeat::Escape, Index);          // down on the other side: he has escaped
			Notify(TEXT("CageEscape"), Index);
		}
		return true;
	}
	if (Id == Mo.Cage.Climbs)
	{
		const int8 Newest = StickHist[0];
		if (PadPressed & FaceButtons)
		{
			StickHist[0] = (int8)(StickHist[1] + 1);
		}
		ExtraSteps = CageMashSteps(StickHist, Newest);
		if ((PadPressed & SD2Pad::R1) && Runner.Frame < SD2::Fight().Cage.JumpsUntil)
		{
			const int32 At = Runner.Frame;
			StartPlain(Mo.Cage.JumpsDown);
			TumbleVY = SD2::Fight().Flight.OffTheCageDown;
			CageStepZ = SD2::Fight().Flight.OffTheCageOut;
			Flags = (Flags | SD2Flags::Ballistic) & ~SD2Flags::RopePass;
			Runner.Pose.bIgnoreRootY = true;
			Notify(TEXT("CageJumpDown"), At);
		}
	}
	return true;
}

int32 FSD2Fighter::CageMashSteps(const int8* Hist, int8 OldNewest)
{
	int32 Changes = 0;
	int8 Cur = OldNewest;
	for (int32 k = 1; k < 30; ++k)
	{
		if (Hist[k] != Cur)
		{
			++Changes;
			Cur = Hist[k];
		}
	}
	int32 Steps = 0;
	for (const int32 Needed : SD2::Fight().Cage.ClimbsFaster)
	{
		Steps += Changes >= Needed ? 1 : 0;
	}
	return Steps;
}

bool FSD2Fighter::TickCageFall()
{
	// off the cage wall under gravity, away from it: 0x616 jumped, 0x614 shaken or knocked off
	const USD2StateMotions& Mo = SD2::Motions();
	const int32 Id = Runner.Id;
	if (Id != Mo.Cage.JumpsDown && Id != Mo.Cage.ShakenOff)
	{
		return false;
	}
	FSD2MotionPose& P = Runner.Pose;
	P.RootN = P.RootK = 0;
	P.RootStart.Y += TumbleVY;
	P.RootTarget.Y += TumbleVY;
	P.RootStart.Z += CageStepZ;
	P.RootTarget.Z += CageStepZ;
	P.Root = P.RootTarget;
	TumbleVY += SD2::Fight().Flight.Falls;
	if (CageStepZ > SD2::Fight().Flight.OffTheCageLeast)
	{
		CageStepZ -= SD2::Fight().Flight.OffTheCageSlows;
	}
	if (Id == Mo.Cage.JumpsDown ? P.RootTarget.Y >= 0 : P.RootTarget.Y >= -SD2::Fight().Flight.OffTheCageLands)
	{
		CommitRoot();
		if (Id == Mo.Cage.JumpsDown)
		{
			if (Ring)
			{
				Ring->MatImpact(3);
			}
			StartPlain(Mo.Cage.Lands);
		}
		else
		{
			StartPlain(Mo.Cage.LandsOnHisBack);
		}
	}
	return true;
}

bool FSD2Fighter::TickOnThings()
{
	const USD2StateMotions& Mo = SD2::Motions();
	const int32 Id = Runner.Id;
	if (Id == Mo.Table.Lies)
	{
		if (Stun <= 0)
		{
			StartPlain(Mo.Table.GetsOff);
		}
		return true;
	}
	if (Id == Mo.Casket.Lies)
	{
		if (Stun <= 0)
		{
			StartPlain(Mo.Casket.GetsOut);
		}
		return true;
	}
	if (Id == Mo.Ladder.Lies)
	{
		if (Stun <= 0)
		{
			React(Mo.Ladder.GetsOut, 6, 0);
			if (SlotProp)
			{
				SlotProp->Start(Mo.Ladder.GetsOut, 6, 1);        // it is off him (in SD2 it lies where it lay: nothing links them, that cuts its motion)
				if (!SD2::HasOriginalFaults())
				{
					SlotProp->Link(*this);
				}
			}
		}
		return true;
	}
	if (Id != Mo.Table.Stands)
	{
		return false;
	}
	if (PadPressed & SD2Pad::R1)
	{
		if (StickDir >= 0)
		{
			Loco.Facing = (int16)(StickDir << 9);
		}
		if (TableFacing != -1)
		{
			Loco.Facing = (int16)TableFacing;
		}
		StartPlain(Mo.Backstage.HopsDown);
	}
	else if (PadPressed & SD2Pad::Cross)
	{
		StartTopDive();
		Flags |= SD2Flags::NoBoundary;
	}
	return true;
}

bool FSD2Fighter::TickLadderTop()
{
	const USD2StateMotions& Mo = SD2::Motions();
	if (Runner.Id != Mo.Ladder.OnTop && Runner.Id != Mo.Ladder.ReachesForThePrize)
	{
		return false;
	}
	if (!SlotProp || SlotProp->Runner.Id != Mo.Things.Stands)
	{
		Notify(TEXT("LadderFall"), SlotProp ? SlotProp->Runner.Id : -1);
		FallOff();                                               // it does not stand any more
		return true;
	}
	if (Runner.Id == Mo.Ladder.ReachesForThePrize)
	{
		return true;
	}
	if (PadPressed & SD2Pad::Circle)
	{
		if (StickDir < 0)
		{
			StartPlain(Mo.Ladder.ReachesForThePrize);                                   // reaches for the prize
		}
		else
		{
			Loco.Facing = (int16)(StickDir << 9);
			StartPlain(Mo.Ladder.JumpsForThePrize);
		}
	}
	else if (PadPressed & SD2Pad::Cross)
	{
		const bool bBothUp = Opponent && Mo.Ladder.Ladder.Has(Opponent->Runner.Id);
		StartPlain(!bBothUp ? TopDiveMove() : StickDir < 0 ? Mo.Ladder.Strikes : Mo.Ladder.Pushes);
		Flags &= ~SD2Flags::Corner;
		BaseFlags &= ~SD2Flags::FromAHeight;
	}
	else if (PadPressed & SD2Pad::R1)
	{
		StartPlain(Mo.Ladder.StepsDown);
	}
	return true;
}

bool FSD2Fighter::TickCombo()
{
	// the presses during a strike are read on its chain frame (0x80088BB4): Cross the next hit, Circle a grab
	const USD2StateMotions& Mo = SD2::Motions();
	if (ComboStep < 1)
	{
		return false;
	}
	PressLatch |= PadPressed;
	const int32 Chain = FSD2CombatData::Get().ComboFrame(Runner.Id);
	if (Chain == 0 || Chain != Runner.Frame)
	{
		return true;
	}
	if (PressLatch & SD2Pad::Cross)
	{
		CommitRoot();
		if (PressLatch & DPad)
		{
			StartStrike();
			return true;
		}
		const int32 Step = ComboStep;
		PressLatch = 0;
		StartPlain(Move(Step == 1 ? ESD2MoveSlot::Combo2 : ESD2MoveSlot::Combo3));
		ComboStep = Step + 1 == 3 ? 0 : Step + 1;
		Notify(TEXT("Combo"), Step + 1);
	}
	else if (PressLatch & SD2Pad::Circle)
	{
		CommitRoot();
		Touched.Clear();
		LatchGrabDir();
		StartPlain(Mo.Feet.Reaches);
	}
	return true;
}

// ------------------------------------------------------------------------------------------ tag partners, referee, long moves

bool FSD2Fighter::TickApron()
{
	const USD2StateMotions& Mo = SD2::Motions();
	const int32 Id = Runner.Id;
	if (Mo.Apron.Waits.Has(Id))
	{
		// on the apron: along the ropes, a strike over them, a taunt, his hand out for the tag
		int32 Next = 0;
		const bool bZ = Id == Mo.Apron.WaitsFrontOrBack;                              // sides 0 / 2: he walks along x; else along z
		const int32 Low = bZ ? 0 : 2, High = bZ ? 4 : 6;
		if (bZ ? !(RopeSide & 1) : (RopeSide & 1))
		{
			const bool bFar = bZ ? RopeSide == 2 : RopeSide == 1;
			const int32 A = bZ ? Mo.Apron.StepsOneWay : Mo.Apron.StepsTheOtherWay, B = bZ ? Mo.Apron.StepsTheOtherWay : Mo.Apron.StepsOneWay;
			if (StickDir == Low) Next = bFar ? A : B;
			else if (StickDir == High) Next = bFar ? B : A;
		}
		if (Next == 0)
		{
			if (PadPressed & SD2Pad::Cross)
			{
				Next = Mo.Apron.Strikes;
			}
			else if (PadPressed & SD2Pad::L2)
			{
				Next = DrawOne(Mo.Apron.Taunts);
				GainSpecial(SD2::Fight().Special.Taunt);
			}
			else if (PadPressed & SD2Pad::R1)
			{
				Next = Mo.Apron.ReachesForTheTag;
			}
			else
			{
				return true;
			}
		}
		CommitRoot();
		StartPlain(Next);
		return true;
	}
	if (Id != Mo.Apron.ReachesForTheTag)
	{
		return false;
	}
	if (Runner.Var == 4 || !TagPartner)
	{
		return true;
	}
	FSD2Fighter& P = *TagPartner;
	const FIntVector Me = Whole(BoneT[0]), Him = Whole(P.BoneT[0]);
	if (P.Location == SD2Location::Ring && SD2::Dist(Me.X, Me.Z, Him.X, Him.Z) < MatchRules().Tag.Reach && P.IsOnHisFeet())
	{
		P.TagSwap();
	}
	else if (PadPressed & SD2Pad::R1)
	{
		Runner.Frame = 0;
		Runner.Var = 4;                                          // takes it back
	}
	else if (Within(Runner.Var, 1, 3))
	{
		const int32 A = RelativeAngle(Loco.Facing, BodyCentre(), P.BodyCentre());
		Runner.Var = (uint32)(A - 0x100) > 0xE00 ? 1 : A > 0x800 ? 2 : 3;
	}
	return true;
}

void FSD2Fighter::TagSwap()
{
	// FUN_80047764: he tags his partner in
	const USD2StateMotions& Mo = SD2::Motions();
	if (!TagPartner)
	{
		return;
	}
	FSD2Fighter& P = *TagPartner;
	if (HandOver > 0)
	{
		bHuman = true;
	}
	if (P.HandOver > 0)
	{
		P.bHuman = true;
	}
	HandOver = P.HandOver = -1;
	if (P.bHumanSlot)
	{
		P.bHuman = true;
	}
	RopeSide = P.RopeSide;
	StartPaired(&P, Mo.Apron.Tag);
	P.MatchRole = SD2Role::Legal;
	MatchRole = SD2Role::NotLegal;
	if (bSharesPad)
	{
		Swap(PadIndex, P.PadIndex);
		Swap(bHuman, P.bHuman);
		Swap(bHumanSlot, P.bHumanSlot);
	}
	if (bHuman)
	{
		HandOver = MatchRules().Tag.PlayerKeepsHim;
	}
	Notify(TEXT("Tag"), P.Index);
}

bool FSD2Fighter::WaitsForTheTag() const
{
	// FUN_8003F390, FUN_8003F3A4: on the apron and doing nothing, or waving at the crowd
	const USD2StateMotions& Mo = SD2::Motions();
	return Mo.Apron.Waits.Has(Runner.Id) || Mo.Apron.Taunts.Contains(Runner.Id);
}

bool FSD2Fighter::DoubleTeam(FSD2Fighter& V, int32 Dir)
{
	// FUN_80045EC8: he sits in a corner and my partner on the apron is near: I tag him, and we do one of my moves for two on him. Track 2
	// is my partner's; to him I stay the man he was last in a move with, so a hit noted in his track is mine to take (0x96E, 0x976)
	const USD2StateMotions& Mo = SD2::Motions();
	if (!TagPartner || !TagPartner->WaitsForTheTag())
	{
		return false;
	}
	FSD2Fighter& P = *TagPartner;
	const FIntVector Me = Whole(BoneT[0]), Him = Whole(P.BoneT[0]);
	if (SD2::Dist(Me.X, Me.Z, Him.X, Him.Z) >= MatchRules().Tag.DoubleTeamReach)
	{
		return false;
	}
	TagSwap();
	const int32 Id = Move(FSD2CombatData::Get().Hold(Dir).DoubleTeam);
	StartPaired(&V, Id);
	P.React(Id, 0, 2);
	P.Link(V);
	P.Link(*this);
	P.EndAttack();
	if (Pass)
	{
		Pass->PairStarted(V, P);
	}
	for (FSD2Fighter* Man : Everyone)
	{
		// (V himself is in the move by now: he keeps his stun, whoever else sits in a corner gets up)
		const int32 Id2 = Man ? Man->Runner.Id : -1;
		if (Man && (Mo.Corner.BackToIt.Has(Id2) || Mo.Corner.FaceToIt.Has(V.Runner.Id) || V.Runner.Id == Mo.Corner.Sits))
		{
			Man->Stun = 0;
		}
	}
	Notify(TEXT("DoubleTeam"), P.Index);
	return true;
}

bool FSD2Fighter::TickRefereeCount()
{
	const USD2StateMotions& Mo = SD2::Motions();
	const int32 Id = Runner.Id;
	if (Id == Mo.Feet.ReachesDown)
	{
		PressLatch |= PadPressed;
		return true;
	}
	if (Id != Mo.Referee.CountsAPin && Id != Mo.Referee.CountsOut)
	{
		return false;
	}
	if (!Referee)
	{
		return true;
	}
	if (Id == Mo.Referee.CountsOut)
	{
		if (Runner.Frame == SD2::Fight().Referee.Slaps)
		{
			++Referee->Count;
		}
		return true;
	}
	if (Runner.Var == 2)
	{
		Referee->EndCount();
	}
	if (Referee->State != SD2RefereeState::CountsAPin || Runner.Var != 1)
	{
		return true;
	}
	if (Runner.Frame == SD2::Fight().Referee.Slaps)
	{
		++Referee->Count;
	}
	if (Runner.Frame < SD2::Fight().Referee.SlapsAgain || !(PadPressed & SD2Pad::L2))
	{
		return true;
	}
	if (Referee->Count != SD2::Fight().Referee.PinAt - 1)
	{
		Runner.Frame = 0;                                        // the next slap
		return true;
	}
	Referee->Count = SD2::Fight().Referee.PinAt;
	React(Mo.Referee.CountsAPin, 3, 0);
	return true;
}

bool FSD2Fighter::TickLongMoves()
{
	const USD2StateMotions& Mo = SD2::Motions();
	const int32 Id = Runner.Id;
	if (Id == Mo.Holds.AsksAtHisHead || Id == Mo.Holds.AsksAtHisLegs)
	{
		// I QUIT: the microphone is held to him; hurt enough, he says it
		if (Runner.Sel == 0 && Runner.Frame == SD2::Pick(SD2::Fight().Times.Asks, Id == Mo.Holds.AsksAtHisHead ? 0 : 1) && Partner && Partner->MatchRole == SD2Role::Legal)
		{
			const bool bQuit = Partner->DamageRoll(Partner->BrokenParts() + 2);
			Notify(TEXT("IQuitRoll"), bQuit ? 1 : 0);
			if (bQuit)
			{
				Partner->Decide(SD2Defeat::GaveUp, Index);
			}
		}
		return true;
	}
	if (Mo.Feet.Taunts.Has(Id))
	{
		if (Runner.Frame >= SD2::Fight().Times.TauntHolds)
		{
			Flags |= SD2Flags::FreeToMove;                       // a taunt can be left after a second
		}
		return true;
	}
	if (!Mo.Holds.LongDrops.Has(Id))
	{
		return false;
	}
	Flags |= SD2Flags::Immovable;
	const bool bTogether = Partner && Partner->Runner.Id == Id;
	if (Runner.Sel == 0 && bTogether)
	{
		if (Runner.Var == 1)
		{
			Flags &= ~SD2Flags::Grappled;
			Partner->Flags &= ~SD2Flags::Grappled;
		}
		else if (Runner.Var == 2 && Runner.Frame < 2)
		{
			Flags |= SD2Flags::Grappled;
			Partner->Flags |= SD2Flags::Grappled;
		}
	}
	if (Runner.Var <= 1 && !bTogether)
	{
		if (Runner.Sel == 0)                                     // broken up before the drop
		{
			StopRun();
		}
		else
		{
			StartPlain(Mo.Down.OnHisBack);
		}
	}
	return true;
}
