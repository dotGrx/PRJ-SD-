// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Wrestler/SD2Body.h"
#include "SD2/Wrestler/SD2FighterMath.h"
#include "SD2/AI/SD2CpuController.h"
#include "SD2/Arena/SD2Arena.h"
#include "SD2/Arena/SD2RingSim.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Match/Types/HellInACell/SD2Cell.h"

void FSD2Body::CopyBody(const FSD2Body& O)
{
	Flags = O.Flags;
	Location = O.Location;
	Arena = O.Arena;
	Cell = O.Cell;
	Centre = O.Centre;
	for (int32 i = 0; i < UE_ARRAY_COUNT(Spheres); ++i)
	{
		Spheres[i] = O.Spheres[i];
		SphereR[i] = O.SphereR[i];
	}
	NumSpheres = O.NumSpheres;
	BodyRadius = O.BodyRadius;
	Entered = O.Entered;
	Made = O.Made;
	bRopeContact = O.bRopeContact;
	bApronContact = O.bApronContact;
	bRoofHoleContact = O.bRoofHoleContact;
	WallId = O.WallId;
	bSlantedWall = O.bSlantedWall;
	PushAccum = O.PushAccum;
}

void FSD2Body::Unlink()
{
	for (FSD2Body* B : Links)
	{
		B->Links.RemoveAll([this](const FSD2Body* L) { return L == this; });
	}
	Links.Reset();
}

bool FSD2Body::HasPit() const
{
	return Arena && Arena->Lower;
}

int32 FSD2Body::FloorAt(uint8 InLocation) const
{
	return InLocation == SD2Location::Ring ? SD2::MatY : InLocation == SD2Location::Pit && HasPit() ? Arena->Lower->Depth
		: InLocation == SD2Location::CellRoof && !SD2::HasOriginalFaults() ? FSD2Cell::RoofY : 0;
}

void FSD2Body::Push(const FIntVector& V, bool bShare)
{
	if ((Flags & SD2Flags::Immovable) || (!HasPit() && Links.Num() > 0 && (Links[0]->Flags & SD2Flags::Immovable)))
	{
		return;                                                  // bolted, or held by something bolted
	}
	const FVector D(V);
	Centre += D;
	PushAccum += FVector2D(V.X, V.Z);
	MoveAnchor(V);                                               // (the bones stay as the motion step left them)
	for (FVector& S : Spheres)
	{
		S += D;
	}
	if (bShare)
	{
		for (FSD2Body* B : Links)
		{
			B->Push(V, false);
		}
	}
}

void FSD2Body::PushOff(int32 X, int32 Z)
{
	if (Flags & (SD2Flags::Corner | SD2Flags::Immovable | SD2Flags::NoCollide))
	{
		return;
	}
	if (Flags & SD2Flags::RopePass)
	{
		// passing a rope: half, and only along it
		X >>= 1;
		Z >>= 1;
		if (PassingSide() & 1) X = 0; else Z = 0;
	}
	Push(FIntVector(X, 0, Z));
}

