// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Arena/SD2Prop.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2ItemData.h"
#include "SD2/Data/SD2SoundData.h"
#include "SD2/Data/SD2StateMotions.h"
#include "SD2/Arena/SD2Arena.h"
#include "SD2/Arena/SD2ArenaData.h"
#include "SD2/Arena/SD2ModelLight.h"
#include "SD2/Arena/SD2Venue.h"
#include "SD2/Audio/SD2Sounds.h"
#include "SD2/Arena/SD2RingSim.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Wrestler/SD2Locomotion.h"
#include "SD2/Core/SD2Math.h"
#include "SD2/Wrestler/SD2FighterMath.h"
#include "SD2/AI/SD2CpuController.h"
#include "SD2/Motion/SD2MotionPlayer.h"
#include "SD2/Core/SD2Rng.h"
#include "SD2/Match/SD2Match.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/TextureRenderTarget2D.h"

using namespace SD2Fight;

namespace
{
	/** in a man's hands (track 1 of his motion): carried, thrown, swung, up a ladder. FUN_8002E8FC's first list */
	bool IsInHands(int32 Id)
	{
		const USD2StateMotions& Mo = SD2::Motions();
		return Mo.Carry.InHands.Has(Id);
	}

	/** somebody is on it or in it: its second list */
	bool IsUnderSomebody(int32 Id)
	{
		const USD2StateMotions& Mo = SD2::Motions();
		return Mo.Table.Under.Has(Id);
	}

	/** the motions that begin with it held still (FUN_8002EE10) */
	bool IsHeldStill(int32 Id)
	{
		const USD2StateMotions& Mo = SD2::Motions();
		return Mo.Carry.HeldStill.Has(Id);
	}

	/** the man on it is still busy with it */
	bool IsBusyOnIt(int32 Id)
	{
		const USD2StateMotions& Mo = SD2::Motions();
		return Mo.Table.Busy.Has(Id);
	}

	bool IsDiveMotion(int32 Id)
	{
		return SD2::Motions().Moves.Dives.Has(Id);
	}
}

// ------------------------------------------------------------------------------------------ making one

bool FSD2Prop::IsAtRest() const
{
	const FSD2ThingMotions& Its = SD2::Motions().Things;
	return Runner.Id == Its.Rests || Runner.Id == Its.Stands;
}

FSD2Prop::FSD2Prop(int32 InType)
{
	Location = SD2Location::Ringside;
	Runner.Pose.MakeOneBone();
	if (InType >= 0)
	{
		if (!SetType(InType))
		{
			UE_LOG(LogTemp, Error, TEXT("SD2: there is no item 0x%02X"), InType);
		}
		Start(SD2::Motions().Things.Rests, Class);
	}
}

TMap<int32, FSD2ArenaItemType>& FSD2Prop::ExtraItemTypes()
{
	static TMap<int32, FSD2ArenaItemType> Types;
	return Types;
}

bool FSD2Prop::SetType(int32 InType)
{
	if (const FSD2ArenaItemType* Own = ExtraItemTypes().Find(InType))
	{
		Class = Own->Class;
		BaseRadius = Own->R;
		SphereA = Own->A;
		SphereB = Own->B;
		SphereC = Own->C;
		HitSound = Own->HitSound;
		LandSound = Own->LandSound;
		Rules = Own->Rules;
	}
	else if (const USD2ItemData* Item = USD2ItemLibrary::FindItem(InType))
	{
		Class = int32(Item->Handling);
		BaseRadius = Item->Radius;
		SphereA = Item->Spacing;
		SphereB = Item->Height;
		SphereC = Item->Offset;
		HitSound = Item->HitSound;
		LandSound = Item->LandSound;
		Rules = Item->Rules;
	}
	else
	{
		return false;
	}
	Type = InType;
	bUnlit = Rules.bUnlit;
	BodyRadius = BaseRadius;
	const USD2ItemLibrary* Items = USD2GameData::GetItems();
	const FSD2ArenaItemType* Own = ExtraItemTypes().Find(Type);
	const FSD2ItemHitShape* Shape = Own && Own->HitShape.Points.Num() > 0 ? &Own->HitShape : Items ? Items->FindHitShape(Type, Class) : nullptr;
	HitShape = Shape ? *Shape : FSD2ItemHitShape();
	BaseFlags = SD2Flags::Solid | (Rules.bBolted ? SD2Flags::Immovable : 0);
	return true;
}

void FSD2Prop::Place(int32 InX, int32 InZ, int32 InFacing)
{
	++Placements;
	X = InX;
	Y = FloorAt(Location);
	Z = InZ;
	Facing = InFacing & 0xFFF;
	UpdateModel();
	BuildSpheres();
}

void FSD2Prop::Bolt()
{
	Runner.Id = -1;
	Flags |= SD2Flags::Immovable;
	Runner.Pose.SetRootY(Rules.BoltedHeight);
	UpdateModel();
	BuildSpheres();
}

void FSD2Prop::Setup(const FSD2ArenaPropSetup& S)
{
	Slot = S.Slot;
	Location = (uint8)S.Location;
	Start(S.Motion < 0 ? SD2::Motions().Things.Rests : S.Motion, S.Variant);
	if (S.Motion < 0)
	{
		Runner.Id = -1;
	}
	Flags = (Flags | (uint32)S.FlagsOr) & (uint32)S.FlagsAnd;
	bUnlit |= S.bUnlit;
	RotX = S.RotX;
	RotZ = S.RotZ;
	DismountAngle = S.DismountAngle;
	Runner.Pose.RootTarget.X = S.ModelX;
	if (!Rules.bOnShelf)                                         // (what belongs on a shelf is there since it started to rest)
	{
		Runner.Pose.SetRootY(S.Height);
		X = S.X;
		Z = S.Z;
	}
	Place(X, Z, S.Facing);
}

void FSD2Prop::BecomeA(int32 InType)
{
	Unlink();
	Enter();
	++Placements;
	Runner = FSD2MotionRunner();
	Runner.Pose.MakeOneBone();
	X = Y = Z = Facing = RotX = RotZ = 0;
	VX = VY = VZ = 0;
	ModelR = FSD2Mat3();
	ModelT = Centre = FVector::ZeroVector;
	Record = 0;
	DismountAngle = AttachBone = -1;
	Carrier = Holder = Occupant = nullptr;
	bOccupied = bHitSomething = bEmptySlot = false;
	TouchedMen = FSD2TouchList();
	AttackVolume.Reset();
	BodyVolume.Reset();
	Flash = 0;
	bFlashNow = bBrightNow = bScreenSeen = bHadATurn = false;
	if (!SetType(InType))
	{
		UE_LOG(LogTemp, Error, TEXT("SD2: there is no item 0x%02X"), InType);
		Empty();
	}
}

