// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Match/Types/HellInACell/SD2Cell.h"
#include "SD2/Match/Types/HellInACell/SD2CageFeature.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Core/SD2Math.h"
#include "SD2/Arena/SD2RingSim.h"
#include "SD2/Arena/SD2ArenaTypes.h"
#include "SD2/Data/SD2StateMotions.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

namespace
{
	/** DAT_80080D7C: the middle of the wall on a side, where its door stands */
	int32 DoorX(int32 Side) { return Side == 1 ? -SD2::Places().CellRoof : Side == 3 ? SD2::Places().CellRoof : 0; }
	int32 DoorZ(int32 Side) { return Side == 0 ? -SD2::Places().CellRoof : Side == 2 ? SD2::Places().CellRoof : 0; }

	/** FUN_80033DBC's shake: over its whole time (60 frames) the wave sin((t * 0x10000 / 60 + 0xC00) as a 16-bit angle) >> 6 (rounded
	 *  toward zero), scaled by (t + 10) / 60; 0 once the timer is out */
	int32 ShakeWave(int32 T)
	{
		// DAT_800856DC: the wave itself, written for every step of a running timer, the one that reaches 0 too (-63)
		const int32 A = (int16)((T * 0x10000) / FMath::Max(1, SD2::Fight().Cage.Shakes) + 0xC00);
		int32 S, C;
		SD2::SinCos(A & 0xFFF, S, C);
		return S < 0 ? (S + 0x3F) >> 6 : S >> 6;
	}

	int32 ShakeAmp(int32 T)
	{
		if (T <= 0)
		{
			return 0;
		}
		return ShakeWave(T) * (T + 10) / FMath::Max(1, SD2::Fight().Cage.Shakes);
	}

	FVector PsxToLocal(const FVector& P)
	{
		return FVector(P.X, -P.Z, -(P.Y - SD2::MatY)) * SD2::UnitToCm;
	}
}

// ------------------------------------------------------------------------------------------ cell state

bool FSD2Cell::AtDoor(int32 X, int32 Z, int32 Side)
{
	// FUN_8003FADC: the anchor turned by -side quarter turns: across that side (x) within the door
	int32 LX, LZ;
	FSD2RingSim::ToSideFrame(Side & 3, X, Z, LX, LZ);
	return FMath::Abs(LX) <= SD2::Places().CellDoor;
}

bool FSD2Cell::AtDoor(const FSD2Fighter& W, int32 Side)
{
	return AtDoor(W.Loco.X, W.Loco.Z, Side);
}

bool FSD2Cell::DoorOpen(const FSD2Fighter& W, int32 Side) const
{
	return Door[Side & 3] == 1 && AtDoor(W, Side);
}

int32 FSD2Cell::DominantSide(int32 X, int32 Z)
{
	// FUN_8003FB70 -> W+0x580
	if (FMath::Abs(Z) < FMath::Abs(X))
	{
		return X < 0 ? 1 : 3;
	}
	return Z < 0 ? 0 : 2;
}

bool FSD2Cell::KnockDoorOut(int32 Side)
{
	Side &= 3;
	if (Door[Side] != 0)
	{
		return false;
	}
	Door[Side] = 1;
	if (Panels[Side])
	{
		Panels[Side]->KnockOut();
	}
	return true;
}

bool FSD2Cell::BreakRoof()
{
	if (bRoofBroken)
	{
		return false;
	}
	bRoofBroken = true;
	if (Panels[4])
	{
		Panels[4]->Location = SD2Location::Ring;                 // PTR 0x80080678[0x19] = 0: it falls into the ring
		Panels[4]->KnockOut();
	}
	return true;
}

void FSD2Cell::MendRoof()
{
	bRoofBroken = false;
	if (Panels[4])
	{
		Panels[4]->PutInItsFrame();
	}
}

