// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2MenuLook.generated.h"

class USD2FontData;
class UTexture2D;

/**
 *  What the screens of the front end are made of (DA_SD2_FrontEnd, a tournament's tree). The menus are 640 x 480 and run at 60
 *  frames a second, whatever the monitor. Depths: higher is further back. Colours tint a picture: 128 leaves it as it is, 255
 *  is twice as bright.
 */

/** The sounds of the menus. */
UENUM(BlueprintType)
enum class ESD2MenuSound : uint8
{
	/** The cursor goes on. */
	Move,
	/** A title is put on the line or taken off it; a message is about to come up. */
	Toggle,
	Select,
	Back,
	/** This can't be chosen. */
	No,
	/** Something flies in or out. */
	Whoosh,
	BoxOpen,
	BoxClose,
	/** The wheel of the special matches turns. */
	Wheel,
	/** The drum of the first menus rolls. */
	Drum,
};

/** A line of text. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MenuTextLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	TObjectPtr<USD2FontData> Font;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	FIntPoint Place = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	FColor Colour = FColor(128, 128, 128);

	/** It is added to what is behind it (if the picture of its font is one of the glowing ones). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	bool bGlows = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	int32 Depth = 0;
};

/** A picture and where it is. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MenuPictureLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Picture")
	TObjectPtr<UTexture2D> Picture;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Picture")
	FIntPoint Place = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Picture")
	int32 Depth = 0;
};

/** A line across the screen. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MenuLineLook
{
	GENERATED_BODY()

	/** How far down it is, and how thick. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line")
	int32 Height = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line", meta=(ClampMin=1))
	int32 Thickness = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line")
	FColor Colour = FColor(128, 128, 128);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line")
	int32 Depth = 0;
};

/** A flat area: a line, a bar. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MenuBarLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Bar")
	FIntPoint Place = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Bar")
	FIntPoint Size = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Bar")
	FColor Colour = FColor(128, 128, 128);

	/** Half of what is behind it can be seen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Bar")
	bool bHalfTransparent = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Bar")
	int32 Depth = 0;
};

/** A part of the screen: what belongs to it is not seen outside. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MenuWindowLook
{
	GENERATED_BODY()

	/** Its first pixel and its last one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window")
	FIntPoint Corner = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window")
	FIntPoint End = FIntPoint::ZeroValue;
};

/** A message with a picture, in a window of its own. With answers it is a question. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MenuMessage
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Message")
	FString Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Message")
	TArray<FString> Lines;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Message", meta=(MayBeEmpty))
	TObjectPtr<UTexture2D> Picture;

	/** Of the window's frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Message")
	FColor Colour = FColor(128, 128, 128);

	/** None, or two to choose from. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question")
	TArray<FString> Answers;

	/** Stands between the two answers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question")
	FString Between;

	/** The answers need as much room as this text. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question")
	FString Widest;

	/** The answer the cursor starts on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question", meta=(ClampMin=0, ClampMax=1))
	int32 FirstAnswer = 0;

	bool IsEmpty() const { return Title.IsEmpty() && Lines.IsEmpty(); }
};

/** The window of a message: it opens out of its middle and closes into it. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MenuBoxLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	TObjectPtr<USD2FontData> TitleFont;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	TObjectPtr<USD2FontData> LineFont;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	FColor TextColour = FColor(128, 128, 128);

	/** Of the answer that is chosen, and of the other one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	FColor ChosenColour = FColor(128, 128, 128);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	FColor OtherColour = FColor(64, 64, 64);

	/** The middle of the window. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window")
	FIntPoint Middle = FIntPoint(320, 240);

	/** Left and right of the picture and of the text. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window")
	int32 Margin = 0;

	/** Over the title and under the last line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window")
	int32 MarginAbove = 0;

	/** Between the title and the lines, and how far under the title the line between them is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window")
	int32 TitleGap = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window")
	int32 TitleLine = 0;

	/** Between two lines of text. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window")
	int32 LineGap = 0;

	/** How thick the lines of the frame are. They shine as far to both sides. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window", meta=(ClampMin=1))
	int32 FrameLine = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window")
	FColor BackColour = FColor::Black;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window")
	int32 Depth = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 OpenFrames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 CloseFrames = 1;

	/** It takes so many frames at least until it can be answered or is gone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	int32 WindowFrames = 0;
};

/** Where the prompts are that say what the buttons do. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MenuPromptPlaces
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prompts")
	FIntPoint Select = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prompts")
	FIntPoint Back = FIntPoint::ZeroValue;

	/** Where there is no way back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prompts")
	FIntPoint SelectAlone = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prompts")
	int32 Depth = 0;
};

/** What is behind every screen: the globe, a column at each side, the prompts, and the name of the screen up the left side. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MenuBackgroundLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Globe")
	TObjectPtr<UTexture2D> Globe;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Globe")
	FIntPoint GlobePlace = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Globe")
	FIntPoint GlobeSize = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Globe")
	int32 GlobeDepth = 0;

	/** They scroll upwards, a pixel a frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Columns")
	TObjectPtr<UTexture2D> LeftColumn;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Columns")
	TObjectPtr<UTexture2D> RightColumn;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Columns")
	int32 ColumnDepth = 0;

	/** They slide so many pixels a frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Columns", meta=(ClampMin=1))
	int32 ColumnSpeed = 1;

	/** So long they rest when they have come in, before they begin to go up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Columns", meta=(ClampMin=0))
	int32 ColumnRest = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prompts")
	TObjectPtr<UTexture2D> SelectPrompt;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prompts")
	TObjectPtr<UTexture2D> BackPrompt;

	/** How bright they are (128 = as their pictures), and how much of that comes and goes a frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prompts")
	int32 PromptBrightness = 128;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prompts", meta=(ClampMin=1))
	int32 PromptFadeIn = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prompts", meta=(ClampMin=1))
	int32 PromptFadeOut = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prompts")
	FSD2MenuPromptPlaces PromptsBelow;

	/** On the main menu and the wheel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prompts")
	FSD2MenuPromptPlaces PromptsOnTheRight;

	/** The name of the screen, written upwards from its place. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name")
	FSD2MenuTextLook Name;

	/** The letters are so many pixels taller than in their font. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name")
	int32 NameStretch = 0;

	/** Its letters fall into their places: from this height, at this speed (pixels a frame), faster by this much every frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name")
	int32 LettersFrom = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name", meta=(ClampMin=1))
	int32 LetterSpeed = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name")
	int32 LetterGain = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name")
	int32 LetterDepth = 0;
};

/** What things leave behind that move fast. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MenuTrailLook
{
	GENERATED_BODY()

	/** How bright an after-image is at first, and what it loses a frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trail", meta=(ClampMin=0, ClampMax=255))
	int32 Brightness = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trail", meta=(ClampMin=1, ClampMax=255))
	int32 Fade = 1;

	/** The same for the balls of a list that opens or closes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trail", meta=(ClampMin=1, ClampMax=255))
	int32 RowFade = 1;

	/** It is gone after so many frames at the latest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trail", meta=(ClampMin=1))
	int32 Frames = 1;
};

/** Balls with a word each, in a row (MATCH, RULES 1, RULES 2; MATCH, SKIP, EXIT) or under each other (OPTIONS). The chosen one is big and shines. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2BallMenuLook
{
	GENERATED_BODY()

	/** The ball that is chosen and what shines behind it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	TObjectPtr<UTexture2D> Chosen;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	TObjectPtr<UTexture2D> Glow;

	/** The others, and the ring round them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	TObjectPtr<UTexture2D> Ball;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	TObjectPtr<UTexture2D> Ring;

	/** From the place of an item to the middle of its ball. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	FIntPoint Middle = FIntPoint::ZeroValue;

	/** Where the glow, the other balls and the chosen word are, seen from the middle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	int32 GlowRight = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	int32 BallRight = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	int32 ChosenWordUp = 0;

	/** Beside their balls: how far from the left the words end, the chosen one and the others, and how far they are below the middle of their
	 *  balls. 0: every word is under its ball. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Words")
	int32 ChosenWordEnd = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Words")
	int32 WordEnd = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Words")
	int32 WordDown = 0;

	/** How fast it shines and fades (256 = once a frame). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls", meta=(ClampMin=0, ClampMax=255))
	int32 GlowSpeed = 0;

	/** They come from below and leave there. Off: from the right. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight")
	bool bFromBelow = false;

	/** They fly in from here, each so far behind the one before it... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight")
	int32 From = 640;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight")
	int32 Apart = 0;

	/** ...and out to there, each faster than the one before it (pixels a frame). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight")
	int32 To = 800;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight")
	int32 Faster = 0;
};

/** A column of balls with words at the right edge of the screen. It flies in from below and leaves there. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2BallColumnLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Column")
	FSD2BallMenuLook Balls;

	/** Of the first ball, and from one to the next. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Column")
	FIntPoint Place = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Column")
	FIntPoint Step = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Column")
	int32 Depth = 0;

	/** While a list beside it has the buttons it is dark and nothing shines. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Column")
	FColor DarkBallColour = FColor(32, 32, 32);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Column")
	FColor DarkWordColour = FColor(64, 64, 64);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 FlyFrames = 1;

	/** So long after it has begun to come or to leave the screen goes on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 WaitFrames = 1;
};

/** A ball that shoots through the heading of a screen when it comes up, getting faster, with its glow round it. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MenuShotLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shot")
	FSD2MenuPictureLook Ball;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shot")
	FSD2MenuPictureLook Glow;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shot")
	FColor GlowColour = FColor(128, 128, 128);

	/** Pixels a frame, and how much more every frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shot")
	float Speed = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shot")
	float Gain = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shot", meta=(ClampMin=1))
	int32 Frames = 1;
};

/** The rows of a list, with a ball in front of each. They come together when the screen opens and drift apart when it closes. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MenuRowsLook
{
	GENERATED_BODY()

	/** How far down the first row is, and how far apart they are. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	int32 First = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	int32 Step = 0;

	/** With fewer rows than this they are further apart. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	int32 Few = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	int32 StepOfFew = 0;

	/** With more rows than this they are closer together. 0 = never. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows", meta=(ClampMin=0))
	int32 Many = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	int32 StepOfMany = 0;

	/** Pixels a frame while they open and close, and how many frames that takes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows", meta=(ClampMin=1))
	int32 Speed = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows", meta=(ClampMin=1))
	int32 Frames = 1;

	int32 GetStep(int32 NumRows) const { return NumRows < Few ? StepOfFew : Many > 0 && NumRows > Many ? StepOfMany : Step; }

	/** GetHeight's Open so many frames after they have begun to open or to close */
	int32 Opening(int32 Frame) const { return Frame < Frames ? Frame + 1 : 0; }
	int32 Closing(int32 Frame) const { return -FMath::Clamp(Frame + 1, 0, Frames); }
	/** how far down a row is. Open = 0: all are on their places; 1 to Frames: they open for so long; below 0: they close for so long */
	int32 GetHeight(int32 Row, int32 NumRows, int32 Open) const
	{
		const int32 Rest = GetStep(NumRows);
		const int32 Apart = Rest + (Open > 0 ? Frames - Open : -Open) * Speed;
		return First + (Row + 1) * Apart - Rest;
	}
};
