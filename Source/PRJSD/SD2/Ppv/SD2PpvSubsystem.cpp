// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Ppv/SD2PpvSubsystem.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Core/SD2SceneGate.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/Data/SD2PpvData.h"
#include "SD2/Data/SD2SeasonData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Match/SD2MatchSetup.h"
#include "SD2/Save/SD2SaveGames.h"
#include "SD2/Season/SD2SeasonSubsystem.h"
#include "Algo/AnyOf.h"
#include "Engine/GameInstance.h"
#include "JsonObjectConverter.h"

void USD2PpvSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<USD2MatchSetupSubsystem>();
	Collection.InitializeDependency<USD2SeasonSubsystem>();
	Rng.Begin();
}

USD2MatchSetupSubsystem& USD2PpvSubsystem::GetSetup() const
{
	return *GetGameInstance()->GetSubsystem<USD2MatchSetupSubsystem>();
}

bool USD2PpvSubsystem::Open()
{
	if (!Rules)
	{
		Data = USD2GameData::GetPpv();
		Season = USD2GameData::GetSeason();
		if (!Data || !Season)
		{
			UE_LOG(LogTemp, Error, TEXT("SD2: DA_SD2_Game has no P.P.V. or no season (Scripts/sd2_import_data.py makes them)"));
			return false;
		}
		Rules = MakeUnique<FSD2SeasonRules>(*Season, State, Card, Scene, GetSetup().EditRankings(), GetSetup().EditTeams(), GetGameInstance()->GetSubsystem<USD2SeasonSubsystem>()->EditUnlocks(), Rng);
		Show = MakeUnique<FSD2SeasonShow>(*Rules, true);
	}
	if (Records.Shows.IsEmpty())
	{
		Records.Begin(*Data, *Season);
	}
	Rules->TakeOptions();
	return true;
}

// ================================================================================================================ it is made

void USD2PpvSubsystem::Create()
{
	Ppv = FSD2PpvState();
	Ppv.Name = Data->Name;
	Making = INDEX_NONE;
	Show->BreakOff();
	SD2Ppv::BeginState(State, GetGameInstance()->GetSubsystem<USD2SeasonSubsystem>()->State, *Rules, *Data);
	Rules->MakeCardWithoutAStory(GetData()->Weights);
	Card.Match = 0;
}

void USD2PpvSubsystem::Clear()
{
	Rules->ClearCard();
	for (FSD2CardMatch& Match : Card.Matches)
	{
		Match.Kind = Season->FindMatch(Season->PlainMatch);
	}
	Card.Match = 0;
	Ppv.Name = Data->Name;
}

bool USD2PpvSubsystem::IsComplete() const
{
	return !Algo::AnyOf(Card.Matches, [](const FSD2CardMatch& M) { return !M.Men[0].IsSomebody(); });
}

TArray<int32> USD2PpvSubsystem::GetBooked() const
{
	TArray<int32> Out;
	for (int32 i = 0; i < FSD2SeasonCard::NumMatches; ++i)
	{
		for (const FSD2CardMan& M : Card.Matches[i].Men)
		{
			if (i != Making && M.IsSomebody() && M.Man != FSD2SeasonRules::EmptyPlace)
			{
				Out.AddUnique(M.Man);
			}
		}
	}
	// main (EXE/0001): of the names Mick Foley goes by only the last one can be had that has been unlocked. When he has all of them from the start, any of them can, but one
	const bool bAll = USD2GameData::IsEverythingUnlocked();
	const int32 Now = Season->Foley.IndexOfByPredicate([this, bAll, &Out](const FSD2SeasonSamePerson& F)
		{
			const int32 Man = FSD2SeasonRules::NumberOf(F.Wrestler);
			return bAll ? Out.Contains(Man) : Rules->IsUnlocked(Man);
		});
	for (int32 i = 0; Now != INDEX_NONE && i < Season->Foley.Num(); ++i)
	{
		if (i != Now)
		{
			Out.AddUnique(FSD2SeasonRules::NumberOf(Season->Foley[i].Wrestler));
		}
	}
	return Out;
}

bool USD2PpvSubsystem::CanHave(const USD2MatchTypeData& Type) const
{
	return Season->FindMatch(Type) != INDEX_NONE && !Data->NotInIt.ContainsByPredicate([&Type](const TSoftObjectPtr<USD2MatchTypeData>& M) { return M.ToSoftObjectPath() == FSoftObjectPath(&Type); });
}

void USD2PpvSubsystem::PutMatch(const USD2MatchTypeData& Type, TConstArrayView<FSD2MatchEntrant> Men, int32 TitleMask)
{
	if (Making < 0 || Making >= FSD2SeasonCard::NumMatches || Men.IsEmpty() || Men[0].Wrestler.IsNull())
	{
		return;
	}
	FSD2CardMatch& Match = Card.Matches[Making];
	Match = FSD2CardMatch();
	Match.SetTitles(TitleMask);
	Match.Kind = Rules->KindFor(Type, Match.Title);
	for (int32 p = 0; p < FMath::Min(Men.Num(), FSD2CardMatch::NumPlaces); ++p)
	{
		const FSD2MatchEntrant& E = Men[p];
		FSD2CardMan& M = Match.Men[p];
		const USD2WrestlerData* Who = E.Wrestler.LoadSynchronous();
		M.Man = Who ? Who->Number : FSD2SeasonRules::Nobody;
		M.Side = E.Team;
		M.Role = E.Role;
		M.Player = E.PadSlot;
		M.StartStock = E.StartStock;
		M.MaxStock = E.MaxStock;
		M.Titles = E.TitleFlags;
	}
}

