// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2StateMotions.generated.h"

/** Motions by their numbers, the first and the last included. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MotionRange
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 First = INDEX_NONE;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Last = INDEX_NONE - 1;

	bool Has(int32 Motion) const { return Motion >= First && Motion <= Last; }
};

/** Motions that mean the same to a rule of the game. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MotionSet
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions", meta=(TitleProperty="{First} - {Last}"))
	TArray<FSD2MotionRange> Ranges;

	bool Has(int32 Motion) const
	{
		for (const FSD2MotionRange& R : Ranges)
		{
			if (R.Has(Motion))
			{
				return true;
			}
		}
		return false;
	}
};

/** What the computer players and the referee see of a wrestler: the bits of his state word (W+0x224), the lowest first. SD2State has them as
 *  masks. */
UENUM(BlueprintType)
enum class ESD2ManState : uint8
{
	Stands = 0,		// free to act, empty-handed or with a thing in his hands
	Walks,
	Runs,
	Dazed,		// on his feet
	FaceUp,
	FaceDown,
	LiesOnATable,
	OnTheRopes,
	DazedInTheCorner,
	InTheCasket,
	SitsInTheCorner,
	HasAThing,		// in his hands
	PicksUp,
	Strikes,
	Reaches,		// for a hold
	StandsOnATable,
	OffTheRopes,
	PushesOffTheRopes,		// the ropes behind him
	OnTheTopRope,
	ClimbsTheCorner,
	IsHit,
	CaughtStriking,		// his strike was reversed
	OnLadderOrCage,
	IsWhipped,
	IsHeld,		// one of the two in a hold
	Taunts,
	Pins,
	Guards,
	GetsUp,
	OnTheApron,
	ReachesForTheTag,
	Tags,
};

