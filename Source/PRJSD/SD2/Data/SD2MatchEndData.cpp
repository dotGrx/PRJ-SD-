// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2MatchEndData.h"
#include "Algo/Count.h"
#include "Engine/Texture2D.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

const FSD2ResultMessage* USD2MatchEndData::Find(ESD2MatchResult Result) const
{
	return Messages.FindByPredicate([Result](const FSD2ResultMessage& M) { return M.Result == Result; });
}

#if WITH_EDITOR
EDataValidationResult USD2MatchEndData::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	auto Fail = [&](const FString& Why)
	{
		Context.AddError(FText::FromString(FString::Printf(TEXT("%s: %s"), *GetName(), *Why)));
		Result = EDataValidationResult::Invalid;
	};
	const UEnum* Results = StaticEnum<ESD2MatchResult>();
	for (int32 i = 0; i < Results->NumEnums() - 1; ++i)
	{
		const uint8 r = (uint8)Results->GetValueByIndex(i);
		if (r == (uint8)ESD2MatchResult::None)
		{
			continue;
		}
		const int32 Num = Algo::CountIf(Messages, [r](const FSD2ResultMessage& M) { return M.Result == (ESD2MatchResult)r; });
		if (Num != 1)
		{
			Fail(FString::Printf(TEXT("%s needs one message, it has %d"), *UEnum::GetValueAsString((ESD2MatchResult)r), Num));
		}
	}
	for (const FSD2ResultMessage& M : Messages)
	{
		if (M.Pictures.ContainsByPredicate([](const FSD2HudPicture& P) { return !P.Picture; }))
		{
			Fail(FString::Printf(TEXT("%s has an empty picture"), *UEnum::GetValueAsString(M.Result)));
		}
	}
	if (VictoryPoses.X > VictoryPoses.Y)
	{
		Fail(TEXT("the first victory pose comes after the last"));
	}
	return Result;
}
#endif
