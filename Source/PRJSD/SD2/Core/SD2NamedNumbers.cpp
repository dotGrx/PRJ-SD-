// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Core/SD2NamedNumbers.h"
#include "UObject/UnrealType.h"

TArray<FName> FSD2NamedNumbers::GetNames(const UScriptStruct* Of)
{
	TArray<FName> Names;
	for (TFieldIterator<FProperty> It(Of); It; ++It)
	{
		if (It->IsA<FIntProperty>() || It->IsA<FBoolProperty>())
		{
			Names.Add(It->GetFName());
		}
	}
	return Names;
}

TArray<FName> FSD2NamedNumbers::GetSwitches(const UScriptStruct* Of)
{
	TArray<FName> Names;
	for (TFieldIterator<FBoolProperty> It(Of); It; ++It)
	{
		Names.Add(It->GetFName());
	}
	return Names;
}

int32 FSD2NamedNumbers::Get(const UScriptStruct* Of, const void* In, FName Name)
{
	const FProperty* Property = Of->FindPropertyByName(Name);
	if (const FIntProperty* Number = CastField<FIntProperty>(Property))
	{
		return Number->GetPropertyValue_InContainer(In);
	}
	const FBoolProperty* Switch = CastField<FBoolProperty>(Property);
	return Switch && Switch->GetPropertyValue_InContainer(In) ? 1 : 0;
}

void FSD2NamedNumbers::Set(const UScriptStruct* Of, void* In, FName Name, int32 Number)
{
	const FProperty* Property = Of->FindPropertyByName(Name);
	if (const FIntProperty* Whole = CastField<FIntProperty>(Property))
	{
		Whole->SetPropertyValue_InContainer(In, Number);
	}
	else if (const FBoolProperty* Switch = CastField<FBoolProperty>(Property))
	{
		Switch->SetPropertyValue_InContainer(In, Number != 0);
	}
}
