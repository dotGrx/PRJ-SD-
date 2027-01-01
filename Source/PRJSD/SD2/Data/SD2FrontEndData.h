// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2/Data/SD2EntranceData.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/Data/SD2MenuLook.h"
#include "SD2FrontEndData.generated.h"

class UBinkMediaPlayer;
class UBinkMediaTexture;
class USD2PpvScreensData;
class USD2TeamScreensData;
class USD2SeasonScreensData;
class USoundBase;

// ---------------------------------------------------------------------------------------------- the title

/** A part of the title's logo and what shines behind it. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2TitlePart
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Part")
	TObjectPtr<UTexture2D> Picture;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Part")
	TObjectPtr<UTexture2D> Glow;

	/** The middle of both. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Part")
	FIntPoint Middle = FIntPoint::ZeroValue;
};

/** The shape of a plane in the title's tunnel. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2TitlePlaneShape
{
	GENERATED_BODY()

	/** Its four corners seen from its place: the picture's upper left, upper right, lower left and lower right one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape")
	TArray<FIntVector> Corners;

	/** When it starts again it goes to another place across the tunnel: a random number from -128 to 127 times this (0: it stays). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape")
	FIntPoint Scatter = FIntPoint::ZeroValue;
};

/** A plane in the title's tunnel, where it is at first. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2TitlePlane
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plane", meta=(ClampMin=0))
	int32 Shape = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plane")
	FIntVector Place = FIntVector::ZeroValue;
};

/** The title, PRESS START. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2TitleLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Background")
	TArray<FSD2MenuPictureLook> Background;

	/** The colour of the background and the planes while the screen comes up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Background")
	FColor FirstColour = FColor(128, 128, 128);

	/** Then they take these one after the other, each running into the next in so many frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Background")
	TArray<FColor> Colours;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Background", meta=(ClampMin=1))
	int32 ColourFrames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Logo")
	TArray<FSD2TitlePart> Logo;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Logo")
	FSD2TitlePart PressStart;

	/** What shines is one further back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Logo")
	int32 LogoDepth = 0;

	/** How fast they shine and fade (256 = once a frame). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Logo", meta=(ClampMin=0, ClampMax=255))
	int32 LogoGlowSpeed = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Logo", meta=(ClampMin=0, ClampMax=255))
	int32 PressStartGlowSpeed = 0;

	/** The picture on the planes that fly through the tunnel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tunnel")
	TObjectPtr<UTexture2D> PlanePicture;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tunnel")
	int32 PlaneDepth = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tunnel")
	TArray<FSD2TitlePlaneShape> Shapes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tunnel")
	TArray<FSD2TitlePlane> Planes;

	/** They come so much nearer a frame, up to TunnelEnd; then they are TunnelLength further back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tunnel")
	int32 PlaneSpeed = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tunnel")
	int32 TunnelEnd = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tunnel")
	int32 TunnelLength = 0;

	/** Behind this they fade, to be gone at the other one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tunnel")
	int32 FadeFrom = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tunnel")
	int32 FadeTo = 1;

	/** From the eye to the middle of the tunnel, and to the screen: together the field of view. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tunnel")
	int32 EyeDistance = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tunnel")
	int32 ScreenDistance = 0;

	/** The height of everything in it (the console's pixels are not square). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tunnel")
	float HeightScale = 1.0f;

	/** Its middle goes round in a circle of this radius, so fast (4096 = a turn a frame). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tunnel")
	int32 Sway = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tunnel")
	int32 SwaySpeed = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 FadeFrames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 InFrames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 OutFrames = 1;

	/** So long it waits for Start. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 WaitFrames = 1;
};

// ---------------------------------------------------------------------------------------------- the menus before the character select

/** A picture or a frame that shines and fades: its brightness goes up and down in steps. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MenuGlowLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow", meta=(ClampMin=0, ClampMax=255))
	int32 Darkest = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow")
	int32 Step = 0;

	/** Up and down again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow", meta=(ClampMin=2))
	int32 Frames = 2;

	int32 GetBrightness(int32 Frame) const
	{
		const int32 F = Frame % FMath::Max(Frames, 2);
		return Darkest + Step * (F < Frames / 2 ? F : Frames - 1 - F);
	}
};

/** The star the first menu and the OPTIONS open through: black spikes that turn and move apart. They close the same way. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MenuStarLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Star", meta=(ClampMin=1, ClampMax=16))
	int32 Spikes = 1;

	/** How far their tips are from the middle at the end. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Star")
	int32 Radius = 0;

	/** How long a spike is, and half of its angle at the tip (4096 = a turn). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Star")
	int32 Length = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Star")
	int32 HalfAngle = 0;

	/** How far they turn a frame (4096 = a turn). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Star")
	int32 Turn = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Star")
	int32 Depth = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Star", meta=(ClampMin=1))
	int32 Frames = 1;

	/** The menu behind it waits so long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Star", meta=(ClampMin=1))
	int32 WaitFrames = 1;
};

/** The first menus (MAIN MENU, EXHIBITION): one entry in the middle, the next ones roll in from above and below. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2DrumLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entries")
	TObjectPtr<USD2FontData> Font;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entries")
	FColor Colour = FColor(128, 128, 128);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entries")
	FColor UnavailableColour = FColor(32, 32, 32);

	/** How far down the chosen one is, and how far the ones before and behind it are. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entries")
	int32 Height = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entries")
	int32 Step = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entries")
	int32 Depth = 0;

	/** An entry that moves leaves after-images: how bright they are, frame by frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entries")
	TArray<int32> GhostBrightness;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entries")
	int32 GhostDepth = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrows")
	FSD2MenuPictureLook Up;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrows")
	FSD2MenuPictureLook Down;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrows")
	FColor ArrowColour = FColor(128, 128, 128);

	/** Their colour comes and goes, so fast (256 = once a frame). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrows", meta=(ClampMin=0, ClampMax=255))
	int32 ArrowPulse = 0;

	/** While the drum rolls its arrow jumps by so many pixels, one nearer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrows")
	int32 ArrowJump = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 RollFrames = 1;

	/** The chosen entry flies in and out so many pixels a frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times")
	int32 FlySpeed = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 FlyFrames = 1;

	/** The frame its sound starts on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times")
	int32 SoundFrame = 0;

	/** An entry that leads to a screen of its own (OPTIONS) stays in the middle while the star closes. Only the height of its place counts;
	 *  it fades away in so many frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Leaving")
	FSD2MenuTextLook Leaving;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Leaving", meta=(ClampMin=1))
	int32 LeavingFrames = 1;
};

/** The wheel (SPECIAL): balls on a ring, the chosen one goes to the middle and gets its name. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2WheelLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	FSD2MenuTextLook Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	TObjectPtr<UTexture2D> Ball;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	TObjectPtr<UTexture2D> ChosenBall;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	TObjectPtr<UTexture2D> Glow;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	FColor UnavailableColour = FColor(48, 48, 48);

	/** Where the chosen one goes. The places on the ring come from the menu's entries. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	FIntPoint Middle = FIntPoint::ZeroValue;

	/** Where the ball and the picture of its entry are, seen from the glow. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	FIntPoint BallPlace = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	FIntPoint LabelPlace = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	int32 GlowDepth = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	int32 BallDepth = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	int32 LabelDepth = 0;

	/** How bright the picture of an entry gets, and how fast. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Labels")
	int32 LabelBrightness = 128;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Labels")
	int32 LabelFade = 1;

	/** The same for one that can't be chosen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Labels")
	int32 UnavailableBrightness = 128;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Labels")
	int32 UnavailableFade = 1;

	/** It is not drawn below this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Labels")
	int32 LeastBrightness = 0;

	/** The name of the chosen entry, in the middle of the screen: written letter by letter, so far above its ball. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name")
	TObjectPtr<USD2FontData> NameFont;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name")
	FColor NameColour = FColor(128, 128, 128);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name")
	FColor UnavailableNameColour = FColor(64, 64, 64);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name")
	int32 NameUp = 0;

	/** The dark bar behind it: how much longer than the name at both ends, and how high. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name")
	int32 NameMargin = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name")
	int32 NameBarHeight = 0;

	/** Every frame a ball goes one part of so many of its way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement", meta=(ClampMin=1))
	float Approach = 1.0f;

	/** The same when it is nearly there: the square of that distance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement", meta=(ClampMin=1))
	float ApproachNear = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	float NearSquared = 0.0f;

	/** On the ring they bob up and down so many pixels, so fast (4096 = once a frame), and each begins up to so many frames later. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	int32 Bob = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	int32 BobSpeed = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement", meta=(ClampMin=0))
	int32 BobDelay = 0;

	/** When the screen closes they fly apart, this many times their distance from the middle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	float FlyApart = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 InFrames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 OutFrames = 1;
};

/** A list of matches, or of who plays. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ListLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	FSD2MenuTextLook Title;

	/** The title comes up after so many frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	int32 TitleFrame = 0;

	/** The picture of the match type, over the list of who plays. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	FIntPoint PicturePlace = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	int32 PictureDepth = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	FSD2MenuRowsLook Rows;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	TObjectPtr<USD2FontData> Font;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	int32 Left = 0;

	/** Between the first column and the second one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	int32 ColumnGap = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	FColor ChosenColour = FColor(128, 128, 128);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	FColor Colour = FColor(48, 48, 48);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	FColor UnavailableColour = FColor(32, 32, 32);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	int32 Depth = 0;

	/** In front of a row, seen from the left and the row's height. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	FSD2MenuPictureLook Ball;

	/** In place of it in front of the chosen row. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	TObjectPtr<UTexture2D> ChosenBall;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	FSD2MenuPictureLook Glow;

	/** The line under the chosen row; its colour comes and goes, so fast (256 = once a frame). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Underline")
	FColor UnderlineColour = FColor(255, 255, 0);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Underline", meta=(ClampMin=0, ClampMax=255))
	int32 UnderlinePulse = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Underline")
	FIntPoint UnderlinePlace = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Underline")
	FIntPoint UnderlineSize = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Underline")
	int32 UnderlineDepth = 0;

	/** The light on the chosen row only comes when one can choose; else as soon as the rows stand. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times")
	bool bGlowWaits = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 InFrames = 1;

	/** Its rows wait so long before they close. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times")
	int32 OutDelay = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 OutFrames = 1;
};

/** The best results of a match type (SLOBBER KNOCKER). Title and rows are as on the lists. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2RecordsLook
{
	GENERATED_BODY()

	/** What the places are called. There are as many rows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	TArray<FString> Places;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	TObjectPtr<USD2FontData> Font;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	FColor Colour = FColor(128, 128, 128);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	int32 Depth = 0;

	/** Where the columns begin: the place, the result, the name. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	int32 PlaceLeft = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	int32 ResultLeft = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	int32 NameLeft = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 InFrames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 OutFrames = 1;
};

/** The menus from the MAIN MENU to the character select. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MenusLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus")
	FSD2MenuStarLook Star;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus")
	FSD2DrumLook Drum;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus")
	FSD2WheelLook Wheel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus")
	FSD2ListLook List;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus")
	FSD2RecordsLook Records;

	/** The list of who plays. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus")
	FSD2LineUpWords Words;

	/** An entry that is not unlocked yet; the wheel writes its last character for every letter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus")
	FString Locked;
};

// ---------------------------------------------------------------------------------------------- the character select

/** A line of a panel's frame: from Start to the right, or down. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SelectLine
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line")
	FIntPoint Start = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line", meta=(ClampMin=0))
	int32 Length = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line")
	bool bDown = false;
};

/** The two arrows of what is being chosen: back (up, left) and on (down, right). */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SelectArrows
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrows")
	FIntPoint Back = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrows")
	FIntPoint On = FIntPoint::ZeroValue;
};

