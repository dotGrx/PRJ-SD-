// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Match/SD2MatchGameMode.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Wrestler/SD2Wrestler.h"
#include "SD2/Audio/SD2Sounds.h"
#include "SD2/Data/SD2CrowdData.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2ItemData.h"
#include "SD2/Data/SD2RosterData.h"
#include "SD2/Data/SD2SoundData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Arena/SD2Ring.h"
#include "SD2/Effects/SD2Effects.h"
#include "SD2/Effects/SD2Indicators.h"
#include "SD2/Arena/SD2Venue.h"
#include "SD2/Match/SD2MatchCamera.h"
#include "SD2/Wrestler/SD2PlayerController.h"
#include "SD2/HUD/SD2Hud.h"
#include "SD2/Arena/SD2Prop.h"
#include "SD2/Arena/SD2StageObjects.h"
#include "SD2/Arena/SD2ThrownOff.h"
#include "SD2/Match/SD2MatchFeature.h"
#include "SD2/Entrance/SD2EntrancePlanner.h"
#include "SD2/Entrance/SD2EntranceShow.h"
#include "SD2/Motion/SD2MotionPlayer.h"
#include "SD2/AI/SD2AIController.h"
#include "SD2/Match/SD2MatchSetup.h"
#include "SD2/Ppv/SD2PpvSubsystem.h"
#include "SD2/Season/SD2SeasonSubsystem.h"
#include "SD2/Arena/SD2ArenaData.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraSystem.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Components/BoxComponent.h"
#include "Components/ArrowComponent.h"
#include "Components/SphereComponent.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Misc/CoreDelegates.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Materials/MaterialInterface.h"
#include "Components/AudioComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Sound/SoundBase.h"
#include "UObject/UObjectIterator.h"
#include "ContentStreaming.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#include "AssetCompilingManager.h"
#endif

/** the match is over: back to the front end's character select when the match came from there, else a new match */
static void SD2OpenAfterMatch(const UObject* WorldContext)
{
	const UGameInstance* GI = WorldContext ? UGameplayStatics::GetGameInstance(WorldContext) : nullptr;
	const USD2MatchSetupSubsystem* Setup = GI ? GI->GetSubsystem<USD2MatchSetupSubsystem>() : nullptr;
	USD2SeasonSubsystem* Season = GI ? GI->GetSubsystem<USD2SeasonSubsystem>() : nullptr;
	USD2PpvSubsystem* Ppv = GI ? GI->GetSubsystem<USD2PpvSubsystem>() : nullptr;
	const USD2GameData* Game = USD2GameData::Get();
	if (Season && Season->HoldsMatch())
	{
		Season->MatchIsOver(*WorldContext);                      // (its show goes on)
	}
	else if (Ppv && Ppv->HoldsMatch())
	{
		Ppv->MatchIsOver(*WorldContext);
	}
	else if (Setup && Setup->bReturnToFrontEnd && Game && !Game->FrontEndLevel.IsNull())
	{
		FSD2SceneGate::Leave(*WorldContext, Game->FrontEndLevel.ToString());
	}
	else if (WorldContext)
	{
		FSD2SceneGate::Leave(*WorldContext, UGameplayStatics::GetCurrentLevelName(WorldContext));
	}
}

ASD2MatchGameMode::ASD2MatchGameMode()
{
	DefaultPawnClass = nullptr;
	PlayerControllerClass = ASD2PlayerController::StaticClass();
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;                 // (the pause menu)
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	EntranceShow = CreateDefaultSubobject<USD2EntranceShow>(TEXT("EntranceShow"));
}

// ------------------------------------------------------------------------------------------ who and what is in the match

ASD2Wrestler* ASD2MatchGameMode::WrestlerInSlot(int32 Slot) const
{
	const TObjectPtr<ASD2Wrestler>* W = SpawnedWrestlers.FindByPredicate([Slot](const TObjectPtr<ASD2Wrestler>& X) { return IsValid(X) && X->Fighter.Index == Slot; });
	return W ? W->Get() : nullptr;
}

TArray<FSD2Fighter*> ASD2MatchGameMode::FightersBySlot() const
{
	TArray<FSD2Fighter*> Out;
	for (ASD2Wrestler* W : SpawnedWrestlers)
	{
		if (IsValid(W) && W->Fighter.Index >= 0)
		{
			while (Out.Num() <= W->Fighter.Index)
			{
				Out.Add(nullptr);
			}
			Out[W->Fighter.Index] = &W->Fighter;
		}
	}
	return Out;
}

bool ASD2MatchGameMode::HasRing() const
{
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	return !Catalog || !Catalog->HasArena(CurrentStage) || Catalog->HasRing(CurrentStage);
}

ASD2PropActor* ASD2MatchGameMode::SpawnItem(const USD2ItemData* Item, FIntPoint Spot, int32 Slot)
{
	ASD2PropActor* P = ASD2PropActor::SpawnItem(GetWorld(), Item, Spot);
	if (!P)
	{
		UE_LOG(LogTemp, Error, TEXT("SD2: %s cannot be put into the match"), Item ? *Item->GetName() : TEXT("an empty item"));
		return nullptr;
	}
	AddItem(P, Slot);
	if (const FSD2Prop* L = P->GetLogic())
	{
		UE_LOG(LogTemp, Display, TEXT("SD2: item slot %d type 0x%02X at (%d, %d)"), L->Slot, L->Type, L->X, L->Z);
	}
	return P;
}

void ASD2MatchGameMode::AddItem(ASD2PropActor* Item, int32 Slot)
{
	FSD2Prop* L = IsValid(Item) && Item->bIsItem && !PropActors.Contains(Item) ? Item->GetLogic() : nullptr;
	if (!L)
	{
		return;
	}
	auto InSlot = [this](int32 s) { return PropLogic.IndexOfByPredicate([s](const FSD2Prop* P) { return P->Slot == s; }); };
	if (Slot < 0)
	{
		for (Slot = 0; InSlot(Slot) != INDEX_NONE; ++Slot) {}
	}
	else if (const int32 Old = InSlot(Slot); Old != INDEX_NONE)
	{
		RemoveItem(PropActors[Old]);
	}
	L->Slot = Slot;
	if (bMenAreThere)
	{
		L->Enter();
	}
	PropActors.Add(Item);                                        // in the order they are made
	PropLogic.Add(L);
	WireThing(*L);
}

void ASD2MatchGameMode::RemoveItem(ASD2PropActor* Item)
{
	const int32 i = PropActors.IndexOfByKey(Item);
	if (i == INDEX_NONE)
	{
		return;
	}
	const FSD2Prop* L = PropLogic[i];
	for (ASD2Wrestler* W : SpawnedWrestlers)
	{
		if (IsValid(W) && W->Fighter.SlotProp == L)
		{
			W->Fighter.SlotProp = nullptr;
		}
	}
	PropActors.RemoveAt(i);
	PropLogic.RemoveAt(i);
	StageActors.Remove(Item);
	if (IsValid(Item))
	{
		Item->Destroy();
	}
}

void ASD2MatchGameMode::WireThing(FSD2Prop& Thing)
{
	Thing.Arena = &Arena;
	Thing.Rng = &AiShared.Rng;                                   // RAND() / FUN_80025040 of the match
	Thing.bCageRules |= Rules.bCage;                             // FUN_8002D764: BB items keep their location in flight
	Thing.DropItem = [this](int32 Slot, int32 Type, const FVector& At) { MakeThing(Type, At, Slot); };
	Thing.IsSeen = [this](const FSD2Mat3& Turn, const FVector& At, TConstArrayView<FIntVector> Corners) { return MatchCamera && MatchCamera->GetView().Faces(Turn, At, Corners); };
}

FSD2Prop* ASD2MatchGameMode::ThingInSlot(int32 Slot) const
{
	return FSD2Prop::InSlot(PropLogic, Slot);
}

bool ASD2MatchGameMode::MakeThing(int32 Type, const FVector& At, int32 Slot)
{
	// FUN_800172A4 with a place
	Slot = Slot < 0 ? FSD2Prop::FreeSlot(PropLogic) : Slot;
	if (Slot < 0 || !ArenaData)
	{
		UE_LOG(LogTemp, Display, TEXT("SD2: no free place for item 0x%02X"), Type);
		return false;
	}
	FSD2Prop* Free = FSD2Prop::Vacate(PropLogic, Slot);
	if (!Free)
	{
		ASD2ArenaThingActor* A = ASD2ArenaThingActor::SpawnFree(GetWorld(), ArenaData, &Arena, Slot);
		StageActors.Add(A);
		AddItem(A, Slot);
		Free = PropLogic.Last();
	}
	Free->Make(Type, At, ArenaData->StartsAt());
	UE_LOG(LogTemp, Display, TEXT("SD2: item slot %d type 0x%02X made at (%d, %d, %d)"), Slot, Type, (int32)At.X, (int32)At.Y, (int32)At.Z);
	return true;
}

