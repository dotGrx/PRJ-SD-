// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SD2Effects.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;

/**
 *  The particle effects of a match. What is seen of them is all in the Niagara systems the data assets name (DA_SD2_Combat the sparks,
 *  the arenas' stage objects their water, steam and flames, DA_SD2_Arenas the cameras in the crowd); the game says when and where.
 */
UCLASS()
class PRJSD_API USD2EffectsSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** sparks fly from a spot (SD2 units) */
	void Sparks(const FVector& At, int32 Count);

	/** an effect that ends by itself (SD2 units; turned in the frame of the imported meshes, which is the effects' too) */
	UNiagaraComponent* Play(const TSoftObjectPtr<UNiagaraSystem>& System, const FVector& At, const FQuat& Turn = FQuat::Identity);

	/** an effect that stays: its owner steers it by its user parameters */
	UNiagaraComponent* Keep(const TSoftObjectPtr<UNiagaraSystem>& System, const FVector& At, USceneComponent* Parent);

	/** they hold still while the match does */
	void SetPaused(bool bPause);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override { return Type == EWorldType::Game || Type == EWorldType::PIE; }

private:
	TArray<TWeakObjectPtr<UNiagaraComponent>> Running;
	bool bPaused = false;

	UNiagaraComponent* Add(UNiagaraComponent* Component);
};
