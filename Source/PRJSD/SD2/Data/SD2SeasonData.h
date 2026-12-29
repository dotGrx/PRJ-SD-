// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2/Data/SD2StoryData.h"
#include "SD2/Match/SD2MatchRules.h"
#include "SD2SeasonData.generated.h"

class UDataTable;
class UStringTable;
class USD2ArenaData;
class USD2MatchTypeData;
class USD2MotionPack;
class USD2SeasonEventData;
class USD2TitleData;
class USD2WrestlerData;
class USoundBase;
class UTexture2D;

// ---------------------------------------------------------------------------------------------- people

/** The people a season's stories are about. A story names them like this, so it fits whoever is in the role at the moment. */
UENUM(BlueprintType)
enum class ESD2SeasonRole : uint8
{
	Hero,
	/** the one the hero feuds with */
	Rival,
	/** one of the people in charge */
	Boss,
	/** another one of the hero's ranking */
	Contender,
	Star,
	Lady,
	/** two others who do not get along with each other */
	Other,
	OthersRival
};

/** Who is meant in a season's story, in a match or in a command. */
UENUM(BlueprintType)
enum class ESD2SeasonPerson : uint8
{
	Nobody,
	/** this very one (Wrestler); created superstar Number (0 to 9) */
	Wrestler,
	Created,
	/** whoever the event has sent to this place of the scene */
	Cast,
	/** person Number (0 to 3) of the scene, his manager, a friend of his, an enemy of his */
	OfScene,
	OfScenePartner,
	OfSceneHelper,
	OfSceneRival,
	/** his manager if that is one of the other sex; an enemy of his nobody plays with */
	OfScenePartnerOfOtherSex,
	OfSceneRivalNobodyPlays,
	/** whoever is in the Role, his manager, a friend of his, an enemy of his */
	Role,
	RolePartner,
	RoleHelper,
	RoleRival,
	RolePartnerOfOtherSex,
	/** man Number (0 to 3) of the match that runs or has just been held, its winner, its loser */
	OfMatch,
	Winner,
	Loser,
	/** the same of match Number (0 to 7) of the card */
	WinnerOfMatch,
	LoserOfMatch,
	/** the same of the event's match Number (0 to 3) */
	WinnerOfEventMatch,
	LoserOfEventMatch,
	/** a friend or an enemy of man Number of the match that is being booked */
	HelperOfBooked,
	RivalOfBooked,
	/** of the Title: the champion, the first contender, champion Number (0 or 1) of a title for teams */
	Champion,
	FirstContender,
	TagChampion,
	/** of any title for one man but the last one */
	AnyChampion,
	/** of the title the scene's first person is ranked for, unless it is himself */
	ChampionOverHim,
	ContenderBehindHim,
	/** the champion of the Title or one of the bosses */
	ChampionOrBoss,
	/** somebody a player plays with; somebody of them who is ranked; somebody of them who is the star, the lady or one of the two others */
	AnyPlayers,
	AnyRankedPlayers,
	AnyGuestPlayers,
	/** one of the last ranked men */
	AnyRanked,
	AnyBoss,
	AnyWoman,
	AnyStar,
	KingOfTheRing,
	RumbleWinner,
	/** Mick Foley as whoever he is at the moment */
	Foley
};

USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonPerson
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Person")
	ESD2SeasonPerson Kind = ESD2SeasonPerson::Nobody;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Person")
	ESD2SeasonRole Role = ESD2SeasonRole::Hero;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Person", meta=(ClampMin=0))
	int32 Number = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Person", meta=(EditCondition="Kind == ESD2SeasonPerson::Wrestler"))
	TSoftObjectPtr<USD2WrestlerData> Wrestler;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Person")
	TSoftObjectPtr<USD2TitleData> Title;
};

// ---------------------------------------------------------------------------------------------- conditions and commands

/** When something of a season's story happens. */
UENUM(BlueprintType)
enum class ESD2SeasonCondition : uint8
{
	Always,
	Never,
	/** a player has given answer Number (1 to 3) to the last question */
	Answer,
	/** the first match of the card he was in has ended like this for whoever is in the Role */
	RoleWon,
	RoleLost,
	RoleNotWon,
	RoleNotLost,
	/** the first ranking he is in: he is the champion, the first contender, one of the first Number */
	RoleIsChampion,
	RoleIsFirstContender,
	RoleIsAmongTheFirst,
	/** his ranking has more than Number men, or a player plays with the champion or the first contender of the Title */
	RoleHasOpponents,
	RoleHasPartnerOfOtherSex,
	/** a player plays with him, or nobody does */
	RoleIsAPlayers,
	RoleIsNoPlayers,
	/** month Number (1 = January), year Number, show Number (0 = the first of April) */
	Month,
	Year,
	Show,
	PlayersTakePart,
	NoPlayersTakePart,
	/** a player plays with somebody who is ranked */
	PlayersAreRanked,
	/** the Title's ranking has at least Number men */
	RankingHas,
	/** the match that runs or has just been held: man Number (0 to 3) has won it; the first team of a tag match has, or has not; the same with
	 *  a title at stake */
	ManWon,
	FirstTeamWon,
	FirstTeamNotWon,
	FirstTeamWonTitle,
	FirstTeamNotWonTitle,
	/** the Wrestler, or the Extra, has not been unlocked yet */
	WrestlerIsLocked,
	ExtraIsLocked
};

USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonCondition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category="Condition")
	ESD2SeasonCondition Kind = ESD2SeasonCondition::Always;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category="Condition")
	ESD2SeasonRole Role = ESD2SeasonRole::Hero;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category="Condition", meta=(ClampMin=0))
	int32 Number = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category="Condition")
	TSoftObjectPtr<USD2WrestlerData> Wrestler;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category="Condition")
	TSoftObjectPtr<USD2TitleData> Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category="Condition")
	FName Extra;

	/** Only while this one of the big stories runs (1 to 3), 0 = whatever runs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category="Condition", meta=(ClampMin=0, ClampMax=3))
	int32 Story = 0;

	/** Not before this year of the season. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category="Condition", meta=(ClampMin=1))
	int32 FromYear = 1;

	/** ...and then so often, out of 256 times. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category="Condition", meta=(ClampMin=0, ClampMax=256))
	int32 Chance = 256;

	/** In this year it happens for sure (0 = in none). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category="Condition", meta=(ClampMin=0))
	int32 SureInYear = 0;
};

/** What a scene or a match changes. */
UENUM(BlueprintType)
enum class ESD2SeasonCommand : uint8
{
	None,
	/** the Person takes the Role */
	SetRole,
	/** somebody new takes the Role: always, only if the hero has won the match, only if he has not */
	DealRole,
	DealRoleIfHeroWon,
	DealRoleIfHeroNotWon,
	/** story Number (1 to 3) begins, so often (Chance) */
	SetStory,
	/** the event's match Number (0 to 3) goes on the card now */
	BookMatch,
	UnlockWrestler,
	UnlockExtra,
	UnlockEverything,
	/** the Person comes into the match later on, as its third man, with Number special moves in stock */
	JoinMatch,
	/** if the Person is in the match, its first man has Number special moves in stock at the bell */
	GiveSpecial,
	/** a skipped match: the man at place Number wins; winner and loser change places (Number: how far apart they stand) */
	SetWinner,
	SwapWinner,
	/** the Person has won Number times more */
	Praise,
	/** if the Person is in the match, he begins it with so much less health in every part of his body (Number). SD2 forgets it (sd2.OriginalFaults) */
	Weaken
};

USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonCommand
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Command")
	ESD2SeasonCommand Kind = ESD2SeasonCommand::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Command")
	ESD2SeasonRole Role = ESD2SeasonRole::Hero;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Command")
	FSD2SeasonPerson Person;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Command")
	int32 Number = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Command")
	TSoftObjectPtr<USD2WrestlerData> Wrestler;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Command")
	FName Extra;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Command", meta=(ClampMin=0, ClampMax=256))
	int32 Chance = 256;
};

// ---------------------------------------------------------------------------------------------- scenes

/** Whom a person of a scene has to be, so that its motions fit him. */
UENUM(BlueprintType)
enum class ESD2SceneFit : uint8
{
	Anybody,
	Man,
	Woman,
	/** the Person's own Wrestler */
	Himself
};

USTRUCT(BlueprintType)
struct PRJSD_API FSD2SceneFit
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fit")
	ESD2SceneFit Kind = ESD2SceneFit::Anybody;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fit", meta=(EditCondition="Kind == ESD2SceneFit::Himself"))
	TSoftObjectPtr<USD2WrestlerData> Wrestler;
};

/** On which shows a scene can be seen. */
UENUM(BlueprintType)
enum class ESD2SceneShows : uint8
{
	All,
	Weekly,
	PayPerView,
	Raw,
	SmackDown
};

/** A story scene (a row of DT_SD2_SeasonScenes): what is shown, what is said and what it changes. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonSceneRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Its place, motions and cameras (a row of DT_SD2_Stagings). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scene")
	FName Staging;

	/** Up to six lines, by their keys in the season's texts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scene")
	TArray<FName> Lines;

	/** What is heard with each of them (USD2StoryData::Sounds); none = whatever was heard goes on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scene")
	TArray<FName> Says;

	/** What it changes, one after the other. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scene", meta=(TitleProperty="Kind"))
	TArray<FSD2SeasonCommand> After;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scene")
	ESD2SceneShows Shows = ESD2SceneShows::All;

	/** The people its words name, from 0 on, 1 << place each: it cannot be shown while one of them is nobody. (SD2 shows The Rock:
	 *  sd2.OriginalFaults.) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scene")
	int32 Needs = 0;

	/** It says what has been unlocked: not shown where everything is there from the start (USD2GameData::bEverythingUnlocked). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scene")
	bool bTellsOfUnlocks = false;
};

/** The first two people of a scene can start to fight at its end. */
UENUM(BlueprintType)
enum class ESD2SceneFight : uint8
{
	None,
	/** a match in the ring, for USD2SeasonData::RingFightTitle */
	InTheRing,
	/** right where they are */
	OnTheSpot
};

