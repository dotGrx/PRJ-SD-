// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2FightRules.generated.h"

//  The numbers of a fight. They are edited in DA_SD2_Combat; what stands here is SD2's own, from the same table the asset is made of
//  (RE/tools/fight_rules.py).

namespace SD2
{
	/** a list by a number that may lie beside it: its nearest end */
	inline int32 Pick(const TArray<int32>& List, int32 At) { return List.IsEmpty() ? 0 : List[FMath::Clamp(At, 0, List.Num() - 1)]; }
}

/** How much a man stands. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2HealthRules
{
	GENERATED_BODY()

	/** Each of his four parts at the start: head, body, arms, legs. A part at 0 or below is broken. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Health")
	int32 EachPart = 120;

	/** A broken part goes no lower. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Health")
	int32 Lowest = -100;

	/** Every frame, for a broken part: it gets one point nearer to 0. Of 256. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Health", meta=(ClampMin=0, ClampMax=256))
	int32 CreepsBack = 4;
};

/** How long a man is dazed or lies there. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2StunRules
{
	GENERATED_BODY()

	/** No blow makes it longer than this. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stun", meta=(ClampMin=0))
	int32 Most = 400;

	/** A blow that is not a finisher does not stun at all. Of 256. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stun", meta=(ClampMin=0, ClampMax=256))
	int32 NoStun = 76;

	/** It stuns lightly; the rest of the draws are hard ones, and a finisher always is. Of 256. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stun", meta=(ClampMin=0, ClampMax=256))
	int32 LightBlow = 128;

	/** A light one. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stun", meta=(ClampMin=0))
	int32 Light = 45;

	/** A hard one. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stun", meta=(ClampMin=0))
	int32 Hard = 90;

	/** On top for each of his broken parts. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stun", meta=(ClampMin=0))
	int32 PerBrokenPart = 30;

	/** Each fresh press of a direction or a face button: he is over it at once. Of 256. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stun", meta=(ClampMin=0, ClampMax=256))
	int32 ShakenOff = 2;

	/** On top after a hold that hurts so much that a pin may hold. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stun", meta=(ClampMin=0))
	int32 BigHold = 100;

	/** What a cover that may hold leaves him with. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stun", meta=(ClampMin=0))
	int32 Cover = 210;

	/** He gets up while a finisher dive comes down on him: down again. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stun", meta=(ClampMin=0))
	int32 UnderADive = 30;

	/** A whip, on top of what his health gives (WhipStun). Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stun", meta=(ClampMin=0))
	int32 Whip = 30;

	/** A whip out of a corner from behind. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stun", meta=(ClampMin=0))
	int32 WhipFromBehind = 64;

	/** His own whip turned round on him. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stun", meta=(ClampMin=0))
	int32 WhipTurnedRound = 60;
};

/** What a man on his back does before he lies still. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SellRules
{
	GENERATED_BODY()

	/** He rolls about for a moment. Of 256. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sells", meta=(ClampMin=0, ClampMax=256))
	int32 Short = 96;

	/** He rolls about for long, when he is stunned for longer than LongerThan. Of 256. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sells", meta=(ClampMin=0, ClampMax=256))
	int32 Long = 32;

	/** Only a stun longer than this lets him sell it for long or clutch a broken part. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sells", meta=(ClampMin=0))
	int32 LongerThan = 60;

	/** The least strength of a stun with which he clutches a broken part (every other time). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sells")
	int32 ClutchesFrom = 2;

	/** What that adds to the strength of the stun for each broken part. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sells")
	int32 ClutchStrength = 10;
};

/** What is left to chance. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2FightOdds
{
	GENERATED_BODY()

	/** Hit while he is dazed in a corner: over the top; through the ropes when he faces it. Of 256. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Odds", meta=(ClampMin=0, ClampMax=256))
	int32 CornerOverTheTop = 64;

	/** Otherwise: he takes it standing. Of 256. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Odds", meta=(ClampMin=0, ClampMax=256))
	int32 CornerSmallHit = 90;

	/** Otherwise: he slumps down; else he is knocked about. Of 256. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Odds", meta=(ClampMin=0, ClampMax=256))
	int32 CornerSlumps = 180;

	/** Hit while he hangs on the ropes: he stays inside. Of 256. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Odds", meta=(ClampMin=0, ClampMax=256))
	int32 RopesHold = 129;

	/** The same where over the top is out. Of 256. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Odds", meta=(ClampMin=0, ClampMax=256))
	int32 RopesHoldOverTheTop = 33;

	/** He stays on them; else he falls over. Of 256. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Odds", meta=(ClampMin=0, ClampMax=256))
	int32 RopesHitThere = 193;

	/** Hit close to the ropes: he is caught in them; else knocked over. Of 256. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Odds", meta=(ClampMin=0, ClampMax=256))
	int32 CaughtInTheRopes = 193;

	/** Whipped from right in front of the ropes: over them; else through them. Of 256. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Odds", meta=(ClampMin=0, ClampMax=256))
	int32 WhippedOver = 129;

	/** Whipped into the ropes: he falls through. Of 256. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Odds", meta=(ClampMin=0, ClampMax=256))
	int32 WhippedThrough = 8;

	/** Whipped into the ropes while stunned: he is caught in them. Of 256. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Odds", meta=(ClampMin=0, ClampMax=256))
	int32 WhippedCaught = 8;

	/** Whipped into a corner: he stays on his feet; else he slumps down hurt. Of 256. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Odds", meta=(ClampMin=0, ClampMax=256))
	int32 CornerOnHisFeet = 160;

	/** Which of the two ways a hold is countered with a hold. Of 256. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Odds", meta=(ClampMin=0, ClampMax=256))
	int32 HoldCounteredOneWay = 171;

	/** Thrown on the middle of the cell's roof: it breaks. Of 256. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Odds", meta=(ClampMin=0, ClampMax=256))
	int32 RoofBreaks = 32;

	/** A blow from the front makes him stagger and fall, one in so many. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Odds")
	int32 StaggersOneIn = 8;

	/** A knock-out only stuns him twice as long, one in so many. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Odds")
	int32 KnockOutPutOffOneIn = 4;
};

/** The special meter and what it is spent on. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SpecialRules
{
	GENERATED_BODY()

	/** How fast it fills, for each setting of CHARGE SPEED. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Special")
	TArray<int32> Speeds = { 2, 3, 4, 5 };

	/** So much damage fills half of it times that speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Special")
	int32 Damage = 240;

	/** The meter is full: one more in stock. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Special")
	int32 Full = 100;

	/** No match lets him have more than this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Special")
	int32 MostInStock = 5;

	/** What a taunt counts for, as damage. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Special")
	int32 Taunt = 6;

	/** So long his finisher counts as going on. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Special", meta=(ClampMin=0))
	int32 FinisherShows = 360;

	/** So long the other man can spend a special of his own against it. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Special", meta=(ClampMin=0))
	int32 TimeToCounter = 20;

	/** A finisher takes hold up to this distance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Special", meta=(ClampMin=0))
	int32 Reach = 1999;

	/** A finisher off the top turnbuckle: the nearest ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Special", meta=(ClampMin=0))
	int32 DiveFrom = 1001;

	/** ... and the farthest a man may lie. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Special", meta=(ClampMin=0))
	int32 DiveTo = 3999;
};

/** How long things take. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2FightTimes
{
	GENERATED_BODY()

	/** After a press on the reversal button a new one does nothing for so long. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	int32 Reversal = 20;

	/** What comes in the first frames after the press is reversed: so many of them. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	int32 ReversalWorks = 9;

	/** Then he has to wait before the next. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	int32 ReversalRest = 30;

	/** At the start of a run, and after a whip, he cannot stop. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	int32 CannotStop = 15;

	/** A man who runs in passes the ropes for so long. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	int32 RunIn = 25;

	/** A standing strike turns toward the man in its first frames. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	int32 StrikeTurns = 4;

	/** Then a taunt can be left. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	int32 TauntHolds = 31;

	/** Whipped into the ropes sooner than this he goes over or through them. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	int32 AtTheRopesAtOnce = 3;

	/** Whipped into a corner up to this he hits it face first, later with his back. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	int32 CornerFaceFirst = 8;

	/** Pushed off the ropes he can still spring off them for so long. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	int32 Springboard = 15;

	/** I QUIT: the frame in which he answers, asked at his head and at his legs. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	TArray<int32> Asks = { 160, 165 };

	/** Reaching for a man, his hands catch him in these frames: the first and the last. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	TArray<int32> Reaches = { 6, 8 };

	/** The same for a man who lies there. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	TArray<int32> ReachesDown = { 3, 8 };

	/** The same on the run. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	TArray<int32> ReachesOnTheRun = { 2, 3 };

	/** A man who lies on the wrong side for a hold is turned over first; then it begins. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	int32 TurnedOver = 18;

	/** He trips over a man and goes on with a blow or a hold when its button is held in these frames: the first and the last. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	TArray<int32> AfterTheTrip = { 7, 13 };

	/** A man who rolls out of the way can ask from here on to leave the ring. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	int32 RollAsks = 10;

	/** The target button held longer than this picks the nearest man. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times", meta=(ClampMin=0))
	int32 TargetHeld = 10;
};

/** The Irish whip: frames of its motion in which something is decided. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2WhipRules
{
	GENERATED_BODY()

	/** The man who throws picks the way: from here ... Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Whip", meta=(ClampMin=0))
	int32 AimFrom = 9;

	/** ... to here he turns to it. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Whip", meta=(ClampMin=0))
	int32 AimTo = 26;

	/** The same when it was turned round on him, from the first frame. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Whip", meta=(ClampMin=0))
	int32 AimToTurnedRound = 5;

	/** At the barricade it becomes a throw into it. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Whip", meta=(ClampMin=0))
	int32 IntoTheBarricadeAt = 21;

	/** A button pressed until then makes another hold of it. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Whip", meta=(ClampMin=0))
	int32 OtherHoldAt = 25;

	/** While he turns, each of the two stands so far from the middle between them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Whip", meta=(ClampMin=0))
	int32 HalfWayApart = 500;
};

/** The frames of a motion in which the other man can do something about it. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CounterRules
{
	GENERATED_BODY()

	/** A hold that was countered with a hold is countered again. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Counters", meta=(ClampMin=0))
	int32 HoldAt = 20;

	/** The strike that comes out of a whip is turned round. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Counters", meta=(ClampMin=0))
	int32 StrikeFromTheWhipAt = 25;

	/** Picked up by the head: Circle takes him into another hold. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Counters", meta=(ClampMin=0))
	int32 LiftAt = 6;
};

/** How near is near. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ReachRules
{
	GENERATED_BODY()

	/** A thing can be picked up or used. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reach", meta=(ClampMin=0))
	int32 Thing = 1500;

	/** A man who lies there can be struck or grabbed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reach", meta=(ClampMin=0))
	int32 ManDown = 2500;

	/** I QUIT: a man who lies there can be asked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reach", meta=(ClampMin=0))
	int32 Microphone = 1999;

	/** He climbs a corner; a man who is hit is knocked into it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reach", meta=(ClampMin=0))
	int32 Corner = 1000;

	/** He runs up or into a corner. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reach", meta=(ClampMin=0))
	int32 CornerOnTheRun = 650;

	/** From outside he climbs up at the post. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reach", meta=(ClampMin=0))
	int32 Post = 700;

	/** A runner lands on a table or a car. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reach", meta=(ClampMin=0))
	int32 RunsOntoAThing = 1499;

	/** A man who is hit lands on it when it stands where the blow sends him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reach", meta=(ClampMin=0))
	int32 KnockedOntoAThing = 1999;

	/** A blow that has a version for a man on his back: their chests are no farther apart than this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reach", meta=(ClampMin=0))
	int32 StruckDown = 1199;

	/** A table or a ladder has two ends, so far from its middle: he takes hold of the nearer one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reach", meta=(ClampMin=0))
	int32 EndOfAThing = 500;

	/** A dive off a ladder fails when it is moved farther than this during the take-off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reach", meta=(ClampMin=0))
	int32 LadderMoved = 50;
};

/** A man in the air: lengths a frame. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2FlightRules
{
	GENERATED_BODY()

	/** He falls faster by this every frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin=0))
	int32 Falls = 22;

	/** A blow or a shove carries him away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin=0))
	int32 KnockedAway = 50;

	/** Off the wall of the cage: down ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin=0))
	int32 OffTheCageDown = 100;

	/** ... and away from it, slower by OffTheCageSlows every frame down to OffTheCageLeast. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin=0))
	int32 OffTheCageOut = 60;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin=0))
	int32 OffTheCageSlows = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin=0))
	int32 OffTheCageLeast = 20;

	/** A man knocked off the wall lands with his hips so high over the mat. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin=0))
	int32 OffTheCageLands = 1000;

	/** Over the top rope he is out when his hips are lower than the mat or a foot is lower than this over the floor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin=0))
	int32 OverTheTopFoot = 600;

	/** He counts as in the air with the hips higher than this ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin=0))
	int32 HipsInTheAir = 500;

	/** ... and both feet higher than this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight", meta=(ClampMin=0))
	int32 FeetInTheAir = 400;
};

/** How much room a man takes: the radius of the balls round him. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2BodyRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Body", meta=(ClampMin=0))
	int32 Usual = 350;

	/** In the moves that ask for less. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Body", meta=(ClampMin=0))
	int32 Small = 320;

	/** While he strikes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Body", meta=(ClampMin=0))
	int32 Striking = 270;

	/** While he hangs on the ropes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Body", meta=(ClampMin=0))
	int32 Hanging = 280;

	/** While he trips over a man. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Body", meta=(ClampMin=0))
	int32 Tripping = 230;

	/** The ball round his legs is smaller by this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Body", meta=(ClampMin=0))
	int32 LegsLess = 20;
};

/** How long hair swings. The upper joint has a limit of its own for each wrestler. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2HairRules
{
	GENERATED_BODY()

	/** How it is pulled down every frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hair", meta=(ClampMin=0))
	int32 Falls = 70;

	/** The most a joint turns to the side ... 4096 to a turn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hair")
	int32 Twists = 256;

	/** ... and up ... 4096 to a turn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hair")
	int32 Swings = 1024;

	/** ... the lower one while the upper one is at its limit ... 4096 to a turn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hair")
	int32 SwingsAtTheLimit = 32;

	/** ... or its tip lies on the floor. 4096 to a turn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hair")
	int32 SwingsOnTheFloor = 512;
};

/** How fast he turns in a frame. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2TurnRules
{
	GENERATED_BODY()

	/** In a strike, and walking. 4096 to a turn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Turns")
	int32 ToHisMan = 384;

	/** The same while the other man climbs the wall of the cage. 4096 to a turn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Turns")
	int32 ToTheCage = 256;

	/** A dive that follows the man. 4096 to a turn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Turns")
	int32 InADive = 192;

	/** As he picks it up. 4096 to a turn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Turns")
	int32 ToAThing = 256;

	/** As he stands on the apron. 4096 to a turn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Turns")
	int32 ToTheRopes = 256;

	/** As he aims it. 4096 to a turn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Turns")
	int32 InAWhip = 128;
};

/** The referee's counts. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2RefereeRules
{
	GENERATED_BODY()

	/** From one count of a pin to the next. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Referee", meta=(ClampMin=0))
	int32 PinCount = 45;

	/** So much of the first one is over when he comes down. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Referee", meta=(ClampMin=0))
	int32 PinStartsWith = 40;

	/** The count that ends the match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Referee")
	int32 PinAt = 3;

	/** A man who will kick out does it already at two: every frame of it. Of 256. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Referee", meta=(ClampMin=0, ClampMax=256))
	int32 KicksOutAtTwo = 8;

	/** From one count of a ring-out to the next. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Referee", meta=(ClampMin=0))
	int32 RingOutCount = 120;

	/** The count that ends the match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Referee")
	int32 RingOutAt = 10;

	/** A special referee: the frame of his motion in which the count goes up ... Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Referee", meta=(ClampMin=0))
	int32 Slaps = 4;

	/** ... and from which he can slap again. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Referee", meta=(ClampMin=0))
	int32 SlapsAgain = 16;
};

/** The walls of the cage and the cell. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CageRules
{
	GENERATED_BODY()

	/** A wall that somebody crashes into shakes for so long. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cage", meta=(ClampMin=0))
	int32 Shakes = 60;

	/** It can be shaken again when only this is left. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cage", meta=(ClampMin=0))
	int32 ShakesAgain = 30;

	/** With more than this left, every other man on it loses his hold. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cage", meta=(ClampMin=0))
	int32 LoseHoldAbove = 58;

	/** So many different directions in the last 30 frames make him climb twice, three and four times as fast. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cage")
	TArray<int32> ClimbsFaster = { 6, 16, 26 };

	/** He can let himself drop during the first frames of the climb. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cage", meta=(ClampMin=0))
	int32 JumpsUntil = 300;

	/** On the way down the other side: the frame in which he has escaped. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cage", meta=(ClampMin=0))
	int32 Escapes = 11;
};

/** The ladder. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2LadderRules
{
	GENERATED_BODY()

	/** A man whipped into it: it falls over beside him, one in so many; else onto him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ladder")
	int32 MissesHimOneIn = 4;

	/** Something else touches it: it falls, one in so many; else it wobbles. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ladder")
	int32 FallsOneIn = 4;

	/** How far it leans at first ... 4096 to a turn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ladder")
	int32 Wobble = 100;

	/** ... and by how much less every frame. 4096 to a turn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ladder")
	int32 WobbleLess = 4;

	/** How fast it goes to and fro. 4096 to a turn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ladder")
	int32 WobbleSpeed = 160;
};

/** What hangs above the ring. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2PrizeRules
{
	GENERATED_BODY()

	/** The height of the hook over the floor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prize", meta=(ClampMin=0))
	int32 HangsFrom = 9200;

	/** The length of the rope. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prize", meta=(ClampMin=0))
	int32 Rope = 3000;

	/** The height it counts as hanging at for whatever looks for it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prize", meta=(ClampMin=0))
	int32 Height = 6000;

	/** How strongly it swings back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prize")
	int32 Falls = 100;

	/** The draught pushes it, give or take 64 ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prize")
	int32 Push = 200;

	/** ... every so often, up to 31 later. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prize", meta=(ClampMin=0))
	int32 PushEvery = 45;

	/** A crash in the ring pushes it, give or take 64. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prize")
	int32 Rumble = 300;

	/** A frame. 4096 to a turn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prize")
	int32 Spins = 64;

	/** The swing itself turns, a frame. 4096 to a turn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prize")
	int32 Turns = 10;

	/** It is his when his hand comes nearer than this ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prize", meta=(ClampMin=0))
	int32 Reach = 400;

	/** ... measured from here on his arm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prize", meta=(ClampMin=0))
	int32 Hand = 200;

	/** The frames of his reach in which he can take it. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prize", meta=(ClampMin=0))
	int32 GrabsFrom = 29;

	/** Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prize", meta=(ClampMin=0))
	int32 GrabsTo = 38;

	/** The last one in which a man who jumps for it can. Frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prize", meta=(ClampMin=0))
	int32 JumpGrabsTo = 6;
};

/** Things that fly: lengths a frame. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ThingMovement
{
	GENERATED_BODY()

	/** One that is thrown: up ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Things", meta=(ClampMin=0))
	int32 ThrownUp = 60;

	/** ... and ahead. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Things", meta=(ClampMin=0))
	int32 ThrownOut = 300;

	/** It falls faster by this every frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Things", meta=(ClampMin=0))
	int32 Falls = 30;

	/** So much of its speed across is left after a frame ... Of 256. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Things", meta=(ClampMin=0, ClampMax=256))
	int32 AcrossKept = 123;

	/** ... and of its speed ahead. Of 256. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Things", meta=(ClampMin=0, ClampMax=256))
	int32 AheadKept = 246;

	/** The same while it slides over the floor. Of 256. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Things", meta=(ClampMin=0, ClampMax=256))
	int32 SlideKept = 224;

	/** So much of its speed ahead is left when it comes down. Of 256. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Things", meta=(ClampMin=0, ClampMax=256))
	int32 LandsWith = 128;
};

/** The casket. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2CasketRules
{
	GENERATED_BODY()

	/** The health in percent under which a man is worse off by one step. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Casket")
	TArray<int32> ConditionBelow = { 76, 63, 51, 38 };

	/** A blow at the man who lies in it closes it, for each step of his condition. Of 256. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Casket", meta=(ClampMin=0, ClampMax=256))
	TArray<int32> Closes = { 0, 12, 51, 64, 192 };
};

/** Everything a fight counts, measures and leaves to chance. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2FightRules
{
	GENERATED_BODY()

	/** How much a man stands. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Health")
	FSD2HealthRules Health;

	/** How long a man is dazed or lies there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stun")
	FSD2StunRules Stun;

	/** What a man on his back does before he lies still. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sells")
	FSD2SellRules Sells;

	/** What is left to chance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Odds")
	FSD2FightOdds Odds;

	/** The special meter and what it is spent on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Special")
	FSD2SpecialRules Special;

	/** How long things take. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Times")
	FSD2FightTimes Times;

	/** The Irish whip: frames of its motion in which something is decided. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Whip")
	FSD2WhipRules Whip;

	/** The frames of a motion in which the other man can do something about it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Counters")
	FSD2CounterRules Counters;

	/** How near is near. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reach")
	FSD2ReachRules Reach;

	/** A man in the air: lengths a frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight")
	FSD2FlightRules Flight;

	/** How much room a man takes: the radius of the balls round him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Body")
	FSD2BodyRules Body;

	/** How long hair swings. The upper joint has a limit of its own for each wrestler. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hair")
	FSD2HairRules Hair;

	/** How fast he turns in a frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Turns")
	FSD2TurnRules Turns;

	/** The referee's counts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Referee")
	FSD2RefereeRules Referee;

	/** The walls of the cage and the cell. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cage")
	FSD2CageRules Cage;

	/** The ladder. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ladder")
	FSD2LadderRules Ladder;

	/** What hangs above the ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Prize")
	FSD2PrizeRules Prize;

	/** Things that fly: lengths a frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Things")
	FSD2ThingMovement Things;

	/** The casket. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Casket")
	FSD2CasketRules Casket;
};

namespace SD2
{
	/** the numbers in play: DA_SD2_Combat */
	PRJSD_API const FSD2FightRules& Fight();
}
