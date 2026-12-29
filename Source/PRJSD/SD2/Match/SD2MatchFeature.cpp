// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Match/SD2MatchFeature.h"
#include "SD2/Arena/SD2Prop.h"
#include "SD2/Core/SD2Math.h"
#include "SD2/Core/SD2Rng.h"
#include "SD2/Data/SD2ItemData.h"
#include "SD2/Match/SD2MatchGameMode.h"
#include "SD2/Match/SD2MatchRules.h"

FIntPoint USD2ItemsFeature::RandomSpot(FSD2Rng& Rng)
{
	// the {sin, cos} table at 0x800810EC, indexed by RAND() << 5 shorts
	const int32 A = Rng.Next();
	const int32 B = Rng.Next();
	int32 SinA, CosA, SinB, CosB;
	SD2::SinCos((A & 0xFF) << 4, SinA, CosA);
	SD2::SinCos((B & 0xFF) << 4, SinB, CosB);
	return FIntPoint(SinA, CosB);
}

void USD2ItemsFeature::PlaceItems(ASD2MatchGameMode& Match, ESD2ItemPlacement Which)
{
	if (bOnlyWithRing && !Match.HasRing())
	{
		return;
	}
	FSD2Rng& Rng = Match.GetRng();
	for (const FSD2MatchItem& I : Items)
	{
		if (I.Placement != Which)
		{
			continue;
		}
		FIntPoint Spot;
		if (I.Placement == ESD2ItemPlacement::BesideTheRing)
		{
			Spot.X = Rng.Coin() ? I.Distance.X : -I.Distance.X;
			Spot.Y = Rng.Coin() ? I.Distance.Y : -I.Distance.Y;
		}
		else
		{
			Spot = RandomSpot(Rng);
		}
		ASD2PropActor* Actor = Match.SpawnItem(I.Item, Spot);
		FSD2Prop* L = Actor ? Actor->GetLogic() : nullptr;
		if (L && I.Placement == ESD2ItemPlacement::BesideTheRing)
		{
			L->Make(L->Type, FVector(Spot.X, 0.0, Spot.Y), 0);   // it falls in from the height of the floor: down at once
			L->Location = SD2Location::Ringside;
		}
	}
}

void USD2CasketFeature::ApplyRules(FSD2MatchRules& Rules) const
{
	Rules.bCasket = true;
}

void USD2IQuitFeature::ApplyRules(FSD2MatchRules& Rules) const
{
	Rules.bIQuit = true;
}

void USD2TablesFeature::ApplyRules(FSD2MatchRules& Rules) const
{
	Rules.bTables = true;
}

void USD2TlcFeature::ApplyRules(FSD2MatchRules& Rules) const
{
	Rules.bTlc = true;
}

void USD2BackstageFeature::ApplyRules(FSD2MatchRules& Rules) const
{
	Rules.bExits = true;
}