bool ASD2MatchGameMode::SendCar(int32 Type, const FVector& At, int32 Slot)
{
	FSD2Prop* Free = ArenaData && !ThingInSlot(Slot) ? FSD2Prop::Vacate(PropLogic, Slot) : nullptr;
	if (!Free)
	{
		return false;
	}
	Free->ComeBy(Type, At, ArenaData->ComesInAt());
	UE_LOG(LogTemp, Display, TEXT("SD2: car 0x%02X from (%d, %d)"), Type, Free->X, Free->Z);
	return true;
}

void ASD2MatchGameMode::WireWrestler(ASD2Wrestler& Wrestler)
{
	ASD2Wrestler* W = &Wrestler;
	FSD2Fighter& F = W->Fighter;
	F.Arena = &Arena;
	F.Rules = &Rules;
	F.Props = &PropLogic;
	F.Ring = Ring ? &Ring->Sim : nullptr;                        // he pushes its ropes and bounces its mat
	F.Referee = &Referee;
	F.Crowd = &Crowd;
	F.SharedRng = &AiShared.Rng;
	F.MeterSpeed = FMath::Clamp(MatchSetup.ChargeSpeed, 0, 3);   // CHARGE SPEED -> 0x80080923
	F.Everyone.Reset();
	for (ASD2Wrestler* X : SpawnedWrestlers)
	{
		if (IsValid(X))
		{
			F.Everyone.Add(&X->Fighter);
		}
	}
	F.OnSparks = [this](const FVector& At, int32 Count)
	{
		if (USD2EffectsSubsystem* Effects = GetWorld()->GetSubsystem<USD2EffectsSubsystem>())
		{
			Effects->Sparks(At, Count);
		}
	};
	// (VIBRATION. A pad only shakes for a man somebody plays, and not any more when the match is decided)
	F.OnShakePad = [this, W](ESD2PadShake How)
	{
		const USD2PadSubsystem* Players = USD2PadSubsystem::Get(this);
		if (Players && USD2GameData::GetOptions().bVibration && W->Fighter.bHuman && Referee.Result == ESD2MatchResult::None)
		{
			Players->Shake(W->Fighter.PadIndex, How);
		}
	};
	// the moves' own camera shots
	TakeOptions();
	F.OnMotionCamera = [this, W](int32 Id, int32 Var, int32 Shot)
	{
		if (MatchCamera)
		{
			MatchCamera->OnMotionStart(&W->Fighter, Id, Var, Shot);
		}
	};
	F.ApplyRuleMovesetPatches();                                 // FUN_8001611C: BC / C1 moveset patches at the load
	for (USD2MatchFeature* X : Features)
	{
		X->WrestlerReady(*this, Wrestler);
	}
}

void ASD2MatchGameMode::BuildStageArea(const USD2ArenaData* Data)
{
	// the arena's boundaries; a level that has a floor of its own (a designer's volumes) keeps it. The volumes made here only show it
	Arena = Data ? Data->MakeArena(Rules) : FSD2Arena::Default();
	if (!Arena.TakeFromWorld(GetWorld()))
	{
		StageActors.Append(ASD2BoundaryVolume::SpawnArena(GetWorld(), Arena));
	}
	FSD2Prop::ExtraItemTypes().Reset();
	if (Data)
	{
		for (const FSD2ArenaItemType& T : Data->ItemTypes)
		{
			FSD2Prop::ExtraItemTypes().Add(T.Type, T);           // the things of this arena
		}
	}
}

void ASD2MatchGameMode::BuildStageProps(const USD2ArenaData* Data)
{
	// FUN_80033854: the stage's placed things (the steps and the announce table, the furniture backstage), and its objects
	if (!Data)
	{
		UE_LOG(LogTemp, Error, TEXT("SD2: no arena data, so no ring steps and no announce table"));
		return;
	}
	for (ASD2ArenaThingActor* A : ASD2ArenaThingActor::SpawnAll(GetWorld(), Data, &Arena, Rules))
	{
		const bool bTaken = A->Setup.Type >= 0 && ThingInSlot(A->Setup.Slot);
		if (bTaken)
		{
			A->Destroy();                                        // the match has brought something into that place
			continue;
		}
		StageActors.Add(A);
		AddItem(A, A->Setup.Slot);
	}
	if (ASD2StageObjectsActor* Objects = ASD2StageObjectsActor::SpawnForStage(GetWorld(), Data, BrokenWalls.Contains(CurrentStage)))
	{
		StageActors.Add(Objects);
		PropActors.Insert(Objects, 0);                           // they come before the things, and have no place among them
		PropLogic.Insert(Objects->GetLogic(), 0);
		WireThing(*Objects->GetLogic());
		StageObjects = Objects;
		Objects->GetObjects()->Begin();
	}
	UE_LOG(LogTemp, Display, TEXT("SD2: stage %d: %d placements, %d objects"), CurrentStage, Data->PropSetups.Num(), Data->StageObjects.Num());
}

void ASD2MatchGameMode::ShowSigns()
{
	if (Venue)
	{
		CrowdSigns.Show(*Venue);
	}
}

void ASD2MatchGameMode::BuildStageLook(const USD2ArenaData* Data, int32 Mat)
{
	UWorld* World = GetWorld();
	// FUN_80034454: the ring (mat, apron, ropes) only for stage < 3; the ring sim stays as the match's flash state
	if (Ring)
	{
		Ring->BelongTo(Data, Mat);
	}
	Venue = ASD2Venue::Build(*World, Data, HomeArena, bUnlocked, USD2ArenaData::IsBarricadeStraight(Rules), BrokenWalls.Contains(CurrentStage),
		Ring ? &Ring->Sim : nullptr);
	CrowdSigns.ArenaIsBuilt(Data, Entrants);
	ShowSigns();
}

void ASD2MatchGameMode::TearDownStage()
{
	// everything BuildStage made: the venue, the stage's placed props and its boundary / obstacle volumes; the wrestlers,
	// referee, camera, HUD, the ring sim (hidden or shown by the next stage) and the match's own items stay
	for (AActor* A : TArray<TObjectPtr<AActor>>(StageActors))
	{
		RemoveItem(Cast<ASD2PropActor>(A));
		if (IsValid(A))
		{
			A->Destroy();
		}
	}
	StageActors.Reset();
	StageObjects = nullptr;
	if (IsValid(Venue))
	{
		Venue->Destroy();
	}
	Venue = nullptr;
	Arena = FSD2Arena();
}

void ASD2MatchGameMode::SetCurrentStage(int32 Stage, const USD2ArenaData* Data)
{
	// 0x80080900: read by the weapon swap (what the stage has), the camera (FUN_80022058) and the AI (FUN_80053618 / FUN_8005383C)
	ArenaData = Data;
	CurrentStage = Stage;
	Rules.Stage = Stage;
	AiShared.Setup.Arena = Data;
	if (MatchCamera && Data)
	{
		MatchCamera->Pitch = Data->CameraPitch;
	}
}

void ASD2MatchGameMode::BuildStage(int32 Stage, int32 Mat, bool bWaitForLoad)
{
	// the stage from its data asset, as StartPlay builds it (FUN_80034454 after a stage change, FUN_80017A40)
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	const USD2ArenaData* Data = Catalog ? Catalog->LoadArena(Stage) : nullptr;
	SetCurrentStage(Catalog && Catalog->HasArena(Stage) ? Stage : 0, Data);
	CurrentMat = Mat;
	UE_LOG(LogTemp, Display, TEXT("SD2: build stage %d -> %s"), Stage, Data ? *Data->GetName() : TEXT("none"));
	BuildStageArea(Data);
	BuildStageProps(Data);
	BuildStageLook(Data, Mat);
	for (ASD2Wrestler* W : SpawnedWrestlers)
	{
		W->Fighter.Arena = &Arena;
		W->Fighter.Props = &PropLogic;
	}
	ObjectPass.StageComes();                                     // these come after the men
	for (FSD2Prop* L : PropLogic)
	{
		L->Enter();
	}
	BuildExits();                                                 // FUN_800341D0 (C0): the stage's exit triggers
	FinishStageLoad(bWaitForLoad);
}

