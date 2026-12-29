// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2/Data/SD2FrontEndData.h"
#include "SD2/Data/SD2SeasonData.h"
#include "SD2/Data/SD2SeasonPagesData.h"
#include "SD2/Data/SD2TournamentData.h"
#include "SD2SeasonScreensData.generated.h"

class USD2MatchTypeData;
class USoundBase;

/** What a row or a word of the season's screens leads to. */
UENUM(BlueprintType)
enum class ESD2SeasonEntry : uint8
{
	/** The first menu: the season that has begun, a new one, or out to the main menu. */
	Continue,
	NewGame,
	/** SAVE DATA (FSD2SavesLook), a page of the OPTIONS. */
	Saves,
	MainMenu,
	/** The season's menu: this week's show, who plays, and so on. */
	Show,
	EnterPlayers,
	Status,
	BeltRecords,
	Rankings,
	FirstMenu,
	/** The card of a show: look through it, go on to the next match, hold it or skip it, end the show. */
	List,
	NextMatch,
	Match,
	Skip,
	EndOfShow,
};

/** A word beside a ball, and what it leads to. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonWord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Word")
	TObjectPtr<UTexture2D> Label;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Word")
	ESD2SeasonEntry Opens = ESD2SeasonEntry::Show;
};

/** How the date of a season is written. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonDateWords
{
	GENERATED_BODY()

	/** In the first year and in the later ones, with {Year}, {Month} and {Week}. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Date")
	FString FirstYear;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Date")
	FString LaterYears;

	/** January first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Date")
	TArray<FString> Months;

	/** Month and week count from 1 */
	FString Write(int32 Year, int32 Month, int32 Week) const;
};

