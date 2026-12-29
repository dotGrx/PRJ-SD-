// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2/Data/SD2MenuLook.h"
#include "SD2/Data/SD2NameEntryData.h"
#include "SD2/Data/SD2SeasonPagesData.h"
#include "SD2TeamScreensData.generated.h"

class USoundBase;

/** What a word of the menus of CREATE A STABLE and CREATE A MANAGER leads to. */
UENUM(BlueprintType)
enum class ESD2TeamEntry : uint8
{
	/** The first menus: through the list, a new one, the ready-made ones, change one, out. */
	List,
	New,
	ReadyMade,
	Edit,
	SaveAndExit,
	/** What a stable has. */
	Name,
	Members,
	Entrance,
	Movies,
	Moves,
	BreakUp,
	/** One of the places for its members; they are counted from the first word on. */
	Place,
	/** BREAK UP: somebody, or everybody. */
	One,
	Everybody,
	/** The two of a pair. */
	Wrestler,
	Manager,
	Decision,
	Exit,
};

/** A word beside a ball. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2TeamWord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Word")
	TObjectPtr<UTexture2D> Label;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Word")
	ESD2TeamEntry Opens = ESD2TeamEntry::Decision;
};

/** The words of every page. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2TeamMenus
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stables", meta=(TitleProperty="Opens"))
	TArray<FSD2TeamWord> Stables;

	/** A new stable, one that is changed, and what ENTRANCE puts in their place. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stables", meta=(TitleProperty="Opens"))
	TArray<FSD2TeamWord> NewStable;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stables", meta=(TitleProperty="Opens"))
	TArray<FSD2TeamWord> OldStable;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stables", meta=(TitleProperty="Opens"))
	TArray<FSD2TeamWord> Entrance;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stables", meta=(TitleProperty="Opens"))
	TArray<FSD2TeamWord> Members;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stables", meta=(TitleProperty="Opens"))
	TArray<FSD2TeamWord> BreakUp;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Managers", meta=(TitleProperty="Opens"))
	TArray<FSD2TeamWord> Managers;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Managers", meta=(TitleProperty="Opens"))
	TArray<FSD2TeamWord> NewPair;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Managers", meta=(TitleProperty="Opens"))
	TArray<FSD2TeamWord> OldPair;

	/** Beside a list out of which something is taken: only DECISION. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lists", meta=(TitleProperty="Opens"))
	TArray<FSD2TeamWord> Taken;
};

/** The headings of the pages. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2TeamHeadings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stables")
	FString Stables;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stables")
	FString ReadyMade;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stables")
	FString Members;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stables")
	FString Movies;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stables")
	FString Moves;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stables")
	FString BreakUp;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Managers")
	FString Managers;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Managers")
	FString Wrestler;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Managers")
	FString Manager;

	/** Stables and pairs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Both")
	FString New;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Both")
	FString Choose;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Both")
	FString Edit;
};

/** What the pages say and ask. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2TeamMessages
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Messages")
	FSD2MenuBoxLook Window;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stables")
	FSD2MenuMessage TooFewMembers;

	/** All of its members are together in another one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stables")
	FSD2MenuMessage InAnotherStable;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stables")
	FSD2MenuMessage NameIsUsed;

	/** The same for the ready-made ones. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stables")
	FSD2MenuMessage Exists;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stables")
	FSD2MenuMessage ItsNameIsUsed;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stables")
	FSD2MenuMessage AskToDelete;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Managers")
	FSD2MenuMessage NoWrestler;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Managers")
	FSD2MenuMessage NoManager;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Managers")
	FSD2MenuMessage HasAManager;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Managers")
	FSD2MenuMessage ManagesAnother;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Managers")
	FSD2MenuMessage AskToBreakUp;
};

/** What all pages have: a heading, a column of balls, and something that comes from below. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2TeamPageLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FSD2BallColumnLook Column;

	/** A word that leads nowhere at the moment: the cursor passes over it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FColor NowhereColour = FColor(32, 32, 32);

	/** A place that nobody has taken. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FColor EmptyColour = FColor::Red;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Heading")
	FSD2MenuTextLook Heading;

	/** It comes in from the left and goes on to the right, up to here; with the way back it goes back to the left, so far outside. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Heading")
	int32 HeadingTo = 640;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Heading")
	int32 HeadingOutside = 0;

	/** What comes from below: from here, and to there when it leaves. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	int32 From = 480;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Page")
	int32 To = 480;

	/** So long all of it moves, so long it is until there are buttons, and until the next page comes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 MoveFrames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 InFrames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 OutFrames = 1;
};

/** The name of a stable between two lines. All places are counted from its own. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2StableNameLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name")
	FSD2MenuTextLook Name;

	/** From its first line to the second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name")
	int32 LineStep = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Name")
	TArray<FSD2MenuBarLook> Lines;
};

/** A stable with all it has. All places are counted from its own. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2StableLook
{
	GENERATED_BODY()

	/** Its number, and what stands before it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stable")
	FSD2MenuTextLook Number;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stable")
	FString NumberSign;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stable")
	FSD2StableNameLook Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stable")
	FSD2MenuTextLook Member;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stable")
	int32 MemberStep = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entrance")
	FSD2MenuTextLook Movie;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entrance")
	FSD2MenuPictureLook MovieSign;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entrance")
	FSD2MenuTextLook Moves;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entrance")
	FSD2MenuPictureLook MovesSign;

	/** A ready-made one whose men are not there yet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Unknown")
	FString UnknownName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Unknown")
	FColor UnknownColour = FColor(128, 128, 128);
};

/** One stable after the other, or some pairs under each other: what is on the list's way through the window. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2TeamListLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List")
	FIntPoint Place = FIntPoint::ZeroValue;

	/** From one to the next. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List", meta=(ClampMin=1))
	int32 Step = 1;

	/** So many can be seen at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List", meta=(ClampMin=1))
	int32 Shown = 1;

	/** So long it takes to the next one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List", meta=(ClampMin=1))
	int32 ScrollFrames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List")
	FSD2MenuWindowLook Window;

	/** Its page takes it to its place from here (below the screen). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List")
	int32 ComesFrom = 480;

	/** Both are there while it moves, whatever comes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List")
	bool bBothArrowsMeanwhile = false;

	/** Their places are counted from the list's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List")
	FSD2MenuArrowsLook Arrows;
};

/** A list out of which something is taken: a ball stands before the row, a line under it. The places of what a row has are counted from its own. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2TeamChoiceLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List")
	FSD2TeamListLook List;

	/** The other rows are only so bright (128 = as bright as the one the ball is on). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows", meta=(ClampMin=0, ClampMax=128))
	int32 OthersLight = 128;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	FSD2MenuTextLook Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows", meta=(MayBeEmpty))
	FSD2MenuPictureLook RowBall;

	/** Beside who has already been taken here. None: the list has no such mark. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows", meta=(MayBeEmpty))
	FSD2MenuPictureLook Mark;

	/** Who belongs to somebody else already, or what isn't in a new game from the start. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rows")
	FColor SpecialColour = FColor::Red;

	/** The ball and its glow; their places are those of their middles. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cursor")
	FSD2MenuPictureLook Ball;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cursor")
	FSD2MenuPictureLook Glow;

	/** The ball is so bright while the menu has the buttons. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cursor")
	FColor DarkBallColour = FColor(64, 64, 64);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cursor")
	FSD2MenuBarLook Underline;

	/** How fast the glow and the line pulse (256 = once a frame), and how long the ball takes to the next row. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cursor", meta=(ClampMin=0, ClampMax=255))
	int32 PulseSpeed = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cursor", meta=(ClampMin=1))
	int32 BallFrames = 1;

	/** The ball isn't cut off at the edge of the list's window. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cursor")
	bool bBallOverTheEdge = false;

	/** Its page takes all of it to its place in one piece; otherwise the line, the glow (and the ball in the middle of it) and the rows come and go on ways of their own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cursor")
	bool bInOnePiece = false;
};

/** Somebody and his manager. All places are counted from its own. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2PairLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pair")
	FSD2MenuTextLook Number;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pair")
	FString NumberSign;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pair")
	FSD2MenuTextLook Wrestler;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pair")
	FSD2MenuTextLook With;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pair")
	FString WithSign;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pair")
	FSD2MenuTextLook Manager;
};

/** Where things are on the pages. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2TeamPlaces
{
	GENERATED_BODY()

	/** A stable that is made or changed, and only its name where something of it is chosen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places")
	FIntPoint Stable = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places")
	FIntPoint StableName = FIntPoint::ZeroValue;

	/** The same for a pair. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places")
	FIntPoint Pair = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places")
	FIntPoint PairAboveAList = FIntPoint::ZeroValue;
};

/**
 *  CREATE A STABLE and CREATE A MANAGER (EXE/0009, RE/stable_manager_findings.md): what their pages look like, what they say and how long it takes. What there is to choose from is
 *  the game's (USD2TeamLibrary). Places are in pixels of 640 x 480, times in frames, 60 a second.
 */