// ================================================================================================================ it is held

void USD2PpvSubsystem::RateSkipped(int32 Match)
{
	Ppv.Ratings[Match] = SD2Ppv::Rate(*Data, *Season, Card.Matches[Match], nullptr, Rng);
	UE_LOG(LogTemp, Log, TEXT("SD2 P.P.V.: match %d skipped, rating %d"), Match, Ppv.Ratings[Match]);
}

void USD2PpvSubsystem::Finish()
{
	Records.Enter(Ppv, Card, *Data, *Season);
	Show->Leave();
	Forget();
}

void USD2PpvSubsystem::Forget()
{
	Show->BreakOff();
	Card = FSD2SeasonCard();
	Ppv = FSD2PpvState();
	Making = INDEX_NONE;
}

void USD2PpvSubsystem::GoOn(const UObject& From)
{
	if (Show->GetStep() == ESD2ShowStep::Match)
	{
		bHoldsMatch = true;
		Show->Hold(From, GetSetup());
		return;
	}
	bReturns = true;
	FSD2SceneGate::Leave(From, USD2GameData::Get()->FrontEndLevel.ToString());
}

void USD2PpvSubsystem::MatchIsOver(const UObject& From)
{
	bHoldsMatch = false;
	const FSD2MatchOutcome How = Show->TakeOutcome(GetSetup());
	const int32 Match = Card.Match;
	Show->MatchIsOver(How.Result, How.Winner, How.Loser);
	if (Card.Match != Match)
	{
		// (SmackDown! 2 rates every match as if it had been skipped: 0x800ac160 says so, and all it has counted in the match is for nothing. P14)
		Ppv.Ratings[Match] = SD2Ppv::Rate(*Data, *Season, Card.Matches[Match], SD2::HasOriginalFaults() ? nullptr : &How, Rng);
		UE_LOG(LogTemp, Log, TEXT("SD2 P.P.V.: match %d held, %d minutes, rating %d"), Match, How.Minutes, Ppv.Ratings[Match]);
	}
	GoOn(From);
}

bool USD2PpvSubsystem::TakeReturn()
{
	const bool bWas = bReturns;
	bReturns = false;
	return bWas;
}

// ================================================================================================================ what is saved

void USD2PpvSubsystem::Put(USD2GameSave& Save) const
{
	Save.PpvRecords = Records;
}

void USD2PpvSubsystem::Take(const USD2GameSave* Saved)
{
	Records = Saved ? Saved->PpvRecords : FSD2PpvRecords();                // (none: they are there when somebody asks, Open)
	bHoldsMatch = bReturns = false;
	if (Rules)
	{
		Forget();
	}
}

bool USD2PpvSubsystem::DebugSet(const FString& Json)
{
	TSharedPtr<FJsonObject> O;
	if (!Open() || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), O) || !O)
	{
		return false;
	}
	bool bAll = true;
	auto Set = [&O, &bAll](const TCHAR* Name, auto& Struct)
	{
		const TSharedPtr<FJsonObject>* Part = nullptr;
		if (O->TryGetObjectField(Name, Part))
		{
			bAll &= FJsonObjectConverter::JsonObjectToUStruct(Part->ToSharedRef(), &Struct);
		}
	};
	Set(TEXT("State"), State);
	Set(TEXT("Card"), Card);
	Set(TEXT("Ppv"), Ppv);
	Set(TEXT("Records"), Records);
	Set(TEXT("Rankings"), GetSetup().EditRankings());
	O->TryGetNumberField(TEXT("Making"), Making);
	int32 RandomPlace = 0;
	if (O->TryGetNumberField(TEXT("RandomPlace"), RandomPlace))
	{
		Rng.Index = uint8(RandomPlace);
	}
	bool bShow = false;
	if (O->TryGetBoolField(TEXT("bShow"), bShow))
	{
		bShow ? Show->Resume(false) : Show->BreakOff();
	}
	return bAll;
}

FString USD2PpvSubsystem::DebugGet()
{
	const TSharedRef<FJsonObject> O = MakeShared<FJsonObject>();
	auto Get = [&O](const TCHAR* Name, const auto& Struct)
	{
		O->SetObjectField(Name, FJsonObjectConverter::UStructToJsonObject(Struct));
	};
	Get(TEXT("State"), State);
	Get(TEXT("Card"), Card);
	Get(TEXT("Ppv"), Ppv);
	Get(TEXT("Records"), Records);
	O->SetNumberField(TEXT("Making"), Making);
	O->SetNumberField(TEXT("RandomPlace"), Rng.Index);
	FString Text;
	FJsonSerializer::Serialize(O, TJsonWriterFactory<>::Create(&Text));
	return Text;
}
