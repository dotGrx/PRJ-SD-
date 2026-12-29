// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Entrance/SD2EntranceProp.h"
#include "SD2/Wrestler/SD2Wrestler.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

FSD2EntranceProp::FSD2EntranceProp()
{
	// a model object, not an item: no collision spheres, no hits, no flight (FUN_800AF560 sets only the draw flag)
	Flags = BaseFlags = SD2Flags::Solid | SD2Flags::NoCollide;
}

void FSD2EntranceProp::Begin(FSD2Fighter& Owner, int32 Id, int32 Sel)
{
	Carrier = &Owner;
	Location = Owner.Location;
	Runner = FSD2MotionRunner();
	Runner.Pose.MakeOneBone();
	Runner.Start(Id, 0, Sel);
	AttachBone = 0xFF;                                   // the owner's anchor until the track's `06 bb`
}

void FSD2EntranceProp::GameFrame(const TArray<FSD2Fighter*>& Men)
{
	if (Carrier)
	{
		Runner.Tick(this);
		UpdateModel();
	}
}

ASD2EntrancePropActor::ASD2EntrancePropActor()
{
	MeshYawOffset = 90.0f;
}

ASD2EntrancePropActor* ASD2EntrancePropActor::Spawn(UWorld* World, const TSoftObjectPtr<UStaticMesh>& Model, ASD2Wrestler& Owner, int32 Motion, int32 Track)
{
	ASD2EntrancePropActor* P = World ? World->SpawnActorDeferred<ASD2EntrancePropActor>(StaticClass(), FTransform::Identity, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn) : nullptr;
	if (P)
	{
		P->NormalMesh = Model;
		P->OwnerActor = &Owner;
		static_cast<FSD2EntranceProp*>(P->GetLogic())->Begin(Owner.Fighter, Motion, Track);
		P->FinishSpawning(FTransform::Identity);
		P->bSnapNext = true;
		UE_LOG(LogTemp, Display, TEXT("SD2: entrance prop %s on %x track %d"), *Model.GetAssetName(), Motion, Track);
	}
	return P;
}

void ASD2EntrancePropActor::EntranceStep(bool bCut)
{
	GameFrame({});
	EndGameFrame();
	if (bSnapNext || bCut)
	{
		CutPresentation();                                       // the first tick (or a cut): shown where it is, not slid in from where it was made
		bSnapNext = false;
	}
}

void ASD2EntrancePropActor::EntrancePresent(float Alpha)
{
	Present(Alpha);
}
