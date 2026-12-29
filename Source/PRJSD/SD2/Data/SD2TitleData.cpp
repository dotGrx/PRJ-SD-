// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2TitleData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "Engine/StaticMesh.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

const USD2TitleData* USD2TitleLibrary::Find(int32 Number) const
{
	const TObjectPtr<USD2TitleData>* Found = Titles.FindByPredicate([Number](const TObjectPtr<USD2TitleData>& T) { return T && T->Number == Number; });
	return Found ? Found->Get() : nullptr;
}

#if WITH_EDITOR
EDataValidationResult USD2TitleData::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	auto Fail = [&](const TCHAR* Why)
	{
		Context.AddError(FText::FromString(FString::Printf(TEXT("%s: %s"), *GetName(), Why)));
		Result = EDataValidationResult::Invalid;
	};
	if (Number < 1 || Number > 8)
	{
		Fail(TEXT("its number has to be from 1 to 8"));
	}
	if (DisplayName.IsEmpty() || ChampionName.IsEmpty())
	{
		Fail(TEXT("it needs a name for the menus and one for the plate"));
	}
	if (IsForTeams() ? TeamRanking.IsEmpty() : Ranking.IsEmpty())
	{
		Fail(TEXT("nobody holds it: its ranking is empty"));
	}
	return Result;
}

EDataValidationResult USD2TitleLibrary::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	TSet<int32> Numbers;
	for (const TObjectPtr<USD2TitleData>& T : Titles)
	{
		if (!T || Numbers.Contains(T->Number))
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("%s: %s"), *GetName(),
				T ? *FString::Printf(TEXT("two titles have the number %d"), T->Number) : TEXT("an empty entry in the list of titles"))));
			Result = EDataValidationResult::Invalid;
			continue;
		}
		Numbers.Add(T->Number);
	}
	return Result;
}
#endif