/** A dark area behind the list of a panel. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SelectBacking
{
	GENERATED_BODY()

	/** It comes and goes with the panel of this place. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Backing", meta=(ClampMin=0, ClampMax=3))
	int32 Panel = 0;

	/** Across from the panel, down from the top of the screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Backing")
	FIntPoint Corner = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Backing")
	FIntPoint Size = FIntPoint::ZeroValue;
};

/** A panel of the character select. All places are seen from its corner. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SelectPanel
{
	GENERATED_BODY()

	/** Round the panel while the list is up, and once somebody is chosen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Frame")
	TArray<FSD2SelectLine> ListFrame;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Frame")
	TArray<FSD2SelectLine> Frame;

	/** How far a line shines to both sides. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Frame")
	int32 LineGlow = 0;

	/** Who drives the panel: one picture for each player, one for the computer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tag")
	TArray<TObjectPtr<UTexture2D>> PlayerTags;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tag")
	TObjectPtr<UTexture2D> ComputerTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tag")
	FIntPoint PlayerTagPlace = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tag")
	FIntPoint ComputerTagPlace = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tag")
	int32 TagDepth = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestler")
	FIntPoint Portrait = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestler")
	FIntPoint Name = FIntPoint::ZeroValue;

	/** The name ends there, it doesn't begin there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestler")
	bool bNameEndsThere = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestler")
	FIntPoint HeightLabel = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestler")
	FIntPoint HeightText = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestler")
	FIntPoint WeightLabel = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestler")
	FIntPoint WeightText = FIntPoint::ZeroValue;

	/** The number he comes in with (ROYAL RUMBLE), in place of the two. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestler")
	FIntPoint EntryLabel = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestler")
	FIntPoint EntryText = FIntPoint::ZeroValue;

	/** (Outside the screen: this panel doesn't show them.) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestler")
	FIntPoint SpecialLabel = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestler")
	FIntPoint SpecialText = FIntPoint::ZeroValue;

	/** DECISION! */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestler")
	FIntPoint Decision = FIntPoint::ZeroValue;

	/** The two rows of stored specials: START and MAX, each with its label, the one it gets while it is being chosen, and a box. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Specials")
	FIntPoint StartLabel = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Specials")
	FIntPoint StartLabelLit = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Specials")
	FIntPoint MaxLabel = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Specials")
	FIntPoint MaxLabelLit = FIntPoint::ZeroValue;

	/** The first special of the first row, how far apart they are, and how far down the second row is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Specials")
	FIntPoint Orbs = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Specials")
	FIntPoint OrbStep = FIntPoint::ZeroValue;

	/** The box of the first row, and how far down the second one is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Specials")
	TArray<FSD2SelectLine> Box;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Specials")
	int32 BoxStep = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrows")
	FSD2SelectArrows ListArrows;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrows")
	FSD2SelectArrows StartArrows;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrows")
	FSD2SelectArrows MaxArrows;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrows")
	FSD2SelectArrows EntryArrows;

	/** The first row of the list, how far apart they are, and how many. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List")
	FIntPoint List = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List")
	int32 ListStep = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List", meta=(ClampMin=0))
	int32 ListRows = 0;

	/** So many of them are before the chosen one. -1: the list begins with the one behind it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List", meta=(ClampMin=-1))
	int32 ListBefore = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List")
	TArray<FSD2SelectBacking> Backings;
};

/** The colours of a player's panel. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SelectColours
{
	GENERATED_BODY()

	/** Labels, arrows and the champions' names. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Colours")
	FColor Colour = FColor(128, 128, 128);

	/** The same when the panel is done. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Colours")
	FColor DoneColour = FColor(64, 64, 64);

	/** The lines, and what shines round them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Colours")
	FColor LineColour = FColor(128, 128, 128);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Colours")
	FColor LineGlowColour = FColor(64, 64, 64);
};

/** What is drawn over what on the character select: the higher the number, the further back. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SelectDepths
{
	GENERATED_BODY()

	/** The dark areas behind the lists. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Depths")
	int32 Backings = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Depths")
	int32 List = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Depths")
	int32 LineGlow = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Depths")
	int32 Lines = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Depths")
	int32 OrbGlow = 0;

	/** The labels, the orbs, the arrows and the pictures. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Depths")
	int32 Labels = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Depths")
	int32 Portrait = 0;

	/** The texts, the name under the cursor and DECISION! */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Depths")
	int32 Texts = 0;
};

