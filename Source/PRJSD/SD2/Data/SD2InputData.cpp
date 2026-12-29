// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2InputData.h"
#include "SD2/Wrestler/SD2Locomotion.h"
#include "EnhancedActionKeyMapping.h"
#include "EnhancedPlayerInput.h"
#include "GameFramework/ForceFeedbackEffect.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

uint16 FSD2ButtonRepeat::Tick(uint16 Held, uint8 (&Frames)[16]) const
{
	uint16 Now = 0;
	for (int32 b = 0; b < 16; ++b)
	{
		const uint16 Button = uint16(1 << b);
		Frames[b] = Held & Button ? uint8(Frames[b] + 1) : 0;
		if (Frames[b] >= FMath::Max(After, 1))
		{
			Frames[b] = uint8(FMath::Max(After - Every, 0));
			Now |= Button;
		}
	}
	return Now;
}

uint16 USD2InputData::ReadPad(const UEnhancedPlayerInput& Player) const
{
	uint16 Pad = Stick ? StickButtons(Player.GetActionValue(Stick).Get<FVector2D>()) : 0;
	for (const FSD2PadAction& B : Buttons)
	{
		if (B.Action && Player.GetActionValue(B.Action).Get<bool>())
		{
			Pad |= uint16(1 << (int32)B.Button);
		}
	}
	return Pad;
}

uint16 USD2InputData::StickButtons(const FVector2D& Pushed) const
{
	if (Pushed.Size() < StickThreshold)
	{
		return 0;
	}
	static const uint16 Sectors[8] =
	{
		SD2Pad::Right, SD2Pad::Right | SD2Pad::Up, SD2Pad::Up, SD2Pad::Up | SD2Pad::Left,
		SD2Pad::Left, SD2Pad::Left | SD2Pad::Down, SD2Pad::Down, SD2Pad::Down | SD2Pad::Right
	};
	return Sectors[(FMath::RoundToInt(FMath::RadiansToDegrees(FMath::Atan2(Pushed.Y, Pushed.X)) / 45.0) + 8) % 8];
}

#if WITH_EDITOR
EDataValidationResult USD2InputData::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	auto Fail = [&](const FString& Why)
	{
		Context.AddError(FText::FromString(FString::Printf(TEXT("%s: %s"), *GetName(), *Why)));
		Result = EDataValidationResult::Invalid;
	};
	if (!Mapping)
	{
		Fail(TEXT("it has no mapping context, nobody can press anything"));
		return Result;
	}
	const UEnum* Names = StaticEnum<ESD2PadButton>();
	for (int32 i = 0; i < Names->NumEnums() - 1; ++i)
	{
		const ESD2PadButton Button = (ESD2PadButton)Names->GetValueByIndex(i);
		if (!Buttons.ContainsByPredicate([Button](const FSD2PadAction& B) { return B.Button == Button; }))
		{
			Fail(FString::Printf(TEXT("no action is the button %s"), *Names->GetNameStringByIndex(i)));
		}
	}
	for (const FSD2PadAction& B : Buttons)
	{
		if (!B.Action || !Mapping->GetMappings().ContainsByPredicate([&B](const FEnhancedActionKeyMapping& M) { return M.Action == B.Action && M.Key.IsValid(); }))
		{
			Fail(FString::Printf(TEXT("%s has no key in %s"), *GetNameSafe(B.Action), *Mapping->GetName()));
		}
	}
	const UEnum* Why = StaticEnum<ESD2PadShake>();
	for (int32 i = 0; i < Why->NumEnums() - 1; ++i)
	{
		if (!Shakes.FindRef((ESD2PadShake)Why->GetValueByIndex(i)))
		{
			Fail(FString::Printf(TEXT("the pad does not shake for %s"), *Why->GetNameStringByIndex(i)));
		}
	}
	if (Stick && Stick->ValueType != EInputActionValueType::Axis2D)
	{
		Fail(FString::Printf(TEXT("%s is not a stick (Axis2D)"), *Stick->GetName()));
	}
	return Result;
}
#endif
