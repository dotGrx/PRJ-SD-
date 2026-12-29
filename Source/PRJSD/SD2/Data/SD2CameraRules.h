// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2/Data/SD2FightRules.h"
#include "SD2CameraRules.generated.h"

/** The camera that keeps all men in the picture. Lengths and angles are those of SD2; the picture is 320 by 240. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CameraFraming
{
	GENERATED_BODY()

	/** Where it is before it has seen anybody: three angles, across, down, away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Framing")
	TArray<int32> Start = { 256, 0, 0, 0, 1400, 12000 };

	/** Each frame it looks for its place in these steps, one after the other. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Framing", meta=(ClampMin=0))
	TArray<int32> Steps = { 320, 160, 80, 40, 20, 10, 7, 5 };

	/** The same in the very first frame, which goes there at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Framing", meta=(ClampMin=0))
	TArray<int32> FirstSteps = { 1200, 1050, 920, 820, 720, 620, 520, 420, 320, 160, 80, 40, 20, 10, 7, 5 };

	/** A step toward the men or away from them is so many times as long ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Framing")
	int32 ZoomSteps = 2;

	/** ... and so many times in the first frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Framing")
	int32 FirstZoomSteps = 4;

	/** The point of the picture the men are kept round. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Framing")
	TArray<int32> Centre = { 160, 130 };

	/** A man is taken as a ball of this radius (in 320 / ManSize steps of the picture). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Framing", meta=(ClampMin=0))
	int32 ManSize = 1000;

	/** It goes away from men who take up more of the picture than this ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Framing")
	TArray<int32> Most = { 312, 212 };

	/** ... and nearer to those who take up less. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Framing")
	TArray<int32> Least = { 309, 209 };

	/** How far it looks down when somebody is outside ... 4096 to a turn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Framing")
	int32 Outside = 512;

	/** ... farther than this from the middle, toward the camera or away from it ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Framing", meta=(ClampMin=0))
	int32 OutsideFrom = 3000;

	/** ... and until he is nearer than this: on the far side, on the near side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Framing", meta=(ClampMin=0))
	TArray<int32> OutsideUntil = { 2500, 2000 };

	/** It turns by one toward the middle of the men for so much sideways ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Framing", meta=(ClampMin=0))
	int32 TurnPer = 48;

	/** ... and no farther than this. 4096 to a turn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Framing")
	int32 MostTurn = 96;

	/** It follows only men who have moved so far: across, down, nearer, away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Framing", meta=(ClampMin=0))
	TArray<int32> Stays = { 81, 121, 101, 81 };

	/** A frame takes it one part in so many of the way ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Framing")
	int32 Eases = 4;

	/** ... and of the turn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Framing")
	int32 TurnEases = 16;

	/** The rest of the way at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Framing", meta=(ClampMin=0))
	int32 NearEnough = 4;

	/** The first frame looks at the men from the floor up by this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Framing", meta=(ClampMin=0))
	int32 StartsAbove = 900;

	/** The height of the prize, which a man up the ladder brings into the picture. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Framing", meta=(ClampMin=0))
	int32 Prize = 5500;
};

/** The camera round the winner's pose. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2WinnerCamera
{
	GENERATED_BODY()

	/** 4096 to a turn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Winners")
	int32 LooksDown = 128;

	/** Where it starts ... 4096 to a turn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Winners")
	int32 From = -768;

	/** ... and how far it goes round him in a frame. 4096 to a turn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Winners")
	int32 Speed = 8;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Winners", meta=(ClampMin=0))
	int32 Away = 4000;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Winners", meta=(ClampMin=0))
	int32 Down = 1900;
};

/** The cameras of the moves. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MoveCameras
{
	GENERATED_BODY()

	/** The camera of a motion with a number up to this takes over at once ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Moves")
	int32 QuickUpTo = 5000;

	/** ... that of the others after so many frames. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Moves", meta=(ClampMin=0))
	int32 OthersAfter = 4;

	/** A step of one frame that goes farther than this is a cut (shown without anything in between) ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Moves", meta=(ClampMin=0))
	int32 CutDistance = 150;

	/** ... or turns farther than so many degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Moves")
	int32 CutAngle = 10;
};

/**
 *  How the cameras of a match move (DA_SD2_Camera). What stands here is SD2's own, from the same table the asset is made of
 *  (RE/tools/fight_rules.py); how far the match camera looks down belongs to each arena.
 */
UCLASS(BlueprintType)
class PRJSD_API USD2CameraRules : public USD2DataAsset
{
	GENERATED_BODY()

public:

	/** DA_SD2_Camera, or SD2's own numbers without it */
	static const USD2CameraRules& Get();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Framing", meta=(ShowOnlyInnerProperties))
	FSD2CameraFraming Framing;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Winners", meta=(ShowOnlyInnerProperties))
	FSD2WinnerCamera Winners;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Moves", meta=(ShowOnlyInnerProperties))
	FSD2MoveCameras Moves;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
