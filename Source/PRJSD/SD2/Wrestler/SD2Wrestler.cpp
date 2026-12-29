// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Wrestler/SD2Wrestler.h"
#include "SD2/Audio/SD2Sounds.h"
#include "SD2/Arena/SD2ArenaTypes.h"
#include "SD2/Arena/SD2ModelLight.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2StateMotions.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Match/SD2Match.h"
#include "SD2/Motion/SD2AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"
#if WITH_EDITOR
#include "SkinnedAssetCompiler.h"
#endif

static TAutoConsoleVariable<int32> CVarSD2ShowCollision(TEXT("sd2.ShowCollision"), 0,
	TEXT("Draw the SmackDown 2 collision volumes: 1 = wrestler body / hurt / attack / grab spheres and the arena boundaries"));

namespace
{
	float YawFromFacing(int32 Facing, float Offset)
	{
		return Facing * 360.0f / 4096.0f + Offset;
	}
}

ASD2Wrestler::ASD2Wrestler()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	Mesh->SetAnimInstanceClass(USD2AnimInstance::StaticClass());
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
}

bool ASD2Wrestler::Setup(const USD2WrestlerData* InCharacter, const FIntVector& InGroundPsx, int32 InFacing, int32 InIndex, bool bReferee, int32 InCostume)
{
	Character = InCharacter;
	const FSD2Costume* Costume = Character ? Character->FindCostume(bReferee, InCostume) : nullptr;
	USkeletalMesh* Whole = Costume ? Costume->FullBody.LoadSynchronous() : nullptr;
	if (!Whole)
	{
		UE_LOG(LogTemp, Error, TEXT("SD2: %s has no mesh to show"), Character ? *Character->GetName() : TEXT("(no wrestler)"));
	}
	Mesh->SetSkeletalMesh(Whole);
	Mesh->SetAnimInstanceClass(USD2AnimInstance::StaticClass());
	Anim = Cast<USD2AnimInstance>(Mesh->GetAnimInstance());

	Fighter = FSD2Fighter();
	Fighter.Index = InIndex;
	if (Character)
	{
		Fighter.SetCharacter(*Character, Costume);
		DisplayName = Character->DisplayName;
	}
	Fighter.OnSound = [this](int32 Id, int32 Volume) { USD2SoundSubsystem::PlayIn(this, Id, Volume); };
	Fighter.OnNotify = [this](FName Name, int32 Value) { OnMotionNotify.Broadcast(Name, Value); };
	if (Costume && Whole)
	{
		SetupParts(*Costume, Whole);                              // before Init: it sets which part variants there are
	}
	Fighter.Init(InGroundPsx.X, InGroundPsx.Z, InFacing);

	// the game scales the whole skeleton and mesh about the pelvis (the hips themselves are placed exactly)
	Mesh->SetRelativeScale3D(FVector(Fighter.BodyScale / 4096.0));

	EndGameFrame();
	Present(1.0f);
	PrevLocation = TargetLocation;
	PrevYaw = TargetYaw;
	return Whole != nullptr;
}

void ASD2Wrestler::BeginPlay()
{
	Super::BeginPlay();
	Anim = Cast<USD2AnimInstance>(Mesh->GetAnimInstance());
}

