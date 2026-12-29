// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "SD2/AI/SD2CpuTypes.h"

class UBlackboardComponent;
class UBlackboardData;
class UBlackboardKeyType;

/** The keys of a blackboard that FSD2CpuView fills: one for each of its properties, by name. */
struct PRJSD_API FSD2CpuViewKeys
{
	/** the key a property belongs to: its own name, for a bool without the b */
	static FName KeyName(const FProperty& Property);
	/** the type that key has */
	static UBlackboardKeyType* MakeKeyType(const FProperty& Property, UObject* Outer);

	/** looks the keys up; returns those the blackboard does not have, or has as something else */
	TArray<FString> Bind(const UBlackboardData* Board);
	void Write(const FSD2CpuView& View, UBlackboardComponent& Board) const;

private:

	struct FKey
	{
		const FProperty* Property;
		FBlackboard::FKey Id;
	};
	TArray<FKey> Keys;
};