void ASD2MatchGameMode::FinishStageLoad(bool bWait)
{
	// the load is the stage change's NOW LOADING (FUN_80017A40 loads synchronously): everything the new stage shows must be
	// ready before the match goes on. Editor builds compile textures / shaders / meshes of assets loaded mid-game
	// asynchronously and draw placeholders (the grey WorldGrid / checker) meanwhile; a match start hides that behind its
	// curtain (SceneGate), a stage change behind NOW LOADING (TickStageChange) or, bWait, here. The new textures are
	// asked for in full either way.
	int32 Pending = 0;
#if WITH_EDITOR
	Pending = FAssetCompilingManager::Get().GetNumRemainingAssets();
	if (bWait)
	{
		FAssetCompilingManager::Get().FinishAllCompilation();
		if (GShaderCompilingManager)
		{
			GShaderCompilingManager->FinishAllCompilation();
		}
	}
#endif
	FSD2SceneGate::Prestream(*GetWorld());
	if (bWait)
	{
		IStreamingManager::Get().StreamAllResources(5.0f);
	}
	UE_LOG(LogTemp, Display, TEXT("SD2: stage %d built (%d assets still compiling%s)"), CurrentStage, Pending, bWait ? TEXT(", waited") : TEXT(""));
}

void ASD2MatchGameMode::PreloadMatchAssets()
{
	auto Hold = [this](UObject* O)
	{
		if (O)
		{
			MatchAssets.AddUnique(O);
		}
	};
	if (const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get())
	{
		TArray<FSoftObjectPath> Shared;
		Catalog->GetMatchAssets(Shared);                              // the ring's parts, the exits' arrows
		for (const FSoftObjectPath& Path : Shared)
		{
			Hold(Path.TryLoad());
		}
	}
	if (const USD2CombatTuning* Combat = USD2GameData::GetCombat())
	{
		Hold(Combat->Sparks.Effect.LoadSynchronous());
	}
	// the sounds, the GAME tracks, the entrants' victory themes
	if (USD2SoundSubsystem* Sounds = GetSounds())
	{
		Sounds->Load();
	}
	for (const TSoftObjectPtr<USoundBase>& Track : USD2SoundBank::Get().MatchMusic)
	{
		Hold(Track.LoadSynchronous());                                // the jukebox picks the next one
	}
	for (const ASD2Wrestler* W : SpawnedWrestlers)
	{
		Hold(W && W->Character ? W->Character->VictoryTheme.LoadSynchronous() : nullptr);
		Hold(W && W->Character ? W->Character->GetThrownOff().LoadSynchronous() : nullptr);
	}
	UE_LOG(LogTemp, Display, TEXT("SD2: %d match assets preloaded"), MatchAssets.Num());
}

void ASD2MatchGameMode::OnSyncLoadPackage(const FString& PackageName)
{
	// only the frames the match plays count (the build behind the curtain / NOW LOADING may load what it likes)
	if (!IsInEntrance() && !bBellCurtain && StageChangeVblank < 0 && Referee.Clock > 0 && !Ending.IsEverythingOver())
	{
		UE_LOG(LogTemp, Display, TEXT("SD2LOAD sync load during play: %s (match frame %d)"), *PackageName, Referee.Clock);
	}
}

void ASD2MatchGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	FCoreDelegates::OnSyncLoadPackage.Remove(SyncLoadHandle);
	// nobody waits for the stages behind the exits any more
	for (const TPair<int32, TSharedPtr<FStreamableHandle>>& Stage : StagePreloads)
	{
		if (Stage.Value)
		{
			Stage.Value->CancelHandle();
		}
	}
	StagePreloads.Reset();
	if (NextManLoad)
	{
		NextManLoad->CancelHandle();
	}
	Super::EndPlay(EndPlayReason);
}

void ASD2MatchGameMode::StartPlay()
{
	Super::StartPlay();
	SyncLoadHandle = FCoreDelegates::OnSyncLoadPackage.AddUObject(this, &ASD2MatchGameMode::OnSyncLoadPackage);
	// headless probes and tests run without window focus: never pause them
	bHeadlessRun = FParse::Param(FCommandLine::Get(), TEXT("RenderOffscreen")) || FApp::IsUnattended();
	bCpuVsCpu |= FParse::Param(FCommandLine::Get(), TEXT("SD2CpuVsCpu"));
	FString Titantron;
	if (FParse::Value(FCommandLine::Get(), TEXT("SD2Titantron="), Titantron))   // -SD2Titantron=Classic / Modern
	{
		EntranceShow->TitantronStyle = Titantron.Equals(TEXT("Classic"), ESearchCase::IgnoreCase) ? ESD2TitantronStyle::Classic : ESD2TitantronStyle::Modern;
	}
	SeedRandom();
	if (USD2PadSubsystem* Players = USD2PadSubsystem::Get(this))
	{
		Players->JoinPlayers();
	}
	ReadMatchSetup();
	PrepareContinuousMatch();                                     // CB / CC (SD2MatchContinuous.cpp): CC's first opponent
	SpawnWrestlers();
	BuildMatchStage();
	StartPresentation();
	PreloadMatchAssets();                                         // behind the curtain: nothing loads once the bell rings
	StartEntrances();
}

void ASD2MatchGameMode::SeedRandom()
{
	// RAND() walks through a table of 256 bytes (0x800850F0): a match goes on wherever the menus left its index (0x8008BE20); the computer
	// players' own numbers (0x80091528) go on from anywhere too
	AiShared.Rng.Begin();
	UE_LOG(LogTemp, Display, TEXT("SD2: random numbers from index %d"), AiShared.Rng.Index);
}

void ASD2MatchGameMode::ReadMatchSetup()
{
	// the front end's choice (or the command line's, or the game's default match): 0x80096314.. -> 0x800808B0.., the rules
	// 0x80096368.. -> 0x800808B4.. (FUN_80013A60)
	CpuDifficulty = USD2GameData::GetOptions().Difficulty;        // 0x80095E87
	USD2MatchSetupSubsystem* Chosen = GetGameInstance() ? GetGameInstance()->GetSubsystem<USD2MatchSetupSubsystem>() : nullptr;
	if (!Chosen)
	{
		return;
	}
	Chosen->CompleteSetup();
	MatchSetup = Chosen->Rules;
	Entrants = Chosen->Entrants;
	Rules = MatchSetup.Rules;
	GameTrack = MatchSetup.MusicTrack;
	if (MatchSetup.Type)
	{
		for (const TObjectPtr<USD2MatchFeature>& X : MatchSetup.Type->Features)
		{
			if (X)
			{
				Features.Add(DuplicateObject<USD2MatchFeature>(X.Get(), this));
			}
		}
	}
	for (USD2MatchFeature* X : Features)
	{
		X->CompleteLineUp(*this);                                 // the menu's list stays as it was: these men are only in this match
	}
	PadOfPlace.Reset();
	for (const FSD2MatchEntrant& E : Entrants)
	{
		PadOfPlace.Add(E.PadSlot);
	}
	SD2::HandOutPads(PadOfPlace);
	UE_LOG(LogTemp, Log, TEXT("SD2: rules %s"), *MatchSetup.Describe());
}

void ASD2MatchGameMode::GivePad(FSD2Fighter& F, bool bPlayer)
{
	// setup +3 -> W+0xAB; +0 (0 = a player) -> W+0x480 / W+0x481
	F.PadIndex = PadOfPlace.IsValidIndex(F.Index) ? PadOfPlace[F.Index] : INDEX_NONE;
	F.bHuman = F.bHumanSlot = bPlayer && !bCpuVsCpu;
}

