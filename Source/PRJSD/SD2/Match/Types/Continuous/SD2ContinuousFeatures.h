// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "SD2/Match/SD2Arrival.h"
#include "SD2/Match/SD2MatchFeature.h"
#include "SD2ContinuousFeatures.generated.h"

/** Iron man: the match runs until the time is up, whoever has won the most falls by then wins. */
UCLASS(meta=(DisplayName="Most Falls Wins"))
class PRJSD_API USD2IronManFeature : public USD2MatchFeature
{
	GENERATED_BODY()

public:

	virtual void ApplyRules(FSD2MatchRules& Rules) const override;
};

/** The champion starts with the title, whoever beats the holder has it, the holder when the time is up is the champion. */
UCLASS(meta=(DisplayName="Title Changes Hands"))
class PRJSD_API USD2TitleHolderFeature : public USD2MatchFeature
{
	GENERATED_BODY()

public:

	virtual void ApplyRules(FSD2MatchRules& Rules) const override;
	virtual void BeforeTheBell(ASD2MatchGameMode& Match) override;
};

/** One man against one opponent after another, until he is beaten or the time is up. */
UCLASS(meta=(DisplayName="One Opponent After Another"))
class PRJSD_API USD2SlobberFeature : public USD2MatchFeature
{
	GENERATED_BODY()

public:

	/** How well the opponents play, whatever the difficulty (0 to 2). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Opponents", meta=(ClampMin=0, ClampMax=2))
	int32 Difficulty = 1;

	/** Their stamina, a fraction of what they usually have: 4 = a quarter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Opponents", meta=(ClampMin=1))
	int32 StaminaDivisor = 4;

	/** SmackDown! specials an opponent comes with and can store. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Opponents", meta=(ClampMin=0, ClampMax=5))
	int32 StartSpecials = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Opponents", meta=(ClampMin=0, ClampMax=5))
	int32 MaxSpecials = 2;

	/** How the next one comes into the match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Opponents")
	FSD2Arrival Arrival;

	/** CHARGE SPEED of everybody's SmackDown! meter: 0 normal, 1 fast, 2 fastest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match", meta=(ClampMin=0, ClampMax=2))
	int32 ChargeSpeed = 2;

	virtual void ApplyRules(FSD2MatchRules& Rules) const override;
	virtual void WrestlerReady(ASD2MatchGameMode& Match, ASD2Wrestler& Wrestler) override;
	/** (the first opponent is drawn after the entrances, FUN_800166C0) */
	virtual bool HasEntrance(const ASD2MatchGameMode& Match, int32 Place) const override { return Place == 0; }

	/** what the match does to a wrestler: the charge speed, and whoever is not on the first place is an opponent, on the
	 *  other team and with less stamina (FUN_800166C0, FUN_80016008) */
	void SetUp(FSD2Fighter& F) const;
};
