// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SD2Indicators.generated.h"

class ASD2PropActor;
class ASD2Wrestler;
class UStaticMeshComponent;
struct FSD2IndicatorLook;
struct FSD2Prop;
struct FSD2RingSim;

/**
 *  The option PLAYER'S INDICATOR (FUN_80049B5C, 0x8002ECB8; RE/pause_menu_findings.md 5): on the floor under every wrestler a ring in the colour of
 *  his place, open towards the man he goes for, whose colour the arrowhead there has; and an arrow over everything that lies about. What they look
 *  like is in DA_SD2_Hud, their materials draw them (Scripts/sd2_make_indicator.py).
 */
UCLASS()
class PRJSD_API ASD2Indicators : public AActor
{
	GENERATED_BODY()

public:

	ASD2Indicators();

	/** A game frame is over. Ring: where there is one; bOn: they are to be seen */
	void GameFrame(TConstArrayView<TObjectPtr<ASD2Wrestler>> Men, TConstArrayView<TObjectPtr<ASD2PropActor>> Things, const FSD2RingSim* Ring, bool bOn);

	/** between the last two game frames; the men and the things have been put in their places before */
	void Present(float Alpha);

	/** the way the open side of a ring looks (degrees), the target in this direction */
	static float RingYaw(int32 TargetAngle);
	/** is there an arrow over it? */
	static bool HasArrow(const FSD2Prop& Thing);
	/** where its upper edge is (PS1 units) */
	static FVector ArrowAt(const FSD2Prop& Thing, const FSD2IndicatorLook& Look);

	/** probes: how many rings and arrows are to be seen */
	FString GetDebugState() const;

protected:

	virtual void BeginPlay() override;

private:

	/** one of them, from the place where its owner is shown */
	struct FMark
	{
		TWeakObjectPtr<const AActor> Of;
		TWeakObjectPtr<UStaticMeshComponent> Square;
		FVector Was = FVector::ZeroVector, Is = FVector::ZeroVector;
		float WasYaw = 0.0f, Yaw = 0.0f;
		/** whose colours the ring and its arrowhead have */
		FIntPoint Colours = FIntPoint(INDEX_NONE, INDEX_NONE);
		bool bShown = false;

		void Go(const AActor* Whose, const FVector& To, float ToYaw, bool bCut);
	};
	TArray<FMark> Rings, Arrows;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Squares;

	FMark& Take(TArray<FMark>& From, int32 Index, bool bRing);
};
