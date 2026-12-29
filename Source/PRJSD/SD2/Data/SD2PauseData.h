// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2/Data/SD2HudData.h"
#include "SD2/Data/SD2SoundData.h"
#include "SD2PauseData.generated.h"

class USD2FontData;
class UTexture2D;

/** What a line of the pause menu does. */
UENUM(BlueprintType)
enum class ESD2PauseDoes : uint8
{
	/** The match goes on. */
	GoesOn,
	/** The match is left and nobody has won it. The player is asked whether he is sure. */
	LeavesTheMatch,
	/** The player is asked whether an option of the game is on or off. */
	SetsAnOption
};

/** Words and where they begin. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2PauseText
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	FString Text;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	FIntPoint Corner = FIntPoint::ZeroValue;
};

/** A line of the pause menu */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2PauseLine
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line")
	FString Text;

	/** Its upper left corner on SD2's screen of 320 x 220. The ball is there, everything else of the line is as far from it as the look of
	 *  the lines below says. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line")
	FIntPoint Corner = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line")
	ESD2PauseDoes Does = ESD2PauseDoes::GoesOn;

	/** The option it sets: a switch of the game's options (DA_SD2_Game). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line",
		meta=(EditCondition="Does == ESD2PauseDoes::SetsAnOption", EditConditionHides, GetOptions="/Script/PRJSD.SD2PauseData.GetSwitches"))
	FName Option;
};

/** How something glows: its brightness (of 255) goes up and down in a sine */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2PauseGlow
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow")
	int32 Middle = 64;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow")
	int32 Swing = 56;

	/** How far it gets in a frame: 4096 = once up and down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow")
	int32 Step = 96;

	/** Where it starts: 0 = as bright as it gets, 1024 = in the middle and on its way down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow")
	int32 Start = 1024;

	/** how bright it is after so many frames */
	float At(float Frames) const;
};

