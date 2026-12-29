// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Arena/SD2Ring.h"
#include "SD2/Arena/SD2ArenaData.h"
#include "SD2/Core/SD2Math.h"
#include "SD2/Data/SD2FightRules.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"

namespace
{
	/** posts in the game's order (0x800865D8); turnbuckle k of post i sits at y = -1540 - 420k */
	/** the turnbuckle at a rope's height in a corner */
	FVector TurnbuckleAt(int32 Corner, int32 Rope)
	{
		const FSD2RingPlaces& Places = SD2::Places();
		return FVector(Corner >= 2 ? Places.Turnbuckles : -Places.Turnbuckles, SD2::Pick(Places.RopeHeights, Rope), Corner == 1 || Corner == 2 ? Places.Turnbuckles : -Places.Turnbuckles);
	}

	/** what every ring is made of */
	FSD2RingParts RingParts()
	{
		const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
		return Catalog ? Catalog->Ring : FSD2RingParts();
	}
}

ASD2Ring::ASD2Ring()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	RingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RingMesh"));
	RingMesh->SetupAttachment(Root);
	RingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Skirt = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Skirt"));
	Skirt->SetupAttachment(Root);
	Skirt->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Skirt->bUseAsyncCooking = true;

	MatMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MatMesh"));
	MatMesh->SetupAttachment(Root);
	MatMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Ropes = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Ropes"));
	Ropes->SetupAttachment(Root);
	Ropes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ropes->bUseAsyncCooking = true;

	for (int32 i = 0; i < FSD2RingSim::NumSides * FSD2RingSim::NumRopes; ++i)
	{
		UStaticMeshComponent* T = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Turnbuckle%d"), i));
		T->SetupAttachment(Root);
		T->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Turnbuckles.Add(T);
	}
}

FVector ASD2Ring::PsxToLocal(const FVector& P) const
{
	// same frame as the imported ring mesh: PS1 (x, y, z) -> (x, -z, -(y - mat)) cm
	return FVector(P.X, -P.Z, -(P.Y - SD2::MatY)) * SD2::UnitToCm;
}

void ASD2Ring::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	Root->SetRelativeRotation(FRotator(0.0f, MeshYawOffset, 0.0f));
	const FSD2RingParts Parts = RingParts();
	RingMesh->SetStaticMesh(Parts.Posts.LoadSynchronous());
	MatMesh->SetStaticMesh(Parts.Mat.LoadSynchronous());
	UStaticMesh* Pad = Parts.Turnbuckle.LoadSynchronous();
	for (int32 c = 0; c < 4; ++c)
	{
		for (int32 r = 0; r < FSD2RingSim::NumRopes; ++r)
		{
			UStaticMeshComponent* T = Turnbuckles[c * FSD2RingSim::NumRopes + r];
			T->SetStaticMesh(Pad);
			T->SetRelativeLocation(PsxToLocal(TurnbuckleAt(c, r)));
			// PS1 Ry(a) is a +a yaw in the mesh frame; pads point at the ring centre (-0x200 + i * 0x400)
			T->SetRelativeRotation(FRotator(0.0f, ((-0x200 + c * 0x400) & 0xFFF) * 360.0f / 4096.0f, 0.0f));
		}
	}

	Capture(Current);
	Previous = Current;
	BuildRopes(Previous, Current, 1.0f, true);
	BuiltSkirt.Reset();
	BuildSkirt(Previous, Current, 1.0f, true);
}

void ASD2Ring::BeginPlay()
{
	Super::BeginPlay();

	// (their pictures come with the arena and the MATS option: ApplyLook)
	const FSD2RingParts Parts = RingParts();
	if (UMaterialInterface* Base = Parts.Skirt.LoadSynchronous())
	{
		SkirtMaterial = UMaterialInstanceDynamic::Create(Base, this);
		Skirt->SetMaterial(0, SkirtMaterial);
	}
	MatMaterial = MatMesh->CreateDynamicMaterialInstance(0);
	if (UMaterialInterface* Base = Parts.Ropes.LoadSynchronous())
	{
		RopeMaterial = UMaterialInstanceDynamic::Create(Base, this);
	}

	Sim = FSD2RingSim();
	Capture(Current);
	Previous = Current;
	bRopesBuilt = false;
	BuiltSkirt.Reset();
	Present(1.0f);
}

