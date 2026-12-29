// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Arena/SD2Arena.h"
#include "SD2/Arena/SD2ArenaData.h"
#include "SD2/Match/SD2MatchRules.h"
#include "SD2/Wrestler/SD2FighterMath.h"
#include "Components/BoxComponent.h"
#include "Components/ArrowComponent.h"
#include "Components/SphereComponent.h"
#include "EngineUtils.h"

void FSD2Boundary::Push(const FVector& C, FIntVector& P, uint8& Res161, uint8& Res160) const
{
	// FUN_80036380, one record {type, x0, z0, x1, z1} against the sphere centre (the radius is not used)
	const int32 PX = (int16)FMath::FloorToInt32(C.X), PZ = (int16)FMath::FloorToInt32(C.Z);
	switch (Kind)
	{
	case ESD2BoundaryKind::KeepInside:
		// type 0: each axis back inside, res161 = 1 (the id is not used)
		if (PX < X0) { P.X = X0 - PX; Res161 = 1; }
		if (X1 < PX) { P.X = X1 - PX; Res161 = 1; }
		if (PZ < Z0) { P.Z = Z0 - PZ; Res161 = 1; }
		if (Z1 < PZ) { P.Z = Z1 - PZ; Res161 = 1; }
		return;
	case ESD2BoundaryKind::KeepOutside:
	case ESD2BoundaryKind::Apron:
	{
		// type 1: strictly inside -> out through the nearer x side or the nearer z side (ties: the min side, then z)
		if (!(X0 < PX && PX < X1 && Z0 < PZ && PZ < Z1))
		{
			return;
		}
		if (bApronFlag || Kind == ESD2BoundaryKind::Apron) Res160 = 1; else Res161 = Id;
		int32 DX = X0 - PX, DZ = Z0 - PZ;
		if (FMath::Abs(X1 - PX) < FMath::Abs(DX)) DX = X1 - PX;
		if (FMath::Abs(Z1 - PZ) < FMath::Abs(DZ)) DZ = Z1 - PZ;
		if (FMath::Abs(DX) < FMath::Abs(DZ)) P.X = DX; else P.Z = DZ;
		return;
	}
	case ESD2BoundaryKind::Wall:
	default:
	{
		// type 2: into the wall's frame (rotation by -angle about (x0, z0)); behind it (local z < 0) -> onto the plane
		int32 LX, LZ;
		SD2Fight::RotateXZ(-Angle, PX - X0, PZ - Z0, LX, LZ);
		if (LZ < 0)
		{
			int32 BX, BZ;
			SD2Fight::RotateXZ(Angle, LX, 0, BX, BZ);
			P.X = X0 + BX - PX;
			P.Z = Z0 + BZ - PZ;
		}
		return;
	}
	}
}

bool FSD2ClimbRegion::Contains(double PX, double PZ) const
{
	// FUN_80025488 {x, z, w, d}: strictly inside the rect
	const int32 AX = FMath::Min(X, X + W), BX = FMath::Max(X, X + W), AZ = FMath::Min(Z, Z + D), BZ = FMath::Max(Z, Z + D);
	const int32 IX = (int16)FMath::RoundToInt(PX), IZ = (int16)FMath::RoundToInt(PZ);
	return AX < IX && IX < BX && AZ < IZ && IZ < BZ;
}

const TArray<FSD2Boundary>* FSD2Arena::SelectList(uint8 Location, uint32 Flags, double X) const
{
	if (!Lower)
	{
		return &Floor;                                           // FUN_80036B58: *(0x80086588 + 4 * stage)
	}
	// FUN_80036A84 (flag 0x1000 of W+0xAC; x = the tested sphere centre)
	const bool bInTheAir = (Flags & SD2Flags::NoBoundary) != 0;
	if (Location == SD2Location::Backstage)
	{
		return bInTheAir ? &Lower->OverTheEdge : &Floor;
	}
	if (Location == SD2Location::Pit)
	{
		return &(bInTheAir ? Lower->SidesInTheAir : Lower->Sides)[X < 0 ? 0 : 1];
	}
	return nullptr;
}

uint8 FSD2Arena::BackstageLocation(double X, double Z) const
{
	const bool bDown = Lower && FMath::Abs((int32)(int16)FMath::RoundToInt(X)) >= Lower->FromX && (int16)FMath::RoundToInt(Z) < Lower->BeforeZ;
	return bDown ? SD2Location::Pit : SD2Location::Backstage;
}

double FSD2Arena::ShownAbove(double X, double Z) const
{
	const FSD2RaisedFloor* R = Raised.FindByPredicate([X, Z](const FSD2RaisedFloor& F) { return F.Contains(X, Z); });
	return R ? R->HeightAt(Z) : 0.0;
}

void FSD2ShownHeight::Frame(double Now)
{
	const float Before = To;
	To = (float)Now;
	const bool bStep = bSet && FMath::Abs(To - Before) > 5.0f;       // (a man who runs down the ramp gets 3.2 cm lower in a frame)
	Step += bStep ? Before - To : 0.0f;
	From = bSet && !bStep ? Before : To;
	bSet = true;
}

float FSD2ShownHeight::Show(float Alpha, float DeltaSeconds)
{
	Step = FMath::FInterpTo(Step, 0.0f, DeltaSeconds, 12.0f);
	return FMath::Lerp(From, To, Alpha) + Step;
}

void FSD2ShownHeight::Cut()
{
	From = To;
	Step = 0.0f;
	bSet = false;
}

const FSD2Arena& FSD2Arena::Default()
{
	static FSD2Arena Arena;
	static TOptional<uint32> Made;
	if (!Made || *Made != USD2DataAsset::GetRevision())
	{
		Made = USD2DataAsset::GetRevision();
		const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
		const USD2ArenaData* First = Catalog ? Catalog->FindArena(0) : nullptr;
		Arena = First ? First->MakeArena(FSD2MatchRules::Default()) : FSD2Arena();
	}
	return Arena;
}

