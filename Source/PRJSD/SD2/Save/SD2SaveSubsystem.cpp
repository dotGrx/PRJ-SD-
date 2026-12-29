// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Save/SD2SaveSubsystem.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Ppv/SD2PpvSubsystem.h"
#include "SD2/Save/SD2SaveGames.h"
#include "SD2/Save/SD2SavingSign.h"
#include "SD2/Season/SD2SeasonSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "UObject/StrongObjectPtr.h"

static USD2DataSubsystem& GameData()
{
	return *GEngine->GetEngineSubsystem<USD2DataSubsystem>();
}

static const FSD2SavingData& Look()
{
	static const FSD2SavingData None;
	const USD2GameData* Game = USD2GameData::Get();
	return Game ? Game->Saving : None;
}

USD2SaveSubsystem* USD2SaveSubsystem::Get(const UObject* From)
{
	const UWorld* World = From ? From->GetWorld() : nullptr;
	const UGameInstance* Game = World ? World->GetGameInstance() : nullptr;
	return Game ? Game->GetSubsystem<USD2SaveSubsystem>() : nullptr;
}

bool USD2SaveSubsystem::WritesFiles()
{
	return !FApp::IsUnattended() && !IsRunningCommandlet();
}

void USD2SaveSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<USD2SeasonSubsystem>();
	Collection.InitializeDependency<USD2PpvSubsystem>();
	Slots.SetNum(1 + Look().NumSlots);
	Profile = CastChecked<USD2ProfileSave>(UGameplayStatics::CreateSaveGameObject(USD2ProfileSave::StaticClass()));
	if (ULocalPlayer* First = GetGameInstance()->GetFirstGamePlayer())
	{
		OnPlayerAdded(First);
	}
	else
	{
		KnowWhatIs();
		GetGameInstance()->OnLocalPlayerAddedEvent.AddUObject(this, &USD2SaveSubsystem::OnPlayerAdded);
	}
}

void USD2SaveSubsystem::Deinitialize()
{
	// what is still on its way is written now: nobody waits for it any more
	const TArray<TObjectPtr<USD2SaveGame>> Rest = MoveTemp(Writing);
	for (USD2SaveGame* Save : Rest)
	{
		Save->OnWritten = nullptr;
		Save->SaveGameToSlotForLocalPlayer();
	}
	GetGameInstance()->OnLocalPlayerAddedEvent.RemoveAll(this);
	Super::Deinitialize();
}

void USD2SaveSubsystem::OnPlayerAdded(ULocalPlayer* New)
{
	if (!Player && New)
	{
		Player = New;
		ReadAll();
	}
}

FString USD2SaveSubsystem::NameOf(int32 Slot) const
{
	return Slot == AutosaveSlot ? Look().Autosave : FString::Format(*Look().Slot, FStringFormatNamedArguments{ { TEXT("Number"), Slot } });
}

void USD2SaveSubsystem::Take(int32 Slot, USaveGame* Loaded, bool bThere)
{
	USD2GameSave* Game = Cast<USD2GameSave>(Loaded);
	const bool bReadable = Game && Game->WasLoaded();
	Put(Slot, bReadable ? Game : nullptr, bThere && !bReadable);
	UE_CLOG(Slots[Slot].bDamaged, LogTemp, Warning, TEXT("SD2: the saved game %s can't be read"), *NameOf(Slot));
}

void USD2SaveSubsystem::Put(int32 Slot, USD2GameSave* Game, bool bDamaged)
{
	Slots[Slot].Game = Game;
	Slots[Slot].bDamaged = bDamaged;
	++Revision;
}

