// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Arena/SD2Backstage.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Arena/SD2StageObjects.h"
#include "SD2/Arena/SD2Venue.h"
#include "SD2/Audio/SD2Sounds.h"
#include "SD2/Arena/SD2ArenaData.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2StateMotions.h"
#include "SD2/HUD/SD2HudPainter.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Core/SD2Math.h"
#include "SD2/Wrestler/SD2Wrestler.h"
#include "SD2/Match/SD2MatchGameMode.h"
#include "SD2/Match/SD2MatchCamera.h"
#include "SD2/Wrestler/SD2Locomotion.h"
#include "SD2/Arena/SD2Prop.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "UObject/UnrealType.h"

// ================================================================================================= triggers

bool SD2Backstage::IsFreeStanding(const FSD2Fighter& W)
{
	// FUN_8003F258: (u16)(motion - 0x46) <= 3, else FUN_8003F220: (u16)(motion - 0x6A4) < 100 or W+0xAC & 0x80000
	const USD2StateMotions& Mo = SD2::Motions();
	const uint32 Id = (uint32)(W.Runner.Id & 0xFFFF);
	return Mo.Feet.Walks.Has(Id) || Mo.Feet.Stances.Has(Id) || (W.Flags & SD2Flags::FreeToMove) != 0;
}

const FSD2ExitTrigger* SD2Backstage::TickExits(TArray<FSD2ExitTrigger>& Exits, const TArray<FSD2Fighter*>& Men, bool bPinCount, const FSD2ExitRules& Rules,
	TFunctionRef<void(const FSD2ExitTrigger&, const FSD2ExitArrowLook&)> Shows)
{
	const TArray<const FSD2Fighter*> Slots(Men);
	const FSD2ExitTrigger* Out = nullptr;
	for (FSD2ExitTrigger& T : Exits)
	{
		const FSD2ExitArrowLook* Arrow = nullptr;
		if (T.Tick(Slots, bPinCount, Rules, Arrow))
		{
			Out = &T;
		}
		if (Arrow)
		{
			Shows(T, *Arrow);
		}
	}
	return Out;
}

void SD2Backstage::Arrive(const TArray<FSD2Fighter*>& Slots, const FIntVector& At, const FSD2ExitRules& Rules, uint8 Location)
{
	auto Put = [&](int32 s)
	{
		const FIntPoint Spot = Rules.Spots.IsValidIndex(s) ? Rules.Spots[s] : FIntPoint::ZeroValue;
		FSD2Fighter& F = *Slots[s];
		// (whoever is not in the match himself stays behind in SD2. A helper backstage is not SD2's: he comes along once he is there)
		const bool bHelper = (F.ControlType == ESD2MatchRole::ComesLater || F.ControlType == ESD2MatchRole::Manager) && (F.BaseFlags & SD2Flags::Solid);
		F.PutAt(FIntVector(At.X + Spot.X, At.Y, At.Z + Spot.Y), 0);
		if (bHelper && !SD2::HasOriginalFaults())
		{
			F.BaseFlags |= SD2Flags::Solid;
			F.Flags |= SD2Flags::Solid;
		}
	};
	const bool bOneByOne = SD2::HasOriginalFaults();             // (the first one looks to where the second one was in the old area)
	for (int32 s = 0; s < Slots.Num() && !bOneByOne; ++s)
	{
		if (Slots[s])
		{
			Put(s);
		}
	}
	for (int32 s = 0; s < Slots.Num(); ++s)
	{
		if (FSD2Fighter* F = Slots[s])
		{
			if (bOneByOne)
			{
				Put(s);
			}
			F->ResolveTarget();
			if (F->Opponent)
			{
				F->Loco.Facing = (int16)(F->TargetAngle & 0xFFF);
				F->React(F->Move(ESD2MoveSlot::Idle), 0, 0);         // FUN_8003FE6C: he stands, whatever he was doing
			}
		}
	}
	for (FSD2Fighter* F : Slots)
	{
		if (F)
		{
			F->Location = Location;
		}
	}
}

