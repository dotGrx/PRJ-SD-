// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Input/SD2Pads.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2InputData.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/ForceFeedbackEffect.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/InputDeviceSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

DEFINE_LOG_CATEGORY_STATIC(LogSD2Pads, Log, All);

/** a hit in the hands: the one before stops */
static const FName SD2HitTag = TEXT("SD2Hit");

void SD2::HandOutPads(TArrayView<int32> Places)
{
	for (int32& Mine : Places)
	{
		for (int32 Pad = 0; Mine < 0 && Pad < NumPads; ++Pad)
		{
			Mine = Places.Contains(Pad) ? -1 : Pad;
		}
		Mine = FMath::Max(Mine, 0);
	}
}

// ---------------------------------------------------------------------------------------------- the players' pads

USD2PadSubsystem* USD2PadSubsystem::Get(const UObject* InWorld)
{
	const UWorld* World = GEngine && InWorld ? GEngine->GetWorldFromContextObject(InWorld, EGetWorldErrorMode::ReturnNull) : nullptr;
	UGameInstance* Game = World ? World->GetGameInstance() : nullptr;
	return Game ? Game->GetSubsystem<USD2PadSubsystem>() : nullptr;
}

void USD2PadSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	int32 NumDebug = FParse::Param(FCommandLine::Get(), TEXT("SD2DebugPad")) ? 1 : 0;
	FParse::Value(FCommandLine::Get(), TEXT("SD2DebugPads="), NumDebug);
	bOnlyDebug = NumDebug > 0;                                   // a headless probe never reads the user's own pads
	for (int32 i = 0; i < FMath::Min(NumDebug, SD2::NumPads); ++i)
	{
		Pads[i].Debug = 0;
	}
	DeviceHandle = IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().AddUObject(this, &USD2PadSubsystem::OnDevice);
}

void USD2PadSubsystem::Deinitialize()
{
	IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().Remove(DeviceHandle);
	Super::Deinitialize();
}

void USD2PadSubsystem::OnDevice(EInputDeviceConnectionState State, FPlatformUserId User, FInputDeviceId Device)
{
	const ULocalPlayer* First = GetGameInstance() ? GetGameInstance()->GetLocalPlayerByIndex(0) : nullptr;
	if (First && First->GetPlatformUserId() == User)
	{
		// (a pad that only lies there while he plays with the keyboard is not missed)
		const UInputDeviceSubsystem* Devices = UInputDeviceSubsystem::Get();
		bFirstIsGone = State == EInputDeviceConnectionState::Disconnected && Devices
			&& Devices->GetMostRecentlyUsedHardwareDevice(User).PrimaryDeviceType == EHardwareDevicePrimaryType::Gamepad;
	}
	JoinPlayers();
}

void USD2PadSubsystem::JoinPlayers()
{
	UGameInstance* Game = GetGameInstance();
	const UWorld* World = Game ? Game->GetWorld() : nullptr;
	if (bOnlyDebug || !World || !World->HasBegunPlay() || !World->GetAuthGameMode())
	{
		return;                                                  // (no level yet: the next one calls this)
	}
	const IPlatformInputDeviceMapper& Mapper = IPlatformInputDeviceMapper::Get();
	TArray<FInputDeviceId> Devices;
	Mapper.GetAllConnectedInputDevices(Devices);
	Devices.Sort();
	for (const FInputDeviceId Device : Devices)
	{
		const FPlatformUserId User = Mapper.GetUserForInputDevice(Device);
		if (Game->GetNumLocalPlayers() >= SD2::NumPads || !User.IsValid() || Mapper.IsUnpairedUserId(User) || Game->FindLocalPlayerFromPlatformUserId(User))
		{
			continue;
		}
		FString Error;
		const ULocalPlayer* Player = Game->CreateLocalPlayer(User, Error, true);
		UE_LOG(LogTemp, Display, TEXT("SD2: pad %d: %s"), Player ? Player->GetIndexInGameInstance() + 1 : Game->GetNumLocalPlayers() + 1, Player ? TEXT("a player has joined") : *Error);
	}
}

bool USD2PadSubsystem::IsConnected(int32 Pad) const
{
	if (Pad < 0 || Pad >= SD2::NumPads)
	{
		return false;
	}
	if (bOnlyDebug || Pads[Pad].Debug != RealPad)
	{
		return Pads[Pad].Debug >= 0;
	}
	if (Pad == 0)
	{
		return !bFirstIsGone;                                    // (the keyboard)
	}
	const ULocalPlayer* Player = GetGameInstance() ? GetGameInstance()->GetLocalPlayerByIndex(Pad) : nullptr;
	TArray<FInputDeviceId> Devices;
	return Player && IPlatformInputDeviceMapper::Get().GetAllConnectedInputDevicesForUser(Player->GetPlatformUserId(), Devices) > 0;
}

