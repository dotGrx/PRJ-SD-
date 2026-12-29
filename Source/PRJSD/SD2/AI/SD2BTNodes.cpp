// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/AI/SD2BTNodes.h"
#include "SD2/AI/SD2AIController.h"
#include "SD2/AI/SD2CpuController.h"
#include "SD2/Data/SD2AiData.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Bool.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Int.h"
#include "Engine/DataTable.h"

namespace
{
	ASD2AIController* CpuOf(UBehaviorTreeComponent& OwnerComp)
	{
		return Cast<ASD2AIController>(OwnerComp.GetAIOwner());
	}

	template <class E>
	FString NameOf(E Value)
	{
		return StaticEnum<E>()->GetDisplayNameTextByValue((int64)Value).ToString();
	}
}

// ---------------------------------------------------------------------------------------------- the first that fits

UBTComposite_SD2FirstThatFits::UBTComposite_SD2FirstThatFits()
{
	NodeName = TEXT("The First That Fits");
}

int32 UBTComposite_SD2FirstThatFits::GetNextChildHandler(FBehaviorTreeSearchData& SearchData, int32 PrevChild, EBTNodeResult::Type LastResult) const
{
	if (PrevChild == BTSpecialChild::NotInitialized)
	{
		return 0;
	}
	// the child that ran is the node's current one; one whose conditions did not hold never became that
	const bool bHasRun = PrevChild == GetNodeMemory<FBTCompositeMemory>(SearchData)->CurrentChild;
	return !bHasRun && PrevChild + 1 < GetChildrenNum() ? PrevChild + 1 : BTSpecialChild::ReturnToParent;
}

FString UBTComposite_SD2FirstThatFits::GetStaticDescription() const
{
	return TEXT("only the first child whose conditions hold");
}

#if WITH_EDITOR
FName UBTComposite_SD2FirstThatFits::GetNodeIconName() const
{
	return FName(TEXT("BTEditor.Graph.BTNode.Composite.Selector.Icon"));
}
#endif

// ---------------------------------------------------------------------------------------------- the start of the frame

UBTService_SD2Perception::UBTService_SD2Perception()
{
	NodeName = TEXT("Look Around");
	bNotifyTick = false;                                             // the match gives the time: every way through the tree is one frame
	bNotifyOnSearch = true;
	Interval = 0.0f;
	RandomDeviation = 0.0f;
}

void UBTService_SD2Perception::OnSearchStart(FBehaviorTreeSearchData& SearchData)
{
	if (ASD2AIController* Cpu = CpuOf(SearchData.OwnerComp))
	{
		Cpu->LookAround();
	}
}

FString UBTService_SD2Perception::GetStaticServiceDescription() const
{
	return TEXT("once at the start of every frame");
}

// ---------------------------------------------------------------------------------------------- near enough

UBTDecorator_SD2Near::UBTDecorator_SD2Near()
{
	NodeName = TEXT("Near Enough");
	FlowAbortMode = EBTFlowAbortMode::None;
	bNotifyBecomeRelevant = false;
	bNotifyCeaseRelevant = false;
	BlackboardKey.AddIntFilter(this, GET_MEMBER_NAME_CHECKED(UBTDecorator_SD2Near, BlackboardKey));
	BlackboardKey.SelectedKeyName = GET_MEMBER_NAME_CHECKED(FSD2CpuView, Distance);
	CarriesKey.AddBoolFilter(this, GET_MEMBER_NAME_CHECKED(UBTDecorator_SD2Near, CarriesKey));
	CarriesKey.SelectedKeyName = TEXT("SelfCarries");
}

void UBTDecorator_SD2Near::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);
	if (const UBlackboardData* Board = GetBlackboardAsset())
	{
		CarriesKey.ResolveSelectedKey(*Board);
	}
}

bool UBTDecorator_SD2Near::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
	const UBlackboardComponent* Board = OwnerComp.GetBlackboardComponent();
	return Board && Board->GetValue<UBlackboardKeyType_Int>(BlackboardKey.GetSelectedKeyID())
		< (Board->GetValue<UBlackboardKeyType_Bool>(CarriesKey.GetSelectedKeyID()) ? WithinWithAThing : Within);
}

