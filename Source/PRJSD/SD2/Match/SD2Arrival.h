// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2Arrival.generated.h"

struct FSD2Fighter;

/** The end of an arena's aisle: where somebody who comes into the running match starts from. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2AisleEnd
{
	GENERATED_BODY()

	/** Position from the centre of the ring (PS1 units: the ropes are at 2600). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Aisle")
	int32 X = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Aisle")
	int32 Z = 10500;

	/** Which way he runs: 0 = toward the camera. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Aisle", meta=(Units="deg"))
	float Facing = 0.0f;

	/** the facing as the game keeps it: 4096 to the turn */
	int32 GetFacing() const { return FMath::RoundToInt(Facing * 4096.0f / 360.0f) & 0xFFF; }
};

/** How somebody comes into the match that is on: he runs down the aisle and slides into the ring. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2Arrival
{
	GENERATED_BODY()

	/** The motion he starts with. It has to lead into a run. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrival")
	int32 Motion = 0x36;

	/** Game frames (30 a second) he runs straight on and cannot stop. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrival", meta=(ClampMin=0, ClampMax=255))
	int32 RunsFor = 50;

	/** Game frames nobody can hit, grab or push him, and his controls do nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrival", meta=(ClampMin=0, ClampMax=255))
	int32 ProtectedFor = 30;

	/** Without this the protection has a gap in the original: in the frame in which he starts to run the end of the aisle pushes him two metres on
	 *  (sd2.OriginalFaults; the port has no gap). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrival")
	bool bProtectedAllAlong = false;

	/** he is there now: at the end of the aisle, on the floor, on his way */
	void Start(FSD2Fighter& Man, const FSD2AisleEnd& From) const;
	/** the same backstage: he comes in through a door, and there he stands. Location: SD2Location, where one is in that area */
	void StartAtADoor(FSD2Fighter& Man, const FIntVector& At, int32 Facing, uint8 Location) const;

	/** the same for a man who has only just been made in the place of another: he takes his turn behind everybody else, and the computer
	 *  plays him */
	void BringIn(FSD2Fighter& Man, const FSD2AisleEnd& From, int32 StartSpecials, int32 MaxSpecials, const FSD2Fighter& Before) const;
};
