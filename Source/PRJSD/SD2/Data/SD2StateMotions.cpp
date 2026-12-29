// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2StateMotions.h"
#include "SD2/Data/SD2GameData.h"
#include "Misc/DataValidation.h"

const USD2StateMotions& USD2StateMotions::Get()
{
	// asked many times a frame: kept until some data asset is edited
	static TWeakObjectPtr<const USD2StateMotions> Kept;
	static uint32 KeptRevision = 0;
	const USD2StateMotions* Found = KeptRevision == GetRevision() ? Kept.Get() : nullptr;
	if (!Found)
	{
		Found = USD2GameData::GetStateMotions();
		if (!Found)
		{
			return *GetDefault<USD2StateMotions>();
		}
		Kept = Found;
		KeptRevision = GetRevision();
	}
	return *Found;
}

#if WITH_EDITOR
EDataValidationResult USD2StateMotions::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Base = Super::IsDataValid(Context);
	bool bOk = true;
	auto Wrong = [&](const FString& Text)
	{
		Context.AddError(FText::FromString(Text));
		bOk = false;
	};
	auto Number = [&](const FString& Name, int32 Motion)
	{
		if (Motion < 0 || Motion > 0x3FFF)
		{
			Wrong(FString::Printf(TEXT("%s: a motion has a number from 0 to 16383, not %d."), *Name, Motion));
		}
	};
	auto Range = [&](const FString& Name, const FSD2MotionRange& R)
	{
		Number(Name, R.First);
		Number(Name, R.Last);
		if (R.Last < R.First)
		{
			Wrong(FString::Printf(TEXT("%s: the last motion comes before the first."), *Name));
		}
	};
	auto Set = [&](const FString& Name, const FSD2MotionSet& S)
	{
		if (S.Ranges.IsEmpty())
		{
			Wrong(FString::Printf(TEXT("%s has no motions."), *Name));
		}
		for (const FSD2MotionRange& R : S.Ranges)
		{
			Range(Name, R);
		}
	};
	// every motion of every group, whatever it is called
	for (TFieldIterator<FStructProperty> Group(GetClass(), EFieldIteratorFlags::ExcludeSuper); Group; ++Group)
	{
		const void* In = Group->ContainerPtrToValuePtr<void>(this);
		for (TFieldIterator<FProperty> It(Group->Struct); It; ++It)
		{
			const FString Name = Group->GetName() + TEXT(".") + It->GetName();
			if (const FIntProperty* One = CastField<FIntProperty>(*It))
			{
				Number(Name, One->GetPropertyValue_InContainer(In));
			}
			else if (CastField<FArrayProperty>(*It))
			{
				const TArray<int32>& List = *It->ContainerPtrToValuePtr<TArray<int32>>(In);
				if (List.IsEmpty())
				{
					Wrong(FString::Printf(TEXT("%s has no motions to draw from."), *Name));
				}
				for (const int32 Motion : List)
				{
					Number(Name, Motion);
				}
			}
			else if (const FStructProperty* Several = CastField<FStructProperty>(*It))
			{
				if (Several->Struct == FSD2MotionRange::StaticStruct())
				{
					Range(Name, *It->ContainerPtrToValuePtr<FSD2MotionRange>(In));
				}
				else if (Several->Struct == FSD2MotionSet::StaticStruct())
				{
					Set(Name, *It->ContainerPtrToValuePtr<FSD2MotionSet>(In));
				}
			}
		}
	}
	for (const FSD2StateRule& S : States)
	{
		Set(StaticEnum<ESD2ManState>()->GetNameStringByValue((int64)S.State), S.Motions);
	}
	return CombineDataValidationResults(Base, bOk ? EDataValidationResult::Valid : EDataValidationResult::Invalid);
}
#endif
