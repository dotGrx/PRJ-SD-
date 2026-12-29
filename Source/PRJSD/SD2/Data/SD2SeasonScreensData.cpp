// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2SeasonScreensData.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/Season/SD2SeasonState.h"
#include "Engine/Texture2D.h"
#include "Sound/SoundBase.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

FString FSD2SeasonDateWords::Write(int32 Year, int32 Month, int32 Week) const
{
	return FString::Format(*(Year > 1 ? LaterYears : FirstYear), FStringFormatNamedArguments({ { TEXT("Year"), Year },
		{ TEXT("Month"), Months.IsValidIndex(Month - 1) ? Months[Month - 1] : FString() }, { TEXT("Week"), Week } }));
}

#if WITH_EDITOR
EDataValidationResult USD2SeasonScreensData::IsDataValid(FDataValidationContext& Context) const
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
	Need(Date.Months.Num() == 12, TEXT("a year has twelve months"));
	Need(FirstMenu.Rows.ContainsByPredicate([](const FSD2SeasonRow& R) { return R.Opens == ESD2SeasonEntry::NewGame; })
		&& FirstMenu.Rows.ContainsByPredicate([](const FSD2SeasonRow& R) { return R.Opens == ESD2SeasonEntry::MainMenu; }),
		TEXT("the first menu needs a way to a new season and one to the main menu"));
	Need(FirstMenu.AskToStartAnew.Answers.Num() == 2, TEXT("the question about a new season needs two answers"));
	Need(!EnterPlayers.Rows.IsEmpty(), TEXT("ENTER PLAYERS has no rows"));
	Need(!EnterPlayers.Rows.ContainsByPredicate([this](const FSD2SeasonPlayersRow& R) { return R.Players > Select.FirstMen.Num(); }),
		TEXT("every player needs somebody to start on when the men are chosen"));
	Need(Menu.Words.ContainsByPredicate([](const FSD2SeasonWord& W) { return W.Opens == ESD2SeasonEntry::Show; })
		&& Menu.Words.ContainsByPredicate([](const FSD2SeasonWord& W) { return W.Opens == ESD2SeasonEntry::FirstMenu; }),
		TEXT("the season's menu needs a way to the show and one back"));
	Need(Status.List.Step % Status.List.ScrollFrames == 0 && Status.Man.Step % Status.Man.ScrollFrames == 0, TEXT("STATUS: a step has to be so many whole pixels a frame"));
	Need(BeltRecords.Words.ContainsByPredicate([](const FSD2BeltRecordsWord& W) { return W.Opens == ESD2BeltRecordsEntry::Exit; }), TEXT("BELT RECORDS needs a way out"));
	Need(BeltRecords.List.NumberEnds.Num() == 4, TEXT("BELT RECORDS: a champion's number ends like 1ST, 2ND, 3RD or 4TH"));
	Need(Rankings.Words.ContainsByPredicate([](const FSD2RankingsWord& W) { return W.Opens == ESD2RankingsEntry::SaveAndExit; }), TEXT("RANKINGS needs a way out"));
	Need(Rankings.NumberEnds.Num() == 4, TEXT("RANKINGS: a place ends like 1ST, 2ND, 3RD or 4TH"));
	Need(Rankings.Step % Rankings.ScrollFrames == 0, TEXT("RANKINGS: a step has to be so many whole pixels a frame"));
	Need(Rankings.AskToLose.Answers.Num() == 2, TEXT("RANKINGS: the question about the changes needs two answers"));
	auto Has = [](const TArray<FSD2SeasonWord>& Words, ESD2SeasonEntry Entry) { return Words.ContainsByPredicate([Entry](const FSD2SeasonWord& W) { return W.Opens == Entry; }); };
	Need(Has(Card.Words, ESD2SeasonEntry::NextMatch) && Has(Card.MatchWords, ESD2SeasonEntry::Match) && Has(Card.LastWords, ESD2SeasonEntry::EndOfShow),
		TEXT("the card's menus need a way to the next match, into it, and out of the show"));
	Need(Card.AskToSkip.Answers.Num() == 2, TEXT("the question about a skipped match needs two answers"));
	Need(Card.Side.Months.Num() == 12, TEXT("the card needs a picture for every month"));
	Need(Card.Rows.Numbers.Num() == FSD2SeasonCard::NumMatches && Card.Strip.Texts.Num() == FSD2SeasonCard::NumMatches, TEXT("every match of a card needs its number and its text on the strip"));
	Need(Card.Rows.Marks.Num() == FSD2SeasonState::MaxPlayers && Bracket.PlayerTags.Num() == FSD2SeasonState::MaxPlayers, TEXT("every player needs a mark on the card and one in the tournament"));
	const UEnum* Kinds = StaticEnum<ESD2CardLayout>();
	for (int32 k = 0; k < Kinds->NumEnums() - 1; ++k)
	{
		const ESD2CardLayout Kind = ESD2CardLayout(Kinds->GetValueByIndex(k));
		const FSD2CardRowLayout* Row = Card.Rows.Layouts.Find(Kind);
		Need(Kind == ESD2CardLayout::None || (Row && !Row->Places.Names.IsEmpty()), *FString::Printf(TEXT("the card has no row for %s"), *Kinds->GetNameStringByIndex(k)));
	}
	return CombineDataValidationResults(Base, bOk ? EDataValidationResult::Valid : EDataValidationResult::Invalid);
}
#endif
