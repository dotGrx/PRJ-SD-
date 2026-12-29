// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Story/SD2SceneGameMode.h"
#include "SD2/Arena/SD2ArenaData.h"
#include "SD2/Arena/SD2Ring.h"
#include "SD2/Arena/SD2StageObjects.h"
#include "SD2/Arena/SD2Venue.h"
#include "SD2/Audio/SD2Sounds.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/Data/SD2MotionData.h"
#include "SD2/Data/SD2SeasonData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Wrestler/SD2PlayerController.h"
#include "SD2/Match/SD2MatchCamera.h"
#include "SD2/Match/SD2MatchSetup.h"
#include "SD2/Match/Types/HellInACell/SD2CageFeature.h"
#include "SD2/Match/Types/HellInACell/SD2Cell.h"
#include "SD2/Motion/SD2MotionPlayer.h"
#include "SD2/Season/SD2SeasonSubsystem.h"
#include "SD2/Story/SD2SceneWidget.h"
#include "SD2/Wrestler/SD2Wrestler.h"
#include "Blueprint/UserWidget.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Sound/SoundBase.h"

namespace
{
	constexpr float StepSeconds = 1.0f / 30.0f;

	/** what the material knows of the wipes (Scripts/sd2_import_scene_material.py): the picture goes through so many of c = c x Scale + Offset */
	constexpr int32 NumSteps = 3;
}

// ------------------------------------------------------------------------------------------------------------------- a thing

ASD2SceneThingActor::ASD2SceneThingActor()
{
	MeshYawOffset = 90.0f;
}

TUniquePtr<FSD2Prop> ASD2SceneThingActor::MakeLogic() const
{
	return MakeUnique<FSD2SceneProp>();
}

