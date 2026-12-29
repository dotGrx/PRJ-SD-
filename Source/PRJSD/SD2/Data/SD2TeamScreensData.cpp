// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2TeamScreensData.h"
#include "Engine/Texture2D.h"
#include "SD2/Data/SD2FontData.h"
#include "SD2/Data/SD2TeamData.h"
#include "Sound/SoundBase.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult USD2TeamScreensData::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Base = Super::IsDataValid(Context);
	bool bOk = HasAllAssets(Context);
	auto Need = [&](bool bHas, const FString& Text)
	{
		if (!bHas)
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("%s: %s"), *GetName(), *Text)));
			bOk = false;
		}
	};
	auto NeedWords = [&Need](const TCHAR* Page, const TArray<FSD2TeamWord>& Words, std::initializer_list<ESD2TeamEntry> Entries)
	{
		for (const ESD2TeamEntry Entry : Entries)
		{
			Need(Words.ContainsByPredicate([Entry](const FSD2TeamWord& W) { return W.Opens == Entry; }),
				FString::Printf(TEXT("%s has no word for %s"), Page, *StaticEnum<ESD2TeamEntry>()->GetNameStringByValue(int64(Entry))));
		}
	};
	using E = ESD2TeamEntry;
	NeedWords(TEXT("STABLES"), Menus.Stables, { E::List, E::New, E::Edit, E::SaveAndExit });
	NeedWords(TEXT("a new stable"), Menus.NewStable, { E::Name, E::Members, E::Decision });
	NeedWords(TEXT("a stable that is changed"), Menus.OldStable, { E::Name, E::Members, E::BreakUp, E::Decision });
	NeedWords(TEXT("the entrance"), Menus.Entrance, { E::Movies, E::Moves, E::Decision });
	NeedWords(TEXT("SELECT MEMBERS"), Menus.Members, { E::Place, E::Decision, E::Exit });
	NeedWords(TEXT("BREAK UP"), Menus.BreakUp, { E::One, E::Everybody, E::Exit });
	NeedWords(TEXT("MANAGERS"), Menus.Managers, { E::List, E::New, E::Edit, E::SaveAndExit });
	NeedWords(TEXT("a new pair"), Menus.NewPair, { E::Wrestler, E::Manager, E::Decision });
	NeedWords(TEXT("a pair that is changed"), Menus.OldPair, { E::Wrestler, E::Manager, E::BreakUp, E::Decision });
	NeedWords(TEXT("a choice"), Menus.Taken, { E::Decision });
	Need(Menus.Members.FilterByPredicate([](const FSD2TeamWord& W) { return W.Opens == E::Place; }).Num() == FSD2Stable::MostMembers, TEXT("SELECT MEMBERS needs a word for every member"));
	Need(NameEntry.IndexOf(ESD2NameButton::Decision) != INDEX_NONE && NameEntry.IndexOf(ESD2NameButton::Exit) != INDEX_NONE, TEXT("ENTER A NAME needs DECISION and EXIT"));
	Need(NameEntry.FirstLetters.Len() == NameEntry.SecondLetters.Len() && NameEntry.FirstLetters.Len() > 0 && NameEntry.FirstLetters.Len() % NameEntry.Columns == 0,
		TEXT("the letters of ENTER A NAME need full rows, and as many second ones as first ones"));
	Need(NameEntry.LettersInLine == FSD2Stable::LettersInLine, TEXT("a line of ENTER A NAME has to be as long as one of a name plate"));
	for (const FSD2MenuMessage* Question : { &Messages.AskToDelete, &Messages.AskToBreakUp })
	{
		Need(Question->Answers.Num() == 2, TEXT("a question needs two answers"));
	}
	return bOk ? CombineDataValidationResults(Base, EDataValidationResult::Valid) : EDataValidationResult::Invalid;
}
#endif