/** What a motion says about the man who starts it. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2StateRule
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="State")
	ESD2ManState State = ESD2ManState::Stands;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="State")
	FSD2MotionSet Motions;
};

/** On his feet. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2FeetMotions
{
	GENERATED_BODY()

	/** The stance of a man whose moveset names none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Stance = INDEX_NONE;

	/** The stance of a man with a beaten part of the body. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 HurtStance = INDEX_NONE;

	/** All stances. A man in one of them stands and can do anything. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange Stances;

	/** Walking, whichever way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange Walks;

	/** Walking the way he looks: out of the match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 WalksAhead = INDEX_NONE;

	/** Dazed on his feet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Dazed = INDEX_NONE;

	/** Taunts. After a second he can go on with something else. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet Taunts;

	/** Motions of the entrances. In a match they play without their cameras. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange ShowMotions;

	/** The guard: held in take 0, let down in take 1, the reversal tap in take 2. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Guards = INDEX_NONE;

	/** A blow on his guard, one of these is drawn. The first is also that of a thing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	TArray<int32> GuardStruck;

	/** Reaches for a man to grab him (take 1: in under the ropes). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Reaches = INDEX_NONE;

	/** Reaches for a man on the floor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 ReachesDown = INDEX_NONE;

	/** Bends down for a thing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 PicksUp = INDEX_NONE;

	/** The thing is gone when his hands get there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 GrabsAtNothing = INDEX_NONE;

	/** His strike at a man who pins somebody. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 BreaksUpAPin = INDEX_NONE;

	/** Runs into a ladder that falls over. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Stumbles = INDEX_NONE;
};

/** Running. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2RunMotions
{
	GENERATED_BODY()

	/** The run (take 2: he stops). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Runs = INDEX_NONE;

	/** The charge with the shoulder: takes the other man down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Charges = INDEX_NONE;

	/** Reaches for a man on the run. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Reaches = INDEX_NONE;

	/** A roll forward out of the run. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Rolls = INDEX_NONE;

	/** Trips over a man on his hands and knees (track 1: that man). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 TripsOverHim = INDEX_NONE;

	/** Cross while he falls over him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 StrikesAfterIt = INDEX_NONE;

	/** Circle while he falls over him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 GrabsAfterIt = INDEX_NONE;

	/** Two runners meet head on (both tracks). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Collide = INDEX_NONE;

	/** Crashes into a wall, the barricade, the cage. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 HitsAWall = INDEX_NONE;
};

/** On the floor. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2DownMotions
{
	GENERATED_BODY()

	/** Lies on his back (take 1: holds the hurt part). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 OnHisBack = INDEX_NONE;

	/** Lies on his front (take 1: holds the hurt part). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 OnHisFront = INDEX_NONE;

	/** On his hands and knees. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 OnHisKnees = INDEX_NONE;

	/** The three of them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange Lies;

	/** Rolls about on the mat, one of these is drawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	TArray<int32> SellsShort;

	/** The same for a man badly stunned. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	TArray<int32> SellsLong;

	/** All of these: he counts as lying whatever his body does. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange Sells;

	/** Is hit while he lies on his back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 HitOnHisBack = INDEX_NONE;

	/** Is hit while he lies on his front. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 HitOnHisFront = INDEX_NONE;

	/** Is hit while he is on his hands and knees. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 HitOnHisKnees = INDEX_NONE;

	/** Gets up from his back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 UpFromHisBack = INDEX_NONE;

	/** Gets up from his front. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 UpFromHisFront = INDEX_NONE;

	/** The ways up in which nothing else is asked of him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange Rises;

	/** Hit in one of these he is carried on, facing up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet RisesFromHisBack;

	/** Hit in one of these he is carried on, facing down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet RisesFromHisFront;

	/** Carried on by a blow while he gets up from his back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 HitRisingFromHisBack = INDEX_NONE;

	/** Carried on by a blow while he gets up from his front. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 HitRisingFromHisFront = INDEX_NONE;

	/** Rolls out of the way, and up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Rolls = INDEX_NONE;
};

/** In the air. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2AirMotions
{
	GENERATED_BODY()

	/** Knocked off something, he falls (take 1: onto his face). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 FliesBack = INDEX_NONE;

	/** Lands from it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Lands = INDEX_NONE;

	/** Motions that begin where his body is, on the ground of that place. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet FromTheBody;
};

/** At the ropes. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2RopeMotions
{
	GENERATED_BODY()

	/** Runs into the ropes and comes back off them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 ComesOff = INDEX_NONE;

	/** Pushes himself off the ropes behind him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 PushesOff = INDEX_NONE;

	/** Hangs in the ropes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Hangs = INDEX_NONE;

	/** Knocked or whipped into them, he hangs there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Caught = INDEX_NONE;

	/** Is hit while he hangs there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 HitThere = INDEX_NONE;

	/** He hangs in the ropes: more slender, stun goes on, only certain moves reach him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet Hanging;

	/** Rolls out under the bottom rope. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 RollsOut = INDEX_NONE;

	/** Through the ropes to the floor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 FallsThrough = INDEX_NONE;

	/** Over the top rope to the floor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 FallsOver = INDEX_NONE;

	/** A blow sends him over the top rope. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 KnockedOver = INDEX_NONE;

	/** Whipped into the apron, he slides in under the bottom rope. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 SlidesIn = INDEX_NONE;

	/** Runs at the apron and in through the ropes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 RunsIn = INDEX_NONE;

	/** Outside the square of the ropes he still counts as in the ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet StillInTheRing;
};

/** Tag partners on the apron. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ApronMotions
{
	GENERATED_BODY()

	/** Waits at the left or right side of the ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 WaitsAtTheSides = INDEX_NONE;

	/** Waits at the near or far side of the ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 WaitsFrontOrBack = INDEX_NONE;

	/** Both. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange Waits;

	/** Along the apron. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 StepsOneWay = INDEX_NONE;

	/** Along the apron, the other way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 StepsTheOtherWay = INDEX_NONE;

	/** Holds his hand out over the ropes (take 4: takes it back). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 ReachesForTheTag = INDEX_NONE;

	/** Strikes over the ropes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Strikes = INDEX_NONE;

	/** One of these is drawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	TArray<int32> Taunts;

	/** The two men tag (track 1: the man who comes in). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Tag = INDEX_NONE;

	/** From the ring back out to his place. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 GoesOut = INDEX_NONE;

	/** From the floor up to his place. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 ClimbsUp = INDEX_NONE;

	/** From the floor up to it round the post. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 ClimbsRoundThePost = INDEX_NONE;

	/** Is hit there, one of these is drawn; the last one when nobody may leave the ring, and when he is grabbed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	TArray<int32> Hits;

	/** In one of these he takes the hits above. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet HitThere;

	/** In one of these a grab only throws him down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet HasNoHold;

	/** The camera and the men in the ring leave him out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet NotFilmed;
};

/** In a corner and on top of it. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CornerMotions
{
	GENERATED_BODY()

	/** Dazed with his back to the turnbuckles. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet BackToIt;

	/** Dazed with his face to the turnbuckles. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet FaceToIt;

	/** Dazed with his back to them, once he is there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 LeansOnIt = INDEX_NONE;

	/** Sent into them back first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 HitsItBackFirst = INDEX_NONE;

	/** Sent into them face first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 HitsItFaceFirst = INDEX_NONE;

	/** Slumped down in the corner. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Sits = INDEX_NONE;

	/** Dazed there, whichever way, and slumped down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange Dazed;

	/** Down into sitting. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 SlumpsDown = INDEX_NONE;

	/** A hard blow with his back to them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 BigHit = INDEX_NONE;

	/** A blow with his back to them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 SmallHit = INDEX_NONE;

	/** A blow with his face to them, one of these is drawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	TArray<int32> HitsFromBehind;

	/** A blow while he sits there, one of these is drawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	TArray<int32> HitsWhileSitting;

	/** Up out of the corner. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 GetsUp = INDEX_NONE;

	/** Up the turnbuckles from the mat (take 0: the first step). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 ClimbsUp = INDEX_NONE;

	/** Up the turnbuckles out of a run. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 RunsUp = INDEX_NONE;

	/** Up the turnbuckles where nobody may leave the ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 ClimbsBackwards = INDEX_NONE;

	/** Up the turnbuckles from the floor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 ClimbsFromOutside = INDEX_NONE;

	/** Stands on top. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet OnTop;

	/** On top, looking into the ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 OnTopFacingIn = INDEX_NONE;

	/** On top, his back to the ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 OnTopFacingOut = INDEX_NONE;

	/** Down again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 StepsDown = INDEX_NONE;

	/** The taunt on top. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Taunts = INDEX_NONE;

	/** Knocked off the top into the ring, one of these is drawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	TArray<int32> KnockedOff;

	/** The same for a man who looks out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 KnockedOffBackwards = INDEX_NONE;
};

/** Blows that put him down (the ones that only stagger him are drawn from the lists of DA_SD2_Combat). */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2HitMotions
{
	GENERATED_BODY()

	/** Knocked down from the front. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange KnockedDown;

	/** Staggers back from a blow. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet Staggers;

	/** The next blow while he staggers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 FallsStaggering = INDEX_NONE;

	/** A blow to the left leg. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 LeftLeg = INDEX_NONE;

	/** A blow to the right leg. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 RightLeg = INDEX_NONE;

	/** From his right side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 ToTheLeft = INDEX_NONE;

	/** From his left side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 ToTheRight = INDEX_NONE;

	/** A hard blow from behind, or a thing that flies into him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 FromBehind = INDEX_NONE;

	/** A runner is hit low. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 RunnerTripped = INDEX_NONE;

	/** A runner is hit, one of these is drawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	TArray<int32> RunnerDown;

	/** What the first two strikes of a combination always give, so that the next one connects. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 InACombo = INDEX_NONE;

	/** Hit on the body, from the front. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	TArray<int32> Body;

	/** Falls back: onto a table or a casket behind him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet ForwardOntoAThing;

	/** Falls forward: onto a table or a casket in front of him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet BackOntoAThing;
};

/** Holds every man knows (the moves themselves are in the movesets). */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2HoldMotions
{
	GENERATED_BODY()

	/** The Irish whip. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Whip = INDEX_NONE;

	/** For a man who leans face first in the corner. It has no motion, only a record and its stun: the hold follows at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 WhipFromBehind = INDEX_NONE;

	/** The man who should be whipped whips. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 WhipTurnedRound = INDEX_NONE;

	/** He keeps his hand and goes on with this when Circle was pressed during the whip. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 FromTheWhipByCircle = INDEX_NONE;

	/** The same with Cross. The other man can turn it round. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 FromTheWhipByCross = INDEX_NONE;

	/** The same with Square. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 FromTheWhipBySquare = INDEX_NONE;

	/** Outside the ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 WhipIntoTheBarricade = INDEX_NONE;

	/** From the floor at a man in the ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 PullsToTheRopes = INDEX_NONE;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 PullsToTheRopesFromBehind = INDEX_NONE;

	/** The same with the stick: out to the floor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 PullsOut = INDEX_NONE;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 PullsOutFromBehind = INDEX_NONE;

	/** A man on top of the turnbuckles is thrown down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Superplex = INDEX_NONE;

	/** Turns a lying man over first: from behind him, from in front of him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	TArray<int32> OntoHisBack;

	/** The same the other way round: from in front of him, from behind him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	TArray<int32> OntoHisFront;

	/** Picks up a man who lies on his back, from his head. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 LiftsByTheHead = INDEX_NONE;

	/** A man who lies on his front. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 LiftsByTheHeadFaceDown = INDEX_NONE;

	/** From his legs, on his back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 LiftsByTheLegs = INDEX_NONE;

	/** From his legs, on his front. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 LiftsByTheLegsFaceDown = INDEX_NONE;

	/** All four: Circle takes him into another hold. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet Lifts;

	/** I QUIT: the microphone is held out to him, from his head. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 AsksAtHisHead = INDEX_NONE;

	/** The same from his legs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 AsksAtHisLegs = INDEX_NONE;

	/** Moves with a way of their own between the hold and the drop. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet LongDrops;
};

/** Reversals and what a charge makes of the man it meets. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CounterMotions
{
	GENERATED_BODY()

	/** A strike is caught. The other man can turn it round again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Hold = INDEX_NONE;

	/** A kick is caught. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Kick = INDEX_NONE;

	/** A strike or a reach on the run is caught. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Strike = INDEX_NONE;

	/** A man who runs at him is caught. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Runner = INDEX_NONE;

	/** A charge is caught, or a runner by the reversal tap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Charge = INDEX_NONE;

	/** A man behind him is caught. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 FromBehind = INDEX_NONE;

	/** A grapple is turned round. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Grapple = INDEX_NONE;

	/** A man who hangs in the ropes throws the other one over them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 OverTheRopes = INDEX_NONE;

	/** A man in the corner turns it round. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Corner = INDEX_NONE;

	/** A lying man catches one who stands at his head. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 LyingAtTheHead = INDEX_NONE;

	/** A lying man catches one who stands at his legs, or a man who sits in the corner. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 LyingAtTheLegs = INDEX_NONE;

	/** The hold out of the whip (Cross), turned round by the man who is held. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 FromTheWhipTurnedRound = INDEX_NONE;

	/** The charge takes a man down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Takedown = INDEX_NONE;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 TakedownOfARunner = INDEX_NONE;

	/** He was striking, one of these is drawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	TArray<int32> TakedownOfAStriker;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 TakedownFromBehind = INDEX_NONE;

	/** Into a man with his back to the turnbuckles. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 TakedownInTheCorner = INDEX_NONE;
};

/** With a thing in his hands. The take is the class of the thing, the thing plays track 1. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CarryMotions
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Stands = INDEX_NONE;

	/** Stands and walks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange Walks;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Runs = INDEX_NONE;

	/** Takes it up from the floor, or another one from under the ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Takes = INDEX_NONE;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Throws = INDEX_NONE;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 ThrowsOnTheRun = INDEX_NONE;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 SwingsOnTheRun = INDEX_NONE;

	/** All swings on the spot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange Swings;

	/** The swing at a man on the floor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 StrikesDown = INDEX_NONE;

	/** Into the ring with it, or up out of a pit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 IntoTheRing = INDEX_NONE;

	/** Out of the ring with it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 OutOfTheRing = INDEX_NONE;

	/** Hops over a ledge with it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 OverALedge = INDEX_NONE;

	/** Has it in his hands when the match begins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 AtTheBell = INDEX_NONE;

	/** The thing is in his hands: let go of, it falls. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet InHands;

	/** The thing plays its own part of the motion. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet TakesPart;

	/** A big thing in his hands pushes people away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet InTheWay;

	/** The thing keeps still in it and is in nobody's way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet HeldStill;

	/** What the computer players take for a man with a weapon. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange HasIt;
};

/** On a table and through it. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2TableMotions
{
	GENERATED_BODY()

	/** Lies on it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Lies = INDEX_NONE;

	/** Whipped into it from the side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 FallsOnto = INDEX_NONE;

	/** Whipped into it from one end. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 FallsOntoTheEnd = INDEX_NONE;

	/** Rolls off it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 GetsOff = INDEX_NONE;

	/** Is hit while he lies on it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Hit = INDEX_NONE;

	/** A dive puts him through it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 DivedThrough = INDEX_NONE;

	/** Stands on it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Stands = INDEX_NONE;

	/** Up onto it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 ClimbsUp = INDEX_NONE;

	/** Slammed through it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Slammed = INDEX_NONE;

	/** The same with the stick by a man who knows the move below. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Powerbombed = INDEX_NONE;

	/** The same with the stick by everybody else. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Thrown = INDEX_NONE;

	/** The move that makes the difference. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 PowerbombMove = INDEX_NONE;

	/** The three of them (take 90 and up: the table holds). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet Through;

	/** His place is that of the table. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange On;

	/** He is not done with it yet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet Busy;

	/** Somebody is on the thing, in it or under it: let go of, it comes to rest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet Under;
};

/** With a ladder. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2LadderMotions
{
	GENERATED_BODY()

	/** Out of his hands: he sets it up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 SetsItUp = INDEX_NONE;

	/** Up the ladder. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 ClimbsUp = INDEX_NONE;

	/** Stands on top. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 OnTop = INDEX_NONE;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 ReachesForThePrize = INDEX_NONE;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 JumpsForThePrize = INDEX_NONE;

	/** Down again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 StepsDown = INDEX_NONE;

	/** At the man on the other side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Strikes = INDEX_NONE;

	/** The same with the stick. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Pushes = INDEX_NONE;

	/** All motions on a ladder. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange Ladder;

	/** He is on it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange Up;

	/** His place is that of the ladder. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet UpWithIt;

	/** What the computer players take for a man on the ladder. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet AtTheTop;

	/** The camera shows the prize too. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet PrizeInView;

	/** It falls on him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 FallsOnHim = INDEX_NONE;

	/** Lies under it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Lies = INDEX_NONE;

	/** Is hit while he lies under it, one of these is drawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	TArray<int32> HitsUnderIt;

	/** Out from under it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 GetsOut = INDEX_NONE;
};

/** With the casket. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CasketMotions
{
	GENERATED_BODY()

	/** Lies in it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Lies = INDEX_NONE;

	/** Into it over the long side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 FallsIn = INDEX_NONE;

	/** Into it from one end. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 FallsInFromTheEnd = INDEX_NONE;

	/** Is hit, the lid stays open. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Hit = INDEX_NONE;

	/** The lid is closed on him: he has lost. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Closed = INDEX_NONE;

	/** Out of it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 GetsOut = INDEX_NONE;

	/** All of them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange All;

	/** The casket plays its part. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange In;

	/** Its lid moves with him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet ItMoves;

	/** He can be reached like a man on the floor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet LiesReady;

	/** The same from the second frame on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet FallsReady;

	/** A blow may close the lid on him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet CanBeClosed;
};

/** On the wall of the steel cage. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CageMotions
{
	GENERATED_BODY()

	/** From the mat onto the wall. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 StartsUp = INDEX_NONE;

	/** Up the wall. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Climbs = INDEX_NONE;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Hangs = INDEX_NONE;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 OverTheTop = INDEX_NONE;

	/** On the top. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 OnTop = INDEX_NONE;

	/** Down outside: he escapes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 DownTheOtherSide = INDEX_NONE;

	/** Falls off it, shaken or hit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 ShakenOff = INDEX_NONE;

	/** Lands from that. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 LandsOnHisBack = INDEX_NONE;

	/** Lets go himself. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 JumpsDown = INDEX_NONE;

	/** Lands from that. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Lands = INDEX_NONE;

	/** Held on the wall, which swings. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet OnTheWall;

	/** Not held on it any more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange AtTheTop;

	/** A blow or a grab brings him down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet Climbing;

	/** All motions on the wall. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange Cage;
};

/** With the cell. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CellMotions
{
	GENERATED_BODY()

	/** Into the door from inside. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 HitsTheDoor = INDEX_NONE;

	/** Up the wall to the roof. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 ClimbsUp = INDEX_NONE;

	/** From the roof down again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 ClimbsDown = INDEX_NONE;

	/** A slam breaks the roof. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 ThroughTheRoof = INDEX_NONE;

	/** A strike at the edge is caught. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 ThrownOffTheRoof = INDEX_NONE;

	/** Teeters at the edge of the roof. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 AtTheEdgeFacingIn = INDEX_NONE;

	/** The same, looking out. Also a runner who gets there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 AtTheEdgeFacingOut = INDEX_NONE;
};

/** Steps and pits. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2BackstageMotions
{
	GENERATED_BODY()

	/** Up onto something, up out of a pit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 ClimbsUp = INDEX_NONE;

	/** Over a ledge, down from something. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 HopsDown = INDEX_NONE;
};

/** What only a special referee does. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2RefereeMotions
{
	GENERATED_BODY()

	/** Counts a pin (take 1: a slap on the mat, take 2: it is broken, take 3: three). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 CountsAPin = INDEX_NONE;

	/** Counts a man outside the ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 CountsOut = INDEX_NONE;

	/** Without the stick, then by its direction: down, left, up, right. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	TArray<int32> Gestures;
};

/** Motions of the things themselves. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ThingMotions
{
	GENERATED_BODY()

	/** Lies there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Rests = INDEX_NONE;

	/** Stands there: a ladder set up, a thing on a shelf. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Stands = INDEX_NONE;

	/** Flies through the air. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Flies = INDEX_NONE;

	/** Slides over the floor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 Slides = INDEX_NONE;

	/** The door and the roof of the cell in their place. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 InItsFrame = INDEX_NONE;

	/** A ladder falls over. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	int32 FallsOver = INDEX_NONE;
};

/** The kinds of moves, by the numbers SD2 has given them. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MoveMotions
{
	GENERATED_BODY()

	/** All strikes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange Strikes;

	/** Strikes on the spot. He turns to the other man while he winds up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange StandingStrikes;

	/** Strikes on the run. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange RunningStrikes;

	/** Dives off the turnbuckles and other heights. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange Dives;

	/** Finishers off the turnbuckles. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange DivesOntoLyingMen;

	/** Dives that begin with the back to the other man. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange BackFirstDives;

	/** Dives that keep the back to him in the air. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet DivesTurnedRound;

	/** Everything that flies: always a hard blow. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange AllDives;

	/** Strikes at a man on the floor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange GroundStrikes;

	/** Moves for two: also a man who is not legal stuns with them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange DoubleTeams;

	/** Finishers on a dazed man, face to face. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet FrontFinishers;

	/** Finishers on a dazed man, from behind. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange RearFinishers;

	/** Finishers on a lying man, from his head. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange HeadFinishers;

	/** Finishers on a lying man, from his legs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionRange LegFinishers;

	/** Slams that may break the roof of the cell. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet BreakTheRoof;

	/** Counters that are a hold: the other man plays his part. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MotionSet CountersForTwo;
};

/**
 *  The motions the wrestlers' states are made of (DA_SD2_StateMotions), by name: what a man plays when he walks, runs into the ropes, is knocked
 *  over them, lies on a table ..., and which motions mean the same to a rule. The code that decides what he does asks for them here and knows no
 *  number itself. A move is not here: it belongs to a wrestler's moveset. A list is a choice, one of it is drawn: SD2 draws from as many as
 *  it holds, another count changes the random numbers that follow.
 */
UCLASS(BlueprintType)
class PRJSD_API USD2StateMotions : public USD2DataAsset
{
	GENERATED_BODY()

public:

	/** the game's (DA_SD2_Game); without data one whose motions do not exist */
	static const USD2StateMotions& Get();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2FeetMotions Feet;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2RunMotions Run;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2DownMotions Down;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2AirMotions Air;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2RopeMotions Ropes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2ApronMotions Apron;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2CornerMotions Corner;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2HitMotions Hits;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2HoldMotions Holds;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2CounterMotions Counters;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2CarryMotions Carry;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2TableMotions Table;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2LadderMotions Ladder;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2CasketMotions Casket;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2CageMotions Cage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2CellMotions Cell;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2BackstageMotions Backstage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2RefereeMotions Referee;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2ThingMotions Things;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FSD2MoveMotions Moves;

	/** What the motion a man starts says about him to the computer players and the referee. The states that are not here are looked at every frame
	 *  (whether he stands, lies, is held, pins, is whipped) or come from the reactions of DA_SD2_Combat (whether he is hit). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="States", meta=(TitleProperty="State"))
	TArray<FSD2StateRule> States;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};

namespace SD2
{
	inline const USD2StateMotions& Motions() { return USD2StateMotions::Get(); }
}