void ASD2Ring::ApplyLook(UTexture2D* RopeTexture, UTexture2D* MatTexture, UTexture2D* SkirtTexture)
{
	if (RopeTexture)
	{
		if (UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(RopeMaterial))
		{
			MID->SetTextureParameterValue(TEXT("Tex"), RopeTexture);
		}
	}
	if (MatTexture && MatMaterial)
	{
		MatMaterial->SetTextureParameterValue(TEXT("Tex"), MatTexture);
	}
	if (SkirtTexture && SkirtMaterial)
	{
		SkirtMaterial->SetTextureParameterValue(TEXT("Tex"), SkirtTexture);
	}
	UE_LOG(LogTemp, Display, TEXT("SD2RING look: rope %s mat %s skirt %s"), RopeTexture ? *RopeTexture->GetPathName() : TEXT("-"),
		MatTexture ? *MatTexture->GetPathName() : TEXT("-"), SkirtTexture ? *SkirtTexture->GetPathName() : TEXT("-"));
}

void ASD2Ring::Capture(FSnapshot& Out) const
{
	for (int32 s = 0; s < FSD2RingSim::NumSides; ++s)
	{
		for (int32 r = 0; r < FSD2RingSim::NumRopes; ++r)
		{
			Sim.RopePoints(s, r, Out.Rope[s * FSD2RingSim::NumRopes + r]);
			Out.Pad[s * FSD2RingSim::NumRopes + r] = Sim.TurnbuckleOffset(s, r);
		}
	}
	Out.Mat = Sim.MatOffset;
	for (int32 v = 0; v < FSD2RingSim::SkirtColumns; ++v)
	{
		for (int32 r = 0; r < FSD2RingSim::SkirtRows; ++r)
		{
			for (int32 s = 0; s < FSD2RingSim::NumSides; ++s)
			{
				int32 DZ, DY, Colour;
				Sim.SkirtVertex(s, v, r, DZ, DY, Colour);
				Out.SkirtDZ[v][r] = (int16)DZ;
				Out.SkirtDY[v][r] = (int16)DY;
				Out.SkirtColour[s][v][r] = (uint8)FMath::Clamp(Colour, 0, 255);
			}
		}
	}
}

void ASD2Ring::BelongTo(const USD2ArenaData* Arena, int32 Mat)
{
	const bool bRing = !Arena || Arena->bHasRing;
	SetPresent(bRing);
	if (bRing)
	{
		const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
		const bool bMat = Catalog && Catalog->HasMat(Mat);
		ApplyLook(Arena ? Arena->RopeTexture.LoadSynchronous() : nullptr, bMat ? Catalog->Mats[Mat].Mat.LoadSynchronous() : nullptr,
			bMat ? Catalog->Mats[Mat].Skirt.LoadSynchronous() : nullptr);
	}
}

void ASD2Ring::SetPresent(bool bPresent)
{
	// FUN_80034454 builds the ring only for stage < 3: in the backstage areas nothing of it is drawn or lit (the sim stays as the match's
	// flash and flicker state). Whoever comes back finds a new one, at rest
	if (bPresent && !bRingPresent)
	{
		Sim.Rest();
		Capture(Current);
		Previous = Current;
	}
	bRingPresent = bPresent;
	SetActorHiddenInGame(!bPresent);
	SetActorEnableCollision(bPresent);
}

void ASD2Ring::GameFrame()
{
	Sim.Tick();
	Previous = Current;
	Capture(Current);
}