/** An area that glows: it is added to what is behind it */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2PauseShine
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shine")
	FIntPoint Corner = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shine")
	FIntPoint Size = FIntPoint::ZeroValue;

	/** How much of the glow each colour gets. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shine")
	FLinearColor Tint = FLinearColor(1.0f, 1.0f, 0.0f);
};

/** What glows round the ball of the chosen line: a wheel of triangles that turns, bright in the middle and dark at its edge */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2PauseStar
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Star", meta=(ClampMin=3, ClampMax=64))
	int32 Triangles = 8;

	/** Where it is bright, from the corner of its line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Star")
	FIntPoint Middle = FIntPoint(0, 1);

	/** The middle of its dark edge. In SD2 this is another place: the light lies a little crooked in it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Star")
	FIntPoint EdgeMiddle = FIntPoint(5, 5);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Star", meta=(ClampMin=1))
	int32 Radius = 8;

	/** How far it turns in a frame: 4096 = once round. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Star")
	int32 Turns = 16;

	/** By so much its middle is brighter than the glow of the line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Star")
	int32 Brighter = 16;

	/** How much of that each colour gets. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Star")
	FLinearColor Tint = FLinearColor(1.0f, 1.0f, 0.0f);
};

/** A question with two answers in a window of its own. All its places are seen from the corner of the line that asks it */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2PauseQuestion
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question")
	FIntPoint Corner = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question")
	FIntPoint Size = FIntPoint(64, 64);

	/** May be empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question")
	FSD2PauseText Question;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question")
	FSD2PauseText Yes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question")
	FSD2PauseText No;
};

/** The window of a question: a line grows out of its middle to two corners, from that diagonal it opens to the other two */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2PauseWindow
{
	GENERATED_BODY()

	/** So many frames the line grows... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window", meta=(ClampMin=1))
	int32 GrowsIn = 6;

	/** ...and so many the window opens. It closes as fast, */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window", meta=(ClampMin=1))
	int32 OpensIn = 8;

	/** and then nothing is there for so many. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window", meta=(ClampMin=0))
	int32 Rests = 3;

	/** Half of it covers what is behind, so many times over. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window")
	FColor Fill = FColor::Black;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window", meta=(ClampMin=0))
	int32 Fills = 2;

	/** One half sees through it until the window is open. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window")
	FColor Edge = FColor::Yellow;

	/** When it is open the edge glows on both sides (Glow): so much of it each colour gets. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window")
	FLinearColor EdgeGlow = FLinearColor(1.0f, 1.0f, 0.0f);
};

/**
 *  The pause menu of a match (DA_SD2_Pause): its lines, its questions, what it looks and sounds like (RE/pause_menu_findings.md). A match
 *  runs at 30 frames a second, so does the menu. Any number of lines.
 */
UCLASS(BlueprintType)
class PRJSD_API USD2PauseData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lines", meta=(TitleProperty="Text"))
	TArray<FSD2PauseLine> Lines;

	/** What is asked before the match is left. It starts on "no". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lines")
	FSD2PauseQuestion Leave;

	/** On or off? It starts on what the option is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lines")
	FSD2PauseQuestion Option;

	// ---- the menu

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	TObjectPtr<USD2FontData> Font;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FSD2PauseText Title;

	/** Is there instead as long as the pad of the player whose menu it is is missing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FSD2PauseText PadIsMissing;

	/** 128 = as bright as the letters are. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FColor TitleColour = FColor(128, 128, 128);

	/** Half of it covers the match, so many times over. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FSD2HudBox Back;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu", meta=(ClampMin=0))
	int32 Backs = 2;

	/** The line round it. One half sees through it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FColor Edge = FColor::Yellow;

	// ---- its lines: all places are seen from the corner of the line

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look of the lines")
	TObjectPtr<UTexture2D> Ball;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look of the lines")
	FIntPoint BallCorner = FIntPoint(0, 1);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look of the lines")
	FColor BallColour = FColor(64, 64, 64);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look of the lines")
	FColor ChosenBallColour = FColor(128, 128, 0);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look of the lines")
	FSD2PauseStar Star;

	/** The bar under the chosen line, and what glows over it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look of the lines")
	FSD2HudBox Bar;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look of the lines")
	TArray<FSD2PauseShine> Shines;

	/** Of the chosen line and of an open window. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look of the lines")
	FSD2PauseGlow Glow;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look of the lines")
	FIntPoint TextCorner = FIntPoint(12, 0);

	/** What an option is, and how much of the brightness each colour of it gets. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look of the lines")
	FSD2PauseText On;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look of the lines")
	FSD2PauseText Off;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look of the lines")
	FLinearColor ValueTint = FLinearColor(0.0f, 1.0f, 1.0f);

	/** The text of a line and of an answer is this grey (128 = as bright as the letters are)... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look of the lines")
	int32 Grey = 64;

	/** ...and gets brighter by this in each frame it is chosen, */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look of the lines")
	int32 GreyStep = 8;

	/** for so many frames. Then it fades again as fast. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look of the lines", meta=(ClampMin=0))
	int32 GreySteps = 8;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look of the questions")
	FSD2PauseWindow Window;

	/** 128 = as bright as the letters are. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look of the questions")
	FColor QuestionColour = FColor(128, 128, 128);

	// ---- when

	/** Not before so many frames of a match, and of its going on somewhere else (HARDCORE). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	int32 NotInTheFirst = 10;

	/** In this frame of the menu it is heard, */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	int32 HeardFrom = 2;

	/** and from this one on it listens to the pad. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	int32 ListensFrom = 6;

	/** So many frames nothing happens before the match is left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	int32 WaitsToLeave = 15;

	// ---- what it sounds like

	/** The menu, and the window of a question. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sounds")
	FSD2SoundCue Opens;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sounds")
	FSD2SoundCue Closes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sounds")
	FSD2SoundCue AnotherLine;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sounds")
	FSD2SoundCue AnotherAnswer;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sounds")
	FSD2SoundCue Chosen;

	/** The question is taken back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sounds")
	FSD2SoundCue TakenBack;

	/** the switches there are among the game's options */
	UFUNCTION()
	static TArray<FName> GetSwitches();

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
