// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "SD2/Match/SD2MatchFeature.h"
#include "SD2PrizeFeature.generated.h"

class ASD2PrizeActor;

/** A title hangs over the ring: whoever climbs up and takes it wins. The items are what there is to climb. */
UCLASS(meta=(DisplayName="Title Over The Ring"))
class PRJSD_API USD2PrizeFeature : public USD2ItemsFeature
{
	GENERATED_BODY()

public:

	/** What hangs there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Title")
	TObjectPtr<USD2ItemData> Prize;

	virtual void ApplyRules(FSD2MatchRules& Rules) const override;
	virtual void PlaceItems(ASD2MatchGameMode& Match, ESD2ItemPlacement Which) override;
	virtual void StageFrame(ASD2MatchGameMode& Match, const TArray<FSD2Fighter*>& Fighters) override;
	virtual void Present(ASD2MatchGameMode& Match, float Alpha) override;
	virtual void WinnerScreen(ASD2MatchGameMode& Match) override;

private:

	void HangPrize(ASD2MatchGameMode& Match);

	UPROPERTY(Transient)
	TObjectPtr<ASD2PrizeActor> PrizeActor;
};
