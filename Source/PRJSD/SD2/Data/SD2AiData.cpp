// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2AiData.h"
#include "SD2/Data/SD2GameData.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardData.h"
#include "Engine/DataTable.h"
#include "Misc/DataValidation.h"
#include "SD2/AI/SD2CpuViewKeys.h"

const USD2AiData& USD2AiData::Get()
{
	const USD2GameData* D = USD2GameData::Get();
	return D && D->Ai ? *D->Ai : *GetDefault<USD2AiData>();
}

int32 USD2AiData::GetOdds(int32 Difficulty, int32 Chance) const
{
	return Odds.IsValidIndex(Difficulty) && Odds[Difficulty].OutOf256.IsValidIndex(Chance) ? Odds[Difficulty].OutOf256[Chance] : 0;
}

TArray<FName> USD2AiData::GetChanceNames()
{
	const UDataTable* Table = Get().DefaultProfile;
	return Table ? Table->GetRowNames() : TArray<FName>();
}

#if WITH_EDITOR
EDataValidationResult USD2AiData::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Base = Super::IsDataValid(Context);
	bool bOk = true;
	auto Need = [&](bool bHas, const TCHAR* Text)
	{
		if (!bHas)
		{
			Context.AddError(FText::FromString(Text));
			bOk = false;
		}
	};
	Need(TeamPlaces.Num() == 2, TEXT("Both teams need their place beside the ring (TeamPlaces)."));
	Need(BattleRoyalPlaces.Num() == 4, TEXT("The four men of a battle royal need their ways round the ring (BattleRoyalPlaces)."));
	Need(RefereeCorners.Num() == 4, TEXT("A computer referee needs to know where to stand for each corner of the ring (RefereeCorners)."));
	Need(DefaultProfile && DefaultProfile->GetRowStruct() == FSD2AiChance::StaticStruct() && OutsiderProfile && OutsiderProfile->GetRowStruct() == FSD2AiChance::StaticStruct(),
		TEXT("DefaultProfile and OutsiderProfile must be tables of chances (SD2AiChance)."));
	Need(Odds.Num() == 3 && !Odds.ContainsByPredicate([](const FSD2CpuOdds& O) { return O.OutOf256.Num() != 8; }), TEXT("The odds need three rows (easy, normal, hard) of eight numbers."));
	Need(!Outsider.DoesNoHarm.IsEmpty(), TEXT("A manager needs something he may do in a match with disqualifications (Outsider, DoesNoHarm)."));
	Need(Tree && Tree->RootNode, TEXT("There is no behaviour tree."));
	for (const TPair<ESD2CpuAction, FSD2CpuActionLimit>& L : Limits)
	{
		const bool bTimed = L.Value.Ends.ContainsByPredicate([](const FSD2CpuEnds& E) { return E.When.Contains(ESD2CpuEnd::TimeIsUp); });
		Need(!bTimed || L.Value.Frames + L.Value.FramesMore > 0, *FString::Printf(TEXT("The action %s can run out of time but has none (Frames)."), *StaticEnum<ESD2CpuAction>()->GetNameStringByValue((int64)L.Key)));
	}
	FSD2CpuViewKeys Keys;
	const TArray<FString> Missing = Keys.Bind(Tree ? Tree->BlackboardAsset.Get() : nullptr);
	Need(Missing.IsEmpty(), *(TEXT("The tree's blackboard has no key ") + FString::Join(Missing, TEXT(", "))));
	return CombineDataValidationResults(Base, bOk ? EDataValidationResult::Valid : EDataValidationResult::Invalid);
}
#endif
