// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "SD2/Match/SD2MatchFeature.h"
#include "SD2TournamentFeature.generated.h"

class USD2MatchTypeData;
class USD2TournamentData;

/**
 *  This is no match but a tournament: whoever enters is drawn into a tree with others, and the winner of each match goes on to
 *  the next until one is left. The front end plays it (FSD2Tournament, FSD2BracketScreen), its matches are of other types.
 */
UCLASS(meta=(DisplayName="Tournament"))
class PRJSD_API USD2TournamentFeature : public USD2MatchFeature
{
	GENERATED_BODY()

public:

	/** Its tree. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tournament")
	TObjectPtr<USD2TournamentData> Tournament;

	/** The kinds of match that are drawn, each for two men. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tournament")
	TArray<TObjectPtr<USD2MatchTypeData>> Matches;
};
