// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
//
// What the computer players' behaviour trees, blackboard and tables are made of: the things a computer player can do, the buttons that go
// with them, what he sees, and how likely he is to do something.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "Engine/DataTable.h"
#include "SD2CpuTypes.generated.h"

class ASD2Wrestler;

/**
 *  Something a computer player does for a while. The numbers are SD2's (AI+0xBC and +0xBA, jump tables 0x80012400 and 0x80012560); what each one
 *  does is in the SD2AiActions files.
 */
UENUM(BlueprintType)
enum class ESD2CpuAction : uint8
{
	None = 0,
	Press = 0x01,
	KeepPressing = 0x02,
	PressFiveTimes = 0x03,
	CircleTheTarget = 0x04,
	GoToTheTarget = 0x05,
	BackOff = 0x06,
	SideStep = 0x07,
	GoToACorner = 0x08						UMETA(DisplayName="Go to a Corner"),
	GoToTheMiddle = 0x09,
	RunAtTheTarget = 0x0A,
	RunAtTheTargetAndPress = 0x0B,
	StepAsideAndPress = 0x0C,
	/** Out through the ropes at his own side of the ring. */
	LeaveTheRing = 0x0D,
	StopRunning = 0x0E,
	/** To the head of somebody on the ground. */
	GoToTheHeadAndPress = 0x0F,
	/** To the legs of somebody on the ground. */
	GoToTheLegsAndPress = 0x10,
	Pin = 0x11,
	/** Goes to the target, waits a moment, then presses. */
	GoWaitAndPress = 0x12,
	GoWaitAndPressFiveTimes = 0x13,
	DiveOffTheCorner = 0x14,
	WhipAcrossTheRing = 0x15,
	/** With a partner on the apron: into their own corner. */
	WhipIntoTheCorner = 0x16,
	WhipIntoTheNearestRopes = 0x17,
	/** Outside: at the ring. */
	WhipAtTheRing = 0x18,
	/** Outside: along the ring. */
	WhipAlongTheRing = 0x1A,
	GetOutOfTheRunnersWay = 0x1B,
	WaitInTheRunnersWay = 0x1C,
	/** Off the far ropes, then a dive through or over those in front of the target outside. */
	RunTheRopes = 0x1D,
	RunTheRopesAndStrike = 0x1E,
	EnterTheRing = 0x1F,
	GoToTheTargetAndCover = 0x20,
	WalkRoundTheRing = 0x21,
	FollowOutside = 0x22,
	WalkAwayOutside = 0x23,
	RunAfterTheTargetOutside = 0x24,
	SwitchTheTarget = 0x25,
	FetchAThing = 0x26						UMETA(DisplayName="Fetch a Thing"),
	BreakThePin = 0x27,
	/** Round somebody on the ground. */
	GoToTheHead = 0x28,
	GoToTheLegs = 0x29,
	/** The grapple that puts somebody onto a table or into the casket. */
	GrappleForTheMatch = 0x2A,
	WalkRoundOneWay = 0x2C,
	WalkRoundTheOtherWay = 0x2D,
	RunRoundOneWay = 0x2E,
	RunRoundTheOtherWay = 0x2F,
	/** As the referee: only his own target is outside. */
	CountOutTheTarget = 0x30,
	CountOut = 0x31,
	CountOutSlowly = 0x32,
	CountThePinFast = 0x33,
	CountThePin = 0x34,
	CountThePinSlowly = 0x35,
	WaitAsTheReferee = 0x36,
	/** From outside, through the ropes at somebody in the ring. */
	ReachIn = 0x37,
	HeadHome = 0x38,
	TakeHisPlace = 0x39,
	ClimbTheLadder = 0x3A,
	SetUpTheLadder = 0x3B,
	RunOutOfTheCell = 0x3C,
	GoToTheMiddleAndPress = 0x3D,
	KnockTheTargetOffTheLadder = 0x3E,
	ClimbTheCell = 0x3F,
	ReachForTheTag = 0x45,
	GetOnTheApron = 0x46,
	LeaveTheApronAndWalk = 0x47,
	LeaveTheApron = 0x48,
	GoToThePartner = 0x49,
	Finisher = 0x4A,
	QuickSideStep = 0x4B,
	ClimbTheCage = 0x4C,
	PullTheClimberDown = 0x4D,
	ThrowTheThing = 0x4E,
	SaveThePartner = 0x4F,
	Grapple = 0x50,
	Tag = 0x52,
	Struggle = 0x53,
	Reverse = 0x54,
	/** Out through the ropes at the target's side of the ring. */
	LeaveTowardsTheTarget = 0x55,
	WaitAndPress = 0x56,
	WaitAndPressFiveTimes = 0x57,
	PressForTenFrames = 0x58,
};