int32 FSD2ExitTrigger::Scan(const TArray<const FSD2Fighter*>& Slots, int32 Reach) const
{
	// FUN_80031C64: slots 0..3 in order; active (AC & 1) and A5 1 / 2, anchor within the reach (x and z) of the trigger.
	// For each one there: 0x10 if (stick d != 1 and d >> 1 == side, free standing and the wall result +0x161 set) or
	// (crashing 0x298 at frame 1 facing the side +-0x2FF); the second one there ends the scan
	const USD2StateMotions& Mo = SD2::Motions();
	int32 Push = 0, Count = 0;
	for (int32 s = 0; s < 4 && s < Slots.Num(); ++s)
	{
		const FSD2Fighter* W = Slots[s];
		if (!W || !(W->Flags & SD2Flags::Solid) || (W->Location != SD2Location::Ringside && W->Location != SD2Location::Backstage))
		{
			continue;
		}
		if (FMath::Abs(W->Loco.X - X) >= Reach || FMath::Abs(W->Loco.Z - Z) >= Reach)
		{
			continue;
		}
		const int32 D = W->StickDir;                                    // W+0x334 (s16, -1 none)
		// (SD2 takes a diagonal for one side only, down and left for none; here for both it leads to)
		const bool bHere = SD2::HasOriginalFaults() ? D != 1 && (D >> 1) == Side : D >= 0 && ((D >> 1) == Side || ((D & 1) && ((D + 1) >> 1 & 3) == Side));
		const bool bStick = bHere && SD2Backstage::IsFreeStanding(*W) && W->WallId != 0;
		const uint32 Rel = (uint32)(((int32)W->Loco.Facing - Side * 0x400 + 0x1000) & 0xFFF);
		const bool bCrash = W->Runner.Id == Mo.Run.HitsAWall && W->Runner.Frame == 1 && (uint32)(Rel - 0x300) > 0xA00;
		if (bStick || bCrash)
		{
			Push = 0x10;
		}
		if (++Count > 1)
		{
			break;
		}
	}
	return Push + Count;
}

bool FSD2ExitTrigger::Tick(const TArray<const FSD2Fighter*>& Slots, bool bPinCount, const FSD2ExitRules& Rules, const FSD2ExitArrowLook*& OutArrow)
{
	// FUN_80031E10
	OutArrow = nullptr;
	const int32 ArrowEvery = FMath::Max(1, Rules.ArrowEvery);
	const int32 R = Scan(Slots, Rules.Reach);
	if (!bArmed)
	{
		if ((R & 0xF) == 0)
		{
			Any = 0;
			Both = 0;
		}
		else
		{
			if ((R & 0xF) < 2)
			{
				Both = 0;
				++Any;
			}
			else
			{
				++Any;
				++Both;
			}
			if (Both > Rules.OpensForTwo || Any > Rules.OpensForOne)
			{
				Both = 0;
				Any = 0;
				bArmed = true;
			}
		}
		if ((int16)ArrowClock % ArrowEvery == 0)
		{
			OutArrow = &Rules.Closed;                                // FUN_800317DC(.., 1)
		}
		ArrowClock = (int16)(ArrowClock + 1);
		return false;
	}
	if ((R & 0xF) == 0 || bPinCount)
	{
		bArmed = false;
		Any = 0;
		Both = 0;
		return false;
	}
	if ((int16)Both % ArrowEvery == 0)
	{
		OutArrow = &Rules.Open;
	}
	++Both;
	return Both > Rules.LeavesAfter && (R & 0x10) != 0;
}

