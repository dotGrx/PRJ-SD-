// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Arena/SD2StageObjects.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2ItemData.h"
#include "SD2/Match/SD2MatchRules.h"
#include "SD2/Data/SD2SoundData.h"
#include "SD2/Data/SD2StateMotions.h"
#include "SD2/Arena/SD2ArenaData.h"
#include "SD2/Arena/SD2ModelLight.h"
#include "SD2/Effects/SD2Effects.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Wrestler/SD2Locomotion.h"
#include "SD2/Core/SD2Math.h"
#include "SD2/Wrestler/SD2Wrestler.h"
#include "SD2/Match/SD2MatchGameMode.h"
#include "SD2/Arena/SD2Venue.h"
#include "SD2/Arena/SD2Arena.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"
#include "Components/PointLightComponent.h"
#include "NiagaraComponent.h"
#include "Materials/MaterialInterface.h"
#include "Kismet/KismetMathLibrary.h"
#include "Algo/Count.h"

// ------------------------------------------------------------------------------------------ stage objects

FSD2StageObjects::FSD2StageObjects()
{
	Flags = BaseFlags = SD2Flags::Solid | SD2Flags::NoCollide;
	Runner.Id = -2;                                              // not a thing: nobody finds it, nobody picks it up
}

bool FSD2StageObjects::CrashAt(const FSD2Fighter& W, int32 OX, int32 OZ, int32 Angle, int32 Range)
{
	// FUN_8002F504: 0x298 at frame 1, (facing - angle) within +-799 (FUN_80027504), the body's centre within Range of (x, z)
	const USD2StateMotions& Mo = SD2::Motions();
	if (W.Runner.Id != Mo.Run.HitsAWall || W.Runner.Frame != 1)
	{
		return false;
	}
	const int32 D = ((W.Loco.Facing - Angle + 0x800) & 0xFFF) - 0x800;
	if ((uint32)(D + 799) >= 0x63F)
	{
		return false;
	}
	const FVector C = W.BodyCentre();
	return SD2::Dist(OX, OZ, FMath::RoundToInt32(C.X), FMath::RoundToInt32(C.Z)) < Range;
}

FSD2Fighter* FSD2StageObjects::CrashInto(const TArray<FSD2Fighter*>& Fighters, const FSD2ArenaStageObject& O)
{
	FSD2Fighter* const* Found = Fighters.FindByPredicate([&](const FSD2Fighter* W) { return W && CrashAt(*W, O.X, O.Z, O.Facing, O.Range); });
	return Found ? *Found : nullptr;
}

void FSD2StageObjects::Begin()
{
	State.Reset();
	State.SetNum(Objects.Num());
	for (int32 i = 0; i < Objects.Num(); ++i)
	{
		// FUN_80032768: a number for the first wait (+0x34), for a wall too, which never looks at it; the traffic throws it away and draws
		// its own. FUN_80030940: a fan draws one it never looks at either
		const FSD2ArenaStageObject& O = Objects[i];
		if (O.Kind == ESD2StageObjectKind::Wall || O.Kind == ESD2StageObjectKind::Traffic || O.Kind == ESD2StageObjectKind::Fan)
		{
			RandByte();
		}
		if (O.Kind == ESD2StageObjectKind::Steam || O.Kind == ESD2StageObjectKind::Traffic)
		{
			State[i].Timer = Wait(O.First);
		}
	}
}

int32 FSD2StageObjects::NumIdleContacts() const
{
	return Algo::CountIf(Objects, [](const FSD2ArenaStageObject& O) { return O.Kind == ESD2StageObjectKind::Fan; });
}

void FSD2StageObjects::GameFrame(const TArray<FSD2Fighter*>& Fighters)
{
	TakeArena(Fighters);
	Men = Fighters;
}

void FSD2StageObjects::LateStep()
{
	TickObjects(Men);
	ClimbOut(Men);
}