FIntVector FSD2Body::BoundaryPush(int32 Ball)
{
	FIntVector P = FIntVector::ZeroValue;
	const bool bPass = (Flags & SD2Flags::RopePass) != 0, bAlongZ = (Flags & SD2Flags::RopeIsX) != 0;
	if (Location == SD2Location::Ring || Location == SD2Location::CellRoof)
	{
		// the ring: the body centre stays inside the rope line; passing a rope frees that axis. The cell roof has a line of its own and,
		// once it is broken, a hole that is kept clear
		if ((Flags & SD2Flags::NoBoundary) || BodyRadius == 0)
		{
			return P;
		}
		const FIntVector C = SD2Fight::Whole(Centre);
		const int32 L = (Location == SD2Location::CellRoof ? SD2::Places().CellRoof : SD2::Places().Ropes) - BodyRadius;
		if (!(bPass && bAlongZ) && FMath::Abs(C.X) > L)
		{
			P.X = (C.X > 0 ? L : -L) - C.X;
			bRopeContact = true;
		}
		if (!(bPass && !bAlongZ) && FMath::Abs(C.Z) > L)
		{
			P.Z = (C.Z > 0 ? L : -L) - C.Z;
			bRopeContact = true;
		}
		constexpr int32 H = FSD2Cell::HoleHalf;
		if (Location == SD2Location::CellRoof && Cell && Cell->bRoofBroken && FMath::Abs(C.X) < H && FMath::Abs(C.Z) < H)
		{
			bRoofHoleContact = true;                             // out along the larger axis
			if (FMath::Abs(C.X) < FMath::Abs(C.Z)) P.Z = (C.Z > 0 ? H : -H) - C.Z; else P.X = (C.X > 0 ? H : -H) - C.X;
		}
		return P;
	}

	if (BodyRadius == 0)
	{
		return P;                                                // (a weapon in somebody's hands)
	}
	const FSD2Arena& A = Arena ? *Arena : FSD2Arena::Default();
	const FVector& At = Spheres[FMath::Clamp(Ball, 0, 2)];
	uint8 Wall = 0, Apron = 0;
	if (A.IsBackstage())
	{
		const TArray<FSD2Boundary>* List = A.SelectList(Location, Flags, At.X);
		for (int32 i = 0; List && i < List->Num(); ++i)
		{
			(*List)[i].Push(At, P, Wall, Apron);
		}
	}
	else
	{
		for (const FSD2Boundary& B : A.Floor)
		{
			B.Push(At, P, Wall, Apron);
		}
		bSlantedWall |= P != FIntVector::ZeroValue && Wall == 0;
		if (!(Flags & SD2Flags::NoBoundary))
		{
			if (!bPass)
			{
				A.Apron.Push(At, P, Wall, Apron);           // the solid ring
			}
			else
			{
				// on his way through the ropes: between the posts
				const FIntVector C = SD2Fight::Whole(At);
				const int32 L = SD2::Places().Ropes - BodyRadius;
				if (!bAlongZ && FMath::Abs(C.X) > L) P.X = (C.X > 0 ? L : -L) - C.X;
				if (bAlongZ && FMath::Abs(C.Z) > L) P.Z = (C.Z > 0 ? L : -L) - C.Z;
			}
		}
	}
	if (Wall)
	{
		WallId = Wall;
	}
	bApronContact |= Apron != 0;
	return P;
}

void FSD2Body::Resolve(const TArray<FSD2Body*>& Bodies)
{
	for (FSD2Body* B : Bodies)
	{
		B->bRopeContact = B->bApronContact = B->bRoofHoleContact = false;
		B->WallId = 0;
		B->bSlantedWall = false;
		B->PushAccum = FVector2D::ZeroVector;
	}
	for (int32 i = 0; i + 1 < Bodies.Num(); ++i)
	{
		FSD2Body& A = *Bodies[i];
		if (!(A.Flags & SD2Flags::Solid) || (A.Flags & SD2Flags::NoCollide) || A.BodyRadius == 0)
		{
			continue;
		}
		for (int32 j = i + 1; j < Bodies.Num(); ++j)
		{
			FSD2Body& B = *Bodies[j];
			if (!(B.Flags & SD2Flags::Solid) || (A.Flags & B.Flags & SD2Flags::Immovable) || A.IsLinkedTo(&B))
			{
				continue;
			}
			for (int32 a = 0; a < A.NumSpheres; ++a)
			{
				for (int32 b = 0; b < B.NumSpheres; ++b)
				{
					// FUN_8001E070: each gets 3/8 of the overlap, straight away from the other
					const FIntVector Pa = SD2Fight::Whole(A.Spheres[a]), Pb = SD2Fight::Whole(B.Spheres[b]);
					const int32 R = A.SphereR[a] + B.SphereR[b];
					const int32 DX = Pb.X - Pa.X, DZ = Pb.Z - Pa.Z, DY = FMath::Abs(Pb.Y - Pa.Y);
					if (DY >= R || (int64)DX * DX + (int64)DZ * DZ >= (int64)R * R)
					{
						continue;
					}
					const int32 D = SD2::Sqrt(DX * DX + DY * DY + DZ * DZ);
					if (D < R)
					{
						int32 X, Z;
						SD2Fight::RotateXZ((-0x400 - FSD2Locomotion::RAtan2(DZ, DX)) & 0xFFF, 0, (int16)(((R - D) * 3) >> 3), X, Z);
						A.PushOff(X, Z);
						B.PushOff(-X, -Z);
					}
				}
			}
		}
	}
	for (FSD2Body* B : Bodies)
	{
		for (int32 k = 0; (B->Flags & SD2Flags::Solid) && k < FMath::Min(B->NumSpheres, 3); ++k)
		{
			const FIntVector P = B->BoundaryPush(k);
			if (P.X != 0 || P.Z != 0)
			{
				B->Push(P);
			}
		}
	}
}
