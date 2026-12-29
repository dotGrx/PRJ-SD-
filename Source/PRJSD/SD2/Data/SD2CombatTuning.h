// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2/Data/SD2FightRules.h"
#include "SD2/Data/SD2MoveData.h"
#include "SD2/Data/SD2MovesetData.h"
#include "SD2CombatTuning.generated.h"

class UNiagaraSystem;

/** The six parts of a body that hit and are hit. */
UENUM(BlueprintType)
enum class ESD2HitPart : uint8
{
	Head,
	Torso,
	LeftArm,
	RightArm,
	LeftLeg,
	RightLeg,
};

/** A few points on a bone, each with the same radius: a piece of the volume a wrestler hits with or is hit on. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2HitShape
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape")
	ESD2HitPart Part = ESD2HitPart::Head;

	/** The skeleton bone the points sit on (0 hips, 1 waist, 4 head, 6 / 8 left arm, 13 / 15 right arm, 19 / 21 left leg,
	 *  25 / 27 right leg). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape", meta=(ClampMin=0, ClampMax=30))
	int32 Bone = 0;

	/** In SD2 units (a man is about 1800 tall). A bigger body scale makes it bigger, a smaller one does not shrink it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape", meta=(ClampMin=0))
	int32 Radius = 100;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape")
	TArray<FIntVector> Points;
};

/** A frame of a move in which its victim is hurt although the motion does not say so. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MissingHit
{
	GENERATED_BODY()

	/** The motion's number in the motion bank. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hit", meta=(ClampMin=0))
	int32 Motion = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hit", meta=(ClampMin=0))
	int32 Frame = 0;
};

/** How far a grapple attempt reaches: four points in front of the wrestler, scaled by nothing. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2GrabReach
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reach")
	FString Note;

	/** X right, Y down, Z back, from the wrestler's feet, in SD2 units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reach")
	TArray<FIntVector> Points;
};

/** What a range of motions does to the man playing it, for as long as it plays. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MotionRule
{
	GENERATED_BODY()

	/** What these motions are. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	FString Note;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions", meta=(ClampMin=0))
	int32 FirstMotion = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions", meta=(ClampMin=0))
	int32 LastMotion = 0;

	/** Only backstage (SD2 has one such case: getting up somewhere with a weapon in the hands). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	bool bOnlyBackstage = false;

	/** He goes through the ropes on his side of the ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effect")
	bool bPassesRopes = false;

	/** Nothing holds him: not the ropes, not the barriers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effect")
	bool bNoBoundary = false;

	/** Bodies do not push each other apart (he is in a corner or in the air). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effect")
	bool bNoBodyPush = false;

	/** Nobody can push him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effect")
	bool bImmovable = false;

	/** The stun does not run down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effect")
	bool bStunFrozen = false;

	/** Cannot be countered. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effect")
	bool bCannotBeCountered = false;

	/** He can counter from it (Square in time). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effect")
	bool bCanCounter = false;

	/** Counts as being held in a grapple. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effect")
	bool bHeld = false;

	/** He falls freely: the motion's own height is not used. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effect")
	bool bFalls = false;
};

/** What a strike turns into when the man it would hit counters it, by the reaction it would have caused. */
UENUM(BlueprintType)
enum class ESD2CounterKind : uint8
{
	/** by the strike: a caught kick, a duck, from behind */
	Standing,
	/** he rolls away */
	RollAway	UMETA(DisplayName="Roll Away"),
	/** out of the casket */
	FromCasket	UMETA(DisplayName="From The Casket"),
	/** off the table he lies on */
	OffTable	UMETA(DisplayName="Off The Table"),
	/** always the simple one */
	Plain,
};

/** How a hit man staggers. Some strikes and dives have a special version for a man who staggers from the front. */
UENUM(BlueprintType)
enum class ESD2Stagger : uint8
{
	None,
	Front,
	Side,
};

