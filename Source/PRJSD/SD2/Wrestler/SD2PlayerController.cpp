// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Wrestler/SD2PlayerController.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2InputData.h"
#include "SD2/Input/SD2Pads.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"

ASD2PlayerController::ASD2PlayerController()
{
	bAutoManageActiveCameraTarget = false;
}

void ASD2PlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	const USD2InputData* Data = USD2GameData::GetInput();
	UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	if (Data && Data->Mapping && Input)
	{
		Input->AddMappingContext(Data->Mapping, 0);
	}
}

int32 ASD2PlayerController::GetPadNumber() const
{
	const ULocalPlayer* Local = GetLocalPlayer();
	return Local ? Local->GetIndexInGameInstance() : INDEX_NONE;
}

uint16 ASD2PlayerController::ReadPad() const
{
	const USD2InputData* Data = USD2GameData::GetInput();
	const UEnhancedPlayerInput* Input = Cast<UEnhancedPlayerInput>(PlayerInput);
	return Data && Input ? Data->ReadPad(*Input) : 0;
}

void ASD2PlayerController::PostProcessInput(const float DeltaTime, const bool bGamePaused)
{
	Super::PostProcessInput(DeltaTime, bGamePaused);
	if (USD2PadSubsystem* Pads = USD2PadSubsystem::Get(this))
	{
		Pads->Feed(GetPadNumber(), ReadPad());
	}
}