bool FSD2Arena::TakeFromWorld(const UWorld* World)
{
	TArray<FSD2Boundary> Own;
	for (TActorIterator<ASD2BoundaryVolume> It(World); It; ++It)
	{
		const FSD2Boundary B = It->ToBoundary();
		if (B.Kind == ESD2BoundaryKind::Apron)
		{
			Apron = B;
		}
		else
		{
			Own.Add(B);
		}
	}
	for (TActorIterator<ASD2ObstacleVolume> It(World); It; ++It)
	{
		Obstacles.Add(It->ToObstacle());
	}
	if (Own.Num() == 0)
	{
		return false;
	}
	Floor = MoveTemp(Own);
	return true;
}

// ------------------------------------------------------------------------------------------ volume actor

ASD2BoundaryVolume::ASD2BoundaryVolume()
{
	PrimaryActorTick.bCanEverTick = false;
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Box->SetBoxExtent(FVector(100.0, 100.0, 120.0));
	Box->ShapeColor = FColor(255, 160, 0);
	Box->SetHiddenInGame(true);
	RootComponent = Box;
	Arrow = CreateDefaultSubobject<UArrowComponent>(TEXT("Arrow"));
	Arrow->SetupAttachment(Box);
	Arrow->SetHiddenInGame(true);
}

FSD2Boundary ASD2BoundaryVolume::ToBoundary() const
{
	// Unreal X = game z, Unreal Y = game x (cm -> game units x10, SD2::PsxToWorld)
	FSD2Boundary B;
	B.Kind = Kind;
	B.Id = (uint8)Id;
	B.bApronFlag = bApronFlag;
	const FVector C = Box->GetComponentLocation();
	const FVector E = Box->GetScaledBoxExtent();
	const double S = 1.0 / SD2::UnitToCm;
	if (Kind == ESD2BoundaryKind::Wall)
	{
		B.X0 = FMath::RoundToInt(C.Y * S);
		B.Z0 = FMath::RoundToInt(C.X * S);
		B.Angle = FMath::RoundToInt(GetActorRotation().Yaw * 4096.0 / 360.0) & 0xFFF;
		return B;
	}
	B.X0 = FMath::RoundToInt((C.Y - E.Y) * S);
	B.X1 = FMath::RoundToInt((C.Y + E.Y) * S);
	B.Z0 = FMath::RoundToInt((C.X - E.X) * S);
	B.Z1 = FMath::RoundToInt((C.X + E.X) * S);
	return B;
}

void ASD2BoundaryVolume::FromBoundary(const FSD2Boundary& B)
{
	Kind = B.Kind;
	Id = B.Id;
	bApronFlag = B.bApronFlag;
	const double S = SD2::UnitToCm;
	if (B.Kind == ESD2BoundaryKind::Wall)
	{
		SetActorLocationAndRotation(FVector(B.Z0 * S, B.X0 * S, 120.0), FRotator(0.0, B.Angle * 360.0 / 4096.0, 0.0));
		Box->SetBoxExtent(FVector(10.0, 300.0, 120.0));
		return;
	}
	SetActorLocationAndRotation(FVector((B.Z0 + B.Z1) * 0.5 * S, (B.X0 + B.X1) * 0.5 * S, 120.0), FRotator::ZeroRotator);
	Box->SetBoxExtent(FVector((B.Z1 - B.Z0) * 0.5 * S, (B.X1 - B.X0) * 0.5 * S, 120.0));
}

TArray<AActor*> ASD2BoundaryVolume::SpawnArena(UWorld* World, const FSD2Arena& Arena)
{
	TArray<AActor*> Out;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto Spawn = [&](const FSD2Boundary& B)
	{
		if (ASD2BoundaryVolume* V = World->SpawnActor<ASD2BoundaryVolume>(ASD2BoundaryVolume::StaticClass(), FTransform::Identity, Params))
		{
			V->FromBoundary(B);
			Out.Add(V);
		}
	};
	for (const FSD2Boundary& B : Arena.Floor)
	{
		Spawn(B);
	}
	if (Arena.bHasRing)
	{
		Spawn(Arena.Apron);
	}
	for (const FSD2Obstacle& O : Arena.Obstacles)
	{
		if (ASD2ObstacleVolume* V = World->SpawnActor<ASD2ObstacleVolume>(ASD2ObstacleVolume::StaticClass(), FTransform::Identity, Params))
		{
			V->FromObstacle(O);
			Out.Add(V);
		}
	}
	return Out;
}

// ------------------------------------------------------------------------------------------ obstacle actor

ASD2ObstacleVolume::ASD2ObstacleVolume()
{
	PrimaryActorTick.bCanEverTick = false;
	Sphere = CreateDefaultSubobject<USphereComponent>(TEXT("Sphere"));
	Sphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sphere->SetSphereRadius(50.0f);
	Sphere->ShapeColor = FColor(255, 60, 60);
	Sphere->SetHiddenInGame(true);
	RootComponent = Sphere;
}

FSD2Obstacle ASD2ObstacleVolume::ToObstacle() const
{
	FSD2Obstacle O;
	O.Center = SD2::WorldToPsx(Sphere->GetComponentLocation());
	O.Radius = FMath::RoundToInt(Sphere->GetScaledSphereRadius() / SD2::UnitToCm);
	return O;
}

void ASD2ObstacleVolume::FromObstacle(const FSD2Obstacle& O)
{
	SetActorLocation(SD2::PsxToWorld(O.Center));
	Sphere->SetSphereRadius(O.Radius * SD2::UnitToCm);
}