/** A motion that is the reaction to a hit (@0x800888D0, FUN_8003FBC8). */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2Reaction
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reaction", meta=(ClampMin=0))
	int32 Motion = 0;

	/** What a man who has already lost shows instead (0 = the same). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reaction", meta=(ClampMin=0))
	int32 MotionWhenBeaten = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reaction")
	ESD2CounterKind Counter = ESD2CounterKind::Standing;

	/** A running tackle takes him down instead of just hitting him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reaction")
	bool bCanBeTackled = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reaction")
	ESD2Stagger Stagger = ESD2Stagger::None;
};

/** A strike that starts a combination: Cross pressed on this frame plays the next strike. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ComboWindow
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Combo", meta=(ClampMin=0))
	int32 Motion = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Combo", meta=(ClampMin=0))
	int32 Frame = 0;
};

/** One row of the damage table: percent of a move's damage by the victim's defence. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2DamageRow
{
	GENERATED_BODY()

	/** Against a defence of 1 to 5. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage")
	TArray<int32> Percent;
};

/** The sparks that fly from a hit. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2SparkRule
{
	GENERATED_BODY()

	/** How many fly from a hit of strength 0, how many more for each point, and the most there can be. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sparks", meta=(ClampMin=0))
	int32 Fewest = 48;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sparks", meta=(ClampMin=0))
	int32 PerStrength = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sparks", meta=(ClampMin=0))
	int32 Most = 96;

	/** The victim's condition: below each of these percent of his health he is one step worse off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sparks")
	TArray<int32> WorseBelow;

	/** What his condition adds to the strength, one more entry than there are steps. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sparks")
	TArray<int32> StrengthByCondition;

	/** What they look like. User.Count is how many fly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sparks")
	TSoftObjectPtr<UNiagaraSystem> Effect;
};

/** The ways the stick can point on the screen. */
UENUM(BlueprintType)
enum class ESD2Stick : uint8
{
	None,
	Down,
	DownLeft	UMETA(DisplayName="Down Left"),
	Left,
	UpLeft		UMETA(DisplayName="Up Left"),
	Up,
	UpRight		UMETA(DisplayName="Up Right"),
	Right,
	DownRight	UMETA(DisplayName="Down Right"),
};

/** What a wrestler does with the stick held one way. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2StickRule
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stick")
	ESD2Stick Stick = ESD2Stick::None;

	/** One frame of his walk in SD2 units: X to the right, Y away from the camera. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stick")
	FIntPoint WalkStep = FIntPoint::ZeroValue;

	/** The strike he throws (Cross). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stick")
	ESD2MoveSlot StrikeSlot = ESD2MoveSlot::Strike;

	/** The strike on a man who is down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stick")
	ESD2MoveSlot GroundStrikeSlot = ESD2MoveSlot::GroundStrike;
};

/** Which of his moves a wrestler does with the stick held one way as he reaches for the other man (Circle), by where the other man is. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2HoldRule
{
	GENERATED_BODY()

	/** None, Down, Left, Up or Right: a direction between two of them counts as the one before it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hold")
	ESD2Stick Stick = ESD2Stick::None;

	/** Face to face. Without a direction it is the Irish whip, whatever the moveset has. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hold")
	ESD2MoveSlot FromTheFront = ESD2MoveSlot::FrontGrappleNeutral;

	/** The other man is dazed on his feet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hold")
	ESD2MoveSlot OnADazedMan = ESD2MoveSlot::DazedGrappleNeutral;

	/** From behind. Without a direction it is the Irish whip. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hold")
	ESD2MoveSlot FromBehind = ESD2MoveSlot::RearGrappleNeutral;

	/** The other man comes running at him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hold")
	ESD2MoveSlot OnARunner = ESD2MoveSlot::CounterRunner;

	/** He leans with his back in a corner. Without a direction it is the Irish whip. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hold")
	ESD2MoveSlot InTheCorner = ESD2MoveSlot::CornerGrappleNeutral;

	/** He leans face first in a corner. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hold")
	ESD2MoveSlot InTheCornerFromBehind = ESD2MoveSlot::CornerRearNeutral;

	/** He sits in a corner. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hold")
	ESD2MoveSlot SittingInTheCorner = ESD2MoveSlot::CornerSitting;

	/** He lies, at his head. Without a direction he is picked up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hold")
	ESD2MoveSlot AtTheHead = ESD2MoveSlot::GroundHeadNeutral;

	/** He lies, at his legs. Without a direction he is picked up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hold")
	ESD2MoveSlot AtTheLegs = ESD2MoveSlot::GroundLegsNeutral;

	/** The one who reaches runs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hold")
	ESD2MoveSlot OnTheRun = ESD2MoveSlot::RunningGrapple;

	/** Together with the partner on the apron. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hold")
	ESD2MoveSlot DoubleTeam = ESD2MoveSlot::DoubleTeamNeutral;

	/** The dive off the top rope (Cross). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hold")
	ESD2MoveSlot OffTheTop = ESD2MoveSlot::TopRopeDive;
};

/** Where a man goes, seen from himself facing his opponent. */
UENUM(BlueprintType)
enum class ESD2WalkWay : uint8
{
	Forward,
	Right,
	Back,
	Left,
};