/** The buttons of an action (FUN_8005333C). Where two are named, one of them by chance. */
UENUM(BlueprintType)
enum class ESD2CpuButtons : uint8
{
	None = 0								UMETA(DisplayName="-"),
	Cross = 0x01							UMETA(DisplayName="Cross"),
	CrossUp = 0x02							UMETA(DisplayName="Up + Cross"),
	CrossDown = 0x03						UMETA(DisplayName="Down + Cross"),
	CrossLeft = 0x04						UMETA(DisplayName="Left + Cross"),
	CrossRight = 0x05						UMETA(DisplayName="Right + Cross"),
	CrossSideways = 0x06					UMETA(DisplayName="Left Or Right + Cross"),
	CrossUpOrDown = 0x07					UMETA(DisplayName="Up Or Down + Cross"),
	CrossAnyWay = 0x08						UMETA(DisplayName="Any Direction + Cross"),
	Circle = 0x09							UMETA(DisplayName="Circle"),
	CircleUp = 0x0A							UMETA(DisplayName="Up + Circle"),
	CircleDown = 0x0B						UMETA(DisplayName="Down + Circle"),
	CircleLeft = 0x0C						UMETA(DisplayName="Left + Circle"),
	CircleRight = 0x0D						UMETA(DisplayName="Right + Circle"),
	CircleSideways = 0x0E					UMETA(DisplayName="Left Or Right + Circle"),
	CircleUpOrDown = 0x0F					UMETA(DisplayName="Up Or Down + Circle"),
	CircleAnyWay = 0x10						UMETA(DisplayName="Any Direction + Circle"),
	Cover = 0x11							UMETA(DisplayName="Down + Circle (Cover)"),
	Taunt = 0x12							UMETA(DisplayName="L2 (Taunt), With Left Or Without"),
	Reversal = 0x13							UMETA(DisplayName="Square + The Next Direction"),
	Triangle = 0x15							UMETA(DisplayName="Triangle"),
	WhipCircle = 0x16						UMETA(DisplayName="Circle (Whip)"),
	Square = 0x17							UMETA(DisplayName="Square"),
	HoldCircle = 0x18						UMETA(DisplayName="Circle (On The Ground)"),
	R1 = 0x19								UMETA(DisplayName="R1"),
	R2 = 0x1B								UMETA(DisplayName="R2"),
	R1Again = 0x1C							UMETA(DisplayName="R1 (Again)"),
	L1 = 0x1D								UMETA(DisplayName="L1"),
	StrikeDown = 0x1E						UMETA(DisplayName="Strike: Down + Cross"),
	StrikeDownLeft = 0x1F					UMETA(DisplayName="Strike: Down Left + Cross"),
	StrikeLeft = 0x20						UMETA(DisplayName="Strike: Left + Cross"),
	StrikeUpLeft = 0x21						UMETA(DisplayName="Strike: Up Left + Cross"),
	StrikeUp = 0x22							UMETA(DisplayName="Strike: Up + Cross"),
	StrikeUpRight = 0x23					UMETA(DisplayName="Strike: Up Right + Cross"),
	StrikeRight = 0x24						UMETA(DisplayName="Strike: Right + Cross"),
	StrikeDownRight = 0x25					UMETA(DisplayName="Strike: Down Right + Cross"),
};

/** the number of it: what the code hands on, and what SD2 writes down */
constexpr int32 operator+(ESD2CpuAction Action) { return (int32)Action; }
constexpr int32 operator+(ESD2CpuButtons Buttons) { return (int32)Buttons; }

/** What is going on between him and his target. Whatever he is in himself comes first. */
UENUM(BlueprintType)
enum class ESD2CpuSituation : uint8
{
	SelfNotReady							UMETA(DisplayName="He Is Not Ready Himself"),
	SelfDown								UMETA(DisplayName="He Is Down Or Dazed Himself"),
	SelfBusy								UMETA(DisplayName="He Is In The Middle Of Something Himself"),
	TargetStands							UMETA(DisplayName="The Target Stands"),
	TargetDazed								UMETA(DisplayName="The Target Is Dazed"),
	TargetInTheCorner						UMETA(DisplayName="The Target Is Dazed In The Corner"),
	TargetDown								UMETA(DisplayName="The Target Lies On The Ground"),
	TargetOnATable							UMETA(DisplayName="The Target Lies On A Table"),
	TargetInTheCasket						UMETA(DisplayName="The Target Is In The Casket"),
};