TArray<FSD2ExitTrigger> SD2Backstage::BuildTriggers(const USD2ArenaCatalog& Catalog, int32 Arena, int32 Home, bool bUnlocked, bool bWallBroken)
{
	// FUN_800341D0: one for each of the arena's exits that is there in this match. The men come in in front of the first exit over there
	// that leads back here
	TArray<FSD2ExitTrigger> Out;
	const USD2ArenaData* Here = Catalog.FindArena(Arena);
	if (!Here)
	{
		return Out;
	}
	auto IsForThisMatch = [&](const FSD2ArenaExit& E) { return E.OnlyFromHome.IsNull() || Catalog.NumberOf(E.OnlyFromHome) == Home; };
	for (const FSD2ArenaExit& E : Here->Exits)
	{
		if (!IsForThisMatch(E) || (E.Needs == ESD2ExitNeeds::Unlocked && !bUnlocked) || (E.Needs == ESD2ExitNeeds::BrokenWall && !bWallBroken))
		{
			continue;
		}
		FSD2ExitTrigger& T = Out.AddDefaulted_GetRef();
		T.X = E.X;
		T.Y = E.Y;
		T.Z = E.Z;
		T.Side = (int32)E.Side;
		T.Dest = Catalog.NumberOf(E.LeadsTo);
		const USD2ArenaData* There = Catalog.FindArena(T.Dest);
		const FSD2ArenaExit* Back = !There ? nullptr : There->Exits.FindByPredicate([&](const FSD2ArenaExit& B)
		{
			return IsForThisMatch(B) && B.LeadsTo == Catalog.Arenas[Arena];
		});
		if (!Back)
		{
			continue;                                            // (the catalog's validation says so: they come in in the middle)
		}
		T.Arrive = FIntVector(E.bToTheMiddle ? 0 : Back->X, Back->Y, Back->Z);
		switch (Back->Side)
		{
		case ESD2RingSide::Near: T.Arrive.Z += Catalog.ExitRules.InFrontDeep; break;
		case ESD2RingSide::Far: T.Arrive.Z -= Catalog.ExitRules.InFrontDeep; break;
		case ESD2RingSide::Left: T.Arrive.X += E.bToTheMiddle ? 0 : Catalog.ExitRules.InFrontWide; break;
		case ESD2RingSide::Right: T.Arrive.X -= E.bToTheMiddle ? 0 : Catalog.ExitRules.InFrontWide; break;
		}
	}
	return Out;
}

// ================================================================================================= arrows

ASD2ExitArrow::ASD2ExitArrow()
{
	PrimaryActorTick.bCanEverTick = false;
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	Mesh->bUseAsyncCooking = false;
}

void ASD2ExitArrow::Init(const FSD2ExitArrowLook& InLook, const FIntVector& InAt, int32 InSide, bool bInTrail)
{
	Look = InLook;
	At = InAt;
	Side = InSide & 3;
	bTrail = bInTrail;
	Age = 0;
	if (UMaterialInterface* M = Look.Material.LoadSynchronous())
	{
		Mid = UMaterialInstanceDynamic::Create(M, this);
		Mesh->SetMaterial(0, Mid);
		Mid->SetScalarParameterValue(TEXT("DepthSorted"), Look.Covers > 0 ? 1.f : 0.f);
		Mid->SetScalarParameterValue(TEXT("Bias"), (float)(Look.Covers * SD2::UnitToCm));
	}
	Mesh->SetTranslucentSortPriority(4);
	Mesh->SetVisibility(false);                                   // drawn by its first update
}

bool ASD2ExitArrow::GameFrame(TArray<FIntVector>& TrailOut)
{
	if (Age < 0)
	{
		return false;                                             // gone after its last draw
	}
	if (bTrail)
	{
		// FUN_800315D4: n = ++count, drawn with n
		++Age;
		Rebuild();
		Age = Age >= Look.TrailFrames ? -1 : Age;
		return true;
	}
	// FUN_80031890: drawn where it is, it leaves a trail piece at its point, then moves on out of the exit; at its end one last piece
	Rebuild();
	if (Look.TrailFrames > 0)
	{
		TrailOut.Add(At);
	}
	switch ((ESD2RingSide)Side)
	{
	case ESD2RingSide::Near: At.Z -= Look.Speed; break;
	case ESD2RingSide::Left: At.X -= Look.Speed; break;
	case ESD2RingSide::Far: At.Z += Look.Speed; break;
	case ESD2RingSide::Right: At.X += Look.Speed; break;
	}
	if (++Age >= Look.Frames)
	{
		if (Look.TrailFrames > 0)
		{
			TrailOut.Add(At);
		}
		Age = -1;
	}
	return true;
}