bool ASD2Wrestler::SetupParts(const FSD2Costume& Costume, USkeletalMesh* Base)
{
	Hair.Setup(Costume.Hair);                                     // long hair (Jeff Hardy...): bones Hair0..2
	USkeletalMesh* Body = Costume.Body.LoadSynchronous();
	if (!Body || Costume.Parts.IsEmpty())
	{
		return false;
	}
	for (const FSD2BodyPartMesh& P : Costume.Parts)
	{
		if (USkeletalMesh* PartMesh = P.Mesh.LoadSynchronous())
		{
			const int32 G = (int32)P.Part;
			PartMeshes.Add((G << 8) | P.Shape, PartMesh);
			Fighter.PartAvailable[G] |= 1u << P.Shape;
		}
	}

#if WITH_EDITOR
	// in the editor (and PIE) meshes may still be compiling in the background: a follower given a mesh mid-build can stay
	// unrendered, so every part is finished before it is used
	TArray<USkinnedAsset*> Pending;
	Pending.Add(Body);
	for (const auto& It : PartMeshes)
	{
		Pending.Add(It.Value.Get());
	}
	FSkinnedAssetCompilingManager::Get().FinishCompilation(Pending);
#endif
	Mesh->SetSkeletalMesh(Body);
	// culling bounds: the body takes the full mesh's physics asset so its bounds follow the animated pose (the split
	// body has none, and its fixed T-pose bounds let a raised hand or a moved head be culled in close shots)
	if (UPhysicsAsset* Bodies = Base->GetPhysicsAsset())
	{
		Mesh->SetPhysicsAsset(Bodies);
	}
	for (int32 k = 0; k < 4; ++k)
	{
		USkeletalMeshComponent* C = NewObject<USkeletalMeshComponent>(this, *FString::Printf(TEXT("Part%d"), PartGroups[k]));
		C->SetupAttachment(Mesh);
		C->SetLeaderPoseComponent(Mesh);
		C->bUseBoundsFromLeaderPoseComponent = true;
		C->bUseAttachParentBound = true;                          // the body's (animated) bounds, not the part's T-pose ones
		C->SetCastShadow(Mesh->CastShadow);
		C->RegisterComponent();
		PartComponents.Add(C);
	}
	UE_LOG(LogTemp, Display, TEXT("SD2: %s parts: %d variant meshes (face %x, hands %x / %x, right arm %x), pad state %d"), *Base->GetName(),
		PartMeshes.Num(), Fighter.PartAvailable[0], Fighter.PartAvailable[5], Fighter.PartAvailable[7], Fighter.PartAvailable[6], Fighter.PartLoad231);
	return true;
}

void ASD2Wrestler::UpdateParts()
{
	if (PartComponents.Num() != 4 || Fighter.PartChanges == SeenPartChanges)
	{
		return;
	}
	SeenPartChanges = Fighter.PartChanges;
	for (int32 k = 0; k < 4; ++k)
	{
		const int32 G = PartGroups[k];
		const int32 V = Fighter.IsPartShown(G) ? Fighter.PartVariant[G] : -1;
		if (V == ShownPart[k])
		{
			continue;
		}
		ShownPart[k] = V;
		const TObjectPtr<USkeletalMesh>* Found = V >= 0 ? PartMeshes.Find((G << 8) | V) : nullptr;
		USkeletalMeshComponent* C = PartComponents[k];
		C->SetSkeletalMesh(Found ? Found->Get() : nullptr);
		C->SetLeaderPoseComponent(Mesh, true);                    // re-map the bones for the new mesh
		C->SetVisibility(Found != nullptr);
		C->MarkRenderStateDirty();
		if (!Found)
		{
			UE_LOG(LogTemp, Warning, TEXT("SD2PART %s group %d blank: cur %d saved %d available %x (motion %x f%d)"), *DisplayName, G,
				Fighter.PartVariant[G], Fighter.PartVariant[G + 8], Fighter.PartAvailable[G], Fighter.Runner.Id, Fighter.Runner.Frame);
		}
	}
}

void ASD2Wrestler::PollDebugPad()
{
	const uint16 Held = (uint16)FMath::Max(DebugPad, 0);
	DebugPressed = Held & ~DebugLast;
	DebugLast = Held;
}

void ASD2Wrestler::SyncDrawn()
{
	// the draw gate of FUN_80041958 (W+0xAC & 1); hiding the actor hides every component (the part meshes keep their
	// own variant visibility) and their shadows
	const bool bDrawn = (Fighter.Flags & SD2Flags::Solid) != 0;
	if (IsHidden() == bDrawn)
	{
		SetActorHiddenInGame(!bDrawn);
	}
}

