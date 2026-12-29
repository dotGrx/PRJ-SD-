// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2MenuLook.h"
#include "SD2SeasonPagesData.generated.h"

class USoundBase;
class UTexture2D;

/** The arrows that say that there is more: they pulse, or they do not. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MenuArrowsLook
{
	GENERATED_BODY()

	/** Back: up or left. On: down or right. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrows")
	FSD2MenuPictureLook Back;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrows")
	FSD2MenuPictureLook On;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrows")
	FColor Colour = FColor(128, 128, 128);

	/** They are added to what is behind them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrows")
	bool bGlow = false;

	/** How far the pulse goes on in a frame; it takes 256. 0: they stay as they are. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrows", meta=(ClampMin=0, ClampMax=255))
	int32 Speed = 0;

	/** Whenever it goes on the arrow of that side jumps: so far away from the other one, frame by frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrows")
	TArray<int32> Jump;
};

/** BELT RECORDS and RANKINGS are programs of their own: a star closes over the season before they come, and over them when they go. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonProgramLook
{
	GENERATED_BODY()

	/** It falls up the left side, letter by letter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Program")
	FString Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Program")
	FSD2MenuBackgroundLook Background;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Program")
	TObjectPtr<USoundBase> Music;

	/** So far its background's pulse is when it begins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Program", meta=(ClampMin=0))
	int32 PulseAhead = 0;

	/** A star opens over it; else its first page comes at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Program")
	bool bStarOpens = true;

	/** So long the star takes that closes over it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Program", meta=(ClampMin=1))
	int32 StarOutFrames = 1;

	/** Its name can be seen until that star has closed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Program")
	bool bNameStays = false;
};

/** How a page comes, how the next one takes its place, and how it goes. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MenuPageMoves
{
	GENERATED_BODY()

	/** It comes from so far below and leaves to there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	int32 From = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	int32 To = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page", meta=(ClampMin=1))
	int32 FlyFrames = 1;

	/** So long after it has begun to come the buttons count, and after it has begun to leave the next screen comes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page", meta=(ClampMin=1))
	int32 InFrames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page", meta=(ClampMin=1))
	int32 OutFrames = 1;

	/** The next one: this one goes so far to the side, then the next one comes from as far on the other side; each takes so long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Turn")
	int32 TurnDistance = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Turn", meta=(ClampMin=1))
	int32 TurnFrames = 1;

	/** So long after that button it can be turned again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Turn", meta=(ClampMin=1))
	int32 TurnPause = 1;
};

// ---------------------------------------------------------------------------------------------- STATUS

/** What STATUS shows over the names and over a man's card. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2StatusHeadLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Head")
	FString Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Head")
	FSD2MenuTextLook TitleLook;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Head")
	FSD2MenuBarLook Line;
};

/** STATUS: everybody who is in the game, one below the other. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2StatusListLook
{
	GENERATED_BODY()

	/** So many names can be seen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows", meta=(ClampMin=1))
	int32 Shown = 1;

	/** Of the first one; its colour is that of somebody who is nothing special. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	FSD2MenuTextLook Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows", meta=(ClampMin=1))
	int32 Step = 1;

	/** Champions, first contenders, the winners of the tournaments, the men in the offices. (A player's man has the colour of the player.) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	FColor SomebodysColour = FColor(128, 128, 128);

	/** Names, balls and the count are only seen in here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	FSD2MenuWindowLook Window;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	TArray<FSD2MenuBarLook> Bars;

	/** In front of a name, seen from the left and the name's height, and what is in its place in front of the chosen one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	FSD2MenuPictureLook Ball;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	TObjectPtr<UTexture2D> ChosenBall;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Balls")
	FSD2MenuPictureLook Glow;

	/** Under the chosen name. It pulses, so fast (256 = once a frame). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Underline")
	FSD2MenuBarLook Underline;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Underline", meta=(ClampMin=0, ClampMax=255))
	int32 UnderlinePulse = 0;

	/** Which one of how many. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Count")
	FSD2MenuTextLook Count;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	FSD2MenuArrowsLook Arrows;

	/** To the next name: so many frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement", meta=(ClampMin=1))
	int32 ScrollFrames = 1;

	/** The names come from below and leave there: so much a frame, for so long. Then they rest before the buttons count. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	int32 FlySpeed = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement", meta=(ClampMin=1))
	int32 FlyFrames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement", meta=(ClampMin=0))
	int32 RestFrames = 0;
};

/** What stands on a man's card in STATUS: two lines for everything he is. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2StatusWords
{
	GENERATED_BODY()

	/** {Player}: which one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Words")
	FString Player;

	/** Its second line: blanks, but what is behind a line can be seen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Words")
	FString UnderPlayer;

	/** Behind the name of a title. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Words")
	FString Champion;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Words")
	FString TeamChampion;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Words")
	FString Contender;

	/** Behind the name of a tournament. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Words")
	FString Winner;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Words")
	FString KingOfTheRing;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Words")
	FString RoyalRumble;

	/** He is nothing of all this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Words")
	FString Nothing;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Words")
	FString UnderNothing;
};

/** A man's card in STATUS. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2StatusManLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Man")
	FSD2StatusWords Words;

	/** His name has its middle there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Man")
	FSD2MenuTextLook Name;

	/** So many pairs of lines can be seen, so far apart. The places are those of the first pair. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pairs", meta=(ClampMin=1))
	int32 Shown = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pairs", meta=(ClampMin=1))
	int32 Step = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pairs")
	FSD2MenuTextLook First;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pairs")
	FSD2MenuTextLook Second;

	/** Behind a line of text: seen from its place, and wider than it by its own width. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pairs")
	FSD2MenuBarLook Backing;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pairs")
	FSD2MenuPictureLook Ball;

	/** Over every pair, and below the last one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pairs")
	FSD2MenuBarLook Line;

	/** From this height on there is none (it is on its way in or out). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pairs")
	int32 LineEnd = 480;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pairs")
	FSD2MenuWindowLook Window;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	FSD2MenuArrowsLook Arrows;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement", meta=(ClampMin=1))
	int32 ScrollFrames = 1;

	/** The pairs come from so far below, so much a frame, and leave as far. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement", meta=(ClampMin=0))
	int32 From = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement", meta=(ClampMin=1))
	int32 InSpeed = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement", meta=(ClampMin=1))
	int32 OutSpeed = 1;
};

/** STATUS: who is what. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2StatusLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Status")
	FSD2StatusHeadLook Head;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Status")
	FSD2StatusListLook List;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Status")
	FSD2StatusManLook Man;
};

// ---------------------------------------------------------------------------------------------- BELT RECORDS

/** What the balls of BELT RECORDS lead to. */
UENUM()
enum class ESD2BeltRecordsEntry : uint8
{
	/** The balls go dark, and the titles can be turned over. */
	Titles,
	Records, Exit
};

