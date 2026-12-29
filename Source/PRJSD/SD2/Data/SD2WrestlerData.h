// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2/Data/SD2MoveData.h"
#include "SD2WrestlerData.generated.h"

class USD2WrestlerData;
class USkeletalMesh;
class USoundBase;
class UTexture2D;
class USD2EntranceData;
class UDataTable;
class USD2MovesetData;

/** The parts of a body that change shape while a motion plays. */
UENUM(BlueprintType)
enum class ESD2BodyPart : uint8
{
	Face		= 0,
	LeftHand	= 5 UMETA(DisplayName="Left Hand"),
	RightArm	= 6 UMETA(DisplayName="Right Arm"),
	RightHand	= 7 UMETA(DisplayName="Right Hand"),
};

/** One shape of a changing body part. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2BodyPartMesh
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Part")
	ESD2BodyPart Part = ESD2BodyPart::Face;

	/** Which shape this is; the motions ask for them by number. Face: 0 normal, 5 pain, 6 effort, 7 shout, 8 his own look.
	 *  Hands: 0 open, 1 to 4 fists and grips. Right arm and hand: 11 without the elbow pad, 12 with the sock. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Part", meta=(ClampMin=0, ClampMax=31))
	int32 Shape = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Part")
	TSoftObjectPtr<USkeletalMesh> Mesh;
};

/** Long hair: a strand of two bones that swings with the head. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2HairData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hair")
	bool bSwings = false;

	/** Where the strand starts on the head bone, in SD2 units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hair", meta=(EditCondition="bSwings"))
	FIntVector Root = FIntVector::ZeroValue;

	/** How it is turned there (4096 = a full turn). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hair", meta=(EditCondition="bSwings"))
	FIntVector RootRotation = FIntVector::ZeroValue;

	/** How far the first piece may swing (4096 = a full turn). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hair", meta=(EditCondition="bSwings"))
	int32 SwingLimit = -1024;

	/** The strand's three joints, each from the one before. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hair", meta=(EditCondition="bSwings"))
	TArray<FIntVector> Joints;
};

/** One outfit: the body with its skeleton, and its changing parts. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2Costume
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Costume")
	FString Name;

	/** The whole wrestler in one mesh: used where no part changes, and for the bounds of the moving body. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Costume")
	TSoftObjectPtr<USkeletalMesh> FullBody;

	/** The wrestler without the changing parts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Costume")
	TSoftObjectPtr<USkeletalMesh> Body;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Costume", meta=(TitleProperty="Part"))
	TArray<FSD2BodyPartMesh> Parts;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Costume")
	FSD2HairData Hair;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Costume")
	ESD2BodyExtra Extra = ESD2BodyExtra::None;

	/** Where each of the 31 bones sits on its parent, in SD2 units. The simulation's skeleton: it must be the mesh's. (SD2 has
	 *  one for every body, so the women have another one in the referee's shirt.) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Costume")
	TArray<FIntVector> BoneOffsets;

	static constexpr int32 NumBones = 31;

	bool IsSet() const { return !FullBody.IsNull(); }
	/** has a mesh and a skeleton */
	bool IsComplete() const { return IsSet() && BoneOffsets.Num() >= NumBones; }
};

/** How good a wrestler is at each style of move, 1 to 5. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2Abilities
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Abilities", meta=(ClampMin=0, ClampMax=5))
	int32 Power = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Abilities", meta=(ClampMin=0, ClampMax=5))
	int32 Speed = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Abilities", meta=(ClampMin=0, ClampMax=5))
	int32 Technical = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Abilities", meta=(ClampMin=0, ClampMax=5))
	int32 Rough = 1;

	int32 Get(ESD2MoveStyle Style) const
	{
		return Style == ESD2MoveStyle::Power ? Power : Style == ESD2MoveStyle::Speed ? Speed : Style == ESD2MoveStyle::Technical ? Technical : Rough;
	}
};

/** Does a wrestler run into the matches of others? */
UENUM(BlueprintType)
enum class ESD2RunsIn : uint8
{
	/** For his team, his friends and the wrestler he manages. */
	ForHisOwn,
	/** The same, and for anybody else as well. */
	Gladly,
	/** Hardly for anybody. */
	Seldom,
	Never,
};

/** Whom a wrestler gets on with. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2Relations
{
	GENERATED_BODY()

	/** They run in for him, whether they are in a team with him or not. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Relations", meta=(EditCondition="!bFriendOfAll"))
	TArray<TSoftObjectPtr<USD2WrestlerData>> Friends;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Relations")
	bool bFriendOfAll = false;

	/** They leave him alone, even as his partners. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Relations", meta=(EditCondition="!bEnemyOfAll"))
	TArray<TSoftObjectPtr<USD2WrestlerData>> Enemies;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Relations")
	bool bEnemyOfAll = false;

	/** Does he run in himself? */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Relations")
	ESD2RunsIn RunsIn = ESD2RunsIn::ForHisOwn;

	/** The same person under other names: he does not run in while one of these can be picked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Relations")
	TArray<TSoftObjectPtr<USD2WrestlerData>> SamePersonAs;

	/** All his other names. The latest one that comes into the game takes the places of the others: rankings, teams, stables. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Relations")
	TArray<TSoftObjectPtr<USD2WrestlerData>> OtherNames;
};

/**
 *  A wrestler: everything the game knows about him (SD2's CHAR record plus the port's meshes, sounds and pictures).
 *  A new wrestler is a new asset of this class, added to the roster asset. No code.
 */