void ASD2Wrestler::EndGameFrame()
{
	const USD2StateMotions& Mo = SD2::Motions();
	const ESD2WrestlerState NowState = GetWrestlerState();
	if (NowState != LastState)
	{
		const ESD2WrestlerState Old = LastState;
		LastState = NowState;
		OnStateChanged.Broadcast(Old, NowState);
	}

	PrevLocation = TargetLocation;
	PrevYaw = TargetYaw;
	UpdateParts();
	SyncDrawn();

	// the body scale (a mirrored motion is mirrored in its decoded keys, FUN_800206f4: the mesh is never reflected)
	Mesh->SetRelativeScale3D(FVector(Fighter.BodyScale / 4096.0));
	// shown is the body as the motion step posed it, on the anchor it was posed on (the game draws the bones' matrices)
	FSD2Fighter::FDrawn& Drawn = Fighter.Drawn;
	TargetLocation = SD2::PsxToWorld(FVector(Drawn.Base));
	TargetYaw = YawFromFacing(Drawn.Facing, MeshYawOffset);

	// a camera cut this frame (CutNextFrame, and every entrance motion start - a new shot), or he was not seen in the last one (somebody who
	// runs in) or was put somewhere else: nothing of him slides over from where he was. The hair's history is dropped BEFORE this
	// frame's step, or the cut frame would show the strands thrown by the lag from where the head was in the old shot (metres away) and
	// the next frame would reset them
	const bool bDrawn = (Fighter.Flags & SD2Flags::Solid) != 0;
	const bool bCut = bCutNextFrame || (Fighter.bEntrance && Drawn.MotionStarts != SeenMotionStarts) || (bDrawn && !bWasDrawn)
		|| Drawn.Placements != SeenPlacements;
	SeenPlacements = Drawn.Placements;
	bCutNextFrame = false;
	bWasDrawn = bDrawn;
	Drawn.bCut = bCut;
	if (bCut)
	{
		Hair.Reset();
	}
	FSD2BonePose Pose;
	Pose.FromLocals(Drawn.Locals, Drawn.Root, Fighter.BoneOffsets.Num() > 0 ? Fighter.BoneOffsets[0] : FIntVector::ZeroValue);
	if (Hair.bActive)
	{
		Hair.Step(Fighter);                                       // the hair strands swing after the skeleton (FUN_8003D178)
		for (int32 k = 0; k < 2; ++k)
		{
			int32 L[9];
			Hair.LocalRotation(k + 1, L);
			Pose.HairRotation[k] = FSD2BonePose::ToUnrealRotation(L);
		}
		Pose.bHair = true;
	}
	if (Anim)
	{
		Anim->PushPose(Pose);
	}

	// the hips are blended in world space: moves often shift the base and reset the root offset in
	// the same frame, which cancels out in the world but not if base and offset blend separately
	PrevHipsWorld = CurHipsWorld;
	CurHipsWorld = HipsWorldOf(Pose, HipsParentRef(), FTransform(FRotator(0.0f, TargetYaw, 0.0f), TargetLocation));
	if (!bHasHipsWorld)
	{
		PrevHipsWorld = CurHipsWorld;
		bHasHipsWorld = true;
	}

	// a new motion started: show its pose at once and let the inertial offset fade the change in
	if (Drawn.MotionStarts != SeenMotionStarts)
	{
		SeenMotionStarts = Drawn.MotionStarts;
		const int32 Id = Drawn.Motion;
		const bool bLoco = Id == Fighter.IdleMotion() || Mo.Feet.Walks.Has(Id) || Id == Mo.Run.Runs;
		const float Seconds = bLoco ? LocomotionBlendSeconds : ActionBlendSeconds;
		if (Anim)
		{
			Anim->RequestTransition(Seconds, !bLoco);
		}
		bHipsEaseOut = !bLoco;
		PrevHipsWorld = CurHipsWorld;
		HipsTransitionSeconds = Seconds;
		bHipsTransitionPending = bHasShownHips;
	}
	if (bCut)
	{
		CutPresentation(false);
	}
}

void ASD2Wrestler::CutPresentation(bool bResetHair)
{
	PrevLocation = TargetLocation;
	PrevYaw = TargetYaw;
	PrevHipsWorld = CurHipsWorld;
	bHipsTransitionPending = false;
	HipsTransitionElapsed = HipsTransitionSeconds;
	bHasShownHips = false;
	CornerPush = CornerPushTarget;
	Raised.Cut();
	if (bResetHair)
	{
		Hair.Reset();                                             // a new shot: the hair does not swing in from the old pose
	}
	if (Anim)
	{
		Anim->Cut();
	}
}

FTransform ASD2Wrestler::HipsParentRef() const
{
	return HipsParentRefOf(Mesh->GetSkinnedAsset());
}

FTransform ASD2Wrestler::HipsWorldOf(const FSD2BonePose& Pose, const FTransform& ParentRef, const FTransform& Placement)
{
	return FTransform(Pose.Rotation[0], Pose.HipsTranslation) * ParentRef * Placement;
}

FTransform ASD2Wrestler::HipsLocalOf(const FTransform& HipsWorld, const FTransform& ParentRef, const FTransform& Actor)
{
	return HipsWorld.GetRelativeTransform(ParentRef * Actor);
}

