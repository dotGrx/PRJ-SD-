// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Match/Types/Continuous/SD2ContinuousFeatures.h"
#include "SD2/Match/SD2MatchGameMode.h"
#include "SD2/Wrestler/SD2Wrestler.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

void USD2IronManFeature::ApplyRules(FSD2MatchRules& Rules) const
{
	Rules.bContinuous = true;
	Rules.bFallsScore = true;
}

void USD2TitleHolderFeature::ApplyRules(FSD2MatchRules& Rules) const
{
	Rules.bContinuous = true;
	Rules.bTitleHolder = true;
}

void USD2TitleHolderFeature::BeforeTheBell(ASD2MatchGameMode& Match)
{
	// CA (match_all.c 2139): the first slot whose setup flags (+11) have bit 3 (the champion with his title on the line) holds
	// it: 0x800963B4[slot] = 1. -SD2TitleHolder=<slot> for probes
	int32 Holder = -1;
	FParse::Value(FCommandLine::Get(), TEXT("SD2TitleHolder="), Holder);
	for (const ASD2Wrestler* W : Match.GetWrestlers())
	{
		const FSD2MatchEntrant* E = Match.FindEntrant(W->Fighter.Index);
		if (Holder < 0 && E && (E->TitleFlags & 8))
		{
			Holder = W->Fighter.Index;
		}
	}
	if (Holder >= 0 && Holder < int32(UE_ARRAY_COUNT(Match.Continuous.Falls)))
	{
		Match.Continuous.Falls[Holder] = 1;
	}
	UE_LOG(LogTemp, Display, TEXT("SD2: time limit title: holder at the bell %d"), Holder);
}

void USD2SlobberFeature::ApplyRules(FSD2MatchRules& Rules) const
{
	Rules.bContinuous = true;
	Rules.bSlobber = true;
}

void USD2SlobberFeature::WrestlerReady(ASD2MatchGameMode& Match, ASD2Wrestler& Wrestler)
{
	SetUp(Wrestler.Fighter);
}

void USD2SlobberFeature::SetUp(FSD2Fighter& F) const
{
	F.MeterSpeed = ChargeSpeed;                                  // 0x80080923
	if (F.Index == 0)
	{
		return;
	}
	F.Team = FSD2ContinuousMatch::OpponentTeam;
	for (int32 k = 0; k < int32(UE_ARRAY_COUNT(F.Hp)); ++k)
	{
		F.HpMax[k] = (int16)FMath::Max(1, F.HpMax[k] / FMath::Max(1, StaminaDivisor));   // hp >> 2, at least 1 (120 -> 30)
		F.Hp[k] = F.HpMax[k];
	}
}
