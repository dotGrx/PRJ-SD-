// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SD2Pads.generated.h"

enum class ESD2PadShake : uint8;

namespace SD2
{
	/** SD2 is played with up to four pads (two and a multitap) */
	constexpr int32 NumPads = 4;

	/** the pad numbers of a match's places (setup +3): the players' stay, the others (-1) get the first ones that are free, in the
	 *  order of the places; a place that stays empty takes one too (FUN_800B0644, FUN_800B05A0) */
	PRJSD_API void HandOutPads(TArrayView<int32> Places);
}

/**
 *  The players' pads, 1 to 4 (here 0 to 3): every local player is one, in the order they joined. The first has the keyboard too: he is there
 *  until the pad he plays with is pulled out, and again as soon as he presses a key. Whoever plugs in another pad joins as the next player; his
 *  number stays his when it is pulled out.
 *  The player controllers feed it, the menus and the match take from it.
 */
UCLASS()
class PRJSD_API USD2PadSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	static USD2PadSubsystem* Get(const UObject* InWorld);

	/** a player for every pad that is plugged in. The levels call it when they start; pads that come later join by themselves */
	void JoinPlayers();

	/** there is somebody who can press its buttons (0x8008BE30, the menus' 0x8010DAC8) */
	bool IsConnected(int32 Pad) const;
	/** the same for all of them: bit n = pad n */
	int32 GetConnected() const;

	/** what a player holds now: from his controller, every rendered frame */
	void Feed(int32 Pad, uint16 Held);

	struct FButtons
	{
		uint16 Held = 0;
		uint16 Pressed = 0;
	};
	/** what is held now, and what was pressed since the last call: a press between two looks is not lost */
	FButtons Take(int32 Pad);
	uint16 GetHeld(int32 Pad) const { return Pad >= 0 && Pad < SD2::NumPads ? Pads[Pad].Held : 0; }
	/** nobody was looking (a loading screen): what was pressed meanwhile does not count */
	void Forget();

	/** a player feels a hit in his hands. A run nobody watches leaves the real pads alone */
	void Shake(int32 Pad, ESD2PadShake How) const;
	/** nobody's pad shakes any more */
	void StopShaking() const;

	/** Testing: this pad word is held on a pad, the real one is not read any more. -SD2DebugPad on the command line starts with the first pad
	 *  like that and nobody else, -SD2DebugPads=n with n of them; no real pad is read then */
	static constexpr int32 RealPad = -1;
	static constexpr int32 NoPad = -2;
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void SetDebugPad(int32 Pad, int32 Held);

private:

	struct FPad
	{
		uint16 Held = 0;
		uint16 Pressed = 0;
		int32 Debug = RealPad;
	};
	FPad Pads[SD2::NumPads];
	bool bOnlyDebug = false;
	/** the first player had a pad in his hands, and it was pulled out */
	bool bFirstIsGone = false;

	void Note(FPad& Pad, uint16 Held);
	void OnDevice(EInputDeviceConnectionState State, FPlatformUserId User, FInputDeviceId Device);
	FDelegateHandle DeviceHandle;
};

/**
 *  The pads as a match reads them (0x8008BE3C held, 0x8008BE44 the frame before), once per game frame. They belong to numbers, not to
 *  men: everybody has a number (W+0xAB), and whoever drives him presses that pad - a player, or the computer, which writes its own
 *  buttons over what is there.
 */
struct PRJSD_API FSD2MatchPads
{
	/** FUN_80025A44, at the head of every game frame */
	void Poll(USD2PadSubsystem* From);
	/** FUN_80025A2C: the computer's buttons */
	void Press(int32 Pad, uint16 Buttons);
	/** what is held now counts as held, nothing as pressed */
	void Settle();

	/** there was a pad when they were read (0x8008BE30) */
	bool IsConnected(int32 Pad) const { return IsPad(Pad) && (Connected & 1 << Pad) != 0; }

	uint16 GetHeld(int32 Pad) const { return IsPad(Pad) ? Held[Pad] : 0; }
	uint16 GetPressed(int32 Pad) const { return IsPad(Pad) ? uint16((Held[Pad] & ~Last[Pad]) | Taps[Pad]) : 0; }

	/** what the player himself holds (0x8008BE4C) and presses, whatever the computer has written over it; a button he keeps holding
	 *  is pressed again and again (0x8008BE34) */
	uint16 GetPlayersHeld(int32 Pad) const { return IsPad(Pad) ? Players[Pad].Held : 0; }
	uint16 GetPlayersPressed(int32 Pad) const { return IsPad(Pad) ? Players[Pad].Pressed : 0; }

private:

	static bool IsPad(int32 Pad) { return Pad >= 0 && Pad < SD2::NumPads; }

	uint16 Held[SD2::NumPads] = {};
	uint16 Last[SD2::NumPads] = {};
	uint16 Taps[SD2::NumPads] = {};
	int32 Connected = 0;

	struct FPlayer
	{
		uint16 Held = 0;
		uint16 Pressed = 0;
		uint8 Frames[16] = {};
	};
	FPlayer Players[SD2::NumPads];
};
