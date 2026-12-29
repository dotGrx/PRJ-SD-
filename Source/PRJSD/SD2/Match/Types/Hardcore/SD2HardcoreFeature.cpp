// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Match/Types/Hardcore/SD2HardcoreFeature.h"
#include "SD2/Arena/SD2Prop.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2ItemData.h"
#include "SD2/Data/SD2StateMotions.h"
#include "SD2/Match/SD2MatchGameMode.h"
#include "SD2/Wrestler/SD2Wrestler.h"

void USD2HardcoreFeature::ApplyRules(FSD2MatchRules& Rules) const
{
	Rules.bHardcore = true;
}

void USD2HardcoreFeature::BeforeTheBell(ASD2MatchGameMode& Match)
{
	// the match load (match_all.c 2117): for each wrestler slot i (0..3),
	//   if (C5) FUN_800172A4(i, W, 0, 0, 0, W+0x56E);   -> item slot i, his own weapon (0 = random), at his collision position
	//   if (!C5 || control type 3 || control type 1) FUN_8003FE6C(W);   (normal start: a referee's / entrant's item just lies there)
	//   else { W+0x33E = i; FUN_8003FD78(W, 0x5FD); }   (holding it: 0x5FD var = class, two frames, then the carry idle)
	const USD2StateMotions& Mo = SD2::Motions();
	const USD2ItemLibrary* Items = USD2GameData::GetItems();
	for (ASD2Wrestler* W : Match.GetWrestlers())
	{
		if (!IsValid(W) || !Items || W->Fighter.ControlType == ESD2MatchRole::ComesLater)
		{
			continue;                                                // (who runs in later brings nothing: it would lie about before he is there)
		}
		FSD2Fighter& F = W->Fighter;
		const FSD2Prop* There = Match.ThingInSlot(F.Index);          // something of the arena's: it goes, and he does not get the same
		const USD2ItemData* Item = F.HardcoreWeapon != 0 ? Items->Find(F.HardcoreWeapon)
			: Items->PickRandom(Match.GetRng(), Match.CurrentStage, There ? Items->Find(There->Type) : nullptr);
		ASD2PropActor* Actor = Match.SpawnItem(Item, FIntPoint(F.Loco.X, F.Loco.Z), F.Index);
		FSD2Prop* L = Actor ? Actor->GetLogic() : nullptr;
		if (!L)
		{
			UE_LOG(LogTemp, Warning, TEXT("SD2: hardcore: no weapon 0x%02X for %s"), F.HardcoreWeapon, *W->DisplayName);
			continue;
		}
		L->Retype(L->Type, F);
		const bool bHolds = F.ControlType != ESD2MatchRole::Referee && F.ControlType != ESD2MatchRole::ComesLater;
		if (bHolds)
		{
			F.SlotProp = L;                                          // W+0x33E = i
			F.StartPlain(Mo.Carry.AtTheBell);
		}
		UE_LOG(LogTemp, Display, TEXT("SD2: hardcore: %s starts with item type 0x%02X (class %d)%s"), *W->DisplayName, L->Type, L->Class,
			bHolds ? TEXT(" in his hands") : TEXT(" at his feet"));
	}
}
