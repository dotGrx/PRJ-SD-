// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "SD2/AI/SD2BTNodes.h"
#include "SD2/AI/SD2CpuTypes.h"
#include "SD2/AI/SD2CpuViewKeys.h"
#include "SD2AIController.generated.h"

class ASD2Wrestler;
class FSD2CpuController;
struct FSD2AiShared;
struct FSD2Fighter;
struct FSD2MatchPads;
class UBehaviorTreeComponent;
class UDataTable;

/**
 *  The computer's side of a wrestler: it runs the behaviour tree of DA_SD2_AI (/Game/SD2/AI/BT_SD2_Wrestler) on the blackboard BB_SD2_Wrestler.
 *  Once through the tree is one frame of the match (30 a second): look around, go on with what he is forced to do or with what he is doing, else
 *  choose something new from the decision trees. What an action does is code (FSD2CpuController and the SD2AiActions files); when which one is
 *  chosen, and how likely, is in the trees and in each wrestler's table of chances.
 *
 *  Every wrestler has one, a player's too: it does nothing as long as the player has him, and takes over when he does not (the partner on the
 *  apron, FUN_80054028). The match steps it before the wrestlers think, and the buttons it chooses are pressed on the wrestler's pad. Wrestlers
 *  are actors, not pawns: nothing is possessed, and the tree never ticks on its own.
 */
UCLASS()
class PRJSD_API ASD2AIController : public AAIController
{
	GENERATED_BODY()

public:

	ASD2AIController();
	virtual ~ASD2AIController() override;

	/** take the wrestler over: his CPU profile, the match's shared state, the tree */
	void SetupCpu(FSD2Fighter& Fighter, ASD2Wrestler* InWrestler, FSD2AiShared* Shared, int32 Difficulty);

	/** one frame of the match. The buttons are pressed on his pad of the match (null: only returned, the tests feed them themselves) */
	uint16 StepCpu(FSD2MatchPads* Pads = nullptr);

	/** only the tree, with nobody of its own */
	bool StartTree();
	/** let the tree decide for a brain that has no controller (the tests' bare matches): what it has perceived is all that counts */
	void DecideFor(FSD2CpuController& Other);

	// ---- what the tree's nodes do
	void LookAround();
	bool GoOn(ESD2CpuStep With);
	/** something is chosen, or nothing: the frame is over */
	void EndDecision();

	/** whom the tree is playing now */
	FSD2CpuController* GetBrain() const { return Playing; }
	ASD2Wrestler* GetWrestler() const { return Wrestler; }
	UBehaviorTreeComponent* GetTreeComponent() const;

	/** what the last frame ended with (Nothing: something new was chosen, or nothing) */
	ESD2CpuStep LastStep = ESD2CpuStep::Nothing;
	/** frames that did not come to an end in the tree (must stay 0) */
	int32 TreeMisses = 0;

protected:

	UPROPERTY(Transient)
	TObjectPtr<ASD2Wrestler> Wrestler;

	/** his table of chances; the brain only has a pointer to it */
	UPROPERTY(Transient)
	TObjectPtr<const UDataTable> Profile;

	TUniquePtr<FSD2CpuController> Brain;
	FSD2CpuController* Playing = nullptr;
	FSD2CpuViewKeys Keys;

	bool bInFrame = false;
	bool bHasLooked = false;
	uint16 BasePad = 0;

	bool RunFrame();
	void Look();
	void ShowOnBlackboard();
};