/** A row of the season's first menu. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonRow
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	FString Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	ESD2SeasonEntry Opens = ESD2SeasonEntry::Continue;
};

/** The season's first menu: CONTINUE, NEW GAME, SAVE DATA, SAVE & EXIT. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonFirstMenuLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FString Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu", meta=(TitleProperty="Name"))
	TArray<FSD2SeasonRow> Rows;

	/** When a season has begun. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FSD2MenuTextLook Date;

	/** A new season would end the one that has begun. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question")
	FSD2MenuMessage AskToStartAnew;

	/** The menu is there again for so many frames when the answer was yes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Question", meta=(ClampMin=0))
	int32 AnsweredFrames = 0;
};

/** A row of ENTER PLAYERS. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonPlayersRow
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	FString Name;

	/** 0: nobody, the season goes by itself. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row", meta=(ClampMin=0, ClampMax=4))
	int32 Players = 0;
};

/** ENTER PLAYERS: how many play. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonPlayersLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FString Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu", meta=(TitleProperty="Name"))
	TArray<FSD2SeasonPlayersRow> Rows;
};

/** The players choose their men: the character select of the other matches, everybody at the same time. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonSelectLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Select")
	FSD2SelectLook Look;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Select")
	TObjectPtr<USoundBase> Music;

	/** Whom each of the four players starts on who has nobody yet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Select")
	TArray<TSoftObjectPtr<USD2WrestlerData>> FirstMen;

	/** What START and MAX show. Nobody can change it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Select", meta=(ClampMin=0, ClampMax=5))
	int32 StartSpecials = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Select", meta=(ClampMin=0, ClampMax=5))
	int32 MaxSpecials = 0;
};

/** The season's menu: MATCH, ENTER, STATUS, BELT RECORDS, RANKINGS, EXIT. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonMenuLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FSD2BallColumnLook Column;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu", meta=(TitleProperty="Opens"))
	TArray<FSD2SeasonWord> Words;

	/** Of the show that comes. It is not there while the words fly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FSD2MenuTextLook Date;
};

// ---------------------------------------------------------------------------------------------- a show and its card

/** A picture that is read from below, like the texts at the left edge of the card. It is always half transparent. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SidePictureLook
{
	GENERATED_BODY()

	/** Where it begins: its lower left corner on the screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Picture")
	FIntPoint Place = FIntPoint::ZeroValue;

	/** How long and how high it is as one reads it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Picture")
	FIntPoint Size = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Picture")
	FColor Colour = FColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Picture")
	int32 Depth = 0;
};

/** The picture of the show that begins. Picture and song are the show's (USD2SeasonData::Shows). */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ShowPictureLook
{
	GENERATED_BODY()

	/** Of the picture on the screen, and how much it is enlarged. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Picture")
	FIntPoint Middle = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Picture", meta=(ClampMin=1))
	int32 Scale = 1;

	/** Frames of black before it, of the picture itself, and of black after it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	int32 BlackBefore = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=1))
	int32 Frames = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	int32 BlackAfter = 0;

	/** So long after the picture has come the show's song begins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	int32 MusicAfter = 0;
};

/** What stands on its side at the left edge of the card: the show's name, year, month and week. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CardSideLook
{
	GENERATED_BODY()

	/** The show's name falls in letter by letter as the menus' names do (USD2FrontEndData::Background), and takes at least so long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Show")
	FSD2MenuTextLook Show;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Show", meta=(ClampMin=1))
	int32 ShowFrames = 1;

	/** The ones of the year; the tens stand further down, from the tenth year on. Behind them the word, and an S when there are several. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Date")
	FSD2MenuTextLook Year;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Date")
	int32 TensFrom = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Date")
	FString YearWord;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Date")
	int32 YearWordFrom = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Date")
	TObjectPtr<UTexture2D> SeveralYears;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Date")
	FSD2SidePictureLook SeveralYearsLook;

	/** January first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Date")
	TArray<TObjectPtr<UTexture2D>> Months;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Date")
	FSD2SidePictureLook Month;

	/** Which show of the month it is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Date")
	FSD2MenuTextLook Week;
};

/** Copies of something that go up the screen one after the other, for ever. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MenuStripLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Strip", meta=(ClampMin=1))
	int32 Copies = 1;

	/** From one copy to the next. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Strip", meta=(ClampMin=1))
	int32 Apart = 1;

	/** The first one begins here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Strip")
	int32 From = 0;

	/** So much a frame, as far as this; then a copy begins again there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Strip", meta=(ClampMin=1))
	int32 Speed = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Strip")
	int32 To = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Strip")
	int32 Again = 0;

	/** From this height on a copy takes the next one along. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Strip")
	int32 LeadsFrom = 0;
};

/** Beside it a strip runs up the screen that says which match is next. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CardStripLook : public FSD2MenuStripLook
{
	GENERATED_BODY()

	/** Its height on the screen changes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Strip")
	FSD2MenuTextLook Text;

	/** One for every match of a card. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Strip")
	TArray<FString> Texts;
};

/** The colours of a row of the card. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CardColours
{
	GENERATED_BODY()

	/** The names. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Colours")
	FColor Text = FColor::White;

	/** The number of the match, and what kind it is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Colours")
	FColor Head = FColor::White;

	/** The titles at stake, and DRAW. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Colours")
	FColor Belt = FColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Colours")
	FColor Manager = FColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Colours")
	FColor Referee = FColor::White;

	/** It glows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Colours")
	FColor Versus = FColor::White;

	/** Whose man he is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Colours")
	FColor Mark = FColor::White;

	/** WINNER and LOSER. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Colours")
	FColor Result = FColor::White;
};

/** Where the names of a row stand, and VS. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CardRowPlaces
{
	GENERATED_BODY()

	/** Of every place of the match: how far below the first name's place. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	TArray<int32> Names;

	/** From the top of the row; 0: this kind of match has no VS. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	int32 Versus = 0;
};

/** A row of the card for one kind of match. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CardRowLayout
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row", meta=(ClampMin=1))
	int32 Height = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	FSD2CardRowPlaces Places;

	/** When the first two men are partners; without names: the same. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	FSD2CardRowPlaces PlacesOfATeam;

	const FSD2CardRowPlaces& Get(bool bTeamFirst) const { return bTeamFirst && !PlacesOfATeam.Names.IsEmpty() ? PlacesOfATeam : Places; }
};

/** The rows of the card: the last match on top, the first one at the bottom. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CardRowsLook
{
	GENERATED_BODY()

	/** "1st MATCH" and so on, one for every match. Places are measured from the top of the row. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	TArray<FString> Numbers;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	FSD2MenuTextLook Number;

	/** What kind of match it is (USD2SeasonData). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	FSD2MenuTextLook Kind;

	/** Of the title at stake (USD2TitleData::SmallPicture), and how far the next one is from it when there are several. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	FIntPoint BeltPlace = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Row")
	int32 BeltStep = 0;

	/** The first name; the names are centred on it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Men")
	FSD2MenuTextLook Name;

	/** Only its place across the screen counts, the height is the layout's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Men")
	FSD2MenuPictureLook Versus;

	/** Beside the men of the players, before the match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Men")
	TArray<TObjectPtr<UTexture2D>> Marks;

	/** Measured down from the name. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Men")
	FIntPoint MarkPlace = FIntPoint::ZeroValue;

	/** Beside the men after the match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Results")
	TObjectPtr<UTexture2D> Winner;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Results")
	TObjectPtr<UTexture2D> Loser;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Results")
	int32 ResultLeft = 0;

	/** Beside VS, measured down from it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Results")
	TObjectPtr<UTexture2D> Draw;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Results")
	FIntPoint DrawPlace = FIntPoint::ZeroValue;

	/** Of a tournament's match whose men are not known yet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Men")
	FString Unknown;

	/** Of a match nobody has been chosen for (CREATE A P.P.V.). Empty: nothing is drawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Men")
	FString Nobody;

	/** Instead of the men of a Royal Rumble; below it stand only the players' men, afterwards only the winner. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Men")
	FString RumbleText;

	/** A Royal Rumble's row is so much higher for every player in it after the first one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Men")
	int32 HigherPerPlayer = 0;

	/** The row one is looking at, and all others. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Colours")
	FSD2CardColours Bright;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Colours")
	FSD2CardColours Dark;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layouts")
	TMap<ESD2CardLayout, FSD2CardRowLayout> Layouts;
};

/** The two lines above and below the row one is looking at. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CardLinesLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lines")
	int32 Left = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lines")
	int32 Width = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lines", meta=(ClampMin=1))
	int32 Thickness = 1;

	/** The lower one from the end of the row. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lines")
	int32 BelowRow = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lines")
	int32 Depth = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lines")
	FColor Colour = FColor::White;

	/** They light up whenever they appear: from so much of the colour (of 128), so much more a frame, up to so much. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lines", meta=(ClampMin=0, ClampMax=128))
	int32 BrightnessFrom = 128;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lines", meta=(ClampMin=0))
	float BrightnessGain = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lines", meta=(ClampMin=0, ClampMax=128))
	int32 BrightnessTo = 128;

	/** When the menu leaves they shrink towards opposite ends so much a frame for so many frames, and grow back with the next one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lines", meta=(ClampMin=0))
	int32 ShrinkSpeed = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lines", meta=(ClampMin=0))
	int32 ShrinkFrames = 0;
};

/** LIST: the buttons go through the rows. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CardListLook
{
	GENERATED_BODY()

	/** There are more rows that way. They glow and pulse. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List")
	FSD2MenuPictureLook ArrowUp;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List")
	FSD2MenuPictureLook ArrowDown;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List")
	FColor ArrowColour = FColor::White;

	/** How far the pulse goes on in a frame; it takes 256. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List")
	int32 ArrowSpeed = 0;

	/** Whenever a row is passed the arrow jumps: so far from its place, frame by frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List")
	TArray<int32> ArrowJump;

	/** The rows go so much a frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List", meta=(ClampMin=1))
	int32 Speed = 1;
};

/** The card of a show. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonCardLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Card")
	FSD2CardSideLook Side;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Card")
	FSD2CardStripLook Strip;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Card")
	FSD2CardRowsLook Rows;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Card")
	FSD2CardLinesLook Lines;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Card")
	FSD2CardListLook List;

	/** The menu: between two matches, for the match that comes, and after the last one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FSD2BallColumnLook Column;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu", meta=(TitleProperty="Opens"))
	TArray<FSD2SeasonWord> Words;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu", meta=(TitleProperty="Opens"))
	TArray<FSD2SeasonWord> MatchWords;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu", meta=(TitleProperty="Opens"))
	TArray<FSD2SeasonWord> LastWords;

	/** Before a match is skipped that a player's man is in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FSD2MenuMessage AskToSkip;

	/** The window it is asked in. The card goes on behind it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FSD2MenuBoxLook Window;

	/** The row one is looking at has its middle here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	int32 Middle = 240;

	/** A new card rolls up from here to its first match, so much a frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	int32 RollFrom = 480;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement", meta=(ClampMin=1))
	int32 RollSpeed = 1;

	/** NEXT MATCH: so much a frame to the match that comes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement", meta=(ClampMin=1))
	int32 NextMatchSpeed = 1;

	/** After the last match the card stays for so many frames, while its menu leaves. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement", meta=(ClampMin=1))
	int32 EndFrames = 1;

	/** When a scene comes the star closes over the card, and the globe is gone after so many frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement", meta=(ClampMin=0))
	int32 GlobeGoneAfter = 0;
};

/** The VS screen before a season's match. It looks like that of the other matches (USD2FrontEndData::Versus); this is what is different. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonVersusLook
{
	GENERATED_BODY()

	/** These have none, the match begins at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Versus")
	TArray<TSoftObjectPtr<USD2MatchTypeData>> WithoutScreen;

	/** RULES 1 and RULES 2 can only be looked at: all names are in this colour. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Versus")
	FColor RulesNameColour = FColor::White;

	/** The program it belongs to has these letters instead of the exhibition's (its spaces are wider). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Versus")
	TMap<TObjectPtr<USD2FontData>, TObjectPtr<USD2FontData>> Letters;

	/** Its menu is heard when it comes and leaves. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Versus")
	bool bMenuIsHeard = true;

	/** When these are skipped the gauges run until only one man has something left; the others end with the first empty one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skipped Matches")
	TArray<TSoftObjectPtr<USD2MatchTypeData>> UntilOneIsLeft;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skipped Matches")
	FSD2SkippedRumbleRules Rumble;

	/** Cross ends the screen of a skipped match, but only in the first frames after WINNER has lit up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skipped Matches", meta=(ClampMin=0))
	int32 CrossFrames = 0;
};

/** The tree of the tournament, before its first match and after each one. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonTournamentLook
{
	GENERATED_BODY()

	/** Its tree, its looks, and how the gauges of a skipped match run down: those of all the season's matches do. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tournament")
	TSoftObjectPtr<USD2TournamentData> Tournament;

	/** The players' tags in the season. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tournament")
	TArray<TSoftObjectPtr<UTexture2D>> PlayerTags;
};

/**
 *  What the screens of the season look like and say (DA_SD2_SeasonScreens): its menus, STATUS, the card of a show, BELT RECORDS and
 *  RANKINGS (SmackDown! 2's EXE/0002, 0004 and 0005; RE/season_screens_findings.md). Balls, windows, background and sounds are the front
 *  end's (USD2FrontEndData), which also names this one: it is only loaded when SEASON is chosen. What the season is made of is no part of
 *  it (USD2SeasonData). Exported by RE/tools/ue_season_screens.py.
 */
UCLASS(BlueprintType)
class PRJSD_API USD2SeasonScreensData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	/** Written up the left side of every menu. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Season")
	FString Name;

	/** The song of its menus, and that of the VS screen before a match. The shows have songs of their own (USD2SeasonData). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Songs")
	TObjectPtr<USoundBase> Music;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Songs")
	TObjectPtr<USoundBase> VersusMusic;

	/** How far the pulse of the background is when the season begins, in frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Season", meta=(ClampMin=0, ClampMax=255))
	int32 PulseAhead = 0;

	/** A song that ends fades for so many frames, and everything stands still meanwhile. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Songs", meta=(ClampMin=0))
	int32 FadeFrames = 0;

	/** Pictures that glow when they are drawn as glowing, besides those of the front end. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Season")
	TArray<TObjectPtr<UTexture2D>> Glowing;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Season")
	FSD2SeasonDateWords Date;

	/** The first menu and ENTER PLAYERS, and the ball that shoots through their titles. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus")
	FSD2ListLook List;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus")
	FSD2MenuShotLook Shot;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus")
	FSD2SeasonFirstMenuLook FirstMenu;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus")
	FSD2SeasonPlayersLook EnterPlayers;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus")
	FSD2SeasonSelectLook Select;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus")
	FSD2SeasonMenuLook Menu;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus")
	FSD2StatusLook Status;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus")
	FSD2BeltRecordsLook BeltRecords;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus")
	FSD2RankingsLook Rankings;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Show")
	FSD2ShowPictureLook ShowPicture;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Show")
	FSD2SeasonCardLook Card;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Show")
	FSD2SeasonVersusLook Versus;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Show")
	FSD2SeasonTournamentLook Bracket;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
