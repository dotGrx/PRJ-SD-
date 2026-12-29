// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2HudData.h"
#include "SD2/Data/SD2FontData.h"
#include "Engine/Texture2D.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#if WITH_EDITOR
EDataValidationResult USD2HudData::IsDataValid(FDataValidationContext& Context) const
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
	auto Letters = [&](const USD2FontData* Font, const TCHAR* Needed, const TCHAR* What)
	{
		Need(Font != nullptr, FString::Printf(TEXT("%s has no font"), What));
		for (const TCHAR* C = Needed; Font && *C; ++C)
		{
			const FString Letter(1, C);
			Need(Font->Letters.ContainsByPredicate([&Letter](const FSD2FontLetter& L) { return L.Letter == Letter; }),
				FString::Printf(TEXT("%s: %s has no \"%s\""), What, *Font->GetName(), *Letter));
		}
	};
	const TCHAR* const Digits = TEXT("0123456789");
	Need(Plates.Num() > 0, TEXT("there is no plate"));
	for (int32 i = 0; i < Plates.Num(); ++i)
	{
		Need(Plates[i].Picture != nullptr, FString::Printf(TEXT("plate %d has no picture"), i));
	}
	Letters(NameFont, TEXT(""), TEXT("the names"));
	Letters(ScoreFont, Digits, TEXT("the score"));
	Letters(Clock.Font, TEXT("0123456789:"), TEXT("the clock"));
	Letters(Count.Pin.Font, Digits, TEXT("the count of a pin"));
	Letters(Count.RingOut.Font, Digits, TEXT("the count of a ring-out"));
	Letters(Countdown.Number.Font, Digits, TEXT("the countdown"));
	Letters(Beaten.Number.Font, Digits, TEXT("the number of beaten men"));
	Letters(Beaten.Text.Font, TEXT(""), TEXT("the text over the number of beaten men"));
	Letters(Players.Prompt.Font, TEXT(""), TEXT("the players' prompt"));
	Letters(Loading.Text.Font, TEXT(""), TEXT("NOW LOADING"));
	Need(Clock.NoLimit.Picture && Count.Frame.Picture && Count.Pin.Label.Picture && Count.RingOut.Label.Picture, TEXT("a picture of the clock or the count is missing"));
	Need(Special.Picture && HolderPicture && SmackDown, TEXT("a picture of the specials is missing"));
	Need(Players.Computer && Players.Tags.Num() > 0 && !Players.Tags.Contains(nullptr), TEXT("a player's tag is missing"));
	Need(Window.Edge.Num() == 9, TEXT("the edge of a window needs nine colours"));
	Need(Indicator.Rings.Num() > 0, TEXT("no man has a ring"));
	Need(!Indicator.Square.IsNull() && !Indicator.RingMaterial.IsNull() && !Indicator.ArrowMaterial.IsNull(), TEXT("the indicator has no mesh or no material"));
	Need(Numbers.Num() > 0, TEXT("it does not say where the digits of a number are"));
	for (int32 i = 0; i < Numbers.Num(); ++i)
	{
		Need(Numbers[i].Left.Num() == i + 1, FString::Printf(TEXT("a number with %d digits needs as many places, it has %d"), i + 1, Numbers[i].Left.Num()));
	}
	return Result;
}
#endif
