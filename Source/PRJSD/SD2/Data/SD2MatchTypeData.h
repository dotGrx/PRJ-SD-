// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2/Match/SD2MatchRules.h"
#include "SD2MatchTypeData.generated.h"

class UTexture2D;
class USD2ArenaData;
class USD2MatchFeature;
class USD2WrestlerData;
class USD2MatchMenu;

// ---------------------------------------------------------------------------------------------- who takes part

/** Who plays a man. */
UENUM(BlueprintType)
enum class ESD2SeatDriver : uint8
{
	/** The seat stays empty. */
	Empty,
	Player1,
	Player2,
	Player3,
	Player4,
	Computer,
};

USTRUCT(BlueprintType)
struct PRJSD_API FSD2LineUpSeat
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Seat")
	ESD2SeatDriver Driver = ESD2SeatDriver::Empty;

	/** Men with the same number are on the same side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Seat")
	int32 Team = 0;

	bool IsFilled() const { return Driver != ESD2SeatDriver::Empty; }
	bool IsComputer() const { return Driver == ESD2SeatDriver::Computer; }
	/** the pad that drives him (0 = player 1), -1 = the computer or nobody */
	int32 GetPad() const { return IsFilled() && !IsComputer() ? int32(Driver) - int32(ESD2SeatDriver::Player1) : -1; }
};

/** One line of the player list: 1P vs COM, 1P vs 2P, ... */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2LineUp
{
	GENERATED_BODY()

	/** The places of the match, in order. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line-up", meta=(TitleProperty="Driver"))
	TArray<FSD2LineUpSeat> Seats;

	int32 NumFilled() const;
	bool IsAllComputer() const;
	/** how many pads it needs (the highest player's number) */
	int32 NumPads() const;
};

/** The words the menus tell the lines of a line-up with. {0} is a number. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2LineUpWords
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Words")
	FString Player;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Words")
	FString Computer;

	/** Between two sides, and between two men of one side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Words")
	FString Against;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Words")
	FString Partner;

	/** Where the seats are entries (KING OF THE RING): the computer has them all, one player enters, several do. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Words")
	FString NobodyEnters;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Words")
	FString OneEnters;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Words")
	FString SeveralEnter;
};

/**
 *  Who can take part in a match (PL_*): the lines of the player list. Everything the menus show of it, the labels and the
 *  number of panels on the select screen, follows from the seats.
 */
UCLASS(BlueprintType)
class PRJSD_API USD2LineUpData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	/** What the man on each seat does. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line-up")
	TArray<ESD2MatchRole> Roles;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line-up")
	TArray<FSD2LineUp> Lines;

	/** The seats are entries of a tournament or a rumble, not the men of one match: "ENTER 2 PLAYERS". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line-up")
	bool bEntries = false;

	/** The right half of the labels starts behind the left half of this line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line-up", meta=(ClampMin=0))
	int32 LabelColumnLine = 0;

	ESD2MatchRole GetRole(int32 Seat) const { return Roles.IsValidIndex(Seat) ? Roles[Seat] : ESD2MatchRole::Wrestler; }

	/** the line's two labels: who drives whom */
	void MakeLabels(int32 Line, const FSD2LineUpWords& Words, FString& OutLeft, FString& OutRight) const;
};

// ---------------------------------------------------------------------------------------------- where they stand

USTRUCT(BlueprintType)
struct PRJSD_API FSD2StartSpot
{
	GENERATED_BODY()

	/** Position from the centre of the ring (PS1 units: the ropes are at 2600). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spot")
	int32 X = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spot")
	int32 Z = 0;

	/** Where he looks: 0 = away from the camera, 90 = to the left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spot", meta=(Units="deg"))
	float Facing = 0.0f;

	/** Only for a man with this role... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spot")
	ESD2MatchRole Role = ESD2MatchRole::Wrestler;

	/** ...of this team. -1: any team. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spot", meta=(ClampMin=-1))
	int32 Team = -1;

	/** the facing as the game keeps it: 4096 to the turn */
	int32 GetFacing() const { return FMath::RoundToInt(Facing * 4096.0f / 360.0f) & 0xFFF; }
};

/** Where everybody stands at the bell (SF_*): in the order of the places, each man takes the first free spot meant for him. */
UCLASS(BlueprintType)
class PRJSD_API USD2StartFormation : public USD2DataAsset
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Start", meta=(TitleProperty="Role"))
	TArray<FSD2StartSpot> Spots;

	/** the spot of each man, null for one there is no spot for */
	TArray<const FSD2StartSpot*> Assign(TConstArrayView<ESD2MatchRole> Roles, TConstArrayView<int32> Teams) const;
};

// ---------------------------------------------------------------------------------------------- the match

