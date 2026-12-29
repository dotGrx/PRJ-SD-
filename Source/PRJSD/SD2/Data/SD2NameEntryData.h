// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2MenuLook.h"
#include "SD2NameEntryData.generated.h"

class UTexture2D;

/** What a button below the letters does. */
UENUM(BlueprintType)
enum class ESD2NameButton : uint8
{
	Space,
	BackSpace,
	/** The first letters are there, or the second ones. */
	Letters,
	Signs,
	/** The name is taken, or the old one stays. */
	Decision,
	Exit,
};

/** A letter that isn't written in the middle of its place. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2NameWideLetter
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Letter")
	FString Letter;

	/** So many pixels further left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Letter")
	int32 Left = 0;
};

USTRUCT(BlueprintType)
struct PRJSD_API FSD2NameButtonLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Button")
	ESD2NameButton Does = ESD2NameButton::Space;

	/** Its word, from the ball. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Button")
	FSD2MenuPictureLook Word;

	/** One comes to it from the letters' columns from this one on, until the next button's first. None: there is no way to it from the letters. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Button")
	int32 FirstColumn = INDEX_NONE;

	/** Up and down lead to this column when one hasn't come from the letters. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Button", meta=(ClampMin=0))
	int32 HomeColumn = 0;
};

/** A picture that is part of a cursor. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2NameCursorPart
{
	GENERATED_BODY()

	/** From what it is on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cursor")
	FSD2MenuPictureLook Picture;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cursor")
	FColor Colour = FColor(128, 128, 128);

	/** It is added to what is behind it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cursor")
	bool bGlows = false;

	/** Its colour is only that of its first frame, then it pulses. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cursor")
	bool bPulses = false;
};

/** How a letter flies to its place in the name, and away from it. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2NameFlightLook
{
	GENERATED_BODY()

	/** Its font and depth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight")
	FSD2MenuTextLook Letter;

	/** From here, counted from the letter that was pressed, to there, counted from the place in the name. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight")
	FIntPoint From = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight")
	FIntPoint To = FIntPoint::ZeroValue;

	/** Frames to its place; and when it leaves, or comes to a place another one is just leaving. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin=1))
	int32 Frames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin=1))
	int32 ShortFrames = 1;

	/** When a letter is written where another one has not been leaving for this long, it begins where that one is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin=0))
	int32 TakeOverFrames = 0;

	/** At its place it rests for so long, while its images catch up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin=0))
	int32 RestFrames = 0;

	/** It is there so many times, each so many frames behind the one before and darker by Light; the first one is as bright as if there were LightSteps. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Images", meta=(ClampMin=1))
	int32 Images = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Images", meta=(ClampMin=0))
	int32 FramesApart = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Images")
	int32 Light = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Images")
	int32 LightSteps = 0;

	/** A letter that is taken away falls so far down. If it hasn't got to its place it goes on sideways: so many pixels for every so many frames it still had to go. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Away")
	int32 FallsTo = 480;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Away")
	int32 Sideways = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Away", meta=(ClampMin=1))
	int32 SidewaysFrames = 1;

	/** DECISION: the letters of the name spread at this height. EXIT: they leave for this side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Away")
	int32 SpreadAt = 0;

	/** A name of so many letters or more spreads line by line instead: so far apart are its letters, and its lines. 0: no name is so long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Away", meta=(ClampMin=0))
	int32 LongFrom = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Away")
	FIntPoint LongStep = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Away")
	int32 LeavesTo = 640;
};

/**
 *  ENTER A NAME (SmackDown! 2's nemain.cpp): the name, below it the letters to choose from and a row of buttons. Whatever asks for a name has one of these in
 *  its look; how long a name may be is its own business. Places are in pixels of 640 x 480, times in frames.
 */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2NameEntryLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Heading")
	FString Text;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Heading")
	FSD2MenuTextLook Heading;

	/** It comes from here and goes back there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Heading")
	int32 HeadingFrom = 640;

	/** NAME, and the lines above and below; they grow to the right and shrink to the right. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name")
	FSD2MenuPictureLook NameWord;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name")
	TArray<FSD2MenuBarLook> Lines;

	/** The letters of the name: the first one, and how far apart they are. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name")
	FSD2MenuTextLook Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name")
	int32 NameStep = 0;

	/** A line of it has room for so many letters, the next line is so far below. 0: it has only one line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name", meta=(ClampMin=0))
	int32 LettersInLine = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name")
	int32 LineStep = 0;

	/** Where nothing is written yet, from the place of the letter; the place that is next pulses in a colour of its own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name")
	FSD2MenuBarLook Empty;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name")
	FColor NextColour = FColor::Red;

	/** The letters to choose from, row after row: the first ones, and as many others. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Letters")
	FString FirstLetters;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Letters")
	FString SecondLetters;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Letters", meta=(ClampMin=1))
	int32 Columns = 1;

	/** Its place is that of the middle of the first letter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Letters")
	FSD2MenuTextLook Letter;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Letters")
	FIntPoint LetterStep = FIntPoint::ZeroValue;

	/** After every so many columns there is a gap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Letters", meta=(ClampMin=1))
	int32 ColumnsTogether = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Letters")
	int32 Gap = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Letters", meta=(TitleProperty="Letter"))
	TArray<FSD2NameWideLetter> WideLetters;

	/** The buttons: the first one, and how far apart they are; DECISION is chosen at first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Buttons")
	FIntPoint ButtonPlace = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Buttons")
	int32 ButtonStep = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Buttons", meta=(TitleProperty="Does"))
	TArray<FSD2NameButtonLook> Buttons;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Buttons")
	FColor WordColour = FColor(128, 128, 128);

	/** The ball of a button, of the chosen one, and what is around the chosen letter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cursor")
	TArray<FSD2NameCursorPart> Ball;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cursor")
	TArray<FSD2NameCursorPart> ChosenBall;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cursor")
	TArray<FSD2NameCursorPart> ChosenLetter;

	/** What pulses is as bright as this at most. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cursor")
	FColor PulseColour = FColor(240, 240, 240);

	/** What the buttons of the pad do. They get lighter by LightIn a frame until they are as bright as Light, and darker by LightOut. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prompts")
	TArray<FSD2MenuPictureLook> Prompts;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prompts")
	int32 Light = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prompts", meta=(ClampMin=1))
	int32 LightIn = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prompts", meta=(ClampMin=1))
	int32 LightOut = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight")
	FSD2NameFlightLook Flight;

	/** The letters and the buttons come from here ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	FIntPoint LettersFrom = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	FIntPoint ButtonsFrom = FIntPoint::ZeroValue;

	/** ... and leave for the same place, but this far down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	int32 LeavesTo = 480;

	/** So long all of that moves. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement", meta=(ClampMin=1))
	int32 MoveFrames = 1;

	/** So long it takes until there are buttons, and until it is over. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement", meta=(ClampMin=1))
	int32 OpenFrames = 1;

	int32 IndexOf(ESD2NameButton Button) const { return Buttons.IndexOfByPredicate([Button](const FSD2NameButtonLook& B) { return B.Does == Button; }); }
};
