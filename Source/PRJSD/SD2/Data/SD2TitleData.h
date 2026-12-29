// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2TitleData.generated.h"

class UStaticMesh;
class USD2WrestlerData;
class UTexture2D;

/** Who can hold a title. */
UENUM(BlueprintType)
enum class ESD2TitleClass : uint8
{
	/** Men, and the women who wrestle men. */
	Open,
	/** Light heavyweights only. */
	LightHeavyweights,
	/** Women only. */
	Women,
	/** Two men together. */
	TagTeams,
};

/** Two men who are ranked as a tag team. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2RankedPair
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ranking")
	TSoftObjectPtr<USD2WrestlerData> First;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ranking")
	TSoftObjectPtr<USD2WrestlerData> Second;
};

/** A championship (TI_*): who can hold it, its belt, and its ranking in a new game. */
UCLASS(BlueprintType)
class PRJSD_API USD2TitleData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	/** SD2's number of the title. Matches and saves know it by this, so it must be its own and never change. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AssetRegistrySearchable, Category="Title", meta=(ClampMin=1, ClampMax=8))
	int32 Number = 1;

	/** Its name in the menus. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AssetRegistrySearchable, Category="Title")
	FString DisplayName;

	/** What the name plate calls its holder. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	FString ChampionName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	ESD2TitleClass Class = ESD2TitleClass::Open;

	/** Only hardcore matches are about it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	bool bHardcoreMatchesOnly = false;

	/** The belt the champion carries on his way out when the title is at stake. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	TSoftObjectPtr<UStaticMesh> Belt;

	/** The belt on the card of a show, and the big one on BELT RECORDS. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	TSoftObjectPtr<UTexture2D> SmallPicture;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	TSoftObjectPtr<UTexture2D> Picture;

	/** The ranking of a new game, the champion first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ranking", meta=(EditCondition="Class != ESD2TitleClass::TagTeams"))
	TArray<TSoftObjectPtr<USD2WrestlerData>> Ranking;

	/** The ranking of the tag teams of a new game, the champions first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ranking", meta=(EditCondition="Class == ESD2TitleClass::TagTeams", TitleProperty="First"))
	TArray<FSD2RankedPair> TeamRanking;

	/** its bit where a match says which titles are at stake, or a wrestler which of them he holds */
	uint8 GetBit() const { return uint8(1 << (Number - 1)); }
	bool IsForTeams() const { return Class == ESD2TitleClass::TagTeams; }

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};

/** Where a wrestler goes who comes into the game later on. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2RankingEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ranking")
	TSoftObjectPtr<USD2WrestlerData> Wrestler;

	/** The first of these rankings that has a place left takes him in. None = the men who are not ranked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ranking")
	TArray<TObjectPtr<USD2TitleData>> Rankings;
};

/** The titles of the game (DA_SD2_Titles). */
UCLASS(BlueprintType)
class PRJSD_API USD2TitleLibrary : public USD2DataAsset
{
	GENERATED_BODY()

public:

	/** From the most to the least important: who holds two comes out with the first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Titles")
	TArray<TObjectPtr<USD2TitleData>> Titles;

	/** Who is not in the ranking of any title. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Titles")
	TArray<TSoftObjectPtr<USD2WrestlerData>> Unranked;

	/** So many men or teams a ranking has room for. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Climbing", meta=(ClampMin=2, ClampMax=100))
	int32 Places = 20;

	/** Who beats a better man takes his place. So many wins over others bring him up one place. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Climbing", meta=(ClampMin=1))
	int32 WinsToMoveUp = 5;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Climbing", meta=(ClampMin=1))
	int32 TeamWinsToMoveUp = 3;

	/** Who comes into the game later on (unlocked, created) goes into the first of these rankings that has a place left. None = the men
	 *  who are not ranked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Newcomers")
	TArray<TObjectPtr<USD2TitleData>> EntryOfOthers;

	/** Those who go somewhere else first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Newcomers", meta=(TitleProperty="Wrestler"))
	TArray<FSD2RankingEntry> Entries;

	/** Those who never come into a ranking. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Newcomers")
	TArray<TSoftObjectPtr<USD2WrestlerData>> NeverRanked;

	const USD2TitleData* Find(int32 Number) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
