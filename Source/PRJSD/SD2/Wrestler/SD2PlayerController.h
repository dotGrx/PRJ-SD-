// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "SD2PlayerController.generated.h"

/**
 *  One player: his keys and his pad go through Enhanced Input (the mapping context and the actions of DA_SD2_Input) and come out as the
 *  pad word SD2 reads. It goes to USD2PadSubsystem under his number; the menus and the match take it from there, and in a match it
 *  belongs to whoever has that number.
 */
UCLASS()
class ASD2PlayerController : public APlayerController
{
	GENERATED_BODY()

public:

	ASD2PlayerController();

	/** the pads go on being read while the match is paused: its menu listens to them */
	virtual void PostProcessInput(const float DeltaTime, const bool bGamePaused) override;

	/** which pad he has: 0 = the first */
	int32 GetPadNumber() const;

	/** the pad word of what he holds now */
	uint16 ReadPad() const;

protected:

	virtual void SetupInputComponent() override;
};