void ASD2MatchGameMode::SpawnWrestlers()
{
	// FUN_800166C0: a wrestler for every setup slot that has a character; where they stand comes from what they are in this
	// match (the tables 0x8008094C.. = the match type's formation)
	TArray<int32> Slots;
	TArray<ESD2MatchRole> Roles;
	TArray<int32> Teams;
	for (int32 i = 0; i < Entrants.Num(); ++i)
	{
		if (Entrants[i].IsFilled())
		{
			Slots.Add(i);
			Roles.Add(Entrants[i].Role);
			Teams.Add(Entrants[i].Team >= 0 ? Entrants[i].Team : i);
		}
	}
	TArray<const FSD2StartSpot*> Spots;
	if (MatchSetup.Type && MatchSetup.Type->StartFormation)
	{
		Spots = MatchSetup.Type->StartFormation->Assign(Roles, Teams);
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 n = 0; n < Slots.Num(); ++n)
	{
		const FSD2MatchEntrant& En = Entrants[Slots[n]];
		static const FSD2StartSpot Nowhere;
		const FSD2StartSpot* Spot = Spots.IsValidIndex(n) ? Spots[n] : nullptr;
		if (!Spot && En.Role != ESD2MatchRole::ComesLater)
		{
			UE_LOG(LogTemp, Error, TEXT("SD2: %s has no start spot for the man on place %d"), *GetNameSafe(MatchSetup.Type), Slots[n]);
		}
		Spot = Spot ? Spot : &Nowhere;
		ASD2Wrestler* W = GetWorld()->SpawnActor<ASD2Wrestler>(ASD2Wrestler::StaticClass(), FTransform::Identity, Params);
		W->MeshYawOffset = MeshYawOffset;
		W->bDrivenByMatch = true;
		W->TickAfter(this);
		// FUN_8003E244 with control type 1: body part 2 is ED1B 123<CHAR+0x104>, the striped referee shirt over his own head and
		// legs (in the match and in his entrance): the wrestler's referee costume
		W->Setup(En.Wrestler.LoadSynchronous(), FIntVector(Spot->X, SD2::MatY, Spot->Z), Spot->GetFacing(), Slots[n], En.Role == ESD2MatchRole::Referee);
		FSD2Fighter& F = W->Fighter;
		// character select START / MAX: setup +6 / +5 -> W+0x578 / W+0x57A
		const int32 Max = En.MaxStock >= 0 || !MatchSetup.Type ? En.MaxStock : MatchSetup.Type->MaxSpecials;
		const int32 Start = En.StartStock >= 0 || !MatchSetup.Type ? En.StartStock : MatchSetup.Type->StartSpecials;
		F.BeginHurt(En.Hurt);
		F.SpecialMaxStock = FMath::Clamp(Max, 0, SD2::Fight().Special.MostInStock);
		F.SpecialStock = FMath::Clamp(Start, 0, SD2::Fight().Special.MostInStock);
		// setup +1 / +2 -> W+0x47C control type, W+0x482 team; A6 = 1 for any control type but 0 (a special referee is never a
		// legal man: no pin, count-out or decision for him)
		F.ControlType = En.Role;
		F.Team = Teams[n];
		F.MatchRole = En.Role != ESD2MatchRole::Wrestler ? SD2Role::NotLegal : SD2Role::Legal;
		GivePad(F, En.PadSlot >= 0);
		SpawnedWrestlers.Add(W);
		UE_LOG(LogTemp, Log, TEXT("SD2: entrant %d %s, %s with pad %d, stock %d max %d control %d team %d at (%d, %d) facing 0x%03X"), Slots[n],
			*GetNameSafe(W->Character), F.bHuman ? TEXT("a player") : TEXT("the computer"), F.PadIndex, F.SpecialStock, F.SpecialMaxStock, int32(F.ControlType), F.TeamId(), Spot->X, Spot->Z, Spot->GetFacing());
	}
	// the end of the load: everybody goes for the first man of another team (FUN_80015FA0; the actors follow the fighters)
	TArray<FSD2Fighter*> All;
	for (ASD2Wrestler* W : SpawnedWrestlers)
	{
		All.Add(&W->Fighter);
	}
	for (ASD2Wrestler* W : SpawnedWrestlers)
	{
		W->Fighter.Everyone = All;
		W->Fighter.TargetFirstEnemy();
		W->Opponent = W->Fighter.Opponent ? WrestlerInSlot(W->Fighter.Opponent->Index) : nullptr;
	}
}

void ASD2MatchGameMode::BuildMatchStage()
{
	UWorld* World = GetWorld();
	// the stage (ARENAS, 0x80080900) and ring skin (MATS, 0x80080902): -SD2Arena= / -SD2Mat=, else the VS screen's
	// choice (RANDOM resolved), built from its data asset (/Game/SD2/Arenas/DA_SD2_Arenas, RE/arena_findings.md 10)
	int32 StageIndex = 0, MatIndex = 0;
	if (USD2MatchSetupSubsystem* Chosen = GetGameInstance() ? GetGameInstance()->GetSubsystem<USD2MatchSetupSubsystem>() : nullptr)
	{
		Chosen->ResetVenue();
		Chosen->ResolveVenue(StageIndex, MatIndex);
	}
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	bUnlocked = Catalog && Catalog->IsUnlocked();      // DAT_80093886 & 1
	const USD2ArenaData* StageData = Catalog ? Catalog->LoadArena(StageIndex) : nullptr;
	UE_LOG(LogTemp, Display, TEXT("SD2: arena %d -> %s, mat %d (%s)"), StageIndex, StageData ? *StageData->GetName() : TEXT("none"),
		MatIndex, Catalog && Catalog->HasMat(MatIndex) ? *Catalog->Mats[MatIndex].MenuName : TEXT("default"));
	SetCurrentStage(Catalog && Catalog->HasArena(StageIndex) ? StageIndex : 0, StageData);
	CurrentMat = MatIndex;
	// DAT_80080E47 = 0x80080901 (FUN_800BD15C's show type: the arena itself, or the one an area belongs to; FUN_800d5e90: the show's)
	HomeArena = Catalog && Catalog->HasArena(MatchSetup.HomeArena) ? MatchSetup.HomeArena : Catalog ? Catalog->HomeOf(CurrentStage) : 0;

	// the match area: the level's boundary volumes; a level without any gets the stage's own (FUN_800368D0's list)
	BuildStageArea(StageData);
	// what the match type brings (the cage, the casket, the ladder...), then the stage's things: the match's items have the
	// first slots (FUN_80017278(0, 0), FUN_80033854)
	bMenAreThere = false;
	for (USD2MatchFeature* X : Features)
	{
		X->BuildStage(*this);
	}
	for (USD2MatchFeature* X : Features)
	{
		X->PlaceItems(*this, ESD2ItemPlacement::Random);
	}
	// placed props: the level's prop actors, or the stage's set (steps at two corners, announce table halves, furniture)
	TArray<ASD2PropActor*> LevelProps;
	for (TActorIterator<ASD2PropActor> It(World); It; ++It)
	{
		if (It->bIsItem && !PropActors.Contains(*It))
		{
			LevelProps.Add(*It);
		}
	}
	for (ASD2PropActor* P : LevelProps)
	{
		AddItem(P);
	}
	if (LevelProps.Num() == 0)
	{
		BuildStageProps(StageData);
	}
	bMenAreThere = true;                                          // FUN_800166C0: the men, then what they fight with
	for (USD2MatchFeature* X : Features)
	{
		X->PlaceItems(*this, ESD2ItemPlacement::BesideTheRing);
	}

	// the ring (mat, apron, posts, turnbuckles, ropes)
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Ring = World->SpawnActor<ASD2Ring>(ASD2Ring::StaticClass(), FTransform::Identity, Params);
	for (ASD2Wrestler* W : SpawnedWrestlers)
	{
		WireWrestler(*W);
	}
	for (USD2MatchFeature* X : Features)
	{
		X->MenReady(*this);
	}
	// the ring's look (or no ring: the backstage areas) and the venue around it: crowd, titantron, the light rig
	BuildStageLook(StageData, MatIndex);
	for (const ASD2Wrestler* W : SpawnedWrestlers)
	{
		CrowdSigns.ManIsHere(W->Fighter.Index, W->Character);    // FUN_800166C0: the men are loaded after the stage
	}
	ShowSigns();
	BuildExits();                                                 // FUN_800341D0 (C0): the stage's exit triggers
	ApplyStageStart();                                            // without a ring: on the floor
}

