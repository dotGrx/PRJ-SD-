// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SD2AiTreeBuilder.generated.h"

class UBehaviorTree;
class UBlackboardData;
class UDataTable;

/**
 *  Makes the computer players' blackboard, behaviour trees and tables of chances from what RE/tools/ai_trees.py read out of SD2. Used by
 *  Scripts/sd2_import_data.py. The trees get the graph the Behavior Tree editor works on. All of these answer "SAME", "OK" or the problems, one per
 *  line; with a problem the asset is left as it was.
 */
UCLASS()
class USD2AiTreeBuilder : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	/** A key for everything a computer player knows (FSD2CpuView). Keys somebody has added stay. */
	UFUNCTION(BlueprintCallable, Category="SD2|Import")
	static FString FillBlackboard(UBlackboardData* Board);

	/** The nodes of a tree. A tree somebody has edited since it was built is kept ("KEPT") unless bForce. */
	UFUNCTION(BlueprintCallable, Category="SD2|Import")
	static FString FillTree(UBehaviorTree* Tree, const FString& Json, bool bForce = false);

	/** The rows of a table of chances. */
	UFUNCTION(BlueprintCallable, Category="SD2|Import")
	static FString FillChances(UDataTable* Table, const FString& Json);
};