FString UBTDecorator_SD2Near::GetStaticDescription() const
{
	return FString::Printf(TEXT("%s below %d, with a thing in his hands below %d"), *BlackboardKey.SelectedKeyName.ToString(), Within, WithinWithAThing);
}

// ---------------------------------------------------------------------------------------------- go on

UBTTask_SD2GoOn::UBTTask_SD2GoOn()
{
	NodeName = TEXT("Go On");
}

EBTNodeResult::Type UBTTask_SD2GoOn::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	ASD2AIController* Cpu = CpuOf(OwnerComp);
	return Cpu && Cpu->GoOn(With) ? EBTNodeResult::Succeeded : EBTNodeResult::Failed;
}

FString UBTTask_SD2GoOn::GetStaticDescription() const
{
	switch (With)
	{
	case ESD2CpuStep::ForcedAction: return TEXT("with what he is forced to do");
	case ESD2CpuStep::Action: return TEXT("with what he is doing");
	default: return TEXT("nothing in this frame");
	}
}

// ---------------------------------------------------------------------------------------------- choose

UBTTask_SD2Choose::UBTTask_SD2Choose()
{
	NodeName = TEXT("Choose");
}

void UBTTask_SD2Choose::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);
	const UBlackboardData* Board = GetBlackboardAsset();
	for (FSD2CpuOption& O : Options)
	{
		if (Board && !O.OnlyIf.SelectedKeyName.IsNone())
		{
			O.OnlyIf.ResolveSelectedKey(*Board);
		}
	}
}

EBTNodeResult::Type UBTTask_SD2Choose::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	ASD2AIController* Cpu = CpuOf(OwnerComp);
	const UBlackboardComponent* Board = OwnerComp.GetBlackboardComponent();
	FSD2CpuController* Brain = Cpu ? Cpu->GetBrain() : nullptr;
	if (!Brain || !Board || (bOnlyToReverse && !Brain->ReversalOpportunity()))
	{
		return EBTNodeResult::Failed;
	}
	for (const FSD2CpuOption& O : Options)
	{
		if ((O.OnlyIf.SelectedKeyName.IsNone() || Board->GetValue<UBlackboardKeyType_Bool>(O.OnlyIf.GetSelectedKeyID())) && Brain->Choose(O))
		{
			Cpu->EndDecision();
			return EBTNodeResult::Succeeded;
		}
	}
	return EBTNodeResult::Failed;
}

FString UBTTask_SD2Choose::GetStaticDescription() const
{
	TArray<FString> Lines;
	if (bOnlyToReverse)
	{
		Lines.Add(TEXT("once, when there is something to reverse:"));
	}
	for (const FSD2CpuOption& O : Options)
	{
		FString Line = NameOf(O.Action);
		if (O.Buttons != ESD2CpuButtons::None)
		{
			Line += TEXT(": ") + NameOf(O.Buttons);
		}
		Line += O.Chance.IsNone() ? FString::Printf(TEXT("  (%d %d %d %d)"), O.ForAll.Fresh, O.ForAll.Hurt, O.ForAll.BadlyHurt, O.ForAll.NearlyBeaten)
			: TEXT("  (") + O.Chance.ToString() + TEXT(")");
		Line += O.bEmptyHands ? TEXT("  with empty hands") : TEXT("");
		Line += O.OnlyIf.SelectedKeyName.IsNone() ? FString() : TEXT("  if ") + O.OnlyIf.SelectedKeyName.ToString();
		Lines.Add(Line);
	}
	return Lines.Num() ? FString::Join(Lines, TEXT("\n")) : TEXT("no options");
}

#if WITH_EDITOR
FString UBTTask_SD2Choose::GetErrorMessage() const
{
	const UDataTable* Table = USD2AiData::Get().DefaultProfile;
	for (const FSD2CpuOption& O : Options)
	{
		if (O.Action == ESD2CpuAction::None)
		{
			return TEXT("An option without an action.");
		}
		if (Table && !O.Chance.IsNone() && !Table->GetRowMap().Contains(O.Chance))
		{
			return FString::Printf(TEXT("No CPU profile has a chance %s."), *O.Chance.ToString());
		}
	}
	return Options.Num() ? Super::GetErrorMessage() : TEXT("There is nothing to choose from.");
}
#endif
