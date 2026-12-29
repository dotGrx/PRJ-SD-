// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2FrontEndData.h"
#include "SD2/Core/SD2VideoSettings.h"
#include "SD2/Data/SD2GameData.h"
#include "Engine/Texture2D.h"
#include "Sound/SoundBase.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

TArray<const FSD2OptionsEntry*> FSD2OptionsLook::GetEntries() const
{
	TArray<const FSD2OptionsEntry*> There;
	for (const FSD2OptionsEntry& E : Entries)
	{
		if (USD2GameData::IsUnlocked(E.UnlockedBy))
		{
			There.Add(&E);
		}
	}
	return There;
}

TArray<FName> USD2FrontEndData::GetOptionNames()
{
	TArray<FName> Names = FSD2GameOptions::GetNames();
	Names.Append(FSD2VideoOptions::GetNames());
	return Names;
}

#if WITH_EDITOR
EDataValidationResult USD2FrontEndData::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	auto Fail = [&](const FString& Why)
	{
		Context.AddError(FText::FromString(FString::Printf(TEXT("%s: %s"), *GetName(), *Why)));
		Result = EDataValidationResult::Invalid;
	};

	if (!HasAllAssets(Context))
	{
		Result = EDataValidationResult::Invalid;
	}
	const UEnum* SoundNames = StaticEnum<ESD2MenuSound>();
	for (int32 i = 0; i < SoundNames->NumEnums() - 1; ++i)
	{
		if (!Sounds.Contains(ESD2MenuSound(SoundNames->GetValueByIndex(i))))
		{
			Fail(FString::Printf(TEXT("there is no sound for %s"), *SoundNames->GetNameStringByIndex(i)));
		}
	}

	// every player has his colours, his tag, his cursor
	const int32 NumPlayers = Select.Players.Num();
	for (const FSD2SelectPanel* Panel : { &Select.Panel, &Select.SmallPanel })
	{
		if (Panel->PlayerTags.Num() < NumPlayers || Panel->ListRows < 1 || Panel->ListBefore >= Panel->ListRows)
		{
			Fail(TEXT("a panel of the character select has too few tags or rows"));
		}
	}
	if (NumPlayers == 0 || TitleSelect.Balls.Num() < NumPlayers || TitleSelect.Cursors.Num() < NumPlayers)
	{
		Fail(FString::Printf(TEXT("%d players, but %d balls and %d cursors for TITLE SELECT"), NumPlayers, TitleSelect.Balls.Num(), TitleSelect.Cursors.Num()));
	}

	// the title's planes have a shape, a shape has four corners
	if (Title.Shapes.ContainsByPredicate([](const FSD2TitlePlaneShape& S) { return S.Corners.Num() != 4; })
		|| Title.Planes.ContainsByPredicate([this](const FSD2TitlePlane& P) { return !Title.Shapes.IsValidIndex(P.Shape); }))
	{
		Fail(TEXT("a plane of the title has no shape with four corners"));
	}

	// a page of rules behind each of the VS screen's words, and places for the men of every kind of match
	if (Versus.RulesLabels.Num() != Rules.Pages.Num() || Rules.Pages.ContainsByPredicate([](const FSD2RulesPage& P) { return P.Rows.IsEmpty(); }))
	{
		Fail(FString::Printf(TEXT("%d pages of rules, %d words for them on the VS screen"), Rules.Pages.Num(), Versus.RulesLabels.Num()));
	}

	// every row with values sets an option of the game, and what a new game has is one of them
	auto CheckRows = [&Fail](const FSD2RulesPage& Page)
	{
		const FSD2GameOptions New;
		for (const FSD2RulesRow& Row : Page.Rows)
		{
			if (Row.HasValues() && !FSD2GameOptions::GetNames().Contains(Row.Option))
			{
				Fail(FString::Printf(TEXT("%s > %s sets no option of the game"), *Page.Title, *Row.Name));
			}
			else if (Row.Rule == ESD2RulesRow::Option && !Row.Values.ContainsByPredicate([&](const FSD2RulesValue& V) { return V.Number == New.GetNumber(Row.Option); }))
			{
				Fail(FString::Printf(TEXT("%s > %s doesn't have the value %d"), *Page.Title, *Row.Name, New.GetNumber(Row.Option)));
			}
		}
	};
	for (const FSD2RulesPage& Page : Rules.Pages)
	{
		CheckRows(Page);
	}
	if (Options.Settings.Pages.Num() != 1)
	{
		Fail(TEXT("the OPTIONS have no page of settings"));
	}
	else
	{
		CheckRows(Options.Settings.Pages[0]);
	}
	const TArray<FSD2RulesPage>& Saves = Options.Saves.Look.Pages;
	auto Has = [&Saves](ESD2RulesRow Rule) { return Saves[0].Rows.ContainsByPredicate([Rule](const FSD2RulesRow& R) { return R.Rule == Rule; }); };
	if (Saves.Num() != 1 || !Has(ESD2RulesRow::Autosave) || !Has(ESD2RulesRow::SaveSlot) || !Has(ESD2RulesRow::Exit))
	{
		Fail(TEXT("SAVE DATA has no page with the game that is saved by itself, a place for the players' ones and a way out"));
	}
	for (const FSD2MenuMessage* Question : { &Options.Saves.AskToOverwrite, &Options.Saves.AskToLoad, &Options.Saves.AskToDelete })
	{
		if (!Question->IsEmpty() && Question->Answers.Num() != 2)
		{
			Fail(FString::Printf(TEXT("SAVE DATA asks a question without two answers: %s"), *FString::Join(Question->Lines, TEXT(" "))));
		}
	}
	// VIDEO: every row sets an option of the picture, and so does everything a value of QUALITY stands for
	const TArray<FName> OfThePicture = FSD2VideoOptions::GetNames();
	if (Options.Video.Look.Pages.Num() != 1 || Options.Video.AskToKeep.Answers.Num() != 2)
	{
		Fail(TEXT("VIDEO has no page, or no question with two answers"));
	}
	for (const FSD2RulesPage& Page : Options.Video.Look.Pages)
	{
		for (const FSD2RulesRow& Row : Page.Rows)
		{
			if (Row.Rule == ESD2RulesRow::Option ? !OfThePicture.Contains(Row.Option) || !Row.Values.IsValidIndex(Row.Default) : Row.HasValues()
				&& Row.Rule != ESD2RulesRow::WindowSize && Row.Rule != ESD2RulesRow::Preset)
			{
				Fail(FString::Printf(TEXT("%s > %s sets no option of the picture"), *Page.Title, *Row.Name));
			}
			for (const FSD2RulesValue& V : Row.Values)
			{
				if (Row.Rule == ESD2RulesRow::Preset && !Options.Video.Presets.ContainsByPredicate([&V](const FSD2VideoPreset& P) { return P.Number == V.Number; }))
				{
					Fail(FString::Printf(TEXT("%s > %s > %s means nothing"), *Page.Title, *Row.Name, *V.Name));
				}
			}
		}
	}
	for (const FSD2VideoPreset& Preset : Options.Video.Presets)
	{
		for (const TPair<FName, int32>& Each : Preset.Options)
		{
			if (!OfThePicture.Contains(Each.Key))
			{
				Fail(FString::Printf(TEXT("VIDEO: there is no option %s"), *Each.Key.ToString()));
			}
		}
	}
	if (Options.Entries.IsEmpty() || Options.Entries.ContainsByPredicate([this](const FSD2OptionsEntry& E) { return E.Opens == ESD2OptionsEntry::Rules && !Rules.Pages.IsValidIndex(E.Page); }))
	{
		Fail(TEXT("the OPTIONS have no words, or one that leads to no page of rules"));
	}
	const UEnum* Layouts = StaticEnum<ESD2VsLayout>();
	for (int32 i = 0; i < Layouts->NumEnums() - 1; ++i)
	{
		const FSD2VsArrangement* A = Versus.Arrangements.Find(ESD2VsLayout(Layouts->GetValueByIndex(i)));
		if (!A || !A->Places.ContainsByPredicate([](const FSD2VsPlace& P) { return P.IsUsed(); }))
		{
			Fail(FString::Printf(TEXT("nobody has a place on the VS screen for %s"), *Layouts->GetNameStringByIndex(i)));
		}
	}
	return Result;
}
#endif