void FSD2Prop::Retype(int32 InType, const FSD2Body& By)
{
	BecomeA(InType);
	Location = SD2Location::Ringside;
	Start(SD2::Motions().Things.Rests, Class);
	Centre = By.Centre;
}

void FSD2Prop::Make(int32 InType, const FVector& At, uint8 InLocation)
{
	BecomeA(InType);
	Location = InLocation;
	ModelT = At;
	CommitRoot();
	Start(SD2::Motions().Things.Flies, Class);
	UpdateModel();
	BuildSpheres();
}

void FSD2Prop::ComeBy(int32 InType, const FVector& At, uint8 InLocation)
{
	BecomeA(InType);
	Location = InLocation;
	Place((int32)At.X + DrivesFurther(), (int32)At.Z, 0);
	Flags = BaseFlags;
	Bolt();
}

int32 FSD2Prop::DrivesFurther() const
{
	return SD2::HasOriginalFaults() ? 0 : Rules.DrivesFurther;
}

FSD2Prop* FSD2Prop::InSlot(const TArray<FSD2Prop*>& Things, int32 InSlot)
{
	FSD2Prop* const* Found = Things.FindByPredicate([InSlot](const FSD2Prop* P) { return P && P->Slot == InSlot && !P->bEmptySlot; });
	return Found ? *Found : nullptr;
}

TArray<FSD2Prop*> FSD2Prop::BySlot(const TArray<FSD2Prop*>* Things)
{
	TArray<FSD2Prop*> R = Things ? Things->FilterByPredicate([](const FSD2Prop* P) { return P && P->Slot >= 0 && !P->bEmptySlot; }) : TArray<FSD2Prop*>();
	R.StableSort([](const FSD2Prop& A, const FSD2Prop& B) { return A.Slot < B.Slot; });
	return R;
}

int32 FSD2Prop::FreeSlot(const TArray<FSD2Prop*>& Things)
{
	for (int32 s = 0; s < 4; ++s)
	{
		if (!InSlot(Things, s))
		{
			return s;
		}
	}
	return INDEX_NONE;
}

FSD2Prop* FSD2Prop::Vacate(const TArray<FSD2Prop*>& Things, int32 InSlot)
{
	if (FSD2Prop* Old = FSD2Prop::InSlot(Things, InSlot))
	{
		Old->Slot = INDEX_NONE;
	}
	FSD2Prop* const* Free = Things.FindByPredicate([InSlot](const FSD2Prop* P) { return P && P->Slot == InSlot; });
	return Free ? *Free : nullptr;
}

void FSD2Prop::Empty()
{
	Unlink();
	Type = -1;
	Runner.Id = -1;
	Flags = BaseFlags = 0;
	BodyRadius = 0;
	NumSpheres = 0;
	bEmptySlot = true;
	bOccupied = false;
	Carrier = Holder = Occupant = nullptr;
	AttackVolume.Reset();
	BodyVolume.Reset();
}

// ------------------------------------------------------------------------------------------ its motion

void FSD2Prop::Start(int32 Id, int32 Var, int32 Sel, int32 Frame)
{
	// FUN_8003BA9C: it is let go of by everybody; the reset FUN_8002CD70 gives it back its own flags (whom its attack has touched stays
	// on the list)
	Unlink();
	Flags = BaseFlags;
	Runner.Pose.bIgnoreRootY = Runner.Pose.bRootYUnscaled = false;
	Runner.Start(Id, Var, Sel, Frame);
	OnStart();
	AttachBone = -1;
}

void FSD2Prop::OnStart()
{
	const USD2StateMotions& Mo = SD2::Motions();
	const int32 Id = Runner.Id;
	FSD2MotionPose& P = Runner.Pose;
	if (Rules.bOnShelf && Id == SD2::Motions().Things.Rests)
	{
		X = Rules.Shelf.X + (SD2::HasOriginalFaults() ? 0 : (Slot & 1) * Rules.ShelfStep);
		Y = 0;
		Z = Rules.Shelf.Z;
		P.Root.Y = P.RootStart.Y = P.RootTarget.Y = Rules.Shelf.Y;
		P.bIgnoreRootY = true;
		Flags = (Flags | SD2Flags::Immovable) & ~SD2Flags::Solid;
		return;
	}
	if (Runner.Sel == 1)
	{
		if (Id == Mo.Carry.Throws || Id == Mo.Carry.ThrowsOnTheRun)
		{
			VY = -SD2::Fight().Things.ThrownUp;                  // it leaves his hands with this (his track says when)
			VZ = -SD2::Fight().Things.ThrownOut;
		}
		else if (IsHeldStill(Id))
		{
			VZ = 0;
			if (Runner.Var == 9)
			{
				return;
			}
		}
		else
		{
			return;
		}
		if (!Rules.bSolidInHands)
		{
			Flags |= SD2Flags::NoCollide;
		}
		return;
	}
	if (Runner.Sel != 0)
	{
		return;
	}
	if (Id == SD2::Motions().Things.Flies)
	{
		if (!bCageRules)
		{
			Flags |= SD2Flags::NoBoundary;
		}
		if (Carrier)
		{
			X = Carrier->Loco.X;
			Y = Carrier->AnchorY;
			Z = Carrier->Loco.Z;
			Facing = Carrier->Loco.Facing;
			RotX = RotZ = 0;
		}
		CommitRoot();
		Fly();
		if (Rules.bSolidInHands && Carrier)
		{
			Location = Carrier->Location;
		}
		Y = FloorAt(Location);
		P.bIgnoreRootY = true;
		P.RootStart.Y = P.RootTarget.Y = Whole(ModelT).Y - Y;
	}
	if (Id == SD2::Motions().Things.Rests || Id == SD2::Motions().Things.Stands || Id == SD2::Motions().Things.Flies)
	{
		Carrier = nullptr;
		BodyRadius = BaseRadius;
	}
	else if (Id == SD2::Motions().Things.Slides)
	{
		Sound(LandSound);
	}
	else
	{
		LinkRules();
	}
}