void ASD2ExitArrow::Rebuild()
{
	// the three corners in the arrow's frame (apex at its point, base inside), rotated Ry(side << 10) as the GTE does:
	// (x, z) -> (c x + s z, -s x + c z)
	int32 Apex = 0, Half = Look.HalfWidth, Base = Look.Length;
	FColor Col = Look.Colour;
	if (bTrail)
	{
		Half = Look.TrailHalfWidth + Look.TrailGrows * Age;
		Apex = -Look.TrailBehind;
		Base = Half * 2 - Look.TrailBehind;
		const int32 Left = FMath::Max(0, Look.TrailFrames + 1 - Age), Whole = Look.TrailFrames + 1;
		Col = FColor(Look.TrailColour.R * Left / Whole, Look.TrailColour.G * Left / Whole, Look.TrailColour.B * Left / Whole);
	}
	int32 Sn = 0, Cs = 0;
	SD2::SinCos(Side << 10, Sn, Cs);
	auto Corner = [&](int32 LX, int32 LZ)
	{
		const double WX = At.X + (Cs * (double)LX + Sn * (double)LZ) / 4096.0;
		const double WZ = At.Z + (-Sn * (double)LX + Cs * (double)LZ) / 4096.0;
		return SD2::PsxToWorld(FVector(WX, At.Y, WZ)) - GetActorLocation();
	};
	TArray<FVector> V = { Corner(0, Apex), Corner(-Half, Base), Corner(Half, Base) };
	TArray<int32> Tris = { 0, 1, 2, 0, 2, 1 };                    // both faces (the PS1 draws flat polys unculled)
	TArray<FVector> N = { FVector::UpVector, FVector::UpVector, FVector::UpVector };
	TArray<FColor> Cols = { Col, Col, Col };
	Mesh->CreateMeshSection(0, V, Tris, N, TArray<FVector2D>(), Cols, TArray<FProcMeshTangent>(), false);
	if (Mid)
	{
		Mid->SetVectorParameterValue(TEXT("Colour"), FLinearColor(Col));        // display-space PS1 colour
	}
	Mesh->SetVisibility(true);
}

// ================================================================================================= NOW LOADING

USD2StageLoadWidget::USD2StageLoadWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	ScreenSize = FVector2D(USD2HudData::Width, USD2HudData::Height);
}

void USD2StageLoadWidget::BuildPrims(TArray<FSD2PsxPrim>& Out) const
{
	// recomp (RE/work/backstage/C/change_s0): the picture is black from the first vblank after the push (FUN_800132F0: the
	// fade's GP0 0x62 rectangles go to the draw buffer, then both buffers are cleared), the box + text appear after the
	// fade's 30 vblanks + 2, and stay until the new stage's first frame
	AddRect(Out, 0, 0, ScreenSize.X, ScreenSize.Y, FColor(0, 0, 0), ESD2PsxBlend::Opaque, 200);
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	const USD2HudData* Look = USD2GameData::GetHud();
	if (Look && Catalog && Level >= Catalog->ExitRules.BlackPictures)
	{
		FSD2HudPainter(*Look, Out).Loading();
	}
}

// ================================================================================================= the game mode's part

void ASD2MatchGameMode::BuildExits()
{
	// FUN_800341D0 at the stage build (only when C0 = 0x800808C0 is set), and again when a breakable wall breaks
	ExitTriggers.Reset();
	if (!Rules.bExits)
	{
		return;
	}
	if (const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get())
	{
		ExitTriggers = SD2Backstage::BuildTriggers(*Catalog, CurrentStage, HomeArena, bUnlocked, BrokenWalls.Contains(CurrentStage));
	}
	for (const FSD2ExitTrigger& T : ExitTriggers)
	{
		UE_LOG(LogTemp, Display, TEXT("SD2EXIT stage %d trigger (%d, %d, %d) side %d -> stage %d arrive (%d, %d, %d)"), CurrentStage,
			T.X, T.Y, T.Z, T.Side, T.Dest, T.Arrive.X, T.Arrive.Y, T.Arrive.Z);
	}
	PreloadExitStages();
}

void ASD2MatchGameMode::BreakWall()
{
	// FUN_80033510: DAT_80080E4C |= 1 << stage, the wall's record 1, the stage's exits rebuilt (FUN_800341D0)
	BrokenWalls.Add(CurrentStage);
	if (Venue)
	{
		Venue->SetBreakableBroken(true);
	}
	BuildExits();
	UE_LOG(LogTemp, Display, TEXT("SD2STAGE: the wall of stage %d is broken through"), CurrentStage);
}

namespace
{
	/** every soft reference a stage's data asset holds (venue meshes, crowd, signs, props, texture pages, ...), through its
	 *  structs and arrays: what BuildStage loads */
	void GatherStageAssets(const UObject* Data, TArray<FSoftObjectPath>& Out)
	{
		for (TPropertyValueIterator<FSoftObjectProperty> It(Data->GetClass(), Data); It; ++It)
		{
			const FSoftObjectPtr* Ptr = static_cast<const FSoftObjectPtr*>(It.Value());
			if (Ptr && !Ptr->IsNull())
			{
				Out.AddUnique(Ptr->ToSoftObjectPath());
			}
		}
	}
}

