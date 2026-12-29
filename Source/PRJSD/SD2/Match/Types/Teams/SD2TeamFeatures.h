// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "SD2/Match/SD2MatchFeature.h"
#include "SD2/Match/SD2MatchRules.h"
#include "SD2TeamFeatures.generated.h"

/**
 *  Tag teams: one man of each team wrestles, his partner waits on the apron for the tag. The men of the places 1 and 2 are a
 *  team, and those of 3 and 4; a man whose neighbour is missing (ONE ON TAG) has no partner. What they do about it is in the
 *  wrestlers (FSD2Fighter::TagSwap and its callers) and in the computer players (SD2AiTeam.cpp).
 */
UCLASS(meta=(DisplayName="Tag Teams"))
class PRJSD_API USD2TagFeature : public USD2MatchFeature
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tag", meta=(ShowOnlyInnerProperties))
	FSD2TagRules Tag;

	virtual void ApplyRules(FSD2MatchRules& Rules) const override;
	virtual void MenReady(ASD2MatchGameMode& Match) override;

	/** the partners of a match, by their places (null = nobody there); they stand in the ring, the second man of a team has to leave it */
	static void PairUp(TConstArrayView<FSD2Fighter*> BySlot);
};

/** One man against several at once. */
UCLASS(meta=(DisplayName="Handicap"))
class PRJSD_API USD2HandicapFeature : public USD2MatchFeature
{
	GENERATED_BODY()

public:

	virtual void ApplyRules(FSD2MatchRules& Rules) const override;
};

/** Battle royal: a beaten man is out, but he stays at the ringside; the last one in the match wins. */
UCLASS(meta=(DisplayName="Elimination"))
class PRJSD_API USD2EliminationFeature : public USD2MatchFeature
{
	GENERATED_BODY()

public:

	virtual void ApplyRules(FSD2MatchRules& Rules) const override;
};