/** The character select. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SelectLook
{
	GENERATED_BODY()

	/** For one or two wrestlers, and for three or four. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Panels")
	FSD2SelectPanel Panel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Panels")
	FSD2SelectPanel SmallPanel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Panels")
	TArray<FSD2SelectColours> Players;

	/** Where the panels are: a single one, the left and the right ones, a small one that has nobody beside it... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Panels")
	int32 OneX = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Panels")
	int32 LeftX = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Panels")
	int32 RightX = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Panels")
	int32 AloneX = 0;

	/** ...the big ones, and the small ones above and below. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Panels")
	int32 Y = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Panels")
	int32 AboveY = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Panels")
	int32 BelowY = 0;

	/** They slide in from the other side and out again: so many pixels a frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Panels")
	int32 SlideSpeed = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Panels", meta=(ClampMin=1))
	int32 SlideFrames = 1;

	/** After every step the pad does nothing for so many frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Panels", meta=(ClampMin=0))
	int32 WaitFrames = 0;

	/** It is heard when somebody who is done takes back whom they chose. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Panels")
	bool bTakingBackIsHeard = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Panels")
	FSD2SelectDepths Depths;

	/** Name and special move, the list, and the numbers (with ' and " for feet and inches, ?, and the endings st nd rd th). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	TObjectPtr<USD2FontData> TextFont;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	TObjectPtr<USD2FontData> ListFont;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	TObjectPtr<USD2FontData> NumberFont;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	FColor NameColour = FColor(128, 128, 128);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	FColor TextColour = FColor(128, 128, 128);

	/** On the list where the cursor is not. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	FColor ListColour = FColor(96, 96, 96);

	/** In the list: the man who would be chosen now. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Colours")
	FColor ListCursorColour = FColor(128, 128, 128);

	/** Everything of a panel that is done, and a wrestler who can't be chosen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	FColor DoneColour = FColor(48, 48, 48);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pictures")
	TObjectPtr<UTexture2D> StartLabel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pictures")
	TObjectPtr<UTexture2D> StartLabelLit;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pictures")
	TObjectPtr<UTexture2D> MaxLabel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pictures")
	TObjectPtr<UTexture2D> MaxLabelLit;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pictures")
	TObjectPtr<UTexture2D> SpecialLabel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pictures")
	TObjectPtr<UTexture2D> HeightLabel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pictures")
	TObjectPtr<UTexture2D> WeightLabel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pictures")
	TObjectPtr<UTexture2D> EntryLabel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pictures")
	TObjectPtr<UTexture2D> ArrowUp;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pictures")
	TObjectPtr<UTexture2D> ArrowDown;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pictures")
	TObjectPtr<UTexture2D> ArrowLeft;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pictures")
	TObjectPtr<UTexture2D> ArrowRight;

	/** A stored special, and what shines round it: so far up and to the left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pictures")
	TObjectPtr<UTexture2D> Orb;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pictures")
	TObjectPtr<UTexture2D> OrbGlow;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pictures")
	int32 OrbGlowMargin = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pictures")
	FColor OrbGlowColour = FColor(64, 64, 64);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pictures")
	FIntPoint PortraitSize = FIntPoint::ZeroValue;

	/** Of a panel that is done. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pictures")
	FColor PortraitDoneColour = FColor(64, 64, 64);

	/** DECISION! comes in from the side; at the end of its way it bounces: how far out it still is in each of the last frames, the
	 *  last one first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Decision")
	TObjectPtr<UTexture2D> Decision;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Decision")
	FColor DecisionColour = FColor(128, 128, 128);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Decision", meta=(ClampMin=1))
	int32 DecisionFrames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Decision")
	int32 DecisionSpeed = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Decision")
	TArray<int32> DecisionBounce;

	/** The panel goes dark so many frames before it is done. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Decision")
	int32 DarkFrames = 0;

	/** The match type, who plays (its font has whole words too: PLAYER, ENTER, ALL COM), and the match type's picture. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Heading")
	FSD2MenuTextLook Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Heading")
	FSD2MenuTextLook WhoPlays;

	/** If that would get nearer to the right edge than this, it begins further left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Heading")
	int32 WhoPlaysMargin = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Heading")
	FIntPoint PicturePlace = FIntPoint::ZeroValue;

	/** The line under them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Heading")
	int32 LineHeight = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Heading")
	FColor LineColour = FColor(128, 128, 128);

	/** What is behind the line shines through it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Heading")
	bool bLineIsHalfTransparent = true;

	/** In a match for one title its champion has to be there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Messages")
	FSD2MenuMessage ChampionMissing;
};

// ---------------------------------------------------------------------------------------------- the screens before a match

/** TITLE SELECT: the titles that can be put on the line. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2TitleSelectLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	FString TitleText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	FSD2MenuTextLook Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	FSD2MenuLineLook Line;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	FSD2MenuRowsLook Rows;

	/** The row under the titles. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	FString DecisionText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	TObjectPtr<USD2FontData> Font;

	/** A title nobody of these holds, one for the other kind of match, and one that can be chosen (then in the player's colour). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	FColor Colour = FColor(48, 48, 48);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	FColor UnavailableColour = FColor(32, 32, 32);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	FColor OfferedColour = FColor(128, 128, 128);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	int32 Depth = 0;

	/** The players' balls beside a title they have chosen. Players 1 and 3 have the left side, 2 and 4 the right one, 1 and 2 above. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Players")
	TArray<TObjectPtr<UTexture2D>> Balls;

	/** How far a ball is to the left of the title, to the right of it, and up or down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Players")
	int32 BallLeft = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Players")
	int32 BallRight = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Players")
	int32 BallUp = 0;

	/** Their cursors, and the same for those. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Players")
	TArray<TObjectPtr<UTexture2D>> Cursors;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Players")
	int32 CursorLeft = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Players")
	int32 CursorRight = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Players")
	int32 CursorUp = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Players")
	int32 CursorDepth = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 InFrames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 OutFrames = 1;
};

/** What a row of the RULES screens is about. */
UENUM(BlueprintType)
enum class ESD2RulesRow : uint8
{
	KnockOuts,
	Submissions,
	RopeBreaks,
	/** RING OUT: whether the ring can be left. */
	LeavingTheRing,
	RingOutCount,
	Entrances,
	/** INTERFERENCE. */
	RunIns,
	Disqualification,
	MatchLength,
	ChargeSpeed,
	Arena,
	Mat,
	/** Any other option of the game. */
	Option,
	/** RESOLUTION on the page VIDEO: its values are what the display offers. */
	WindowSize,
	/** QUALITY on the page VIDEO: a value of it gives other rows of the page theirs. */
	Preset,
	/** Everything back to its default. */
	Default,
	Decision,
	/** On the page SAVE DATA: the game that is saved by itself, and a place for the players' own ones. */
	Autosave,
	SaveSlot,
	/** It leads out of the page. */
	Exit,
};

