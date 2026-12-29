// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2PauseData.h"
#include "SD2/Data/SD2FontData.h"
#include "SD2/Data/SD2GameData.h"
#include "Engine/Texture2D.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

float FSD2PauseGlow::At(float Frames) const
{
	return Middle + Swing * FMath::Cos((Frames * Step + Start) * UE_TWO_PI / 4096.0f);
}

TArray<FName> USD2PauseData::GetSwitches()
{
	return FSD2GameOptions::GetSwitches();
}

#if WITH_EDITOR
EDataValidationResult USD2PauseData::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	auto Need = [&](bool bThere, const FString& What)
	{
		if (!bThere)
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("%s: %s"), *GetName(), *What)));
			Result = EDataValidationResult::Invalid;
		}
	};
	auto Letters = [&](const FString& Text)
	{
		for (int32 At = 0; Font && At < Text.Len();)
		{
			const int32 From = At;
			const FSD2FontLetter* L = Font->Next(Text, At);
			Need(L && Text.Mid(From).StartsWith(L->Letter), FString::Printf(TEXT("%s has not all letters of \"%s\""), *Font->GetName(), *Text));
			At = FMath::Max(At, From + 1);
		}
	};
	Need(Font != nullptr, TEXT("there is no font"));
	Need(Ball != nullptr, TEXT("there is no picture of the ball"));
	Need(Lines.ContainsByPredicate([](const FSD2PauseLine& L) { return L.Does == ESD2PauseDoes::GoesOn; }), TEXT("no line goes on with the match"));
	for (const FSD2PauseLine& L : Lines)
	{
		Letters(L.Text);
		Need(L.Does != ESD2PauseDoes::SetsAnOption || GetSwitches().Contains(L.Option), FString::Printf(TEXT("\"%s\": there is no option %s"), *L.Text, *L.Option.ToString()));
	}
	for (const FSD2PauseText* T : { &Title, &PadIsMissing, &On, &Off, &Leave.Question, &Leave.Yes, &Leave.No, &Option.Question, &Option.Yes, &Option.No })
	{
		Letters(T->Text);
	}
	return Result;
}
#endif
