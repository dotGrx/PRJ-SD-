// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Input/SD2Pads.h"
#include "SD2Rumble.generated.h"

class USD2MatchTypeData;
class USD2RumbleFeature;
class USD2WrestlerData;
struct FSD2Fighter;
struct FSD2MatchEntrant;
struct FSD2Rng;

/**
 *  Who comes into a royal rumble, and in which order (RE/royal_rumble_findings.md 1.2). It is drawn when the select screen is left
 *  and goes into the match with the match set-up.
 */
USTRUCT()
struct PRJSD_API FSD2RumbleDraw
{
	GENERATED_BODY()

	/** the match type it was drawn for; null: there is none */
	UPROPERTY()
	TObjectPtr<const USD2MatchTypeData> Type;

	/** everybody who takes part; the first ones start in the ring, one on each place of the match */
	UPROPERTY()
	TArray<TObjectPtr<const USD2WrestlerData>> Order;

	/** whom each player has chosen, by pad; null: nobody plays with it (0x80096362) */
	UPROPERTY()
	TArray<TObjectPtr<const USD2WrestlerData>> PlayersMen;

	bool IsFor(const USD2MatchTypeData* Match) const { return Match && Match == Type && Order.Num() > 0; }
	void Reset() { *this = FSD2RumbleDraw(); }

	/** FUN_800B08B4: the men on the places come in with their numbers (FSD2MatchEntrant::EntryNumber), everybody else is drawn among
	 *  the wrestlers who may take part. After it the places have the men who start */
	void Draw(const USD2MatchTypeData& InType, TArray<FSD2MatchEntrant>& Places, FSD2Rng& Rng, TFunctionRef<bool(const USD2WrestlerData&)> MayTakePart);
	/** the same with everybody who is on the select screen */
	void Draw(const USD2MatchTypeData& InType, TArray<FSD2MatchEntrant>& Places, FSD2Rng& Rng);

	/** the match is not played after all: the players' places have their own men again */
	void TakeBack(TArray<FSD2MatchEntrant>& Places) const;

	/** the pad of the player whose man he is, -1 = the computer's */
	int32 PadOf(const USD2WrestlerData* Man) const { return Man ? PlayersMen.FindLast(Man) : INDEX_NONE; }

	FString Describe() const;
};

/**
 *  A royal rumble while it runs: the match loop's part of it (FUN_800199CC under B8, RE/royal_rumble_findings.md 2). Whoever goes over
 *  the top rope is out; the next man is counted down to and takes his place. The players' cursors go from plate to plate, and with
 *  SELECT a player takes over one of the computer's men (FUN_80018E98). How long and how loud all of it is comes from the match type's
 *  USD2RumbleFeature.
 */
struct PRJSD_API FSD2Rumble
{
	/** how many started in the ring, how many come in later, how many of those have come in (0x80080E46) */
	int32 Starters = 0;
	int32 ToCome = 0;
	int32 CameIn = 0;
	/** game frames until the next one comes in (0x8008C140), -1 = nobody is on his way; the place he takes (0x8008C144) */
	int32 Countdown = -1;
	int32 Place = 0;
	/** the place each player's cursor is on (0x80080E1C) */
	int32 Cursors[SD2::NumPads] = {};

	TFunction<void(int32 Id, int32 Volume)> OnSound;
	TFunction<void()> OnFadeMusic;

	void Begin(int32 InStarters, int32 InToCome);

	/** as long as somebody comes nobody can win */
	bool IsMoreToCome() const { return CameIn < ToCome; }

	/** FUN_80018E98, once a game frame. Men and PadOfPlace by the places of the match */
	void TickPlayers(TConstArrayView<FSD2Fighter*> Men, const FSD2MatchPads& Pads, TArrayView<int32> PadOfPlace);

	/** he has this pad from now on, and whoever had it gets his: that man, null if it was his already */
	static FSD2Fighter* TakePad(TConstArrayView<FSD2Fighter*> Men, TArrayView<int32> PadOfPlace, int32 Place, int32 Pad);

	/** who just came in on this place is the own man of the player with this pad: he leaves whomever he has been playing with */
	static void GiveToPlayer(TConstArrayView<FSD2Fighter*> Men, TArrayView<int32> PadOfPlace, int32 Place, int32 Pad);

	/** once a game frame, when everybody has moved. ThrownOut: the places of the men who are out, in the order they went; whoever is
	 *  replaced next is taken off. True: the next man (number Starters + CameIn) comes in now, on Place */
	bool TickCountdown(const USD2RumbleFeature& Feature, TArray<int32>& ThrownOut, FSD2Rng& Rng);

	/** what the picture of this frame shows. SD2 counts when a frame has been drawn already, so the box is seen with the next one */
	int32 GetShownCount() const { return Shown.Count; }                  // -1 = no box
	bool IsLoadingShown() const { return Shown.bLoading; }
	int32 GetShownEntrant() const { return Shown.Entrant; }

private:

	struct FPicture
	{
		int32 Count = -1;
		bool bLoading = false;
		int32 Entrant = 0;
	};
	FPicture Shown, Next;
};