UCLASS(BlueprintType)
class PRJSD_API USD2TeamScreensData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	/** The names of the two, they fall down the left side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Program")
	FString StablesName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Program")
	FString ManagersName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Program")
	FSD2MenuBackgroundLook Background;

	/** So far its background's pulse is when it begins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Program", meta=(ClampMin=0))
	int32 PulseAhead = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Program")
	TObjectPtr<USoundBase> Music;

	/** So long its song fades when it is over. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Program", meta=(ClampMin=0))
	int32 FadeFrames = 0;

	/** So long the star opens over it, and closes over it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Program", meta=(ClampMin=1))
	int32 StarInFrames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Program", meta=(ClampMin=1))
	int32 StarOutFrames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pages")
	FSD2TeamMenus Menus;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pages")
	FSD2TeamHeadings Headings;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pages")
	FSD2TeamPageLook Page;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pages")
	FSD2TeamPlaces Places;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pages")
	FSD2TeamMessages Messages;

	/** ENTER A NAME, for two lines. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pages")
	FSD2NameEntryLook NameEntry;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stables")
	FSD2StableLook Stable;

	/** Its name above the lists out of which something is taken for it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stables")
	FSD2StableNameLook StableName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stables")
	FSD2TeamListLook StableList;

	/** The people, whom a stable or a pair can get. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Choices")
	FSD2TeamChoiceLook People;

	/** Movies and entrances. One that waits for somebody is called like this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Choices")
	FSD2TeamChoiceLook EntranceParts;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Choices")
	FString LockedName;

	/** BREAK UP: who has to go. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Choices")
	FSD2TeamChoiceLook LeavingMembers;

	/** A pair in a list, and on a page of its own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Managers")
	FSD2PairLook PairInAList;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Managers")
	FSD2PairLook Pair;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Managers")
	FSD2TeamListLook PairList;

	/** The pairs, one of which is to be changed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Managers")
	FSD2TeamChoiceLook PairsToChoose;

	/** Its pictures that are added to what is behind them when they are drawn so; those the front end has itself are there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pictures")
	TArray<TObjectPtr<UTexture2D>> Glowing;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