void FSD2Prop::LinkRules()
{
	const USD2StateMotions& Mo = SD2::Motions();
	const int32 Id = Runner.Id;
	if (IsInHands(Id))
	{
		if (IsLinked())
		{
			if (Runner.Var != 9 && !(Rules.bSolidInHands && (Id == Mo.Carry.Throws || Id == Mo.Carry.ThrowsOnTheRun)))
			{
				BodyRadius = 0;
			}
			if (Carrier)
			{
				Location = Carrier->Location;
			}
		}
		else if (!(Rules.SwingLetsGoAt > 0 && Id == Mo.Carry.StrikesDown && Runner.Frame > Rules.SwingLetsGoAt))
		{
			Start(SD2::Motions().Things.Flies, Runner.Var);
		}
	}
	else if (IsUnderSomebody(Id) && !IsLinked() && (Id != Mo.Ladder.GetsOut || SD2::HasOriginalFaults()))
	{
		Start(SD2::Motions().Things.Rests, Runner.Var >= TakeInWhichItHolds ? Runner.Var - TakeInWhichItHolds : Runner.Var);
	}
}

void FSD2Prop::Fly()
{
	int32 DX, DZ;
	RotateXZ(Facing, VX, VZ, DX, DZ);
	MoveBy(DX, DZ);
}

void FSD2Prop::CommitRoot()
{
	const FIntVector T = Whole(ModelT);
	X = T.X;
	Z = T.Z;
	Runner.Pose.CommitRootXZ();
}

void FSD2Prop::TurnBase(int32 Delta)
{
	Facing = (Facing + Delta) & 0xFFF;
	Runner.Pose.RotateRootY(-Delta);
}

void FSD2Prop::TickFlight()
{
	const FSD2ThingMovement& Rule = SD2::Fight().Things;
	if (Runner.Id == SD2::Motions().Things.Slides)
	{
		VX = (VX * Rule.SlideKept) >> 8;
		VZ = (VZ * Rule.SlideKept) >> 8;
		Fly();
		Flags &= ~SD2Flags::NoBoundary;
		return;
	}
	if (Runner.Id != SD2::Motions().Things.Flies)
	{
		return;
	}
	FSD2MotionPose& P = Runner.Pose;
	P.RootN = P.RootK = 0;
	P.RootStart.Y += VY;
	P.RootTarget.Y += VY;
	VY += Rule.Falls;
	VX = (VX * Rule.AcrossKept) >> 8;
	VZ = (VZ * Rule.AheadKept) >> 8;

	uint8 Over = Location;                                       // what is under it
	const int32 Height = Whole(ModelT).Y;
	bool bFree = false;
	if (!bCageRules)
	{
		const bool bBackstage = Arena && Arena->IsBackstage();
		const int32 Mat = SD2::Places().ThingOnTheMat, Ropes = SD2::Places().ThingOverTheRopes;
		Over = bBackstage ? Arena->BackstageLocation(X, Z) : FMath::Abs(X) <= Mat && FMath::Abs(Z) <= Mat ? 0 : 1;
		bFree = (Height < SD2::MatY && FMath::Abs(X) <= Ropes && FMath::Abs(Z) <= Ropes) || (Height < -10 && HasPit());
	}
	Fly();
	if (VX == 0 && VZ == 0)
	{
		Over = Location;
		bFree = false;
	}
	Flags = bFree ? Flags | SD2Flags::NoBoundary : Flags & ~SD2Flags::NoBoundary;
	const int32 Ground = FloorAt(Over);
	if (Over != Location)
	{
		Location = Over;
		Y = Ground;
		P.RootStart.Y = P.RootTarget.Y = Height - Ground;
	}
	if (P.RootTarget.Y >= 0)
	{
		CommitRoot();
		Y = Ground;
		VZ = (VZ * Rule.LandsWith) >> 8;
		Start(SD2::Motions().Things.Slides, Runner.Var);
	}
}

bool FSD2Prop::HandleMotionEvents(const uint8* R, int32 L)
{
	// FUN_8002CC8C: the same events as a wrestler's. false: something else plays now, its frame comes at once
	auto S16 = [R](int32 At) { return (int32)(int16)(R[At] | (R[At + 1] << 8)); };
	auto Show = [this](int32 Shape)
	{
		if (Record != Shape)
		{
			Record = Shape;
			Event(TEXT("Break"), Shape);
		}
	};
	for (int32 P = 0; P < L;)
	{
		const uint8 Op = R[P];
		const int32 Length = EventLength(Op);
		if (P + Length > L)
		{
			return true;
		}
		const uint8* E = R + P;
		P += Length;
		if (Op >= 0xC0)
		{
			Sound(USD2SoundBank::Get().OfMotion(Op - 0xC0, Location));
			continue;
		}
		switch (Op)
		{
		// ---- what plays next (FUN_8003B4E8)
		case 0x01:
			Runner.Frame = E[1];
			return false;
		case 0x0A:
			Runner.Frame = E[1] | (E[2] << 8);
			return false;
		case 0x03: case 0x31:
			Start(E[1] | (E[2] << 8));
			return false;
		case 0x30:
			Start(E[1]);
			return false;
		case 0x02:
			Start(E[1] | (E[2] << 8), 0, 0, E[3]);
			return false;
		case 0x32:
			Start(E[1] | (E[2] << 8), E[3]);
			return false;
		case 0x33:
			Start(E[1] | (E[2] << 8), E[3], E[4]);
			return false;
		case 0x34: case 0x5A:
			Runner.Var = Op == 0x34 ? Runner.Var + 1 : E[1];
			Runner.Frame = 0;
			OnStart();
			return false;

		// ---- its attack (FUN_8001D0EC)
		case 0x57:
			Flags |= SD2Flags::Attacking;
			TouchedMen.Clear();
			break;
		case 0x5E:
			Flags &= ~(SD2Flags::Attacking | SD2Flags::StrikesOn | SD2Flags::SmallBody);
			TouchedMen.Clear();
			break;
		case 0x6D:
			Flags |= SD2Flags::StrikesOn;
			break;

		// ---- the body (FUN_8003AF0C)
		case 0x00:
			CommitRoot();
			break;
		case 0x06:
			AttachBone = E[1] == 0xFE ? -1 : E[1];
			break;
		case 0x09:
			CommitRoot();
			TurnBase(E[1] << 4);
			break;
		case 0x50:
			Flags &= ~(1u << (E[1] & 0x1F));
			if (E[1] == 0x10)
			{
				Unlink();
			}
			break;
		case 0x51:
			Flags |= 1u << (E[1] & 0x1F);
			Runner.Pose.bRootYUnscaled |= E[1] == 0x1A || E[1] == 0x19;
			break;
		case 0x52:
		{
			// its anchor steps along, its root starts from zero there (4F, the same with a height, only counts for wrestlers)
			int32 DX, DZ;
			RotateXZ(Facing, S16(P - Length + 1), S16(P - Length + 3), DX, DZ);
			MoveBy(DX, DZ);
			Runner.Pose.CommitRootXZ();
			TurnBase(E[Length - 1] << 4);
			break;
		}
		case 0xB0:
			if ((E[1] & 0xF) == 0)
			{
				Show(E[1] >> 4);
			}
			break;
		case 0xB1:
			Show(0);
			break;
		default:
			break;
		}
	}
	return true;
}