/** Can the players change a rule on the RULES screens? */
UENUM(BlueprintType)
enum class ESD2RuleOption : uint8
{
	/** Yes; it starts as the options say. */
	PlayersChoice,
	AlwaysOn,
	AlwaysOff,
};

/** What the players can change about a match on the RULES screens. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2RuleOptions
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Options")
	ESD2RuleOption KnockOuts = ESD2RuleOption::PlayersChoice;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Options")
	ESD2RuleOption Submissions = ESD2RuleOption::PlayersChoice;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Options")
	ESD2RuleOption RopeBreaks = ESD2RuleOption::PlayersChoice;

	/** RING OUT: the ring can be left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Options")
	ESD2RuleOption LeavingTheRing = ESD2RuleOption::PlayersChoice;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Options")
	ESD2RuleOption RingOutCount = ESD2RuleOption::PlayersChoice;

	/** INTERFERENCE: friends of the wrestlers may run in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Options")
	ESD2RuleOption RunIns = ESD2RuleOption::PlayersChoice;

	/** DISQUALIFICATION: fouls end the match. Off where everything is allowed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Options")
	ESD2RuleOption Disqualification = ESD2RuleOption::AlwaysOff;

	/** The match always has the length its rules say. Off: the players choose it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Options")
	bool bFixedLength = false;

	/** The match needs an end: this long if the players choose no limit. 0 = it may have none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Options", meta=(ClampMin=0, Units="min"))
	int32 MinutesForNoLimit = 0;
};

/** The arenas a match can be held in. */
UENUM(BlueprintType)
enum class ESD2ArenaChoice : uint8
{
	/** Those with a ring. */
	WithRing,
	/** All of them, backstage too. */
	All,
};

/** The titles a match can be about. */
UENUM(BlueprintType)
enum class ESD2TitleStakes : uint8
{
	None,
	/** The titles of the single wrestlers: one of them holds it and his opponent is the first contender, or all are champions. */
	Singles,
	/** The same, but it takes a contender: champions among themselves do not wrestle for all their titles. */
	SinglesWithContender,
	TagTeam,
	/** One title is always on the line (TitleOnTheLine). */
	Always,
};

/** What the select screen asks after the wrestler. */
UENUM(BlueprintType)
enum class ESD2SelectStep : uint8
{
	/** START and MAX: the SmackDown! specials he starts with and can store. */
	Specials,
	/** Nothing: everybody gets the match's own StartSpecials and MaxSpecials. */
	Nothing,
	/** The number he comes in with (the match needs a rumble). The specials are the match's own. */
	EntryNumber,
};

/** How the VS screen shows the men. */
UENUM(BlueprintType)
enum class ESD2VsLayout : uint8
{
	TwoMen,
	WithManagers,
	TwoTeams,
	OneOnTwo,
	OneOnThree,
	ThreeMen,
	FourMen,
	OneReferee,
	TwoReferees,
};

/** One of the best results of a match type. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MatchRecord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Record")
	TSoftObjectPtr<USD2WrestlerData> Wrestler;

	/** So many opponents he has beaten. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Record", meta=(ClampMin=0, ClampMax=99))
	int32 Wins = 0;
};

/**
 *  A kind of match (MT_*): its rules, what the players can change, who takes part, what there is at the ring. A menu entry
 *  that points at a new asset of this class is a new match type; no code knows any of them.
 */