/** Where somebody is */
UENUM(BlueprintType)
enum class ESD2CpuPlace : uint8
{
	InTheRing,
	AtRingside,
	Backstage,
	OnTheCell,
};

/** A match that has something of its own to do */
UENUM(BlueprintType)
enum class ESD2CpuRule : uint8
{
	Tables,
	Ladder,
	Casket,
	Cage,
	Cell,
	Disqualification,
};

/**
 *  How likely a computer player is to do something, for each of the four states his target can be in, from fresh to nearly beaten. The numbers
 *  0 to 7 are columns of the table of odds in DA_SD2_AI, which has a row for easy, normal and hard; four times 15 = always.
 */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2AiChance : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Chance", meta=(ClampMin=0, ClampMax=15))
	int32 Fresh = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Chance", meta=(ClampMin=0, ClampMax=15))
	int32 Hurt = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Chance", meta=(ClampMin=0, ClampMax=15))
	int32 BadlyHurt = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Chance", meta=(ClampMin=0, ClampMax=15))
	int32 NearlyBeaten = 0;

	FSD2AiChance() = default;
	explicit FSD2AiChance(int32 Always) : Fresh(Always), Hurt(Always), BadlyHurt(Always), NearlyBeaten(Always) {}

	/** the four digits as SD2's weights have them (0xFFFF = always, without asking the random numbers) */
	uint16 GetWeight() const { return (uint16)((Fresh & 15) | (Hurt & 15) << 4 | (BadlyHurt & 15) << 8 | (NearlyBeaten & 15) << 12); }
};

/** One row of the table of odds: how often out of 256 something with chance 0, 1, ... 7 happens */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CpuOdds
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Odds", meta=(ClampMin=0, ClampMax=255))
	TArray<int32> OutOf256;

	/** On the cage he pulls himself up every so many frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Odds", meta=(ClampMin=1))
	int32 ClimbsEvery = 3;
};

/** What can end an action. (The value is the number of its bit in SD2: FUN_8005A1BC) */
UENUM(BlueprintType)
enum class ESD2CpuEnd : uint8
{
	/** His target or the other man is near him - as soon as that counts (NearCountsAfter). */
	SomebodyIsNear = 0,
	/** He stands right in front of his target. */
	HeStandsBeforeHisTarget = 1,
	/** One of the two is outside, the other is not. */
	TheyAreApart = 2,
	/** It has had its time (Frames). */
	TimeIsUp = 3,
	/** He walks against a wall or the ropes. */
	SomethingIsInHisWay = 4,
	/** He has come to the corner he was going to. */
	HeIsAtTheCorner = 5,
	/** His target is not on the ladder any more. */
	TargetLeftTheLadder = 6,
	/** His target lies on the ground, on a table or in the casket. */
	TargetIsDown = 7,
	/** Somebody has his target in a hold. */
	TargetIsHeld = 8,
	/** He does not face his target any more. */
	TargetIsNotInFront = 9,
	/** He was running and does not run any more. */
	HeStoppedRunning = 10,
	/** He neither stands nor walks nor carries something. */
	HeIsNotFree = 11,
	/** Somebody hits him. */
	HeIsHit = 12,
	/** The same as near, from less far away. */
	SomebodyIsVeryNear = 13,
	/** His target outside has gone away from the side of the ring he stood at. */
	TargetLeftTheRingside = 14,
	/** He stands or walks, but not in the corner any more. */
	HeLeftTheCorner = 15,
	/** Both are in the ring, or both are not. */
	TheyAreTogether = 16,
	/** He does not look straight at his target any more. */
	TargetIsNotStraightAhead = 17,
	/** He is not outside (any more). */
	HeIsInside = 18,
	/** His target is no longer down and stunned. */
	TargetHasRecovered = 19,
	/** Somebody else is in the corner where his target is. */
	TheCornerIsTaken = 20,
	/** What he was fetching cannot be used any more. */
	TheThingIsGone = 21,
	TargetIsFar = 22,
	/** His series of strikes is over. */
	HisSeriesIsOver = 23,
	HeIsOutside = 24,
	/** He stands at the head of a man on the ground. */
	HeIsAtTheHead = 25,
	/** He stands at the legs of a man on the ground. */
	HeIsAtTheLegs = 26,
	HeHasAThing = 27								UMETA(DisplayName="He Has a Thing"),
	HeIsNotInTheRing = 28,
	/** The referee has counted so far that he has to go back into the ring. */
	TheRefereeCounts = 29,
	/** He notices an attack that he could reverse. */
	AnAttackIsComing = 30							UMETA(DisplayName="An Attack Is Coming"),
};