void FSD2StageObjects::TickObjects(const TArray<FSD2Fighter*>& Fighters)
{
	if (State.Num() != Objects.Num())
	{
		Begin();
	}
	++FrameCount;
	ActiveWrestlers = 0;
	for (const FSD2Fighter* W : Fighters)
	{
		ActiveWrestlers += W ? 1 : 0;
	}
	Lights.Reset();
	Water.Reset();
	Water.SetNum(Objects.Num());
	for (int32 i = 0; i < Objects.Num(); ++i)
	{
		const FSD2ArenaStageObject& O = Objects[i];
		switch (O.Kind)
		{
		case ESD2StageObjectKind::Wall:
			if (!bLeaving)
			{
				TickWall(O, Fighters);
			}
			break;
		case ESD2StageObjectKind::WeakWall:
			// FUN_80033510: a crash there breaks the wall once in a match (DAT_80080E4C)
			if (!bWallBroken && CrashInto(Fighters, O))
			{
				bWallBroken = true;
				if (WallBroken) WallBroken();
				Sound(O.Sound);
			}
			break;
		case ESD2StageObjectKind::Steam:
		case ESD2StageObjectKind::Traffic:
			if (!bLeaving && --State[i].Timer < 1)
			{
				Comes(i);
			}
			break;
		case ESD2StageObjectKind::Oven:
			TickOven(i, Fighters);
			break;
		case ESD2StageObjectKind::Fountain:
			TickFountain(i, Fighters);
			break;
		case ESD2StageObjectKind::Shower:
			TickShower(i);
			break;
		default:
			break;
		}
	}
}

void FSD2StageObjects::Comes(int32 Index)
{
	const FSD2ArenaStageObject& O = Objects[Index];
	if (O.Kind == ESD2StageObjectKind::Traffic)
	{
		State[Index].Timer = Wait(O.Then);
		const int32 Car = OneOf(O.Items);
		if (SendVehicle) SendVehicle(Car, FVector(O.X, O.Y, O.Z), O.Slot);
		return;
	}
	// FUN_80032324(pos, angle + 0x800, set): its sound, a turn (x (RAND - 0x80) * 4, y angle + 0x800), then three numbers for each puff
	Sound(O.Sound);
	const int32 Pitch = (RandByte() - 0x80) * 4;
	SkipNumbers(3 * O.Amount);
	if (StartEffect) StartEffect(Index, Pitch, (O.Facing + 0x800) & 0xFFF);
	State[Index].Timer = Wait(O.Then);
}

int32 FSD2StageObjects::OneOf(const TArray<int32>& Items)
{
	return Items.Num() > 1 ? Items[RandByte() % Items.Num()] : Items.Num() > 0 ? Items[0] : 0;
}

void FSD2StageObjects::TickWall(const FSD2ArenaStageObject& O, const TArray<FSD2Fighter*>& Fighters)
{
	// FUN_80032888: what would come off it is drawn in every frame, whether somebody crashes into it or not
	const int32 Item = OneOf(O.Items);
	for (const FSD2Fighter* W : Fighters)
	{
		if (!W || !CrashAt(*W, O.X, O.Z, O.Facing, O.Range))
		{
			continue;
		}
		Sound(O.Sound);
		if (O.bNextMusic)
		{
			if (NextMusic) NextMusic();
		}
		else if (O.Slot >= 0)
		{
			if (BreakSlot) BreakSlot(O.Slot);
		}
		else if (O.Items.Num() > 0 && SpawnItem)
		{
			SpawnItem(Item, FVector(O.X, O.Y, O.Z));
		}
	}
}

