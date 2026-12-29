// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Arena/SD2ThrownOff.h"
#include "Engine/World.h"
#include "SD2/Data/SD2MoveData.h"
#include "SD2/Wrestler/SD2Fighter.h"

FSD2ThrownOff::FSD2ThrownOff(const USD2MoveData& Move, const FSD2Fighter& By)
{
	const FIntVector& From = Move.ThrowsOff.From;
	X = From.X;
	Y = From.Y;
	Z = From.Z;
	Location = By.Location;
	Arena = By.Arena;
	bEmptySlot = false;
	BaseFlags = 0;                                               // not seen yet: event 51 00 of its track shows it
	Start(Move.Motion, 0, Move.ThrowsOff.Track);
	UpdateModel();
}

void FSD2ThrownOff::GameFrame(const TArray<FSD2Fighter*>& Men)
{
	// FUN_8003DA1C: it takes itself away in the frame after its track's last one
	if (bGone || Runner.Frame >= FSD2MotionLibrary::Get().NumFrames(Runner.Id, Runner.Var, Runner.Sel))
	{
		bGone = true;
		Flags &= ~SD2Flags::Solid;
		return;
	}
	Runner.Tick(this);
	UpdateModel();
	bHadATurn = true;
}

// ------------------------------------------------------------------------------------------ actor

ASD2ThrownOffActor::ASD2ThrownOffActor()
{
	bIsItem = false;
}

TUniquePtr<FSD2Prop> ASD2ThrownOffActor::MakeLogic() const
{
	return Move && By ? TUniquePtr<FSD2Prop>(MakeUnique<FSD2ThrownOff>(*Move, *By)) : nullptr;
}

ASD2ThrownOffActor* ASD2ThrownOffActor::Spawn(UWorld* World, const USD2MoveData& InMove, const FSD2Fighter& InBy)
{
	if (!World || InMove.ThrowsOff.Mesh.IsNull())
	{
		return nullptr;
	}
	ASD2ThrownOffActor* A = World->SpawnActorDeferred<ASD2ThrownOffActor>(StaticClass(), FTransform::Identity, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	A->Move = &InMove;
	A->By = &InBy;
	A->NormalMesh = InMove.ThrowsOff.Mesh;
	A->GetLogic();
	A->FinishSpawning(FTransform::Identity);
	A->Move = nullptr;
	A->By = nullptr;
	return A;
}