void FSD2Prop::UpdateModel()
{
	// FUN_8003BFE8: its bone on what it hangs on
	FSD2Mat3 BaseR;
	FVector BaseT;
	if (Carrier && AttachBone >= 0 && AttachBone < UE_ARRAY_COUNT(Carrier->BoneR))
	{
		BaseR = FSD2MotionPose::Scaled(Carrier->BoneR[AttachBone], 0x1000000 / FMath::Max(1, Carrier->Runner.Pose.BodyScale));
		BaseT = Carrier->BoneT[AttachBone];
	}
	else
	{
		if (Carrier && (AttachBone == 0xFF || AttachBone == 0xFE))
		{
			X = Carrier->Loco.X;
			Z = Carrier->Loco.Z;
			if (AttachBone == 0xFF)
			{
				Y = Carrier->AnchorY;
				Facing = Carrier->Loco.Facing;
				RotX = RotZ = 0;
			}
		}
		const SD2::FFixedMatrix M = SD2::RotMatrixXYZ((int16)RotX, (int16)Facing, (int16)RotZ);
		for (int32 i = 0; i < 9; ++i)
		{
			BaseR.M[i] = M.R[i / 3][i % 3];
		}
		BaseT = FVector(X, Y, Z);
	}
	FSD2MotionPose& P = Runner.Pose;
	P.OneBone(BaseR, BaseT, ModelR, ModelT);
	if (P.AnchorStepX != 0 || P.AnchorStepZ != 0)
	{
		int32 DX, DZ;
		RotateXZ(Facing, P.AnchorStepX, P.AnchorStepZ, DX, DZ);
		MoveBy(DX >> 2, DZ >> 2);
	}
	P.AnchorStepX = P.AnchorStepZ = 0;
}

void FSD2Prop::BuildSpheres()
{
	// FUN_8001E5F8: one ball, or three in a row across it (along it for a negative spacing)
	const bool bAlongZ = SphereA < 0 || SphereC == -8;
	NumSpheres = SphereA != 0 || SphereC == -8 ? 3 : 1;
	const int32 Along[3] = { 0, SphereA, -SphereA };
	for (int32 k = 0; k < NumSpheres; ++k)
	{
		FIntVector P(bAlongZ ? 0 : Along[k], SphereB, bAlongZ ? Along[k] : 0);
		if (SphereC < 1)
		{
			P.X += SphereC;
		}
		else
		{
			P.Z -= SphereC;
		}
		Spheres[k] = FSD2MotionPose::MulPoint(ModelR, ModelT, P);
		SphereR[k] = BodyRadius;
	}
	Centre = ModelT;
}

FQuat FSD2Prop::TurnOf(const FSD2Mat3& R)
{
	// the game's whole-number matrices are only nearly orthonormal: rebuilt from the x and y axes (columns)
	const FVector AX(R.M[0], R.M[3], R.M[6]), AY(R.M[1], R.M[4], R.M[7]);
	return FQuat(FRotationMatrix::MakeFromXY(AX, AY)).GetNormalized();
}

FQuat FSD2Prop::MeshTurn() const
{
	return TurnOf(ModelR);
}

// ------------------------------------------------------------------------------------------ the men around it

int32 FSD2Prop::DistTo(const FSD2Fighter& W) const
{
	const FIntVector A = Whole(ModelT), B = Whole(W.BoneT[0]);
	return SD2::Dist(A.X, A.Z, B.X, B.Z);
}

int32 FSD2Prop::WayTo(const FSD2Fighter& W) const
{
	const FIntVector C = Whole(W.Centre);
	return -0x400 - FSD2Locomotion::RAtan2(Z - C.Z, X - C.X);
}

bool FSD2Prop::RunsInto(const FSD2Fighter& W) const
{
	const USD2StateMotions& Mo = SD2::Motions();
	return W.Location == Location && W.Runner.Id == Mo.Run.Runs && DistTo(W) < BodyRadius + 400
		&& (uint32)(((W.Loco.Facing - WayTo(W) + 0x1000) & 0xFFF) - 0x300) > 0xA00;
}

