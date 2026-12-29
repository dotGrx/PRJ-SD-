// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Season/SD2SeasonSubsystem.h"
#include "SD2/Arena/SD2ArenaData.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/Data/SD2SeasonData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Match/SD2MatchSetup.h"
#include "SD2/Core/SD2SceneGate.h"
#include "SD2/Save/SD2SaveGames.h"
#include "SD2/Story/SD2SceneGameMode.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "JsonObjectConverter.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

void USD2SeasonSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<USD2MatchSetupSubsystem>();
	Rng.Begin();
	bPassesOver = FParse::Param(FCommandLine::Get(), TEXT("SD2PassOver"));
}

FSD2Unlocks& USD2SeasonSubsystem::EditUnlocks()
{
	return GEngine->GetEngineSubsystem<USD2DataSubsystem>()->Unlocks;
}

USD2MatchSetupSubsystem& USD2SeasonSubsystem::GetSetup() const
{
	return *GetGameInstance()->GetSubsystem<USD2MatchSetupSubsystem>();
}

bool USD2SeasonSubsystem::Open()
{
	if (!Rules)
	{
		Data = USD2GameData::GetSeason();
		if (!Data)
		{
			UE_LOG(LogTemp, Error, TEXT("SD2: DA_SD2_Game has no season (Scripts/sd2_import_data.py makes it)"));
			return false;
		}
		Rules = MakeUnique<FSD2SeasonRules>(*Data, State, Card, Scene, GetSetup().EditRankings(), GetSetup().EditTeams(), EditUnlocks(), Rng);
		Show = MakeUnique<FSD2SeasonShow>(*Rules);
		if (bShowWaits)
		{
			Show->Resume(bShowIsNew);
			bShowWaits = false;
		}
	}
	Rules->TakeOptions();
	return true;
}

bool USD2SeasonSubsystem::PassOverOne()
{
	switch (Show->GetStep())
	{
	case ESD2ShowStep::Scene:
		Show->SceneIsOver();
		return true;
	case ESD2ShowStep::Fight:
		Show->FightIsOver(ESD2MatchResult::Pinfall, 0, 1);
		return true;
	case ESD2ShowStep::Match:
		Rules->Decide();
		Show->MatchIsOver(Card.Result, Card.WinnersPlace, Card.LosersPlace);
		return true;
	default:
		return false;
	}
}

void USD2SeasonSubsystem::PassOver()
{
	while (PassOverOne())
	{
	}
}

void USD2SeasonSubsystem::GoOn(const UObject& From)
{
	const USD2GameData* Game = USD2GameData::Get();
	if (bPassesOver)
	{
		PassOver();
	}
	switch (Show->GetStep())
	{
	case ESD2ShowStep::Scene:
		FSD2SceneGate::Leave(From, Game->MatchLevel.ToString(), *(TEXT("?game=") + ASD2SceneGameMode::StaticClass()->GetPathName()));
		return;
	case ESD2ShowStep::Fight:
	case ESD2ShowStep::Match:
		HoldMatch(From);
		return;
	default:
		Return = Show->GetStep() == ESD2ShowStep::None ? EReturn::Menu : EReturn::Card;
		FSD2SceneGate::Leave(From, Game->FrontEndLevel.ToString());
	}
}

void USD2SeasonSubsystem::SceneIsOver(const UObject& From, int32 Answer)
{
	Show->SceneIsOver(Answer);
	GoOn(From);
}

void USD2SeasonSubsystem::HoldMatch(const UObject& From)
{
	bHoldsMatch = true;
	Show->Hold(From, GetSetup());
}

void USD2SeasonSubsystem::MatchIsOver(const UObject& From)
{
	bHoldsMatch = false;
	const FSD2MatchOutcome How = Show->TakeOutcome(GetSetup());
	if (Show->GetStep() == ESD2ShowStep::Fight)
	{
		Show->FightIsOver(How.Result, How.Winner, How.Loser);
	}
	else
	{
		Show->MatchIsOver(How.Result, How.Winner, How.Loser);
	}
	GoOn(From);
}