ASD2SceneThingActor* ASD2SceneThingActor::Spawn(UWorld& World, const USD2StoryData& Look, const USD2ArenaData* Arena, int32 Type)
{
	const FSD2SceneThing* Thing = Look.FindThing(Type);
	if (!Thing)
	{
		UE_LOG(LogTemp, Error, TEXT("SD2: DA_SD2_Story does not know how the thing 0x%02X looks"), Type);
		return nullptr;
	}
	ASD2SceneThingActor* A = World.SpawnActorDeferred<ASD2SceneThingActor>(StaticClass(), FTransform::Identity, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	const TSoftObjectPtr<UStaticMesh> Own = Arena ? Arena->FindPropMesh(Type) : nullptr;
	A->NormalMesh = Own.IsNull() ? Thing->Mesh : Own;
	A->AlternateMesh = Own.IsNull() ? Thing->SecondMesh : Arena->FindPropMesh(Type, 1);
	A->Size = Thing->Size;
	A->GetProp()->Size = FMath::RoundToInt32(Thing->Size * 0x1000);
	A->GetProp()->bUnlit = Thing->bUnlit;
	A->FinishSpawning(FTransform::Identity);
	return A;
}

void ASD2SceneThingActor::SyncModel()
{
	Mesh->SetRelativeScale3D(FVector(Size));
}

void ASD2SceneThingActor::SceneFrame(bool bCut)
{
	FSD2SceneProp& P = *GetProp();
	P.Flags = P.bSeen ? P.Flags | SD2Flags::Solid : P.Flags & ~SD2Flags::Solid;
	EndGameFrame();
	if (bCut)
	{
		CutPresentation();
	}
}

// ------------------------------------------------------------------------------------------------------------------- the scene

ASD2SceneGameMode::ASD2SceneGameMode()
{
	DefaultPawnClass = nullptr;
	PlayerControllerClass = ASD2PlayerController::StaticClass();
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
}

void ASD2SceneGameMode::StartPlay()
{
	Super::StartPlay();
	if (USD2PadSubsystem* Players = USD2PadSubsystem::Get(this))
	{
		Players->JoinPlayers();
	}
	Season = GetGameInstance() ? GetGameInstance()->GetSubsystem<USD2SeasonSubsystem>() : nullptr;
	Look = USD2StoryData::Get();
	if (!Season || !Look || !Season->Open() || !Cast.TakeFrom(Season->GetRules()))
	{
		UE_LOG(LogTemp, Error, TEXT("SD2: the season has no scene to show"));
		bOver = true;
		return;
	}
	BuildStage();
	MakePeople();
	MakeThings();
	MakeView();

	FSD2Fighter* Men[FSD2SceneCast::NumPeople] = {};
	for (int32 i = 0; i < People.Num(); ++i)
	{
		Men[i] = People[i] ? &People[i]->Fighter : nullptr;
	}
	TArray<FSD2SceneProp*> Props;
	for (ASD2SceneThingActor* T : Things)
	{
		Props.Add(T ? T->GetProp() : nullptr);
	}
	Play = MakeUnique<FSD2ScenePlay>(Cast, *Look, Men, Props, Cast.bInTheRing ? &Ring->Sim : nullptr);
	Pad = PadThatAnswers();
	if (Screen)
	{
		Screen->Show(Look, &Play->Box, Pad);
	}
	for (int32 i = 0; i < FSD2SceneCast::NumParts; ++i)
	{
		if (const FSD2SceneSound* Sound = Look->Sounds.Find(Cast.Says[i]))
		{
			Cast.WaveOf(*Sound).LoadSynchronous();                     // (behind the curtain)
		}
	}
	bOver = !Play->HasParts();
	Gate.Close();
	FSD2SceneGate::Prestream(*GetWorld());
}

void ASD2SceneGameMode::BuildStage()
{
	// 800cb024: the arena of the show, or one of the scene's own; the mat is always the show's
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	const FSD2ShowKind* Show = Season->GetRules().GetShow();
	const int32 Home = Show ? Show->Arena : 0;
	ArenaData = !Cast.Staging->Arena.IsNull() ? Cast.Staging->Arena.LoadSynchronous() : Catalog ? Catalog->LoadArena(Home) : nullptr;
	Cast.bInTheRing = !ArenaData || ArenaData->bHasRing;

	UWorld& World = *GetWorld();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FSD2MatchRules Rules;
	Arena = ArenaData ? ArenaData->MakeArena(Rules) : FSD2Arena::Default();
	FSD2Prop::ExtraItemTypes().Reset();
	Ring = World.SpawnActor<ASD2Ring>(ASD2Ring::StaticClass(), FTransform::Identity, Params);
	Ring->BelongTo(ArenaData, Show ? Show->Mat : 0);
	if (!ArenaData)
	{
		return;
	}
	for (const FSD2ArenaItemType& T : ArenaData->ItemTypes)
	{
		FSD2Prop::ExtraItemTypes().Add(T.Type, T);
	}
	for (ASD2ArenaThingActor* A : ASD2ArenaThingActor::SpawnAll(&World, ArenaData, &Arena, Rules))
	{
		StageThings.Add(A);
	}
	StageObjects = ASD2StageObjectsActor::SpawnForStage(&World, ArenaData, false);
	if (StageObjects)
	{
		StageObjects->GetObjects()->Arena = &Arena;
		StageObjects->GetObjects()->Rng = &Season->Rng;
		StageObjects->GetObjects()->Begin();
	}
	Venue = ASD2Venue::Build(World, ArenaData, Home, USD2ArenaCatalog::Get()->IsUnlocked(), false, false, &Ring->Sim);
	if (Cast.Staging->bCell)
	{
		// the Hell in a Cell stands around the ring as its match has it
		const FSD2SeasonMatchKind* Kind = Season->GetData()->Matches.FindByPredicate([](const FSD2SeasonMatchKind& K)
		{
			const USD2MatchTypeData* Type = K.Match.LoadSynchronous();
			return Type && Type->FindFeature<USD2CellFeature>();
		});
		if (Kind)
		{
			ASD2CellActor::SpawnForMatch(&World, *Kind->Match->FindFeature<USD2CellFeature>());
		}
	}
	UE_LOG(LogTemp, Display, TEXT("SD2SCENE %s in %s, %d things there"), *Season->Scene.Scene.ToString(), *ArenaData->GetName(), StageThings.Num());
}

void ASD2SceneGameMode::MakePeople()
{
	if (!FSD2MotionLibrary::Get().SetStory(Cast.Staging->Motions.LoadSynchronous()))
	{
		UE_LOG(LogTemp, Error, TEXT("SD2: %s has no motions"), *Season->Scene.Scene.ToString());
	}
	FSD2MotionLibrary::Get().SetBank(ESD2MotionBank::Story);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	People.SetNum(FSD2SceneCast::NumPeople);
	for (int32 i = 0; i < FSD2SceneCast::NumPeople; ++i)
	{
		const USD2WrestlerData* Who = Cast.People[i];
		const FSD2Costume* Costume = Who ? Who->FindCostume(false) : nullptr;
		if (!Costume)
		{
			continue;
		}
		ASD2Wrestler* W = GetWorld()->SpawnActor<ASD2Wrestler>(ASD2Wrestler::StaticClass(), FTransform::Identity, Params);
		W->MeshYawOffset = MeshYawOffset;
		W->bDrivenByMatch = true;
		W->TickAfter(this);
		W->Setup(const_cast<USD2WrestlerData*>(Who), FIntVector::ZeroValue, 0, i, false);
		FSD2ScenePlay::Enter(W->Fighter, *Who, *Costume);
		W->Fighter.Arena = &Arena;
		W->Fighter.Ring = &Ring->Sim;
		W->Fighter.SharedRng = &Season->Rng;
		People[i] = W;
	}

	// the crowd holds up their signs, as in a match
	TArray<FSD2MatchEntrant> Entrants;
	for (const TObjectPtr<const USD2WrestlerData>& Who : Cast.People)
	{
		Entrants.AddDefaulted_GetRef().Wrestler = const_cast<USD2WrestlerData*>(Who.Get());
	}
	CrowdSigns.ArenaIsBuilt(ArenaData, Entrants);
	for (int32 i = 0; i < FSD2SceneCast::NumPeople; ++i)
	{
		CrowdSigns.ManIsHere(i, Cast.People[i]);
	}
	if (Venue)
	{
		CrowdSigns.Show(*Venue);
	}
}

void ASD2SceneGameMode::MakeThings()
{
	for (const FSD2SceneItem& Item : Cast.Staging->Items)
	{
		// a thing the arena has a kind of its own of, or one of several by chance (800a511c)
		int32 Type = INDEX_NONE;
		if (People.IsValidIndex(Item.Person) && People[Item.Person] && Item.Things.Num() > 0)
		{
			const int32* Own = Item.bTheArenas && ArenaData ? Item.Things.FindByPredicate([this](int32 T) { return !ArenaData->FindPropMesh(T).IsNull(); }) : nullptr;
			Type = Own ? *Own : Item.Things[Item.bTheArenas ? 0 : FMath::RandHelper(Item.Things.Num())];
		}
		Things.Add(Type == INDEX_NONE ? nullptr : ASD2SceneThingActor::Spawn(*GetWorld(), *Look, ArenaData, Type));
	}
}

void ASD2SceneGameMode::MakeView()
{
	UWorld& World = *GetWorld();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SceneCamera = World.SpawnActor<ASD2MatchCamera>(ASD2MatchCamera::StaticClass(), FTransform::Identity, Params);
	for (FConstPlayerControllerIterator It = World.GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get())
		{
			PC->bAutoManageActiveCameraTarget = false;
			PC->SetViewTarget(SceneCamera);
		}
	}
	if (UMaterialInterface* Through = Look->Picture.LoadSynchronous())
	{
		FSD2SceneGate::Precompile(Through);
		Picture = UMaterialInstanceDynamic::Create(Through, this);
		Picture->SetVectorParameterValue(TEXT("Grey"), FLinearColor(Look->Grey.R, Look->Grey.G, Look->Grey.B, Cast.Staging->bBlackAndWhite ? 1.0f : 0.0f));
		Picture->SetVectorParameterValue(TEXT("Behind"), Look->Behind.ReinterpretAsLinear());
		SceneCamera->AddToPicture(Picture);
	}
	if (APlayerController* PC = World.GetFirstPlayerController())
	{
		Screen = CreateWidget<USD2SceneWidget>(PC, USD2SceneWidget::StaticClass());
		Screen->AddToViewport(10);
	}
}

