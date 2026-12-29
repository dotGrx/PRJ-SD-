// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2/Data/SD2SeasonData.h"
#include "SD2PpvData.generated.h"

class USD2MatchTypeData;
class USD2TitleData;
class USD2WrestlerData;

/** Matches that draw the same people: a man who fills the hall alone need not do so with a partner. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2PpvMatchClass
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Class")
	FName Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Class")
	TArray<TSoftObjectPtr<USD2MatchTypeData>> Matches;
};

/** What the audience thinks of a man. Ratings are in tenths of a percent. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2PpvMan
{
	GENERATED_BODY()

	/** None: everybody who has no line of his own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Man", meta=(MayBeEmpty))
	TSoftObjectPtr<USD2WrestlerData> Wrestler;

	/** How big a star he is; the men of a match together say how much luck can do for it (USD2PpvData::Luck). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Man", meta=(ClampMin=0))
	int32 Stars = 0;

	/** What he is worth, one number for every class of match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Man")
	TArray<int32> Draws;
};

/** Luck: a number from Least on, but below Below. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2PpvLuck
{
	GENERATED_BODY()

	/** When the men of the match have so many stars together, or more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Luck", meta=(ClampMin=0))
	int32 Stars = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Luck")
	int32 Least = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Luck")
	int32 Below = 1;
};

USTRUCT(BlueprintType)
struct PRJSD_API FSD2PpvTitle
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	TSoftObjectPtr<USD2TitleData> Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	int32 Worth = 0;
};

/** So much for up to so many. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2PpvStep
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Step", meta=(ClampMin=0))
	int32 UpTo = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Step")
	int32 Worth = 0;
};

/** What the hits a man has taken are worth in a match of some length: the longer it is, the more of them it takes. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2PpvLength
{
	GENERATED_BODY()

	/** In matches of up to so many minutes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Length", meta=(ClampMin=0, Units="min"))
	int32 UpTo = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Length")
	TArray<FSD2PpvStep> Hits;
};

/** What a match that was held brings besides its men: for each of them, what he has done in it. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2PpvAction
{
	GENERATED_BODY()

	/** The first one that is long enough. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Action")
	TArray<FSD2PpvLength> Lengths;

	/** Things picked up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Action")
	TArray<FSD2PpvStep> Things;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Action")
	int32 Special = 0;

	/** No more than so many of them count. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Action", meta=(ClampMin=0))
	int32 MostSpecials = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Action")
	int32 WonWithASpecial = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Action")
	int32 PinLetGo = 0;
};

/** One of the best matches a new game has. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2PpvFirstMatch
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	int32 Rating = 0;

	/** Its place on the card, 0 = the first match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match", meta=(ClampMin=0, ClampMax=7))
	int32 Number = 0;

	/** USD2SeasonData::Matches */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	FName Kind;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match", meta=(MayBeEmpty))
	TSoftObjectPtr<USD2TitleData> Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	TSoftObjectPtr<USD2WrestlerData> Winner;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match")
	TSoftObjectPtr<USD2WrestlerData> Loser;
};

/**
 *  CREATE A P.P.V. (DA_SD2_Ppv): what a new P.P.V. is, how the audience rates its matches and which are the best ones of a new game (SmackDown! 2's
 *  EXE/0003, RE/ppv_findings.md). Kinds of match, cards and places are those of the season (USD2SeasonData). Exported by RE/tools/ue_ppv.py.
 */
UCLASS(BlueprintType)
class PRJSD_API USD2PpvData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	/** The show of the season's calendar that it is like: its arena, its mat, its music and what is drawn for its card. 0 = the first one of the year. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Show", meta=(ClampMin=0))
	int32 Show = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Show")
	FString Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Show", meta=(ClampMin=1))
	int32 LongestName = 1;

	/** Matches that can't be made for it: they need more men than a place on its card has, or a show of their own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Show")
	TArray<TSoftObjectPtr<USD2MatchTypeData>> NotInIt;

	/** The card a new one begins with is drawn like a season's; these kinds of match are more or less likely than there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Show", meta=(TitleProperty="Kind"))
	TArray<FSD2SeasonKindWeights> Weights;

	// ---- the audience, in tenths of a percent

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rating")
	TArray<FSD2PpvMatchClass> Classes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rating", meta=(TitleProperty="Wrestler"))
	TArray<FSD2PpvMan> Men;

	/** Everybody else. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rating")
	FSD2PpvMan Others;

	/** By the stars of a match, from none on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rating")
	TArray<FSD2PpvLuck> Luck;

	/** The first one of these that is at stake counts, and every other one brings so much more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rating")
	TArray<FSD2PpvTitle> Titles;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rating")
	int32 OtherTitle = 0;

	/** What the men have done, if the match was held... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rating")
	FSD2PpvAction Action;

	/** ...and a little more luck if it was skipped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rating")
	FSD2PpvLuck Skipped;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rating")
	int32 BestRating = 1;

	// ---- AUDIENCE RANKING

	/** So many of the best P.P.V.s, and of the best matches, are kept. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ranking", meta=(ClampMin=1))
	int32 Kept = 1;

	/** A new game: P.P.V.s with the usual name and this rating. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ranking")
	int32 FirstRating = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ranking", meta=(TitleProperty="Rating"))
	TArray<FSD2PpvFirstMatch> FirstMatches;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