void ASD2MatchGameMode::StartPresentation()
{
	UWorld* World = GetWorld();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	MatchCamera = World->SpawnActor<ASD2MatchCamera>(ASD2MatchCamera::StaticClass(), FTransform::Identity, Params);
	MatchCamera->bDebug = bCameraDebug;
	MatchCamera->Pitch = ArenaData ? ArenaData->CameraPitch : MatchCamera->Pitch;
	MatchCamera->bConstrainTo4By3 = bConstrainTo4By3;
	for (ASD2Wrestler* W : SpawnedWrestlers)
	{
		MatchCamera->Wrestlers.Add(W);
	}
	MatchCamera->ResetCamera();
	Indicators = World->SpawnActor<ASD2Indicators>(ASD2Indicators::StaticClass(), FTransform::Identity, Params);

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get())
		{
			PC->bAutoManageActiveCameraTarget = false;
			PC->SetViewTarget(MatchCamera);
		}
	}

	// the referee's count and result go to the HUD; the HUD shows the match from this game mode
	Referee.OnEvent = [this](FName Event, int32 Value)
	{
		if (Hud)
		{
			Hud->OnRefereeEvent(Event, Value);
		}
	};
	for (ASD2Wrestler* W : SpawnedWrestlers)
	{
		UE_LOG(LogTemp, Display, TEXT("SD2: %s (%s) finisher %x signature %x"), *W->DisplayName, *GetNameSafe(W->Character),
			W->Fighter.Move(ESD2MoveSlot::Finisher), W->Fighter.Move(ESD2MoveSlot::Signature));
	}
	APlayerController* PC = World->GetFirstPlayerController();
	if (bShowHud && PC)
	{
		Hud = CreateWidget<USD2HudWidget>(PC, USD2HudWidget::StaticClass());
		if (Hud)
		{
			Hud->Match = this;
			Hud->AddToViewport(10);
		}
	}

	// what is heard of the referee and of the crowd (FUN_8004FE74)
	Referee.OnSound = [this](int32 Id, int32 Volume) { PlayMatchSound(Id, Volume); };
	auto ShowCrowd = [this]
	{
		if (USD2SoundSubsystem* Sounds = GetSounds())
		{
			Sounds->SetCrowd(Crowd.Level, Crowd.Volumes);
		}
	};
	Crowd.OnSetsIn = [this]
	{
		if (USD2SoundSubsystem* Sounds = GetSounds())
		{
			Sounds->StartCrowd(Crowd.Volumes);
		}
	};
	Crowd.OnSound = [this, ShowCrowd](int32 Id, int32 Volume)
	{
		ShowCrowd();
		PlayMatchSound(Id, Volume);
	};
}

FString ASD2MatchGameMode::GetFlowState() const
{
	const TCHAR* Now = IsInEntrance() ? TEXT("entrance") : bBellCurtain ? TEXT("curtain") : IsChangingStage() ? TEXT("stage")
		: Ending.IsMatchOn() ? (PauseMenu.IsOpen() ? TEXT("pause") : TEXT("match"))
		: Ending.IsMessage() ? TEXT("message") : Ending.IsWinnersScreen() ? TEXT("winners") : TEXT("over");
	FString Text = FString::Printf(TEXT("%s frame %d clock %d result %d winner %d"), Now, IsInEntrance() ? EntranceShow->GetPlateTicks() : Ending.Frames, Referee.Clock,
		(int32)Referee.Result, Referee.Winner);
	Text += PauseMenu.IsOpen() ? TEXT(" | ") + PauseMenu.GetDebugState() : FString();
	Text += Indicators ? TEXT(" | ") + Indicators->GetDebugState() : FString();
	for (const USD2MatchFeature* Feature : Features)
	{
		const FString More = Feature ? Feature->GetDebugState() : FString();
		Text += More.IsEmpty() ? More : TEXT(" | ") + More;
	}
	return Text;
}

FString ASD2MatchGameMode::GetSetupState() const
{
	const FString Cameras = FString::JoinBy(SpawnedWrestlers, TEXT(""), [](const ASD2Wrestler* W) { return W->Fighter.bCameraAngles ? TEXT("1") : TEXT("0"); });
	return FString::Printf(TEXT("%s | in arena %d mat %d, difficulty %d, track %d %s, moves with cameras %s"), *MatchSetup.Describe(), CurrentStage, CurrentMat, CpuDifficulty,
		GameTrack, GameMusic ? *GetNameSafe(GameMusic->Sound) : TEXT("-"), *Cameras);
}

FString ASD2MatchGameMode::GetMenState() const
{
	return FString::JoinBy(SpawnedWrestlers, TEXT(", "), [this](const ASD2Wrestler* W)
	{
		const FSD2Fighter& F = W->Fighter;
		return FString::Printf(TEXT("%d %s pad %d%s role %d side %d stock %d/%d titles %d"), F.Index, *GetNameSafe(W->Character), F.PadIndex, F.bHuman ? TEXT(" (player)") : TEXT(""),
			int32(F.ControlType), F.TeamId(), F.SpecialStock, F.SpecialMaxStock, Entrants.IsValidIndex(F.Index) ? Entrants[F.Index].TitleFlags : 0);
	});
}

int32 ASD2MatchGameMode::DebugBeatNext(int32 Winner)
{
	const ASD2Wrestler* Best = WrestlerInSlot(Winner);
	for (ASD2Wrestler* W : SpawnedWrestlers)
	{
		const FSD2Fighter& F = W->Fighter;
		if (Best && F.TeamId() != Best->Fighter.TeamId() && F.ControlType == ESD2MatchRole::Wrestler && F.MatchRole == SD2Role::Legal && F.Decided == SD2Defeat::None)
		{
			if (Rules.bOverTheTop)
			{
				W->DebugStage(F.Index % 2 ? -4300 : 4300, 900 * F.Index - 1300, 0, -1, 0, F.Index % 2 ? 1 : 3);      // (on the floor beside the ring: that is the end of him)
			}
			else
			{
				W->Fighter.Decide(SD2Defeat::Pinned, Winner);
			}
			return F.Index;
		}
	}
	return INDEX_NONE;
}

// ------------------------------------------------------------------------------------------ the end of the match

USD2SoundSubsystem* ASD2MatchGameMode::GetSounds() const
{
	return GetWorld() ? GetWorld()->GetSubsystem<USD2SoundSubsystem>() : nullptr;
}

void ASD2MatchGameMode::PlayMatchSound(int32 Id, int32 Volume)
{
	USD2SoundSubsystem::PlayIn(this, Id, Volume);
}

uint16 ASD2MatchGameMode::GetPressedOnFirstPad() const
{
	uint16 Pressed = Pads.GetPressed(0);
	for (const ASD2Wrestler* W : SpawnedWrestlers)
	{
		Pressed |= IsValid(W) && PadOfPlace.IsValidIndex(W->Fighter.Index) && PadOfPlace[W->Fighter.Index] == 0 ? W->GetDebugPressed() : 0;
	}
	return Pressed;
}

void ASD2MatchGameMode::PollPads()
{
	Pads.Poll(USD2PadSubsystem::Get(this));
	for (ASD2Wrestler* W : SpawnedWrestlers)
	{
		if (IsValid(W))
		{
			W->PollDebugPad();
		}
	}
}

void ASD2MatchGameMode::TickMatchFlow()
{
	auto Play = [this](const FSD2TimedSound& S) { PlayMatchSound(S.Sound, S.Volume); };
	if (Ending.IsMatchOn())
	{
		for (USD2MatchFeature* X : Features)
		{
			X->AfterFrame(*this);
		}
		const ASD2Wrestler* Foe = Rules.bSlobber ? WrestlerInSlot(FSD2ContinuousMatch::OpponentSlot) : nullptr;
		if (Foe && Continuous.TickLoading(&Foe->Fighter))
		{
			ReplaceOpponent();
		}
		Continuous.TickMessage();
		if (Referee.Result != ESD2MatchResult::None)
		{
			const USD2MatchEndData* Data = USD2GameData::GetMatchEnd();
			const FSD2ResultMessage* Message = Data ? Data->Find(Referee.Result) : nullptr;
			if (Message && Message->bBell)
			{
				Bell.Ring();
			}
			if (Rules.bContinuous && !Rules.bSlobber && Referee.Result != ESD2MatchResult::TimeUp)
			{
				ScoreFall();
			}
			else
			{
				EndMatch();
			}
		}
	}
	Bell.Tick(Play);
	if (!Ending.IsMatchOn())
	{
		Ending.Tick(Play);
	}
}

