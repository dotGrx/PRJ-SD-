// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2PpvData.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/Data/SD2TitleData.h"
#include "SD2/Data/SD2WrestlerData.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult USD2PpvData::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Base = Super::IsDataValid(Context);
	bool bOk = HasAllAssets(Context);
	auto Need = [&](bool bHas, const TCHAR* Text)
	{
		if (!bHas)
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("%s: %s"), *GetName(), Text)));
			bOk = false;
		}
	};
	auto Grows = [](const TArray<FSD2PpvStep>& Steps)
	{
		for (int32 i = 1; i < Steps.Num(); ++i)
		{
			if (Steps[i].UpTo <= Steps[i - 1].UpTo)
			{
				return false;
			}
		}
		return !Steps.IsEmpty();
	};
	Need(!Name.IsEmpty() && Name.Len() <= LongestName, TEXT("the usual name is too long, or there is none"));
	Need(!Men.ContainsByPredicate([this](const FSD2PpvMan& M) { return M.Draws.Num() != Classes.Num(); }) && Others.Draws.Num() == Classes.Num(),
		TEXT("everybody needs a number for every class of match"));
	Need(!Luck.IsEmpty() && Luck[0].Stars == 0 && !Luck.ContainsByPredicate([](const FSD2PpvLuck& L) { return L.Below <= L.Least; }) && Skipped.Below > Skipped.Least,
		TEXT("luck: the first line is for a match without a star, and each needs numbers to draw from"));
	Need(!Action.Lengths.IsEmpty() && !Action.Lengths.ContainsByPredicate([&Grows](const FSD2PpvLength& L) { return !Grows(L.Hits); }) && Grows(Action.Things),
		TEXT("the steps have to go up"));
	Need(FirstMatches.Num() == Kept, TEXT("AUDIENCE RANKING: a new game has as many matches as are kept"));
	return CombineDataValidationResults(Base, bOk ? EDataValidationResult::Valid : EDataValidationResult::Invalid);
}
#endif