void FSD2Cell::Tick(const TArray<FSD2Fighter*>& Men, const TArray<FSD2Prop*>& Things)
{
	// FUN_8001B7D4: the box round everything that can hit somebody, as the end of the last frame left it. A wall it reaches past starts its
	// shake, unless it is still in the first half of one
	int32 MinX = MAX_int16, MaxX = MIN_int16, MinZ = MAX_int16, MaxZ = MIN_int16;
	auto Grow = [&](const TArray<FSD2Sphere>& Volume)
	{
		for (const FSD2Sphere& S : Volume)
		{
			const int32 X = FMath::FloorToInt32(S.Center.X), Z = FMath::FloorToInt32(S.Center.Z), R = (int32)S.Radius;
			MinX = FMath::Min(MinX, X - R);
			MaxX = FMath::Max(MaxX, X + R);
			MinZ = FMath::Min(MinZ, Z - R);
			MaxZ = FMath::Max(MaxZ, Z + R);
		}
	};
	for (const FSD2Fighter* F : Men)
	{
		if (F)
		{
			Grow(F->AttackVolumes);
		}
	}
	for (const FSD2Prop* P : Things)
	{
		Grow(P->AttackVolume);
	}
	const int32 Edge = SD2::Places().Edge;
	const bool bReached[4] = { MinZ < -Edge, MinX < -Edge, MaxZ > Edge, MaxX > Edge };
	for (int32 i = 0; i < 4; ++i)
	{
		if (bReached[i] && WallShake[i] < SD2::Fight().Cage.ShakesAgain)
		{
			WallShake[i] = SD2::Fight().Cage.Shakes;
		}
	}
	// the walls move along their normals: -z wall +z, -x wall +x, +z wall -z, +x wall -x; a door still in its frame moves with its wall,
	// the hatch with the roof
	for (int32 i = 0; i < 4; ++i)
	{
		if (WallShake[i] > 0)
		{
			--WallShake[i];
			WallWave[i] = ShakeWave(WallShake[i]);
			WallOffset[i] = ShakeAmp(WallShake[i]);
			if (Panels[i])
			{
				const int32 In = i < 2 ? WallOffset[i] : -WallOffset[i];
				Panels[i]->Shake((i & 1) ? In : 0, 0, (i & 1) ? 0 : In);
			}
		}
	}
	if (RoofShake > 0)
	{
		--RoofShake;
		RoofOffset = ShakeAmp(RoofShake);
		if (Panels[4])
		{
			Panels[4]->Shake(0, RoofOffset, 0);
		}
	}
}

// ------------------------------------------------------------------------------------------ door / hatch items

FSD2CellPanel::FSD2CellPanel(int32 InSlot)
	: FSD2Prop(InSlot < 4 ? SD2Item::CellDoor : SD2Item::CellHatch)
{
	Slot = InSlot;
	bCageRules = true;
	PutInItsFrame();
}

void FSD2CellPanel::PutInItsFrame()
{
	// FUN_800172A4: a door stands up in the opening of its wall, the hatch lies in the hole of the roof
	const USD2StateMotions& Mo = SD2::Motions();
	Start(Mo.Things.InItsFrame);
	Flags |= SD2Flags::NoCollide | SD2Flags::NoBoundary;
	if (Slot < 4)
	{
		const SD2::FFixedMatrix M = SD2::RotMatrixXYZ(0, (int16)(Slot * 0x400 - 0x400), -0x400);
		FSD2Mat3 R;
		for (int32 i = 0; i < 9; ++i)
		{
			R.M[i] = M.R[i / 3][i % 3];
		}
		Runner.Pose.SetJoint(0, R);
	}
	Shake(0, 0, 0);
	Place(DoorX(Slot), DoorZ(Slot), 0);
}

void FSD2CellPanel::Shake(int32 ByX, int32 ByY, int32 ByZ)
{
	if (IsFixed())
	{
		FSD2MotionPose& P = Runner.Pose;
		P.RootStart = P.RootTarget = FIntVector(ByX, (Slot < 4 ? FSD2Cell::DoorY : FSD2Cell::RoofY) + ByY, ByZ);
	}
}

void FSD2CellPanel::KnockOut()
{
	const USD2StateMotions& Mo = SD2::Motions();
	if (IsFixed())
	{
		Start(Mo.Things.Flies);
		Event(TEXT("Knocked"), Slot);
	}
}

// ------------------------------------------------------------------------------------------ actors

ASD2CellActor::ASD2CellActor()
{
	PrimaryActorTick.bCanEverTick = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	for (int32 i = 0; i < 4; ++i)
	{
		UStaticMeshComponent* W = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Wall%d"), i));
		W->SetupAttachment(Root);
		W->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		W->SetCastShadow(true);
		Walls.Add(W);
	}
	Roof = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Roof"));
	Roof->SetupAttachment(Root);
	Roof->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Roof->SetCastShadow(true);
}

const USD2CellFeature* ASD2CellActor::GetCell() const
{
	return Cast<USD2CellFeature>(Built);
}

