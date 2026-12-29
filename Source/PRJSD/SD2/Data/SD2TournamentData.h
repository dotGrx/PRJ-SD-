// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2/Data/SD2MenuLook.h"
#include "SD2TournamentData.generated.h"

class UTexture2D;
class USD2FontData;
class USD2TitleData;
class USD2WrestlerData;

// ---------------------------------------------------------------------------------------------- matches nobody plays

/** What a wrestler is worth in a match nobody plays. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2WrestlerWorth
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	TSoftObjectPtr<USD2WrestlerData> Wrestler;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	int32 Points = 0;

	/** What SD2 gives him: it looks his number up where it means his place (sd2.OriginalFaults). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	int32 OriginalPoints = 0;
};

/** What it is worth to hold a title. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2TitleWorth
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	TObjectPtr<USD2TitleData> Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	int32 Points = 0;
};

/** How a match ends that is skipped: whoever gets more points wins. Meanwhile the VS screen shows two gauges running down. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SkippedMatchRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points", meta=(TitleProperty="Wrestler"))
	TArray<FSD2WrestlerWorth> Wrestlers;

	/** For whoever is not in the list. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	int32 OtherWrestlers = 0;

	/** On top for every title he holds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points", meta=(TitleProperty="Title"))
	TArray<FSD2TitleWorth> Titles;

	/** On top for a champion; one less for every man who is ranked before somebody. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	int32 Ranked = 0;

	/** SD2 gives whoever is ranked this, and one more for every man before him (sd2.OriginalFaults). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	int32 OriginalRanked = 0;

	/** Luck: on top a random number below this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points", meta=(ClampMin=1))
	int32 Luck = 1;

	/** How long the gauges are (pixels), and what a hit takes off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gauges", meta=(ClampMin=1))
	int32 Gauge = 132;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gauges", meta=(ClampMin=1))
	int32 GaugeHit = 11;

	/** Every frame a number from 0 up is drawn, below this one... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gauges", meta=(ClampMin=1, ClampMax=256))
	int32 NumbersDrawn = 32;

	/** ...and the man on the place that has this number takes a hit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gauges")
	TArray<int32> PlaceNumbers;
};

/** The same for a Royal Rumble: whoever has nothing left makes room for the next one, until all have been there. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SkippedRumbleRules
{
	GENERATED_BODY()

	/** What a hit takes off, and what it takes off when only so many are still to come. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gauges", meta=(ClampMin=1))
	int32 GaugeHit = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gauges", meta=(ClampMin=1))
	int32 LastGaugeHit = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gauges", meta=(ClampMin=0))
	int32 LastMen = 0;

	/** Whenever one of them is out the others get so many hits back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gauges", meta=(ClampMin=0))
	int32 HitsBack = 0;
};

// ---------------------------------------------------------------------------------------------- the tree

/** A place of a tournament's tree on the screen: a plate, or the crown on top. The menus are 640 x 480. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2BracketNode
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Node")
	FIntPoint Place = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Node")
	TSoftObjectPtr<UTexture2D> Picture;

	/** Higher is further back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Node")
	int32 Depth = 30;
};

/** One man's way through the tree. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2BracketPath
{
	GENERATED_BODY()

	/** The nodes his tag stands on: before his first match, after his first win and so on. On the last one he has won it all. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Path")
	TArray<int32> Nodes;
};

/** The names, lines and tags around the tree. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2BracketLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	FIntPoint TitlePlace = FIntPoint(35, 38);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	TObjectPtr<USD2FontData> TitleFont;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	FColor TitleColour = FColor(128, 128, 128);

	/** The line under the title, right across the screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	int32 LineHeight = 71;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	FColor LineColour = FColor(210, 220, 97);

	/** Of this line and those under the names. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title", meta=(ClampMin=1))
	int32 LineThickness = 2;

	/** The men's names end here, the first one is this far down and the others are a step apart. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Names")
	FIntPoint NamesEnd = FIntPoint(306, 102);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Names")
	int32 NameStep = 40;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Names")
	TObjectPtr<USD2FontData> NameFont;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Names")
	FColor NameColour = FColor(255, 255, 255);

	/** Of a man who is out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Names")
	FColor NameColourOut = FColor(64, 64, 64);

	/** The lines under the names: how far below, and how much longer at both ends. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Names")
	int32 UnderlineBelow = 23;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Names")
	int32 UnderlineLonger = 8;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Names")
	FColor UnderlineColour = FColor(27, 168, 255);

	/** Of the two men whose match is next. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Names")
	FColor UnderlineColourNext = FColor(210, 220, 97);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Names")
	FColor UnderlineColourOut = FColor(14, 84, 128);

	/** The tags on the plates: who drives the man, and where on the plate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tags")
	TArray<TSoftObjectPtr<UTexture2D>> PlayerTags;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tags")
	FIntPoint PlayerTagPlace = FIntPoint(18, 7);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tags")
	TSoftObjectPtr<UTexture2D> ComputerTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tags")
	FIntPoint ComputerTagPlace = FIntPoint(10, 7);

	/** The menu: MATCH, SKIP and EXIT. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	TSoftObjectPtr<UTexture2D> MatchLabel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	TSoftObjectPtr<UTexture2D> SkipLabel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	TSoftObjectPtr<UTexture2D> ExitLabel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FIntPoint MenuPlace = FIntPoint(425, 45);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	int32 MenuStep = 60;

	/** What is asked when a player's own match is skipped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FSD2MenuMessage SkipQuestion;

	/** Everything flies in and out in so many frames (60 a second). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 FlyFrames = 30;

	/** At the end the title and its line fly up to here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times")
	int32 FliesUpTo = -50;

	/** The winner's tag moves on in so many frames across and as many up or down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 TagFrames = 15;

	/** The loser's tag and plates go dark in so many. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 FadeFrames = 30;
};

/** A tournament (TN_*): what its tree looks like and how the matches in it end that nobody plays. */
UCLASS(BlueprintType)
class PRJSD_API USD2TournamentData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	/** The name over the tree. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tree")
	FString Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tree")
	TArray<FSD2BracketNode> Nodes;

	/** One for every man from the top to the bottom: 2, 4, 8 or 16 of them. The first two meet in the first match, the next two in
	 *  the second one and so on, then the winners of the first two matches. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tree")
	TArray<FSD2BracketPath> Paths;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tree")
	FSD2BracketLook Look;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skipped Matches")
	FSD2SkippedMatchRules Skipped;

	int32 NumMen() const { return Paths.Num(); }
	/** the node a man's tag stands on after so many wins, null if there is none */
	const FSD2BracketNode* FindNode(int32 Man, int32 Wins) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