bool FSD2Prop::TickRules(const TArray<FSD2Fighter*>& Men)
{
	const USD2StateMotions& Mo = SD2::Motions();
	if (IsWreck() && (Rules.bFlatWhenBroken || !SD2::HasOriginalFaults()))        // (in SD2 a broken wooden table stays an obstacle)
	{
		BodyRadius = 0;
		Flags |= SD2Flags::NoCollide;
	}
	if (Rules.DrivesBy != 0)
	{
		Flags |= SD2Flags::Attacking;
		MoveBy(-Rules.DrivesBy, 0);
		++Runner.Ticks;
		if (X < Rules.DrivesTo - DrivesFurther())
		{
			Empty();
			return false;
		}
		return true;
	}

	if (Rules.KnockedLooseWithin > 0)
	{
		for (FSD2Fighter* W : Men)
		{
			if (W && Runner.Id < 0 && W->Runner.Id == Mo.Run.Runs && W->bWhipped && DistTo(*W) < Rules.KnockedLooseWithin)
			{
				Facing = RotX = RotZ = 0;
				if (Rules.KnockedLooseMotion > 0)
				{
					W->StartPlain(Rules.KnockedLooseMotion);
				}
				Start(SD2::Motions().Things.Flies, Runner.Var);
				Event(TEXT("Knocked"), W->Index);
				for (int32 i = 0; DropItem && i < Rules.DropsItems.Num(); ++i)
				{
					DropItem(i, Rules.DropsItems[i], FVector(Centre.X, -300.0, Centre.Z));
				}
			}
		}
		return true;
	}
	if (Rules.TakenDownWithin > 0)
	{
		for (FSD2Fighter* W : Men)
		{
			if (W && Runner.Id < 0 && W->Runner.Id == Mo.Run.Runs && !W->bWhipped && W->Loco.Facing == Rules.TakenDownFacing
				&& DistTo(*W) < Rules.TakenDownWithin)
			{
				Facing = RotX = RotZ = 0;
				W->SlotProp = this;
				W->StartPlain(Rules.TakenDownMotion);
				Start(Rules.TakenDownMotion, 0, 1);
				Link(*W);
				Carrier = W;
				W->Flags |= SD2Flags::Immovable;
				Event(TEXT("Taken"), W->Index);
				break;
			}
		}
		return true;
	}
	if (!Rules.bStopsRunners)
	{
		return true;
	}

	for (FSD2Fighter* W : Men)
	{
		if (W && !(Rules.bFlatWhenBroken && Record != 0) && W->bWhipped && RunsInto(*W))
		{
			W->StartPlain(Mo.Run.HitsAWall);
			Event(TEXT("Crash"), W->Index);
			if (Rules.Alarm.Frames > 0)
			{
				for (const FSD2SoundCue& Heard : Rules.Alarm.Sounds)
				{
					Sound(Heard);
				}
				Flash = Rules.Alarm.Frames;
			}
		}
	}
	if (bOccupied)
	{
		TickOccupant();
	}
	else if (Runner.Id < 0)
	{
		for (FSD2Fighter* W : Men)
		{
			if (W && Rules.Climb != ESD2ThingClimb::None && !W->bWhipped && RunsInto(*W))
			{
				const bool bSteps = Rules.Climb == ESD2ThingClimb::StepsOnto;
				W->Loco.Facing = (int16)WayTo(*W);
				W->SlotProp = nullptr;
				W->StartPlain(bSteps ? Mo.Table.ClimbsUp : Mo.Backstage.ClimbsUp);
				W->Runner.Var = bSteps ? 5 : 1;
				Occupy(*W);
				W->TableFacing = DismountAngle;
				break;
			}
		}
	}
	else
	{
		TickBed(Men);
	}
	return true;
}

void FSD2Prop::TickOccupant()
{
	const USD2StateMotions& Mo = SD2::Motions();
	FSD2Fighter* W = Occupant;
	const int32 Id = W ? W->Runner.Id : -1;
	const bool bDive = IsDiveMotion(Id) && W->Runner.Var == 0;
	if (!IsBusyOnIt(Id) && !bDive)
	{
		if (Rules.bLooseWhenLeft && !HasPit())
		{
			Flags &= ~SD2Flags::Immovable;
		}
		bOccupied = false;
		Event(TEXT("Released"), W ? W->Index : -1);
		return;
	}
	if (!IsLinkedTo(W))
	{
		Link(*W);
	}
	if (bDive)
	{
		Flags |= SD2Flags::Immovable;                            // it stands firm under a man who jumps off it
	}
	if (Id == Mo.Table.Lies)
	{
		// he lies along it, head to the end he fell to
		const int32 Was = W->Loco.Facing;
		W->Loco.Facing = (int16)Facing;
		if ((uint32)(((Was - Facing + 0x1000) & 0xFFF) - 0x401) < 0x7FF)
		{
			W->Loco.Facing += 0x800;
		}
	}
}

void FSD2Prop::TickBed(const TArray<FSD2Fighter*>& Men)
{
	const USD2StateMotions& Mo = SD2::Motions();
	if (Rules.Bed == ESD2ThingBed::None || Runner.Id != SD2::Motions().Things.Rests || Record != 0)
	{
		return;
	}
	for (FSD2Fighter* W : Men)
	{
		if (!W || W->Location != Location)
		{
			continue;
		}
		// a man who is hit, one who ran or crashed into it; it looks at the struck and crashed ones only in the first frame of its rest
		const int32 Id = W->Runner.Id;
		const bool bFront = Mo.Hits.ForwardOntoAThing.Has(Id), bBack = Mo.Hits.BackOntoAThing.Has(Id);
		const bool bLeft = Id == Mo.Hits.ToTheLeft, bRight = Id == Mo.Hits.ToTheRight;
		const bool bHit = (bFront || bBack || bLeft || bRight) && Runner.Frame == 1 && W->LyingPose() == 0;
		const bool bRan = (Id == Mo.Run.Runs && W->Runner.Var == 2) || (Id == Mo.Run.HitsAWall && Runner.Frame == 1);
		if (!bHit && !bRan)
		{
			continue;
		}
		const int32 B = RelativeAngle(W->Loco.Facing, W->Centre, Centre);
		const int32 D = DistTo(*W);
		if (bRan)
		{
			if (D > SD2::Fight().Reach.RunsOntoAThing || Rules.Bed == ESD2ThingBed::Casket || (Rules.Bed == ESD2ThingBed::SturdyTable && W->bWhipped))
			{
				continue;
			}
		}
		else
		{
			// it has to be where the blow sends him
			const bool bThere = (bFront && (uint32)(B - 0x301) < 0x9FF) || (bLeft && B < 0x800) || (bRight && B > 0x800)
				|| (bBack && (uint32)(B - 0x500) > 0x600);
			if (D > SD2::Fight().Reach.KnockedOntoAThing || !bThere)
			{
				continue;
			}
			if (Rules.Bed == ESD2ThingBed::Casket)
			{
				W->SlotProp = this;
				W->StartPlain(Mo.Casket.FallsIn);
				Event(TEXT("KnockedIn"), W->Index);
			}
			if (Rules.Bed != ESD2ThingBed::Table)
			{
				continue;
			}
			W->bWhipped = true;
			if (!SD2::HasOriginalFaults())
			{
				W->Loco.Facing = (int16)WayTo(*W);                       // round he goes (SD2 only lets a man onto it who looks at it: never one who is hit from the front)
			}
		}
		if (PutOn(*W))
		{
			break;
		}
	}
}