void ASD2MatchGameMode::PreloadStage(int32 Stage)
{
	if (StagePreloads.Contains(Stage))
	{
		return;
	}
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	const USD2ArenaData* Data = Catalog ? Catalog->FindArena(Stage) : nullptr;
	if (!Data)
	{
		return;
	}
	TArray<FSoftObjectPath> Paths;
	GatherStageAssets(Data, Paths);
	if (Paths.Num() == 0)
	{
		return;
	}
	StagePreloads.Add(Stage, UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Paths), FStreamableDelegate(),
		FStreamableManager::AsyncLoadHighPriority, false, false, FString::Printf(TEXT("SD2 stage %d"), Stage)));
}

void ASD2MatchGameMode::PreloadExitStages()
{
	// what this match can show next: the stages the exits lead to and the home arena (the end-of-match return), plus the
	// current one (held so a way back is instant); the rest let go
	TSet<int32> Keep = { CurrentStage, HomeArena };
	for (const FSD2ExitTrigger& T : ExitTriggers)
	{
		Keep.Add(T.Dest);
	}
	for (auto It = StagePreloads.CreateIterator(); It; ++It)
	{
		if (!Keep.Contains(It.Key()))
		{
			if (It.Value().IsValid())
			{
				It.Value()->ReleaseHandle();
			}
			It.RemoveCurrent();
		}
	}
	if (!Rules.bExits)
	{
		return;
	}
	for (int32 S : Keep)
	{
		PreloadStage(S);
	}
}

bool ASD2MatchGameMode::IsStagePreloaded(int32 Stage) const
{
	const TSharedPtr<FStreamableHandle>* H = StagePreloads.Find(Stage);
	return !H || !H->IsValid() || (*H)->HasLoadCompleted() || (*H)->WasCanceled();
}

void ASD2MatchGameMode::RequestStageChange(int32 Dest, FIntVector ArrivePsx)
{
	// FUN_80031E10's write: DAT_80080E40 = dest, E38 = arrival x | y << 16, E3C = arrival z (the match loop acts on it)
	PendingStage = Dest;
	PendingArrive = ArrivePsx;
}

void ASD2MatchGameMode::TickExits()
{
	// the arrows / trails first (objects made last frame), then each trigger (FUN_80031E10) in list order
	UWorld* World = GetWorld();
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto Show = [&](const FSD2ExitArrowLook& Look, const FIntVector& At, int32 Side, bool bTrail)
	{
		if (ASD2ExitArrow* A = World->SpawnActor<ASD2ExitArrow>(ASD2ExitArrow::StaticClass(), FTransform::Identity, P))
		{
			A->Init(Look, At, Side, bTrail);
			ExitArrows.Add(A);
		}
	};
	for (int32 i = ExitArrows.Num() - 1; i >= 0; --i)
	{
		ASD2ExitArrow* A = ExitArrows[i];
		TArray<FIntVector> Trail;
		if (IsValid(A) && A->GameFrame(Trail))
		{
			for (const FIntVector& At : Trail)
			{
				Show(A->Look, At, A->Side, true);                 // (behind the ones that are still to come: its turn is the next frame)
			}
			continue;
		}
		if (IsValid(A))
		{
			A->Destroy();
		}
		ExitArrows.RemoveAt(i);
	}
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	if (ExitTriggers.Num() == 0 || !Catalog)
	{
		return;
	}
	const FSD2ExitTrigger* Out = SD2Backstage::TickExits(ExitTriggers, FightersBySlot(), Referee.State == SD2RefereeState::CountsAPin, Catalog->ExitRules,
		[&](const FSD2ExitTrigger& T, const FSD2ExitArrowLook& Arrow) { Show(Arrow, FIntVector(T.X, T.Y, T.Z), T.Side, false); });
	if (Out)
	{
		RequestStageChange(Out->Dest, Out->Arrive);
		if (StageObjects)
		{
			StageObjects->GetObjects()->bLeaving = true;
		}
		UE_LOG(LogTemp, Display, TEXT("SD2EXIT fired: stage %d (%d, %d) -> stage %d arrive (%d, %d, %d) at match frame %d"),
			CurrentStage, Out->X, Out->Z, Out->Dest, Out->Arrive.X, Out->Arrive.Y, Out->Arrive.Z, Referee.Clock);
	}
}