/** Where somebody stands when a part of a scene begins, in SD2's units: y points down, the ring's mat is at -1200, but a man's height is counted
 *  from the ground under him. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ScenePlace
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place")
	FIntVector At = FIntVector::ZeroValue;

	/** 4096 = once round */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place")
	int32 Facing = 0;
};

/** A part of a scene. Everybody plays his track of the part's motion (the pack's motion FirstMotion + the part's number); a camera's is one of it, too. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ScenePart
{
	GENERATED_BODY()

	/** Its text is a question: the answers, one a line. The part of the answer follows, with which the scene ends (FSD2StagingRow::FirstAnswer). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Part")
	bool bAsks = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Part")
	TArray<FSD2ScenePlace> Places;
};

/** Something that belongs to a person of a scene, in his hand or beside him. It is seen in the parts that have a track for it. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SceneItem
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item", meta=(ClampMin=0, ClampMax=3))
	int32 Person = 0;

	/** the first or the second one he has */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item", meta=(ClampMin=0, ClampMax=1))
	int32 Place = 0;

	/** What it is (USD2StoryData::Things). Several: one of them is drawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	TArray<int32> Things;

	/** ...or it is the one of them that the arena has, like the sign of its show. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	bool bTheArenas = false;
};

UENUM(BlueprintType)
enum class ESD2SceneCamera : uint8
{
	/** one of the first two is drawn for the scene */
	Drawn,
	First,
	/** the third one, from far away; one of the others in the parts that have none */
	Far
};

/** What happens to the picture of a scene, or to its sound, in its first part. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SceneChange
{
	GENERATED_BODY()

	/** 0 = from the start */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Change", meta=(ClampMin=0))
	int32 Tick = 0;

	/** everything that lies over the picture goes away... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Change")
	bool bClears = false;

	/** ...or this comes on top */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Change", meta=(EditCondition="!bClears"))
	ESD2SceneWipe Wipe = ESD2SceneWipe::FromBlack;

	/** how loud the music is from now on */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Change", meta=(ClampMin=0, ClampMax=1))
	float Music = 1.0f;
};

/** How scenes are played (a row of DT_SD2_Stagings); several of them can share one. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2StagingRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Its people, unless the event sends somebody. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="People", meta=(TitleProperty="Kind"))
	TArray<FSD2SeasonPerson> People;

	/** ...and whom they have to be. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="People", meta=(TitleProperty="Kind"))
	TArray<FSD2SceneFit> Fits;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fight")
	ESD2SceneFight Fight = ESD2SceneFight::None;

	/** Where they fight on the spot, by its place in the list of DA_SD2_Arenas; -1 = in the show's arena. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fight", meta=(ClampMin=-1, EditCondition="Fight == ESD2SceneFight::OnTheSpot"))
	int32 FightArena = -1;

	/** Nothing = the arena of the show. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stage", meta=(MayBeEmpty))
	TSoftObjectPtr<USD2ArenaData> Arena;

	/** Hell in a Cell stands around the ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stage")
	bool bCell = false;

	/** The motions of its parts, and the number of the first one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Parts")
	TSoftObjectPtr<USD2MotionPack> Motions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Parts", meta=(ClampMin=0))
	int32 FirstMotion = 5000;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Parts")
	TArray<FSD2ScenePart> Parts;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Parts")
	TArray<FSD2SceneItem> Items;

	/** Who answers its question, from 0 on. If no player plays with him, the first one answers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Parts", meta=(ClampMin=0, ClampMax=3))
	int32 Asks = 0;

	/** The part that belongs to the first answer, from 0 on; the next ones belong to the other answers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Parts", meta=(ClampMin=0))
	int32 FirstAnswer = 3;

	/** Its last part ends with the text, whatever the people do. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Parts")
	bool bEndsWithItsText = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Picture")
	ESD2SceneCamera Camera = ESD2SceneCamera::Drawn;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Picture")
	bool bBlackAndWhite = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Picture")
	TArray<FSD2SceneChange> Changes;

	/** In the season's first year the film with the credits follows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Picture")
	bool bCreditsFollow = false;
};

/** Scenes that can stand for each other (a row of DT_SD2_SeasonSceneSets): one of them is drawn. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonSceneSetRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scenes")
	TArray<FName> Scenes;
};

// ---------------------------------------------------------------------------------------------- events

/** When a scene comes, on the way through a show. */
UENUM(BlueprintType)
enum class ESD2SeasonMoment : uint8
{
	/** one of the card's matches has been chosen: before its bell */
	BeforeMatch,
	/** it is over */
	AfterMatch,
	/** all matches are over */
	EndOfShow,
	/** ...and that scene, too */
	AfterShow
};

USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonEventScene
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scene")
	ESD2SeasonMoment Moment = ESD2SeasonMoment::BeforeMatch;

	/** The match of the card it belongs to, from 0. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scene",
		meta=(ClampMin=0, ClampMax=7, EditCondition="Moment == ESD2SeasonMoment::BeforeMatch || Moment == ESD2SeasonMoment::AfterMatch"))
	int32 Match = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scene")
	FSD2SeasonCondition Condition;

	/** Whom the event sends into the scene; nobody = the scene's own people. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scene", meta=(TitleProperty="Kind"))
	TArray<FSD2SeasonPerson> People;

	/** One of these scenes is shown (a row of DT_SD2_SeasonSceneSets). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scene")
	FName Scenes;

	bool IsAt(ESD2SeasonMoment InMoment, int32 InMatch) const { return Moment == InMoment && (Moment >= ESD2SeasonMoment::EndOfShow || Match == InMatch); }
};

USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonEventMatch
{
	GENERATED_BODY()

	/** Its place on the card, from 0; -1 = there is no such match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match", meta=(ClampMin=-1, ClampMax=7))
	int32 Match = -1;

	/** Is not on the card from the start: a scene puts it there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	bool bLater = false;

	/** One of these kinds of match (USD2SeasonData::Matches). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	TArray<FName> Kinds;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match", meta=(TitleProperty="Kind"))
	TArray<FSD2SeasonPerson> People;

	/** What it changes when it is over. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match", meta=(TitleProperty="Kind"))
	TArray<FSD2SeasonCommand> After;
};

USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonLink
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Link")
	TSoftObjectPtr<USD2SeasonEventData> Event;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Link")
	FSD2SeasonCondition Condition;
};

/** What happens on one show of a season (SE_*): scenes and matches, and which show can follow. */
UCLASS(BlueprintType)
class PRJSD_API USD2SeasonEventData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	/** Its place in the season's list of events. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AssetRegistrySearchable, Category="Event", meta=(ClampMin=0))
	int32 Number = 0;

	/** What it is about, for whoever reads this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Event", meta=(MultiLine=true))
	FString Note;

	/** The first one whose condition holds comes on the next show. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Event", meta=(TitleProperty="Event"))
	TArray<FSD2SeasonLink> Next;

	/** The story is over: something new begins on the next show. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Event")
	bool bEndsStory = false;

	/** At every point of the show the first one whose condition holds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Event", meta=(TitleProperty="Scenes"))
	TArray<FSD2SeasonEventScene> Scenes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Event", meta=(TitleProperty="Match"))
	TArray<FSD2SeasonEventMatch> Matches;

	/** No other match of the show is for one of these titles. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Event")
	TArray<TSoftObjectPtr<USD2TitleData>> TitlesNotAtStake;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};

// ---------------------------------------------------------------------------------------------- the card

/** How the men of a match on the card are found, and where they stand. */
UENUM(BlueprintType)
enum class ESD2CardLayout : uint8
{
	/** nobody: the men are found in another way */
	None,
	TwoMen,
	/** each has his manager with him */
	WithManagers,
	/** each has brought a referee of his own */
	TwoReferees,
	OneReferee,
	TwoTeams,
	OneOnTwo,
	OneOnThree,
	ThreeMen,
	FourMen,
	/** everybody comes in one after the other (ESD2ShowSpecial::RoyalRumble) */
	Rumble
};

/** One of the four places of a match. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CardPlaceRule
{
	GENERATED_BODY()

	/** Nobody is here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place")
	bool bEmpty = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place", meta=(ClampMin=0, ClampMax=3))
	int32 Side = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place")
	ESD2MatchRole Role = ESD2MatchRole::Wrestler;
};

USTRUCT(BlueprintType)
struct PRJSD_API FSD2CardPlaces
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Places")
	TArray<FSD2CardPlaceRule> Places;
};

/** Who likes a kind of match better than the others do. */
UENUM(BlueprintType, meta=(Bitflags, UseEnumValuesAsMaskValuesInEditor="true"))
enum class ESD2MatchFans : uint8
{
	None = 0 UMETA(Hidden),
	/** whose biggest stable has two men, or three and more */
	StableOfTwo = 1 << 0,
	StableOfThree = 1 << 1,
	/** who is ranked for a hardcore title */
	HardcoreMen = 1 << 2,
	/** who has a manager */
	ManagedMen = 1 << 3,
	RumbleWinner = 1 << 4,
	KingOfTheRing = 1 << 5,
	/** created superstars who like to be in a team */
	TeamPlayers = 1 << 6
};
ENUM_CLASS_FLAGS(ESD2MatchFans)

/** How likely a kind of match is, by the places of a card (FSD2CardPlaceKind::Weights). */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonKindWeights
{
	GENERATED_BODY()

	/** USD2SeasonData::Matches */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	FName Kind;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	TArray<int32> Weights;
};