/** How a wrestler walks one way. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2WalkRule
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Walk")
	ESD2WalkWay Way = ESD2WalkWay::Forward;

	/** The motion of the walk. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Walk", meta=(ClampMin=0))
	int32 Walk = 0;

	/** The same with a weapon in his hands. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Walk", meta=(ClampMin=0))
	int32 CarryWalk = 0;

	/** The quick step when the stick is tapped twice (by the way he faces, not by where his opponent is). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Walk", meta=(ClampMin=0))
	int32 QuickStep = 0;
};

/** How a wrestler on his feet turns his head towards his opponent. Angles are SD2's: 4096 is all the way round. */
USTRUCT(BlueprintType)
struct FSD2HeadTurn
{
	GENERATED_BODY()

	/** As far as he looks to either side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Head", meta=(ClampMin=0, ClampMax=2048))
	int32 Aside = 0;

	/** As far as he looks up and down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Head", meta=(ClampMin=0, ClampMax=1024))
	int32 UpAndDown = 0;

	/** How far the head gets in a frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Head", meta=(ClampMin=0))
	int32 Rate = 0;
};

/** The tables behind hitting, grabbing, reacting and countering (DA_SD2_Combat). */
UCLASS(BlueprintType)
class PRJSD_API USD2CombatTuning : public USD2DataAsset
{
	GENERATED_BODY()

public:

	/** The walk step and the strikes by the stick: one row for each way it can point, no direction first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement", meta=(TitleProperty="Stick"))
	TArray<FSD2StickRule> StickRules;

	/** what a fight counts, measures and leaves to chance */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rules", meta=(ShowOnlyInnerProperties))
	FSD2FightRules Rules;

	/** The blow of any thing that hits a man, thrown or swung. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hits")
	FSD2MoveCombat BlowOfAThing;

	/** What it does to a man in the air, on the apron or on the cage to be shoved off by a grab. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hits")
	FSD2MoveCombat ShovedOff;

	/** What SmackDown! 2 forgot to write down: these motions hurt, but it has no record for them, and whatever the man did before counts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hits", meta=(TitleProperty="Note"))
	TArray<FSD2MotionCombat> MissingRecords;

	/** Moves with a record in which nobody is ever hit in SmackDown! 2: when it happens. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hits", meta=(TitleProperty="Motion"))
	TArray<FSD2MissingHit> MissingHits;

	/** Which hold a direction picks: no direction, down, left, up, right. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stick", meta=(TitleProperty="Stick"))
	TArray<FSD2HoldRule> HoldRules;

	/** The walk motions: forward, right, back, left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement", meta=(TitleProperty="Way"))
	TArray<FSD2WalkRule> WalkRules;

	/** How far a running wrestler gets in a frame, in SD2 units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement", meta=(ClampMin=0))
	int32 RunStep = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	FSD2HeadTurn HeadTurn;

	/** The swings of a long weapon (a ladder, a pole): without a direction, stick down, left, up, right. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	TArray<int32> LongWeaponSwings;

	/** Where a wrestler can be hit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shapes", meta=(TitleProperty="Part"))
	TArray<FSD2HitShape> HurtShapes;

	/** What a wrestler hits with; the motion says which parts are live and when. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shapes", meta=(TitleProperty="Part"))
	TArray<FSD2HitShape> AttackShapes;

	/** Standing grab, ground grab, grab on the run. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shapes", meta=(TitleProperty="Note"))
	TArray<FSD2GrabReach> GrabReaches;

	/** Percent of a move's damage by the attacker's offence (1 to 5, one row each) and the victim's defence. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage")
	TArray<FSD2DamageRow> DamageByAbility;

	/** Stun of an Irish whip by how hurt the victim is (six steps). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage")
	TArray<int32> WhipStun;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage")
	FSD2SparkRule Sparks;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions", meta=(TitleProperty="Note"))
	TArray<FSD2MotionRule> MotionRules;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions", meta=(TitleProperty="Motion"))
	TArray<FSD2Reaction> Reactions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions", meta=(TitleProperty="Motion"))
	TArray<FSD2ComboWindow> ComboWindows;

	/** Reactions to a strike from the side, one picked at random. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	TArray<int32> SideHitMotions;

	/** Reactions to a strike that knocks down, one picked at random. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	TArray<int32> KnockdownMotions;

	/** Reactions to a strike from the front, one picked at random. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	TArray<int32> FrontHitMotions;

	/** Finishers on a lying man that need the whole ring (the People's Elbow, the Worm): only one man at a time, only when both are in the
	 *  ring, always between the same two sides of it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motions")
	TArray<int32> WholeRingFinishers;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
