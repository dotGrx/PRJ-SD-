// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2MoveData.generated.h"

class UStaticMesh;
struct FSD2MoveAttr;

/** The four abilities a wrestler has an offence and a defence value for. Every damaging move belongs to one. */
UENUM(BlueprintType)
enum class ESD2MoveStyle : uint8
{
	Power,
	Speed,
	Technical,
	Rough,
};

/** Where a move can be used: the categories of SD2's own move list (CAW.PAC CAW/WAZA), one for each kind of moveset slot. */
UENUM(BlueprintType)
enum class ESD2MoveUse : uint8
{
	Stance,
	Taunt,
	Finisher				UMETA(DisplayName="Finisher (SmackDown!)"),
	FrontGrapple			UMETA(DisplayName="Front Grapple"),
	DazedGrapple			UMETA(DisplayName="Grapple On A Dazed Man"),
	Strike,
	RearGrapple				UMETA(DisplayName="Rear Grapple"),
	GroundHead				UMETA(DisplayName="Ground, At The Head"),
	GroundLegs				UMETA(DisplayName="Ground, At The Legs"),
	GroundStrike			UMETA(DisplayName="Ground Strike"),
	RopeGrapple				UMETA(DisplayName="On The Ropes"),
	CornerGrapple			UMETA(DisplayName="Corner"),
	CornerRearGrapple		UMETA(DisplayName="Corner, From Behind"),
	CornerSitting			UMETA(DisplayName="Corner, Sitting Man"),
	CornerRunningStrike		UMETA(DisplayName="Running Into The Corner"),
	DiveOnDowned			UMETA(DisplayName="Top Rope On A Man Lying Down"),
	DiveOnStanding			UMETA(DisplayName="Top Rope On A Standing Man"),
	RopeDive				UMETA(DisplayName="Dive To The Outside"),
	Springboard,
	RunningGrapple			UMETA(DisplayName="Running Grapple"),
	RunningStrike			UMETA(DisplayName="Running Strike"),
	RunningRearGrapple		UMETA(DisplayName="Running Rear Grapple"),
	CounterRunner			UMETA(DisplayName="Against A Running Man"),
	DoubleTeam				UMETA(DisplayName="Double Team"),
	Signature,
	VictoryPose				UMETA(DisplayName="Victory Pose"),
	EnterRing				UMETA(DisplayName="Enter The Ring"),
	LeaveRing				UMETA(DisplayName="Leave The Ring"),
	Combo					UMETA(DisplayName="Combination, First Or Second Strike"),
	ComboEnd				UMETA(DisplayName="Combination, Last Strike"),
};

/**
 *  What a move does to the man it hits. One record of SD2's move table (0x80086BF4, 610 records of 12 bytes;
 *  RE/damage_stun_findings.md 1.1). ToAttr gives the simulation the record in the game's own form.
 */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MoveCombat
{
	GENERATED_BODY()

	/** The ability the move uses: the attacker's offence against the victim's defence in it scales the damage. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage")
	ESD2MoveStyle Style = ESD2MoveStyle::Power;

	/** Damage to the head. A fresh body part has 120, at 0 it is broken. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage", meta=(ClampMin=0, ClampMax=63))
	int32 HeadDamage = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage", meta=(ClampMin=0, ClampMax=63))
	int32 BodyDamage = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage", meta=(ClampMin=0, ClampMax=63))
	int32 ArmDamage = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage", meta=(ClampMin=0, ClampMax=63))
	int32 LegDamage = 0;

	/** How hard the move is to recover from: it scales the knock-out, pin and submission rolls that follow it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effect", meta=(ClampMin=0, ClampMax=63))
	int32 StunPower = 0;

	/** Size of the hit spark. A grapple with no spark adds no stun of its own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effect", meta=(ClampMin=0, ClampMax=63))
	int32 HitSpark = 0;

	/** Sound of a strike that connects (its number in the match sound bank, 0 = none). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effect", meta=(ClampMin=0, ClampMax=255))
	int32 HitSound = 0;

	/** A submission hold: the victim may give up, and the ropes break it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effect")
	bool bSubmission = false;

	/** The victim reacts with the harder knock-back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effect")
	bool bHardReaction = false;

	/** Can knock the victim out. SD2 clears this when any move starts and gives it back to a finisher only. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effect", AdvancedDisplay)
	bool bCanKnockOut = false;

	/** Always the longest stun, 0 to 7. SD2 clears this when any move starts and gives a finisher 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effect", AdvancedDisplay, meta=(ClampMin=0, ClampMax=7))
	int32 FullStun = 0;

	/** The rating the disc stores with the move. Nothing in the match reads it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Effect", AdvancedDisplay, meta=(ClampMin=0, ClampMax=255))
	int32 Rating = 0;

	/** the record in the simulation's form, for motion number Motion */
	FSD2MoveAttr ToAttr(int32 Motion) const;
	static FSD2MoveCombat FromAttr(const FSD2MoveAttr& Attr);
};

