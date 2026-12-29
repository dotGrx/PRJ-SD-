// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Match/Types/HellInACell/SD2CageFeature.h"
#include "SD2/Match/SD2MatchGameMode.h"
#include "SD2/Match/Types/HellInACell/SD2Cell.h"
#include "SD2/Wrestler/SD2Wrestler.h"

void USD2CageFeature::ApplyRules(FSD2MatchRules& Rules) const
{
	Rules.bCage = true;
}

void USD2CageFeature::BuildStage(ASD2MatchGameMode& Match)
{
	// BB without C9: the stage loads STG2/CAG2 (three bar sets per side), no items (RE/cage_findings.md 2)
	Cage = ASD2CellActor::SpawnForMatch(Match.GetWorld(), *this);
}

void USD2CageFeature::SwapMoves(FSD2Fighter& Fighter) const
{
	for (const FSD2MoveSwap& S : MoveSwaps)
	{
		if (S.Move && Fighter.Moveset.IsValidIndex(int32(S.Slot)))
		{
			Fighter.Moveset[int32(S.Slot)] = S.Move->Motion;
		}
	}
}

void USD2CageFeature::WrestlerReady(ASD2MatchGameMode& Match, ASD2Wrestler& Wrestler)
{
	SwapMoves(Wrestler.Fighter);
	Wrestler.Fighter.CageWalls = Cage ? &Cage->Cell : nullptr;       // BB: the walls' shake
}

void USD2CageFeature::StageFrame(ASD2MatchGameMode& Match, const TArray<FSD2Fighter*>& Fighters)
{
	if (IsValid(Cage))
	{
		Cage->Cell.Tick(Fighters, Match.GetThings());                // FUN_80033DBC: the walls and the roof shake
	}
}

void USD2CageFeature::Present(ASD2MatchGameMode& Match, float Alpha)
{
	if (IsValid(Cage))
	{
		Cage->Present(Alpha);
	}
}

void USD2CellFeature::ApplyRules(FSD2MatchRules& Rules) const
{
	Super::ApplyRules(Rules);
	Rules.bCell = true;
}

void USD2CellFeature::BuildStage(ASD2MatchGameMode& Match)
{
	// C9: FUN_80017278(0, 0) makes the cell's items first (the doors in slots 0..3, the hatch in 4) and the stage loads
	// STG2/CAGE (the frame); RE/hell_in_a_cell_findings.md
	Cage = ASD2CellActor::SpawnForMatch(Match.GetWorld(), *this);
	if (Cage)
	{
		for (ASD2CellPanelActor* P : Cage->PanelActors)
		{
			USD2ItemsFeature::RandomSpot(Match.GetRng());                              // (every item gets a place first; they have theirs)
			Match.AddItem(P, P->PanelSlot);
		}
	}
}

void USD2CellFeature::WrestlerReady(ASD2MatchGameMode& Match, ASD2Wrestler& Wrestler)
{
	Super::WrestlerReady(Match, Wrestler);
	Wrestler.Fighter.Cell = Cage ? &Cage->Cell : nullptr;
}