void FSD2StageObjects::TickOven(int32 Index, const TArray<FSD2Fighter*>& Fighters)
{
	// FUN_8003308C: a crash makes its flames (FUN_80030A98), a point light on the wrestlers' list for its frames (FUN_8001D644), in one of its
	// colours each, and in one of them bursts of sparks (FUN_8002CDA4). The others set off flashes all over the range (FUN_8002C2A8)
	const FSD2ArenaStageObject& O = Objects[Index];
	FState& S = State[Index];
	const FVector At(O.X, O.Y, O.Z);
	for (const FSD2Fighter* W : Fighters)
	{
		if (W && CrashAt(*W, O.X, O.Z, O.Facing, O.Range))
		{
			Sound(O.Sound);
			S.Timer = O.Frames;
			if (StartEffect) StartEffect(Index, 0, 0);
			if (O.Flashes.Frames > 0 && RandByte() % FMath::Max(1, O.Flashes.FailsOneIn) != 0)
			{
				S.Flashing = 1;
				Sound(O.Flashes.Sound);
				if (StartFlashes) StartFlashes(Index);
			}
		}
	}
	if (S.Timer > 0)
	{
		--S.Timer;
		const int32 Colour = RandByte();
		if (O.Light.Num() > 0)
		{
			Lights.Add({ At, O.Light[Colour % O.Light.Num()] });
		}
		if (O.SparksEvery > 0 && S.Timer % O.SparksEvery == O.SparksEvery - 1)
		{
			const int32 Most = FSD2CombatData::Get().Tuning.Sparks.Most;
			SkipNumbers(4 * Most);
			if (OnSparks) OnSparks(At + FVector(O.SparksAt), Most);
		}
	}
	if (S.Flashing > 0)
	{
		// where the next one would be: two numbers; one that is seen needs a size and a colour as well
		const bool bSeen = S.Flashing <= O.Flashes.WildFrames || S.Flashing % 2 == 0;
		SkipNumbers(bSeen ? 4 : 2);
		S.Flashing = S.Flashing < O.Flashes.Frames ? S.Flashing + 1 : 0;
	}
}

void FSD2StageObjects::TickFountain(int32 Index, const TArray<FSD2Fighter*>& Fighters)
{
	// FUN_80030808: it runs low while someone is near, and rests before it changes; high up it also rests now and then
	const FSD2ArenaStageObject& O = Objects[Index];
	FState& S = State[Index];
	const int16 Count = (int16)(++S.Timer);
	const int32 Clock = Referee ? Referee->Clock : FrameCount;
	if ((ActiveWrestlers > 2 && Clock % FMath::Max(1, O.EveryInACrowd) != 0) || Count < 0)
	{
		return;
	}
	if (!S.bLow && (Count & 0x1F) == 0x1F && (RandByte() & 3) == 0)
	{
		S.Timer = -O.Frames;
		return;
	}
	const bool bNear = Fighters.ContainsByPredicate([&](const FSD2Fighter* W)
	{
		return W && SD2::Dist3(FVector(O.X, O.Y, O.Z), FVector(W->Loco.X, W->AnchorY, W->Loco.Z)) < O.Range;
	});
	if (bNear != S.bLow && Count > O.Frames)
	{
		S.Timer = -O.Frames;
		S.bLow = bNear;
		return;
	}
	// FUN_800306EC: the drops round the spout, two numbers each that it throws away and three for each of its streaks
	Water[Index].Drops = O.Amount;
	Water[Index].Up = S.bLow ? O.Low : O.High;
	SkipNumbers(O.Amount * (2 + 3 * O.Streaks));
}

void FSD2StageObjects::TickShower(int32 Index)
{
	// FUN_8002FF58: the second half of a frame's drops comes out of the second head
	const FSD2ArenaStageObject& O = Objects[Index];
	const int32 N = ActiveWrestlers > 2 ? O.AmountInACrowd : O.Amount;
	Water[Index].Drops = N;
	for (int32 k = 0; k < N; ++k)
	{
		const int32 R0 = RandByte(), R1 = RandByte(), R2 = RandByte();
		const int32 A = RandByte(), B = RandByte(), C = RandByte();
		SkipNumbers(3 * (O.Streaks - 1));                        // its other streaks
		FDrop& D = Spray.AddDefaulted_GetRef();
		D.Of = Index;
		D.At = FIntVector(O.X + ((R0 - 0x80) >> 5) + (k >= (N >> 1) ? O.SecondHead : 0) + A - 0x80, O.Y - (R2 >> 2) + ((B - 0x80) >> 1),
			O.Z + ((R1 - 0xE6) >> 6) + C - 0x80);
		D.VX = (R0 - 0x80) * 0x40;
		D.VZ = (R1 - 0xE6) * 0x40;
	}
}