int32 USD2PadSubsystem::GetConnected() const
{
	int32 Mask = 0;
	for (int32 i = 0; i < SD2::NumPads; ++i)
	{
		Mask |= IsConnected(i) ? 1 << i : 0;
	}
	return Mask;
}

void USD2PadSubsystem::Note(FPad& Pad, uint16 Held)
{
	Pad.Pressed |= Held & ~Pad.Held;
	Pad.Held = Held;
}

void USD2PadSubsystem::Feed(int32 Pad, uint16 Held)
{
	if (!bOnlyDebug && Pad >= 0 && Pad < SD2::NumPads && Pads[Pad].Debug == RealPad)
	{
		bFirstIsGone &= Pad != 0 || Held == 0;
		Note(Pads[Pad], Held);
	}
}

USD2PadSubsystem::FButtons USD2PadSubsystem::Take(int32 Pad)
{
	FButtons Out;
	if (Pad >= 0 && Pad < SD2::NumPads)
	{
		Out.Held = Pads[Pad].Held;
		Out.Pressed = Pads[Pad].Pressed;
		Pads[Pad].Pressed = 0;
	}
	return Out;
}

void USD2PadSubsystem::Shake(int32 Pad, ESD2PadShake How) const
{
	const USD2InputData* Data = USD2GameData::GetInput();
	UForceFeedbackEffect* Effect = Data ? Data->Shakes.FindRef(How) : nullptr;
	UE_LOG(LogSD2Pads, Verbose, TEXT("pad %d shakes: %s (%s)"), Pad + 1, *UEnum::GetValueAsString(How), *GetNameSafe(Effect));
	const UGameInstance* Game = GetGameInstance();
	const ULocalPlayer* Player = Game && !bOnlyDebug && !FApp::IsUnattended() ? Game->GetLocalPlayerByIndex(Pad) : nullptr;
	APlayerController* Controller = Player ? Player->GetPlayerController(Game->GetWorld()) : nullptr;
	if (Controller && Effect)
	{
		FForceFeedbackParameters Once;
		Once.Tag = SD2HitTag;
		Controller->ClientPlayForceFeedback(Effect, Once);
	}
}

void USD2PadSubsystem::StopShaking() const
{
	const UGameInstance* Game = GetGameInstance();
	for (const ULocalPlayer* Player : Game ? Game->GetLocalPlayers() : TArray<ULocalPlayer*>())
	{
		if (APlayerController* Controller = Player ? Player->GetPlayerController(Game->GetWorld()) : nullptr)
		{
			Controller->ClientStopForceFeedback(nullptr, SD2HitTag);
		}
	}
}

void USD2PadSubsystem::Forget()
{
	for (FPad& P : Pads)
	{
		P.Pressed = 0;
	}
}

void USD2PadSubsystem::SetDebugPad(int32 Pad, int32 Held)
{
	if (Pad >= 0 && Pad < SD2::NumPads)
	{
		Pads[Pad].Debug = Held;
		Note(Pads[Pad], uint16(FMath::Max(Held, 0)));
	}
}

// ---------------------------------------------------------------------------------------------- the match's pads

void FSD2MatchPads::Poll(USD2PadSubsystem* From)
{
	const USD2InputData* Data = USD2GameData::GetInput();
	Connected = From ? From->GetConnected() : 0;
	for (int32 i = 0; i < SD2::NumPads; ++i)
	{
		const USD2PadSubsystem::FButtons Now = From ? From->Take(i) : USD2PadSubsystem::FButtons();
		Last[i] = Held[i];
		Held[i] = Now.Held | Now.Pressed;
		Taps[i] = Now.Pressed;
		FPlayer& P = Players[i];
		P.Pressed = uint16(Held[i] & ~P.Held) | Now.Pressed | (Data ? Data->MatchRepeat.Tick(Held[i], P.Frames) : 0);
		P.Held = Held[i];
	}
}

void FSD2MatchPads::Settle()
{
	for (int32 i = 0; i < SD2::NumPads; ++i)
	{
		Last[i] = Held[i];
		Taps[i] = 0;
		Players[i].Pressed = 0;
	}
}

void FSD2MatchPads::Press(int32 Pad, uint16 Buttons)
{
	if (IsPad(Pad))
	{
		Held[Pad] = Buttons;
		Taps[Pad] = 0;
	}
}