USTRUCT(BlueprintType)
struct PRJSD_API FSD2BeltRecordsWord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Word")
	TObjectPtr<UTexture2D> Label;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Word")
	ESD2BeltRecordsEntry Opens = ESD2BeltRecordsEntry::Titles;
};

/** The page of a title: its belt and who has it. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2BeltTitleLook
{
	GENERATED_BODY()

	/** The lines with their middle there: the title, whoever has it, both men of a team and what is between them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	FSD2MenuTextLook Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	FSD2MenuTextLook Champion;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	FSD2MenuTextLook FirstOfTeam;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	FSD2MenuTextLook SecondOfTeam;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	FString And;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	FSD2MenuTextLook AndLook;

	/** How often it has been defended. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	FSD2MenuTextLook Defences;

	/** The belt's corner, and how much larger than its picture it is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	FIntPoint BeltPlace = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title", meta=(ClampMin=1))
	int32 BeltScale = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	int32 Depth = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	TArray<FSD2MenuBarLook> Lines;

	/** The page is only seen in here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	FSD2MenuWindowLook Window;

	/** To the title before it and the next one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	FSD2MenuArrowsLook Arrows;
};

/** How a champion stands in the list of a title's champions. The places are those of the first row. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2BeltRowLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row", meta=(ClampMin=1))
	int32 Step = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	FSD2MenuTextLook Number;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	FSD2MenuTextLook Name;

	/** Of a team. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	FSD2MenuTextLook SecondName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	FSD2MenuTextLook Defences;
};

/** The list of a title's champions, the oldest one first. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2BeltListLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List")
	FSD2MenuTextLook Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List")
	FSD2MenuBarLook Line;

	/** The title's name, the line and the arrows for more rows are only seen in here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List")
	FSD2MenuWindowLook Window;

	/** To the title before it and the next one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List")
	FSD2MenuArrowsLook Arrows;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	FSD2BeltRowLook Man;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	FSD2BeltRowLook Team;

	/** {0}: the second man of a team. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	FString Second;

	/** Behind a number that ends in 1, 2, 3, and behind all others (11, 12 and 13, too). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	TArray<FString> NumberEnds;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	FSD2MenuWindowLook RowsWindow;

	/** When all rows together are higher than this they can be moved, a step at a time; they begin at their end. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scrolling")
	int32 ScrollsAbove = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scrolling", meta=(ClampMin=1))
	int32 ScrollStep = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scrolling", meta=(ClampMin=1))
	int32 ScrollFrames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scrolling")
	FSD2MenuArrowsLook MoreArrows;
};

/** BELT RECORDS: whose the belts are and whose they were. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2BeltRecordsLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Belt records")
	FSD2SeasonProgramLook Program;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Belt records")
	FSD2BallColumnLook Column;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Belt records")
	TArray<FSD2BeltRecordsWord> Words;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Belt records")
	FSD2MenuPageMoves Moves;

	/** {0}: how often a champion has defended the title. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Belt records")
	FString Defences;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Belt records")
	FSD2BeltTitleLook Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Belt records")
	FSD2BeltListLook List;
};

// ---------------------------------------------------------------------------------------------- RANKINGS

/** What the balls of RANKINGS lead to. */
UENUM()
enum class ESD2RankingsEntry : uint8
{
	/** The balls go dark, and the rankings can be turned over. */
	Titles,
	/** The same, and a man can be taken out of a ranking and put into another one. */
	ReEnter,
	SaveAndExit
};

