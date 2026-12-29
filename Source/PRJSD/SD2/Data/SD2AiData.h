// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/AI/SD2CpuTypes.h"
#include "SD2/Arena/SD2ArenaTypes.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2AiData.generated.h"

class UBehaviorTree;
class UDataTable;

/** Where a man waits beside the ring while others fight in it, and how he gets there. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2RingsidePlace
{
	GENERATED_BODY()

	/** He has a place to stand at. Without one he keeps walking round the ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place")
	bool bStands = false;

	/** At which side of the ring... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place", meta=(EditCondition="bStands"))
	ESD2RingSide Side = ESD2RingSide::Left;

	/** ...and between which points of it (PS1 units from its middle, away from the camera is positive). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place", meta=(EditCondition="bStands"))
	FIntPoint Between = FIntPoint::ZeroValue;

	/** On these sides he heads for his place; on the others he strolls on round the ring first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place")
	TArray<ESD2RingSide> HeadsHomeFrom;

	/** From these sides he walks clockwise (seen from above), from the others the other way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Place")
	TArray<ESD2RingSide> ClockwiseFrom;
};

/** A CPU player with a partner */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2AiTagPlay
{
	GENERATED_BODY()

	/** He turns to the other opponent when that one is nearer than this and in the fight, or when both are farther away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Target", meta=(ClampMin=0))
	int32 FightDistance = 2000;

	/** He goes and tags his partner: how many percent likelier it gets with every hit he or his target takes... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tag", meta=(ClampMin=0))
	int32 TagChancePerHit = 5;

	/** ...and with every wait of so many frames; that is also how often he thinks about it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tag", meta=(ClampMin=0))
	int32 TagChancePerWait = 10;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tag", meta=(ClampMin=1))
	int32 TagWait = 300;

	/** On the apron he holds out his hand: percent for every hit his partner takes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Apron", meta=(ClampMin=0))
	int32 ReachChancePerHit = 5;

	/** He grabs an opponent over the ropes who is nearer than this, unless his partner is within the second distance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Apron", meta=(ClampMin=0))
	int32 ApronGrabWithin = 1000;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Apron", meta=(ClampMin=0))
	int32 ApronGrabPartnerWithin = 1701;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Apron")
	FSD2AiChance ApronGrab;

	/** When he is in the ring without being the legal man, he leaves after one of these times (frames). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Illegal Man")
	FIntPoint LeavesAfter = FIntPoint(10, 300);
};

/** A CPU player who is not in the match: a manager, a man who was beaten, a friend who ran in */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2AiOutsider
{
	GENERATED_BODY()

	/** For how many frames he tries to get out of the ring at first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Outside", meta=(ClampMin=0))
	int32 LeavesFor = 30;

	/** How long he stays when he has come into the ring (frames). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Outside", meta=(ClampMin=0))
	int32 StaysFor = 300;

	/** What a manager still does where interference costs his man the match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Outside")
	TArray<ESD2CpuAction> DoesNoHarm;
};

/** A CPU player in an over the top rope match */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2AiRumble
{
	GENERATED_BODY()

	/** At his own ropes he throws a man over them, or hits one who hangs there, from this near. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Over The Top", meta=(ClampMin=0))
	int32 Within = 1400;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Over The Top")
	FSD2AiChance Throws;

	/** For so many frames after his arrival he is ready to reverse the first thing that comes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Over The Top", meta=(ClampMin=0))
	int32 ReadyFor = 90;
};

/** How near or far they do what (PS1 units; the ring measures 5760 from rope to rope) */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2AiDistances
{
	GENERATED_BODY()

	/** Near: he could grab him from here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances", meta=(ClampMin=0))
	int32 Near = 1700;

	/** Very near: he need not come any nearer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances", meta=(ClampMin=0))
	int32 VeryNear = 1000;

	/** Far: too far to run after him, and to dive at him off the top rope. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances", meta=(ClampMin=0))
	int32 Far = 4000;

	/** He can reverse something from here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances", meta=(ClampMin=0))
	int32 Reverse = 2000;

	/** At a run he strikes from here... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances|Running", meta=(ClampMin=0))
	int32 RunningStrike = 2000;

	/** ...and from here he answers a man who strikes or reaches for him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances|Running", meta=(ClampMin=0))
	int32 RunningAnswer = 2800;

	/** He waits for a runner who comes past him farther away than this (and not farther than near). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances|Running", meta=(ClampMin=0))
	int32 BesideTheRunner = 70;

	/** In the corner: from inside the ring... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances|Corner", meta=(ClampMin=0))
	int32 Corner = 800;

	/** ...and from outside. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances|Corner", meta=(ClampMin=0))
	int32 CornerOutside = 1100;

	/** Farther than this he has left it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances|Corner", meta=(ClampMin=0))
	int32 CornerLeft = 1400;

	/** So far from the middle of a side of the ring he can still get in there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances|Ropes", meta=(ClampMin=0))
	int32 Apron = 2180;

	/** At his own ropes... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances|Ropes", meta=(ClampMin=0))
	int32 Ropes = 1000;

	/** ...and in an over the top rope match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances|Ropes", meta=(ClampMin=0))
	int32 RopesOverTheTop = 1600;

	/** To jump over the ropes at somebody outside he goes farther away from them than this first... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances|Ropes", meta=(ClampMin=0))
	int32 RunUp = 3200;

	/** ...presses the strike from here... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances|Ropes", meta=(ClampMin=0))
	int32 RopeStrike = 1500;

	/** ...and jumps from here. Without a run-up he goes so near first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances|Ropes", meta=(ClampMin=0))
	int32 RopeJump = 800;

	/** In line with somebody. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances", meta=(ClampMin=0))
	int32 InLine = 100;

	/** He picks a thing up from here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances|Things", meta=(ClampMin=0))
	int32 PickUp = 1400;

	/** At the middle of the ring, or at the place where he sets up the ladder. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances|Things", meta=(ClampMin=0))
	int32 Middle = 400;

	/** So far from the middle he sets the ladder up; one that stands farther away he fetches again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances|Things", meta=(ClampMin=0))
	int32 Ladder = 1700;

	/** Before a door of the cell: so far to both sides of its middle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances|Cage And Cell", meta=(ClampMin=0))
	int32 CellDoorway = 400;

	/** He runs at a door of the cell and charges from here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances|Cage And Cell", meta=(ClampMin=0))
	int32 CellDoor = 1600;

	/** To climb the cell beside a door that is out he goes at least so far from its middle: before it he would walk in again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances|Cage And Cell", meta=(ClampMin=0))
	int32 BesideADoor = 1000;

	/** He walks to a man who climbs the cage from here (from farther away he runs)... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances|Cage And Cell", meta=(ClampMin=0))
	int32 Climber = 2800;

	/** ...and pulls him down from here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances|Cage And Cell", meta=(ClampMin=0))
	int32 PullDown = 800;

	/** He walks to a pin he wants to break from here (from farther away he runs), and strikes from here with a thing in his hands... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances|Breaking a Pin", meta=(ClampMin=0))
	int32 PinWalk = 2500;

	/** ...he also walks when the other man is nearer than this... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances|Breaking a Pin", meta=(ClampMin=0))
	int32 PinOther = 1000;

	/** ...and steps back when he is this near without facing him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances|Breaking a Pin", meta=(ClampMin=0))
	int32 PinBackOff = 565;
};

/** How they notice things and how long they stay with them */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2AiSenses
{
	GENERATED_BODY()

	/** They stand still for so many frames at the beginning of a match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Senses", meta=(ClampMin=0))
	int32 WakesAfter = 10;

	/** So often he thinks about his target (frames). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Senses", meta=(ClampMin=0))
	int32 PicksHisTargetEvery = 120;

	/** For so many frames he keeps walking his way before he turns by an eighth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Senses", meta=(ClampMin=0))
	int32 KeepsHisWayFor = 5;

	/** For so many frames he still goes straight after the way there was free. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Senses", meta=(ClampMin=0, ClampMax=255))
	int32 GoesStraightFor = 30;

	/** He goes back into the ring at this count. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Senses", meta=(ClampMin=0))
	int32 ReturnsAtCount = 5;

	/** A man who strikes is no target before his own press on the reversal button is so old (frames)... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Senses", meta=(ClampMin=0))
	int32 AttacksAStrikerFrom = 8;

	/** ...and one who reaches for him not before this frame of it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Senses", meta=(ClampMin=0))
	int32 AttacksAReacherFrom = 8;

	/** Up to this frame of it he sees that he could turn a reach for him round... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Senses", meta=(ClampMin=0))
	int32 ReversesAReachUntil = 7;

	/** ...in this one a strike of his own that was turned round... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Senses", meta=(ClampMin=0))
	int32 CountersACounterAt = 15;

	/** ...and in this one the hold that he is taken into out of a whip. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Senses", meta=(ClampMin=0))
	int32 CountersOutOfAWhipAt = 20;

	/** While he is doing something: he notices an attack that he could reverse. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Senses")
	FSD2AiChance NoticesAnAttack = FSD2AiChance(7);

	/** At a run: he answers a man who strikes or reaches for him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Senses")
	FSD2AiChance AnswersAtARun = FSD2AiChance(5);

	/** He runs at a man who climbs a corner. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Senses")
	FSD2AiChance RunsAtAClimber = FSD2AiChance(5);

	/** Straight at somebody is not farther beside him than this... (Angles: 4096 is all the way round.) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Senses|Angles", meta=(ClampMin=0, ClampMax=2048))
	int32 StraightAhead = 128;

	/** ...he still sees him before him... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Senses|Angles", meta=(ClampMin=0, ClampMax=2048))
	int32 InFront = 256;

	/** ...he faces him... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Senses|Angles", meta=(ClampMin=0, ClampMax=2048))
	int32 Faces = 512;

	/** ...and he does not turn his back on him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Senses|Angles", meta=(ClampMin=0, ClampMax=2048))
	int32 NotBehind = 1024;

	/** His target is hurt, badly hurt, nearly beaten: two parts of the body have less health than this... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Senses", meta=(ClampMin=0))
	int32 HurtBelow = 100;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Senses", meta=(ClampMin=0))
	int32 BadlyHurtBelow = 81;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Senses", meta=(ClampMin=0))
	int32 NearlyBeatenBelow = 46;

	/** ...or a single one less than this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Senses", meta=(ClampMin=0))
	int32 OnePartBelow = 20;
};

/** What they know about the floor around the ring (PS1 units from the middle of the ring; the announce table stands on the near side, the ramp
 *  comes in on the far one). Arenas without a ring have a map of their own (SD2ArenaData's CpuMap). */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2AiRingside
{
	GENERATED_BODY()

	/** Round the ring they do not walk nearer to it than this... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ringside|Way", meta=(ClampMin=0))
	int32 WalksNearest = 4750;

	/** ...and when they have come nearer, or begin, they first go out as far as this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ringside|Way", meta=(ClampMin=0))
	int32 WalksOut = 5050;

	/** They do not run nearer to it than this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ringside|Way", meta=(ClampMin=0))
	int32 RunsNearest = 4850;

	/** So far along a side they turn round the corner. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ringside|Way", meta=(ClampMin=0))
	int32 TurnsAt = 4850;

	/** Farther up the ramp than this they come back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ringside|Way", meta=(ClampMin=0))
	int32 ComesBackFrom = 6100;

	/** Beside the ring: so far to both sides of its middle... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ringside|Beside the Ring", meta=(ClampMin=0))
	int32 BesideHalf = 2400;

	/** ...and not farther away than this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ringside|Beside the Ring", meta=(ClampMin=0))
	int32 BesideOut = 6100;

	/** On the same side of the ring the way to somebody is free: from farther away than this... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ringside|Free Way", meta=(ClampMin=0))
	int32 SameSideFrom = 3800;

	/** ...to somebody who is farther away than this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ringside|Free Way", meta=(ClampMin=0))
	int32 SameSideTo = 3200;

	/** To somebody on the ramp - farther out than this... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ringside|Free Way", meta=(ClampMin=0))
	int32 RampFrom = 6200;

	/** ...and nearer to its middle than this... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ringside|Free Way", meta=(ClampMin=0))
	int32 RampHalf = 1500;

	/** ...the way is free only from the ramp's end: so far to both sides. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ringside|Free Way", meta=(ClampMin=0))
	int32 RampEnd = 1400;

	/** To somebody behind the announce table - farther out than this... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ringside|Free Way", meta=(ClampMin=0))
	int32 TableFrom = 6200;

	/** ...and nearer to its middle than this - the way is free only from there too. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ringside|Free Way", meta=(ClampMin=0))
	int32 TableHalf = 3400;

	/** The left and the right announce table: which of the arena's things they are. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ringside|Announce Table", meta=(ClampMin=0))
	int32 TableLeft = 6;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ringside|Announce Table", meta=(ClampMin=0))
	int32 TableRight = 7;

	/** Farther out than this on their side he goes to the ring between them... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ringside|Announce Table", meta=(ClampMin=0))
	int32 BehindTheTable = 6100;

	/** ...where there is a gap, so far to both sides of the middle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ringside|Announce Table", meta=(ClampMin=0))
	int32 TableGap = 750;
};

/** A computer player as the referee */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2AiReferee
{
	GENERATED_BODY()

	/** He begins to count a pin... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Referee")
	FSD2AiChance Counts = FSD2AiChance(5);

	/** ...of the man he has a grudge against... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Referee")
	FSD2AiChance CountsSlowly = FSD2AiChance(5);

	/** ...and of the other one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Referee")
	FSD2AiChance CountsFast = FSD2AiChance(7);

	/** For so many frames he fights back when somebody has hit him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Referee", meta=(ClampMin=0))
	int32 FightsBackFor = 150;
};

/** What all the computer players have in common (DA_SD2_AI). Each wrestler's own table of chances is in his data asset. */
UCLASS(BlueprintType)
class PRJSD_API USD2AiData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	/** The behaviour tree every one of them runs, and with it their blackboard. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Decisions")
	TObjectPtr<UBehaviorTree> Tree;

	/** The chances of a wrestler who has no table of his own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Decisions", meta=(RequiredAssetDataTags="RowStructure=/Script/PRJSD.SD2AiChance"))
	TObjectPtr<UDataTable> DefaultProfile;

	/** The chances of everybody who is not in the match, whoever he is: a manager, a man who was beaten, a friend who ran in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Decisions", meta=(RequiredAssetDataTags="RowStructure=/Script/PRJSD.SD2AiChance"))
	TObjectPtr<UDataTable> OutsiderProfile;

	/** What the numbers in the tables of chances mean: a row each for easy, normal and hard. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Decisions")
	TArray<FSD2CpuOdds> Odds;

	/** The actions: when he may do them, how long he tries, what ends them. One without a row goes on until it is done. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Decisions")
	TMap<ESD2CpuAction, FSD2CpuActionLimit> Limits;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Distances", meta=(ShowOnlyInnerProperties))
	FSD2AiDistances Distances;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Senses", meta=(ShowOnlyInnerProperties))
	FSD2AiSenses Senses;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Teams", meta=(ShowOnlyInnerProperties))
	FSD2AiTagPlay Tag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Teams", meta=(ShowOnlyInnerProperties))
	FSD2AiOutsider Outsider;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Teams", meta=(ShowOnlyInnerProperties))
	FSD2AiRumble Rumble;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ringside", meta=(ShowOnlyInnerProperties))
	FSD2AiRingside Ringside;

	/** Beside the ring: the place of each team's man... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ringside")
	TArray<FSD2RingsidePlace> TeamPlaces;

	/** ...and of each man who was beaten in a battle royal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ringside")
	TArray<FSD2RingsidePlace> BattleRoyalPlaces;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Referee", meta=(ShowOnlyInnerProperties))
	FSD2AiReferee Referee;

	/** Where a computer referee stands: a row for each corner his man can be nearest to (near left, far left, far right, near right). An
	 *  arena can have its own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Referee")
	TArray<FSD2RefereeCorners> RefereeCorners;

	/** the asset of the game's data (its defaults when there is none) */
	static const USD2AiData& Get();

	/** how often out of 256 something with that chance (0 to 7) happens */
	int32 GetOdds(int32 Difficulty, int32 Chance) const;

	/** the rows a table of chances has: what a decision tree can ask for */
	UFUNCTION()
	static TArray<FName> GetChanceNames();

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