bool ASD2MatchGameMode::TickStageChange(float DeltaSeconds)
{
	// the match loop after the frame that set DAT_80080E40 (C0): music off (FUN_8002B408), FUN_80017A40: the fade
	// (FUN_800132F0(30, 1): 30 vblanks), NOW LOADING..., the load, then the match goes on in the new stage with the GAME
	// track restarted (FUN_8002B104('GAME', 0x80080903, 1)). The logic does not run meanwhile (no game frames)
	if (StageChangeVblank < 0)
	{
		if (PendingStage < 0 || (!Rules.bExits && !bHomeReturn))
		{
			PendingStage = -1;
			return false;
		}
		StageChangeVblank = 0;
		StageChangeClock = 0.0f;
		Accumulator = 0.0f;
		if (GameMusic)
		{
			GameMusic->Stop();                                    // FUN_8002B408
		}
		if (USD2SoundSubsystem* Sounds = GetSounds())
		{
			Sounds->Hush();
		}
		if (!LoadWidget)
		{
			if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
			{
				LoadWidget = CreateWidget<USD2StageLoadWidget>(PC, USD2StageLoadWidget::StaticClass());
			}
		}
		if (LoadWidget)
		{
			LoadWidget->Level = 0;
			LoadWidget->AddToViewport(50);
		}
		bStageChangeBuilt = false;
		PreloadStage(PendingStage);                                   // normally streaming since the exits were built
		return true;
	}
	StageChangeClock += DeltaSeconds;
	StageChangeVblank = FMath::FloorToInt(StageChangeClock * 60.0f);
	if (LoadWidget)
	{
		LoadWidget->Level = StageChangeVblank;
	}
	// the fade and two vblanks of the box, as the PS1; then the new stage is built once its assets are in (the async
	// preload) and drawn behind the box until it is ready - shaders, streamed textures, a few frames - and at least
	// StageLoadVblanks of the box (334 = the PS1's CD load)
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	const int32 BoxSeen = (Catalog ? Catalog->ExitRules.BlackPictures : 0) + 2;
	if (StageChangeVblank < BoxSeen)
	{
		return true;
	}
	const bool bTimedOut = StageChangeClock > StageLoadTimeout;
	if (!bStageChangeBuilt)
	{
		if (!IsStagePreloaded(PendingStage) && !bTimedOut)
		{
			return true;
		}
		ChangeStage(PendingStage, false);
		bStageChangeBuilt = true;
		SceneGate.Close();
		return true;
	}
	if (StageChangeVblank < BoxSeen + StageLoadVblanks || (!SceneGate.IsOpen() && !bTimedOut))
	{
		return true;
	}
	UE_LOG(LogTemp, Display, TEXT("SD2EXIT stage %d shown after %.2f s of black%s"), CurrentStage, StageChangeClock, bTimedOut ? TEXT(" (timed out)") : TEXT(""));
	bStageChangeBuilt = false;
	PendingStage = -1;
	StageChangeVblank = -1;
	FramesHere = 0;                                               // (gp+0xE4 = 10 again)
	if (LoadWidget)
	{
		LoadWidget->RemoveFromParent();
	}
	if (GameMusic && !bHomeReturn)
	{
		GameMusic->Play();                                        // FUN_8002B104('GAME', 0x80080903, 1): from its start
	}
	bHomeReturn = false;
	ShowFirstFrame();                                             // (the one over there)
	return true;
}