void USD2SaveSubsystem::ReadAll()
{
	if (WritesFiles())
	{
		const int32 User = Player->GetPlatformUserIndex();
		Profile = CastChecked<USD2ProfileSave>(ULocalPlayerSaveGame::LoadOrCreateSaveGameForLocalPlayer(USD2ProfileSave::StaticClass(), Player, Look().Profile));
		GameData().SetChanges(Profile->Options);
		// the game goes on from where it was; the players' own places can wait until somebody looks at them
		Take(AutosaveSlot, ULocalPlayerSaveGame::LoadOrCreateSaveGameForLocalPlayer(USD2GameSave::StaticClass(), Player, NameOf(AutosaveSlot)),
			UGameplayStatics::DoesSaveGameExist(NameOf(AutosaveSlot), User));
		for (int32 i = AutosaveSlot + 1; i < Slots.Num(); ++i)
		{
			if (UGameplayStatics::DoesSaveGameExist(NameOf(i), User))
			{
				ULocalPlayerSaveGame::AsyncLoadOrCreateSaveGameForLocalPlayer(USD2GameSave::StaticClass(), Player, NameOf(i),
					FOnLocalPlayerSaveGameLoadedNative::CreateWeakLambda(this, [this, i](ULocalPlayerSaveGame* Loaded)
					{
						if (Slots[i].IsEmpty())                              // (not when it was saved to meanwhile)
						{
							Take(i, Loaded, true);
						}
					}));
			}
		}
		UE_LOG(LogTemp, Display, TEXT("SD2 saves: profile %s, autosave %s"), Profile->WasLoaded() ? TEXT("loaded") : TEXT("new"),
			Slots[AutosaveSlot].Game ? TEXT("loaded") : Slots[AutosaveSlot].bDamaged ? TEXT("damaged") : TEXT("none"));
	}
	TakeGame(Slots[AutosaveSlot].Game);
	KnowWhatIs();
}

void USD2SaveSubsystem::KnowWhatIs()
{
	USD2GameSave* Now = MakeGame();
	Known = Now ? BytesOf(*Now) : TArray<uint8>();
}

// ================================================================================================================ the profile

void USD2SaveSubsystem::SaveOptions()
{
	const TMap<FName, int32>& Now = GameData().GetChanges();
	if (!Now.OrderIndependentCompareEqual(Profile->Options))
	{
		Profile->Options = Now;
		WriteProfile();
	}
}

const TArray<FSD2MatchRecord>* USD2SaveSubsystem::FindRecords(const USD2MatchTypeData& Type) const
{
	const FSD2RecordTable* Table = Profile->Records.Find(TSoftObjectPtr<USD2MatchTypeData>(FSoftObjectPath(&Type)));
	return Table ? &Table->Results : nullptr;
}

void USD2SaveSubsystem::SaveRecords(const USD2MatchTypeData& Type, const TArray<FSD2MatchRecord>& Results)
{
	Profile->Records.FindOrAdd(TSoftObjectPtr<USD2MatchTypeData>(FSoftObjectPath(&Type))).Results = Results;
	WriteProfile();
}

void USD2SaveSubsystem::WriteProfile()
{
	Write(*Profile, Look().Profile, [](bool) {});
}

// ================================================================================================================ the games

USD2GameSave* USD2SaveSubsystem::MakeGame() const
{
	USD2GameSave* Game = CastChecked<USD2GameSave>(UGameplayStatics::CreateSaveGameObject(USD2GameSave::StaticClass()));
	GetGameInstance()->GetSubsystem<USD2PpvSubsystem>()->Put(*Game);
	return GetGameInstance()->GetSubsystem<USD2SeasonSubsystem>()->Put(*Game) ? Game : nullptr;
}

void USD2SaveSubsystem::TakeGame(const USD2GameSave* Game)
{
	GetGameInstance()->GetSubsystem<USD2SeasonSubsystem>()->Take(Game);
	GetGameInstance()->GetSubsystem<USD2PpvSubsystem>()->Take(Game);
}

TArray<uint8> USD2SaveSubsystem::BytesOf(USD2GameSave& Game)
{
	// (where the cursor stands is no reason to save)
	TArray<uint8> Bytes;
	TGuardValue<int32> Cursor(Game.MenuCursor, 0);
	UGameplayStatics::SaveGameToMemory(&Game, Bytes);
	return Bytes;
}

void USD2SaveSubsystem::Autosave()
{
	USD2GameSave* Game = MakeGame();
	if (!Game)
	{
		return;
	}
	TArray<uint8> Now = BytesOf(*Game);
	if (Now == Known)
	{
		return;
	}
	Known = MoveTemp(Now);
	Put(AutosaveSlot, Game);
	Write(*Game, NameOf(AutosaveSlot), [this](bool bWorked)
	{
		if (!bWorked)
		{
			Known.Reset();                                                 // (another try the next time)
		}
	});
}