/** Where the pop-up of a row is. */
UENUM(BlueprintType)
enum class ESD2PopupSide : uint8
{
	Below,
	/** Its middle is at the height of the row. */
	Beside,
	Above,
};

/** Something that can be chosen in a row of the RULES screens. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2RulesValue
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Value")
	FString Name;

	/** What it means: minutes, a charge speed; for everything that is on or off anything but 0 is on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Value")
	int32 Number = 0;
};

/** A row of the RULES screens. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2RulesRow
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	ESD2RulesRow Rule = ESD2RulesRow::KnockOuts;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	FString Name;

	/** The option of the game (FSD2GameOptions; on the page VIDEO of the picture, FSD2VideoOptions) it sets on the OPTIONS screens. On the VS screen
	 *  it only sets the rule of the next match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row", meta=(GetOptions="/Script/PRJSD.SD2FrontEndData.GetOptionNames"))
	FName Option;

	/** The option counts as soon as a value is taken, so that it can be heard. Leaving the page without DECISION takes it back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	bool bAtOnce = false;

	/** For the arenas and the mats only what comes behind all of them: a random one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row", meta=(TitleProperty="Name"))
	TArray<FSD2RulesValue> Values;

	/** The value DEFAULT gives it, by its place in the list. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row", meta=(ClampMin=0))
	int32 Default = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	ESD2PopupSide Popup = ESD2PopupSide::Below;

	/** The pop-up is as wide as this text in the letters of the values, and so many pixels more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	FString PopupAsWideAs;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	int32 PopupExtraWidth = 0;

	/** it leads out of the page */
	bool LeadsOut() const { return Rule == ESD2RulesRow::Exit; }
	/** a value of it can be chosen, and that is an option */
	bool HasValues() const { return Rule < ESD2RulesRow::Default; }
};

