// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2RosterData.generated.h"

class USD2WrestlerData;

/** One wrestler of the roster. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2RosterEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Roster")
	TObjectPtr<USD2WrestlerData> Wrestler;

	/** Can be chosen from the start. Off: in SmackDown! 2 he must be won in a season first (USD2GameData::bEverythingUnlocked). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Roster")
	bool bUnlocked = true;

	/** Never on the select screen (the two wrestlers SD2 cut). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Roster")
	bool bHidden = false;
};

/** Some numbers in a row. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2NumberRange
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Numbers", meta=(ClampMin=0))
	int32 First = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Numbers", meta=(ClampMin=0))
	int32 Count = 0;
};

/** The wrestlers of the game in the order of the select screen (DA_SD2_Roster). */
UCLASS(BlueprintType)
class PRJSD_API USD2RosterData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Roster", meta=(TitleProperty="Wrestler"))
	TArray<FSD2RosterEntry> Wrestlers;

	/** Whom each of the four places starts on, the first time the select screen opens. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Roster")
	TArray<TObjectPtr<USD2WrestlerData>> FirstPicks;

	/** The same while the second one of them cannot be chosen: he is still locked, or the match is not for him. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Roster")
	TArray<TObjectPtr<USD2WrestlerData>> FirstPicksWithoutSecond;

	/** The numbers a wrestler can have (USD2WrestlerData::Number). Whoever comes by chance, into a tournament for example, is drawn
	 *  from these, and once more where nobody has the number. At most 256 of them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Roster", meta=(TitleProperty="First"))
	TArray<FSD2NumberRange> Numbers;

	int32 GetNumNumbers() const;
	/** the n-th of them, -1 = there are not that many */
	int32 GetNumber(int32 n) const;

	/** the wrestler with a number, null if there is none */
	const USD2WrestlerData* FindByNumber(int32 Number) const;

	/** he is on the select screen */
	bool CanBePicked(const FSD2RosterEntry& Entry) const;
	bool CanBePicked(const USD2WrestlerData* Wrestler) const;

	/** the wrestler a word means: the asset's name (CH_TheRock), that name without CH_, his folder (000_TheRock), his number
	 *  or his plate name, spaces ignored. For the command line and tests */
	const USD2WrestlerData* FindByName(const FString& Word) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