UCLASS(BlueprintType)
class PRJSD_API USD2MatchTypeData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	/** The two lines on the VS screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	FString Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	FString Subtitle;

	/** SD2's numbers of the type and its variation. Nothing in the game depends on them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	int32 Number = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	int32 Variation = 0;

	/** It can be played: the menus offer it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	bool bPlayable = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rules")
	FSD2MatchRules Rules;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rules")
	FSD2RuleOptions Options;

	/** What makes this match special: a cage, tables, tag teams. They can be combined. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Instanced, Category="Rules")
	TArray<TObjectPtr<USD2MatchFeature>> Features;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestlers")
	TObjectPtr<USD2LineUpData> LineUp;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestlers")
	TObjectPtr<USD2StartFormation> StartFormation;

	/** What is asked on the select screen after the wrestler. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestlers")
	ESD2SelectStep SelectStep = ESD2SelectStep::Specials;

	/** SmackDown! specials a man starts with and can store. If the select screen asks for them, only until the players choose. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestlers", meta=(ClampMin=0, ClampMax=5))
	int32 StartSpecials = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestlers", meta=(ClampMin=0, ClampMax=5))
	int32 MaxSpecials = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena")
	ESD2ArenaChoice Arenas = ESD2ArenaChoice::WithRing;

	/** The match is always held here. Empty: the players choose. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena")
	TSoftObjectPtr<USD2ArenaData> OnlyArena;

	/** The RULES screen opens on this arena. (In SmackDown! 2 the players can choose another one, and the match is held here all the same.) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arena")
	TSoftObjectPtr<USD2ArenaData> FirstArena;

	/** its number, -1: the players choose */
	int32 GetOnlyArena() const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Titles")
	ESD2TitleStakes Titles = ESD2TitleStakes::Singles;

	/** The hardcore title can be on the line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Titles")
	bool bHardcoreTitle = false;

	/** The title that is always on the line (1 = the first of the title list). Its champion must be in the match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Titles", meta=(EditCondition="Titles == ESD2TitleStakes::Always"))
	int32 TitleOnTheLine = 0;

	/** Winners climb in the rankings, losers may drop. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Titles")
	bool bCountsForRankings = true;

	/** The picture next to the player list. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus")
	TSoftObjectPtr<UTexture2D> Picture;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus")
	ESD2VsLayout VsLayout = ESD2VsLayout::TwoMen;

	/** The best results, as a new game has them, the best one first. With any their table opens in place of the player list, and
	 *  the player goes on from there alone: no VS screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menus")
	TArray<FSD2MatchRecord> Records;

	/** the rules with everything its features bring along */
	FSD2MatchRules GetRules() const;
	bool HasRecords() const { return Records.Num() > 0; }

	/** the feature of a class, null if the match does not have it */
	template <class T>
	const T* FindFeature() const
	{
		for (const TObjectPtr<USD2MatchFeature>& F : Features)
		{
			if (const T* Found = Cast<T>(F.Get()))
			{
				return Found;
			}
		}
		return nullptr;
	}

	/** can be held on a stage (arena number) */
	bool AllowsStage(int32 Stage) const;

	/** every match type of the project, by number and variation */
	static TArray<const USD2MatchTypeData*> FindAll();

	/** the match type a word means: the asset's name (MT_Hardcore_TripleThreat, MT_ and _ not needed), its title, or SD2's number;
	 *  Variation >= 0 picks that one of the same number. For the command line and tests */
	static const USD2MatchTypeData* FindByName(const FString& Word, int32 Variation = -1);

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};

// ---------------------------------------------------------------------------------------------- the menus

UENUM(BlueprintType)
enum class ESD2MenuStyle : uint8
{
	/** One big name in the middle, the others roll past. */
	Drum,
	/** Names under each other. */
	List,
	/** A ring of balls. */
	Wheel,
};

/** A screen of the front end that is no menu on the way to a match. */
UENUM(BlueprintType)
enum class ESD2MenuScreen : uint8
{
	None,
	/** What the players can set, saving and loading (FSD2OptionsLook). */
	Options,
	/** Shows, stories and titles, week after week (USD2SeasonData, USD2SeasonScreensData). */
	Season,
	/** CREATE A P.P.V.: a show whose eight matches the players make themselves (USD2PpvData, USD2PpvScreensData). */
	Ppv,
	/** The champions of every title so far, and who comes after them. The season's menu has them, too (USD2SeasonScreensData). */
	BeltRecords,
	Rankings,
	/** CREATE A STABLE, CREATE A MANAGER: who belongs together (USD2TeamLibrary, USD2TeamScreensData). */
	Stable,
	Manager,
};

/** A line of a menu: a match, another menu, or a screen of its own. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MatchMenuEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entry")
	FString Name;

	/** The menu it opens... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entry")
	TObjectPtr<USD2MatchMenu> Menu;

	/** ...or the match it leads to... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entry")
	TObjectPtr<USD2MatchTypeData> Match;

	/** ...or the screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entry")
	ESD2MenuScreen Screen = ESD2MenuScreen::None;

	/** On a wheel: its picture, and where its ball is (the menus are 640 x 480). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entry")
	TSoftObjectPtr<UTexture2D> Label;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entry")
	FIntPoint Place = FIntPoint::ZeroValue;

	/** What must have been won in a season before it is there (USD2SeasonData::Extras), it is only a "???" until then. None: nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entry")
	FName UnlockedBy;

	/** it leads somewhere: a match can be played there, or the screen is there */
	bool LeadsSomewhere() const;
};

/** A menu on the way to a match (MM_*). */
UCLASS(BlueprintType)
class PRJSD_API USD2MatchMenu : public USD2DataAsset
{
	GENERATED_BODY()

public:

	/** Drum: the name along the side of the screen, there and in everything behind it. Wheel, list: the name at the top; the
	 *  screens behind a list keep it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FString Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	ESD2MenuStyle Style = ESD2MenuStyle::List;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu", meta=(TitleProperty="Name"))
	TArray<FSD2MatchMenuEntry> Entries;
};