void ASD2CellActor::BeginPlay()
{
	Super::BeginPlay();
	// the props' frame: the imported meshes face local +Y, the root turned 90 degrees (ASD2PropActor::MeshYawOffset)
	Root->SetRelativeRotation(FRotator(0.0f, 90.0f, 0.0f));
	if (!Built)
	{
		return;
	}
	for (UStaticMeshComponent* W : Walls)
	{
		W->SetStaticMesh(Built->Side.LoadSynchronous());
	}
	// FUN_80034454 with BB and not C9: STG2/CAG2 records 0..2 once per side at yaw side * 0x400 (DAT_8008C318[side + 4 k]);
	// record 0 is the one that shakes
	for (const TSoftObjectPtr<UStaticMesh>& Part : Built->FixedParts)
	{
		for (int32 Side = 0; Side < 4; ++Side)
		{
			UStaticMeshComponent* P = NewObject<UStaticMeshComponent>(this);
			P->SetupAttachment(Root);
			P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			P->SetCastShadow(true);
			P->SetStaticMesh(Part.LoadSynchronous());
			// the meshes' origin is the PS1 floor (y 0, the mat at -1200): placed at the ring origin like the walls (Present),
			// else the rails and the door frame float 1200 units (120 cm) above the bars
			P->SetRelativeLocation(PsxToLocal(FVector::ZeroVector));
			P->SetRelativeRotation(FRotator(0.0f, Side * 90.0f, 0.0f));
			P->RegisterComponent();
			CageParts.Add(P);
		}
	}
	Roof->SetVisibility(GetCell() != nullptr);
	if (const USD2CellFeature* AsCell = GetCell())
	{
		Roof->SetStaticMesh(AsCell->Roof.LoadSynchronous());
	}
	Present(1.0f);
}

void ASD2CellActor::Setup()
{
	UWorld* World = GetWorld();
	const USD2CellFeature* AsCell = GetCell();
	if (!World || PanelActors.Num() > 0 || !AsCell)
	{
		return;                                                  // (the steel cage has no items: FUN_800172A4 makes them for C9)
	}
	for (int32 i = 0; i < 5; ++i)
	{
		ASD2CellPanelActor* P = World->SpawnActorDeferred<ASD2CellPanelActor>(ASD2CellPanelActor::StaticClass(), FTransform::Identity,
			this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!P)
		{
			continue;
		}
		P->PanelSlot = i;
		P->PlacementXZ = FIntPoint(DoorX(i), DoorZ(i));
		P->Item = i < 4 ? AsCell->Door : AsCell->Hatch;
		P->FinishSpawning(FTransform::Identity);
		PanelActors.Add(P);
		Cell.Panels[i] = static_cast<FSD2CellPanel*>(P->GetLogic());
	}
}

void ASD2CellActor::Present(float Alpha)
{
	// the walls (yaw 0 / 0x400 / 0x800 / 0xC00 about the ring centre) and the roof, each at its shake offset of the last frame
	for (int32 i = 0; i < Walls.Num(); ++i)
	{
		const int32 O = Cell.WallOffset[i];
		const FVector Off(i == 1 ? O : i == 3 ? -O : 0, 0.0, i == 0 ? O : i == 2 ? -O : 0);
		Walls[i]->SetRelativeLocation(PsxToLocal(Off));
		Walls[i]->SetRelativeRotation(FRotator(0.0f, i * 90.0f, 0.0f));   // a PS1 yaw maps to +yaw in the props' frame
	}
	Roof->SetRelativeLocation(PsxToLocal(FVector(0.0, Cell.RoofOffset, 0.0)));
	Roof->SetRelativeRotation(FQuat::Identity);
}

void ASD2CellActor::SetCellVisible(bool bVisible)
{
	SetActorHiddenInGame(!bVisible);
	for (ASD2CellPanelActor* P : PanelActors)
	{
		if (IsValid(P))
		{
			P->SetActorHiddenInGame(!bVisible);
		}
	}
}

ASD2CellActor* ASD2CellActor::SpawnForMatch(UWorld* World, const USD2CageFeature& Feature)
{
	if (!World)
	{
		return nullptr;
	}
	ASD2CellActor* A = World->SpawnActorDeferred<ASD2CellActor>(ASD2CellActor::StaticClass(), FTransform::Identity, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (A)
	{
		A->Built = &Feature;
		A->FinishSpawning(FTransform::Identity);
		A->Setup();
	}
	return A;
}

FString ASD2CellActor::GetDebugState() const
{
	FString S = FString::Printf(TEXT("%s doors %d%d%d%d roof %d shake %d/%d/%d/%d wave %d/%d/%d/%d roof %d"), GetCell() ? TEXT("cell") : TEXT("cage"),
		Cell.Door[0], Cell.Door[1], Cell.Door[2], Cell.Door[3], Cell.bRoofBroken ? 1 : 0, Cell.WallShake[0], Cell.WallShake[1], Cell.WallShake[2],
		Cell.WallShake[3], Cell.WallWave[0], Cell.WallWave[1], Cell.WallWave[2], Cell.WallWave[3], Cell.RoofShake);
	for (int32 i = 0; i < 5; ++i)
	{
		if (const FSD2CellPanel* P = Cell.Panels[i])
		{
			S += FString::Printf(TEXT(" | p%d mot=%x loc=%d (%d,%d,%d)"), i, P->Runner.Id, P->Location, P->X, P->Z, P->Y);
		}
	}
	return S;
}

ASD2CellPanelActor::ASD2CellPanelActor()
{
	MeshYawOffset = 90.0f;
}