void ASD2MatchGameMode::EndMatch()
{
	const bool bByFalls = Rules.bContinuous && !Rules.bSlobber;
	if (bByFalls)
	{
		Referee.Winner = Continuous.FallsLeader();                // (the time is up; in SD2 the computer players go on under the message)
	}
	if (!bByFalls || !SD2::HasOriginalFaults())
	{
		for (ASD2Wrestler* W : SpawnedWrestlers)
		{
			W->Fighter.bHuman = true;                            // no computer player moves anybody now
		}
	}
	// TIME-UP is only called out when it means a draw
	Ending.Begin(Referee.Result, Referee.Result == ESD2MatchResult::TimeUp && (Rules.bSlobber || (bByFalls && (Referee.Winner >= 0 || Rules.bTitleHolder))));
	UE_LOG(LogTemp, Display, TEXT("SD2: result %d, winner %d, after %d match frames; falls %d %d %d %d"), (int32)Referee.Result, Referee.Winner, Referee.Clock,
		Continuous.Falls[0], Continuous.Falls[1], Continuous.Falls[2], Continuous.Falls[3]);
}

bool ASD2MatchGameMode::StepEnding()
{
	if (!Ending.IsOver(GetPressedOnFirstPad()))
	{
		return !Ending.IsEverythingOver();
	}
	if (Ending.IsWinnersScreen())
	{
		LeaveMatch();
		return false;
	}
	if (Ending.IsMessage())
	{
		FinishMessage();
		if (Ending.IsEverythingOver() || PendingStage >= 0)
		{
			return false;
		}
	}
	BeginWinnerScreen();
	return true;
}

void ASD2MatchGameMode::FinishMessage()
{
	Ending.EndMessage();
	USD2MatchSetupSubsystem* Chosen = GetGameInstance() ? GetGameInstance()->GetSubsystem<USD2MatchSetupSubsystem>() : nullptr;
	if (Rules.bSlobber)
	{
		// however it ended, the player poses: with how many he has beaten (0x800963B3)
		Referee.Result = ESD2MatchResult::Pinfall;
		Referee.Winner = 0;
		if (Chosen)
		{
			Chosen->NewRecord = Continuous.Falls[0];
		}
	}
	else if (Rules.bContinuous ? Referee.Winner >= 0 : Rules.bLadder && Referee.Result != ESD2MatchResult::TimeUp)
	{
		Referee.Result = ESD2MatchResult::Pinfall;               // (the most falls, the title from the ladder)
	}
	if (Chosen)
	{
		Chosen->Outcome.Result = Referee.Result;
		Chosen->Outcome.Winner = Referee.Winner;
		Chosen->Outcome.Loser = Referee.Loser;
		const ASD2Wrestler* Best = WrestlerInSlot(Referee.Winner);
		Chosen->Outcome.WinningMan = const_cast<USD2WrestlerData*>(Best ? Best->Character.Get() : nullptr);
		Chosen->Outcome.Minutes = Referee.Clock / FSD2Referee::FramesAMinute;
		Chosen->Outcome.Deeds.Reset();
		for (int32 Slot = 0; Slot < Chosen->Entrants.Num(); ++Slot)
		{
			const ASD2Wrestler* W = WrestlerInSlot(Slot);
			Chosen->Outcome.Deeds.Add(W ? W->Fighter.Deeds : FSD2MatchDeeds());
		}
	}
	const USD2MatchEndData* Data = USD2GameData::GetMatchEnd();
	const FSD2ResultMessage* Message = Data ? Data->Find(Referee.Result) : nullptr;
	if (!Message || !Message->bWinnersPose || !WrestlerInSlot(Referee.Winner))
	{
		LeaveMatch();
		return;
	}
	if (!HasRing())
	{
		// a match that ends backstage goes back to its arena first (FUN_80017A40(DAT_80080E47))
		bHomeReturn = true;
		RequestStageChange(HomeArena, PendingArrive);
	}
}

void ASD2MatchGameMode::BeginWinnerScreen()
{
	for (USD2MatchFeature* X : Features)
	{
		X->WinnerScreen(*this);
	}
	if (MatchCamera)
	{
		MatchCamera->StartWinnerOrbit();                         // (what is seen when a pose has no camera of its own)
	}
	Ending.BeginWinners(FightersBySlot(), Referee.Winner, Referee.Result, Rules);
	for (ASD2Wrestler* W : SpawnedWrestlers)
	{
		W->SyncDrawn();
		if (Ending.Winners.Contains(&W->Fighter))
		{
			W->CutNextFrame();                                   // a new scene: nobody slides over from where the match ended
		}
	}
	// the props loop (DAT_80080668): the ring steps, the weapons... are switched off and, as FUN_8002CA18 draws only active
	// items, disappear; the announce table and the cell's panels stay (RE/winner_screen_findings.md)
	for (ASD2PropActor* P : PropActors)
	{
		if (FSD2Prop* L = IsValid(P) ? P->GetLogic() : nullptr)
		{
			L->OnWinnerScreen();
			P->SyncDrawn();
		}
	}
	if (Ring)
	{
		// FUN_80039730 (mat bounce and flap counters 0, ropes / pads settled) + FUN_80037A30 (rope and
		// turnbuckle state zeroed): the ring stands still under the victory pose
		FSD2RingSim& S = Ring->Sim;
		for (FSD2RingSim::FRope& Rope : S.Ropes)
		{
			Rope.Slot[0] = Rope.Slot[1] = FSD2RingSim::FSlot();
			Rope.bPushed[0] = Rope.bPushed[1] = false;
		}
		for (FSD2RingSim::FTurnbuckle& T : S.Turnbuckles)
		{
			T.Phase = 0;
			T.Count = 0;
			T.Cur = 0;
			T.Amp = 0;
		}
		S.BounceTicks = 0;
		S.FlapTicks = 0;
		S.MatOffset = 0;
	}
	PlayVictoryTheme(WrestlerInSlot(Referee.Winner));
}

void ASD2MatchGameMode::LeaveMatch()
{
	Ending.End();
	LeaveTime = 0.0f;
	if (USD2SoundSubsystem* Sounds = GetSounds())
	{
		Sounds->Hush();
	}
	FadeMusic(0);
}

void ASD2MatchGameMode::TickLeaving(float DeltaSeconds)
{
	const USD2MatchEndData* Data = USD2GameData::GetMatchEnd();
	const float Fade = Data ? Data->FadeOut : 0.0f;
	const bool bWasBlack = LeaveTime > Fade;
	LeaveTime += FMath::Min(DeltaSeconds, MaxFrameSeconds);
	if (LeaveTime > Fade && !bWasBlack)
	{
		SD2OpenAfterMatch(this);
	}
}

