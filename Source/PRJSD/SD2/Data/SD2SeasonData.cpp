// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2SeasonData.h"
#include "Algo/Count.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/Data/SD2RosterData.h"
#include "SD2/Data/SD2WrestlerData.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

const USD2WrestlerData* USD2SeasonData::FindPerson(int32 Number) const
{
	const USD2RosterData* Roster = USD2GameData::GetRoster();
	if (const USD2WrestlerData* W = Roster ? Roster->FindByNumber(Number) : nullptr)
	{
		return W;
	}
	const TObjectPtr<USD2WrestlerData>* Person = StoryPeople.FindByPredicate([Number](const USD2WrestlerData* W) { return W && W->Number == Number; });
	return Person ? Person->Get() : nullptr;
}

int32 USD2SeasonData::NumWrestlers(ESD2CardLayout Layout) const
{
	const FSD2CardPlaces* P = Layouts.Find(Layout);
	return P ? Algo::CountIf(P->Places, [](const FSD2CardPlaceRule& R) { return !R.bEmpty && R.Role == ESD2MatchRole::Wrestler; }) : 0;
}

bool USD2SeasonData::FindWeek(int32 Show, int32& Month, int32& Week) const
{
	Week = Show;
	for (Month = 0; Month < Calendar.Num() && Week >= 0; ++Month)
	{
		if (Week < Calendar[Month].Shows.Num())
		{
			return true;
		}
		Week -= Calendar[Month].Shows.Num();
	}
	return false;
}

int32 USD2SeasonData::FindMatch(const USD2MatchTypeData& Type) const
{
	const FSoftObjectPath Path(&Type);
	return Matches.IndexOfByPredicate([&Path](const FSD2SeasonMatchKind& M) { return M.Match.ToSoftObjectPath() == Path && M.Title.IsNull() && M.ForContenderOf.IsNull(); });
}

const FSD2ShowKind* USD2SeasonData::FindShow(int32 Show) const
{
	int32 Month = 0, Week = 0;
	const int32 Kind = FindWeek(Show, Month, Week) ? Calendar[Month].Shows[Week] : INDEX_NONE;
	return Shows.IsValidIndex(Kind) ? &Shows[Kind] : nullptr;
}

int32 USD2SeasonData::NumShows() const
{
	int32 Num = 0;
	for (const FSD2SeasonMonth& Month : Calendar)
	{
		Num += Month.Shows.Num();
	}
	return Num;
}

#if WITH_EDITOR
EDataValidationResult USD2SeasonEventData::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Base = Super::IsDataValid(Context);
	bool bOk = true;
	auto Need = [&Context, &bOk](bool bHas, const FString& Text)
	{
		if (!bHas)
		{
			Context.AddError(FText::FromString(Text));
			bOk = false;
		}
	};
	constexpr int32 NumPeople = 4;
	for (const FSD2SeasonLink& Link : Next)
	{
		Need(!Link.Event.IsNull(), TEXT("One of the events that can follow is missing."));
	}
	for (int32 i = 0; i < Scenes.Num(); ++i)
	{
		Need(!Scenes[i].Scenes.IsNone(), FString::Printf(TEXT("Scene %d names no set of scenes."), i));
		Need(Scenes[i].People.Num() <= NumPeople, FString::Printf(TEXT("Scene %d has more than %d people."), i, NumPeople));
	}
	for (int32 i = 0; i < Matches.Num(); ++i)
	{
		const FSD2SeasonEventMatch& M = Matches[i];
		Need(M.Match < 0 || M.Kinds.Num() > 0, FString::Printf(TEXT("Match %d can be of no kind."), i));
		Need(M.People.Num() <= NumPeople, FString::Printf(TEXT("Match %d has more than %d people."), i, NumPeople));
	}
	return CombineDataValidationResults(Base, bOk ? EDataValidationResult::Valid : EDataValidationResult::Invalid);
}

