// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Story/SD2SceneCast.h"
#include "SD2/Data/SD2SeasonData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Season/SD2SeasonRules.h"
#include "SD2/Story/SD2SceneBox.h"
#include "Internationalization/StringTable.h"

TSoftObjectPtr<USoundBase> FSD2SceneCast::WaveOf(const FSD2SceneSound& Sound) const
{
	if (Sound.ThemeOf >= 0)
	{
		const USD2WrestlerData* Who = Sound.ThemeOf < NumPeople ? People[Sound.ThemeOf] : nullptr;
		return Who ? Who->VictoryTheme : TSoftObjectPtr<USoundBase>();
	}
	return Sound.bSongOfTheShow ? SongOfTheShow : Sound.Sound;
}

FString FSD2SceneCast::NameOf(const USD2WrestlerData* Who)
{
	const USD2WrestlerData* Himself = Who ? Who->SecondLookOf.LoadSynchronous() : nullptr;
	Who = Himself ? Himself : Who;
	return FString::Chr(SD2SceneText::NameBegins) + (Who && !Who->bOnlyInStories ? Who->DisplayName : TEXT(" ")) + FString::Chr(SD2SceneText::NameEnds);
}

FString FSD2SceneCast::Finish(const USD2SeasonData& Data, FName Line, TConstArrayView<const USD2WrestlerData*> InPeople,
	TFunctionRef<const USD2WrestlerData*(FName Word)> WhoIs, TFunctionRef<FString(int32 Ahead)> Show)
{
	const UStringTable* Table = Line.IsNone() ? nullptr : Data.Texts.LoadSynchronous();
	if (!Table)
	{
		return FString();
	}
	auto Text = [Table](const FString& Key) { return FText::FromStringTable(Table->GetStringTableId(), Key); };
	const FTextFormat Format(Text(Line.ToString()));
	TArray<FString> Names;
	Format.GetFormatArgumentNames(Names);
	FFormatNamedArguments Put;
	for (const FString& Name : Names)
	{
		int32 Person = INDEX_NONE;
		if (Name.StartsWith(TEXT("Person")))
		{
			Person = FCString::Atoi(*Name.RightChop(6)) - 1;
		}
		if (Person != INDEX_NONE)
		{
			Put.Add(Name, FText::FromString(NameOf(InPeople.IsValidIndex(Person) ? InPeople[Person] : nullptr)));
		}
		else if (Data.Words.Contains(FName(Name)))
		{
			const USD2WrestlerData* Who = WhoIs(FName(Name));
			Put.Add(Name, FText::FromString(Who ? NameOf(Who) : TEXT(" ")));
		}
		else if (Name == TEXT("Show") || Name == TEXT("NextShow"))
		{
			Put.Add(Name, FText::FromString(Show(Name == TEXT("Show") ? 0 : 1)));
		}
		else
		{
			Put.Add(Name, Text(Name));                               // the words for yes and no
		}
	}
	return FText::Format(Format, Put).ToString();
}

bool FSD2SceneCast::TakeFrom(FSD2SeasonRules& Rules)
{
	const FSD2SeasonSceneRow* Row = Rules.GetScene();
	Staging = Rules.GetStaging();
	if (!Row || !Staging)
	{
		return false;
	}
	for (int32 i = 0; i < NumPeople; ++i)
	{
		People[i] = Rules.Data.FindPerson(Rules.Scene.People[i]);
	}
	auto WhoIs = [&Rules](FName Word) { return Rules.Data.FindPerson(Rules.WhoIs(Rules.Data.Words[Word])); };
	auto Show = [&Rules](int32 Ahead)
	{
		const FSD2ShowKind* Kind = Rules.Data.FindShow((Rules.State.Show + Ahead) % Rules.Data.NumShows());
		return Kind ? Kind->Name : FString();
	};
	for (int32 i = 0; i < NumParts; ++i)
	{
		Lines[i] = Row->Lines.IsValidIndex(i) ? Finish(Rules.Data, Row->Lines[i], People, WhoIs, Show) : FString();
		Says[i] = Row->Says.IsValidIndex(i) ? Row->Says[i] : FName();
	}
	if (const FSD2ShowKind* Kind = Rules.GetShow())
	{
		SongOfTheShow = Kind->Music;
	}
	bSecondCamera = Rules.Scene.bSecondCamera;
	bSecondInsteadOfFar = FMath::RandBool();
	const USD2StoryData* Look = USD2StoryData::Get();
	if (Look && Look->Openings.Num() > 0)
	{
		Opening = Look->Openings[FMath::RandHelper(Look->Openings.Num())];
	}
	return true;
}