void ASD2Ring::Present(float Alpha)
{
	const float A = FMath::Clamp(Alpha, 0.0f, 1.0f);

	const float Mat = FMath::Lerp((float)Previous.Mat, (float)Current.Mat, A) * SD2::UnitToCm;
	for (int32 i = 0; i < RingMesh->GetNumMaterials(); ++i)
	{
		if (UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(RingMesh->GetMaterial(i)))
		{
			MID->SetScalarParameterValue(TEXT("MatBounce"), Mat);
		}
	}
	if (MatMaterial)
	{
		MatMaterial->SetScalarParameterValue(TEXT("MatBounce"), Mat);
	}

	for (int32 c = 0; c < 4; ++c)
	{
		for (int32 r = 0; r < FSD2RingSim::NumRopes; ++r)
		{
			const int32 i = c * FSD2RingSim::NumRopes + r;
			const float Off = FMath::Lerp((float)Previous.Pad[i], (float)Current.Pad[i], A);
			Turnbuckles[i]->SetRelativeLocation(PsxToLocal(TurnbuckleAt(c, r) + FVector(0.0, Off, 0.0)));
		}
	}

	BuildRopes(Previous, Current, A, !bRopesBuilt);
	bRopesBuilt = true;
	BuildSkirt(Previous, Current, A, BuiltSkirt.Num() == 0);
}

void ASD2Ring::DebugViewFrom(FVector Location, FRotator Rotation, float Fov)
{
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC)
	{
		return;
	}
	if (Fov <= 0.0f)
	{
		if (DebugCamera)
		{
			DebugCamera->SetActive(false);
		}
		if (DebugPreviousViewTarget)
		{
			PC->SetViewTarget(DebugPreviousViewTarget);
		}
		return;
	}
	if (!DebugCamera)
	{
		DebugCamera = NewObject<UCameraComponent>(this, TEXT("DebugCamera"));
		DebugCamera->SetupAttachment(Root);
		DebugCamera->bConstrainAspectRatio = false;
		DebugCamera->RegisterComponent();
	}
	DebugCamera->SetActive(true);
	DebugCamera->SetWorldLocationAndRotation(Location, Rotation);
	DebugCamera->SetFieldOfView(Fov);
	if (PC->GetViewTarget() != this)
	{
		DebugPreviousViewTarget = PC->GetViewTarget();
		PC->SetViewTarget(this);
	}
}

