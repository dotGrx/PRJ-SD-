// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Match/SD2CrowdSigns.h"
#include "SD2/Arena/SD2ArenaData.h"
#include "SD2/Arena/SD2Venue.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Match/SD2MatchSetup.h"
#include "Engine/Texture2D.h"

void FSD2CrowdSigns::ArenaIsBuilt(const USD2ArenaData* Arena, const TArray<FSD2MatchEntrant>& Entrants)
{
	Pictures.SetNum(Places);
	if (Arena && !Arena->CrowdSigns.IsNull())
	{
		Pictures[0] = Arena->CrowdSigns.LoadSynchronous();
	}
	for (int32 i = 0; i < Places; ++i)
	{
		const bool bThere = Entrants.IsValidIndex(i) && Entrants[i].IsFilled() && Entrants[i].Role != ESD2MatchRole::ComesLater;
		Whose[i] = bThere ? i : 0;
	}
}

void FSD2CrowdSigns::ManIsHere(int32 Place, const USD2WrestlerData* Who)
{
	Pictures.SetNum(Places);
	if (Pictures.IsValidIndex(Place) && Who && !Who->CrowdSigns.IsNull())
	{
		Pictures[Place] = Who->CrowdSigns.LoadSynchronous();
	}
}

void FSD2CrowdSigns::Show(ASD2Venue& Venue) const
{
	for (int32 i = 0; i < Places; ++i)
	{
		Venue.SetSigns(i, For(i));
	}
}

UTexture2D* FSD2CrowdSigns::For(int32 Place) const
{
	const int32 Man = Place >= 0 && Place < Places ? Whose[Place] : 0;
	return Pictures.IsValidIndex(Man) ? Pictures[Man].Get() : nullptr;
}
