// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2/Data/SD2SoundData.h"
#include "SD2MatchEndData.generated.h"

class UTexture2D;

/** How a match ended (0x80096384) */
UENUM(BlueprintType)
enum class ESD2MatchResult : uint8
{
	None = 0,
	Pinfall = 1,
	/** Knocked out, or the lid of the casket closed on him. */
	KnockOut = 2,
	/** Counted out; the winner was in the ring. */
	RingOut = 3,
	/** Out of the steel cage. */
	Special = 4 UMETA(DisplayName="Escape"),
	Submission = 5,
	/** The title over the ring taken down, or the last man in a match with elimination over the top rope. */
	Prize = 6,
	/** Everybody counted out: nobody wins. */
	DoubleCountOut = 7,
	TimeUp = 8,
	/** For a foul; the man it was done to wins. Not SmackDown! 2's (whose numbers go to 10: somebody has left the match). */
	Disqualification = 11,
};

namespace SD2
{
	/** somebody has won it */
	inline bool IsWon(ESD2MatchResult R) { return (R >= ESD2MatchResult::Pinfall && R <= ESD2MatchResult::Prize) || R == ESD2MatchResult::Disqualification; }
	/** it is over and nobody has (also SD2's 10: somebody has left the match) */
	inline bool IsDraw(ESD2MatchResult R) { return R != ESD2MatchResult::None && !IsWon(R); }
	/** a title changes hands like this: not by a count-out or a disqualification */
	inline bool TakesATitle(ESD2MatchResult R) { return IsWon(R) && R != ESD2MatchResult::RingOut && R != ESD2MatchResult::Disqualification; }
}

/** A picture of the HUD and where its corner is on SD2's screen (320 x 220 pixels). */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2HudPicture
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Picture")
	TObjectPtr<UTexture2D> Picture;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Picture")
	FIntPoint Corner = FIntPoint::ZeroValue;
};

/** A sound of the sound bank at a certain moment. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2TimedSound : public FSD2SoundCue
{
	GENERATED_BODY()

	/** The game frame (30 a second), the first one is 1; 0 is right before it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound", meta=(ClampMin=0))
	int32 Frame = 1;
};

/** What is shown and heard when a match has ended in a certain way. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ResultMessage
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Result")
	ESD2MatchResult Result = ESD2MatchResult::Pinfall;

	/** The timekeeper rings the bell (the asset's Bell). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Result")
	bool bBell = true;

	/** Somebody has won and poses in the ring; otherwise the message is the last there is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Result")
	bool bWinnersPose = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Message")
	TArray<FSD2HudPicture> Pictures;

	/** The fight is still seen this long before the pictures come. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Message", meta=(ClampMin=0))
	int32 Delay = 0;

	/** How long the message stays, 0: there is none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Message", meta=(ClampMin=0))
	int32 Frames = 120;

	/** Start ends it when fewer than this many frames are left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Message", meta=(ClampMin=0))
	int32 LastFramesToSkip = 30;

	/** Counted from the frame of the decision. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Message")
	TArray<FSD2TimedSound> Sounds;

	/** The same message over a match that goes on (a fall in an IRON MAN match, a man out of a BATTLE ROYAL), counted from the frame
	 *  after the decision. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Message")
	TArray<FSD2TimedSound> SoundsDuringMatch;
};

/** The end of a match (DA_SD2_MatchEnd): the bell, the message for each kind of result, the winners' screen. Frames are game frames, 30 a second. */
UCLASS(BlueprintType)
class PRJSD_API USD2MatchEndData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Message", meta=(TitleProperty="Result"))
	TArray<FSD2ResultMessage> Messages;

	/** Counted from the frame of a decision. It goes on ringing whatever is shown by then. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Message")
	TArray<FSD2TimedSound> Bell;

	/** How long a message stays over a match that goes on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Message", meta=(ClampMin=1))
	int32 FramesDuringMatch = 60;

	/** Shown over the winners. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Winners")
	FSD2HudPicture WinnerPicture;

	/** The motion of a team that has won: the first man has its track 0, the second track 1... A single man, or a team it has not
	 *  enough tracks for, has everybody's own victory pose. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Winners", meta=(ClampMin=0))
	int32 TeamPose = 0;

	/** The motion of the man who got out of the steel cage: he poses outside. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Winners", meta=(ClampMin=0))
	int32 EscapePose = 0;

	/** The motion of the winner of a match in the cell, outside too. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Winners", meta=(ClampMin=0))
	int32 CellPose = 0;

	/** With one of these motions (from, to) the screen is over when the first man's pose is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Winners")
	FIntPoint VictoryPoses = FIntPoint::ZeroValue;

	/** Any other motion is stopped after this long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Winners", meta=(ClampMin=1))
	int32 LongestFrames = 501;

	/** Start, Circle and Cross end the screen from this frame on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Winners", meta=(ClampMin=1))
	int32 FirstFrameToSkip = 12;

	/** Then the picture stands still and goes black. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Leaving", meta=(ClampMin=0, Units="s"))
	float FadeOut = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Leaving", meta=(ClampMin=0, Units="s"))
	float MusicFadeOut = 0.67f;

	const FSD2ResultMessage* Find(ESD2MatchResult Result) const;
	bool EndsWithThePose(int32 Motion) const
	{
		return (Motion >= VictoryPoses.X && Motion <= VictoryPoses.Y) || Motion == EscapePose || Motion == CellPose;
	}

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