void ASD2Ring::BuildSkirt(const FSnapshot& SA, const FSnapshot& SB, float Alpha, bool bCreate)
{
	// FUN_800397B8: side s = Ry(s * 0x400) of the side-local grid x = -3200 + 400 v (v = 0..16), y = -1200 + 300 r (r = 0..4),
	// z = -3200, plus this frame's flap / ripple / mat-rim offsets; quad (v, r) samples skirt tile (16 v, 16 r) .. (+16, +16)
	constexpr int32 NC = FSD2RingSim::SkirtColumns;
	constexpr int32 NR = FSD2RingSim::SkirtRows;
	constexpr int32 PerSide = NC * NR;
	TArray<FVector> Verts;
	TArray<FColor> Colours;
	Verts.SetNumUninitialized(FSD2RingSim::NumSides * PerSide);
	Colours.SetNumUninitialized(FSD2RingSim::NumSides * PerSide);
	for (int32 s = 0; s < FSD2RingSim::NumSides; ++s)
	{
		int32 Sn, Cs;
		SD2::SinCos(s * 0x400, Sn, Cs);
		for (int32 v = 0; v < NC; ++v)
		{
			for (int32 r = 0; r < NR; ++r)
			{
				const double DZ = FMath::Lerp((double)SA.SkirtDZ[v][r], (double)SB.SkirtDZ[v][r], (double)Alpha);
				const double DY = FMath::Lerp((double)SA.SkirtDY[v][r], (double)SB.SkirtDY[v][r], (double)Alpha);
				const double X = -3200.0 + 400.0 * v;
				const double Y = SD2::MatY + 300.0 * r + DY;
				const double Z = -3200.0 + DZ;
				Verts[s * PerSide + v * NR + r] = PsxToLocal(FVector((Cs * X + Sn * Z) / 4096.0, Y, (-Sn * X + Cs * Z) / 4096.0));
				const uint8 C = (uint8)FMath::RoundToInt(FMath::Lerp((float)SA.SkirtColour[s][v][r], (float)SB.SkirtColour[s][v][r], Alpha));
				Colours[s * PerSide + v * NR + r] = FColor(C, C, C, 255);
			}
		}
	}
	if (!bCreate && BuiltSkirt.Num() == Verts.Num() && BuiltSkirtColours == Colours)
	{
		bool bSame = true;
		for (int32 i = 0; i < Verts.Num() && bSame; ++i)
		{
			bSame = Verts[i].Equals(BuiltSkirt[i], 0.001);
		}
		if (bSame)
		{
			return;
		}
	}
	BuiltSkirt = Verts;
	BuiltSkirtColours = Colours;

	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	Normals.SetNumUninitialized(Verts.Num());
	UVs.SetNumUninitialized(Verts.Num());
	for (int32 s = 0; s < FSD2RingSim::NumSides; ++s)
	{
		int32 Sn, Cs;
		SD2::SinCos(s * 0x400, Sn, Cs);
		// outward = side-local -z
		const FVector Out = (PsxToLocal(FVector(-Sn / 4096.0, SD2::MatY, -Cs / 4096.0)) - PsxToLocal(FVector(0.0, SD2::MatY, 0.0))).GetSafeNormal();
		for (int32 v = 0; v < NC; ++v)
		{
			for (int32 r = 0; r < NR; ++r)
			{
				Normals[s * PerSide + v * NR + r] = Out;
				UVs[s * PerSide + v * NR + r] = FVector2D(v / 16.0, r / 4.0);
			}
		}
	}
	if (bCreate)
	{
		TArray<int32> Tris;
		Tris.Reserve(FSD2RingSim::NumSides * 16 * 4 * 6);
		for (int32 s = 0; s < FSD2RingSim::NumSides; ++s)
		{
			for (int32 v = 0; v < NC - 1; ++v)
			{
				for (int32 r = 0; r < NR - 1; ++r)
				{
					const int32 V00 = s * PerSide + v * NR + r, V01 = V00 + 1;       // (v, r), (v, r + 1)
					const int32 V10 = V00 + NR, V11 = V10 + 1;                         // (v + 1, r), (v + 1, r + 1)
					// wind so the face normal (Unreal: (C - A) ^ (B - A)) points out of the ring
					const FVector FaceN = FVector::CrossProduct(Verts[V01] - Verts[V00], Verts[V10] - Verts[V00]);
					if (FVector::DotProduct(FaceN, Normals[V00]) >= 0.0)
					{
						Tris.Append({ V00, V10, V01, V10, V11, V01 });
					}
					else
					{
						Tris.Append({ V00, V01, V10, V10, V01, V11 });
					}
				}
			}
		}
		Skirt->CreateMeshSection(0, Verts, Tris, Normals, UVs, Colours, TArray<FProcMeshTangent>(), false);
		if (SkirtMaterial)
		{
			Skirt->SetMaterial(0, SkirtMaterial);
		}
	}
	else
	{
		Skirt->UpdateMeshSection(0, Verts, Normals, UVs, Colours, TArray<FProcMeshTangent>());
	}
}

