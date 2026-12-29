// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
//
// The nodes SD2's computer players need besides Unreal's own ones. The trees themselves are assets: /Game/SD2/AI/BT_SD2_*.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTCompositeNode.h"
#include "BehaviorTree/BTService.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BehaviorTree/Decorators/BTDecorator_BlackboardBase.h"
#include "SD2/AI/SD2CpuTypes.h"
#include "SD2BTNodes.generated.h"

/** How a computer player's frame ends, in the order SD2 tries it (AI_Tick FUN_800544BC) */
UENUM()
enum class ESD2CpuStep : uint8
{
	/** What he is forced to do goes on. */
	ForcedAction,
	/** What he chose earlier goes on. */
	Action,
	/** He does nothing in this frame. */
	Nothing,
};

/**
 *  Runs the first of its children whose conditions hold, and only that one: whatever comes of it is the result. (A selector would go on to the
 *  next child when nothing came of it.)
 */
UCLASS(meta=(DisplayName="SD2: The First That Fits"))
class PRJSD_API UBTComposite_SD2FirstThatFits : public UBTCompositeNode
{
	GENERATED_BODY()

public:

	UBTComposite_SD2FirstThatFits();

	virtual int32 GetNextChildHandler(FBehaviorTreeSearchData& SearchData, int32 PrevChild, EBTNodeResult::Type LastResult) const override;
	virtual FString GetStaticDescription() const override;
#if WITH_EDITOR
	virtual FName GetNodeIconName() const override;
#endif
};

/**
 *  Once at the start of every frame: what the computer player sees goes onto the blackboard (FSD2CpuView), and his watchers look whether
 *  something has to be done at once. Belongs on the root of the tree.
 */
UCLASS(meta=(DisplayName="SD2: Look Around"))
class PRJSD_API UBTService_SD2Perception : public UBTService
{
	GENERATED_BODY()

public:

	UBTService_SD2Perception();

protected:

	virtual void OnSearchStart(FBehaviorTreeSearchData& SearchData) override;
	virtual FString GetStaticServiceDescription() const override;
};

/** His target is near enough. Somebody with a thing in his hands can have a longer reach. */
UCLASS(meta=(DisplayName="SD2: Near Enough"))
class PRJSD_API UBTDecorator_SD2Near : public UBTDecorator_BlackboardBase
{
	GENERATED_BODY()

public:

	UBTDecorator_SD2Near();

	/** Nearer than this (PS1 units, 1000 = 1 m). */
	UPROPERTY(EditAnywhere, Category="Near", meta=(ClampMin=0))
	int32 Within = 1000;

	/** The same with a thing in his hands. */
	UPROPERTY(EditAnywhere, Category="Near", meta=(ClampMin=0))
	int32 WithinWithAThing = 1000;

	/** Whether he has a thing in his hands. */
	UPROPERTY(EditAnywhere, Category="Blackboard")
	FBlackboardKeySelector CarriesKey;

	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;

protected:

	virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;
	virtual FString GetStaticDescription() const override;
};

/** Goes on with what he is doing. Fails when that has just ended: then the next branch decides in the same frame. */
UCLASS(meta=(DisplayName="SD2: Go On"))
class PRJSD_API UBTTask_SD2GoOn : public UBTTaskNode
{
	GENERATED_BODY()

public:

	UBTTask_SD2GoOn();

	UPROPERTY(EditAnywhere, Category="Go On")
	ESD2CpuStep With = ESD2CpuStep::Nothing;

protected:

	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual FString GetStaticDescription() const override;
};

/**
 *  Goes through the options from top to bottom: each one that is allowed now gets its throw of the dice, and he does the first that wins.
 *  Fails when none does.
 */
UCLASS(meta=(DisplayName="SD2: Choose"))
class PRJSD_API UBTTask_SD2Choose : public UBTTaskNode
{
	GENERATED_BODY()

public:

	UBTTask_SD2Choose();

	/** Only when his target has begun something he can reverse, and only once for each of these. */
	UPROPERTY(EditAnywhere, Category="Choose")
	bool bOnlyToReverse = false;

	UPROPERTY(EditAnywhere, Category="Choose", meta=(TitleProperty="{Action} {Buttons} {Chance}"))
	TArray<FSD2CpuOption> Options;

	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
	virtual FString GetStaticDescription() const override;
#if WITH_EDITOR
	virtual FString GetErrorMessage() const override;
#endif

protected:

	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
};
