// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2RosterData.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "Misc/PackageName.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

int32 USD2RosterData::GetNumNumbers() const
{
	int32 n = 0;
	for (const FSD2NumberRange& R : Numbers)
	{
		n += R.Count;
	}
	return FMath::Min(n, 256);
}

int32 USD2RosterData::GetNumber(int32 n) const
{
	for (const FSD2NumberRange& R : Numbers)
	{
		if (n >= 0 && n < R.Count)
		{
			return R.First + n;
		}
		n -= R.Count;
	}
	return -1;
}

const USD2WrestlerData* USD2RosterData::FindByNumber(int32 Number) const
{
	for (const FSD2RosterEntry& E : Wrestlers)
	{
		if (E.Wrestler && E.Wrestler->Number == Number)
		{
			return E.Wrestler;
		}
	}
	return nullptr;
}

bool USD2RosterData::CanBePicked(const FSD2RosterEntry& Entry) const
{
	return !Entry.bHidden && (Entry.bUnlocked || USD2GameData::IsEverythingUnlocked() || (Entry.Wrestler && USD2GameData::GetUnlocks().Wrestlers.Contains(Entry.Wrestler->Number)));
}

bool USD2RosterData::CanBePicked(const USD2WrestlerData* Wrestler) const
{
	const FSD2RosterEntry* Entry = Wrestlers.FindByPredicate([Wrestler](const FSD2RosterEntry& E) { return E.Wrestler == Wrestler; });
	return Wrestler && Entry && CanBePicked(*Entry);
}

const USD2WrestlerData* USD2RosterData::FindByName(const FString& Word) const
{
	if (Word.IsEmpty())
	{
		return nullptr;
	}
	if (Word.IsNumeric())
	{
		return FindByNumber(FCString::Atoi(*Word));
	}
	const FString Bare = Word.Replace(TEXT(" "), TEXT(""));
	for (const FSD2RosterEntry& E : Wrestlers)
	{
		if (!E.Wrestler)
		{
			continue;
		}
		const FString Name = E.Wrestler->GetName();
		const FString Folder = FPackageName::GetShortName(FPackageName::GetLongPackagePath(E.Wrestler->GetOutermost()->GetName()));
		FString Short = Name;
		Short.RemoveFromStart(TEXT("CH_"));
		if (Bare == Name || Bare == Short || Bare == Folder || Bare == E.Wrestler->DisplayName.Replace(TEXT(" "), TEXT("")))
		{
			return E.Wrestler;
		}
	}
	return nullptr;
}

#if WITH_EDITOR
EDataValidationResult USD2RosterData::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Base = Super::IsDataValid(Context);
	bool bOk = true;
	TMap<int32, FString> Seen;
	for (int32 i = 0; i < Wrestlers.Num(); ++i)
	{
		const USD2WrestlerData* W = Wrestlers[i].Wrestler;
		if (!W)
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("Roster place %d is empty."), i)));
			bOk = false;
			continue;
		}
		if (const FString* Other = Seen.Find(W->Number))
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("%s and %s have the same number (%d)."), **Other, *W->GetName(), W->Number)));
			bOk = false;
		}
		Seen.Add(W->Number, W->GetName());
		if (!Numbers.ContainsByPredicate([W](const FSD2NumberRange& R) { return W->Number >= R.First && W->Number < R.First + R.Count; }))
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("%s has a number (%d) that is not among the roster's numbers."), *W->GetName(), W->Number)));
			bOk = false;
		}
	}
	return CombineDataValidationResults(Base, bOk ? EDataValidationResult::Valid : EDataValidationResult::Invalid);
}
#endif
