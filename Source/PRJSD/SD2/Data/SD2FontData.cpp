// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2FontData.h"
#include "Engine/Texture2D.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

const FSD2FontLetter* USD2FontData::Longest(const TCHAR* Text) const
{
	if (ByFirst.IsEmpty() || ByFirstRevision != GetRevision())
	{
		ByFirstRevision = GetRevision();
		ByFirst.Reset();
		for (int32 i = 0; i < Letters.Num(); ++i)
		{
			if (!Letters[i].Letter.IsEmpty())
			{
				ByFirst.FindOrAdd(Letters[i].Letter[0]).Add(i);
			}
		}
		for (TPair<TCHAR, TArray<int32>>& Each : ByFirst)
		{
			Each.Value.StableSort([this](int32 A, int32 B) { return Letters[A].Letter.Len() > Letters[B].Letter.Len(); });
		}
	}
	if (const TArray<int32>* Found = ByFirst.Find(*Text))
	{
		for (const int32 i : *Found)
		{
			if (FCString::Strncmp(Text, *Letters[i].Letter, Letters[i].Letter.Len()) == 0)
			{
				return &Letters[i];
			}
		}
	}
	return nullptr;
}

const FSD2FontLetter* USD2FontData::Next(const FString& Text, int32& At) const
{
	if (!Text.IsValidIndex(At))
	{
		return nullptr;
	}
	if (const FSD2FontLetter* Found = Longest(*Text + At))
	{
		At += Found->Letter.Len();
		return Found;
	}
	++At;
	return Unknown.IsEmpty() ? nullptr : Longest(*Unknown);
}

int32 USD2FontData::WidthOf(const FString& Text) const
{
	int32 Width = 0;
	for (int32 At = 0; At < Text.Len();)
	{
		const FSD2FontLetter* L = Next(Text, At);
		Width += L ? StepOf(*L) : 0;
	}
	return Width;
}

#if WITH_EDITOR
EDataValidationResult USD2FontData::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	for (int32 i = 0; i < Letters.Num(); ++i)
	{
		const FString& L = Letters[i].Letter;
		const bool bTwice = Letters.IndexOfByPredicate([&L](const FSD2FontLetter& Other) { return Other.Letter.Equals(L, ESearchCase::CaseSensitive); }) != i;
		if (L.IsEmpty() || bTwice)
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("%s: letter %d (\"%s\") %s"), *GetName(), i, *L, bTwice ? TEXT("is there twice") : TEXT("is nothing"))));
			Result = EDataValidationResult::Invalid;
		}
	}
	if (Letters.IsEmpty() || !Picture)
	{
		Context.AddError(FText::FromString(FString::Printf(TEXT("%s: it needs a picture and letters"), *GetName())));
		Result = EDataValidationResult::Invalid;
	}
	return Result;
}
#endif
