// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Match/Types/Teams/SD2TeamFeatures.h"
#include "SD2/Input/SD2Pads.h"
#include "SD2/Match/SD2MatchGameMode.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Data/SD2StateMotions.h"

void USD2TagFeature::ApplyRules(FSD2MatchRules& Rules) const
{
	Rules.bTag = true;
	Rules.Tag = Tag;
}

void USD2TagFeature::MenReady(ASD2MatchGameMode& Match)
{
	PairUp(Match.FightersBySlot());
}

void USD2TagFeature::PairUp(TConstArrayView<FSD2Fighter*> BySlot)
{
	// FUN_800166C0 under C1
	const USD2StateMotions& Mo = SD2::Motions();
	for (int32 i = 0; i + 1 < BySlot.Num(); i += 2)
	{
		FSD2Fighter* First = BySlot[i];
		FSD2Fighter* Second = BySlot[i + 1];
		if (!First || !Second)
		{
			continue;
		}
		Second->HandOver = Second->MatchRules().Tag.PlayerKeepsHimAtTheBell;
		Second->MatchRole = SD2Role::NotLegal;
		Second->RopeSide = Second->Index;
		Second->StartPlain(Mo.Apron.WaitsAtTheSides);                                // he belongs on the apron...
		First->TagPartner = Second;
		Second->TagPartner = First;
		if (First->PadIndex == Second->PadIndex)
		{
			// one pad plays them both: it has the first man, the computer the other, on a pad nobody has
			First->bSharesPad = Second->bSharesPad = true;
			Second->PadIndex = 0;
			while (Second->PadIndex < SD2::NumPads && BySlot.ContainsByPredicate([Second](const FSD2Fighter* F) { return F && F != Second && F->PadIndex == Second->PadIndex; }))
			{
				++Second->PadIndex;
			}
			Second->bHuman = Second->bHumanSlot = false;
		}
		if (!Second->bHumanSlot)
		{
			Second->HandOver = 0;
		}
		Second->TakeStance();                                    // ...but every match begins with everybody in his stance in the ring
	}
}

void USD2HandicapFeature::ApplyRules(FSD2MatchRules& Rules) const
{
	Rules.bHandicap = true;
}

void USD2EliminationFeature::ApplyRules(FSD2MatchRules& Rules) const
{
	Rules.bElimination = true;
}
