// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"

/** The numbers and switches of a struct by their names, as the rows of a menu's page set them (FSD2RulesRow::Option). A switch is 0 or 1. */
struct PRJSD_API FSD2NamedNumbers
{
	static TArray<FName> GetNames(const UScriptStruct* Of);
	static TArray<FName> GetSwitches(const UScriptStruct* Of);
	/** 0 if there is none of that name */
	static int32 Get(const UScriptStruct* Of, const void* In, FName Name);
	static void Set(const UScriptStruct* Of, void* In, FName Name, int32 Number);
};