/** A kind of match that can be on a card. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonMatchKind
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	FName Name;

	/** What the card calls it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	FString CardName;

	/** None: nobody wrestles, a scene decides who wins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	TSoftObjectPtr<USD2MatchTypeData> Match;

	/** The title it is for: its champion against its first contender. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	TSoftObjectPtr<USD2TitleData> Title;

	/** Nothing is at stake, but only the first contender of this title wants it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	TSoftObjectPtr<USD2TitleData> ForContenderOf;

	/** Not before this has been unlocked (USD2SeasonData::Extras). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	FName Needs;

	/** Not together with this kind on one card. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	TSoftObjectPtr<USD2MatchTypeData> NotWith;

	/** Can be on a card more than once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	bool bAnyNumber = false;

	/** Only so many matches of one family are drawn for a card (FSD2SeasonDraws::MostOfOneFamily); none = any number. (SD2 counts them wrong and never
	 *  stops: sd2.OriginalFaults.) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	FName Family;

	/** Begins in one of the rooms behind the stage (USD2SeasonData::Rooms), not in the show's arena. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	bool bInARoom = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	ESD2CardLayout Layout = ESD2CardLayout::TwoMen;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match", meta=(Bitmask, BitmaskEnum="/Script/PRJSD.ESD2MatchFans"))
	int32 Fans = 0;

	/** Scenes that wait for a team's win (ESD2SeasonCondition::FirstTeamWon and so on) take it for a tag match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	bool bTeams = false;

	/** Whoever plays one man of a team plays his partner as well. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	bool bOnePlayerPerTeam = false;

	/** What created superstars are asked about such matches (their answers' kind). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	int32 Question = 0;

	/** How often it is drawn, one number for every sort of place on a card (FSD2ShowKind::Places). Empty: no show has it by itself, only a P.P.V. somebody makes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	TArray<int32> Weights;

	bool IsMatch() const { return !Match.IsNull(); }
};

/** A place on the card of a kind of show. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CardPlaceKind
{
	GENERATED_BODY()

	/** Which of the matches' weights count here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place", meta=(ClampMin=0))
	int32 Weights = 0;

	/** The men who can be here, in the order of the pool: from this one (negative: counted from the last one)... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place")
	int32 From = 0;

	/** ...to before this one; 0 = to the end. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place")
	int32 To = 0;

	/** One of the best two, nobody else. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place")
	bool bOneOfTheBestTwo = false;
};

/** What the men of a show meet for besides its matches. */
UENUM(BlueprintType)
enum class ESD2ShowSpecial : uint8
{
	None,
	/** the first seven matches are a tournament */
	KingOfTheRing,
	/** the last match is a Royal Rumble */
	RoyalRumble
};