FTransform ASD2Wrestler::HipsParentRefOf(const USkinnedAsset* Asset)
{
	// component-space transform of the hips' parent bone (the exported floor "Root")
	if (!Asset)
	{
		return FTransform::Identity;
	}
	const FReferenceSkeleton& Ref = Asset->GetRefSkeleton();
	FTransform T = FTransform::Identity;
	for (int32 B = Ref.GetParentIndex(Ref.FindBoneIndex(TEXT("Hips"))); B != INDEX_NONE; B = Ref.GetParentIndex(B))
	{
		T = T * Ref.GetRefBonePose()[B];
	}
	return T;
}

void ASD2Wrestler::StepThink(FSD2ObjectPass& Pass, const TArray<ASD2Wrestler*>& Wrestlers, const FSD2MatchPads& Pads)
{
	TArray<FSD2Fighter*> Everyone;
	for (ASD2Wrestler* W : Wrestlers)
	{
		Everyone.Add(&W->Fighter);
	}
	for (ASD2Wrestler* W : Wrestlers)
	{
		W->Fighter.Everyone = Everyone;
	}
	Pass.SetFighters(Everyone);
	Pass.Think([&](FSD2Fighter& F)
	{
		// whose pad it is he looks up himself: a tag in this frame may have given it to somebody else
		ASD2Wrestler* const* W = Wrestlers.FindByPredicate([&F](const ASD2Wrestler* X) { return &X->Fighter == &F; });
		if (W && (*W)->DebugPad >= 0)
		{
			F.Think((uint16)(*W)->DebugPad, (*W)->DebugPressed);
		}
		else
		{
			F.Think(Pads.GetHeld(F.PadIndex), Pads.GetPressed(F.PadIndex));
		}
	});
	for (ASD2Wrestler* W : Wrestlers)                            // (W+0x328: each fighter picks his own target, the actors follow)
	{
		ASD2Wrestler* const* Target = Wrestlers.FindByPredicate([W](const ASD2Wrestler* O) { return &O->Fighter == W->Fighter.Opponent; });
		W->Opponent = Target ? *Target : nullptr;
	}
}

void ASD2Wrestler::StepFinish(FSD2ObjectPass& Pass, const TArray<ASD2Wrestler*>& Wrestlers, TFunctionRef<void()> Stage)
{
	Pass.Finish(Stage);
	for (ASD2Wrestler* W : Wrestlers)
	{
		W->EndGameFrame();
	}
	UpdateClearance(Wrestlers);
}

void ASD2Wrestler::UpdateClearance(const TArray<ASD2Wrestler*>& Wrestlers)
{
	// torso bones (pelvis, spine, chest, neck) with a body half-thickness; only at pad heights
	const USD2StateMotions& Mo = SD2::Motions();
	const double InvSqrt2 = 1.0 / FMath::Sqrt(2.0);
	TMap<ASD2Wrestler*, FVector2D> Back;
	auto Above = [](const FSD2Fighter& F) { return F.Arena ? F.Arena->ShownAbove(F.Centre.X, F.Centre.Z) : 0.0; };
	for (ASD2Wrestler* W : Wrestlers)
	{
		const FSD2Fighter& F = W->Fighter;
		FVector2D Best = FVector2D::ZeroVector;
		const int32 Id = F.Runner.Id;
		const bool bOnTop = Mo.Corner.OnTop.Has(Id) || Id == Mo.Corner.ClimbsFromOutside || Id == Mo.Corner.Taunts || Mo.Moves.AllDives.Has(Id);
		if (F.Location == SD2Location::Ring && !bOnTop)
		{
			for (int32 c = 0; c < 4; ++c)
			{
				const double SX = (c == 2 || c == 3) ? 1.0 : -1.0, SZ = (c == 1 || c == 2) ? 1.0 : -1.0;
				const double Limit = (W->PadTip + W->PadPressDepth) * 2.0 * InvSqrt2;   // along the corner diagonal
				double Over = 0.0;
				for (int32 k = 0; k < W->TorsoThickness.Num(); ++k)
				{
					const FVector& B = F.BoneT[k];
					const double X = SX * B.X, Z = SZ * B.Z;
					if (FMath::Min(X, Z) < SD2::Places().AtTheRopes || !W->PadHeights.Contains(SD2::MatY - B.Y))
					{
						continue;                                    // not in this corner, or above / below the pads
					}
					Over = FMath::Max(Over, (X + Z) * InvSqrt2 + W->TorsoThickness[k] - Limit);
				}
				if (Over > Best.Size())
				{
					Best = FVector2D(-SX, -SZ) * InvSqrt2 * Over;    // PS1 (x, z), toward the ring
				}
			}
		}
		Back.Add(W, Best);
	}
	// grapple partners move as one, by the larger push of the two
	for (ASD2Wrestler* W : Wrestlers)
	{
		FVector2D P = Back[W];
		double Up = Above(W->Fighter);
		for (ASD2Wrestler* O : Wrestlers)
		{
			// (not with a partner up on the turnbuckle: he stays where the move holds him)
			const bool bPartnerUp = O->Fighter.AnchorY < SD2::MatY - 500 || W->Fighter.AnchorY < SD2::MatY - 500;
			if (O != W && !bPartnerUp && W->Fighter.IsLinkedTo(&O->Fighter))
			{
				P = Back[O].Size() > P.Size() ? Back[O] : P;
				Up = FMath::Max(Up, Above(O->Fighter));
			}
		}
		// PS1 x -> Unreal Y, PS1 z -> Unreal X
		W->CornerPushTarget = FVector(P.Y, P.X, 0.0) * SD2::UnitToCm;
		W->CornerPush = W->WasCut() ? W->CornerPushTarget : W->CornerPush;
		W->Raised.Frame(Up * SD2::UnitToCm);
	}
}

