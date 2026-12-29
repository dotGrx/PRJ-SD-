// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2/Data/SD2ThingData.h"
#include "Templates/SubclassOf.h"
#include "SD2ItemData.generated.h"

class ASD2PropActor;
class UStaticMesh;
class USD2ArenaData;
struct FSD2Rng;

/** How an item is picked up, carried, swung and thrown: every motion with an item has a variation for each of these. */
UENUM(BlueprintType)
enum class ESD2ItemHandling : uint8
{
	/** Ring steps: lifted with both arms. */
	Heavy,
	/** A belt, a hammer, a cake on its tray. */
	OneHanded,
	/** A bat, a pipe, a cane. */
	Stick,
	Chair,
	/** Something as big as a man. */
	Large,
	Table,
	Ladder,
	Casket,
};

/**
 *  Something that can lie around at the ring: a weapon, a table, a ladder, the casket, the ring steps (IT_*). The things that
 *  stand in the backstage areas belong to their arena.
 */
UCLASS(BlueprintType)
class PRJSD_API USD2ItemData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	FString DisplayName;

	/** The number SD2 knows it by. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	int32 Number = 0;

	/** What it does in the match: a weapon, a table that breaks, a ladder that can be climbed, the casket. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	TSubclassOf<ASD2PropActor> ActorClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	ESD2ItemHandling Handling = ESD2ItemHandling::OneHanded;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UStaticMesh> Mesh;

	/** Its other shape: a table in pieces, a ladder set up, a casket with the lid closed. Empty: it has none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UStaticMesh> SecondMesh;

	/** Its body on the floor: up to three balls of this radius in a row... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Body", meta=(ClampMin=0))
	int32 Radius = 0;

	/** ...this far apart (0 = just one)... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Body")
	int32 Spacing = 0;

	/** ...this high up (y points down)... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Body")
	int32 Height = 0;

	/** ...and moved along the row by this much. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Body")
	int32 Offset = 0;

	/** What hits a man when it is swung. No points: the shape all items of its handling have (DA_SD2_Items). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Body")
	FSD2ItemHitShape HitShape;

	/** Its sound when it hits somebody and when it lands, numbers of the sound bank. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	int32 HitSound = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	int32 LandSound = 0;

	/** What it does in a match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rules")
	FSD2ThingRules Rules;
};

/** One draw of the lottery under the ring. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2RandomItem
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	TObjectPtr<USD2ItemData> Item;

	/** A blank: draw again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	bool bDrawAgain = false;
};

/** The items an arena has. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ArenaItems
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	TSoftObjectPtr<USD2ArenaData> Arena;

	/** Only these come out from under its ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	TArray<TObjectPtr<USD2ItemData>> Items;
};

/** Every item of the game (DA_SD2_Items). */
UCLASS(BlueprintType)
class PRJSD_API USD2ItemLibrary : public USD2DataAsset
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Items")
	TArray<TObjectPtr<USD2ItemData>> Items;

	/** What hits a man, one shape per handling. The backstage furniture uses more of them than the items here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Items")
	TArray<FSD2ItemHitShape> HitShapes;

	/** What can come out from under the ring in a hardcore match; every entry has the same chance, one that the arena does not
	 *  have means drawing again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Random weapons")
	TArray<FSD2RandomItem> RandomItems;

	/** What each arena has. An arena that is not listed has everything. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Random weapons")
	TArray<FSD2ArenaItems> ArenaItems;

	/** the item with a number, null if there is none; the static one asks the game's library */
	const USD2ItemData* Find(int32 Number) const;
	static const USD2ItemData* FindItem(int32 Number);

	/** the shape that hits somebody: the item's own, else the one of its handling; null if there is none */
	const FSD2ItemHitShape* FindHitShape(int32 Number, int32 Handling) const;

	/** the arena of a stage number has this item */
	bool HasItem(int32 Stage, const USD2ItemData* Item) const;

	/** draws a random item an arena has, not the one that is being swapped (FUN_800172A4 with type 0: one RAND() per draw);
	 *  null if the arena has none of them */
	const USD2ItemData* PickRandom(FSD2Rng& Rng, int32 Stage, const USD2ItemData* Except = nullptr) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
