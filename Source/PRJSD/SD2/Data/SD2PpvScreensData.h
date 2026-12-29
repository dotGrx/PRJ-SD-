// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2/Data/SD2FrontEndData.h"
#include "SD2/Data/SD2NameEntryData.h"
#include "SD2/Data/SD2SeasonPagesData.h"
#include "SD2/Data/SD2SeasonScreensData.h"
#include "SD2PpvScreensData.generated.h"

class USD2MatchMenu;
class USoundBase;

/** What a row or a word of the P.P.V.'s screens leads to. */
UENUM(BlueprintType)
enum class ESD2PpvEntry : uint8
{
	/** The first menu: a new P.P.V., AUDIENCE RANKING, or out to the main menu. */
	Create,
	Rankings,
	MainMenu,
	/** While it is made: matches without men, its name, the list of matches, DECISION, and back to the first menu. */
	ClearAll,
	Rename,
	MakeMatches,
	Decision,
	Exit,
	/** While it is held: the list of matches, on to the next one, that match or its result at once, and out when all are over. */
	List,
	NextMatch,
	Match,
	Skip,
	EndOfShow,
	/** AUDIENCE RANKING: the best P.P.V.s and the best matches. */
	BestShows,
	BestMatches,
};

/** A row of the first menu. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2PpvRow
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	FString Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	ESD2PpvEntry Opens = ESD2PpvEntry::Create;
};

/** A word beside a ball. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2PpvWord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Word")
	TObjectPtr<UTexture2D> Label;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Word")
	ESD2PpvEntry Opens = ESD2PpvEntry::ClearAll;
};

/** The first menu: CREATE A P.P.V., AUDIENCE RANKING, SAVE & EXIT. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2PpvMenuLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu", meta=(TitleProperty="Name"))
	TArray<FSD2PpvRow> Rows;

	/** Its heading is the name of the whole thing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FSD2ListLook List;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FSD2MenuShotLook Shot;

	/** That name falls down the left side; so long it has the screen for itself before the rows come. They are at rest when its last letter has landed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu", meta=(ClampMin=0))
	int32 NameFrames = 0;
};

/** The card of the P.P.V.: its menus, and what is different while it is made. Otherwise it looks like that of a season's show (USD2SeasonScreensData::Card). */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2PpvCardLook
{
	GENERATED_BODY()

	/** The menu while it is made. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus", meta=(TitleProperty="Opens"))
	TArray<FSD2PpvWord> Making;

	/** The menus while it is held: before the next match, at it, and after the last one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus", meta=(TitleProperty="Opens"))
	TArray<FSD2PpvWord> Held;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus", meta=(TitleProperty="Opens"))
	TArray<FSD2PpvWord> AtTheMatch;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus", meta=(TitleProperty="Opens"))
	TArray<FSD2PpvWord> AtTheEnd;

	/** The menu beside what the audience thought. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus", meta=(TitleProperty="Opens"))
	TArray<FSD2PpvWord> Rated;

	/** The matches: those of the season's card in this screen's letters. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Matches")
	FSD2CardRowsLook Rows;

	/** Goes up beside the matches where a show has the next match. It has the places of that strip, and this look. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Making")
	TObjectPtr<UTexture2D> Strip;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Making")
	FSD2SidePictureLook StripLook;

	/** MAKE MATCHES: the buttons go through the matches. The row one is looking at, the others, the lines and the arrows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Making")
	FSD2CardColours Bright;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Making")
	FSD2CardColours Dark;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Making")
	FColor LineColour = FColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Making")
	FColor ArrowColour = FColor::White;

	/** So many letters its name has at most. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Making", meta=(ClampMin=1))
	int32 NameLetters = 12;

	/** CLEAR ALL: the rows fall, so much a frame, until the uppermost one is here. Then the empty ones come. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Making", meta=(ClampMin=1))
	int32 FallSpeed = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Making")
	int32 FallTo = 480;

	/** Behind these windows the menu is dark. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Questions")
	FSD2MenuBoxLook Window;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Questions")
	FSD2MenuMessage AskToClear;

	/** DECISION, but there are matches without men. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Questions")
	FSD2MenuMessage SayIncomplete;

	/** EXIT, while it is made and while it is on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Questions")
	FSD2MenuMessage AskToLose;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Questions")
	FSD2MenuMessage AskToCancel;

	/** SKIP, but there is a player's man in the match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Questions")
	FSD2MenuMessage AskToSkip;

	/** The menu of a P.P.V. that is made has the buttons after so many frames when it comes back; and so long after a menu has begun to leave, another screen comes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 InFrames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 OutFrames = 1;
};

/** A word on the graph. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2PpvGraphWord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Word")
	FString Text;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Word")
	FSD2MenuTextLook Look;
};

/** A rating in big letters: "12.3 %". Its digits have places of their own, a first one that is 0 is left out. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2PpvGraphNumber
{
	GENERATED_BODY()

	/** The place is that of the first digit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Number")
	FSD2MenuTextLook Look;

	/** How far from it the others are, and the point and "%". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Number")
	int32 Ones = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Number")
	int32 Point = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Number")
	int32 Tenths = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Number")
	int32 Percent = 0;
};

/** What the audience thought of the matches, when all of them are over: a line that grows from match to match (cppvgraph, 0x800c5d04 .. 0x800c6788). */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2PpvGraphLook
{
	GENERATED_BODY()

	/** The name of the P.P.V.; its place is the middle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	FSD2MenuTextLook Name;

	/** Below it the match it is about: so far down. While the line grows there are two bars round it, the lower one so far below the end of the row; then lines. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	int32 RowTop = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	FSD2MenuBarLook RowBar;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	int32 BarBelow = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	int32 LinesTop = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	int32 LinesBelow = 0;

	/** At the end one can look at every match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	FSD2MenuArrowsLook Arrows;

	/** The axes and what stands beside them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Axes")
	TArray<FSD2MenuBarLook> Bars;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Axes", meta=(TitleProperty="Text"))
	TArray<FSD2PpvGraphWord> Words;

	/** The rating of the match, and that of all matches so far. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Numbers")
	FSD2PpvGraphNumber Rating;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Numbers")
	FSD2PpvGraphNumber Average;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Numbers")
	FSD2MenuPictureLook AverageWord;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Numbers")
	FColor AverageColour = FColor(128, 128, 128);

	/** The line: where nothing has been held yet and nobody has seen anything, how far it is from match to match, and how high Most is (in tenths of a percent). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line")
	FIntPoint Origin = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line", meta=(ClampMin=1))
	int32 MatchStep = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line", meta=(ClampMin=1))
	int32 Height = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line", meta=(ClampMin=1))
	int32 Most = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line")
	FColor LineColour = FColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line", meta=(ClampMin=1))
	int32 LineThickness = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line")
	int32 LineDepth = 0;

	/** At the end of a match's piece of it, from there. What glows is on the match one looks at. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line")
	FSD2MenuPictureLook Ball;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line")
	FSD2MenuPictureLook Glow;

	/** NEW RECORD: over the match, over the average. They glow like the match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Record")
	FSD2MenuPictureLook MatchRecord;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Record")
	FSD2MenuPictureLook ShowRecord;

	/** The glow gets lighter for so many frames, every frame so much, and then darker. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Record", meta=(ClampMin=1))
	int32 GlowFrames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Record")
	int32 GlowFrom = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Record")
	int32 GlowStep = 0;

	/** It begins after so long; the song fades for so long and this is heard once. When the line is there the song begins again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	int32 WaitFrames = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times")
	TObjectPtr<USoundBase> Jingle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	int32 FadeFrames = 0;

	/** So long the piece of a match grows, and so long it stands then. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 GrowFrames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 StandFrames = 1;
};

/** A picture that stands on its side. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2PpvSidePicture
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Picture")
	TObjectPtr<UTexture2D> Picture;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Picture")
	FSD2SidePictureLook Look;
};

/** What a row of one of the two lists has. Places are measured from the top of the row. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2AudienceRowLook
{
	GENERATED_BODY()

	/** "1 ST": which place it has. The first one has a colour of its own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	FSD2MenuTextLook Number;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	FColor FirstColour = FColor::White;

	/** The name of the P.P.V.: its place is its middle, or its end. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	FSD2MenuTextLook Show;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	bool bShowEndsThere = false;

	/** It ends at its place. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	FSD2MenuTextLook Rating;

	/** What goes up beside the rows, measured from the height of a copy. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Strip")
	TArray<FSD2PpvSidePicture> Strip;
};

/** AUDIENCE RANKING: the best P.P.V.s and the best matches (audrank, 0x800c8060 .. 0x800cab00). */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2AudienceRankingLook
{
	GENERATED_BODY()

	/** It falls up the left side where all names of the menus are, or like this when a list comes; so long it takes at least. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name")
	FString Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name")
	FSD2MenuTextLook ListName;

	/** What has fallen has this colour. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name")
	FColor NameColour = FColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name", meta=(ClampMin=1))
	int32 NameFrames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FSD2BallColumnLook Column;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu", meta=(TitleProperty="Opens"))
	TArray<FSD2PpvWord> Words;

	/** The rows: the one that is looked at is in the middle, so far they go in a frame; so fast a list comes from above and leaves, until it is as far as this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lists")
	int32 Middle = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lists", meta=(ClampMin=1))
	int32 Speed = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lists", meta=(ClampMin=1))
	int32 RollSpeed = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lists")
	int32 GoneAt = 0;

	/** Above every row, and below the last one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lists")
	FSD2MenuBarLook Line;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lists")
	FSD2MenuArrowsLook Arrows;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lists")
	FSD2MenuStripLook Strip;

	/** One for every place. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lists")
	TArray<FString> Numbers;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lists")
	FSD2AudienceRowLook Shows;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lists", meta=(ClampMin=1))
	int32 ShowHeight = 1;

	/** ...and the match itself as on a card, below that. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lists")
	FSD2AudienceRowLook Matches;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lists")
	FSD2CardRowsLook MatchRows;

	/** So long it takes until the first menu is there again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu", meta=(ClampMin=1))
	int32 OutFrames = 1;
};

/**
 *  What the screens of CREATE A P.P.V. look like and say (DA_SD2_PpvScreens; SmackDown! 2's EXE/0003, RE/ppv_findings.md): its first menu, the card that is
 *  made, the name, the audience's rating and AUDIENCE RANKING. Balls, windows, background and sounds are the front end's (USD2FrontEndData), the card is the
 *  season's (USD2SeasonScreensData). Rules and ratings are no part of it (USD2PpvData). Exported by RE/tools/ue_ppv_screens.py.
 */
UCLASS(BlueprintType)
class PRJSD_API USD2PpvScreensData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	/** The heading of the first menu; written up the left side of it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="P.P.V.")
	FString Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="P.P.V.")
	FSD2MenuBackgroundLook Background;

	/** How far the pulse of its background is when the P.P.V. begins, in frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="P.P.V.")
	int32 PulseAhead = 0;

	/** Of all its screens, and of the menus of the exhibition when a match is made there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Songs")
	TObjectPtr<USoundBase> Music;

	/** So long it fades when the P.P.V. is left for the main menu, in frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Songs", meta=(ClampMin=0))
	int32 FadeFrames = 0;

	/** Pictures that glow when they are drawn as glowing, besides those of the front end and of the season. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="P.P.V.")
	TArray<TObjectPtr<UTexture2D>> Glowing;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens")
	FSD2PpvMenuLook Menu;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens")
	FSD2PpvCardLook Card;

	/** NAME on the card's menu. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens")
	FSD2NameEntryLook NameEntry;

	/** At the end of it: what the audience thought. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens")
	FSD2PpvGraphLook Graph;

	/** The best ones. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens")
	FSD2AudienceRankingLook Ranking;

	/** The VS screen of a match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Screens")
	FSD2SeasonVersusLook Versus;

	/** Where a match is made for it: this menu of the exhibition and what lies behind it, with the name of the P.P.V. along the side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match maker")
	TObjectPtr<USD2MatchMenu> MakerMenu;

	/** Of that menu, instead of the usual one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match maker")
	FColor MakerArrowColour = FColor::White;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