/** RULES 1, RULES 2, OPTIONS, VIDEO or SAVE DATA. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2RulesPage
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	FString Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page", meta=(TitleProperty="Name"))
	TArray<FSD2RulesRow> Rows;

	/** Where the values end. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	int32 ValueRight = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	int32 ValueDepth = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	int32 UnderlineLength = 0;

	/** Where the pop-ups begin, and how long the line under the row is while one is open. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	int32 PopupLeft = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	int32 PopupUnderlineLength = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	int32 PopupTextDepth = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	int32 PopupBackDepth = 0;

	/** A pop-up shows so many values at once and goes on up and down behind them. 0 = all of them, as SmackDown! 2's do. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page", meta=(ClampMin=0))
	int32 PopupMost = 0;

	/** START puts the cursor on the last row. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Buttons")
	bool bStartForTheLastRow = true;

	/** Of several buttons pressed in the same frame only the first one counts: START, Down, Up, Cross, Triangle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Buttons")
	bool bOneButtonAtATime = false;

	/** Title and rows come first in a frame, so balls, glow and line move with them. Else these follow a frame later. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	bool bRowsFirst = false;
};

/** RULES 1 and RULES 2: rows with values that are changed in a pop-up; arenas and mats have a picture in place of it. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2RulesLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pages")
	TArray<FSD2RulesPage> Pages;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	FSD2MenuTextLook Title;

	/** The title comes up after so many frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	int32 TitleFrame = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	FSD2MenuShotLook Shot;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	FSD2MenuRowsLook Rows;

	/** The names of the rows: how far from the left, and seen from the row's height. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	FSD2MenuTextLook Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	FColor OtherNameColour = FColor(64, 64, 64);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	TObjectPtr<USD2FontData> ValueFont;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	FColor ValueColour = FColor(128, 128, 128);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	FColor OtherValueColour = FColor(64, 64, 64);

	/** In front of a row, seen from the left and the row's height. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	FSD2MenuPictureLook Ball;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	TObjectPtr<UTexture2D> ChosenBall;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	FSD2MenuPictureLook Glow;

	/** The lines: under the chosen row (its colour comes and goes, so fast: 256 = once a frame, and from this point on), and round the pop-ups. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lines")
	FColor LineColour = FColor(255, 255, 0);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lines")
	FIntPoint UnderlinePlace = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lines")
	int32 UnderlineDepth = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lines", meta=(ClampMin=0, ClampMax=255))
	int32 UnderlinePulse = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lines", meta=(ClampMin=0, ClampMax=255))
	int32 UnderlineStart = 0;

	/** A pop-up grows for so many frames, then it is open... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pop-up", meta=(ClampMin=1))
	int32 PopupFrames = 1;

	/** ...and in each of them by one of so many parts of its size. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pop-up", meta=(ClampMin=1))
	int32 PopupParts = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pop-up")
	int32 PopupDepth = 0;

	/** Between two values of it, and over the first one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pop-up")
	int32 PopupStep = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pop-up")
	int32 PopupMargin = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pop-up")
	FColor PopupColour = FColor(128, 128, 128);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pop-up")
	FColor OtherPopupColour = FColor(64, 64, 64);

	/** The picture of an arena or a mat, and the frame round it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Preview")
	FIntPoint PicturePlace = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Preview")
	FIntPoint PictureSize = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Preview")
	int32 PictureDepth = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Preview")
	FIntPoint FrameCorner = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Preview")
	FIntPoint FrameSize = FIntPoint::ZeroValue;

	/** The frame grows so many pixels a frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Preview", meta=(ClampMin=1))
	int32 FrameSpeed = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Preview")
	FSD2MenuPictureLook Up;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Preview")
	FSD2MenuPictureLook Down;

	/** Their colour comes and goes too. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Preview")
	FColor ArrowColour = FColor(128, 128, 128);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Preview", meta=(ClampMin=0, ClampMax=255))
	int32 ArrowPulse = 0;

	/** How an arrow jumps when it was used, frame by frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Preview")
	TArray<int32> ArrowJump;
};

/** A man's place on the VS screen. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2VsPlace
{
	GENERATED_BODY()

	/** His portrait. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place")
	FIntPoint Corner = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place")
	FIntPoint Size = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place")
	int32 Depth = 0;

	/** Where it slides in from: -1 left or above, 1 right or below. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place")
	FIntPoint From = FIntPoint::ZeroValue;

	/** In the left half of the screen his name ends there, in the right half it begins there; 320 is its middle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place")
	FIntPoint Name = FIntPoint::ZeroValue;

	/** What he is there for, if he is no wrestler. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sign", meta=(MayBeEmpty))
	TObjectPtr<UTexture2D> Sign;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sign")
	FIntPoint SignPlace = FIntPoint::ZeroValue;

	/** The sign goes further left by the width of his name. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sign")
	bool bSignBeforeName = false;

	/** In a match nobody plays: his gauge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gauge")
	bool bGauge = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gauge")
	FIntPoint Gauge = FIntPoint::ZeroValue;

	/** somebody can stand there */
	bool IsUsed() const { return Size.X > 0; }
	bool IsGaugeOnTheLeft() const { return Gauge.X < 320; }
};