bool USD2SeasonSubsystem::TakeCredits()
{
	const bool bFollow = Show && Show->DoCreditsFollow();
	if (bFollow)
	{
		Show->CreditsAreShown();
	}
	return bFollow;
}

USD2SeasonSubsystem::EReturn USD2SeasonSubsystem::TakeReturn()
{
	const EReturn Was = Return;
	Return = EReturn::None;
	return Was;
}

bool USD2SeasonSubsystem::DebugShowScene(int32 Number, const TArray<int32>& People, bool bSecondCamera, int32 InShow)
{
	if (!Open())
	{
		return false;
	}
	State.Show = InShow;
	Scene = FSD2SeasonScene();
	Scene.bSecondCamera = bSecondCamera;
	const FName Staging(*FString::Printf(TEXT("Staging_%d"), Number));
	const UDataTable* Scenes = Data ? Data->Scenes.LoadSynchronous() : nullptr;
	for (const FName Row : Scenes ? Scenes->GetRowNames() : TArray<FName>())
	{
		if (Scenes->FindRow<FSD2SeasonSceneRow>(Row, TEXT("season"))->Staging == Staging)
		{
			Scene.Scene = Row;
			break;
		}
	}
	const FSD2StagingRow* S = Rules->GetStaging();
	for (int32 i = 0; i < UE_ARRAY_COUNT(Scene.People); ++i)
	{
		const bool bUsed = S && S->Parts.Num() > 0 && S->Parts[0].Places.IsValidIndex(i);
		const int32 Usual = S && S->People.IsValidIndex(i) ? Rules->WhoIs(S->People[i], i) : FSD2SeasonRules::Nobody;
		Scene.People[i] = !bUsed ? FSD2SeasonRules::EmptyPlace : People.IsValidIndex(i) ? People[i] : Usual >= 0 ? Usual : i;
	}
	if (S)
	{
		FSD2SceneGate::Leave(*this, USD2GameData::Get()->MatchLevel.ToString(), *(TEXT("?game=") + ASD2SceneGameMode::StaticClass()->GetPathName()));
	}
	return S != nullptr;
}

void USD2SeasonSubsystem::BeginIfWanted()
{
	if (bBeginsAnew)
	{
		// NewSeason 0x800b3670. A show of the old one is over
		bBeginsAnew = false;
		Card = FSD2SeasonCard();
		Scene = FSD2SeasonScene();
		Show = MakeUnique<FSD2SeasonShow>(*Rules);
		Rules->Begin();
	}
}

bool USD2SeasonSubsystem::IsShowOn() const
{
	return Show ? Show->GetStep() == ESD2ShowStep::Card : bShowWaits;
}

bool USD2SeasonSubsystem::Put(USD2GameSave& Save) const
{
	if (Show && Show->GetStep() != ESD2ShowStep::None && Show->GetStep() != ESD2ShowStep::Card)
	{
		return false;
	}
	Save.State = State;
	Save.bShowIsOn = IsShowOn();
	Save.bShowIsNew = Save.bShowIsOn && (Show ? Show->IsNew() : bShowIsNew);
	Save.Card = Save.bShowIsOn ? Card : FSD2SeasonCard();
	Save.Scene = Save.bShowIsOn ? Scene : FSD2SeasonScene();
	Save.Rankings = GetSetup().GetRankings();
	Save.Teams = GetSetup().GetTeams();
	Save.Unlocks = USD2GameData::GetUnlocks();
	Save.MenuCursor = MenuCursor;
	Save.Summary.bSeason = State.bBegun;
	if (State.bBegun)
	{
		Save.Summary.Year = State.Year;
		Save.Summary.Month = State.Month;
		Save.Summary.Week = GetWeek();
		Save.Summary.Players = State.Players.FilterByPredicate([](int32 Man) { return Man >= 0; });
	}
	return true;
}