void ASD2Ring::BuildRopes(const FSnapshot& SA, const FSnapshot& SB, float Alpha, bool bCreate)
{
	constexpr int32 NumPts = FSD2RingSim::NumSegments + 1;
	const int32 Sides = FMath::Clamp(RopeSides, 4, 24) & ~1;
	const float Radius = RopeRadius * SD2::UnitToCm;

	// the centre lines first: nothing to send to the renderer when no rope moved since the last build
	TArray<FVector> Lines;
	Lines.SetNumUninitialized(FSD2RingSim::NumSides * FSD2RingSim::NumRopes * NumPts);
	for (int32 s = 0; s < FSD2RingSim::NumSides; ++s)
	{
		const double Ang = s * 0x400 * 2.0 * PI / 4096.0;
		const double Cs = FMath::Cos(Ang), Sn = FMath::Sin(Ang);
		for (int32 r = 0; r < FSD2RingSim::NumRopes; ++r)
		{
			const int32 Rope = s * FSD2RingSim::NumRopes + r;
			for (int32 i = 0; i < NumPts; ++i)
			{
				const double A = FMath::Lerp((double)SA.Rope[Rope][i].X, (double)SB.Rope[Rope][i].X, (double)Alpha);
				const double B = FMath::Lerp((double)SA.Rope[Rope][i].Y, (double)SB.Rope[Rope][i].Y, (double)Alpha);
				const double X = -FSD2RingSim::SegmentLength * 3 + FSD2RingSim::SegmentLength * i;
				const double Z = -SD2::Places().Ropes + B;
				Lines[Rope * NumPts + i] = PsxToLocal(FVector(Cs * X + Sn * Z, SD2::Pick(SD2::Places().RopeHeights, r) + A, -Sn * X + Cs * Z));
			}
		}
	}
	if (!bCreate && BuiltCentres.Num() == Lines.Num() && BuiltRadius == Radius)
	{
		bool bSame = true;
		for (int32 i = 0; i < Lines.Num() && bSame; ++i)
		{
			bSame = Lines[i].Equals(BuiltCentres[i], 0.001);
		}
		if (bSame)
		{
			return;
		}
	}
	BuiltCentres = Lines;
	BuiltRadius = Radius;

	for (int32 s = 0; s < FSD2RingSim::NumSides; ++s)
	{
		const double Ang = s * 0x400 * 2.0 * PI / 4096.0;
		const double Cs = FMath::Cos(Ang), Sn = FMath::Sin(Ang);
		for (int32 r = 0; r < FSD2RingSim::NumRopes; ++r)
		{
			const int32 Rope = s * FSD2RingSim::NumRopes + r;

			// centre line in the mesh frame: side-local (x, y + a, -ropes + b) rotated by Ry(side)
			const FVector* Centre = &Lines[Rope * NumPts];

			TArray<FVector> Verts;
			TArray<FVector> Normals;
			TArray<FVector2D> UVs;
			TArray<int32> Tris;
			Verts.Reserve(NumPts * (Sides + 1));
			for (int32 i = 0; i < NumPts; ++i)
			{
				const FVector T = (Centre[FMath::Min(i + 1, NumPts - 1)] - Centre[FMath::Max(i - 1, 0)]).GetSafeNormal();
				const FVector Side = FVector::CrossProduct(T, FVector::UpVector).GetSafeNormal();
				const FVector Up = FVector::CrossProduct(Side, T).GetSafeNormal();
				for (int32 k = 0; k <= Sides; ++k)
				{
					const double Th = 2.0 * PI * k / Sides;
					const FVector N = Up * FMath::Cos(Th) + Side * FMath::Sin(Th);
					Verts.Add(Centre[i] + N * Radius);
					Normals.Add(N);
					// the picture runs once along every segment and from the rope's top down to its underside, on both sides the same (FUN_80037648)
					UVs.Add(FVector2D((double)i, 1.0 - FMath::Abs(1.0 - 2.0 * k / Sides)));
				}
			}
			for (int32 i = 0; i + 1 < NumPts; ++i)
			{
				for (int32 k = 0; k < Sides; ++k)
				{
					const int32 V00 = i * (Sides + 1) + k, V01 = V00 + 1;
					const int32 V10 = V00 + Sides + 1, V11 = V10 + 1;
					// wind so the face normal (Unreal: (C - A) ^ (B - A)) points out of the tube
					const FVector FaceN = FVector::CrossProduct(Verts[V01] - Verts[V00], Verts[V10] - Verts[V00]);
					if (FVector::DotProduct(FaceN, Normals[V00]) >= 0.0)
					{
						Tris.Append({ V00, V10, V01, V10, V11, V01 });
					}
					else
					{
						Tris.Append({ V00, V01, V10, V10, V01, V11 });
					}
				}
			}

			if (bCreate)
			{
				Ropes->CreateMeshSection(Rope, Verts, Tris, Normals, UVs, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
				if (RopeMaterial)
				{
					Ropes->SetMaterial(Rope, RopeMaterial);
				}
			}
			else
			{
				Ropes->UpdateMeshSection(Rope, Verts, Normals, UVs, TArray<FColor>(), TArray<FProcMeshTangent>());
			}
		}
	}
}