UCLASS(BlueprintType)
class PRJSD_API USD2WrestlerData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	// ------------------------------------------------------------------------------------------------ who he is

	/** The name on the plate, at most 18 characters. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AssetRegistrySearchable, Category="Wrestler")
	FString DisplayName;

	/** His number. Titles, rankings and records are saved under it, so it must be his alone and never change. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AssetRegistrySearchable, Category="Wrestler", meta=(ClampMin=0, ClampMax=254))
	int32 Number = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestler")
	bool bFemale = false;

	/** She is in the men's title matches as well as in the women's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestler", meta=(EditCondition="bFemale"))
	bool bAmongTheMen = false;

	/** Light enough for the light heavyweight title. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestler")
	bool bLightHeavyweight = false;

	/** The name of the special move on the select screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestler")
	FString SpecialMoveName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestler", meta=(ClampMin=0))
	int32 HeightFeet = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestler", meta=(ClampMin=0, ClampMax=11))
	int32 HeightInches = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestler", meta=(ClampMin=0))
	int32 WeightPounds = 0;

	/** The picture on the select and match-up screens. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wrestler")
	TSoftObjectPtr<UTexture2D> Portrait;

	/** What the crowd holds up for him in a match: three signs side by side. Empty = nobody has one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UTexture2D> CrowdSigns;

	// ------------------------------------------------------------------------------------------------ his look

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta=(TitleProperty="Name"))
	TArray<FSD2Costume> Costumes;

	/** The costume he wrestles in (0 = the first of the list). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta=(ClampMin=0))
	int32 MatchCostume = 0;

	/** What he wears as a special referee. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	FSD2Costume RefereeCostume;

	/** His own look (face 8) also shows when a motion asks for an open mouth. SD2 does it for one head only. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", AdvancedDisplay)
	bool bOwnFaceWhenShouting = false;

	/** A created wrestler: his hands have no claw shape. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", AdvancedDisplay)
	bool bCreated = false;

	/** Is not in the roster: only the stories of a season know him (USD2SeasonData::StoryPeople)... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stories")
	bool bOnlyInStories = false;

	/** ...and he is this wrestler in other clothes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stories", meta=(EditCondition="bOnlyInStories"))
	TSoftObjectPtr<USD2WrestlerData> SecondLookOf;

	// ------------------------------------------------------------------------------------------------ his body

	/** Size of skeleton and mesh, 4096 = the size it was made in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Body", meta=(ClampMin=1024, ClampMax=8192))
	int32 BodyScale = 4096;

	// ------------------------------------------------------------------------------------------------ how he fights

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fighting")
	FSD2Abilities Offence;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fighting")
	FSD2Abilities Defence;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fighting")
	TObjectPtr<USD2MovesetData> Moveset;

	/** The weapon he brings to a hardcore match (item number, 0 = a random one). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fighting", meta=(ClampMin=0))
	int32 HardcoreWeapon = 0;

	/** How likely he is to do what when the computer plays him (none = the default of DA_SD2_AI)... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fighting", meta=(RequiredAssetDataTags="RowStructure=/Script/PRJSD.SD2AiChance"))
	TObjectPtr<UDataTable> CpuProfile;

	/** ...and when he is the special referee. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fighting", meta=(RequiredAssetDataTags="RowStructure=/Script/PRJSD.SD2AiChance"))
	TObjectPtr<UDataTable> CpuProfileAsReferee;

	// ------------------------------------------------------------------------------------------------ whom he knows

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Relations", meta=(ShowOnlyInnerProperties))
	FSD2Relations Relations;

	// ------------------------------------------------------------------------------------------------ his entrance

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entrance")
	TSoftObjectPtr<USD2EntranceData> Entrance;

	/** The music when he wins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entrance")
	TSoftObjectPtr<USoundBase> VictoryTheme;

	/** can be put into a match: he has a body, a skeleton and a moveset */
	bool IsPlayable() const { return Costumes.IsValidIndex(MatchCostume) && Costumes[MatchCostume].IsComplete() && Moveset; }

	/** the look he is shown in: as referee the referee costume, else costume Index (-1 = the one he wrestles in) */
	const FSD2Costume* FindCostume(bool bReferee, int32 Index = -1) const;

	/** what a match loads for him: his meshes, his music */
	void GetMatchAssets(TArray<FSoftObjectPath>& Out) const;
	/** what he throws off in his finisher (FSD2ThrowsOff::Mesh), null for almost everybody */
	TSoftObjectPtr<UStaticMesh> GetThrownOff() const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