/** RAW, SmackDown! or one of the pay-per-views. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ShowKind
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Show")
	FString Name;

	/** Seen before its card, with the song that is heard on the card. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Show")
	TSoftObjectPtr<UTexture2D> Picture;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Show")
	TSoftObjectPtr<USoundBase> Music;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Show")
	ESD2SceneShows Kind = ESD2SceneShows::PayPerView;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Show")
	ESD2ShowSpecial Special = ESD2ShowSpecial::None;

	/** The ring mat and the arena, by their places in the lists of DA_SD2_Arenas. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Show", meta=(ClampMin=0))
	int32 Arena = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Show", meta=(ClampMin=0))
	int32 Mat = 0;

	/** One for every match of the card. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Show")
	TArray<FSD2CardPlaceKind> Places;

	bool IsWeekly() const { return Kind != ESD2SceneShows::PayPerView; }
};

// ---------------------------------------------------------------------------------------------- the men

/** How fast somebody rises and falls in the pool, and how far away his opponents stand there. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonClass
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Class", meta=(ClampMin=1))
	int32 WinsToRise = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Class", meta=(ClampMin=1))
	int32 LossesToFall = 2;

	/** His opponents are fewer places than this above him, and fewer than that below him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Class")
	int32 Above = 10;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Class")
	int32 Below = 10;
};

/** What a season knows of a wrestler. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonWrestler
{
	GENERATED_BODY()

	/** None: a place for created superstar Created. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestler")
	TSoftObjectPtr<USD2WrestlerData> Wrestler;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestler")
	int32 Created = -1;

	/** (USD2SeasonData::Classes) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestler", meta=(ClampMin=0))
	int32 Class = 0;

	/** Is never on a card, and no story deals him a role. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestler")
	bool bNeverWrestles = false;

	/** How much he likes the kinds of match (USD2SeasonData::Matches), out of 100. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestler")
	TMap<FName, int32> Likes;
};

/** Points that decide who is drawn for something: the more, the likelier. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2PersonPoints
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	int32 Everybody = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	int32 SameRanking = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	int32 SameStable = 0;

	/** his manager */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	int32 Partner = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	int32 Unranked = 0;

	/** a man for a woman; a light heavyweight for one who is none */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	int32 OtherSex = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	int32 OtherWeightClass = 0;

	/** created superstars say whom they like and whom they don't */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	int32 CreatedFriend = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	int32 CreatedFoe = 0;

	/** ...here it counts what he himself says, not what the others say about him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	bool bHisOwnFriends = false;

	/** No points at all for these, whatever they would have. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	bool bNotHisStable = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	bool bNotHisPartner = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	bool bOnlyRanked = false;

	/** Only who stands near him in the pool (FSD2SeasonClass::Above, Below). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	bool bOnlyNearHim = false;
};

/** One of the names of the same man. He is the first of them who is unlocked, else the last one. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonSamePerson
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Same Person")
	TSoftObjectPtr<USD2WrestlerData> Wrestler;

	/** Only until this has been unlocked (USD2SeasonData::Extras). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Same Person")
	FName Until;

	/** The hero and his rival are dealt anew when he comes into the game and one of them is one of these. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Same Person")
	TArray<TSoftObjectPtr<USD2WrestlerData>> Replaces;

	/** On the cards from this year of the season to that one (0 = to the end). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Same Person", meta=(ClampMin=1))
	int32 FromYear = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Same Person", meta=(ClampMin=0))
	int32 ToYear = 0;
};

/** Among how many somebody is drawn. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonDraws
{
	GENERATED_BODY()

	/** The hero is one of so many of the best ranked men. (A power of two: SD2 takes the last bits of a random number.) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draws", meta=(ClampMin=1))
	int32 Heroes = 8;

	/** The other man is one of so many. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draws", meta=(ClampMin=1))
	int32 Others = 32;

	/** More matches than this of one family (FSD2SeasonMatchKind::Family) are not drawn for a card. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draws", meta=(ClampMin=1))
	int32 MostOfOneFamily = 2;

	/** Who gets a role when nobody fits: anybody with a number (USD2WrestlerData::Number) below this. (A power of two.) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draws", meta=(ClampMin=1))
	int32 Spares = 32;

	/** ESD2SeasonPerson::AnyRanked is one of the last so many... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draws", meta=(ClampMin=1))
	int32 LastRanked = 20;

	/** ...of the ranked men on so many places of the pool. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draws", meta=(ClampMin=1))
	int32 RankedPlaces = 75;

	/** Somebody's place in the pool counts, and he is on the cards, down to so many. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draws", meta=(ClampMin=1))
	int32 PoolPlaces = 76;

	/** Fewer than so many are all equally likely, whatever their points are; the second one is for those who help somebody. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draws", meta=(ClampMin=2))
	int32 FewEnough = 19;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draws", meta=(ClampMin=2))
	int32 FewHelpersEnough = 8;

	/** How often somebody is drawn by points before nobody is found. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draws", meta=(ClampMin=1))
	int32 Tries = 300;

	/** How often a friend or an enemy who takes part is looked for, and a boss who is in no ranking. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draws", meta=(ClampMin=1))
	int32 PersonTries = 20;

	/** How often an enemy nobody plays with is looked for (ESD2SeasonPerson::OfSceneRivalNobodyPlays). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draws", meta=(ClampMin=1))
	int32 FreeRivalTries = 100;

	/** How often another one of the hero's ranking is looked for before anybody will do. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draws", meta=(ClampMin=1))
	int32 ContenderTries = 100;

	/** How often the lady and the others' rival are looked for before there is none; how often it has to be a real rival. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draws", meta=(ClampMin=1))
	int32 GuestTries = 90;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draws", meta=(ClampMin=1))
	int32 RivalTries = 50;

	/** How often a scene is looked for that fits, and how often another one than before is drawn from its set. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draws", meta=(ClampMin=1))
	int32 SceneTries = 20;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draws", meta=(ClampMin=1))
	int32 OtherSceneTries = 5;

	/** How often the people of a match are looked for; it is not held if the last one of them took longer than the second number. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draws", meta=(ClampMin=1))
	int32 MatchTries = 50;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draws", meta=(ClampMin=1))
	int32 MatchTriesAllowed = 40;

	/** The story has sent the same man to two places of a match: the second one becomes any of so many wrestlers, from this number on
	 *  (USD2WrestlerData::Number). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draws", meta=(ClampMin=0))
	int32 FirstDouble = 8;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draws", meta=(ClampMin=1))
	int32 Doubles = 16;

	/** How often the first man of a match is drawn before another way is tried. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draws", meta=(ClampMin=1))
	int32 FirstManTries = 29;

	/** How often a team is put together against another one, and after how many failures it is none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draws", meta=(ClampMin=1))
	int32 TeamTries = 14;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draws", meta=(ClampMin=1))
	int32 TeamTriesAllowed = 10;

	/** After so many tries anybody can be in the tournament, or in the Royal Rumble, whatever his place in the pool is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draws", meta=(ClampMin=1))
	int32 TournamentTries = 20;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Draws", meta=(ClampMin=1))
	int32 RumbleTries = 100;
};

// ---------------------------------------------------------------------------------------------- the season

/** A month of the calendar. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonMonth
{
	GENERATED_BODY()

	/** 1 = January */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Month", meta=(ClampMin=1, ClampMax=12))
	int32 Month = 1;

	/** What is on, week by week (USD2SeasonData::Shows). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Month")
	TArray<int32> Shows;
};

/** An event that comes on a certain show. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonDate
{
	GENERATED_BODY()

	/** 0 = every year */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Date")
	int32 Year = 0;

	/** counted from the first show of the calendar */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Date")
	int32 Show = 0;

	/** One of these. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Date")
	TArray<TSoftObjectPtr<USD2SeasonEventData>> Events;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Date")
	FSD2SeasonCondition Condition;
};

/** What somebody is besides a wrestler or a champion. Nothing in a season changes it, only STATUS tells it. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonOffice
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Office")
	FString Name;

	/** Nobody: it is not taken. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Office", meta=(MayBeEmpty))
	TSoftObjectPtr<USD2WrestlerData> Holder;
};

/** Something that can be unlocked besides a wrestler. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonExtra
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Extra")
	FName Name;

	/** What it opens, for whoever reads this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Extra")
	FString Note;

	/** Comes along when everything is unlocked at once. Off: it is taken back then. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Extra")
	bool bInEverything = true;

	/** Comes by itself once a season has reached this year. 0: only its story brings it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Extra", meta=(ClampMin=0))
	int32 InYear = 0;
};

/** Where a match without a ring begins. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonRoom
{
	GENERATED_BODY()

	/** by its place in the list of DA_SD2_Arenas; -1 = no room, another one is drawn */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Room", meta=(ClampMin=-1))
	int32 Arena = -1;

	/** Only once this has been unlocked (USD2SeasonData::Extras)... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Room")
	FName Needs;

	/** ...and until then this one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Room", meta=(ClampMin=0))
	int32 Until = 0;
};

/** What a skipped match is decided by. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SeasonStrength
{
	GENERATED_BODY()

	/** So much less his place in the pool. (SD2 reads the number of the man whose place is his own number: sd2.OriginalFaults.) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Strength")
	int32 Everybody = 100;

	/** on top for a champion, by the number of his title */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Strength")
	TArray<int32> Titles;

	/** luck: a random number below this */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Strength", meta=(ClampMin=1))
	int32 Luck = 60;

	/** What a man alone against two, or against three, gets beaten by: the others' strength and so much more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Strength")
	int32 AgainstTwo = 10;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Strength")
	int32 AgainstThree = 50;
};

/** The season (DA_SD2_Season): its calendar, its stories, its people and how a card is put together. */
UCLASS(BlueprintType)
class PRJSD_API USD2SeasonData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	// ---- the calendar

	/** The year begins with the first one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Calendar", meta=(TitleProperty="Month"))
	TArray<FSD2SeasonMonth> Calendar;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Calendar", meta=(TitleProperty="Name"))
	TArray<FSD2ShowKind> Shows;

	/** The years are counted up to here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Calendar", meta=(ClampMin=1))
	int32 LastYear = 99;

	// ---- the stories

	/** All events, by their numbers. The first one opens a season. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stories")
	TArray<TObjectPtr<USD2SeasonEventData>> Events;

	/** These come before anything else, if no story has just ended. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stories", meta=(TitleProperty="Show"))
	TArray<FSD2SeasonDate> FixedEvents;

	/** Then one of the first of these whose show it is... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stories", meta=(TitleProperty="Show"))
	TArray<FSD2SeasonDate> MysteryEvents;

	/** ...then the last one of these whose condition holds, and at last what the story says. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stories", meta=(TitleProperty="Show"))
	TArray<FSD2SeasonDate> ShowEvents;

	/** What follows when a story has ended: always the one of the month (1 = January), else one of the others. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stories")
	TMap<int32, TSoftObjectPtr<USD2SeasonEventData>> MonthStarts;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stories", meta=(TitleProperty="Event"))
	TArray<FSD2SeasonLink> Starts;

	/** By the week of the month: what comes instead of an event whose condition does not hold any more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stories")
	TArray<TSoftObjectPtr<USD2SeasonEventData>> Substitutes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stories")
	TSoftObjectPtr<UDataTable> Scenes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stories")
	TSoftObjectPtr<UDataTable> SceneSets;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stories")
	TSoftObjectPtr<UDataTable> Stagings;

	/** What the people say. {Person1} to {Person4} are those of the scene, {Show} and {NextShow} the names of the shows, {Yes} and {No}
	 *  the words of the player who is asked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stories")
	TSoftObjectPtr<UStringTable> Texts;

	/** Whose names the other words in {} stand for. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stories")
	TMap<FName, FSD2SeasonPerson> Words;

	// ---- the people

	/** The pool: everybody from the best to the worst as a season begins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="People", meta=(TitleProperty="Wrestler"))
	TArray<FSD2SeasonWrestler> Wrestlers;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="People")
	TArray<FSD2SeasonClass> Classes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="People")
	FSD2SeasonDraws Draws;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="People")
	TArray<TSoftObjectPtr<USD2WrestlerData>> Bosses;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="People")
	TArray<TSoftObjectPtr<USD2WrestlerData>> Stars;

	/** Who is the star while the one who was drawn is locked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="People")
	TArray<TSoftObjectPtr<USD2WrestlerData>> StarsInstead;

	/** For the role of the lady, and whenever a story needs a woman. Created ones come on top. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="People")
	TArray<TSoftObjectPtr<USD2WrestlerData>> Ladies;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="People")
	TArray<TSoftObjectPtr<USD2WrestlerData>> Women;

	/** Mick Foley's names. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="People", meta=(TitleProperty="Wrestler"))
	TArray<FSD2SeasonSamePerson> Foley;

	/** Before this year nobody can play him, whatever his name is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="People", meta=(ClampMin=1))
	int32 FoleyPlaysFromYear = 1;

	/** Who is only in the stories (USD2WrestlerData::bOnlyInStories): mystery opponents, the police, wrestlers in other clothes. They are not
	 *  in the roster, nobody can choose them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="People")
	TArray<TObjectPtr<USD2WrestlerData>> StoryPeople;

	/** Who is in a scene or on the card where a story names nobody. (SD2 leaves a 0 there, and 0 is The Rock.) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="People")
	TSoftObjectPtr<USD2WrestlerData> StandIn;

	/** The King of the Ring and the winner of the Royal Rumble before the first ones of the season. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="People")
	TSoftObjectPtr<USD2WrestlerData> FirstKing;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="People")
	TSoftObjectPtr<USD2WrestlerData> FirstRumbleWinner;

	/** What else somebody is, as STATUS says it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="People", meta=(TitleProperty="Name"))
	TArray<FSD2SeasonOffice> Offices;

	/** What a fight in the ring that a scene leads to is about; the first of the two is its champion (ESD2SceneFight::InTheRing). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Story")
	TSoftObjectPtr<USD2TitleData> RingFightTitle;

	/** The two kinds of fights that scenes lead to, in the ring and right where they are. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Story")
	TSoftObjectPtr<USD2MatchTypeData> RingFight;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Story")
	TSoftObjectPtr<USD2MatchTypeData> SpotFight;

	/** Who helps somebody in a story. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	FSD2PersonPoints Friend;

	/** Who is after somebody in a story. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	FSD2PersonPoints Enemy;

	/** Who fights somebody on the card, against him as a man or as the first of a team; and who fights at his side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	FSD2PersonPoints Opponent;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	FSD2PersonPoints TeamOpponent;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Points")
	FSD2PersonPoints TeamMate;

	// ---- the card

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Card", meta=(TitleProperty="Name"))
	TArray<FSD2SeasonMatchKind> Matches;

	/** What comes when nothing else can be put together. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Card")
	FName PlainMatch;

	/** The matches of a tournament (ESD2ShowSpecial::KingOfTheRing). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Card")
	FName TournamentMatch;

	/** The special moves a man begins with and can store, whatever the match's own rules say. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Card", meta=(ClampMin=0, ClampMax=5))
	int32 StartSpecials = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Card", meta=(ClampMin=0, ClampMax=5))
	int32 MaxSpecials = 2;

	/** One of these is drawn for a match that is not held in the ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Card")
	TArray<FSD2SeasonRoom> Rooms;

	/** After so many draws without a room it is this one of them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Card", meta=(ClampMin=1))
	int32 RoomTries = 51;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Card", meta=(ClampMin=0))
	int32 SpareRoom = 5;

	/** Nobody can be found for a match: after so many tries the opponents' places in the pool do not matter any more, then it becomes the
	 *  plain match, then everybody can be on every place of the card. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Card")
	int32 TriesInClass = 10;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Card")
	int32 TriesOfKind = 20;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Card")
	int32 TriesOnPlace = 100;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Card")
	TMap<ESD2CardLayout, FSD2CardPlaces> Layouts;

	/** What the fans of a kind of match like it more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Card")
	TMap<ESD2MatchFans, int32> FanLikes;

	/** How much the first contender likes a match that is for him, and what created superstars add or take off for their answers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Card")
	int32 ContenderLikes = 80;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Card")
	int32 AnswerLikes = 20;

	// ---- the rest

	/** Who comes into the game when everything is unlocked at once, one after the other. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Unlocks")
	TArray<TSoftObjectPtr<USD2WrestlerData>> LockedWrestlers;

	/** Everything that can be unlocked besides wrestlers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Unlocks", meta=(TitleProperty="Name"))
	TArray<FSD2SeasonExtra> Extras;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skipped Matches")
	FSD2SeasonStrength Strength;

	/** somebody of the roster or of the stories, null = nobody has this number */
	const USD2WrestlerData* FindPerson(int32 Number) const;
	const USD2SeasonEventData* FindEvent(int32 Number) const { return Events.IsValidIndex(Number) ? Events[Number] : nullptr; }
	/** the kind that is just a match of this type: for no title, and not for the first contender of one */
	int32 FindMatch(const USD2MatchTypeData& Type) const;
	int32 FindMatch(FName Name) const { return Matches.IndexOfByPredicate([Name](const FSD2SeasonMatchKind& M) { return M.Name == Name; }); }
	/** how many wrestle in a match of this layout */
	int32 NumWrestlers(ESD2CardLayout Layout) const;
	/** when show number Show of the year is (0 = the first one): the place of its month in the calendar, and the week. False = there are not
	 *  so many */
	bool FindWeek(int32 Show, int32& Month, int32& Week) const;
	/** ...and what kind of show it is, null if there are not so many */
	const FSD2ShowKind* FindShow(int32 Show) const;
	int32 NumShows() const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
