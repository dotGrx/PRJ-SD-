// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2/Data/SD2MatchEndData.h"
#include "SD2HudData.generated.h"

class UMaterialInterface;
class USD2FontData;
class UStaticMesh;
class UTexture2D;

/** Where a part of the HUD stays when the window is wider than SD2's screen. */
UENUM(BlueprintType)
enum class ESD2HudSide : uint8
{
	Left,
	Middle,
	Right,
};

/** A flat area of the HUD. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2HudBox
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Box")
	FIntPoint Corner = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Box")
	FIntPoint Size = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Box")
	FColor Colour = FColor::Black;
};

/** A line of text. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2HudText
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	TObjectPtr<USD2FontData> Font;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	FString Text;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Text")
	FIntPoint Corner = FIntPoint::ZeroValue;
};

/** A number in big digits. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2HudNumber
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Number")
	TObjectPtr<USD2FontData> Font;

	/** The middle of its upper edge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Number")
	FIntPoint Middle = FIntPoint::ZeroValue;
};

/** Where the digits of a number are. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2HudDigits
{
	GENERATED_BODY()

	/** From the middle of the number to the left edge of each digit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Digits")
	TArray<int32> Left;
};

/** A box with a raised edge that one can see through. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2HudWindow
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window")
	ESD2HudSide Side = ESD2HudSide::Middle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window")
	FIntPoint Corner = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window")
	FIntPoint Size = FIntPoint::ZeroValue;
};

/** What all windows look like. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2HudWindowLook
{
	GENERATED_BODY()

	/** Half of it covers what is behind. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window")
	FColor Fill = FColor(0, 0, 128);

	/** The line round it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window")
	FColor Line = FColor::Black;

	/** The edge round that line has eight corners. Their colours, from the left one below up and all the way round: the ninth is the first
	 *  corner again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window", EditFixedSize)
	TArray<FColor> Edge;
};

/** The plate of one place in the match. Everything but its corner is counted from that corner. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2HudPlate
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plate")
	TObjectPtr<UTexture2D> Picture;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plate")
	ESD2HudSide Side = ESD2HudSide::Left;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plate")
	FIntPoint Corner = FIntPoint::ZeroValue;

	/** TIME LIMIT TITLE: the belt of the man who has the title at the moment. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plate")
	FIntPoint Holder = FIntPoint::ZeroValue;

	/** ROYAL RUMBLE: who plays him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plate")
	FIntPoint Player = FIntPoint::ZeroValue;

	/** ROYAL RUMBLE: the players who could take him over, the first one of them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plate")
	FIntPoint WhoWantsHim = FIntPoint::ZeroValue;

	/** SMACKDOWN!, while he can do his finisher. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plate")
	FIntPoint Ready = FIntPoint::ZeroValue;

	/** This place has a number where falls are counted (IRON MAN, SLOBBER KNOCKER). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plate")
	bool bScore = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plate", meta=(EditCondition="bScore"))
	FIntPoint Score = FIntPoint::ZeroValue;
};

/** The SmackDown! meter on a plate. The plate lies over it: what is seen of it is what the plate leaves open. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2HudMeter
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Meter")
	FIntPoint Corner = FIntPoint::ZeroValue;

	/** Of a full meter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Meter")
	FIntPoint Size = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Meter")
	FColor Empty = FColor::Black;

	/** It goes from this colour to the bright one and back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Meter")
	FColor Dark = FColor::Red;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Meter")
	FColor Bright = FColor::Red;

	/** How far it gets in a game frame; 4096 is there and back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Meter", meta=(ClampMin=0, ClampMax=4096))
	int32 PulseStep = 0;
};

/** The clock of a match. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2HudClock
{
	GENERATED_BODY()

	/** Digits and a colon. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Clock")
	TObjectPtr<USD2FontData> Font;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Clock")
	ESD2HudSide Side = ESD2HudSide::Middle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Clock")
	FIntPoint Corner = FIntPoint::ZeroValue;

	/** Instead of it when there is no time limit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Clock")
	FSD2HudPicture NoLimit;

	/** ROYAL RUMBLE: instead of it, how many men have come in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Clock")
	FIntPoint Entrants = FIntPoint::ZeroValue;
};

/** What the referee counts. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2HudCountKind
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Count")
	TObjectPtr<USD2FontData> Font;

	/** Counted from the middle of the number. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Count")
	FSD2HudPicture Label;
};

/** The referee's count. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2HudCount
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Count")
	ESD2HudSide Side = ESD2HudSide::Middle;

	/** The middle of the upper edge of the number. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Count")
	FIntPoint Middle = FIntPoint::ZeroValue;

	/** Counted from there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Count")
	FSD2HudPicture Frame;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Count")
	FSD2HudCountKind Pin;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Count")
	FSD2HudCountKind RingOut;

	/** How bright a new number is in its first game frames: 128 is the picture as it is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Count")
	TArray<uint8> Flash;

	/** How many game frames it stays. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Count", meta=(ClampMin=1))
	int32 Frames = 31;
};

/** SMACKDOWN!, large from right to left across the screen, when somebody does his finisher. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2HudFlyBy
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fly-By")
	int32 Height = 0;

	/** Times the size of the picture. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fly-By", meta=(ClampMin=1))
	int32 Size = 1;

	/** Pixels in a game frame. On a wider window it crosses the screen in the same time. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fly-By", meta=(ClampMin=1))
	int32 Speed = 1;

	/** 128 is the picture as it is. Half of it covers what is behind. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fly-By")
	FColor Colour = FColor::White;
};

/** ROYAL RUMBLE: who plays whom, and how a player takes a man over. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2HudPlayers
{
	GENERATED_BODY()

	/** One for each pad. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Players")
	TArray<TObjectPtr<UTexture2D>> Tags;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Players")
	TObjectPtr<UTexture2D> Computer;

	/** From the tag of a player who could take somebody over to the next player's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Players")
	int32 Step = 0;

	/** Counted from the corner of the plate, over the meter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Players")
	FSD2HudText Prompt;

	/** Half of it covers what is behind the prompt. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Players")
	FSD2HudBox PromptBack;

	/** The prompt is on for so many game frames, then off for as many. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Players", meta=(ClampMin=1))
	int32 PromptFrames = 16;
};

/** NOW LOADING: a window with a text. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2HudNotice
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Notice")
	FSD2HudWindow Window;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Notice")
	FSD2HudText Text;

	/** The dots at the end of the text: the font has none, and SD2 shows none. The window grows by their room, half of it on either side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dots", meta=(ClampMin=0))
	int32 Dots = 0;

	/** The first one, from the end of the text and its top. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dots")
	FIntPoint FirstDot = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dots", meta=(ClampMin=1))
	int32 DotSize = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dots", meta=(ClampMin=0))
	int32 DotStep = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dots")
	FColor DotColour = FColor::White;
};

/** ROYAL RUMBLE: a window with the seconds until the next man comes in. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2HudCountdown
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Countdown")
	FSD2HudWindow Window;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Countdown")
	FSD2HudNumber Number;
};

/** SLOBBER KNOCKER: how many he has beaten, on the last screen. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2HudTotal
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Result")
	FSD2HudText Text;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Result")
	FSD2HudNumber Number;
};

/** The colours of the ring under a man: from the inner edge they go over into the outer one's. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2RingColours
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ring")
	FColor Inside = FColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ring")
	FColor Outside = FColor::White;
};

/**
 *  PLAYER'S INDICATOR (an option, DA_SD2_Game): under every wrestler a ring lies on the floor. It is open towards the man he is after, and there
 *  an arrowhead points at him in that man's colours. And an arrow hangs over everything that lies about (but FSD2ThingRules::bHasArrow).
 *  Lengths are SD2's: 10 are a centimetre.
 */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2IndicatorLook
{
	GENERATED_BODY()

	/** One for each place in the match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ring")
	TArray<FSD2RingColours> Rings;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ring")
	int32 RingInside = 300;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ring")
	int32 RingOutside = 512;

	/** So much of it is open: 4096 = all. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ring")
	int32 RingGap = 1024;

	/** How far the tip of the arrowhead is from the middle of the ring. It has the colour of the inside, */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ring")
	int32 HeadTip = 700;

	/** the notch in its back and its two wings (forwards, to the side) have that of the outside. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ring")
	int32 HeadNotch = 200;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ring")
	FIntPoint HeadWing = FIntPoint(300, 200);

	/** The upper edge of the arrow is so high over the thing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrow")
	int32 ArrowHeight = 1400;

	/** It is as big on the screen wherever the thing is: pixels of SD2's screen, which is 220 high. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrow")
	FIntPoint ArrowSize = FIntPoint(12, 12);

	/** What is nearer to the camera has none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrow")
	int32 ArrowNotNearer = 128;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrow")
	FColor ArrowTip = FColor::Red;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrow")
	FColor ArrowEdge = FColor::White;

	/** A flat square, a metre wide. Ring and arrow are drawn on it by their materials. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Assets")
	TSoftObjectPtr<UStaticMesh> Square;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Assets")
	TSoftObjectPtr<UMaterialInterface> RingMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Assets")
	TSoftObjectPtr<UMaterialInterface> ArrowMaterial;
};

/**
 *  What is drawn over a match (DA_SD2_Hud). Places are pixels of SD2's screen, 320 wide and 220 high; it is as high as the window, and on a
 *  wider one the parts go to their sides. What is said when a match ends is in DA_SD2_MatchEnd, the name plate of an entrance in
 *  DA_SD2_Entrances.
 */
UCLASS(BlueprintType)
class PRJSD_API USD2HudData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	/** SD2's screen. */
	static constexpr int32 Width = 320;
	static constexpr int32 Height = 220;

	// ------------------------------------------------------------------------------------------------ the plates

	/** One for each place in the match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plates")
	TArray<FSD2HudPlate> Plates;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plates")
	TObjectPtr<USD2FontData> NameFont;

	/** From here on everything is counted from the corner of a plate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plates")
	FIntPoint NameCorner = FIntPoint::ZeroValue;

	/** A longer name is cut off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plates", meta=(ClampMin=1))
	int32 NameLetters = 18;

	/** Lies half over the name of somebody who may not fight at the moment. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plates")
	FSD2HudBox NotLegal;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plates")
	FSD2HudMeter Meter;

	/** One for each finisher he has saved up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plates")
	FSD2HudPicture Special;

	/** From one to the next. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plates")
	int32 SpecialStep = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plates")
	TObjectPtr<UTexture2D> HolderPicture;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plates")
	TObjectPtr<USD2FontData> ScoreFont;

	// ------------------------------------------------------------------------------------------------ the middle of the screen

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	FSD2HudClock Clock;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	FSD2HudCount Count;

	/** SMACKDOWN! */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	TObjectPtr<UTexture2D> SmackDown;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	FSD2HudFlyBy FlyBy;

	/** Where the digits are of a number that has one, that has two... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	TArray<FSD2HudDigits> Numbers;

	/** The option PLAYER'S INDICATOR. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Indicator")
	FSD2IndicatorLook Indicator;

	// ------------------------------------------------------------------------------------------------ some matches

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Royal Rumble")
	FSD2HudPlayers Players;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Royal Rumble")
	FSD2HudCountdown Countdown;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Slobber Knocker")
	FSD2HudTotal Beaten;

	// ------------------------------------------------------------------------------------------------ the windows

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Windows")
	FSD2HudWindowLook Window;

	/** Before the next man of a SLOBBER KNOCKER or a ROYAL RUMBLE comes in, and on the way to another area. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Windows")
	FSD2HudNotice Loading;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