void ASD2MatchGameMode::ChangeStage(int32 Dest, bool bWaitForLoad)
{
	// FUN_80017A40(dest): the camera reset, every wrestler placed (SD2Backstage::Arrive); the stage object and every flagged object
	// (arrows, ...) deleted, the new stage built (FUN_80034454, its triggers with C0)
	for (ASD2ExitArrow* A : ExitArrows)
	{
		if (IsValid(A))
		{
			A->Destroy();
		}
	}
	ExitArrows.Reset();
	ExitTriggers.Reset();
	const FIntVector Arr = PendingArrive;
	StageChangeLog.Add(Dest);
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	const USD2ArenaData* Next = Catalog ? Catalog->LoadArena(Dest) : nullptr;
	const uint8 Floor = Next ? Next->ComesInAt() : 1;
	SD2Backstage::Arrive(FightersBySlot(), Arr, Catalog ? Catalog->ExitRules : FSD2ExitRules(), Floor);
	// the old stage's things go with it (recomp change_s0 / change_s3: after the change the item slots hold only the new stage's),
	// and so do the match's own, the HARDCORE weapons of slots 0..3 included (recomp, RE/hardcore_findings.md 7,
	// RE/tools/hardcore_capture/exit exit_exp3: the Rock's dropped chair and the chair Triple H still held were both gone after
	// the change to stage 3; nobody carries one out anyway: the trigger wants a free-standing man, FUN_8003F258)
	while (PropActors.Num() > 0)
	{
		RemoveItem(PropActors.Last());
	}
	ObjectPass.ForgetThings();
	TearDownStage();
	BuildStage(Dest, CurrentMat, bWaitForLoad);                   // CurrentStage = Dest; the triggers (BuildExits)
	ObjectPass.NoteThings();
	for (ASD2Wrestler* W : SpawnedWrestlers)
	{
		if (IsValid(W))
		{
			W->CutNextFrame();                                    // nobody slides over from where he was
		}
	}
	if (MatchCamera)
	{
		MatchCamera->ResetCamera();                               // FUN_80021FD0
	}
	UE_LOG(LogTemp, Display, TEXT("SD2EXIT changed to stage %d, arrival (%d, %d, %d), location %d"), CurrentStage, Arr.X, Arr.Y, Arr.Z, Floor);
	for (ASD2Wrestler* W : SpawnedWrestlers)
	{
		if (IsValid(W))
		{
			UE_LOG(LogTemp, Display, TEXT("SD2EXIT   slot %d at (%d, %d, %d) facing 0x%03X A5 %d motion 0x%X"), W->Fighter.Index,
				W->Fighter.Loco.X, W->Fighter.AnchorY, W->Fighter.Loco.Z, W->Fighter.Loco.Facing & 0xFFF, W->Fighter.Location, W->Fighter.Runner.Id);
		}
	}
}

void ASD2MatchGameMode::ApplyStageStart()
{
	// FUN_80016xxx (match load): the start spots are the ring arena's (0x8008094C two men, 0x80080994 three / four, ...) for
	// every stage; A5 = 0x80080934[stage] and only A5 0 lifts the anchor onto the mat (y -1200, else the floor 0). An arena can
	// move two men along its depth
	const USD2ArenaData* Data = GetArenaData();
	const uint8 Loc = Data ? Data->StartsAt() : 0;
	if (Loc == SD2Location::Ring)
	{
		return;
	}
	int32 Men = 0;                                                // (FUN_800166C0 counts them: not the managers)
	for (const ASD2Wrestler* W : SpawnedWrestlers)
	{
		Men += IsValid(W) && (W->Fighter.ControlType == ESD2MatchRole::Wrestler || W->Fighter.ControlType == ESD2MatchRole::Referee) ? 1 : 0;
	}
	for (ASD2Wrestler* W : SpawnedWrestlers)
	{
		if (!IsValid(W))
		{
			continue;
		}
		FSD2Fighter& F = W->Fighter;
		int32 Z = F.Loco.Z;
		if (Men == 2 && F.ControlType == ESD2MatchRole::Wrestler && Data->TwoMenStartZ != 0)
		{
			Z = Data->TwoMenStartZ;
		}
		F.DebugPlace(F.Loco.X, Z, F.Loco.Facing);
		F.AnchorY = 0;
		F.Location = Loc;
	}
}

FString ASD2MatchGameMode::DebugExitState() const
{
	FString S = FString::Printf(TEXT("stage %d home %d pending %d changing %d changes [%s]"), CurrentStage, HomeArena, PendingStage,
		StageChangeVblank, *FString::JoinBy(StageChangeLog, TEXT(","), [](int32 V) { return FString::FromInt(V); }));
	for (const FSD2ExitTrigger& T : ExitTriggers)
	{
		S += FString::Printf(TEXT(" | (%d, %d) side %d -> %d arrive (%d, %d, %d) armed %d both %d any %d"), T.X, T.Z, T.Side, T.Dest,
			T.Arrive.X, T.Arrive.Y, T.Arrive.Z, T.bArmed ? 1 : 0, T.Both, T.Any);
	}
	return S;
}