USTRUCT(BlueprintType)
struct PRJSD_API FSD2RankingsWord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Word")
	TObjectPtr<UTexture2D> Label;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Word")
	ESD2RankingsEntry Opens = ESD2RankingsEntry::Titles;
};

/** Two thin lines beside each other that shine. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MenuTwinLineLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line")
	FIntPoint Place = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line", meta=(ClampMin=1))
	int32 Width = 1;

	/** Where the second one is, seen from the first one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line")
	FIntPoint Second = FIntPoint::ZeroValue;

	/** At their brightest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line")
	FColor Colour = FColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line")
	int32 Depth = 0;
};

/** What is different on the page of a ranking of men and on that of the teams. The places are those of the first row. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2RankingsPageLook
{
	GENERATED_BODY()

	/** The number ends at its place, the names begin there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	FSD2MenuTextLook Number;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	FSD2MenuTextLook Name;

	/** Behind the name: seen from its place, and wider than it by its own width. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	FSD2MenuBarLook Backing;

	/** The second man of a team. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	FSD2MenuTextLook SecondName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	FSD2MenuBarLook SecondBacking;

	/** The rows are only seen in here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	FSD2MenuWindowLook Window;

	/** How high the lines of the frame are. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Frame")
	TArray<int32> LineHeights;

	/** There are more rows above or below. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Frame")
	FSD2MenuArrowsLook Arrows;
};

/** Why somebody can't be taken out of a ranking, or not be put into another one. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ReEnterRefusals
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Taking")
	FSD2MenuMessage IsChampion;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Taking")
	FSD2MenuMessage IsManager;

	/** A woman could only go to the men without a ranking, and there is no place left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Taking")
	FSD2MenuMessage OthersAreFull;

	/** Whoever has a manager has to be ranked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Putting")
	FSD2MenuMessage HasManager;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Putting")
	FSD2MenuMessage OnlyForWomen;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Putting")
	FSD2MenuMessage NotForMen;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Putting")
	FSD2MenuMessage TooHeavy;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Putting")
	FSD2MenuMessage TitleIsFull;
};

/** RE-ENTER: the cursor on the rows, and the man who is on his way to another ranking. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ReEnterLook
{
	GENERATED_BODY()

	/** The places are those of the first row. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cursor")
	FSD2MenuPictureLook Ball;

	/** It shines round the ball and pulses, the lines under the name with it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cursor")
	FSD2MenuPictureLook Glow;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cursor")
	FColor GlowColour = FColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cursor")
	FSD2MenuTwinLineLook Underline;

	/** So long the pulse takes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cursor", meta=(ClampMin=4))
	int32 PulseFrames = 4;

	/** With every step it leaves so many after-images of its glow on its way: how bright the newest one is, and what each loses a frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="After-images", meta=(ClampMin=0))
	int32 Images = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="After-images", meta=(ClampMin=0, ClampMax=255))
	int32 ImageBrightness = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="After-images", meta=(ClampMin=1, ClampMax=255))
	int32 ImageFade = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="After-images")
	int32 ImageDepth = 0;

	/** So long somebody has been taken this stands over his name, and its colour goes to and fro between these. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Man")
	FSD2MenuPictureLook Heading;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Man")
	FColor HeadingFrom = FColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Man")
	FColor HeadingTo = FColor::White;

	/** His name has its middle there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Man")
	FSD2MenuTextLook Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Man")
	FSD2ReEnterRefusals Refusals;
};

/** When what comes and goes, in frames. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2RankingsTimes
{
	GENERATED_BODY()

	/** Its name begins to fall and the balls come so long after the first page. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="In", meta=(ClampMin=1))
	int32 MenuComesAfter = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="In", meta=(ClampMin=1))
	int32 PromptsComeAfter = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="In", meta=(ClampMin=1))
	int32 PromptsInFrames = 1;

	/** The buttons count from here on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="In", meta=(ClampMin=1))
	int32 InFrames = 1;

	/** Seen from the button that leads out of it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Out", meta=(ClampMin=1))
	int32 PromptsOutFrames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Out", meta=(ClampMin=1))
	int32 MenuLeavesAfter = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Out", meta=(ClampMin=1))
	int32 OutFrames = 1;
};

/** RANKINGS: who comes after whom for every title, and RE-ENTER, which moves a man into another ranking. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2RankingsLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rankings")
	FSD2SeasonProgramLook Program;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rankings")
	FSD2RankingsTimes Times;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rankings")
	FSD2BallColumnLook Column;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rankings")
	TArray<FSD2RankingsWord> Words;

	/** The title has its middle there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	FSD2MenuTextLook Name;

	/** What the page of the men is called who have no ranking. It is left out when there is nobody on it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	FString Others;

	/** The champion's name ends there, and that of the second man of a team. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	FSD2MenuTextLook Champion;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	FSD2MenuTextLook SecondChampion;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	FSD2MenuWindowLook ChampionWindow;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	FSD2RankingsPageLook Men;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	FSD2RankingsPageLook Teams;

	/** Behind a number that ends in 1, 2, 3, and behind all others (11, 12 and 13, too). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	TArray<FString> NumberEnds;

	/** So many rows can be seen, so far apart; it takes so long to the next one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page", meta=(ClampMin=1))
	int32 Shown = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page", meta=(ClampMin=1))
	int32 Step = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page", meta=(ClampMin=1))
	int32 ScrollFrames = 1;

	/** Whenever a page stands still its lines come out of the dark, and this word over the champion's name with them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Frame")
	FSD2MenuTwinLineLook Line;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Frame")
	FSD2MenuPictureLook ChampionWord;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Frame")
	FColor ChampionWordColour = FColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Frame", meta=(ClampMin=1))
	int32 LightFrames = 1;

	/** To the ranking before it and the next one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Turning")
	FSD2MenuArrowsLook Arrows;

	/** The next page comes from so far to the side while this one goes as far to the other. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Turning")
	int32 TurnDistance = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Turning", meta=(ClampMin=1))
	int32 TurnFrames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Re-enter")
	FSD2ReEnterLook ReEnter;

	/** Out of it while something has been changed: shall it be lost? */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Re-enter")
	FSD2MenuMessage AskToLose;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Re-enter")
	FSD2MenuBoxLook Window;
};