void ASD2Wrestler::Present(float Alpha)
{
	if (CVarSD2ShowCollision.GetValueOnGameThread() > 0)
	{
		DrawCollision();
	}
	const float A = bInterpolate ? FMath::Clamp(Alpha, 0.0f, 1.0f) : 1.0f;
	const FVector Location = FMath::Lerp(PrevLocation, TargetLocation, A);
	const float Yaw = PrevYaw + FMath::FindDeltaAngleDegrees(PrevYaw, TargetYaw) * A;
	const float Seconds = GetWorld() ? GetWorld()->GetDeltaSeconds() : 1.0f;
	CornerPush = FMath::VInterpTo(CornerPush, CornerPushTarget, Seconds, PadEase);
	Fighter.Drawn.Raised = Raised.Show(A, Seconds);
	const FVector Push = CornerPush + FVector(0.0, 0.0, Fighter.Drawn.Raised);
	SetActorLocationAndRotation(Location + Push, FRotator(0.0f, Yaw, 0.0f));
	if (const USD2ModelLight* Models = USD2ModelLight::Get(this))
	{
		Models->SetFirstBone(*Mesh, Fighter.BoneT[0]);
		for (USkeletalMeshComponent* Part : PartComponents)
		{
			if (Part)
			{
				Models->SetFirstBone(*Part, Fighter.BoneT[0]);
			}
		}
	}
	if (Anim)
	{
		Anim->SetAlpha(A);
		Anim->SmoothingHalfLife = PoseSmoothingSeconds;
		if (bHasHipsWorld)
		{
			FTransform Hips;
			Hips.Blend(PrevHipsWorld, CurHipsWorld, A);

			// inertialized motion change: the hips start where they were shown and ease into the move
			if (bHipsTransitionPending)
			{
				bHipsTransitionPending = false;
				HipsOffsetRot = (ShownHipsWorld.GetRotation() * Hips.GetRotation().Inverse()).GetNormalized();
				HipsOffsetPos = ShownHipsWorld.GetTranslation() - Hips.GetTranslation();
				HipsTransitionElapsed = 0.0f;
			}
			else if (GetWorld())
			{
				HipsTransitionElapsed += GetWorld()->GetDeltaSeconds();
			}
			if (HipsTransitionSeconds > 0.0f && HipsTransitionElapsed < HipsTransitionSeconds)
			{
				const float X = HipsTransitionElapsed / HipsTransitionSeconds;
				const float W = SD2TransitionWeight(X, bHipsEaseOut);
				Hips.SetRotation((FQuat::Slerp(FQuat::Identity, HipsOffsetRot, W) * Hips.GetRotation()).GetNormalized());
				Hips.AddToTranslation(HipsOffsetPos * W);
			}
			ShownHipsWorld = Hips;
			bHasShownHips = true;
			// the hips are placed in the game's world frame; the push rides on the actor
			FTransform Unpushed = GetActorTransform();
			Unpushed.AddToTranslation(-Push);
			Anim->SetHipsOverride(HipsLocalOf(Hips, HipsParentRef(), Unpushed));
		}
	}
}

