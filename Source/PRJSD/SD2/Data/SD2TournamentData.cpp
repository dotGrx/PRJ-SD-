// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2TournamentData.h"
#include "SD2/Data/SD2TitleData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "Engine/Texture2D.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

const FSD2BracketNode* USD2TournamentData::FindNode(int32 Man, int32 Wins) const
{
	const int32 Node = Paths.IsValidIndex(Man) && Paths[Man].Nodes.IsValidIndex(Wins) ? Paths[Man].Nodes[Wins] : INDEX_NONE;
	return Nodes.IsValidIndex(Node) ? &Nodes[Node] : nullptr;
}

#if WITH_EDITOR
EDataValidationResult USD2TournamentData::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	auto Fail = [&](const FString& Why)
	{
		Context.AddError(FText::FromString(FString::Printf(TEXT("%s: %s"), *GetName(), *Why)));
		Result = EDataValidationResult::Invalid;
	};
	if (Paths.Num() < 2 || !FMath::IsPowerOfTwo(Paths.Num()))
	{
		Fail(FString::Printf(TEXT("%d men can't be paired off until one is left"), Paths.Num()));
		return Result;
	}
	const int32 Steps = FMath::FloorLog2(Paths.Num()) + 1;
	for (int32 i = 0; i < Paths.Num(); ++i)
	{
		if (Paths[i].Nodes.Num() != Steps || Paths[i].Nodes.ContainsByPredicate([this](int32 Node) { return !Nodes.IsValidIndex(Node); }))
		{
			Fail(FString::Printf(TEXT("path %d has to lead over %d of its nodes"), i, Steps));
		}
	}
	return Result;
}
#endif