bool FSD2Prop::PutOn(FSD2Fighter& W)
{
	const USD2StateMotions& Mo = SD2::Motions();
	const int32 Ahead = RelativeAngle(W.Loco.Facing, W.Centre, Centre);
	if ((uint32)(Ahead - 0x300) <= 0xA00)
	{
		return false;
	}
	const int32 From = RelativeAngle(Facing, Centre, W.Centre);
	const bool bOverAnEnd = (uint32)(From - 0x281) < 0x2FF || (uint32)(From - 0xA81) < 0x2FF;
	W.Loco.Facing = (int16)WayTo(W);
	W.SlotProp = this;
	if (W.bWhipped && (W.Runner.Id == Mo.Run.Runs || W.Runner.Id == Mo.Run.HitsAWall) && !SD2::HasOriginalFaults())
	{
		W.CrashInto(Mo.Run.HitsAWall);                           // (SD2 starts the crash that hurts him and cuts it before it does)
	}
	W.React(!W.bWhipped ? Mo.Table.ClimbsUp : bOverAnEnd ? Mo.Table.FallsOntoTheEnd : Mo.Table.FallsOnto, 5, 0, 0);
	Occupy(W);
	return true;
}

void FSD2Prop::Occupy(FSD2Fighter& W)
{
	Occupant = &W;
	bOccupied = true;
	Link(W);
	W.Loco.X = X;
	W.Loco.Z = Z;
	Event(TEXT("Occupied"), W.Index);
}

// ------------------------------------------------------------------------------------------ its frame

void FSD2Prop::TakeArena(const TArray<FSD2Fighter*>& Men)
{
	for (const FSD2Fighter* W : Men)
	{
		if (W)
		{
			Arena = W->Arena ? W->Arena : Arena;
			Cell = W->Cell ? W->Cell : Cell;
			Ring = W->Ring ? W->Ring : Ring;
		}
	}
}

void FSD2Prop::GameFrame(const TArray<FSD2Fighter*>& Men)
{
	if (bEmptySlot)
	{
		return;
	}
	TakeArena(Men);
	if (!TickRules(Men))
	{
		return;
	}
	LinkRules();
	TickFlight();
	Y = FloorAt(Location) + (Location == SD2Location::Ring && Ring ? Ring->MatOffset : 0); // FUN_8002C840; in the ring it bounces with the mat
	Runner.Tick(this);
	UpdateModel();
	BuildSpheres();
	bHadATurn = true;
	AfterTick();
}

void FSD2Prop::AfterTick()
{
	if (Rules.DrivesBy != 0)
	{
		// a car's balls are in front of it, side by side
		for (int32 k = 0; k < NumSpheres; ++k)
		{
			Spheres[k] = FVector(X + 1000 * (k - 1), Y, Z + 1000);
		}
	}
	if (Runner.Id == SD2::Motions().Things.Flies && VZ == 0)
	{
		Flags &= ~SD2Flags::Attacking;                           // it only falls: it hits nobody
	}
}

void FSD2Prop::LateStep()
{
	bFlashNow = false;
	if (Flash > 0)
	{
		--Flash;
		bFlashNow = Coin() != 0;
	}
	LinkRules();
	auto Points = [this](TArray<FSD2Sphere>& Out, const FSD2ItemHitShape& Shape)
	{
		for (const FIntVector& P : Shape.Points)
		{
			FSD2Sphere& S = Out.AddDefaulted_GetRef();
			S.Center = FSD2MotionPose::MulPoint(ModelR, ModelT, P);
			S.Radius = (float)Shape.Radius;
		}
	};
	AttackVolume.Reset();
	BodyVolume.Reset();
	if (Flags & SD2Flags::Attacking)
	{
		Points(AttackVolume, HitShape);                          // FUN_8002CA18
	}
	if (!(Flags & SD2Flags::Grappled))
	{
		Points(BodyVolume, Rules.Body);                          // FUN_8002EA44
	}
	if (Rules.ScreenCorners.Num() == 3 && bHadATurn && (Flags & SD2Flags::Solid) && IsSeen)
	{
		bScreenSeen = IsSeen(ModelR, ModelT, Rules.ScreenCorners);
	}
	if (bScreenSeen)
	{
		bBrightNow = Coin() != 0;                                // the picture is only drawn (and flickers) when it faces the camera
	}
}

void FSD2Prop::OnTouchedMan(FSD2Fighter& Man, const FVector& Contact, uint8 Parts)
{
	const USD2StateMotions& Mo = SD2::Motions();
	Sound(HitSound);                                             // whatever comes of it
	bHitSomething = true;
	if (Rules.DrivesBy != 0)
	{
		// run over: a man who pins somebody only lets go of him
		if ((Man.Flags & SD2Flags::HoldEnded) == SD2Flags::PinHold)
		{
			Man.Sparks(Contact, FSD2Fighter::SparksOf(FSD2Fighter::ItemRecord()));
			(Man.Partner ? *Man.Partner : Man).Stun = 0;
		}
		else
		{
			const FIntVector C = Whole(Man.Centre);
			Man.Loco.Facing = (int16)(-0x400 - FSD2Locomotion::RAtan2(C.Z - Z, C.X - X));
			Man.StartPlain(Mo.Hits.FromBehind);
		}
		return;
	}
	FBox2D Box(ForceInit);
	for (const FSD2Sphere& S : AttackVolume)
	{
		Box += FVector2D(S.Center.X - S.Radius, S.Center.Z - S.Radius);
		Box += FVector2D(S.Center.X + S.Radius, S.Center.Z + S.Radius);
	}
	const FVector2D Mid = Box.GetCenter();
	const FVector From(FMath::FloorToDouble(Mid.X), Contact.Y, FMath::FloorToDouble(Mid.Y));
	Man.TakeItemHit(Holder, Contact, Parts, &From);
}

// ------------------------------------------------------------------------------------------ questions

bool FSD2Prop::IsPickable() const
{
	return !bOccupied && Rules.bCanBePickedUp && (Record == 0 || Rules.bPickedUpInBothShapes) && (Runner.Id == SD2::Motions().Things.Rests || Runner.Id == SD2::Motions().Things.Stands);
}