void FSD2StageObjects::ClimbOut(const TArray<FSD2Fighter*>& Fighters) const
{
	// FUN_80033734: a man on the lower level with a wall result in one of the ways up
	const USD2StateMotions& Mo = SD2::Motions();
	for (FSD2Fighter* W : Fighters)
	{
		if (!W || W->WallId == 0 || W->Location != SD2Location::Pit || !HasPit())
		{
			continue;
		}
		const FVector C = W->BodyCentre();
		const FSD2ClimbRegion* Way = Arena->Lower->WaysUp.FindByPredicate([&C](const FSD2ClimbRegion& R) { return R.Contains(C.X, C.Z); });
		const int32 M = W->Runner.Id;
		if (Way && (M == Mo.Carry.Runs || M == Mo.Run.Runs))
		{
			W->StartPlain(M == Mo.Carry.Runs ? Mo.Carry.IntoTheRing : Mo.Backstage.ClimbsUp);
			W->Loco.Facing = (int16)(Way->Facing & 0xFFF);
		}
	}
}

void FSD2StageObjects::SkipNumbers(int32 Count)
{
	for (int32 i = 0; i < Count; ++i)
	{
		RandByte();
	}
}

void FSD2StageObjects::TickSpray(const TArray<FSD2Fighter*>& Fighters)
{
	// FUN_8002FB70: the drops of the showers fall. Higher than half a metre and inside a man, i.e. in a cube round any point of what he can be
	// hit on or hits with in this frame (FUN_8001B730, FUN_8001C6DC), one bursts (FUN_8002F5AC: three numbers for its way, two for each of its
	// streaks). They were made last, so they fall after the men's own last steps
	auto IsInAMan = [&Fighters](const FIntVector& At)
	{
		for (const FSD2Fighter* W : Fighters)
		{
			for (const TArray<FSD2Sphere>* Volumes : { W ? &W->HurtVolumes : nullptr, W ? &W->AttackVolumes : nullptr })
			{
				if (Volumes && Volumes->ContainsByPredicate([&At](const FSD2Sphere& S) { return (FVector(At) - S.Center).GetAbsMax() <= S.Radius; }))
				{
					return true;
				}
			}
		}
		return false;
	};
	Falling = Spray.Num();
	auto S8 = [](int32 V) { return (int32)(int8)(((uint16)V) >> 8); };       // (char)(v >> 8)
	for (int32 k = Spray.Num() - 1; k >= 0; --k)
	{
		FDrop& D = Spray[k];
		const FSD2ArenaStageObject& O = Objects[D.Of];
		D.At.Y += D.Age * 12;
		D.At.X += S8(D.VX);
		D.At.Z += S8(D.VZ);
		D.VX = D.VX * 15 >> 4;
		D.VZ = D.VZ * 15 >> 4;
		bool bGone = ++D.Age >= O.Frames;
		if (!bGone && D.At.Y <= -501 && IsInAMan(D.At))
		{
			bGone = true;
			SkipNumbers(3 + 2 * O.Streaks);
		}
		if (bGone)
		{
			Spray.RemoveAt(k);
		}
	}
}

// ------------------------------------------------------------------------------------------ actors

