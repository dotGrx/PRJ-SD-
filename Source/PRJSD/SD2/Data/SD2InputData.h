// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2InputData.generated.h"

class UEnhancedPlayerInput;
class UForceFeedbackEffect;
class UInputAction;
class UInputMappingContext;

/** A button of the pad SD2 is played with. The numbers are the bits of the game's pad word (SD2Pad). */
UENUM(BlueprintType)
enum class ESD2PadButton : uint8
{
	L2 = 0,
	R2 = 1,
	L1 = 2,
	R1 = 3,
	Triangle = 4,
	Circle = 5,
	Cross = 6,
	Square = 7,
	Select = 8,
	Start = 11,
	Up = 12,
	Right = 13,
	Down = 14,
	Left = 15
};

/** Why a player's pad shakes (FUN_80049878). */
UENUM(BlueprintType)
enum class ESD2PadShake : uint8
{
	/** His man has hit somebody. */
	Hits,
	/** His man has been hit. */
	IsHit
};

/** An input action and the button it is. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2PadAction
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
	TObjectPtr<UInputAction> Action;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
	ESD2PadButton Button = ESD2PadButton::Cross;
};

/** A button that is held counts as pressed again and again. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ButtonRepeat
{
	GENERATED_BODY()

	/** It repeats for the first time when it has been held for so many frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Repeat", meta=(ClampMin=1, ClampMax=255))
	int32 After = 18;

	/** Then every so many frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Repeat", meta=(ClampMin=1, ClampMax=255))
	int32 Every = 3;

	/** one look at a pad: the buttons that repeat now. Frames: how long each of them has been held, kept from look to look */
	uint16 Tick(uint16 Held, uint8 (&Frames)[16]) const;
};

/**
 *  How a player's pad and keyboard become the pad SD2 reads (DA_SD2_Input): the mapping context says which key belongs to which
 *  action, this asset says which action is which button.
 */
UCLASS(BlueprintType)
class PRJSD_API USD2InputData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	/** The keys of every action. Each player gets it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
	TObjectPtr<UInputMappingContext> Mapping;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
	TArray<FSD2PadAction> Buttons;

	/** A stick that stands for the direction buttons, in eight directions. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
	TObjectPtr<UInputAction> Stick;

	/** How far the stick has to be pushed for that, 1 = all the way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input", meta=(ClampMin=0.1, ClampMax=1))
	float StickThreshold = 0.5f;

	/** Held buttons in the menus (60 frames a second). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
	FSD2ButtonRepeat MenuRepeat = { 19, 4 };

	/** Held buttons in a match (30 frames a second): SELECT in a royal rumble. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
	FSD2ButtonRepeat MatchRepeat = { 18, 3 };

	/** How the pad shakes when there is a hit (VIBRATION). A new hit takes the place of the one before. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
	TMap<ESD2PadShake, TObjectPtr<UForceFeedbackEffect>> Shakes;

	/** the pad word of what a player holds now */
	uint16 ReadPad(const UEnhancedPlayerInput& Player) const;

	/** the direction buttons a stick stands for (x right, y up) */
	uint16 StickButtons(const FVector2D& Pushed) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