void ASD2Wrestler::DrawCollision() const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	auto Draw = [World](const FVector& Psx, float Radius, const FColor& Color)
	{
		DrawDebugSphere(World, SD2::PsxToWorld(Psx), Radius * SD2::UnitToCm, 10, Color, false, -1.0f, 0, 0.5f);
	};
	// body push spheres (3, R / R-10 / R-20), hurt volumes, attack volumes while live, grab volume while live
	for (int32 k = 0; k < 3; ++k)
	{
		Draw(Fighter.Spheres[k], Fighter.BodyRadius - 10 * k, FColor(0, 160, 255));
	}
	TArray<FSD2Sphere> S;
	Fighter.BuildBodySpheres(S);
	for (const FSD2Sphere& Sp : S) Draw(Sp.Center, Sp.Radius, FColor::Green);
	if (Fighter.IsAttacking() && Fighter.AttackMask)
	{
		S.Reset();
		Fighter.BuildAttackSpheres(S);
		for (const FSD2Sphere& Sp : S) Draw(Sp.Center, Sp.Radius, FColor::Red);
	}
	if (const int32 Kind = Fighter.ActiveGrabKind())
	{
		S.Reset();
		Fighter.BuildGrabSpheres(Kind, S);
		for (const FSD2Sphere& Sp : S) Draw(Sp.Center, Sp.Radius, FColor::Yellow);
	}
}

void ASD2Wrestler::TickAfter(AActor* Driver)
{
	// otherwise the pose can be evaluated against last frame's placement: a one-frame lag that shows as
	// jitter whenever the base moves quickly under a compensating root (lunges, knock-backs, rebases)
	if (Driver)
	{
		Mesh->AddTickPrerequisiteActor(Driver);
	}
}

void ASD2Wrestler::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bDrivenByMatch)
	{
		return;
	}

	// standalone wrestler (no match): step itself
	const float Step = 1.0f / TickRate;
	Accumulator += FMath::Min(DeltaSeconds, 0.1f);                // a stall is not made up
	int32 Guard = 0;
	while (Accumulator >= Step && Guard++ < 3)
	{
		Accumulator -= Step;
		PollDebugPad();
		StepThink(OwnPass, { this }, FSD2MatchPads());
		StepFinish(OwnPass, { this });
	}
	if (Accumulator >= Step)
	{
		Accumulator = FMath::Fmod(Accumulator, Step);            // drop a backlog instead of fast-forwarding
	}
	Present(Accumulator / Step);
}

void ASD2Wrestler::DebugStartMove(int32 MotionId)
{
	if (Fighter.Opponent)
	{
		Fighter.DebugStartPaired(*Fighter.Opponent, MotionId);
	}
}

void ASD2Wrestler::DebugArmPin()
{
	Fighter.bPinArmed = true;
	if (Fighter.Opponent)
	{
		Fighter.Opponent->Stun = 300;
	}
}

void ASD2Wrestler::DebugStage(int32 X, int32 Z, int32 Facing, int32 Motion, int32 Stun, int32 RopeSide)
{
	const USD2StateMotions& Mo = SD2::Motions();
	Fighter.DebugPlace(X, Z, Facing, Mo.Corner.OnTop.Has(Motion));
	Fighter.RopeSide = RopeSide & 3;
	Fighter.Stun = 0;
	Fighter.bWhipped = false;
	Fighter.CornerRun = -1;
	Fighter.StartPlain(Motion >= 0 ? Motion : Fighter.IdleMotion());
	Fighter.Stun = Stun;
}

void ASD2Wrestler::DebugStageRoof(int32 X, int32 Z, int32 Facing, int32 Motion, int32 Stun)
{
	Fighter.DebugPlaceRoof(X, Z, Facing);
	Fighter.Stun = 0;
	Fighter.bWhipped = false;
	Fighter.CornerRun = -1;
	Fighter.StartPlain(Motion >= 0 ? Motion : Fighter.IdleMotion());
	Fighter.Stun = Stun;
}

FString ASD2Wrestler::GetDebugState() const
{
	return Fighter.DebugString() + FString::Printf(TEXT(" yaw=%.1f"), GetActorRotation().Yaw);
}