ESD2PropState FSD2Prop::GetState() const
{
	return Record == 1 && !Rules.bPickedUpInBothShapes ? ESD2PropState::Broken
		: Carrier && IsLinked() ? ESD2PropState::Carried
		: bOccupied ? ESD2PropState::Occupied
		: Runner.Id == SD2::Motions().Things.Flies || Runner.Id == SD2::Motions().Things.Slides ? ESD2PropState::Flying
		: Runner.Id < 0 ? ESD2PropState::Fixed
		: ESD2PropState::Resting;
}

int32 FSD2Prop::RandByte()
{
	static FSD2Rng Own;
	return (Rng ? *Rng : Own).Next();
}

void FSD2Prop::Sound(int32 Id, int32 Volume) const
{
	if (Id > 0 && OnSound)
	{
		OnSound(Id, Volume);
	}
}

// ------------------------------------------------------------------------------------------ the casket

int32 FSD2Casket::HealthLevel5(const FSD2Fighter& W)
{
	// FUN_8005078C(W + 0x68): the parts' hp summed (then clamped at 0) as a percentage of their maxima
	int32 Sum = 0, Max = 0;
	for (int32 k = 0; k < 4; ++k)
	{
		Sum += W.Hp[k];
		Max += W.HpMax[k];
	}
	const int32 Pct = FMath::Max(0, Sum) * 100 / FMath::Max(1, Max);
	int32 Level = 0;
	for (const int32 Below : SD2::Fight().Casket.ConditionBelow)
	{
		Level += Pct < Below ? 1 : 0;
	}
	return Level;
}

void FSD2Casket::PutIn(FSD2Fighter& W)
{
	const USD2StateMotions& Mo = SD2::Motions();
	W.SlotProp = this;
	W.StartPlain(Mo.Casket.FallsIn);
}

// ------------------------------------------------------------------------------------------ actors

ASD2PropActor::ASD2PropActor()
{
	PrimaryActorTick.bCanEverTick = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(true);
}

FVector ASD2PropActor::PsxToLocal(const FVector& P) const
{
	// the imported meshes' frame (like ASD2Venue / ASD2Ring): PS1 (x, y, z) -> (x, -z, -(y - mat)) cm
	return FVector(P.X, -P.Z, -(P.Y - SD2::MatY)) * SD2::UnitToCm;
}

int32 ASD2PropActor::GetItemNumber() const
{
	return Item ? Item->Number : DefaultItem();
}

FSD2Prop* ASD2PropActor::GetLogic()
{
	if (!Logic)
	{
		Logic = MakeLogic();
		if (Logic)
		{
			PlaceLogic();
			Logic->OnEvent = [this](FName Event, int32 Value) { OnPropEvent.Broadcast(Event, Value); };
			Logic->OnSound = [this](int32 Id, int32 Volume) { USD2SoundSubsystem::PlayIn(this, Id, Volume); };
			CurPos = PrevPos = Logic->MeshPlace();
			CurRot = PrevRot = Logic->MeshTurn();
			State = Logic->GetState();
		}
	}
	return Logic.Get();
}

void ASD2PropActor::PlaceLogic()
{
	Logic->Place(PlacementXZ.X, PlacementXZ.Y, PlacementFacing);
}

void ASD2PropActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Root->SetRelativeRotation(FRotator(0.0f, MeshYawOffset, 0.0f));
	if (!Item && DefaultItem() != 0)
	{
		Item = USD2ItemLibrary::FindItem(DefaultItem());
	}
	if (Item && NormalMesh.IsNull())
	{
		NormalMesh = Item->Mesh;
	}
	if (Item && AlternateMesh.IsNull())
	{
		AlternateMesh = Item->SecondMesh;
	}
	ShownRecord = -1;
	ApplyRecord(0);
	Mesh->SetRelativeLocation(PsxToLocal(FVector(PlacementXZ.X, 0.0, PlacementXZ.Y)));
	Mesh->SetRelativeRotation(FRotator(0.0f, PlacementFacing * 360.0f / 4096.0f, 0.0f));
}

void ASD2PropActor::BeginPlay()
{
	Super::BeginPlay();
	GetLogic();
	Present(1.0f);
}

void ASD2PropActor::EndPlay(const EEndPlayReason::Type Why)
{
	if (USD2ModelLight* Models = USD2ModelLight::Get(this))
	{
		Models->SetGlows(this, {});
	}
	Super::EndPlay(Why);
}

void ASD2PropActor::ApplyRecord(int32 Record)
{
	if (Record == ShownRecord)
	{
		return;
	}
	ShownRecord = Record;
	const TSoftObjectPtr<UStaticMesh>& Want = (Record == 1 && !AlternateMesh.IsNull()) ? AlternateMesh : NormalMesh;
	Mesh->SetStaticMesh(Want.LoadSynchronous());
}

void ASD2PropActor::GameFrame(const TArray<FSD2Fighter*>& Fighters)
{
	if (FSD2Prop* L = GetLogic())
	{
		L->GameFrame(Fighters);
	}
}

void ASD2PropActor::EndGameFrame()
{
	const FSD2Prop* L = GetLogic();
	if (!L)
	{
		return;
	}
	const bool bDrawn = (L->Flags & SD2Flags::Solid) != 0;
	const bool bCut = L->Placements != SeenPlacements || (bDrawn && !bWasDrawn) || (L->Carrier && L->Carrier->Drawn.bCut);
	SeenPlacements = L->Placements;
	bWasDrawn = bDrawn;
	PrevPos = CurPos;
	PrevRot = CurRot;
	CurPos = L->MeshPlace();
	CurRot = L->MeshTurn();
	bWasCut = false;
	if (bCut)
	{
		CutPresentation();
	}
	Raised.Frame(L->Arena ? L->Arena->ShownAbove(L->X, L->Z) * SD2::UnitToCm : 0.0);
	const ESD2PropState Now = L->GetState();
	if (Now != State)
	{
		const ESD2PropState Old = State;
		State = Now;
		OnStateChanged.Broadcast(Old, Now);
	}
}

void ASD2PropActor::CutPresentation()
{
	PrevPos = CurPos;
	PrevRot = CurRot;
	Raised.Cut();
	bWasCut = true;
}