int32 ASD2SceneGameMode::PadThatAnswers() const
{
	// 800cb0d8: somebody no player plays with is answered for by the first one
	const int32 Who = Season->Scene.People[FMath::Clamp(Cast.Staging->Asks, 0, FSD2SceneCast::NumPeople - 1)];
	const int32 Player = Season->State.IsPlayers(Who) ? TConstArrayView<int32>(Season->State.Players).Find(Who) : INDEX_NONE;
	return FMath::Max(Player, 0);
}

// ------------------------------------------------------------------------------------------------------------------- a tick

bool ASD2SceneGameMode::Step(uint16 Pressed)
{
	if (!Play->Tick(Pressed))
	{
		return false;
	}
	Ring->GameFrame();
	if (StageObjects)
	{
		StageObjects->GameFrame({});
		StageObjects->GetObjects()->LateStep();
		StageObjects->EndGameFrame();
	}
	for (ASD2PropActor* A : StageThings)
	{
		A->EndGameFrame();
	}
	for (int32 i = 0; i < People.Num(); ++i)
	{
		if (ASD2Wrestler* W = People[i])
		{
			uint32& Flags = W->Fighter.Flags;
			Flags = Play->IsSeen(i) ? Flags | SD2Flags::Solid : Flags & ~SD2Flags::Solid;
			if (Play->bCut)
			{
				W->CutNextFrame();
			}
			W->EndGameFrame();
		}
	}
	for (ASD2SceneThingActor* T : Things)
	{
		if (T)
		{
			T->SceneFrame(Play->bCut);
		}
	}
	SceneCamera->Show(Play->View, Play->bCut);
	ShowWipes();
	Hear();
	if (Screen)
	{
		Screen->GameFrame();
	}
	if (Venue)
	{
		Venue->GameFrame(Screen);
	}
	return true;
}

