// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2DataAsset.h"
#include "UObject/UnrealType.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#include "UObject/PropertyIterator.h"
#endif

uint32 USD2DataAsset::Revision = 1;

#if WITH_EDITOR
bool USD2DataAsset::HasListsLike(const UStruct* Struct, const void* Data, const void* Like, FDataValidationContext& Context)
{
	bool bOk = true;
	for (TFieldIterator<FProperty> It(Struct); It; ++It)
	{
		const void* A = It->ContainerPtrToValuePtr<void>(Data);
		const void* B = It->ContainerPtrToValuePtr<void>(Like);
		if (const FStructProperty* Inner = CastField<FStructProperty>(*It))
		{
			bOk &= HasListsLike(Inner->Struct, A, B, Context);
		}
		else if (const FArrayProperty* List = CastField<FArrayProperty>(*It); List && CastField<FIntProperty>(List->Inner))
		{
			const int32 Num = FScriptArrayHelper(List, A).Num(), Wanted = FScriptArrayHelper(List, B).Num();
			if (Num != Wanted)
			{
				Context.AddError(FText::FromString(FString::Printf(TEXT("%s needs %d numbers, not %d."), *It->GetName(), Wanted, Num)));
				bOk = false;
			}
		}
	}
	return bOk;
}

bool USD2DataAsset::HasAllAssets(FDataValidationContext& Context) const
{
	bool bOk = true;
	for (TPropertyValueIterator<FObjectPropertyBase> It(GetClass(), this); It; ++It)
	{
		const FSoftObjectProperty* Later = CastField<FSoftObjectProperty>(It.Key());
		const bool bEmpty = Later ? Later->GetPropertyValue(It.Value()).IsNull() : !It.Key()->GetObjectPropertyValue(It.Value());
		// (whatever it is a part of may say so for it: a picture with its place)
		TArray<const FProperty*> Chain;
		It.GetPropertyChain(Chain);
		if (bEmpty && !Chain.ContainsByPredicate([](const FProperty* P) { return P->HasMetaData(TEXT("MayBeEmpty")); }))
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("%s: %s is empty"), *GetName(), *It.GetPropertyPathDebugString())));
			bOk = false;
		}
	}
	return bOk;
}
#endif