void ASD2PropActor::Present(float Alpha)
{
	const FSD2Prop* L = GetLogic();
	if (!L)
	{
		return;
	}
	const float A = FMath::Clamp(Alpha, 0.0f, 1.0f);
	const FVector P = FMath::Lerp(PrevPos, CurPos, A);
	const float Above = Raised.Show(A, GetWorld() ? GetWorld()->GetDeltaSeconds() : 1.0f);
	Mesh->SetRelativeLocation(PsxToLocal(P) + FVector(0.0, 0.0, L->Carrier ? L->Carrier->Drawn.Raised : Above));
	Mesh->SetRelativeRotation(SD2::PsxTurnToMesh(FQuat::Slerp(PrevRot, CurRot, A)));
	SyncModel();
	ApplyRecord(L->Record);
	USD2ModelLight::LightAsThing(*Mesh, !L->bUnlit);
	SyncScreen(*L);
	SyncAlarm(*L);
	SyncDrawn();
}

UStaticMeshComponent* ASD2PropActor::AddPart(UStaticMesh* Part)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetupAttachment(Mesh);
	C->SetStaticMesh(Part);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(false);
	C->RegisterComponent();
	return C;
}

void ASD2PropActor::SyncScreen(const FSD2Prop& L)
{
	// FUN_8002EAC4: a TV set that has fallen off the wall goes on showing the match
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	UStaticMesh* Want = L.Rules.Screen.IsNull() ? nullptr : L.Rules.Screen.LoadSynchronous();
	if (Want && ScreenPicture && Catalog)
	{
		ScreenPicture->SetScalarParameterValue(TEXT("Brightness"), L.bBrightNow ? Catalog->Screens.Bright : Catalog->Screens.Dark);
	}
	if (Want == (ScreenPart ? ScreenPart->GetStaticMesh() : nullptr))
	{
		return;
	}
	if (!ScreenPart)
	{
		ScreenPart = AddPart(Want);
	}
	ScreenPart->SetStaticMesh(Want);
	if (Want)
	{
		ScreenPicture = ASD2Venue::MakeScreen(this, ASD2Venue::FindLivePicture(GetWorld()), false);
		ScreenPart->SetMaterial(0, ScreenPicture);
	}
}

void ASD2PropActor::SyncAlarm(const FSD2Prop& L)
{
	// FUN_8002D11C: the head lamps of a parked car
	const FSD2ThingAlarm& Alarm = L.Rules.Alarm;
	if (L.bFlashNow && Beams.Num() < Alarm.Lamps.Num())
	{
		for (int32 i = Beams.Num(); i < Alarm.Lamps.Num(); ++i)
		{
			UStaticMeshComponent* Beam = AddPart(Alarm.Beam.LoadSynchronous());
			Beam->SetRelativeLocation(FVector(Alarm.Lamps[i].X, -Alarm.Lamps[i].Z, -Alarm.Lamps[i].Y) * SD2::UnitToCm);
			Beam->SetRelativeRotation(FRotator(0.0f, Alarm.BeamFacing * 360.0f / 4096.0f, 0.0f));
			Beams.Add(Beam);
		}
	}
	for (UStaticMeshComponent* Beam : Beams)
	{
		Beam->SetVisibility(L.bFlashNow);
	}
	if (bAlarmGlows != L.bFlashNow)
	{
		bAlarmGlows = L.bFlashNow;
		if (USD2ModelLight* Models = USD2ModelLight::Get(this))
		{
			Models->SetGlows(this, bAlarmGlows ? TArray<FSD2Glow>{ { L.ModelT, Alarm.Light } } : TArray<FSD2Glow>());
		}
	}
}

void ASD2PropActor::SyncDrawn()
{
	const FSD2Prop* L = GetLogic();
	const bool bDrawn = !L || (L->Flags & SD2Flags::Solid) != 0;
	if (IsHidden() == bDrawn)
	{
		SetActorHiddenInGame(!bDrawn);
	}
}

ASD2PropActor* ASD2PropActor::SpawnItem(UWorld* World, const USD2ItemData* Item, FIntPoint Spot, int32 Facing)
{
	ASD2PropActor* P = World && Item && Item->ActorClass ? World->SpawnActorDeferred<ASD2PropActor>(Item->ActorClass, FTransform::Identity,
		nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn) : nullptr;
	if (P)
	{
		P->Item = Item;
		P->PlacementXZ = Spot;
		P->PlacementFacing = Facing;
		P->FinishSpawning(FTransform::Identity);
	}
	return P;
}

TUniquePtr<FSD2Prop> ASD2PropActor::MakeItemLogic(const USD2ItemData* Item)
{
	if (!Item || !Item->ActorClass)
	{
		return nullptr;
	}
	ASD2PropActor* P = NewObject<ASD2PropActor>(GetTransientPackage(), Item->ActorClass);
	P->Item = Item;
	return P->MakeLogic();
}

void ASD2WeaponActor::SyncModel()
{
	// FUN_80017278 (HARDCORE, the swap under the ring) replaces the item of the slot by a new one of another type: the
	// port re-types the slot's logic in place (FSD2Prop::Retype), the actor follows with that item's model
	const FSD2Prop* L = Logic.Get();
	if (L && L->Type != GetItemNumber())
	{
		if (const USD2ItemData* Now = USD2ItemLibrary::FindItem(L->Type))
		{
			Item = Now;
			NormalMesh = Now->Mesh;
			AlternateMesh = Now->SecondMesh;
			ShownRecord = -1;
		}
	}
}

void ASD2PropActor::DebugPlace(int32 X, int32 Z, int32 Facing)
{
	FSD2Prop* L = GetLogic();
	if (!L || L->Carrier)
	{
		return;
	}
	L->Location = (FMath::Max(FMath::Abs(X), FMath::Abs(Z)) <= SD2::Places().Ropes) ? 0 : 1;
	L->Place(X, Z, Facing);
	L->GameFrame({});
	PrevPos = CurPos = L->MeshPlace();
	PrevRot = CurRot = L->MeshTurn();
	Present(1.0f);
}

FString ASD2PropActor::GetDebugState()
{
	const FSD2Prop* L = GetLogic();
	return L ? FString::Printf(TEXT("type=%x state=%d mot=%x/%d/%d f=%d rec=%d x=%d z=%d y=%d face=%d loc=%d occ=%d"), L->Type, (int32)L->GetState(),
		L->Runner.Id, L->Runner.Var, L->Runner.Sel, L->Runner.Frame, L->Record, L->X, L->Z, L->Y, L->Facing, L->Location, L->bOccupied ? 1 : 0) : FString();
}