/** How the men stand on the VS screen in one kind of match. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2VsArrangement
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrangement")
	FSD2MenuPictureLook Versus;

	/** In the order of the match's line-up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrangement")
	TArray<FSD2VsPlace> Places;

	/** The same if the first two men are a team (the one on his own is on the other side then). Empty: it makes no difference. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrangement")
	TArray<FSD2VsPlace> PlacesOfATeam;
};

/** The VS screen: who meets whom for what, and MATCH, RULES 1, RULES 2. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2VsLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Men")
	TMap<ESD2VsLayout, FSD2VsArrangement> Arrangements;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Men")
	FColor VersusColour = FColor(128, 128, 128);

	/** Round a portrait. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Men")
	FColor FrameColour = FColor(128, 128, 128);

	/** Of a man who has lost a match nobody plays. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Men")
	FColor LostColour = FColor(32, 32, 32);

	/** The men slide in: so many pixels a frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Men", meta=(ClampMin=1))
	int32 SlideSpeed = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Men", meta=(ClampMin=0))
	int32 SlideFrames = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Names")
	TObjectPtr<USD2FontData> NameFont;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Names")
	FColor NameColour = FColor(128, 128, 128);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Names")
	int32 NameDepth = 0;

	/** The dark bar behind a name: how much longer at both ends, how far above it begins, and how high it is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Names")
	FIntPoint NameMargin = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Names")
	int32 NameBarHeight = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Names")
	int32 NameBarDepth = 0;

	/** The two names of the match type, and what is on the line, all in the middle: only the height of their places counts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Titles")
	FSD2MenuTextLook Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Titles")
	FSD2MenuTextLook Subtitle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Titles")
	FSD2MenuTextLook OnTheLine;

	/** With more than one title at stake: its colour, and what is there for two, three and so on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Titles")
	FColor SeveralTitlesColour = FColor(128, 128, 128);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Titles")
	TArray<FString> SeveralTitles;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Titles")
	FSD2MenuLineLook Line;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	TObjectPtr<UTexture2D> MatchLabel;

	/** One for each page of rules. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	TArray<TObjectPtr<UTexture2D>> RulesLabels;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FIntPoint MenuPlace = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	int32 MenuStep = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	int32 MenuDepth = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu", meta=(ClampMin=1))
	int32 MenuFlyFrames = 1;

	/** In a match nobody plays a gauge under every man runs down; what is gone of it is black: from its corner, so high. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gauges")
	TObjectPtr<UTexture2D> Gauge;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gauges")
	FIntPoint GaugeInside = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gauges")
	int32 GaugeHeight = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gauges")
	int32 GaugeDepth = 0;

	/** Goes over the winner's gauge: seen from that, so many times as wide as its picture. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gauges")
	TObjectPtr<UTexture2D> Winner;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gauges")
	FIntPoint WinnerPlace = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gauges", meta=(ClampMin=1))
	int32 WinnerStretch = 1;

	/** It lights up in so many frames and stays for so many more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gauges", meta=(ClampMin=1))
	int32 WinnerFrames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gauges")
	int32 WinnerStays = 0;

	/** Cross goes straight to WINNER, and from there on without waiting. (In SD2 nothing shortens the gauges: sd2.OriginalFaults.) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gauges")
	bool bCrossEndsGauges = true;

	/** The men are there after so many frames, then the menu after so many... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 InFrames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 MenuFrames = 1;

	/** ...or after so many out of the rules; and it takes so many to leave. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 BackFrames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 OutFrames = 1;
};

// ---------------------------------------------------------------------------------------------- the options

/** What a word of the OPTIONS menu leads to. */
UENUM(BlueprintType)
enum class ESD2OptionsEntry : uint8
{
	/** One of the pages of rules the VS screen has. Here they are what every match starts with. */
	Rules,
	/** The page with all the other options. */
	Settings,
	/** The page with the options of the picture. SmackDown! 2 has none. */
	Video,
	/** The games that are saved. */
	Saves,
	/** A film. */
	Credits,
	/** Back to the main menu. */
	Exit,
};

