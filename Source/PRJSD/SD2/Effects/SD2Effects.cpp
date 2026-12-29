// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Effects/SD2Effects.h"
#include "SD2/Core/SD2Math.h"
#include "SD2/Data/SD2CombatTuning.h"
#include "SD2/Data/SD2GameData.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

namespace
{
	/** the effects are made in the frame of the imported meshes */
	FQuat Frame()
	{
		return FQuat(FVector::UpVector, FMath::DegreesToRadians(SD2::MeshYaw));
	}
}

void USD2EffectsSubsystem::Sparks(const FVector& At, int32 Count)
{
	const USD2CombatTuning* Tuning = USD2GameData::GetCombat();
	if (UNiagaraComponent* C = Tuning && Count > 0 ? Play(Tuning->Sparks.Effect, At) : nullptr)
	{
		C->SetVariableInt(TEXT("User.Count"), Count);
	}
}

UNiagaraComponent* USD2EffectsSubsystem::Play(const TSoftObjectPtr<UNiagaraSystem>& System, const FVector& At, const FQuat& Turn)
{
	UNiagaraSystem* S = System.LoadSynchronous();
	return S ? Add(UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), S, SD2::PsxToWorld(At), (Frame() * Turn).Rotator(), FVector::OneVector, true, true,
		ENCPoolMethod::AutoRelease)) : nullptr;
}

UNiagaraComponent* USD2EffectsSubsystem::Keep(const TSoftObjectPtr<UNiagaraSystem>& System, const FVector& At, USceneComponent* Parent)
{
	UNiagaraSystem* S = System.LoadSynchronous();
	return S && Parent ? Add(UNiagaraFunctionLibrary::SpawnSystemAttached(S, Parent, NAME_None, SD2::PsxToWorld(At), Frame().Rotator(),
		EAttachLocation::KeepWorldPosition, false)) : nullptr;
}

UNiagaraComponent* USD2EffectsSubsystem::Add(UNiagaraComponent* C)
{
	Running.RemoveAllSwap([](const TWeakObjectPtr<UNiagaraComponent>& R) { return !R.IsValid() || !R->IsActive(); });
	if (C)
	{
		C->SetPaused(bPaused);
		Running.AddUnique(C);
	}
	return C;
}

void USD2EffectsSubsystem::SetPaused(bool bPause)
{
	if (bPause == bPaused)
	{
		return;
	}
	bPaused = bPause;
	for (const TWeakObjectPtr<UNiagaraComponent>& C : Running)
	{
		if (C.IsValid())
		{
			C->SetPaused(bPause);
		}
	}
}