void ASD2MatchGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	SceneGate.Frame();

	TArray<ASD2Wrestler*> Active;
	for (ASD2Wrestler* W : SpawnedWrestlers)
	{
		if (IsValid(W))
		{
			Active.Add(W);
		}
	}
	if (Active.Num() == 0)
	{
		return;
	}

	// One clock for the whole match. The game logic keeps the original's fixed 30 Hz step (its rules count
	// frames), and everything else is presentation, interpolated between steps at any frame rate. Real time is
	// clamped and a backlog is dropped rather than replayed, so a hitch, a debugger break or alt-tab never
	// fast-forwards the match; in the background the match pauses.
	const bool bPaused = bPauseWhenUnfocused && !bHeadlessRun && !FApp::HasFocus();
	PauseAudio(bPaused);
	if (USD2EffectsSubsystem* Effects = GetWorld()->GetSubsystem<USD2EffectsSubsystem>())
	{
		Effects->SetPaused(bPaused);
	}
	if (PauseMenu.IsOpen())
	{
		TickPauseMenu(bPaused ? 0.0f : DeltaSeconds);            // the match holds still, and so does all that is seen of it
		return;
	}
	if (EntranceShow->IsRunning())
	{
		if (EntranceShow->Advance(DeltaSeconds, bPaused))
		{
			return;
		}
		StartMatchAfterEntrances(true);
		DeltaSeconds = 0.0f;                                         // this frame shows the match's first state
	}
	if (bBellCurtain)
	{
		// black until the arena is ready: the match holds its first state; the frame the curtain lifts shows it
		TickBellCurtain(DeltaSeconds, bPaused);
		DeltaSeconds = 0.0f;
		ForgetPads();
	}
	// a stage change (C0 exits, FUN_80017A40; SD2Backstage.cpp): the fade, NOW LOADING, the new stage - no game frames
	if (!bPaused && TickStageChange(DeltaSeconds))
	{
		DeltaSeconds = 0.0f;
		ForgetPads();
	}
	if (Ending.IsEverythingOver())
	{
		TickLeaving(bPaused ? 0.0f : DeltaSeconds);
		DeltaSeconds = 0.0f;
	}
	const float Step = 1.0f / TickRate;
	if (!bPaused)
	{
		Accumulator += FMath::Min(DeltaSeconds, MaxFrameSeconds);
	}
	int32 Steps = 0;
	while (Accumulator >= Step && Steps < MaxStepsPerFrame)
	{
		Accumulator -= Step;
		++Steps;
		if (!bFrameGoesOn)
		{
			PollPads();
			if (!StepEnding())
			{
				break;
			}
			++FramesHere;
			AiShared.MatchTick = Referee.Clock;
			for (USD2MatchFeature* X : Features)
			{
				if (Ending.IsMatchOn())
				{
					X->MatchFrame(*this);                            // somebody runs in (FUN_80018BAC, before the objects)
				}
			}
			if (OpenPauseMenu())
			{
				Present(1.0f);                                       // under the menu stands the last game frame, as it was
				return;
			}
		}
		bFrameGoesOn = false;                                    // (it had been interrupted there)
		// the AI runs after the pad poll and before every wrestler handler (AI_Tick FUN_800544BC)
		for (ASD2AIController* Cpu : CpuControllers)
		{
			if (IsValid(Cpu))
			{
				Cpu->StepCpu(&Pads);
			}
		}
		ASD2Wrestler::StepThink(ObjectPass, Active, Pads);       // the wrestlers' handlers
		TArray<FSD2Fighter*> Fighters;
		for (ASD2Wrestler* W : Active)
		{
			Fighters.Add(&W->Fighter);
		}
		if (MatchCamera)
		{
			MatchCamera->LookAtTheMen();                         // where their own step has left them (FUN_80022058)
		}
		Referee.Tick(FightersBySlot(), Rules);                   // then the referee and the clock
		if (MatchCamera)
		{
			// a move's own camera looks at where its owner stands (FUN_80021C38); nobody has been pushed yet, and what a hit starts gets its camera
			// with its first pose, in the next frame
			MatchCamera->GameFrame();
		}
		ObjectPass.TickThings();                                 // FUN_8002D764
		TickThrownOff();
		TickCrowd();
		ASD2Wrestler::StepFinish(ObjectPass, Active, [&]         // the push, the stage, the late steps, the contacts
		{
			if (Ring)
			{
				Ring->GameFrame();                               // the mat bounces, the ropes swing
			}
			TickExits();                                         // the exits and their arrows (FUN_80031E10)
			for (USD2MatchFeature* X : Features)
			{
				X->StageFrame(*this, Fighters);                  // the cage shakes, the title swings
			}
		});
		for (ASD2PropActor* P : PropActors)
		{
			if (IsValid(P))
			{
				P->EndGameFrame();
			}
		}
		TickMatchFlow();
		TickMatchAudio();
		if (MatchCamera)
		{
			// the victory poses jump the body where their camera track cuts (Austin 0x898 f139, Kurt 0x8C2 f163): on the
			// winner screen a camera cut shows the men as they are, not slid over from the old shot
			for (ASD2Wrestler* W : Active)
			{
				if (Ending.IsWinnersScreen() && MatchCamera->WasCut() && Ending.Winners.Contains(&W->Fighter))
				{
					W->CutPresentation(false);
				}
			}
		}
		if (Hud)
		{
			Hud->GameFrame();
		}
		if (Venue)
		{
			Venue->GameFrame(Hud);
		}
		if (Indicators)
		{
			Indicators->GameFrame(SpawnedWrestlers, PropActors, HasRing() && Ring ? &Ring->Sim : nullptr,
				USD2GameData::GetOptions().bPlayersIndicator && !Ending.IsWinnersScreen());
		}
		// an exit that fired ends the frame: the match loop changes the stage before the next one (DAT_80080E40)
		if (!Ending.WasMatchOn())
		{
			PendingStage = -1;                                   // (they still see who comes by, but nobody goes anywhere now)
		}
		if (PendingStage >= 0 && Rules.bExits)
		{
			Accumulator = 0.0f;
			break;
		}
	}
	if (Accumulator >= Step)
	{
		Accumulator = FMath::Fmod(Accumulator, Step);            // drop the backlog instead of catching up
	}
	Present(Accumulator / Step);
}

void ASD2MatchGameMode::TickThrownOff()
{
	for (int32 i = ThrownOff.Num() - 1; i >= 0; --i)
	{
		ASD2ThrownOffActor* A = ThrownOff[i];
		if (IsValid(A))
		{
			A->GameFrame({});
			A->EndGameFrame();
			if (!A->IsGone())
			{
				continue;
			}
			StageActors.Remove(A);
			A->Destroy();
		}
		ThrownOff.RemoveAt(i);
	}
	for (ASD2Wrestler* W : SpawnedWrestlers)
	{
		if (const USD2MoveData* Move = IsValid(W) ? W->Fighter.ThrowsOff : nullptr)
		{
			W->Fighter.ThrowsOff = nullptr;
			if (ASD2ThrownOffActor* A = ASD2ThrownOffActor::Spawn(GetWorld(), *Move, W->Fighter))
			{
				ThrownOff.Add(A);
				StageActors.Add(A);
			}
		}
	}
}

void ASD2MatchGameMode::Present(float Alpha)
{
	if (MatchCamera)
	{
		MatchCamera->Present(Alpha);
	}
	if (Ring)
	{
		Ring->Present(Alpha);
	}
	for (USD2MatchFeature* X : Features)
	{
		X->Present(*this, Alpha);
	}
	for (ASD2PropActor* P : PropActors)
	{
		if (IsValid(P))
		{
			P->Present(Alpha);
		}
	}
	for (ASD2ThrownOffActor* A : ThrownOff)
	{
		if (IsValid(A))
		{
			A->Present(Alpha);
		}
	}
	for (ASD2Wrestler* W : SpawnedWrestlers)
	{
		if (IsValid(W))
		{
			W->Present(Alpha);
		}
	}
	if (Indicators)
	{
		Indicators->Present(Alpha);                              // (they lie where the others are shown)
	}

	// sd2.ShowCollision: the boundary volumes the logic uses
	static IConsoleVariable* ShowCollision = IConsoleManager::Get().FindConsoleVariable(TEXT("sd2.ShowCollision"));
	if (ShowCollision && ShowCollision->GetInt() > 0)
	{
		for (TActorIterator<ASD2BoundaryVolume> It(GetWorld()); It; ++It)
		{
			It->Box->SetHiddenInGame(false);
			It->Arrow->SetHiddenInGame(It->Kind != ESD2BoundaryKind::Wall);
		}
		for (TActorIterator<ASD2ObstacleVolume> It(GetWorld()); It; ++It)
		{
			It->Sphere->SetHiddenInGame(false);
		}
	}
}

void ASD2MatchGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);

	if (MatchCamera && NewPlayer)
	{
		NewPlayer->bAutoManageActiveCameraTarget = false;
		NewPlayer->SetViewTarget(MatchCamera);
	}
}

void ASD2MatchGameMode::SetupCpus()
{
	for (ASD2AIController* Cpu : CpuControllers)
	{
		if (IsValid(Cpu))
		{
			Cpu->Destroy();
		}
	}
	CpuControllers.Reset();

	// the AI's globals: one LCG for the fighters and the CPUs, the match tick from the bell, the rules, the referee
	AiShared.Setup = FSD2AiMatchSetup::FromRules(Rules, CpuDifficulty);
	AiShared.Setup.Arena = ArenaData;                        // (a stage change brings another: SetCurrentStage)
	AiShared.Referee = &Referee;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 i = 0; i < SpawnedWrestlers.Num(); ++i)
	{
		ASD2Wrestler* W = SpawnedWrestlers[i];
		ASD2AIController* Cpu = GetWorld()->SpawnActor<ASD2AIController>(ASD2AIController::StaticClass(), FTransform::Identity, Params);
		Cpu->SetupCpu(W->Fighter, W, &AiShared, CpuDifficulty);
		CpuControllers.Add(Cpu);
		UE_LOG(LogTemp, Display, TEXT("SD2: CPU %d %s: %s, difficulty %d"), i, *W->DisplayName,
			*Cpu->GetBrain()->GetProfileName(), CpuDifficulty);
	}
}

// ------------------------------------------------------------------------------------------ the entrances, then the bell