/** A word of the OPTIONS menu. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2OptionsEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entry")
	TObjectPtr<UTexture2D> Label;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entry")
	ESD2OptionsEntry Opens = ESD2OptionsEntry::Rules;

	/** Which page of rules it is, 0 = the first one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entry", meta=(ClampMin=0, EditCondition="Opens == ESD2OptionsEntry::Rules", EditConditionHides))
	int32 Page = 0;

	/** What must have been won in a season before it is there (USD2SeasonData::Extras). None: nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entry")
	FName UnlockedBy;
};

/** SAVE DATA: the games that are saved. SmackDown! 2 has no such page, this one looks and works like its others. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SavesLook
{
	GENERATED_BODY()

	/** Its one page. The row of a SaveSlot is there once for each place a game can be saved in, {Number} in its name counts them from 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	FSD2RulesLook Look;

	/** What can be done with a place: the values of its pop-up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	FString Save;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	FString Load;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	FString Delete;

	/** What is said of a place in which there is no game, one without a season, or one that can't be read. With a season it is the season's date. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	FString Empty;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	FString NoSeason;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	FString Damaged;

	/** Under the rows: when the game with the cursor on it was saved, and whom the players play with. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	FSD2MenuTextLook TimeText;

	/** {Year}, {Month}, {Day}, {Hour}, {Minute}. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	FString Time;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	FSD2MenuTextLook PlayersText;

	/** Between two of them; and what stands there when nobody plays. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	FString Between;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	FString Nobody;

	/** Questions with two answers, the first one is yes. An empty one isn't asked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Questions")
	FSD2MenuMessage AskToOverwrite;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Questions")
	FSD2MenuMessage AskToLoad;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Questions")
	FSD2MenuMessage AskToDelete;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Results")
	FSD2MenuMessage Saved;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Results")
	FSD2MenuMessage Loaded;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Results")
	FSD2MenuMessage Failed;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Questions")
	FSD2MenuBoxLook Window;
};

/** What a value of QUALITY means. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2VideoPreset
{
	GENERATED_BODY()

	/** The value it belongs to (FSD2RulesValue::Number). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Preset")
	int32 Number = 0;

	/** The options of the picture (FSD2VideoOptions) it sets. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Preset")
	TMap<FName, int32> Options;
};

/** VIDEO: the options of the picture. SmackDown! 2 has no such page, this one looks and works like its others. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2VideoLook
{
	GENERATED_BODY()

	/** Its one page. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	FSD2RulesLook Look;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quality")
	TArray<FSD2VideoPreset> Presets;

	/** Said of QUALITY if the rows are set as in none of them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quality")
	FString NoPreset;

	/** How a resolution is written: {Width}, {Height}. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	FString SizeName;

	/** Asked when the window has changed. {Seconds} = how long there is time to answer, then the old one comes back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question")
	FSD2MenuMessage AskToKeep;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question", meta=(ClampMin=1, Units="s"))
	int32 SecondsToAnswer = 15;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question")
	FSD2MenuBoxLook Window;
};

/** OPTIONS: its menu, the pages behind it, the credits. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2OptionsLook
{
	GENERATED_BODY()

	/** Up the left side of all its screens. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FString Name;

	/** The song of its screens. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	TObjectPtr<USoundBase> Music;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu", meta=(TitleProperty="Opens"))
	TArray<FSD2OptionsEntry> Entries;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FSD2BallMenuLook Balls;

	/** The first word, and from one to the next. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FIntPoint MenuPlace = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FIntPoint MenuStep = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	int32 MenuDepth = 0;

	/** Its pictures leave the screen bit by bit. In the other menus one is gone as soon as its lower edge has left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	bool bCutsAtTheEdge = true;

	/** First the name is written: that takes so many frames, or until its last letter has landed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 NameFrames = 1;

	/** The words fly in and out for so many frames; the page behind them comes after so many. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 MenuFlyFrames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 OutFrames = 1;

	/** The page with all the options that are no rules. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pages")
	FSD2RulesLook Settings;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pages")
	FSD2VideoLook Video;

	/** The season's first menu leads there too. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pages")
	FSD2SavesLook Saves;

	/** The film of the credits, START ends it, and what it is played with. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Credits")
	FSD2MovieFile Credits;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Credits")
	TSoftObjectPtr<UBinkMediaPlayer> MoviePlayer;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Credits")
	TSoftObjectPtr<UBinkMediaTexture> MovieTexture;

	/** the words that are there */
	TArray<const FSD2OptionsEntry*> GetEntries() const;
};