EDataValidationResult USD2SeasonData::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Base = Super::IsDataValid(Context);
	bool bOk = true;
	auto Need = [&Context, &bOk](bool bHas, const FString& Text)
	{
		if (!bHas)
		{
			Context.AddError(FText::FromString(Text));
			bOk = false;
		}
	};

	constexpr int32 NumMatches = 8, NumPlaces = 4;
	int32 NumWeights = 0;
	Need(Calendar.Num() > 0, TEXT("The calendar is empty."));
	for (const FSD2SeasonMonth& Month : Calendar)
	{
		Need(Month.Shows.Num() <= Substitutes.Num(), FString::Printf(TEXT("Month %d has more weeks than there are substitutes for events."), Month.Month));
		for (const int32 Show : Month.Shows)
		{
			Need(Shows.IsValidIndex(Show), FString::Printf(TEXT("Month %d: there is no show %d."), Month.Month, Show));
		}
	}
	for (const FSD2ShowKind& Show : Shows)
	{
		Need(Show.Places.Num() == NumMatches, FString::Printf(TEXT("%s needs %d places on its card."), *Show.Name, NumMatches));
		for (const FSD2CardPlaceKind& Place : Show.Places)
		{
			NumWeights = FMath::Max(NumWeights, Place.Weights + 1);
		}
	}

	TSet<FName> Names, Things;
	for (const FSD2SeasonExtra& E : Extras)
	{
		Need(!E.Name.IsNone() && !Things.Contains(E.Name), FString::Printf(TEXT("Extra %s is there twice, or has no name."), *E.Name.ToString()));
		Things.Add(E.Name);
	}
	auto NeedThing = [&](FName Thing, const FString& Where)
	{
		Need(Thing.IsNone() || Things.Contains(Thing), FString::Printf(TEXT("%s: nothing that can be unlocked is called %s."), *Where, *Thing.ToString()));
	};
	auto NeedCondition = [&](const FSD2SeasonCondition& C, const FString& Where)
	{
		Need(C.Kind != ESD2SeasonCondition::ExtraIsLocked || !C.Extra.IsNone(), Where + TEXT(": a condition does not say what is locked."));
		Need(C.Kind != ESD2SeasonCondition::WrestlerIsLocked || !C.Wrestler.IsNull(), Where + TEXT(": a condition does not say who is locked."));
		NeedThing(C.Extra, Where);
	};
	auto NeedCommands = [&](const TArray<FSD2SeasonCommand>& Commands, const FString& Where)
	{
		for (const FSD2SeasonCommand& C : Commands)
		{
			Need(C.Kind != ESD2SeasonCommand::UnlockExtra || !C.Extra.IsNone(), Where + TEXT(": a command does not say what it unlocks."));
			Need(C.Kind != ESD2SeasonCommand::UnlockWrestler || !C.Wrestler.IsNull(), Where + TEXT(": a command does not say whom it unlocks."));
			NeedThing(C.Extra, Where);
		}
	};

	for (const FSD2SeasonMatchKind& M : Matches)
	{
		const FString Name = M.Name.ToString();
		const FSD2CardPlaces* Places = Layouts.Find(M.Layout);
		Need(!M.Name.IsNone() && !Names.Contains(M.Name), FString::Printf(TEXT("The kind of match %s is there twice, or has no name."), *Name));
		Names.Add(M.Name);
		Need(M.Weights.IsEmpty() || M.Weights.Num() >= NumWeights, FString::Printf(TEXT("%s needs %d weights, or none."), *Name, NumWeights));
		Need(M.Layout == ESD2CardLayout::None || M.Layout == ESD2CardLayout::Rumble || (Places && Places->Places.Num() == NumPlaces),
			FString::Printf(TEXT("%s: its layout does not say where the men stand."), *Name));
		NeedThing(M.Needs, Name);
	}
	Need(Names.Contains(PlainMatch) && Names.Contains(TournamentMatch), TEXT("The plain match or that of the tournament is no kind of match."));
	Need(Rooms.IsValidIndex(SpareRoom) && Rooms[SpareRoom].Arena >= 0, TEXT("The spare room is none."));
	for (const FSD2SeasonRoom& Room : Rooms)
	{
		NeedThing(Room.Needs, TEXT("A room"));
	}

	Need(Classes.Num() > 0 && Bosses.Num() > 0 && Stars.Num() > 0 && StarsInstead.Num() > 0 && Ladies.Num() > 0 && Foley.Num() > 0 && !StandIn.IsNull(),
		TEXT("Some of the people are missing: classes, bosses, stars, ladies, Foley's names or the stand-in."));
	for (const FSD2SeasonWrestler& W : Wrestlers)
	{
		Need(Classes.IsValidIndex(W.Class), FString::Printf(TEXT("%s: there is no class %d."), *W.Wrestler.GetAssetName(), W.Class));
		for (const TPair<FName, int32>& Like : W.Likes)
		{
			Need(Names.Contains(Like.Key), FString::Printf(TEXT("%s likes %s, which is no kind of match."), *W.Wrestler.GetAssetName(), *Like.Key.ToString()));
		}
	}
	for (const USD2WrestlerData* W : StoryPeople)
	{
		Need(W && W->bOnlyInStories, TEXT("One of the people of the stories is missing or does not know that he is one."));
	}

	const UDataTable* SceneTable = Scenes.LoadSynchronous();
	const UDataTable* SetTable = SceneSets.LoadSynchronous();
	const UDataTable* StagingTable = Stagings.LoadSynchronous();
	if (!SceneTable || SceneTable->GetRowStruct() != FSD2SeasonSceneRow::StaticStruct() || !SetTable || SetTable->GetRowStruct() != FSD2SeasonSceneSetRow::StaticStruct()
		|| !StagingTable || StagingTable->GetRowStruct() != FSD2StagingRow::StaticStruct())
	{
		Need(false, TEXT("One of the three tables of scenes is missing or has other rows."));
		return CombineDataValidationResults(Base, EDataValidationResult::Invalid);
	}
	SceneTable->ForeachRow<FSD2SeasonSceneRow>(TEXT("season"), [&](const FName& Key, const FSD2SeasonSceneRow& Row)
	{
		Need(StagingTable->GetRowMap().Contains(Row.Staging), FString::Printf(TEXT("%s is staged like %s, which does not exist."), *Key.ToString(), *Row.Staging.ToString()));
		NeedCommands(Row.After, Key.ToString());
	});
	for (int32 i = 0; i < Events.Num(); ++i)
	{
		const USD2SeasonEventData* E = Events[i];
		Need(E && E->Number == i, FString::Printf(TEXT("Event %d is missing or has another number."), i));
		if (!E)
		{
			continue;
		}
		const FString Name = E->GetName();
		for (const FSD2SeasonEventScene& S : E->Scenes)
		{
			Need(SetTable->GetRowMap().Contains(S.Scenes), FString::Printf(TEXT("%s: there are no scenes %s."), *Name, *S.Scenes.ToString()));
			NeedCondition(S.Condition, Name);
		}
		for (const FSD2SeasonEventMatch& M : E->Matches)
		{
			for (const FName Kind : M.Kinds)
			{
				Need(Names.Contains(Kind), FString::Printf(TEXT("%s: %s is no kind of match."), *Name, *Kind.ToString()));
			}
			NeedCommands(M.After, Name);
		}
		for (const FSD2SeasonLink& Link : E->Next)
		{
			NeedCondition(Link.Condition, Name);
		}
	}
	return CombineDataValidationResults(Base, bOk ? EDataValidationResult::Valid : EDataValidationResult::Invalid);
}
#endif