void ASD2MatchGameMode::StartEntrances()
{
	// (headless runs only when they ask for them)
	TArray<FSD2EntrancePlace> Places;
	if (MatchSetup.bEntrances && (!bHeadlessRun || FParse::Param(FCommandLine::Get(), TEXT("SD2Entrances"))))
	{
		Places.SetNum(Entrants.Num());
		for (const ASD2Wrestler* W : SpawnedWrestlers)
		{
			const FSD2Fighter& F = W->Fighter;
			if (Places.IsValidIndex(F.Index) && !Features.ContainsByPredicate([&](const USD2MatchFeature* X) { return !X->HasEntrance(*this, F.Index); }))
			{
				Places[F.Index].Wrestler = W->Character;
				Places[F.Index].Role = F.ControlType;
				Places[F.Index].Team = F.TeamId();
				Places[F.Index].Titles = uint8(Entrants[F.Index].TitleFlags);
			}
		}
	}
	FSD2EntranceStage On;
	On.Camera = MatchCamera;
	On.Venue = Venue;
	On.MeshYawOffset = MeshYawOffset;
	On.MusicVolume = MusicVolume;
	On.LongestFrame = MaxFrameSeconds;
	On.MostSteps = MaxStepsPerFrame;
	On.TakePads = [this] { return PollPlayersPads(); };
	if (!EntranceShow->Start(FSD2EntrancePlanner(USD2MatchSetupSubsystem::TeamsOf(*this)).Plan(Places, Rules), On))
	{
		StartMatchAfterEntrances(false);
	}
}

void ASD2MatchGameMode::ForgetPads()
{
	if (USD2PadSubsystem* Players = USD2PadSubsystem::Get(this))
	{
		Players->Forget();
	}
}

uint16 ASD2MatchGameMode::PollPlayersPads()
{
	PollPads();
	uint16 Pressed = GetPressedOnFirstPad();
	for (const ASD2Wrestler* W : SpawnedWrestlers)
	{
		if (IsValid(W))
		{
			Pressed |= (W->Fighter.bHumanSlot ? Pads.GetPressed(W->Fighter.PadIndex) : 0) | W->GetDebugPressed();
		}
	}
	return Pressed;
}

bool ASD2MatchGameMode::IsInEntrance() const
{
	return EntranceShow && EntranceShow->IsRunning();
}

float ASD2MatchGameMode::GetScreenFade() const
{
	if (Ending.IsEverythingOver())
	{
		const USD2MatchEndData* Data = USD2GameData::GetMatchEnd();
		return Data && Data->FadeOut > 0.0f ? FMath::Min(1.0f, LeaveTime / Data->FadeOut) : 1.0f;
	}
	return IsInEntrance() ? EntranceShow->GetFade() : bBellCurtain ? 1.0f : 0.0f;
}

void ASD2MatchGameMode::StartMatchAfterEntrances(bool bHadEntrances)
{
	if (bHadEntrances)
	{
		for (ASD2Wrestler* W : SpawnedWrestlers)
		{
			W->CutPresentation();                                     // the match scene starts fresh, nothing slides in
		}
		if (MatchCamera)
		{
			MatchCamera->ResetCamera();
		}
	}
	for (ASD2Wrestler* W : SpawnedWrestlers)
	{
		W->CutNextFrame();
	}
	Accumulator = 0.0f;
	FramesHere = 0;
	for (USD2MatchFeature* X : Features)
	{
		X->BeforeTheBell(*this);                                  // C5: everyone starts with his own weapon
	}
	for (FSD2Prop* L : PropLogic)
	{
		L->Entered = 0;                                          // (the men's bodies are the last to come in)
	}
	SetupCpus();
	// the match loads on a black screen (FUN_800199CC after EXE/0000, or straight from the VS screen): it stays black
	// until the arena is drawn as it should be, then the bell (headless runs without -SD2Entrances / -SD2Curtain start at once)
	bBellCurtain = bHadEntrances || !bHeadlessRun || FParse::Param(FCommandLine::Get(), TEXT("SD2Entrances")) || FParse::Param(FCommandLine::Get(), TEXT("SD2Curtain"));
	if (!bBellCurtain)
	{
		ShowFirstFrame();
		StartMatchAudio();
		return;
	}
	if (!bHadEntrances)
	{
		FSD2SceneGate::Prestream(*GetWorld());
	}
	CurtainTime = 0.0f;
	SceneGate.Close();
}

void ASD2MatchGameMode::TickBellCurtain(float DeltaSeconds, bool bPaused)
{
	constexpr float Longest = 2.0f;
	CurtainTime += bPaused ? 0.0f : DeltaSeconds;
	const bool bReady = SceneGate.IsOpen();
	if (!bReady && CurtainTime < Longest)
	{
		return;
	}
	UE_LOG(LogTemp, Display, TEXT("SD2: the bell after %.2f s of black (%s)"), CurtainTime, bReady ? TEXT("arena ready") : TEXT("timed out"));
	bBellCurtain = false;
	ShowFirstFrame();
	StartMatchAudio();
}

void ASD2MatchGameMode::ShowFirstFrame()
{
	// as in SD2, whose match loop draws behind its handlers. Before that frame the cell's doors and the title over the ring are not where they
	// belong yet, and the men of a match backstage stand as high as a ring
	Accumulator = 1.0f / TickRate;
}

// ------------------------------------------------------------------------------------------ match audio

USoundBase* ASD2MatchGameMode::LoadMatchMusic(int32 Track)
{
	const USD2SoundBank* Bank = USD2GameData::GetSounds();
	return Bank && Bank->MatchMusic.IsValidIndex(Track - 1) ? Bank->MatchMusic[Track - 1].LoadSynchronous() : nullptr;
}

void ASD2MatchGameMode::StartMatchAudio()
{
	const FSD2SoundCue& Ding = USD2SoundBank::Get().Bell;
	PlayMatchSound(Ding.Sound, Ding.Volume);
	StartGameMusic();
}

void ASD2MatchGameMode::StartGameMusic()
{
	// FUN_8002B104('GAME', 0x80080903, 1). The component stays when the track stops, it is played again (SpawnSound2D's own would go)
	USoundBase* Track = LoadMatchMusic(GameTrack);
	if (GameMusic)
	{
		GameMusic->SetSound(Track);
		GameMusic->Play();
	}
	else if (Track)
	{
		GameMusic = UGameplayStatics::SpawnSound2D(this, Track, MusicVolume, 1.0f, 0.0f, nullptr, false, false);
	}
	UE_LOG(LogTemp, Log, TEXT("SD2 match music %s"), *GetNameSafe(Track));
}

void ASD2MatchGameMode::TickCrowd()
{
	Crowd.Tick(Referee.Clock);                                   // FUN_8004FE74, an object of the match like the things, to its very end
	if (USD2SoundSubsystem* Sounds = GetSounds())
	{
		Sounds->SetCrowd(Crowd.Level, Crowd.Volumes);
	}
}

void ASD2MatchGameMode::TickMatchAudio()
{
	if (!Ending.IsMatchOn())
	{
		return;
	}
	if (MusicRest > 0)
	{
		--MusicRest;
		return;
	}
	// the match loop restarts the GAME track whenever the XA stream has stopped (FUN_8002ADD0): after a fade, after the music of
	// somebody who has come in
	if (GameMusic && !GameMusic->IsPlaying() && !bAudioPaused && !(EntrantMusic && EntrantMusic->IsPlaying()))
	{
		GameMusic->Play();
	}
}

void ASD2MatchGameMode::PauseAudio(bool bPause)
{
	// the window is not looked at: nothing goes on (under the pause menu the music does, silent)
	if (bPause == bAudioPaused)
	{
		return;
	}
	bAudioPaused = bPause;
	if (USD2SoundSubsystem* Sounds = GetSounds())
	{
		Sounds->SetPaused(bPause);
	}
	for (UAudioComponent* C : { GameMusic.Get(), VictoryMusic.Get(), EntrantMusic.Get() })
	{
		if (C)
		{
			C->SetPaused(bPause);
		}
	}
}

void ASD2MatchGameMode::PlayVictoryTheme(const ASD2Wrestler* Winner)
{
	// FUN_800186A0: XA WRES [CHAR +0x255] once in place of the GAME track; the crowd goes on
	if (GameMusic)
	{
		GameMusic->Stop();
		GameMusic = nullptr;
	}
	if (EntrantMusic)
	{
		EntrantMusic->Stop();                                    // (the theme of the last man who came in: it is one stream)
		EntrantMusic = nullptr;
	}
	if (USoundBase* Track = Winner && Winner->Character ? Winner->Character->VictoryTheme.LoadSynchronous() : nullptr)
	{
		VictoryMusic = UGameplayStatics::SpawnSound2D(this, Track, MusicVolume);
	}
}