ASD2ArenaThingActor* ASD2ArenaThingActor::Spawn(UWorld* World, const USD2ArenaData* Arena, const FSD2Arena* Area, const FSD2ArenaPropSetup& Setup)
{
	ASD2ArenaThingActor* A = World->SpawnActorDeferred<ASD2ArenaThingActor>(StaticClass(), FTransform::Identity, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (A)
	{
		A->Arena = Arena;
		A->Area = Area;
		A->Setup = Setup;
		A->PlacementXZ = FIntPoint(Setup.X, Setup.Z);
		A->PlacementFacing = Setup.Facing;
		A->SyncModel();
		A->FinishSpawning(FTransform::Identity);
	}
	return A;
}

ASD2ArenaThingActor* ASD2ArenaThingActor::SpawnFree(UWorld* World, const USD2ArenaData* Arena, const FSD2Arena* Area, int32 Slot)
{
	FSD2ArenaPropSetup Nothing;
	Nothing.Type = -1;
	Nothing.Slot = Slot;
	return Spawn(World, Arena, Area, Nothing);
}

TArray<FSD2ArenaPropSetup> ASD2ArenaThingActor::Placements(const USD2ArenaData& Arena, const FSD2MatchRules& Rules)
{
	TArray<FSD2ArenaPropSetup> Out;
	TSet<int32> Taken;
	auto KeepFree = [&Out](int32 Slot)
	{
		FSD2ArenaPropSetup& Nothing = Out.AddDefaulted_GetRef();
		Nothing.Type = -1;
		Nothing.Slot = Slot;
	};
	bool bFillsUp = false;
	for (const FSD2ArenaPropSetup& S : Arena.PropSetups)
	{
		const FSD2ArenaItemType* T = Arena.FindItemType(S.Type);
		if (!T || (Rules.bTag && T->Rules.bNotInTag) || (Rules.bCage && T->Rules.bNotInACage) || (Rules.bHardcore && T->Rules.bNotInHardcore))
		{
			continue;
		}
		Out.Add(S);
		Taken.Add(S.Slot);
		bFillsUp |= T->Rules.DropsItems.Num() > 0;
	}
	for (const FSD2ArenaStageObject& O : Arena.StageObjects)
	{
		bFillsUp |= O.Kind == ESD2StageObjectKind::Wall && O.Items.Num() > 0;
	}
	// a place nothing has yet is there from the start, so nothing has to be made while the match runs
	for (int32 Slot = 0; bFillsUp && Slot < 4; ++Slot)
	{
		if (!Taken.Contains(Slot))
		{
			KeepFree(Slot);
		}
	}
	for (const FSD2ArenaStageObject& O : Arena.StageObjects)
	{
		if (O.Kind == ESD2StageObjectKind::Traffic)
		{
			KeepFree(O.Slot);
		}
	}
	return Out;
}

TArray<ASD2ArenaThingActor*> ASD2ArenaThingActor::SpawnAll(UWorld* World, const USD2ArenaData* Arena, const FSD2Arena* Area, const FSD2MatchRules& Rules)
{
	TArray<ASD2ArenaThingActor*> Out;
	for (const FSD2ArenaPropSetup& S : Placements(*Arena, Rules))
	{
		if (ASD2ArenaThingActor* A = Spawn(World, Arena, Area, S))
		{
			Out.Add(A);
		}
	}
	return Out;
}

TUniquePtr<FSD2Prop> ASD2ArenaThingActor::MakeLogic() const
{
	return MakePlaced(Setup, Area);
}

TUniquePtr<FSD2Prop> ASD2ArenaThingActor::MakePlaced(const FSD2ArenaPropSetup& Setup, const FSD2Arena* Area)
{
	TUniquePtr<FSD2Prop> L = MakeUnique<FSD2Prop>(Setup.Type);
	L->Arena = Area;
	if (Setup.Type >= 0)
	{
		L->Setup(Setup);
	}
	else
	{
		L->Empty();
		L->Slot = Setup.Slot;
	}
	return L;
}

void ASD2ArenaThingActor::SyncModel()
{
	const int32 Now = Logic ? Logic->Type : Setup.Type;
	if (Now == ModelType || !Arena)
	{
		return;
	}
	ModelType = Now;
	NormalMesh = Arena->FindPropMesh(Now, 0);
	AlternateMesh = Arena->FindPropMesh(Now, 1);
	const USD2ItemData* Known = NormalMesh.IsNull() ? USD2ItemLibrary::FindItem(Now) : nullptr;
	if (Known)
	{
		NormalMesh = Known->Mesh;                                // the arena has no model of its own for it
		AlternateMesh = Known->SecondMesh;
	}
	ShownRecord = -1;
}

ASD2StageObjectsActor::ASD2StageObjectsActor()
{
	PrimaryActorTick.bCanEverTick = true;
}

TUniquePtr<FSD2Prop> ASD2StageObjectsActor::MakeLogic() const
{
	TUniquePtr<FSD2StageObjects> L = MakeUnique<FSD2StageObjects>();
	L->Objects = Data ? Data->StageObjects : TArray<FSD2ArenaStageObject>();
	L->bWallBroken = bWallBroken;
	return L;
}

void ASD2StageObjectsActor::WireLogic()
{
	FSD2StageObjects* L = GetObjects();
	if (!L)
	{
		return;
	}
	if (const ASD2MatchGameMode* GM = Cast<ASD2MatchGameMode>(UGameplayStatics::GetGameMode(this)))
	{
		L->Referee = &GM->Referee;
	}
	TWeakObjectPtr<ASD2StageObjectsActor> Self(this);
	auto Match = [Self]() { return Self.IsValid() ? Cast<ASD2MatchGameMode>(UGameplayStatics::GetGameMode(Self.Get())) : nullptr; };
	L->SpawnItem = [Match](int32 T, const FVector& At)
	{
		ASD2MatchGameMode* GM = Match();
		return GM && GM->MakeThing(T, At);
	};
	L->BreakSlot = [Match](int32 Slot)
	{
		ASD2MatchGameMode* GM = Match();
		if (FSD2Prop* Thing = GM ? GM->ThingInSlot(Slot) : nullptr)
		{
			Thing->Record = 1;
		}
	};
	L->NextMusic = [Match]()
	{
		if (ASD2MatchGameMode* GM = Match())
		{
			UE_LOG(LogTemp, Display, TEXT("SD2STAGE: jukebox -> next GAME track"));
			GM->StageNextMusic();
		}
	};
	L->SendVehicle = [Match](int32 T, const FVector& At, int32 Slot)
	{
		ASD2MatchGameMode* GM = Match();
		return GM && GM->SendCar(T, At, Slot);
	};
	L->WallBroken = [Match]()
	{
		if (ASD2MatchGameMode* GM = Match())
		{
			GM->BreakWall();
		}
	};
	L->StartEffect = [Self](int32 Index, int32 Pitch, int32 Yaw)
	{
		USD2EffectsSubsystem* Effects = Self.IsValid() ? Self->GetWorld()->GetSubsystem<USD2EffectsSubsystem>() : nullptr;
		if (Effects && Self->Data->StageObjects.IsValidIndex(Index))
		{
			const FSD2ArenaStageObject& O = Self->Data->StageObjects[Index];
			const SD2::FFixedMatrix M = SD2::RotMatrixXYZ((int16)Pitch, (int16)Yaw, 0);
			FSD2Mat3 R;
			for (int32 k = 0; k < 9; ++k)
			{
				R.M[k] = M.R[k / 3][k % 3];
			}
			Effects->Play(O.Effect, FVector(O.X, O.Y, O.Z), SD2::PsxTurnToMesh(FSD2Prop::TurnOf(R)));
		}
	};
	L->StartFlashes = [Self](int32 Index)
	{
		USD2EffectsSubsystem* Effects = Self.IsValid() ? Self->GetWorld()->GetSubsystem<USD2EffectsSubsystem>() : nullptr;
		if (Effects && Self->Data->StageObjects.IsValidIndex(Index))
		{
			if (UNiagaraComponent* Before = Self->Flashes.FindRef(Index))
			{
				Before->Deactivate();                                // (they start over; what is seen already goes on)
			}
			const FSD2OvenFlashes& F = Self->Data->StageObjects[Index].Flashes;
			Self->Flashes.Add(Index, Effects->Play(F.Effect, FVector(F.At), FQuat::Identity));
		}
	};
	L->OnSparks = [Self](const FVector& At, int32 Count)
	{
		if (USD2EffectsSubsystem* Effects = Self.IsValid() ? Self->GetWorld()->GetSubsystem<USD2EffectsSubsystem>() : nullptr)
		{
			Effects->Sparks(At, Count);
		}
	};
}

void ASD2StageObjectsActor::BeginPlay()
{
	Super::BeginPlay();
	WireLogic();
	USD2EffectsSubsystem* Effects = GetWorld()->GetSubsystem<USD2EffectsSubsystem>();
	for (const FSD2ArenaStageObject& O : Data ? Data->StageObjects : TArray<FSD2ArenaStageObject>())
	{
		UStaticMeshComponent* Fan = nullptr;
		if (O.Kind == ESD2StageObjectKind::Fan && O.Items.Num() > 0)
		{
			Fan = NewObject<UStaticMeshComponent>(this);
			Fan->SetupAttachment(GetRootComponent());
			Fan->SetStaticMesh(Data->FindPropMesh(O.Items[0]).LoadSynchronous());
			Fan->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Fan->RegisterComponent();
			Fan->SetRelativeLocation(FVector(O.X, -O.Z, SD2::MatY - O.Y) * SD2::UnitToCm);
			USD2ModelLight::LightAsThing(*Fan, true);
		}
		Fans.Add(Fan);
		const bool bWater = O.Kind == ESD2StageObjectKind::Fountain || O.Kind == ESD2StageObjectKind::Shower;
		WaterFx.Add(bWater && Effects ? Effects->Keep(O.Effect, FVector(O.X, O.Y, O.Z), GetRootComponent()) : nullptr);
	}
}

void ASD2StageObjectsActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const FSD2StageObjects* L = static_cast<const FSD2StageObjects*>(Logic.Get());
	for (int32 i = 0; L && i < Fans.Num(); ++i)
	{
		if (Fans[i])
		{
			Fans[i]->SetRelativeRotation(FRotator(0.0f, ((L->FrameCount * Data->StageObjects[i].Turns) & 0xFFF) * 360.0f / 4096.0f, 0.0f));
		}
	}
	SyncFx();
}

