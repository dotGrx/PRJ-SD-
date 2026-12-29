// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
//
// Somebody new in the running match (FUN_80019734): the next opponent of a slobber knocker, the next man of a royal rumble. He takes the
// place, the team and the pad of the one who was there before.

#include "SD2/Match/SD2MatchGameMode.h"
#include "SD2/AI/SD2AIController.h"
#include "SD2/Arena/SD2ArenaData.h"
#include "SD2/Arena/SD2Prop.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2MatchEndData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Match/SD2Arrival.h"
#include "SD2/Wrestler/SD2Wrestler.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

void ASD2Wrestler::ResetCharacter()
{
	for (USkeletalMeshComponent* C : PartComponents)
	{
		if (C)
		{
			C->Rename(nullptr, nullptr, REN_DontCreateRedirectors | REN_NonTransactional);   // (SetupParts names the new ones PartN)
			C->DestroyComponent();
		}
	}
	PartComponents.Reset();
	PartMeshes.Reset();
	for (int32 k = 0; k < 4; ++k)
	{
		ShownPart[k] = -1;
	}
	SeenPartChanges = -1;
	Hair = FSD2HairSim();
}

void ASD2MatchGameMode::BringIn(int32 Slot, const USD2WrestlerData* Who, const FSD2Arrival& Arrival, int32 StartSpecials, int32 MaxSpecials)
{
	ASD2Wrestler* W = WrestlerInSlot(Slot);
	if (!W || !Who)
	{
		return;
	}
	FSD2Fighter& F = W->Fighter;
	Entrants[Slot].Wrestler = const_cast<USD2WrestlerData*>(Who);

	// the one who goes: nobody plays him any more, what he has in his hands falls
	for (int32 i = CpuControllers.Num() - 1; i >= 0; --i)
	{
		ASD2AIController* Cpu = CpuControllers[i];
		if (IsValid(Cpu) && Cpu->GetWrestler() == W)
		{
			Cpu->Destroy();
			CpuControllers.RemoveAt(i);
		}
	}
	F.Unlink();
	for (FSD2Prop* L : PropLogic)
	{
		for (FSD2Fighter** Man : { &L->Carrier, &L->Holder, &L->Occupant })
		{
			*Man = *Man == &F ? nullptr : *Man;
		}
	}
	const FSD2Fighter Before = F;
	W->ResetCharacter();

	// the one who comes: everything about him is new (FUN_8001611C), but the team stays the place's
	const FSD2AisleEnd From = ArenaData ? ArenaData->AisleEnd : FSD2AisleEnd();
	W->Setup(Who, FIntVector(From.X, 0, From.Z), From.GetFacing(), Slot);
	F.Team = Before.Team;
	WireWrestler(*W);
	CrowdSigns.ManIsHere(Slot, Who);
	ShowSigns();
	GivePad(F, false);                                           // the place's pad number, but the computer plays him (W+0x480, 0x481 = 0)
	F.TargetFirstEnemy();
	Arrival.BringIn(F, From, StartSpecials, MaxSpecials, Before);
	for (ASD2Wrestler* X : SpawnedWrestlers)
	{
		X->Fighter.ResolveTarget();                              // (whoever went for the old man goes for the new one)
	}
	for (ASD2Wrestler* X : SpawnedWrestlers)
	{
		X->Opponent = X->Fighter.Opponent ? WrestlerInSlot(X->Fighter.Opponent->Index) : nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ASD2AIController* Cpu = GetWorld()->SpawnActor<ASD2AIController>(ASD2AIController::StaticClass(), FTransform::Identity, Params))
	{
		Cpu->SetupCpu(F, W, &AiShared, CpuDifficulty);
		CpuControllers.Add(Cpu);
	}
	W->SetActorHiddenInGame(true);                               // until his first turn: SD2 has drawn this frame already
	W->CutNextFrame();

	// his music in place of the match's (FUN_8002B104('WRES', CHAR +0x255)), which starts anew when his has ended. (SD2 silences every
	// voice too: the CD load that follows would leave them hanging. The crowd sets the volume of its own again with its next tick.)
	MusicRest = 0;
	if (GameMusic)
	{
		GameMusic->Stop();
	}
	if (EntrantMusic)
	{
		EntrantMusic->Stop();
		EntrantMusic = nullptr;
	}
	if (USoundBase* Track = Who->VictoryTheme.LoadSynchronous())
	{
		EntrantMusic = UGameplayStatics::SpawnSound2D(this, Track, MusicVolume);
	}
	UE_LOG(LogTemp, Display, TEXT("SD2: %s comes in on place %d, team %d, pad %d, clock %d"), *Who->GetName(), Slot, F.TeamId(), F.PadIndex, Referee.Clock);
}

void ASD2MatchGameMode::LoadAhead(const USD2WrestlerData* Who)
{
	TArray<FSoftObjectPath> Assets;
	if (Who)
	{
		Who->GetMatchAssets(Assets);
	}
	NextManLoad = Assets.Num() > 0 ? UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Assets), FStreamableDelegate(), FStreamableManager::DefaultAsyncLoadPriority,
		false, false, TEXT("SD2NextMan")) : nullptr;
}

void ASD2MatchGameMode::FadeMusic(int32 StaysOff)
{
	// FUN_8002B488: whatever plays, it is one stream; the match loop finds it silent some frames after that
	const USD2MatchEndData* Data = USD2GameData::GetMatchEnd();
	for (UAudioComponent* C : { GameMusic.Get(), VictoryMusic.Get(), EntrantMusic.Get() })
	{
		if (C)
		{
			C->FadeOut(Data ? Data->MusicFadeOut : 0.0f, 0.0f);
		}
	}
	MusicRest = StaysOff;
}
