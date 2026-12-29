// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "SD2/Match/SD2MatchFeature.h"
#include "SD2HardcoreFeature.generated.h"

/** Everybody brings his own weapon, a new one can be had from under the ring at any time; no ring steps. */
UCLASS(meta=(DisplayName="Hardcore Weapons"))
class PRJSD_API USD2HardcoreFeature : public USD2MatchFeature
{
	GENERATED_BODY()

public:

	virtual void ApplyRules(FSD2MatchRules& Rules) const override;
	virtual void BeforeTheBell(ASD2MatchGameMode& Match) override;
};