void USD2SaveSubsystem::Save(int32 Slot, TFunction<void(bool)> Done)
{
	USD2GameSave* Game = Slots.IsValidIndex(Slot) ? MakeGame() : nullptr;
	if (!Game)
	{
		Done(false);
		return;
	}
	TStrongObjectPtr<USD2GameSave> Before(Slots[Slot].Game.Get());
	const bool bWasDamaged = Slots[Slot].bDamaged;
	Put(Slot, Game);
	Write(*Game, NameOf(Slot), [this, Slot, Before = MoveTemp(Before), bWasDamaged, Done = MoveTemp(Done)](bool bWorked)
	{
		if (!bWorked)
		{
			Put(Slot, Before.Get(), bWasDamaged);
		}
		Done(bWorked);
	});
}

bool USD2SaveSubsystem::Load(int32 Slot)
{
	if (!Slots.IsValidIndex(Slot) || !Slots[Slot].Game)
	{
		return false;
	}
	TakeGame(Slots[Slot].Game);
	UE_LOG(LogTemp, Display, TEXT("SD2 save %s loaded"), *NameOf(Slot));
	Autosave();                                                            // (from now on this is the game that is played)
	return true;
}

bool USD2SaveSubsystem::Delete(int32 Slot)
{
	if (!Slots.IsValidIndex(Slot) || Slots[Slot].IsEmpty())
	{
		return false;
	}
	const bool bDeleted = !WritesFiles() || !Player || UGameplayStatics::DeleteGameInSlot(NameOf(Slot), Player->GetPlatformUserIndex());
	if (bDeleted)
	{
		Put(Slot, nullptr);
	}
	return bDeleted;
}

void USD2SaveSubsystem::Write(USD2SaveGame& Save, const FString& Name, TFunction<void(bool)> Done)
{
	bFailed = false;
	ShowSign();
	Save.SetLocalPlayer(Player);
	Save.SetSaveSlotName(Name);
	if (!WritesFiles() || !Player)
	{
		Save.HandlePreSave();
		Done(true);
		return;
	}
	Writing.Add(&Save);
	Save.OnWritten = [this, Which = &Save, Name, Done](bool bWorked)
	{
		// (it is held in Writing until here)
		Writing.RemoveSingle(Which);
		bFailed |= !bWorked;
		UE_LOG(LogTemp, Display, TEXT("SD2 save %s written: %s"), *Name, bWorked ? TEXT("ok") : TEXT("failed"));
		Done(bWorked);
	};
	Save.AsyncSaveGameToSlotForLocalPlayer();
}

void USD2SaveSubsystem::ShowSign()
{
	if (GetGameInstance()->GetGameViewportClient() && GetWorld())
	{
		if (!Sign || !Sign->IsInViewport())
		{
			Sign = CreateWidget<USD2SavingSign>(GetWorld(), USD2SavingSign::StaticClass());
			if (Sign)
			{
				Sign->AddToViewport(Look().SignLayer);
			}
		}
		if (Sign)
		{
			Sign->Begin(*this);
		}
	}
}

FString USD2SaveSubsystem::GetDebugState() const
{
	FString Out;
	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		const USD2GameSave* Game = Slots[i].Game;
		Out += FString::Printf(TEXT("%s%s=%s"), i ? TEXT(" ") : TEXT(""), *NameOf(i), Slots[i].bDamaged ? TEXT("damaged") : !Game ? TEXT("empty")
			: !Game->Summary.bSeason ? TEXT("no season") : *FString::Printf(TEXT("%d/%d/%d%s"), Game->Summary.Year, Game->Summary.Month, Game->Summary.Week,
				Game->bShowIsOn ? *FString::Printf(TEXT(":match%d"), Game->Card.Match) : TEXT("")));
	}
	return Out + FString::Printf(TEXT(" options=%d writing=%d failed=%d"), Profile->Options.Num(), Writing.Num(), bFailed);
}
