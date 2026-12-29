// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2CrowdSigns.generated.h"

class UTexture2D;
class USD2ArenaData;
class USD2WrestlerData;
struct FSD2MatchEntrant;
class ASD2Venue;

/**
 *  Whose signs the crowd holds up (RE/arena_findings.md 3). SD2 keeps a part of its picture memory for the signs of each of the four men: his
 *  loader fills it (FUN_8003E244), and the stage can fill the first one (STG/0002). The people for a place hold up what is there; those for a
 *  place that nobody has, or whose man only comes later, hold up the first man's (FUN_80034454 / FUN_8003AA94).
 */
USTRUCT()
struct PRJSD_API FSD2CrowdSigns
{
	GENERATED_BODY()

	static constexpr int32 Places = 4;

	/** the arena is built, at the start of the match or when it comes there from somewhere else: its own signs are up for the first man */
	void ArenaIsBuilt(const USD2ArenaData* Arena, const TArray<FSD2MatchEntrant>& Entrants);

	/** a man takes his place. Who has no signs changes nothing: what was up stays up */
	void ManIsHere(int32 Place, const USD2WrestlerData* Who);

	/** what the people for a place hold up; null: nothing */
	UTexture2D* For(int32 Place) const;

	/** the people there hold them up from now on */
	void Show(ASD2Venue& Venue) const;

private:

	/** by place */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> Pictures;

	/** whose signs are held up for each place */
	int32 Whose[Places] = { 0, 0, 0, 0 };
};