void ASD2SceneGameMode::ShowWipes()
{
	FLinearColor Scale[NumSteps], Offset[NumSteps];
	for (int32 i = 0; i < NumSteps; ++i)
	{
		Scale[i] = FLinearColor::White;
		Offset[i] = FLinearColor(0, 0, 0, 0);
	}
	FLinearColor Window(0, 0, 1, 1);
	TOptional<FLinearColor> Light;
	int32 Used = 0;
	for (const FSD2ScenePlay::FWipe& W : Play->Wipes)
	{
		const FSD2SceneWipeLook* L = Look->Wipes.Find(W.Kind);
		if (!L)
		{
			continue;
		}
		for (const FSD2SceneWipeLayer& Layer : L->Layers)
		{
			const TOptional<FLinearColor> C = Layer.Colour.At(W.Clock);
			if (!C || Used == NumSteps)
			{
				continue;
			}
			const bool bHalf = Layer.Blend == ESD2SceneBlend::Average;
			Scale[Used] = FLinearColor::White * (bHalf ? 0.5f : 1.0f);
			Offset[Used++] = *C * (bHalf ? 0.5f : Layer.Blend == ESD2SceneBlend::Add ? 1.0f : -1.0f);
		}
		if (L->bWindow)
		{
			const float A = FMath::Min(1.0f, float(W.Clock + 1) / L->WindowTakes);
			const FVector2D From = L->WindowFrom * (1.0 - A), To = FMath::Lerp(L->WindowFrom, FVector2D(1.0, 1.0), A);
			Window = FLinearColor(From.X, From.Y, To.X, To.Y);
		}
		if (L->bLight)
		{
			Light = L->Light.At(W.Clock);
		}
	}
	if (Picture)
	{
		for (int32 i = 0; i < NumSteps; ++i)
		{
			Picture->SetVectorParameterValue(*FString::Printf(TEXT("Scale%d"), i), Scale[i]);
			Picture->SetVectorParameterValue(*FString::Printf(TEXT("Offset%d"), i), Offset[i]);
		}
		Picture->SetVectorParameterValue(TEXT("Window"), Window);
	}
	if (Venue)
	{
		Venue->OtherAmbient = Light;
	}
}

