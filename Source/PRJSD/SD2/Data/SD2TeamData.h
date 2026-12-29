// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2TeamData.generated.h"

class USD2EntranceData;
class USD2FontData;
class USD2MovieData;
class USD2WrestlerData;

/** Men who stick together, a tag team or a stable: two of them come out as a team, any of them runs in for another, and the season keeps them apart from their
 *  enemies. The game has some ready-made ones (USD2TeamData), CREATE A STABLE makes others. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2Stable
{
	GENERATED_BODY()

	/** a line of the name plate has room for so many letters */
	static constexpr int32 LettersInLine = 18;
	static constexpr int32 MostMembers = 4;
	static constexpr int32 FewestMembers = 2;

	/** Its name in one or two lines. Both begin at the same point of the plate, and the wider one is in the middle there, with all its blanks: some before a line move it to the right, some behind it to the left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stable", SaveGame)
	FString FirstLine;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stable", SaveGame)
	FString SecondLine;

	/** Two who come out together walk in this order. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stable", SaveGame)
	TArray<TSoftObjectPtr<USD2WrestlerData>> Members;

	/** How they come out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entrance", SaveGame)
	TSoftObjectPtr<USD2EntranceData> Entrance;

	/** The movie behind them, also when they come out as the champions. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entrance", SaveGame)
	TSoftObjectPtr<USD2MovieData> Movie;

	/** a place for a stable without members is free */
	bool IsThere() const { return Members.Num() > 0; }
	bool Has(const USD2WrestlerData* Man) const;
	/** the same with somebody's number */
	bool Has(int32 Man) const;
	/** everybody of the other one is in this one, too */
	bool HasAllOf(const FSD2Stable& Other) const;

	/** the name as it was entered, both lines in one text with all blanks between them, and back. Without those behind it: SD2's own names have some */
	FString GetName() const;
	void SetName(const FString& Name);
	/** for whoever reads a log */
	FString Describe() const;

	/** FUN_800B3200: how far the middles of the two lines are from the middle of the plate */
	FIntPoint GetPlateOffset(const USD2FontData* Font) const;

	bool operator==(const FSD2Stable& O) const
	{
		return GetName() == O.GetName() && Members == O.Members && Entrance == O.Entrance && Movie == O.Movie;
	}

#if WITH_EDITOR
	/** nothing: it is as it should be */
	FString WhatIsWrong() const;
#endif
};

/** Somebody and who comes out with him and stands by him (CREATE A MANAGER). */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2ManagerPair
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pair", SaveGame)
	TSoftObjectPtr<USD2WrestlerData> Wrestler;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pair", SaveGame)
	TSoftObjectPtr<USD2WrestlerData> Manager;

	bool IsThere() const { return !Wrestler.IsNull() || !Manager.IsNull(); }
	bool operator==(const FSD2ManagerPair& O) const { return Wrestler == O.Wrestler && Manager == O.Manager; }
};

/** A ready-made stable (TM_*). */
UCLASS(BlueprintType)
class PRJSD_API USD2TeamData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Team", meta=(ShowOnlyInnerProperties))
	FSD2Stable Stable;

	/** Not there from the start: it comes as soon as its last member is unlocked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Team")
	bool bLocked = false;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};

/** An entrance a stable can have. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2StableMoves
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Moves")
	FString Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Moves")
	TSoftObjectPtr<USD2EntranceData> Entrance;

	/** It can be had when all of these are unlocked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Moves")
	TArray<TSoftObjectPtr<USD2WrestlerData>> Needs;
};

/** A movie a stable can have. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2StableMovie
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movie")
	FString Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movie")
	TSoftObjectPtr<USD2MovieData> Movie;

	/** It can be had when all of these are unlocked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movie")
	TArray<TSoftObjectPtr<USD2WrestlerData>> Needs;
};

/** The stables and the managers a new game begins with, and what others can be made of (DA_SD2_Teams). */
UCLASS(BlueprintType)
class PRJSD_API USD2TeamLibrary : public USD2DataAsset
{
	GENERATED_BODY()

public:

	/** The ready-made stables. Men who are together in more than one stable come out as the first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stables")
	TArray<TObjectPtr<USD2TeamData>> Teams;

	/** There is room for so many. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stables", meta=(ClampMin=1))
	int32 NumStables = 1;

	/** What a player can choose from. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stables", meta=(TitleProperty="Name"))
	TArray<FSD2StableMovie> Movies;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stables", meta=(TitleProperty="Name"))
	TArray<FSD2StableMoves> Moves;

	/** Who is whose manager. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Managers", meta=(TitleProperty="Wrestler"))
	TArray<FSD2ManagerPair> Pairs;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Managers", meta=(ClampMin=1))
	int32 NumPairs = 1;

	const FSD2StableMovie* FindMovie(const TSoftObjectPtr<USD2MovieData>& Movie) const { return Movies.FindByPredicate([&](const FSD2StableMovie& M) { return M.Movie == Movie; }); }
	const FSD2StableMoves* FindMoves(const TSoftObjectPtr<USD2EntranceData>& Entrance) const { return Moves.FindByPredicate([&](const FSD2StableMoves& M) { return M.Entrance == Entrance; }); }

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