/** What ends an action or a step of it: any of these */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CpuEnds
{
	GENERATED_BODY()

	/** Which step it is, in words. Only a note. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Action")
	FString Step;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Action")
	TArray<ESD2CpuEnd> When;

	/** as SD2 has them: a bit for each */
	uint32 GetBits() const;
};

/** What holds for one of the actions: when he may do it at all, how long he tries, what ends it */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CpuActionLimit
{
	GENERATED_BODY()

	/** Only in a match with one of these. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Action")
	TArray<ESD2CpuRule> OnlyWith;

	/** Never in a match with one of these. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Action")
	TArray<ESD2CpuRule> NeverWith;

	/** Only while he is in one of these places. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Action")
	TArray<ESD2CpuPlace> OnlyFrom;

	/** Never while he is in one of these places. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Action")
	TArray<ESD2CpuPlace> NeverFrom;

	/** What he does instead when his target is in something that cannot be reversed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Action")
	ESD2CpuAction IfNotReversible = ESD2CpuAction::None;

	/** It begins in the frame it is chosen in; everything else begins a frame later. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Action")
	bool bAtOnce = false;

	/** He tries it for so many frames (when its time can be up)... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Action", meta=(ClampMin=0))
	int32 Frames = 0;

	/** ...and up to so many more, thrown each time. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Action", meta=(ClampMin=0, ClampMax=255))
	int32 FramesMore = 0;

	/** In a match with one of these he tries it so many frames longer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Action")
	TMap<ESD2CpuRule, int32> FramesLonger;

	/** Something he does again and again: every so many frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Action", meta=(ClampMin=0))
	int32 Every = 0;

	/** For so many frames it does not matter that somebody is near. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Action", meta=(ClampMin=0))
	int32 NearCountsAfter = 0;

	/** What ends it. An action of several steps has a row for each. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Action", meta=(TitleProperty="Step"))
	TArray<FSD2CpuEnds> Ends;
};

/** One of the things to choose from at a leaf of the decision trees */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CpuOption
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Option")
	ESD2CpuAction Action = ESD2CpuAction::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Option")
	ESD2CpuButtons Buttons = ESD2CpuButtons::None;

	/** How likely it is: the row of this name in his own table of chances (the CPU profile of his data asset). None = the chance below. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Option", meta=(GetOptions="/Script/PRJSD.SD2AiData.GetChanceNames"))
	FName Chance;

	/** The same chance for everybody. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Option")
	FSD2AiChance ForAll;

	/** Not while he has a thing in his hands. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Option")
	bool bEmptyHands = false;

	/** Only while this is true on the blackboard (none = always). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Option")
	FBlackboardKeySelector OnlyIf;

	FSD2CpuOption() { OnlyIf.AllowNoneAsValue(true); }
};

/**
 *  What a computer player knows, renewed in every frame of the match. The blackboard of the behaviour trees (BB_SD2_Wrestler) has a key for each
 *  of these, with the same name (without the b): the importer makes the keys from this struct.
 */
USTRUCT()
struct PRJSD_API FSD2CpuView
{
	GENERATED_BODY()

	/** The computer plays him in this frame. It does not when a player has him, and before the match has really begun. */
	UPROPERTY(EditAnywhere, Category="Frame")
	bool bPlays = false;

	/** What he has to do now, whatever he was doing (a pin to break, a count to beat, a finisher to follow up). */
	UPROPERTY(EditAnywhere, Category="Frame")
	ESD2CpuAction ForcedAction = ESD2CpuAction::None;

	/** What he is doing. */
	UPROPERTY(EditAnywhere, Category="Frame")
	ESD2CpuAction Action = ESD2CpuAction::None;

	/** The buttons that go with it. */
	UPROPERTY(EditAnywhere, Category="Frame")
	ESD2CpuButtons ActionButtons = ESD2CpuButtons::None;

	/** How well he plays: 0 easy, 1 normal, 2 hard. */
	UPROPERTY(EditAnywhere, Category="Frame")
	int32 Difficulty = 0;

	/** The buttons on his pad in this frame. */
	UPROPERTY(EditAnywhere, Category="Frame")
	int32 Pad = 0;

	/** What is going on between him and his target. */
	UPROPERTY(EditAnywhere, Category="Both")
	ESD2CpuSituation Situation = ESD2CpuSituation::SelfNotReady;

	/** From his pelvis to his target's (PS1 units, 1000 = 1 m). */
	UPROPERTY(EditAnywhere, Category="Both")
	int32 Distance = 0;

	/** Where his target is: 4096 = a full turn, 0 = towards the camera. */
	UPROPERTY(EditAnywhere, Category="Both")
	int32 Angle = 0;

	/** He looks at his target (45 degrees to each side). */
	UPROPERTY(EditAnywhere, Category="Both")
	bool bFacesTarget = false;

	/** His target is in front of him (90 degrees to each side). */
	UPROPERTY(EditAnywhere, Category="Both")
	bool bTargetInFront = false;

	/** His target has him in front of itself (90 degrees to each side). */
	UPROPERTY(EditAnywhere, Category="Both")
	bool bTargetFacesHim = false;

	/** Nothing stands between the two of them. */
	UPROPERTY(EditAnywhere, Category="Both")
	bool bWayIsClear = false;

	/** He is free to do something. */
	UPROPERTY(EditAnywhere, Category="Self")
	bool bSelfFree = false;

	UPROPERTY(EditAnywhere, Category="Self")
	ESD2CpuPlace SelfPlace = ESD2CpuPlace::InTheRing;

	/** He is neither in the ring nor on top of the cell. */
	UPROPERTY(EditAnywhere, Category="Self")
	bool bSelfOutside = false;

	/** He has a thing in his hands. */
	UPROPERTY(EditAnywhere, Category="Self")
	bool bSelfCarries = false;

	/** He stands on top of the ladder. */
	UPROPERTY(EditAnywhere, Category="Self")
	bool bSelfOnTheLadder = false;

	/** He stands on a table. */
	UPROPERTY(EditAnywhere, Category="Self")
	bool bSelfOnATable = false;

	/** The ropes on his side of the ring are near. */
	UPROPERTY(EditAnywhere, Category="Self")
	bool bSelfNearTheRopes = false;

	/** Whom he goes for. */
	UPROPERTY(EditAnywhere, Category="Target")
	TObjectPtr<ASD2Wrestler> Target;

	UPROPERTY(EditAnywhere, Category="Target")
	ESD2CpuPlace TargetPlace = ESD2CpuPlace::InTheRing;

	/** His target is neither in the ring nor on top of the cell. */
	UPROPERTY(EditAnywhere, Category="Target")
	bool bTargetOutside = false;

	/** How hurt his target is: 0 fresh, 3 nearly beaten. */
	UPROPERTY(EditAnywhere, Category="Target")
	int32 TargetDamage = 0;

	/** His target can be hit. */
	UPROPERTY(EditAnywhere, Category="Target")
	bool bTargetCanBeHit = false;

	/** His target can be grabbed. */
	UPROPERTY(EditAnywhere, Category="Target")
	bool bTargetCanBeGrabbed = false;

	/** His target lies there stunned. */
	UPROPERTY(EditAnywhere, Category="Target")
	bool bTargetStunned = false;

	/** His target stands on top of the ladder. */
	UPROPERTY(EditAnywhere, Category="Target")
	bool bTargetOnTheLadder = false;

	/** His target sits in the corner. */
	UPROPERTY(EditAnywhere, Category="Target")
	bool bTargetSitsInTheCorner = false;

	/** His target runs. */
	UPROPERTY(EditAnywhere, Category="Target")
	bool bTargetRuns = false;

	/** Somebody has whipped his target. */
	UPROPERTY(EditAnywhere, Category="Target")
	bool bTargetWhipped = false;

	/** His target comes off the ropes. */
	UPROPERTY(EditAnywhere, Category="Target")
	bool bTargetOffTheRopes = false;

	/** His target runs, whipped, and not just past him on one side. */
	UPROPERTY(EditAnywhere, Category="Target")
	bool bTargetRunsHisWay = false;
};