void ASD2StageObjectsActor::SyncFx()
{
	const FSD2StageObjects* L = static_cast<const FSD2StageObjects*>(Logic.Get());
	if (!L)
	{
		return;
	}
	// the water: so many streaks a second, as fast; a shower's splashes on the men (one of the three spheres of up to four of them in each
	// matrix: x, y, z, radius squared)
	for (int32 i = 0; i < WaterFx.Num(); ++i)
	{
		UNiagaraComponent* C = WaterFx[i];
		if (!C || !L->Water.IsValidIndex(i))
		{
			continue;
		}
		C->SetVariableFloat(TEXT("User.Rate"), L->Water[i].Drops * L->Objects[i].Streaks * SD2::FrameRate);
		if (L->Objects[i].Kind == ESD2StageObjectKind::Fountain)
		{
			C->SetVariableFloat(TEXT("User.Up"), L->Water[i].Up * SD2::FrameRate * SD2::UnitToCm);
			continue;
		}
		for (int32 s = 0; s < 3; ++s)
		{
			FMatrix Men(ForceInitToZero);
			for (int32 m = 0; m < FMath::Min(4, L->Men.Num()); ++m)
			{
				const FVector P = C->GetComponentTransform().InverseTransformPosition(SD2::PsxToWorld(L->Men[m]->Spheres[s]));
				Men.M[0][m] = P.X;
				Men.M[1][m] = P.Y;
				Men.M[2][m] = P.Z;
				Men.M[3][m] = FMath::Square(L->Men[m]->BodyRadius * SD2::UnitToCm);
			}
			C->SetVariableMatrix(FName(*FString::Printf(TEXT("User.Bodies%d"), s)), Men);
		}
	}
	// the light of the flames on whoever is near (FUN_8001D644)
	if (USD2ModelLight* Models = USD2ModelLight::Get(this))
	{
		TArray<FSD2Glow> Glows;
		for (const FSD2StageObjects::FPointLight& Flame : L->Lights)
		{
			Glows.Add({ Flame.P, Flame.Colour });
		}
		Models->SetGlows(this, Glows);
	}
}

ASD2StageObjectsActor* ASD2StageObjectsActor::SpawnForStage(UWorld* World, const USD2ArenaData* Data, bool bWallBroken)
{
	if (Data->StageObjects.Num() == 0 && !Data->bHasLowerLevel)
	{
		return nullptr;
	}
	ASD2StageObjectsActor* A = World->SpawnActorDeferred<ASD2StageObjectsActor>(ASD2StageObjectsActor::StaticClass(), FTransform::Identity,
		nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	A->Data = Data;
	A->bWallBroken = bWallBroken;
	A->FinishSpawning(FTransform::Identity);
	return A;
}

void ASD2MatchGameMode::StageNextMusic()
{
	// FUN_80032888 type 0x11 (the jukebox): ++0x80080903 (5 -> 1), FUN_8002B104('GAME', track, 1) restarts the stream
	const USD2SoundBank* Bank = USD2GameData::GetSounds();
	const int32 Num = Bank ? Bank->MatchMusic.Num() : 0;
	GameTrack = GameTrack >= Num ? 1 : FMath::Max(GameTrack, 1) + 1;
	StartGameMusic();
	UE_LOG(LogTemp, Display, TEXT("SD2STAGE: GAME track %d"), GameTrack);
}
