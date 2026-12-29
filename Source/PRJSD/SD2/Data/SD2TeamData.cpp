// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2TeamData.h"
#include "SD2/Data/SD2EntranceData.h"
#include "SD2/Data/SD2FontData.h"
#include "SD2/Data/SD2WrestlerData.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

bool FSD2Stable::Has(const USD2WrestlerData* Man) const
{
	return Man && Members.Contains(TSoftObjectPtr<USD2WrestlerData>(const_cast<USD2WrestlerData*>(Man)));
}

bool FSD2Stable::Has(int32 Man) const
{
	return Members.ContainsByPredicate([Man](const TSoftObjectPtr<USD2WrestlerData>& M) { const USD2WrestlerData* W = M.LoadSynchronous(); return W && W->Number == Man; });
}

bool FSD2Stable::HasAllOf(const FSD2Stable& Other) const
{
	return !Other.Members.ContainsByPredicate([this](const TSoftObjectPtr<USD2WrestlerData>& M) { return !Members.Contains(M); });
}

FString FSD2Stable::GetName() const
{
	return (FirstLine.RightPad(LettersInLine) + SecondLine).TrimEnd();
}

void FSD2Stable::SetName(const FString& Name)
{
	const FString Letters = Name.TrimEnd();
	FirstLine = Letters.Left(LettersInLine);
	SecondLine = Letters.Mid(LettersInLine);
}

FString FSD2Stable::Describe() const
{
	return FString::Printf(TEXT("%s: %s"), *(FirstLine.TrimStartAndEnd() + TEXT(" ") + SecondLine.TrimStartAndEnd()).TrimEnd(),
		*FString::JoinBy(Members, TEXT(", "), [](const TSoftObjectPtr<USD2WrestlerData>& M) { return M.GetAssetName(); }));
}

FIntPoint FSD2Stable::GetPlateOffset(const USD2FontData* Font) const
{
	if (!Font)
	{
		return FIntPoint::ZeroValue;
	}
	// a line is as wide as all its letters, those that are blank as well; the wider one stands in the middle
	const int32 Start = FMath::Max(Font->WidthOf(FirstLine), Font->WidthOf(SecondLine)) / 2;
	auto MiddleOf = [Font, Start](const FString& Line)
	{
		const FString Word = Line.TrimStartAndEnd();
		return Word.IsEmpty() ? 0 : Font->WidthOf(FString::ChrN(Line.Len() - Line.TrimStart().Len(), TEXT(' '))) - Start + Font->WidthOf(Word) / 2;
	};
	return FIntPoint(MiddleOf(FirstLine), MiddleOf(SecondLine));
}

#if WITH_EDITOR
FString FSD2Stable::WhatIsWrong() const
{
	if (GetName().IsEmpty() || FirstLine.Len() > LettersInLine || SecondLine.Len() > LettersInLine)
	{
		return FString::Printf(TEXT("the plate has room for %d characters in a line, and there has to be a name"), LettersInLine);
	}
	if (Members.Num() < FewestMembers || Members.Num() > MostMembers || Members.Contains(TSoftObjectPtr<USD2WrestlerData>()))
	{
		return FString::Printf(TEXT("a stable has %d to %d members, and no empty entries"), FewestMembers, MostMembers);
	}
	return FString();
}

EDataValidationResult USD2TeamData::IsDataValid(FDataValidationContext& Context) const
{
	const FString Wrong = Stable.WhatIsWrong();
	if (!Wrong.IsEmpty())
	{
		Context.AddError(FText::FromString(GetName() + TEXT(": ") + Wrong));
	}
	return CombineDataValidationResults(Super::IsDataValid(Context), Wrong.IsEmpty() ? EDataValidationResult::Valid : EDataValidationResult::Invalid);
}

EDataValidationResult USD2TeamLibrary::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	auto Fail = [&](const FString& Why)
	{
		Context.AddError(FText::FromString(GetName() + TEXT(": ") + Why));
		Result = EDataValidationResult::Invalid;
	};
	if (Teams.Contains(nullptr) || Teams.Num() > NumStables)
	{
		Fail(TEXT("an empty entry in the list of teams, or there is no room for all of them"));
	}
	if (Pairs.Num() > NumPairs || Pairs.ContainsByPredicate([](const FSD2ManagerPair& P) { return P.Wrestler.IsNull() || P.Manager.IsNull(); }))
	{
		Fail(TEXT("a pair is a wrestler and a manager, and there has to be room for all of them"));
	}
	if (Movies.ContainsByPredicate([](const FSD2StableMovie& M) { return M.Name.IsEmpty() || M.Movie.IsNull(); })
		|| Moves.ContainsByPredicate([](const FSD2StableMoves& M) { return M.Name.IsEmpty() || M.Entrance.IsNull(); }))
	{
		Fail(TEXT("every movie and every entrance to choose has a name"));
	}
	for (const USD2TeamData* T : Teams)
	{
		if (T && (!FindMovie(T->Stable.Movie) || !FindMoves(T->Stable.Entrance)))
		{
			Fail(T->GetName() + TEXT(" has a movie or an entrance that nobody can choose"));
		}
	}
	return Result;
}
#endif
