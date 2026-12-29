// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Match/Types/Ladder/SD2PrizeFeature.h"
#include "SD2/Match/SD2MatchGameMode.h"
#include "SD2/Match/Types/Ladder/SD2Ladder.h"
#include "SD2/Wrestler/SD2Wrestler.h"

void USD2PrizeFeature::ApplyRules(FSD2MatchRules& Rules) const
{
	Rules.bLadder = true;
}

void USD2PrizeFeature::PlaceItems(ASD2MatchGameMode& Match, ESD2ItemPlacement Which)
{
	// FUN_80034454 hangs the title up before anything lies on the floor
	if (Which == ESD2ItemPlacement::Random)
	{
		HangPrize(Match);
	}
	Super::PlaceItems(Match, Which);
}

void USD2PrizeFeature::HangPrize(ASD2MatchGameMode& Match)
{
	PrizeActor = Match.HasRing() ? ASD2PrizeActor::SpawnForMatch(Match.GetWorld(), Prize, Match.GetRng()) : nullptr;
	if (FSD2Prize* P = PrizeActor ? static_cast<FSD2Prize*>(PrizeActor->GetLogic()) : nullptr)
	{
		// DAT_8008BDCC: anybody's hit in this frame (FUN_80049878)
		P->HitThisFrame = [&Match]()
		{
			return Match.GetWrestlers().ContainsByPredicate([](const TObjectPtr<ASD2Wrestler>& W) { return IsValid(W) && W->Fighter.bPadShakes; });
		};
	}
}

void USD2PrizeFeature::StageFrame(ASD2MatchGameMode& Match, const TArray<FSD2Fighter*>& Fighters)
{
	if (IsValid(PrizeActor))
	{
		PrizeActor->GameFrame(Fighters);                         // FUN_80030EC4: the pendulum, the grab
		PrizeActor->EndGameFrame();
	}
}

void USD2PrizeFeature::Present(ASD2MatchGameMode& Match, float Alpha)
{
	if (IsValid(PrizeActor))
	{
		PrizeActor->Present(Alpha);
	}
}

void USD2PrizeFeature::WinnerScreen(ASD2MatchGameMode& Match)
{
	// DAT_8008BD0C: FUN_80030EC4 does nothing any more, the title is not drawn
	if (FSD2Prize* P = IsValid(PrizeActor) ? static_cast<FSD2Prize*>(PrizeActor->GetLogic()) : nullptr)
	{
		P->bMatchOver = true;
		P->Flags &= ~SD2Flags::Solid;
		PrizeActor->SyncDrawn();
	}
}