/** The combat record of a motion that is not a move of anybody's moveset (run into someone, weapon swings, falls). */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MotionCombat
{
	GENERATED_BODY()

	/** What the motion is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motion")
	FString Note;

	/** The motion's number in the motion bank. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motion", meta=(ClampMin=0))
	int32 Motion = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motion", meta=(ShowOnlyInnerProperties))
	FSD2MoveCombat Combat;
};

/** Something a wrestler puts on or throws off during a match. */
UENUM(BlueprintType)
enum class ESD2BodyExtra : uint8
{
	None,
	ElbowPad	UMETA(DisplayName="Elbow Pad He Throws Off"),
	SockPuppet	UMETA(DisplayName="Sock Puppet"),
};

/** What a man takes off and throws away in a move: from then on it is a thing of its own, on its way along a track of the move's motion. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ThrowsOff
{
	GENERATED_BODY()

	/** What he has to wear for it. Everybody else does the move without. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Thrown Off")
	ESD2BodyExtra Wears = ESD2BodyExtra::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Thrown Off")
	TSoftObjectPtr<UStaticMesh> Mesh;

	/** Its track of the move's motion (0 is the man's own, 1 the other man's). The track also says when it is first seen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Thrown Off", meta=(ClampMin=0))
	int32 Track = 2;

	/** Where in the arena the track begins: x, height (y points down, the ring's mat is at -1200), z. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Thrown Off")
	FIntVector From = FIntVector::ZeroValue;
};

/**
 *  A move: a motion plus what it does. A move belongs to nobody, every wrestler may have it in a moveset slot.
 *  A new move is a new asset of this class (duplicate one, choose the motion) put into a moveset. No code.
 */
UCLASS(BlueprintType)
class PRJSD_API USD2MoveData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	/** The name the game shows for it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AssetRegistrySearchable, Category="Move")
	FString DisplayName;

	/** Where it can be used. Nothing in a match reads it; the moveset editor warns about a move in a slot it is not made for.
	 *  Empty: one of the moves every wrestler has (Irish whip, pin, lifting the opponent). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Move")
	TArray<ESD2MoveUse> Uses;

	/** The motion's number in the motion bank (both men's tracks, their sounds and the moments of impact are in it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AssetRegistrySearchable, Category="Move", meta=(ClampMin=0))
	int32 Motion = 0;

	/** For a move from the corner that carries both men out of the ring: the one everybody has instead of it in a match where
	 *  nobody may leave the ring, and in a tag match. Empty: it can be used in every match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Move")
	TObjectPtr<USD2MoveData> InsteadInsideTheRing;

	/** A finisher in which he throws something off that he wears: The Rock's elbow pad. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Move")
	FSD2ThrowsOff ThrowsOff;

	/** The move has a combat record. Off for stances, taunts, victory poses and the like: they hurt nobody. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Combat")
	bool bHasCombat = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Combat", meta=(EditCondition="bHasCombat", ShowOnlyInnerProperties))
	FSD2MoveCombat Combat;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};

/**
 *  Every move of the game (DA_SD2_Moves). SD2 looks a motion's combat record up in one table whatever wrestler plays it,
 *  so all of them are known from the start. Moves that only stand in a moveset are found through the moveset.
 */
UCLASS(BlueprintType)
class PRJSD_API USD2MoveLibrary : public USD2DataAsset
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Moves")
	TArray<TObjectPtr<USD2MoveData>> Moves;

	/** Motions with a combat record that are nobody's move. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Moves", meta=(TitleProperty="Note"))
	TArray<FSD2MotionCombat> OtherMotions;

	/** the move that plays this motion, null when it is nobody's move */
	const USD2MoveData* FindMove(int32 Motion) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