void ASD2SceneGameMode::Hear()
{
	const FSD2SceneCues& Cues = Play->Cues;
	for (const FName Name : Cues.Says)
	{
		const FSD2SceneSound* Sound = Look->Sounds.Find(Name);
		USoundBase* Wave = Sound ? Cast.WaveOf(*Sound).LoadSynchronous() : nullptr;
		if (Wave && Sound->bVoice)
		{
			Voice = UGameplayStatics::SpawnSound2D(this, Wave, Sound->Volume);
		}
		else if (Wave)
		{
			PlaySong(Wave, Sound->Volume);
			bSongHasBegun = true;
		}
	}
	if (Cues.Music && Music)
	{
		Music->SetVolumeMultiplier(FMath::Max(*Cues.Music, UE_KINDA_SMALL_NUMBER));      // (0 could stop it for good)
	}
	const int32 Option = USD2GameData::GetOptions().EffectsVolume;
	const float Louder = bSongHasBegun && Look->Louder.IsValidIndex(Option) ? FMath::Sqrt(Look->Louder[Option]) : 1.0f;
	for (const FSD2SoundCue& Cue : Cues.Sounds)
	{
		USD2SoundSubsystem::PlayIn(this, Cue.Sound, FMath::RoundToInt32(Cue.Volume * Louder));
	}
	if (Cues.bFades && Music)
	{
		Music->OnAudioFinished.RemoveDynamic(this, &ASD2SceneGameMode::OnSongEnds);
		Music->FadeOut(Look->FadeSeconds, 0.0f);
	}
}

void ASD2SceneGameMode::PlaySong(USoundBase* Song, float Volume)
{
	if (Music)
	{
		Music->OnAudioFinished.RemoveDynamic(this, &ASD2SceneGameMode::OnSongEnds);
		Music->Stop();
	}
	Music = UGameplayStatics::SpawnSound2D(this, Song, Volume, 1.0f, 0.0f, nullptr, false, false);
	if (Music)
	{
		Music->OnAudioFinished.AddDynamic(this, &ASD2SceneGameMode::OnSongEnds);
	}
}

void ASD2SceneGameMode::OnSongEnds()
{
	// every song goes round and round, also one that is no loop by itself
	if (Music && !bOver)
	{
		Music->Play();
	}
}

void ASD2SceneGameMode::Present(float Alpha)
{
	SceneCamera->Present(Alpha);
	Ring->Present(Alpha);
	if (StageObjects)
	{
		StageObjects->Present(Alpha);
	}
	for (ASD2PropActor* A : StageThings)
	{
		A->Present(Alpha);
	}
	for (ASD2Wrestler* W : People)
	{
		if (W)
		{
			W->Present(Alpha);
		}
	}
	for (ASD2SceneThingActor* T : Things)
	{
		if (T)
		{
			T->Present(Alpha);
		}
	}
}

// ------------------------------------------------------------------------------------------------------------------- the clock