// ---------------------------------------------------------------------------------------------- all of it

/**
 *  The console needs a moment before the next screen is there. The last picture stays meanwhile, for so many frames (60 a second). With
 *  nothing but zeros every screen follows the last one at once.
 */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MenuPauses
{
	GENERATED_BODY()

	/** From one big menu to the next, into the wheel, and out of the wheel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus", meta=(ClampMin=0))
	int32 Drum = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus", meta=(ClampMin=0))
	int32 Wheel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus", meta=(ClampMin=0))
	int32 WheelLeft = 0;

	/** Into the character select, and back to the menus. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character select", meta=(ClampMin=0))
	int32 Select = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character select", meta=(ClampMin=0))
	int32 SelectLeft = 0;

	/** Behind the character select: to a tournament's tree, to TITLE SELECT, to the VS screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Matchup", meta=(ClampMin=0))
	int32 Tournament = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Matchup", meta=(ClampMin=0))
	int32 TitleSelect = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Matchup", meta=(ClampMin=0))
	int32 Versus = 0;

	/** The VS screen begins with nothing but the background, then its pictures are loaded; the same in a match nobody plays. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Matchup", meta=(ClampMin=0))
	int32 VersusEmpty = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Matchup", meta=(ClampMin=0))
	int32 VersusPictures = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Matchup", meta=(ClampMin=0))
	int32 SkippedPictures = 0;

	/** Back from TITLE SELECT or the VS screen, and from the VS screen to TITLE SELECT. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Matchup", meta=(ClampMin=0))
	int32 Back = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Matchup", meta=(ClampMin=0))
	int32 BackToTitleSelect = 0;

	/** To a page of rules, also one of the OPTIONS, and back to the VS screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Matchup", meta=(ClampMin=0))
	int32 Rules = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Matchup", meta=(ClampMin=0))
	int32 RulesLeft = 0;
};

/**
 *  The front end (DA_SD2_FrontEnd): the sounds, fonts, pictures, places, colours and times of every screen from the title to the
 *  match. What the menus lead to is in the menu assets (MM_*) and the match types (MT_*), who can be chosen in the roster.
 */
UCLASS(BlueprintType)
class PRJSD_API USD2FrontEndData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	TMap<ESD2MenuSound, TObjectPtr<USoundBase>> Sounds;

	/** Plays from the title's first frame until Start. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	TObjectPtr<USoundBase> TitleMusic;

	/** The song of the menus: a MetaSound that plays its beginning once, then the rest again and again without a gap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	TObjectPtr<USoundBase> MenuMusic;

	/** The pictures that shine: where a screen lights them up they are added to what is behind them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shared")
	TArray<TObjectPtr<UTexture2D>> Glowing;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shared")
	FSD2MenuBackgroundLook Background;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shared")
	FSD2MenuBoxLook MessageBox;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shared")
	FSD2BallMenuLook BallMenu;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shared")
	FSD2MenuTrailLook Trails;

	/** Over the lists, the records and TITLE SELECT. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shared")
	FSD2MenuShotLook Shot;

	/** What shines behind the chosen row or ball. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shared")
	FSD2MenuGlowLook Glow;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens")
	FSD2TitleLook Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens")
	FSD2MenusLook Menus;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens")
	FSD2SelectLook Select;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens")
	FSD2TitleSelectLook TitleSelect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens")
	FSD2VsLook Versus;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens")
	FSD2RulesLook Rules;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens")
	FSD2OptionsLook Options;

	/** The screens of the season. They are loaded when SEASON is chosen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens")
	TSoftObjectPtr<USD2SeasonScreensData> Season;

	/** The screens of CREATE A P.P.V., loaded when it is chosen. They need those of the season. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens")
	TSoftObjectPtr<USD2PpvScreensData> Ppv;

	/** The screens of CREATE A STABLE and CREATE A MANAGER, loaded when one of them is chosen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens")
	TSoftObjectPtr<USD2TeamScreensData> Teams;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times")
	FSD2MenuPauses Pauses;

	UFUNCTION()
	static TArray<FName> GetOptionNames();

	/** a player's colour, 0..3 */
	FColor GetPlayerColour(int32 Player) const { return Select.Players.IsValidIndex(Player) ? Select.Players[Player].Colour : FColor(128, 128, 128); }

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