void USD2SeasonSubsystem::Take(const USD2GameSave* Saved)
{
	State = Saved ? Saved->State : FSD2SeasonState();
	if (State.Players.Num() != FSD2SeasonState::MaxPlayers || State.Roles.Num() != FSD2SeasonState::NumRoles || (State.bBegun && State.Pool.IsEmpty()))
	{
		UE_LOG(LogTemp, Warning, TEXT("SD2: the season that was saved can't go on"));
		State = FSD2SeasonState();
	}
	EditUnlocks() = Saved ? Saved->Unlocks : FSD2Unlocks();
	FSD2Rankings& Rankings = GetSetup().EditRankings();
	Saved ? Rankings.GoOnFrom(Saved->Rankings) : Rankings.Load();
	FSD2Teams& Teams = GetSetup().EditTeams();
	Saved && Saved->Teams.Stables.Num() > 0 ? Teams.GoOnFrom(Saved->Teams) : Teams.Begin();       // (games saved before CREATE A STABLE was there have none)
	Teams.Learn();
	bShowWaits = Saved && Saved->bShowIsOn && State.bBegun;
	bShowIsNew = Saved && Saved->bShowIsNew;
	Card = bShowWaits ? Saved->Card : FSD2SeasonCard();
	Scene = bShowWaits ? Saved->Scene : FSD2SeasonScene();
	MenuCursor = Saved ? Saved->MenuCursor : 0;
	bBeginsAnew = false;
	Return = EReturn::None;
	bHoldsMatch = false;
	if (Rules)
	{
		Show = MakeUnique<FSD2SeasonShow>(*Rules);
		if (bShowWaits)
		{
			Show->Resume(bShowIsNew);
			bShowWaits = false;
		}
	}
}

int32 USD2SeasonSubsystem::GetWeek() const
{
	int32 Place = 0, Week = 0;
	const USD2SeasonData* Season = Data ? Data.Get() : State.bBegun ? USD2GameData::GetSeason() : nullptr;
	return Season && Season->FindWeek(State.Show, Place, Week) ? Week + 1 : 1;
}

bool USD2SeasonSubsystem::DebugSet(const FString& Json)
{
	TSharedPtr<FJsonObject> O;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), O) || !O)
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
	Set(TEXT("Scene"), Scene);
	Set(TEXT("Unlocks"), EditUnlocks());
	Set(TEXT("Rankings"), GetSetup().EditRankings());
	Set(TEXT("Teams"), GetSetup().EditTeams());
	if (!O->HasField(TEXT("Teams")))
	{
		GetSetup().EditTeams().Learn();
	}
	O->TryGetNumberField(TEXT("MenuCursor"), MenuCursor);
	O->TryGetBoolField(TEXT("bBeginsAnew"), bBeginsAnew);
	int32 RandomPlace = 0;
	if (O->TryGetNumberField(TEXT("RandomPlace"), RandomPlace))
	{
		Rng.Index = uint8(RandomPlace);
	}
	if (O->HasField(TEXT("bNoShow")) && Rules)
	{
		Show = MakeUnique<FSD2SeasonShow>(*Rules);
	}
	bool bNewCard = false;
	if (O->TryGetBoolField(TEXT("bNewCard"), bNewCard) && Open())
	{
		Show->Resume(bNewCard);
	}
	return bAll;
}

FString USD2SeasonSubsystem::DebugGet()
{
	const TSharedRef<FJsonObject> O = MakeShared<FJsonObject>();
	auto Get = [&O](const TCHAR* Name, const auto& Struct)
	{
		O->SetObjectField(Name, FJsonObjectConverter::UStructToJsonObject(Struct));
	};
	Get(TEXT("State"), State);
	Get(TEXT("Card"), Card);
	Get(TEXT("Scene"), Scene);
	Get(TEXT("Unlocks"), EditUnlocks());
	Get(TEXT("Rankings"), GetSetup().EditRankings());
	Get(TEXT("Teams"), GetSetup().EditTeams());
	FString Text;
	FJsonSerializer::Serialize(O, TJsonWriterFactory<>::Create(&Text));
	return Text;
}