void ASD2SceneGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Gate.Frame();
	if (bOver)
	{
		Finish();
		return;
	}
	USD2PadSubsystem* Players = USD2PadSubsystem::Get(this);
	if (bCurtain)
	{
		// black until the stage can be shown: its first picture is the first tick's
		CurtainTime += DeltaSeconds;
		if (CurtainTime == DeltaSeconds)
		{
			Step(0);
			Present(1.0f);
		}
		if (Players)
		{
			Players->Forget();
		}
		if (Gate.IsOpen() || CurtainTime > LongestCurtain)
		{
			UE_LOG(LogTemp, Display, TEXT("SD2SCENE shown after %.2f s of black"), CurtainTime);
			bCurtain = false;
			Screen ? void(Screen->Curtain = 0.0f) : void();
		}
		return;
	}
	const bool bPaused = bPauseWhenUnfocused && !FApp::IsUnattended() && !FApp::HasFocus();
	if (USD2SoundSubsystem* Sounds = GetWorld()->GetSubsystem<USD2SoundSubsystem>())
	{
		Sounds->SetPaused(bPaused);
	}
	for (UAudioComponent* A : { Music.Get(), Voice.Get() })
	{
		if (IsValid(A))
		{
			A->SetPaused(bPaused);
		}
	}
	if (bPaused || bHeld)
	{
		return;
	}
	Accumulator = FMath::Min(Accumulator + FMath::Min(DeltaSeconds, MaxFrameSeconds), 3.0f * StepSeconds);
	while (Accumulator >= StepSeconds && !bOver)
	{
		Accumulator -= StepSeconds;
		Pads.Poll(Players);
		bOver = !Step(Pads.GetPressed(Pad));
	}
	Present(Accumulator / StepSeconds);
	if (bOver && Screen)
	{
		Screen->Curtain = 1.0f;
	}
}

void ASD2SceneGameMode::DebugStep(int32 Ticks, int32 Pressed)
{
	for (int32 i = 0; i < Ticks && Play && !bOver; ++i)
	{
		bOver = !Step(i == 0 ? uint16(Pressed) : 0);
	}
	Present(1.0f);
}

void ASD2SceneGameMode::Finish()
{
	// (a frame later: the last picture is black)
	if (bLeft)
	{
		return;
	}
	bLeft = true;
	if (Screen)
	{
		Screen->Show(Look, nullptr, 0);
		Screen->Curtain = 1.0f;
	}
	if (Season && Season->IsOpen())
	{
		UE_LOG(LogTemp, Display, TEXT("SD2SCENE %s is over, answer %d"), *Season->Scene.Scene.ToString(), Play ? Play->GetAnswer() : 0);
		Season->SceneIsOver(*this, Play ? Play->GetAnswer() : 0);
	}
}

void ASD2SceneGameMode::EndPlay(const EEndPlayReason::Type Why)
{
	if (Screen)
	{
		Screen->Show(nullptr, nullptr, 0);
	}
	Play.Reset();
	FSD2MotionLibrary::Get().SetBank(ESD2MotionBank::Match);
	Super::EndPlay(Why);
}

FString ASD2SceneGameMode::GetDebugState() const
{
	if (!Play)
	{
		return TEXT("no scene");
	}
	const FSD2SceneBox& B = Play->Box;
	return FString::Printf(TEXT("%s%s part %d tick %d of %d box %d%s lines %d chosen %d answer %d camera %d song %s"), bCurtain ? TEXT("curtain ") : bOver ? TEXT("over ") : TEXT(""),
		Season ? *Season->Scene.Scene.ToString() : TEXT("-"), Play->Part, Play->Clock, Play->Ticks, int32(B.State), B.bAsks ? TEXT(" asks") : TEXT(""), B.NumLines, B.Chosen, Play->GetAnswer(), Play->Camera,
		Music && Music->IsPlaying() ? *GetNameSafe(Music->Sound) : TEXT("-"));
}
