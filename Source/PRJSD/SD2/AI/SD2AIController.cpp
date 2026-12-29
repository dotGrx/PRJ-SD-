// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/AI/SD2AIController.h"
#include "SD2/AI/SD2CpuController.h"
#include "SD2/Data/SD2AiData.h"
#include "SD2/Input/SD2Pads.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Wrestler/SD2Wrestler.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"

ASD2AIController::ASD2AIController()
{
	// the match steps it; it has no pawn, no movement, no view
	PrimaryActorTick.bCanEverTick = false;
	bWantsPlayerState = false;
	bStartAILogicOnPossess = false;
}

ASD2AIController::~ASD2AIController() = default;

UBehaviorTreeComponent* ASD2AIController::GetTreeComponent() const
{
	return Cast<UBehaviorTreeComponent>(BrainComponent);
}

bool ASD2AIController::StartTree()
{
	UBehaviorTree* Tree = USD2AiData::Get().Tree;
	const TArray<FString> Missing = Keys.Bind(Tree ? Tree->BlackboardAsset.Get() : nullptr);
	if (!Tree || Missing.Num() > 0)
	{
		UE_LOG(LogTemp, Error, TEXT("SD2: the computer players cannot play: %s"), Tree ? *(TEXT("the blackboard has no key ") + FString::Join(Missing, TEXT(", "))) : TEXT("DA_SD2_AI has no tree"));
		return false;
	}
	// the match steps the component, never the world's tick
	UBehaviorTreeComponent* Component = NewObject<UBehaviorTreeComponent>(this, TEXT("SD2CpuTree"));
	Component->PrimaryComponentTick.bCanEverTick = false;
	Component->RegisterComponent();
	BrainComponent = Component;
	const bool bStarted = RunBehaviorTree(Tree);
	Component->CacheBlackboardComponent(Blackboard);
	if (!bStarted || !Component->IsRunning())
	{
		UE_LOG(LogTemp, Error, TEXT("SD2: %s did not start (AI system %d)"), *Tree->GetName(), GetWorld()->GetAISystem() != nullptr);
		return false;
	}
	return true;
}

void ASD2AIController::SetupCpu(FSD2Fighter& Fighter, ASD2Wrestler* InWrestler, FSD2AiShared* Shared, int32 Difficulty)
{
	Wrestler = InWrestler;
	Brain = MakeUnique<FSD2CpuController>();
	Brain->Init(Fighter, nullptr, Difficulty);
	Brain->SetShared(Shared);
	Playing = Brain.Get();
	Profile = Brain->Profile;
	if (StartTree())
	{
		ShowOnBlackboard();
	}
}

uint16 ASD2AIController::StepCpu(FSD2MatchPads* Pads)
{
	if (!Brain)
	{
		return 0;
	}
	const int32 PadNumber = Brain->GetSelf() ? Brain->GetSelf()->PadIndex : INDEX_NONE;
	BasePad = Pads ? Pads->GetHeld(PadNumber) : 0;
	bHasLooked = false;
	if (!RunFrame())
	{
		// the tree is not there or never came to an end: he goes on with what he is doing, but begins nothing new
		++TreeMisses;
		Look();
		if (!GoOn(ESD2CpuStep::ForcedAction))
		{
			GoOn(ESD2CpuStep::Action);
		}
	}
	const uint16 Pad = Brain->EndTick();
	Profile = Brain->Profile;                                        // (a man who is thrown out goes on with another one)
	ShowOnBlackboard();
	if (Pads && Brain->HasWrittenPad())
	{
		Pads->Press(PadNumber, Pad);
	}
	return Pad;
}

void ASD2AIController::DecideFor(FSD2CpuController& Other)
{
	Playing = &Other;
	bHasLooked = true;
	if (UBlackboardComponent* Board = GetBlackboardComponent())
	{
		FSD2CpuView View;
		Other.GetView(View);
		View.bPlays = true;
		View.ForcedAction = View.Action = ESD2CpuAction::None;
		Keys.Write(View, *Board);
	}
	TreeMisses += RunFrame() ? 0 : 1;
	Playing = Brain.Get();
}

bool ASD2AIController::RunFrame()
{
	// Unreal's tree does one step at a time and goes back to its root when it is through. The match cannot wait: whatever a frame needs (every
	// leaf that comes to nothing, every sub-tree) is done at once
	constexpr int32 MostSteps = 400;
	UBehaviorTreeComponent* Component = GetTreeComponent();
	bInFrame = true;
	for (int32 i = 0; i < MostSteps && bInFrame && Component && Component->IsRunning(); ++i)
	{
		Component->TickComponent(i == 0 ? 1.0f / 30.0f : 0.0f, LEVELTICK_All, nullptr);
	}
	const bool bDone = !bInFrame;
	bInFrame = false;
	return bDone;
}

void ASD2AIController::LookAround()
{
	if (bInFrame)                                                    // (the tree also searches when it is started)
	{
		Look();
	}
}

void ASD2AIController::Look()
{
	if (bHasLooked || !Playing)
	{
		return;
	}
	bHasLooked = true;
	Playing->BeginTick(BasePad);
	Playing->RunPreTriggers();
	Playing->RunBehaviours();
	ShowOnBlackboard();
}

bool ASD2AIController::GoOn(ESD2CpuStep With)
{
	if (!Playing)
	{
		return false;
	}
	if (With == ESD2CpuStep::Nothing)
	{
		EndDecision();
		return true;
	}
	if (With == ESD2CpuStep::ForcedAction ? Playing->RunOverride() : Playing->RunAction())
	{
		LastStep = With;
		bInFrame = false;
		return true;
	}
	ShowOnBlackboard();                                              // it has ended: the next branch sees that
	return false;
}

void ASD2AIController::EndDecision()
{
	if (Playing && Playing == Brain.Get())
	{
		Playing->StartChosen();
	}
	LastStep = ESD2CpuStep::Nothing;
	bInFrame = false;
}

void ASD2AIController::ShowOnBlackboard()
{
	if (UBlackboardComponent* Board = Playing ? GetBlackboardComponent() : nullptr)
	{
		FSD2CpuView View;
		Playing->GetView(View);
		View.Target = Wrestler ? Wrestler->Opponent.Get() : nullptr;
		Keys.Write(View, *Board);
	}
}
