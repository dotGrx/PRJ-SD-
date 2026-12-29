// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2PpvScreensData.h"
#include "Engine/Texture2D.h"
#include "SD2/Season/SD2SeasonState.h"
#include "Sound/SoundBase.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult USD2PpvScreensData::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Base = Super::IsDataValid(Context);
	bool bOk = HasAllAssets(Context);
	auto Need = [&](bool bHas, const TCHAR* Text)
	{
		if (!bHas)
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("%s: %s"), *GetName(), Text)));
			bOk = false;
		}
	};
	auto HasRow = [this](ESD2PpvEntry Entry) { return Menu.Rows.ContainsByPredicate([Entry](const FSD2PpvRow& R) { return R.Opens == Entry; }); };
	auto HasWord = [](const TArray<FSD2PpvWord>& Words, ESD2PpvEntry Entry) { return Words.ContainsByPredicate([Entry](const FSD2PpvWord& W) { return W.Opens == Entry; }); };
	Need(HasRow(ESD2PpvEntry::Create) && HasRow(ESD2PpvEntry::MainMenu), TEXT("the first menu needs a way to a new P.P.V. and one to the main menu"));
	Need(HasWord(Card.Making, ESD2PpvEntry::MakeMatches) && HasWord(Card.Making, ESD2PpvEntry::Decision) && HasWord(Card.Making, ESD2PpvEntry::Exit),
		TEXT("a P.P.V. that is made needs a way to its matches, one to begin it and one out"));
	Need(HasWord(Card.Held, ESD2PpvEntry::NextMatch) && HasWord(Card.AtTheMatch, ESD2PpvEntry::Match) && HasWord(Card.AtTheEnd, ESD2PpvEntry::EndOfShow) && HasWord(Card.Rated, ESD2PpvEntry::EndOfShow),
		TEXT("a P.P.V. that is held needs a way to the next match, one into it, and one out after the last"));
	Need(NameEntry.IndexOf(ESD2NameButton::Decision) != INDEX_NONE && NameEntry.IndexOf(ESD2NameButton::Exit) != INDEX_NONE, TEXT("ENTER A NAME needs DECISION and EXIT"));
	Need(NameEntry.FirstLetters.Len() == NameEntry.SecondLetters.Len() && NameEntry.FirstLetters.Len() > 0 && NameEntry.FirstLetters.Len() % NameEntry.Columns == 0,
		TEXT("the letters of ENTER A NAME need full rows, and as many second ones as first ones"));
	Need(HasWord(Ranking.Words, ESD2PpvEntry::BestShows) && HasWord(Ranking.Words, ESD2PpvEntry::BestMatches) && HasWord(Ranking.Words, ESD2PpvEntry::Exit),
		TEXT("AUDIENCE RANKING needs a way to both of its lists and one out"));
	Need(Ranking.MatchRows.Numbers.Num() == FSD2SeasonCard::NumMatches, TEXT("every match of a card needs its number in AUDIENCE RANKING"));
	for (const FSD2MenuMessage* Question : { &Card.AskToClear, &Card.AskToLose, &Card.AskToCancel, &Card.AskToSkip })
	{
		Need(Question->Answers.Num() == 2, TEXT("a question on the card needs two answers"));
	}
	return bOk ? CombineDataValidationResults(Base, EDataValidationResult::Valid) : EDataValidationResult::Invalid;
}
#endif
