// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Tests/SD2CombatTestCommandlet.h"

#if !UE_BUILD_SHIPPING                      // (the game as it goes out has the class, but no test)

#include "Algo/Count.h"
#include "SD2/Tests/SD2TestData.h"
#include "SD2/Data/SD2EntranceData.h"
#include "SD2/Data/SD2TitleData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Data/SD2RosterData.h"
#include "SD2/Data/SD2AiData.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Wrestler/SD2Wrestler.h"
#include "SD2/Entrance/SD2EntranceLights.h"
#include "SD2/Entrance/SD2EntrancePlanner.h"
#include "SD2/Arena/SD2RingSim.h"
#include "SD2/Match/SD2Match.h"
#include "SD2/Arena/SD2Prop.h"
#include "SD2/Arena/SD2ThrownOff.h"
#include "SD2/Match/Types/HellInACell/SD2Cell.h"
#include "SD2/Match/Types/Ladder/SD2Ladder.h"
#include "SD2/Core/SD2Rng.h"
#include "SD2/FrontEnd/SD2CardVersus.h"
#include "SD2/FrontEnd/SD2Matchup.h"
#include "SD2/FrontEnd/SD2MenuScreens.h"
#include "SD2/Data/SD2InputData.h"
#include "SD2/Input/SD2Pads.h"
#include "SD2/Match/SD2MatchSetup.h"
#include "SD2/Match/SD2MatchFeature.h"
#include "SD2/Data/SD2ItemData.h"
#include "SD2/Data/SD2MoveData.h"
#include "SD2/AI/SD2CpuController.h"
#include "SD2/Wrestler/SD2Hair.h"
#include "SD2/Tests/SD2PoseScan.h"
#include "SD2/Tests/SD2Replay.h"
#include "SD2/AI/SD2AIController.h"
#include "SD2/Match/SD2MatchGameMode.h"
#include "SD2/Match/Types/Hardcore/SD2Hardcore.h"
#include "SD2/Match/Types/Continuous/SD2ContinuousMatch.h"
#include "SD2/Match/Types/Tournament/SD2TournamentFeature.h"
#include "SD2/Match/Types/Continuous/SD2ContinuousFeatures.h"
#include "SD2/Match/Types/RunIns/SD2RunInFeature.h"
#include "SD2/Data/SD2HudData.h"
#include "SD2/HUD/SD2HudPainter.h"
#include "SD2/HUD/SD2PauseMenu.h"
#include "SD2/Data/SD2PauseData.h"
#include "SD2/Audio/SD2SoundMix.h"
#include "SD2/FrontEnd/SD2Options.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundClass.h"
#include "SD2/Effects/SD2Indicators.h"
#include "SD2/Data/SD2TeamData.h"
#include "SD2/Data/SD2TournamentData.h"
#include "SD2/Match/SD2Rankings.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Teams/SD2Teams.h"
#include "SD2/Save/SD2SaveGames.h"
#include "SD2/Save/SD2SaveSubsystem.h"
#include "SD2/Season/SD2SeasonSubsystem.h"
#include "SD2/Season/SD2SeasonShow.h"
#include "SD2/Data/SD2FrontEndData.h"
#include "SD2/Data/SD2PpvData.h"
#include "SD2/Data/SD2SeasonData.h"
#include "SD2/Ppv/SD2PpvRules.h"
#include "SD2/Data/SD2StoryData.h"
#include "SD2/Data/SD2MotionData.h"
#include "SD2/Match/SD2MatchView.h"
#include "SD2/Story/SD2ScenePlay.h"
#include "Algo/Transform.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Base64.h"
#include "SD2/Match/Types/Tournament/SD2Tournament.h"
#include "SD2/Match/Types/Rumble/SD2Rumble.h"
#include "SD2/Match/Types/Rumble/SD2RumbleFeature.h"
#include "SD2/FrontEnd/SD2CharacterSelect.h"
#include "SD2/FrontEnd/SD2SeasonPages.h"
#include "SD2/FrontEnd/SD2TeamScreens.h"
#include "SD2/Data/SD2SeasonScreensData.h"
#include "SD2/Arena/SD2StageObjects.h"
#include "SD2/Arena/SD2ArenaData.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/ForceFeedbackEffect.h"
#include "SD2/Motion/SD2AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Dom/JsonObject.h"
#include "JsonObjectConverter.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"

namespace
{
	int32 Failures = 0;
	/** checks that need a recording of the original game, in a copy of the project that came without them */
	int32 NotCompared = 0;
	/** -trace: every motion change of the test matches is written to the log */
	bool bTraceMotions = false;

	void Check(bool bOk, const FString& What)
	{
		if (!bOk && FSD2Recordings::bMissed)
		{
			++NotCompared;
			return;
		}
		UE_LOG(LogTemp, Display, TEXT("SD2COMBAT %s  %s"), bOk ? TEXT("ok  ") : TEXT("FAIL"), *What);
		Failures += bOk ? 0 : 1;
	}

	void Info(const FString& What)
	{
		UE_LOG(LogTemp, Display, TEXT("SD2COMBAT       %s"), *What);
	}

	/** the stables and the managers a new game of SD2 has: whoever is locked has not come yet */
	FSD2Teams TeamsOfANewGame()
	{
		FSD2Teams Teams;
		Teams.Begin();
		return Teams;
	}

	/** a world the behaviour trees can run in (a commandlet has none of its own) */
	UWorld* MakeAiWorld(const TCHAR* Name)
	{
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, Name);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
		World->CreateAISystem();
		World->InitializeActorsForPlay(FURL());
		World->BeginPlay();
		return World;
	}

	/** Most tests step the brains of the computer players themselves, without a controller for each: one controller runs the decision trees for all of them. */
	struct FTestDecider
	{
		UWorld* World = nullptr;
		ASD2AIController* Cpu = nullptr;

		FTestDecider()
		{
			World = MakeAiWorld(TEXT("SD2Decisions"));
			Cpu = World->SpawnActor<ASD2AIController>();
			Check(Cpu->StartTree(), TEXT("the computer players' behaviour tree runs"));
			FSD2CpuController::Decider = [this](FSD2CpuController& Brain) { Cpu->DecideFor(Brain); };
		}
		~FTestDecider()
		{
			Check(Cpu->TreeMisses == 0, FString::Printf(TEXT("every decision comes to its end in the tree (%d did not)"), Cpu->TreeMisses));
			FSD2CpuController::Decider = nullptr;
			World->DestroyWorld(false);
			GEngine->DestroyWorldContext(World);
		}
	};

	/** motion player events with only the frame jump (loops), like play_ticks in sd2anim */
	struct FLoopOnly : public ISD2MotionEvents
	{
		FSD2MotionRunner* Runner = nullptr;
		virtual bool HandleMotionEvents(const uint8* R, int32 L) override
		{
			if (L >= 2 && R[0] == 0x01)
			{
				Runner->Frame = R[1];
				return false;
			}
			return true;
		}
	};

	/** 1. bit-exact decode against the game's own code (RE/tools/ref_pose.py ran it: events stripped, frame by frame from a fresh pose) */
	void TestDecoder(const FString& RefPath)
	{
		FString Text;
		TSharedPtr<FJsonObject> Root;
		if (!FFileHelper::LoadFileToString(Text, *RefPath) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root))
		{
			Check(false, FString::Printf(TEXT("reference %s not readable"), *RefPath));
			return;
		}
		const FSD2MotionLibrary& Lib = FSD2MotionLibrary::Get();
		for (const auto& KV : Root->Values)
		{
			const uint32 Key = FParse::HexNumber(*KV.Key);
			const int32 Id = (Key >> 16) & 0x7FFF, Var = (Key >> 8) & 0xFF, Sel = Key & 0xFF;
			const TArray<TSharedPtr<FJsonValue>>& Ticks = KV.Value->AsArray();
			FSD2MotionPose Pose;
			Pose.bMirror = (Key >> 31) != 0;
			int32 Mismatch = 0, FirstBad = -1;
			for (int32 t = 0; t < Ticks.Num(); ++t)
			{
				int32 Len = 0;
				const uint8* C = Lib.GetFrame(Id, Var, Sel, t, Len);
				if (C && Len > 0)
				{
					int32 P = 0;
					while (P < Len && (C[P] & 0x80))
					{
						P += (C[P] + 1) & 0x7F;
					}
					if (P < Len)
					{
						Pose.Apply(C + P, Len - P);
					}
				}
				Pose.Step();

				const TSharedPtr<FJsonObject>& T = Ticks[t]->AsObject();
				const TArray<TSharedPtr<FJsonValue>>& RootV = T->GetArrayField(TEXT("root"));
				bool bOk = Pose.Root.X == (int32)RootV[0]->AsNumber() && Pose.Root.Y == (int32)RootV[1]->AsNumber() && Pose.Root.Z == (int32)RootV[2]->AsNumber();
				const TArray<TSharedPtr<FJsonValue>>& Mats = T->GetArrayField(TEXT("m"));
				for (int32 b = 0; b < 31 && bOk; ++b)
				{
					if (Mats[b]->IsNull()) continue;
					const TArray<TSharedPtr<FJsonValue>>& M = Mats[b]->AsArray();
					for (int32 i = 0; i < 9; ++i)
					{
						if (Pose.Locals[b].M[i] != (int32)M[i]->AsNumber())
						{
							bOk = false;
							break;
						}
					}
				}
				if (!bOk)
				{
					++Mismatch;
					if (FirstBad < 0) FirstBad = t;
				}
			}
			Check(Mismatch == 0, FString::Printf(TEXT("decode %s: %d ticks, %d mismatching (first %d)"), *KV.Key, Ticks.Num(), Mismatch, FirstBad));
		}
	}

	/** 2. the pose the game works out against the same frame of an idle loop as Unreal imported it with the model (export_wrestler.motion_clips) */
	void TestIdleLoop(const USD2WrestlerData& W, const FSD2Costume& Look, const UAnimSequence* Seq)
	{
		const FString Who = Look.FullBody.GetAssetName();
		if (!Seq || !Seq->GetSkeleton())
		{
			Check(false, Who + TEXT(": no skeleton for the idle loop"));
			return;
		}
		FSD2Fighter F;
		F.SetCharacter(W);
		const FSD2MotionLibrary& Lib = FSD2MotionLibrary::Get();
		const int32 Idle = F.Moveset[0];
		const int32 N = Lib.NumFrames(Idle, 0, 0);
		int32 Len = 0;
		const uint8* Last = Lib.GetFrame(Idle, 0, 0, N - 1, Len);
		const int32 LoopTo = (Last && Len >= 3 && Last[0] == 0x82 && Last[1] == 0x01) ? Last[2] : -1;
		if (LoopTo < 0)
		{
			Check(false, Who + TEXT(": the idle motion has no loop event"));
			return;
		}
		const int32 End = N - 1;
		const int32 Period = End - LoopTo;

		FSD2MotionRunner R;
		FLoopOnly Ev;
		Ev.Runner = &R;
		R.Start(Idle);
		for (int32 i = 0; i < 64; ++i) R.Tick(&Ev);
		R.Start(Idle);
		for (int32 i = 0; i <= End + Period; ++i) R.Tick(&Ev);

		FSD2BonePose Pose;
		Pose.FromMotionPose(R.Pose, Look.BoneOffsets[0]);
		const FReferenceSkeleton& Ref = Seq->GetSkeleton()->GetReferenceSkeleton();
		double Worst = 0.0;
		FString WorstBone;
		for (int32 b = 0; b < FSD2BonePose::NumBones; ++b)
		{
			const int32 SkelIndex = Ref.FindBoneIndex(FName(SD2BoneName(b)));
			if (SkelIndex == INDEX_NONE)
			{
				Check(false, FString::Printf(TEXT("%s: bone %s not in skeleton"), *Who, SD2BoneName(b)));
				continue;
			}
			FTransform T;
			Seq->GetBoneTransform(T, FSkeletonPoseBoneIndex(SkelIndex), 0.0, true);
			const double Deg = FMath::RadiansToDegrees(T.GetRotation().AngularDistance(Pose.Rotation[b]));
			if (Deg > Worst)
			{
				Worst = Deg;
				WorstBone = SD2BoneName(b);
			}
			if (b == 0)
			{
				const double D = FVector::Dist(T.GetTranslation(), Pose.HipsTranslation);
				Check(D < 0.2, FString::Printf(TEXT("%s: hips translation runtime %s clip %s (%.3f cm)"), *Who, *Pose.HipsTranslation.ToString(), *T.GetTranslation().ToString(), D));
			}
		}
		Check(Worst < 1.0, FString::Printf(TEXT("%s: bone rotations vs imported idle clip: worst %.3f deg (%s)"), *Who, Worst, *WorstBone));
	}

	/** Every idle loop in the project. An import of wrestlers brings one for each of their looks; when its leftovers are taken away, one stays
	 *  (sd2_import_tidy.py). */
	void TestConversion()
	{
		int32 NumLoops = 0;
		for (const USD2WrestlerData* W : SD2PlayableWrestlers())
		{
			TArray<const FSD2Costume*> Looks = { &W->RefereeCostume };
			for (const FSD2Costume& Costume : W->Costumes)
			{
				Looks.Add(&Costume);
			}
			for (const FSD2Costume* Look : Looks)
			{
				const FString Loop = Look->IsComplete() ? Look->FullBody.GetLongPackageName() + TEXT("Idle") : FString();
				if (!Loop.IsEmpty() && FPackageName::DoesPackageExist(Loop))
				{
					++NumLoops;
					TestIdleLoop(*W, *Look, LoadObject<UAnimSequence>(nullptr, *Loop));
				}
			}
		}
		Check(NumLoops > 0, FString::Printf(TEXT("%d imported idle loops to compare with"), NumLoops));
	}

	/** puts a thing down at (x, z): on the mat inside the ropes, else on the floor */
	static void PutThing(FSD2Prop& P, int32 X, int32 Z, int32 Facing = 0, int32 Motion = 0x5DC)
	{
		P.Location = FMath::Abs(X) <= 2880 && FMath::Abs(Z) <= 2880 ? 0 : 1;
		P.Record = 0;
		P.Start(Motion, P.Class);
		P.Place(X, Z, Facing);
		P.GameFrame({});
	}

	/** bodies run into it */
	static bool Collides(const FSD2Prop& P)
	{
		return (P.Flags & SD2Flags::Solid) && !(P.Flags & SD2Flags::NoCollide) && P.BodyRadius > 0;
	}

	/** two wrestlers stepping like a match (FSD2ObjectPass) */
	struct FMatch
	{
		FSD2Fighter A, B;
		FSD2RingSim Ring;
		FSD2Referee Ref;
		FSD2ObjectPass Pass;
		/** the referee's rules (null = the one-on-one defaults) */
		const FSD2MatchRules* RefRules = nullptr;
		TArray<int32> Sounds;
		FSD2AnnounceTable TableL, TableR;
		FSD2RingSteps StepsA, StepsB;
		TArray<FSD2Prop*> Props;
		/** the cage or the cell around them, and what hangs over the ring */
		FSD2Cell* Cage = nullptr;
		FSD2Prop* Title = nullptr;
		/** between the men and what stands around them */
		TFunction<void()> AfterMen;
		FString AFile = TEXT("TheRock");   // A / B wrestlers (default The Rock vs Stone Cold)
		FString BFile = TEXT("StoneCold");

		bool Setup(int32 AX, int32 BX, int32 AFacing = 3072, int32 BFacing = 1024, int32 Seed = 0)
		{
			bHavePrev = false;
			Pass = FSD2ObjectPass();
			A = FSD2Fighter(); B = FSD2Fighter();
			A.Index = Seed * 2; B.Index = Seed * 2 + 1;
			if (!SD2LoadWrestler(A, AFile) || !SD2LoadWrestler(B, BFile))
			{
				return false;
			}
			A.OnSound = [this](int32 Id, int32) { Sounds.Add(Id); };
			B.OnSound = [this](int32 Id, int32) { Sounds.Add(Id); };
			A.Opponent = &B; B.Opponent = &A;
			Ring = FSD2RingSim();
			A.Ring = &Ring; B.Ring = &Ring;
			Ref.Reset();
			Ref.OnSound = [this](int32 Id, int32) { Sounds.Add(Id); };
			// the stage 0 props
			TableL = FSD2AnnounceTable(); TableR = FSD2AnnounceTable();
			StepsA = FSD2RingSteps(); StepsB = FSD2RingSteps();
			TableL.Place(-1500, -7000, 0); TableR.Place(1500, -7000, 0);
			StepsA.Place(-3250, -3400, 512); StepsB.Place(3250, 3400, 2560);
			TableL.Slot = 6; TableR.Slot = 7; StepsA.Slot = 5; StepsB.Slot = 4;
			Props = { &StepsA, &StepsB, &TableL, &TableR };
			A.Props = &Props; B.Props = &Props;
			A.Init(AX, 0, AFacing);
			B.Init(BX, 0, BFacing);
			A.Index = 0; B.Index = 1;                                // (the seed only starts their own random numbers)
			A.TargetSlot = 1; B.TargetSlot = 0;
			A.Everyone = B.Everyone = { &A, &B };
			return true;
		}

		/** largest single-frame world move / turn of the hips (the whole body): a one-frame skew or
		 *  spin when a move ends shows up here; limb snaps authored into the motions do not */
		double MaxHipsMove = 0.0;
		double MaxHipsTurn = 0.0;
		FString MaxHipsTurnAt;
		FVector PrevHipsT[2];
		FSD2Mat3 PrevHipsR[2];
		bool bHavePrev = false;

		void Step(uint16 PadA = 0, uint16 PressA = 0, uint16 PadB = 0, uint16 PressB = 0)
		{
			Pass.SetFighters({ &A, &B });
			Pass.Think([&](FSD2Fighter& W) { if (&W == &A) W.Think(PadA, PressA); else W.Think(PadB, PressB); });
			if (AfterMen)
			{
				AfterMen();
			}
			Ref.Tick({ &A, &B }, RefRules ? *RefRules : FSD2MatchRules::Default());
			Pass.TickThings();
			Pass.Finish([&]
			{
				if (Cage)
				{
					Cage->Tick({ &A, &B }, Props);
				}
				Ring.Tick();
				if (Title)
				{
					Title->GameFrame({ &A, &B });
				}
			});
			FSD2Fighter* F[2] = { &A, &B };
			for (int32 w = 0; w < 2; ++w)
			{
				if (bHavePrev)
				{
					MaxHipsMove = FMath::Max(MaxHipsMove, FVector::Dist(F[w]->BoneT[0], PrevHipsT[w]));
					double Trace = 0.0;
					for (int32 i = 0; i < 9; ++i)
					{
						Trace += (double)PrevHipsR[w].M[i] * F[w]->BoneR[0].M[i] / (4096.0 * 4096.0);
					}
					const double Turn = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp((Trace - 1.0) * 0.5, -1.0, 1.0)));
					if (Turn > MaxHipsTurn)
					{
						MaxHipsTurn = Turn;
						MaxHipsTurnAt = F[w]->DebugString();
					}
				}
				PrevHipsT[w] = F[w]->BoneT[0];
				PrevHipsR[w] = F[w]->BoneR[0];
			}
			bHavePrev = true;
			++Ticks;
			for (int32 w = 0; bTraceMotions && w < 2; ++w)
			{
				const FIntVector Now(F[w]->Runner.Id, F[w]->Runner.Var, F[w]->Runner.Sel);
				if (Now != Traced[w])
				{
					Traced[w] = Now;
					Info(FString::Printf(TEXT("tick %d %c %s pad %x/%x side %d dir %d run %d push (%.0f, %.0f) rope %d apron %d wall %d"), Ticks, w ? 'B' : 'A',
						*F[w]->DebugString(), w ? PadB : PadA, w ? PressB : PressA, F[w]->RopeSide, F[w]->WhipDir, F[w]->CornerRun, F[w]->PushAccum.X,
						F[w]->PushAccum.Y, F[w]->bRopeContact, F[w]->bApronContact, F[w]->WallId));
				}
			}
		}
		int32 Ticks = 0;
		FIntVector Traced[2];

		/** run until a condition or a frame limit, logging both every Every frames */
		int32 RunUntil(TFunctionRef<bool()> Done, int32 Limit, int32 Every = 0, uint16 HoldB = 0)
		{
			for (int32 t = 0; t < Limit; ++t)
			{
				if (Done()) return t;
				Step(0, 0, HoldB, 0);
				if (Every > 0 && t % Every == 0)
				{
					Info(FString::Printf(TEXT("t=%3d A: %s"), t, *A.DebugString()));
					Info(FString::Printf(TEXT("      B: %s"), *B.DebugString()));
				}
			}
			return -1;
		}

		/** A holds the stick once he is in the move: the way he whips him. (On the first frames of the reach it would pick the move) */
		void StepWhip(uint16 Stick)
		{
			Step(A.State == ESD2FighterState::Paired ? Stick : 0, 0);
		}

		void Press(uint16 Buttons, uint16 Held = 0)
		{
			Step(Buttons | Held, Buttons);
		}
	};

	void TestFights()
	{
		FMatch M;
		if (!M.Setup(-450, 450))
		{
			Check(false, TEXT("fighters setup"));
			return;
		}

		// ---- strike: Cross, no direction -> moveset[14], Austin reacts
		M.Press(SD2Pad::Cross);
		Check(M.A.Runner.Id == M.A.Moveset[14], FString::Printf(TEXT("Cross starts strike %x (want moveset[14] %x)"), M.A.Runner.Id, M.A.Moveset[14]));
		M.RunUntil([&] { return M.A.HitsLanded > 0; }, 40);
		Check(M.A.HitsLanded == 1, FString::Printf(TEXT("strike connects: B %s"), *M.B.DebugString()));
		Check(M.B.State == ESD2FighterState::Action, TEXT("victim is reacting"));
		Check(M.Sounds.Num() > 0, FString::Printf(TEXT("sounds played: %d (%s)"), M.Sounds.Num(), *FString::JoinBy(M.Sounds, TEXT(","), [](int32 S) { return FString::FromInt(S); })));
		const int32 Back = M.RunUntil([&] { return M.A.State == ESD2FighterState::Free && M.B.State == ESD2FighterState::Free; }, 200);
		Check(Back >= 0, FString::Printf(TEXT("both back to idle after %d frames: A %s | B %s"), Back, *M.A.DebugString(), *M.B.DebugString()));

		// ---- block: Austin holds Square, Rock strikes
		M.Setup(-450, 450);
		for (int32 i = 0; i < 3; ++i) M.Step(0, 0, SD2Pad::Square, i == 0 ? SD2Pad::Square : 0);
		Check(M.B.State == ESD2FighterState::Blocking, TEXT("Square = block"));
		M.Step(SD2Pad::Cross, SD2Pad::Cross, SD2Pad::Square, 0);
		M.RunUntil([&] { return M.A.Touched.Num() > 0; }, 40, 0, SD2Pad::Square);
		Check(M.B.Runner.Id >= 0x280 && M.B.Runner.Id <= 0x283, FString::Printf(TEXT("blocked strike -> block reaction %x"), M.B.Runner.Id));

		// ---- grapple: Circle + Up (front) -> paired move moveset[4 + 3]; Austin stays on his feet
		M.Setup(-400, 400);
		M.Press(SD2Pad::Circle, SD2Pad::Up);
		Check(M.A.Runner.Id == 0xDC, TEXT("Circle = grapple attempt 0xDC"));
		M.RunUntil([&] { return M.A.State == ESD2FighterState::Paired; }, 20);
		const int32 WantUp = M.A.Moveset[4 + (4 >> 1) + 1];
		Check(M.A.State == ESD2FighterState::Paired && M.A.Runner.Id == WantUp && M.B.Runner.Sel == 1,
			FString::Printf(TEXT("grapple up -> %x sel %d / %x sel %d (want %x)"), M.A.Runner.Id, M.A.Runner.Sel, M.B.Runner.Id, M.B.Runner.Sel, WantUp));
		const int32 Done = M.RunUntil([&] { return M.A.State == ESD2FighterState::Free && M.B.State == ESD2FighterState::Free; }, 200);
		Check(Done >= 0, FString::Printf(TEXT("up grapple finishes, both standing: A %s | B %s"), *M.A.DebugString(), *M.B.DebugString()));

		// ---- grapple: Circle + Down -> moveset[5], ends with Austin on the mat
		M.Setup(-400, 400);
		M.Press(SD2Pad::Circle, SD2Pad::Down);
		M.RunUntil([&] { return M.A.State == ESD2FighterState::Paired; }, 20);
		const int32 Want = M.A.Moveset[4 + (0 >> 1) + 1];
		Check(M.A.State == ESD2FighterState::Paired && M.A.Runner.Id == Want && M.B.Runner.Sel == 1,
			FString::Printf(TEXT("grapple down -> %x sel %d / %x sel %d (want %x)"), M.A.Runner.Id, M.A.Runner.Sel, M.B.Runner.Id, M.B.Runner.Sel, Want));
		Info(FString::Printf(TEXT("after contact A: %s"), *M.A.DebugString()));
		Info(FString::Printf(TEXT("              B: %s"), *M.B.DebugString()));
		M.RunUntil([&] { return M.B.IsDown() || (M.B.Runner.Id >= 0x1C2 && M.B.Runner.Id <= 0x1C9); }, 200);
		M.RunUntil([&] { return M.A.State == ESD2FighterState::Free; }, 120);
		Check(M.MaxHipsMove < 450.0 && M.MaxHipsTurn < 60.0, FString::Printf(TEXT("no whole-body pops: hips move <= %.0f units/frame, turn <= %.1f deg/frame (at %s)"),
			M.MaxHipsMove, M.MaxHipsTurn, *M.MaxHipsTurnAt));
		Check(M.B.IsDown() || (M.B.Runner.Id >= 0x1C2 && M.B.Runner.Id <= 0x1C9), FString::Printf(TEXT("grapple puts Austin down: %s"), *M.B.DebugString()));
		Check(M.B.Hp[0] == 110 && M.B.Hp[1] == 120 && M.B.Hp[2] == 120 && M.B.Hp[3] == 120 && M.B.StunPower == 1,
			FString::Printf(TEXT("suplex damage: head 12 x 90%% (offence 3 vs defence 4) -> hp %d/%d/%d/%d, stun power %d"),
				M.B.Hp[0], M.B.Hp[1], M.B.Hp[2], M.B.Hp[3], M.B.StunPower));
		Check(SD2::DistXZ(M.A.RootWorld(), M.B.RootWorld()) < 2500, FString::Printf(TEXT("wrestlers stay together: %.0f apart"), SD2::DistXZ(M.A.RootWorld(), M.B.RootWorld())));

		// ---- ground strike while he is down
		M.RunUntil([&] { return M.A.State == ESD2FighterState::Free; }, 120);
		for (int32 i = 0; i < 12; ++i) M.Step();                 // turn toward him
		M.Press(SD2Pad::Cross);
		const int32 GroundStrike = M.A.Runner.Id;
		Check(GroundStrike == M.A.Moveset[0x24], FString::Printf(TEXT("Cross near a downed opponent -> ground strike %x (want %x)"), GroundStrike, M.A.Moveset[0x24]));
		M.RunUntil([&] { return M.A.State == ESD2FighterState::Free; }, 120);
		Check(M.A.HitsLanded == 1, FString::Printf(TEXT("ground strike connects (victim %x)"), M.B.Runner.Id));
		Info(FString::Printf(TEXT("after ground strike A: %s"), *M.A.DebugString()));
		Info(FString::Printf(TEXT("                    B: %s"), *M.B.DebugString()));

		// ---- get up
		const int32 Up = M.RunUntil([&] { return M.B.State == ESD2FighterState::Free; }, 400);
		Check(Up >= 0, FString::Printf(TEXT("Austin gets up and returns to idle (%d frames): %s"), Up, *M.B.DebugString()));

		// ---- Irish whip: Circle, no direction -> 0x320, Austin runs
		M.Setup(-400, 400);
		M.Press(SD2Pad::Circle);
		M.RunUntil([&] { return M.A.State == ESD2FighterState::Paired; }, 20);
		Check(M.A.Runner.Id == 0x320, FString::Printf(TEXT("no-direction grapple -> Irish whip 0x320 (got %x)"), M.A.Runner.Id));
		M.RunUntil([&] { return M.B.IsRunning(); }, 120, 10);
		Check(M.B.IsRunning() && M.B.State == ESD2FighterState::Free, FString::Printf(TEXT("whipped Austin runs: %s"), *M.B.DebugString()));
		{
			const int32 Hit = M.RunUntil([&] { return M.B.Runner.Id == 0x3C || M.B.Runner.Id == 0x70; }, 90);
			Check(Hit >= 0 && M.B.bWhipped, FString::Printf(TEXT("whipped Austin hits the ropes -> %x on side %d: %s"), M.B.Runner.Id, M.B.RopeSide, *M.B.DebugString()));
			const FSD2RingSim::FRope& Pushed = M.Ring.Ropes[M.B.RopeSide * 3 + 1];
			M.Step();
			M.Step();
			Check(Pushed.Slot[0].Count > 0, FString::Printf(TEXT("his rebound bends the middle rope: a=%d b=%d at vertex %d"), Pushed.Slot[0].CurA, Pushed.Slot[0].CurB, Pushed.Slot[0].Index));
			const int32 RunsBack = M.RunUntil([&] { return M.B.IsRunning(); }, 60);
			Check(RunsBack >= 0, FString::Printf(TEXT("and comes back running: %s"), *M.B.DebugString()));
		}

		// ---- run into the ropes: Triangle + Left runs at the -x ropes (side 1), rebound 0x3C, run back
		M.Setup(-400, 1500);
		M.Press(SD2Pad::Triangle, SD2Pad::Left);
		const int32 Reb = M.RunUntil([&] { return M.A.Runner.Id == 0x3C; }, 60, 0);
		Check(Reb >= 0 && M.A.RopeSide == 1, FString::Printf(TEXT("run into the ropes -> rebound 0x3C on side %d (frame %d): %s"), M.A.RopeSide, Reb, *M.A.DebugString()));
		double MaxBend = 0.0;
		const int32 Out = M.RunUntil([&] {
			for (int32 r = 0; r < 3; ++r) MaxBend = FMath::Max(MaxBend, (double)FMath::Abs(M.Ring.Ropes[3 + r].Slot[0].CurB));
			return M.A.IsRunning(); }, 60);
		Check(Out >= 0 && MaxBend > 200, FString::Printf(TEXT("rebound bends the ropes (max %.0f) and runs back out: %s"), MaxBend, *M.A.DebugString()));
		Check(FMath::Abs(M.A.Loco.Facing - 3072) < 0x80, FString::Printf(TEXT("running back toward the centre (facing %d)"), M.A.Loco.Facing));

		// ---- a slam onto the mat bounces it and plucks every rope (event 0x62 in the suplex)
		M.Setup(-400, 400);
		M.Press(SD2Pad::Circle, SD2Pad::Down);
		int32 MaxMat = 0;
		M.RunUntil([&] { MaxMat = FMath::Max(MaxMat, FMath::Abs(M.Ring.MatOffset)); return M.B.IsDown() || (M.B.Runner.Id >= 0x1C2 && M.B.Runner.Id <= 0x1C9); }, 200);
		int32 Ringing = 0;
		for (const FSD2RingSim::FRope& R : M.Ring.Ropes) Ringing += R.Slot[0].Count > 0 ? 1 : 0;
		Check(MaxMat > 20 && Ringing == 12, FString::Printf(TEXT("suplex bounces the mat (%d) and all ropes ring (%d / 12)"), MaxMat, Ringing));

		// ---- knocked into the ropes: Austin with his back to the -x ropes takes a punch -> 0x230 / 0x21E
		M.Setup(-1500, -2480, 1024, 3072);
		M.Press(SD2Pad::Cross);
		M.RunUntil([&] { return M.A.HitsLanded > 0; }, 40);
		Check(M.B.Runner.Id == 0x230 || M.B.Runner.Id == 0x21E, FString::Printf(TEXT("hit against the ropes -> rope reaction %x (side %d) victim centre %s attacker centre %s"),
			M.B.Runner.Id, M.B.RopeSide, *M.B.BodyCentre().ToString(), *M.A.BodyCentre().ToString()));

		// ---- side / rear hits use the angle tables: hit from behind
		M.Setup(-150, 450, 3072, 3072);                      // Austin faces away and taunts (keeps facing)
		M.Step(0, 0, SD2Pad::L2, SD2Pad::L2);
		Info(FString::Printf(TEXT("taunting B: %s"), *M.B.DebugString()));
		M.Press(SD2Pad::Cross);
		M.RunUntil([&] { return M.A.HitsLanded > 0; }, 40);
		const int32 R = M.B.Runner.Id;
		Check(R == 0x172 || R == 0x173 || R == 0x174 || R == 0x17C, FString::Printf(TEXT("strike from behind -> rear reaction %x (contact %s, angle %x, parts %x, victim root %s)"),
			R, *M.A.LastContact.ToString(), M.A.LastHitAngle, M.A.LastHitParts, *M.B.RootWorld().ToString()));

		// ---- body collision: walking into him does not pass through (three spheres, 3/8 push)
		M.Setup(-900, 0);
		double Closest = 1e9;
		for (int32 i = 0; i < 40; ++i)
		{
			M.Step(SD2Pad::Right, 0);
			Closest = FMath::Min(Closest, SD2::DistXZ(M.A.BodyCentre(), M.B.BodyCentre()));
		}
		Check(Closest > 450.0 && M.B.Loco.X > 0, FString::Printf(TEXT("body collision keeps them apart (closest centres %.0f), pushing him back (x %d)"), Closest, M.B.Loco.X));

		// ---- the ropes stop a walk at the rope line minus the body radius
		M.Setup(-1500, 1500);
		for (int32 i = 0; i < 40; ++i) M.Step(SD2Pad::Left, 0);
		Check(M.A.BodyCentre().X >= -2540.0 && M.A.BodyCentre().X <= -2400.0 && M.A.InRing(), FString::Printf(TEXT("walk into the ropes stops at -2530 (body centre x %.0f)"), M.A.BodyCentre().X));

		// ---- R1 + toward the ropes: leave the ring to the floor; R1 + toward the ring: climb back in
		M.Press(SD2Pad::R1, SD2Pad::Left);
		Check(M.A.Runner.Id == M.A.Moveset[73], FString::Printf(TEXT("R1 at the ropes -> exit motion %x"), M.A.Runner.Id));
		const int32 ExitDone = M.RunUntil([&] { return M.A.State == ESD2FighterState::Free; }, 150);
		Check(ExitDone >= 0 && M.A.Location == 1 && M.A.AnchorY == 0 && M.A.Loco.X < -3600, FString::Printf(TEXT("on the floor outside: %s"), *M.A.DebugString()));
		for (int32 i = 0; i < 20; ++i) M.Step(SD2Pad::Left, 0);
		Check(M.A.BodyCentre().X >= -6510.0 && M.A.Location == 1, FString::Printf(TEXT("walking outside stays in the arena (x %.0f)"), M.A.BodyCentre().X));
		for (int32 i = 0; i < 40; ++i) M.Step(SD2Pad::Right, 0);
		Check(M.A.BodyCentre().X <= -3590.0, FString::Printf(TEXT("the apron is solid from the floor (x %.0f)"), M.A.BodyCentre().X));
		M.Press(SD2Pad::R1, SD2Pad::Right);
		Check(M.A.Runner.Id == M.A.Moveset[72], FString::Printf(TEXT("R1 toward the ring -> entry motion %x"), M.A.Runner.Id));
		const int32 In = M.RunUntil([&] { return M.A.State == ESD2FighterState::Free; }, 150);
		Check(In >= 0 && M.A.Location == 0 && M.A.AnchorY == SD2::MatY, FString::Printf(TEXT("back in the ring: %s"), *M.A.DebugString()));

		// ---- hanging on the ropes and hit: sometimes over the top to the floor (0x21E), lands face down
		bool bOver = false;
		for (int32 Try = 0; Try < 12 && !bOver; ++Try)
		{
			M.Setup(-1750, -2100, 1024, 3072, Try);
			M.B.RopeSide = 1;
			M.B.PlayMotion(0x230);
			M.B.State = ESD2FighterState::Action;
			M.B.Stun = 200;                                   // dazed on the ropes until the stun runs out
			M.RunUntil([&] { return M.B.Runner.Id == 0x6E; }, 60);
			M.Press(SD2Pad::Cross);
			M.RunUntil([&] { return M.A.HitsLanded > 0; }, 40);
			bOver = M.B.Runner.Id == 0x21E;
		}
		Check(bOver, TEXT("a wrestler hanging on the ropes can be knocked over the top (0x21E)"));
		if (bOver)
		{
			M.RunUntil([&] { return M.B.Runner.Id == 1 || M.B.Runner.Id == 0x1C2 || M.B.Runner.Id == 0x1D6; }, 120);
			Check(M.B.Location == 1 && M.B.AnchorY == 0, FString::Printf(TEXT("he lands on the floor: %s"), *M.B.DebugString()));
		}

		// ---- the stun counter keeps a downed wrestler down, then he gets up
		M.Setup(-400, 400);
		M.B.Stun = 0;
		M.B.PlayMotion(0);                                      // lying face up (no stun yet: no sell)
		M.B.Stun = 50;
		int32 Waited = 0;
		while (M.B.Runner.Id == 0 && Waited < 200) { M.Step(); ++Waited; }
		Check(Waited >= 49 && Waited <= 55, FString::Printf(TEXT("down for the stun counter (50) -> got up after %d frames into %x"), Waited, M.B.Runner.Id));
	}

	/** a wrestler placed at a ground position / facing, optionally playing a motion with a stun count */
	void Stage(FSD2Fighter& F, int32 X, int32 Z, int32 Facing, int32 Motion = -1, int32 Stun = 0, int32 RopeSide = -1)
	{
		F.DebugPlace(X, Z, Facing, Motion == 0x99 || Motion == 0x9A);
		if (RopeSide >= 0)
		{
			F.RopeSide = RopeSide;
		}
		F.Stun = 0;
		if (Motion >= 0)
		{
			F.PlayMotion(Motion);
			F.State = ESD2FighterState::Action;
		}
		F.Stun = Stun;
	}

	bool InSet(int32 V, std::initializer_list<int32> Set)
	{
		for (int32 S : Set) if (S == V) return true;
		return false;
	}

	/** pins (cover, running-grapple pin loops, referee count / kick-out / pinfall) and downed-grab turn-overs */
	void TestPinsAndTurnOver()
	{
		FMatch M;
		static const uint16 Dirs[4] = { SD2Pad::Up, SD2Pad::Right, SD2Pad::Down, SD2Pad::Left };

		// ---- running-grapple pin (0x15B1: var 1 holds the pin and loops) ends instead of looping forever
		{
			M.Setup(-700, 700);
			M.A.DebugStartPaired(M.B, 0x15B1);
			const int32 T1 = M.RunUntil([&] { return M.A.Runner.Var == 1; }, 150);
			const bool bHold = (M.A.Flags & SD2Flags::HoldEnded) == SD2Flags::PinHold;
			int32 MaxCount = 0;
			const int32 T2 = M.RunUntil([&] { MaxCount = FMath::Max(MaxCount, M.Ref.Count); return M.A.Runner.Var != 1; }, 200);
			Check(T1 >= 0 && bHold && T2 >= 0 && M.A.Runner.Var == 2 && M.B.Runner.Var == 2,
				FString::Printf(TEXT("running-grapple pin 0x15B1: hold %d, released to var 2 after %d frames (count reached %d, armed %d): %s"),
					bHold, T2, MaxCount, M.A.bPinArmed, *M.A.DebugString()));
			Check(M.B.Decided == 0 || M.A.bPinArmed, TEXT("an unarmed pin is always kicked out"));
		}

		// ---- the same pin armed by the big-hit roll: the count reaches 3 = pinfall, the loser stays down
		{
			M.Setup(-700, 700);
			M.A.DebugStartPaired(M.B, 0x15B1);
			M.RunUntil([&] { return M.A.Runner.Var == 1; }, 150);
			M.A.bPinArmed = true;
			M.B.Stun = 300;
			const int32 T = M.RunUntil([&] { return M.Ref.Result != ESD2MatchResult::None; }, 200);
			Check(M.Ref.Result == ESD2MatchResult::Pinfall && M.Ref.Winner == M.A.Index && M.B.Decided == 3 && T >= 90 && T <= 100,
				FString::Printf(TEXT("armed pin: pinfall after %d frames (result %d, winner %d)"), T, (int32)M.Ref.Result, M.Ref.Winner));
			M.RunUntil([&] { return false; }, 200);
			Check(M.B.IsDown() || M.B.State != ESD2FighterState::Free, FString::Printf(TEXT("the pinned man stays down: %s"), *M.B.DebugString()));
		}

		// ---- downed grabs from every direction at the head and the feet of a face-up / face-down man:
		// covers start a count, mismatched moves turn him over first, every grab lines up 1500 from him
		int32 Covers = 0, TurnOvers = 0;
		for (int32 Mot : { 0, 1 })
		{
			for (int32 AtFeet = 0; AtFeet < 2; ++AtFeet)
			{
				for (int32 d = 0; d < 4; ++d)
				{
					M.Setup(-400, 400);
					int32 Turned = 0;
					M.A.OnNotify = [&](FName N, int32) { if (N == TEXT("TurnOver")) ++Turned; };
					M.B.Stun = 0;
					M.B.PlayMotion(Mot);
					M.B.State = ESD2FighterState::Down;
					M.B.Stun = 300;
					// he lies along z; stand off one end of him (head or feet), facing him
					M.B.Loco.Facing = 0;
					Stage(M.A, 400, AtFeet ? 1000 : -1000, AtFeet ? 0 : 0x800);
					for (int32 i = 0; i < 4; ++i) M.Step();
					M.Press(SD2Pad::Circle | Dirs[d], Dirs[d]);
					M.RunUntil([&] { return M.A.State == ESD2FighterState::Paired; }, 20);
					const int32 First = M.A.Runner.Id;
					const bool bCover = M.A.Moveset.IsValidIndex(27) && (First == M.A.Moveset[27] || First == M.A.Moveset[32]);
					auto IsTurnOver = [](int32 Id) { return Id == 0x41A || Id == 0x47E || Id == 0x3E8 || Id == 0x44C; };
					M.RunUntil([&] { return Turned > 0 || M.A.Runner.Frame > 12; }, 30);
					if (Turned)
					{
						++TurnOvers;
						const int32 T = M.RunUntil([&] { return !IsTurnOver(M.A.Runner.Id); }, 40);
						Check(T >= 0 && M.A.Runner.Id == First,
							FString::Printf(TEXT("turned over, %x starts again: %s"), First, *M.A.DebugString()));
					}
					for (int32 i = 0; i < 6; ++i) M.Step();
					const double D = FVector2D(M.A.Loco.X - M.B.Loco.X, M.A.Loco.Z - M.B.Loco.Z).Size();
					Info(FString::Printf(TEXT("downed grab %s %s dir %d: %x%s -> %x dist %.0f"), Mot == 0 ? TEXT("face up") : TEXT("face down"),
						AtFeet ? TEXT("feet") : TEXT("head"), d, First, Turned ? TEXT(" (turned over)") : TEXT(""), M.A.Runner.Id, D));
					if (bCover)
					{
						++Covers;
						const int32 T = M.RunUntil([&] { return M.Ref.State == 1; }, 60);
						const int32 T2 = M.RunUntil([&] { return M.Ref.State != 1; }, 120);
						Check(T >= 0 && T2 >= 0 && (M.B.Decided == 0 || M.A.bPinArmed),
							FString::Printf(TEXT("cover %x: count started (%d), ended (%d), decided %d armed %d"), First, T, T2, M.B.Decided, M.A.bPinArmed));
					}
					if (!bCover && M.A.State == ESD2FighterState::Paired && M.A.Runner.Id >= 0x500)
					{
						Check(FMath::Abs(D - 1500.0) < 40.0 || D < 1200.0,
							FString::Printf(TEXT("downed grab %x lines up with him (%.0f)"), M.A.Runner.Id, D));
					}
				}
			}
		}
		Check(Covers > 0, FString::Printf(TEXT("covers found among the downed grabs (%d)"), Covers));
		Info(FString::Printf(TEXT("turn-overs among the downed grabs: %d"), TurnOvers));

		// ---- special meter: damage dealt fills it, a full meter stores a special
		{
			M.Setup(-400, 400);
			M.A.SpecialMaxStock = 1;
			M.A.GainSpecial(120);                                  // ((120 * 100 / 240) * 2) >> 1 = 50
			const int32 Half = M.A.SpecialMeter;
			M.A.GainSpecial(120);
			Check(Half == 50 && M.A.SpecialStock == 1 && M.A.SpecialMeter == 0,
				FString::Printf(TEXT("special meter: 50 after 120 damage, stored at 100 (stock %d meter %d)"), M.A.SpecialStock, M.A.SpecialMeter));
			M.A.GainSpecial(120);
			Check(M.A.SpecialMeter == 0, TEXT("a full stock stops the meter"));
		}

		// ---- the finisher (slot 3) on L1 when its situation is on; the victim may burn a special against it
		{
			M.Setup(-500, 500);
			const int32 F = M.A.Moveset[3];
			M.A.SpecialMaxStock = M.A.SpecialStock = 1;
			M.B.SpecialMaxStock = M.B.SpecialStock = 1;
			// the situation by the finisher's id range: a dazed man (motion 3) in front / from behind, or lying
			const bool bBehind = (uint32)(F - 0x14B4) <= 199;
			const bool bLying = (uint32)(F - 0x173E) < 0x96 || (uint32)(F - 0x17D4) < 199;
			Stage(M.B, 500, 0, bBehind || bLying ? 3072 : 1024, bLying ? 0 : 3, 300);
			for (int32 i = 0; i < 3; ++i) M.Step();
			const bool bReady = M.A.bSpecialReady;
			M.Press(SD2Pad::L1);
			Check(bReady && M.A.Runner.Id == F && M.A.SpecialStock == 0 && M.B.SpecialBurnWindow > 0,
				FString::Printf(TEXT("finisher %x: ready %d, L1 starts it (%s), stock %d, burn window %d"), F, bReady, *M.A.DebugString(),
					M.A.SpecialStock, M.B.SpecialBurnWindow));
			M.Step(0, 0, SD2Pad::L1, SD2Pad::L1);
			const int32 Hp = M.B.Hp[0] + M.B.Hp[1] + M.B.Hp[2] + M.B.Hp[3];
			M.RunUntil([&] { return M.A.State != ESD2FighterState::Paired; }, 300);
			Check((M.B.Flags & SD2Flags::SpecialBurned) || M.B.SpecialStock == 0, TEXT("the victim spent his special against it"));
			Check(M.B.Hp[0] + M.B.Hp[1] + M.B.Hp[2] + M.B.Hp[3] == Hp,
				FString::Printf(TEXT("a burned finisher does no damage (hp %d -> %d)"), Hp, M.B.Hp[0] + M.B.Hp[1] + M.B.Hp[2] + M.B.Hp[3]));
		}

		// ---- the People's Elbow (5C 0F): both placed at the fixed spots (Rock z +750, Austin z -750, facing -z, rope
		// side 0); Rock's run bounces off the side ropes (rope tracks on sides +1 / +3 = the -x and +x ropes) and stays
		// inside them
		{
			M.Setup(-500, 500);
			M.A.SpecialMaxStock = M.A.SpecialStock = 1;
			Stage(M.B, 1700, 900, 3072, 0, 400);
			Stage(M.A, 700, 900, 3072);
			for (int32 i = 0; i < 3; ++i) M.Step();
			M.Press(SD2Pad::L1);
			const bool bStarted = M.A.Runner.Id == 0x173E;
			const int32 Put[2] = { M.A.Placements, M.B.Placements };
			M.Step();
			const bool bPlaced = M.A.Loco.X == 0 && M.A.Loco.Z == 750 && M.B.Loco.X == 0 && M.B.Loco.Z == -750 && M.A.Loco.Facing == 0;
			Check(M.A.Placements == Put[0] + 1 && M.B.Placements == Put[1] + 1, TEXT("shown: the People's Elbow puts both men there at once, nobody slides over"));
			double MinX = 1e9, MaxX = -1e9;
			int32 BendL = 0, BendR = 0;
			for (int32 t = 0; t < 600 && M.A.Runner.Id == 0x173E; ++t)
			{
				M.Step();
				MinX = FMath::Min(MinX, M.A.BodyCentre().X);
				MaxX = FMath::Max(MaxX, M.A.BodyCentre().X);
				for (int32 r = 0; M.A.Runner.Var == 1 && r < 3; ++r)
				{
					// the run (var 1) pushes the side ropes it runs into (the mat-impact pluck comes later, 200)
					const FSD2RingSim::FRope& L = M.Ring.Ropes[1 * 3 + r];
					const FSD2RingSim::FRope& R = M.Ring.Ropes[3 * 3 + r];
					BendL = FMath::Max(BendL, FMath::Abs(L.Slot[0].CurA) + FMath::Abs(L.Slot[0].CurB));
					BendR = FMath::Max(BendR, FMath::Abs(R.Slot[0].CurA) + FMath::Abs(R.Slot[0].CurB));
				}
			}
			Check(bStarted && bPlaced && MinX > -3000.0 && MaxX < 3000.0 && (MinX < -2000.0 || MaxX > 2000.0) && BendL > 220 && BendR > 80,
				FString::Printf(TEXT("People's Elbow: started %d, placed %d, run x %.0f..%.0f (ropes at +-2880), rope bend -x %d / +x %d"),
					bStarted, bPlaced, MinX, MaxX, BendL, BendR));
		}

		// ---- dives face the target at take-off (FUN_8004AA4C): on top facing out (as after a run-up), the man inside
		// -> the dive goes into the ring at him; the man outside -> it goes outside
		for (int32 Case = 0; Case < 2; ++Case)
		{
			M.Setup(-400, 400);
			const int32 OutFacing = FSD2Locomotion::AngleToward(-2650, -2650, -4000, -4000);
			Stage(M.A, -2650, -2650, OutFacing, 0x9A);
			if (Case == 0) Stage(M.B, -1300, -1300, 512, 0, 300);
			else Stage(M.B, -4300, -4300, 512, 0, 300);
			for (int32 i = 0; i < 4; ++i) M.Step();
			M.Press(SD2Pad::Cross);
			M.Step();
			const int32 Want = FSD2Locomotion::AngleToward(FMath::RoundToInt(M.A.BoneT[0].X), FMath::RoundToInt(M.A.BoneT[0].Z),
				FMath::RoundToInt(M.B.BoneT[0].X), FMath::RoundToInt(M.B.BoneT[0].Z));
			const int32 Dive = M.A.Runner.Id;
			const bool bBack = Dive >= 0xE10 && Dive <= 0xE41;
			const int32 Err = FMath::Abs((int32)(((M.A.Loco.Facing - Want - (bBack ? 0x800 : 0) + 0x800) & 0xFFF) - 0x800));
			double Closest = 1e9;
			bool bPaired = false;
			for (int32 t = 0; t < 120 && M.A.Runner.Id == Dive; ++t)
			{
				M.Step();
				Closest = FMath::Min(Closest, FVector2D(M.A.BoneT[0].X - M.B.BoneT[0].X, M.A.BoneT[0].Z - M.B.BoneT[0].Z).Size());
			}
			bPaired = M.A.State == ESD2FighterState::Paired || M.B.Deeds.HitsTaken > 0;
			Check(Dive >= 0xDAC && Dive <= 0xE73 && Err < 0x60 && (Closest < 1200.0 || bPaired),
				FString::Printf(TEXT("dive %x off the top (facing out) at a man %s: faces him (err %x), comes within %.0f, hit/paired %d -> %s"),
					Dive, Case == 0 ? TEXT("in the ring") : TEXT("outside"), Err, Closest, bPaired, *M.A.DebugString()));
		}

		// ---- the Cross combo: slot 14, then 74 and 75 when Cross is pressed before each chain frame (both wrestlers;
		// Austin's second hit is a mirrored id)
		for (int32 w = 0; w < 2; ++w)
		{
			M.Setup(-1500, 1500);
			FSD2Fighter& F = w == 0 ? M.A : M.B;
			auto Press = [&](uint16 B) { if (w == 0) M.Step(B, B); else M.Step(0, 0, B, B); };
			for (int32 i = 0; i < 3; ++i) M.Step();
			Press(SD2Pad::Cross);
			TArray<int32> Seen = { F.Runner.Id };
			bool bMirrorSeen = false;
			int32 Starts = F.MotionStarts;
			for (int32 t = 0; t < 120 && Seen.Num() < 3; ++t)
			{
				Press(t % 4 == 0 ? SD2Pad::Cross : 0);
				if (F.MotionStarts != Starts && F.State == ESD2FighterState::Action)
				{
					Starts = F.MotionStarts;
					Seen.Add(F.Runner.Id);
					bMirrorSeen |= F.Runner.Pose.bMirror;
				}
			}
			const int32 Want[3] = { F.Moveset[14] & 0x7FFF, F.Moveset[74] & 0x7FFF, F.Moveset[75] & 0x7FFF };
			const bool bMirrorWanted = ((F.Moveset[74] | F.Moveset[75]) & 0x8000) != 0;
			Check(Seen.Num() == 3 && Seen[0] == Want[0] && Seen[1] == Want[1] && Seen[2] == Want[2] && bMirrorSeen == bMirrorWanted,
				FString::Printf(TEXT("combo %d: %x %x %x (want %x %x %x), mirrored hit %d (want %d)"), w,
					Seen.IsValidIndex(0) ? Seen[0] : -1, Seen.IsValidIndex(1) ? Seen[1] : -1, Seen.IsValidIndex(2) ? Seen[2] : -1,
					Want[0], Want[1], Want[2], bMirrorSeen, bMirrorWanted));
		}

		// ---- taunts charge the meter (+K = 2 at NORMAL)
		{
			M.Setup(-1500, 1500);
			for (int32 i = 0; i < 3; ++i) M.Step();
			M.Press(SD2Pad::L2);
			Check(M.A.Runner.Id == M.A.Moveset[1] && M.A.SpecialMeter == 2,
				FString::Printf(TEXT("taunt (slot 1 %x) plays %x and charges the meter to %d"), M.A.Moveset[1], M.A.Runner.Id, M.A.SpecialMeter));
		}
	}

	/** the floor: barricades, the announce table, the ring steps (RE/barricade_table_findings.md) */
	void TestFloorProps()
	{
		FMatch M;
		auto ToFloor = [&](FSD2Fighter& F, int32 X, int32 Z, int32 Facing)
		{
			Stage(F, X, Z, Facing);
		};

		// ---- own run into the barricade: stops at once (0x32 var 2), no crash
		{
			M.Setup(-400, 400);
			ToFloor(M.A, -4600, 2000, 1024);                         // facing -x
			ToFloor(M.B, 4600, 2000, 1024);
			M.Step();
			M.Press(SD2Pad::Triangle, SD2Pad::Left);
			int32 MinX = 0;
			const int32 T = M.RunUntil([&] { MinX = FMath::Min(MinX, M.A.Loco.X); return M.A.Runner.Id == 0x32 && M.A.Runner.Var == 2; }, 90, 0, 0);
			Check(T >= 0 && MinX > -6800, FString::Printf(TEXT("own run into the barricade stops (0x32 var 2) at x %d after %d frames: %s"), MinX, T, *M.A.DebugString()));
		}

		// ---- Irish whip into the barricade (away from it, so no barricade special): 0x298 crash with self damage
		{
			M.Setup(-400, 400);
			ToFloor(M.A, -4300, 2600, 1024);                         // facing -x, at him
			ToFloor(M.B, -4800, 2600, 3072);
			M.Step();
			const int32 Hp = M.B.Hp[0] + M.B.Hp[1] + M.B.Hp[2] + M.B.Hp[3];
			M.Press(SD2Pad::Circle);
			int32 Crash = -1;
			for (int32 t = 0; t < 160 && Crash < 0; ++t)
			{
				M.StepWhip(SD2Pad::Left);
				if (M.B.Runner.Id == 0x298) Crash = t;
			}
			M.RunUntil([&] { return M.B.Runner.Id != 0x298; }, 60);
			Check(Crash >= 0 && M.B.Hp[0] + M.B.Hp[1] + M.B.Hp[2] + M.B.Hp[3] < Hp,
				FString::Printf(TEXT("whipped into the barricade -> 0x298 crash (frame %d), hurts himself (hp %d -> %d): %s"), Crash, Hp,
					M.B.Hp[0] + M.B.Hp[1] + M.B.Hp[2] + M.B.Hp[3], *M.B.DebugString()));
		}

		// ---- the barricade special 0x532: whipped toward the barricade from within 800 of it
		{
			M.Setup(-400, 400);
			ToFloor(M.A, -6000, 2600, 3072);                         // A faces the ring (+x), side 1 (-x)
			ToFloor(M.B, -5550, 2600, 1024);
			M.Step();
			M.Press(SD2Pad::Circle);
			const int32 T = M.RunUntil([&] { return M.A.Runner.Id == 0x532; }, 40, 5, 0);
			Check(T >= 0 && M.B.Runner.Id == 0x532, FString::Printf(TEXT("whip at the barricade from close -> barricade special 0x532: A %s"), *M.A.DebugString()));
		}

		// ---- run into the announce table: climbs on (0x629 -> 0x628, 1000 up), hops down with R1
		{
			M.Setup(-400, 400);
			ToFloor(M.A, -1500, -4600, 0);                           // facing -z, toward the table
			ToFloor(M.B, 2500, -4600, 0);
			M.Step();
			M.Press(SD2Pad::Triangle, SD2Pad::Down);
			const int32 T = M.RunUntil([&] { return M.A.Runner.Id == 0x628; }, 120, 0, 0);
			Check(T >= 0 && M.A.AnchorY == -1000 && M.TableL.bOccupied, FString::Printf(TEXT("run into the table -> climbs on and stands 1000 up (0x628): %s"), *M.A.DebugString()));
			M.Press(SD2Pad::R1);
			const int32 Down = M.RunUntil([&] { return M.A.State == ESD2FighterState::Free; }, 90, 0, 0);
			Check(Down >= 0 && M.A.AnchorY == 0 && !M.TableL.bOccupied, FString::Printf(TEXT("R1 hops down off the table: %s"), *M.A.DebugString()));
		}

		// ---- whipped onto the table: 0x623 / 0x627 -> lying on it (0x622); a grapple puts him through it for good
		{
			M.Setup(-400, 400);
			ToFloor(M.A, -1500, -4300, 0);                           // facing -z, at him
			ToFloor(M.B, -1500, -4800, 0);
			M.Step();
			M.Press(SD2Pad::Circle);
			int32 On = -1;
			for (int32 t = 0; t < 160 && On < 0; ++t)
			{
				M.StepWhip(SD2Pad::Down);
				if (M.B.Runner.Id == 0x622) On = t;
			}
			Check(On >= 0, FString::Printf(TEXT("whipped onto the table -> lying on it (0x622): %s"), *M.B.DebugString()));
			// walk up and grab him
			ToFloor(M.A, M.B.Loco.X, M.B.Loco.Z + 900, 0);
			M.B.Stun = 300;
			M.Step();
			M.Press(SD2Pad::Circle);
			const int32 Spot = M.RunUntil([&] { return M.A.Runner.Id == 0x62C || M.A.Runner.Id == 0x62F || M.A.Runner.Id == 0x62E; }, 20, 0, 0);
			const int32 Broke = M.RunUntil([&] { return M.TableL.Record == 1; }, 200, 0, 0);
			M.Step();                                                // (it looks at its own shape when its next frame begins)
			Check(Spot >= 0 && Broke >= 0 && !Collides(M.TableL), FString::Printf(TEXT("grab on the table -> %x, the table breaks (frame %d) and stops colliding"), M.A.Runner.Id, Broke));
			M.RunUntil([&] { return M.A.State == ESD2FighterState::Free; }, 600, 0, 0);
			Check(M.TableL.Record == 1, TEXT("the broken table stays broken"));
		}

		// ---- whipped into the ring steps: 0x29F, the steps are knocked loose and come to rest
		{
			M.Setup(-400, 400);
			ToFloor(M.A, -4600, -1900, 0xE00);                       // facing down-right, at him
			ToFloor(M.B, -4250, -2250, 0x600);
			M.Step();
			M.Press(SD2Pad::Circle);
			int32 Hit = -1;
			for (int32 t = 0; t < 160 && Hit < 0; ++t)
			{
				M.StepWhip(SD2Pad::Down | SD2Pad::Right);
				if (M.B.Runner.Id == 0x29F) Hit = t;
			}
			M.RunUntil([&] { return false; }, 30);
			Check(Hit >= 0 && M.StepsA.GetState() == ESD2PropState::Resting, FString::Printf(TEXT("whipped into the steps -> 0x29F (frame %d), steps knocked loose (state %d): %s"),
				Hit, (int32)M.StepsA.GetState(), *M.B.DebugString()));
		}

		// ---- the loose steps: R1 (no stick) picks them up (0xE1 -> 0x5E4 -> carry idle 0x5DE), they walk with him,
		// Cross swings them into him, Square throws them (fly, land, rest), R1 picks them up again
		{
			FSD2RingSteps& S = M.StepsA;
			M.B.Opponent = nullptr;                                  // keep him out of the way while A collects them
			ToFloor(M.B, -1500, -6000, 0);
			ToFloor(M.A, S.X, S.Z - 900, 0x400);                    // on the floor beside them, facing away
			Info(FString::Printf(TEXT("loose steps at (%d, %d) loc %d"), S.X, S.Z, S.Location));
			M.RunUntil([&] { return M.B.State == ESD2FighterState::Free; }, 200);
			M.B.Opponent = &M.A;
			M.Step();
			M.Press(SD2Pad::R1);
			const int32 Turn = M.A.Runner.Id;
			const int32 Got = M.RunUntil([&] { return M.A.Carried() == &S; }, 60);
			const int32 Idle = M.RunUntil([&] { return M.A.Runner.Id == 0x5DE; }, 90);
			Check(Turn == 0xE1 && Got >= 0 && Idle >= 0 && S.GetState() == ESD2PropState::Carried,
				FString::Printf(TEXT("R1 by the loose steps -> %x, picked up (frame %d), carry idle (frame %d), state %d: %s"),
					Turn, Got, Idle, (int32)S.GetState(), *M.A.DebugString()));

			// walk with them
			const FVector From = M.A.BoneT[0];
			int32 Walk = -1;
			for (int32 t = 0; t < 30; ++t)
			{
				M.Step(SD2Pad::Right, 0);
				if (M.A.Runner.Id >= 0x5DF && M.A.Runner.Id <= 0x5E2) Walk = M.A.Runner.Id;
			}
			const double Moved = FVector2D(M.A.BoneT[0].X - From.X, M.A.BoneT[0].Z - From.Z).Size();
			const double Held = FVector2D(S.ModelT.X - M.A.BoneT[0].X, S.ModelT.Z - M.A.BoneT[0].Z).Size();
			Check(Walk >= 0 && Moved > 1000.0 && Held < 900.0 && M.A.Carried() == &S,
				FString::Printf(TEXT("carry walk %x: moved %.0f, steps %.0f from him: %s"), Walk, Moved, Held, *M.A.DebugString()));

			// swing at him
			{
				int32 Sn, Cs;
				SD2::SinCos(M.A.Loco.Facing, Sn, Cs);
				ToFloor(M.B, M.A.Loco.X + ((-Sn * 600) >> 12), M.A.Loco.Z + ((-Cs * 600) >> 12), (M.A.Loco.Facing + 0x800) & 0xFFF);
			}
			M.Step();
			M.Press(SD2Pad::Cross);
			const int32 Swing = M.A.Runner.Id;
			const int32 Taken = M.B.Deeds.HitsTaken;
			const int32 Hit = M.RunUntil([&] { return M.B.Deeds.HitsTaken > Taken; }, 45);
			const int32 Back = M.RunUntil([&] { return M.A.Runner.Id == 0x5DE || !M.A.Carried(); }, 120);
			Check(Swing >= 0x5E8 && Swing <= 0x5EB && Hit >= 0 && Back >= 0 && M.A.Carried() == &S,
				FString::Printf(TEXT("Cross with the steps -> swing %x, hits him (frame %d), still holding them (%d): B %s"),
					Swing, Hit, M.A.Carried() == &S, *M.B.DebugString()));

			// throw them
			M.RunUntil([&] { return M.B.State == ESD2FighterState::Free; }, 300);
			ToFloor(M.B, -1500, -6000, 0);
			M.Step();
			const FVector Thrower = M.A.BoneT[0];
			M.Press(SD2Pad::Square);
			const int32 Throw = M.A.Runner.Id;
			const int32 Flew = M.RunUntil([&] { return S.GetState() == ESD2PropState::Flying; }, 40);
			const int32 Rest = M.RunUntil([&] { return S.GetState() == ESD2PropState::Resting; }, 120);
			const double Far = FVector2D(S.X - Thrower.X, S.Z - Thrower.Z).Size();
			Check(Throw == 0x5E5 && Flew >= 0 && Rest >= 0 && Far > 800.0 && !M.A.Carried(),
				FString::Printf(TEXT("Square -> throw %x, steps fly (frame %d) and rest (frame %d) %.0f away at y %d"), Throw, Flew, Rest, Far, S.Y));

			// pick them up again
			M.RunUntil([&] { return M.A.State == ESD2FighterState::Free; }, 200);
			ToFloor(M.A, S.X - 800, S.Z, 0xC00);
			M.Step();
			M.Press(SD2Pad::R1);
			const int32 Again = M.RunUntil([&] { return M.A.Carried() == &S; }, 60);
			Check(Again >= 0, FString::Printf(TEXT("thrown steps can be picked up again (frame %d): %s"), Again, *M.A.DebugString()));

			// getting hit drops them
			M.RunUntil([&] { return M.A.Runner.Id == 0x5DE; }, 90);
			M.A.TakeItemHit(&M.B, M.A.BodyCentre(), 0x3);
			M.Step();
			M.RunUntil([&] { return S.GetState() == ESD2PropState::Resting; }, 120);
			Check(!M.A.Carried() && S.GetState() == ESD2PropState::Resting,
				FString::Printf(TEXT("hit while carrying -> the steps fall and rest (state %d): %s"), (int32)S.GetState(), *M.A.DebugString()));
		}
	}

	void TestCornersAndRopes()
	{
		FMatch M;
		const int32 Face0 = FSD2Locomotion::AngleToward(-2300, -2300, 0, 0);   // from corner 0 toward the centre

		// ---- two-stage throw (Rock's 0x1393): the victim is thrown, falls under gravity, lands and stays down
		{
			M.Setup(-400, 400);
			M.Press(SD2Pad::Circle, SD2Pad::Right);
			M.RunUntil([&] { return M.A.State == ESD2FighterState::Paired; }, 20);
			Check(M.A.Runner.Id == 0x1393, FString::Printf(TEXT("Circle + Right -> slot 8 throw 1393 (got %x)"), M.A.Runner.Id));
			bool b110 = false, b111 = false, b112 = false, bStood = false;
			int32 Fall = 0, MaxMat = 0;
			M.RunUntil([&] {
				b110 |= M.B.Runner.Var == 110; b112 |= M.B.Runner.Var == 112;
				if (M.B.Runner.Var == 111) { b111 = true; ++Fall; }
				bStood |= M.B.State == ESD2FighterState::Free;
				MaxMat = FMath::Max(MaxMat, FMath::Abs(M.Ring.MatOffset));
				return M.B.Runner.Id != 0x1393; }, 200);
			Check(b110 && b111 && b112 && Fall > 0 && Fall < 40, FString::Printf(TEXT("thrown victim: take-off 110, ballistic 111 (%d frames), landing 112"), Fall));
			Check(!bStood && (M.B.IsDown() || (M.B.Runner.Id >= 0x1C2 && M.B.Runner.Id <= 0x1C9)) && MaxMat > 20,
				FString::Printf(TEXT("he lands on his back and stays down (mat bounce %d): %s"), MaxMat, *M.B.DebugString()));
			Check(M.B.Hp[0] < 120 || M.B.Hp[1] < 120 || M.B.Hp[2] < 120 || M.B.Hp[3] < 120, TEXT("the throw's damage hits him in the air"));
		}

		// ---- Irish whip into a corner: a diagonal at frame 9 aims the run at that corner
		{
			M.Setup(-400, 400);
			M.Press(SD2Pad::Circle);
			int32 Hit = -1;
			for (int32 t = 0; t < 160 && Hit < 0; ++t)
			{
				M.StepWhip(SD2Pad::Up | SD2Pad::Right);
				if (InSet(M.B.Runner.Id, { 0x276, 0x277, 0x246 })) Hit = t;
			}
			Check(Hit >= 0, FString::Printf(TEXT("whipped into corner 2 -> %x at %d (corner run %d): %s"), M.B.Runner.Id, Hit, M.B.CornerRun, *M.B.DebugString()));
			M.RunUntil([&] { return InSet(M.B.Runner.Id, { 0x96, 0x97, 0x98 }); }, 60);
			Check(InSet(M.B.Runner.Id, { 0x96, 0x97, 0x98 }) && M.B.CornerIdx == 2 && (M.B.Flags & SD2Flags::Corner),
				FString::Printf(TEXT("dazed in the corner %d: %s"), M.B.CornerIdx, *M.B.DebugString()));
		}

		// ---- first hit near a free corner: 0x276 (back to it) / 0x277 (facing it)
		{
			M.Setup(-400, 400);
			const int32 FaceIn = FSD2Locomotion::AngleToward(2350, 2350, 0, 0);
			Stage(M.B, 2350, 2350, FaceIn);
			Stage(M.A, 1800, 1800, FSD2Locomotion::AngleToward(1800, 1800, 2350, 2350));
			M.Press(SD2Pad::Cross);
			M.RunUntil([&] { return M.A.HitsLanded > 0; }, 40);
			Check(M.B.Runner.Id == 0x276, FString::Printf(TEXT("punch near the corner, back to it -> 276 (got %x)"), M.B.Runner.Id));
			M.RunUntil([&] { return M.B.Runner.Id == 0x96; }, 60);
			Check(M.B.Runner.Id == 0x96, FString::Printf(TEXT("then dazed against the buckle 0x96: %s"), *M.B.DebugString()));
		}

		// ---- hits on a corner-dazed man: over the top 25%, else more corner selling
		{
			TSet<int32> Seen;
			for (int32 Try = 0; Try < 10; ++Try)
			{
				M.Setup(-400, 400, 3072, 1024, Try);
				Stage(M.B, 2350, 2350, FSD2Locomotion::AngleToward(2350, 2350, 0, 0), 0x96, 300);
				Stage(M.A, 1750, 1750, FSD2Locomotion::AngleToward(1750, 1750, 2350, 2350));
				M.Step();
				M.Press(SD2Pad::Cross);
				M.RunUntil([&] { return M.A.HitsLanded > 0; }, 40);
				Seen.Add(M.B.Runner.Id);
			}
			bool bOk = Seen.Num() > 0;
			FString List;
			for (int32 Id : Seen) { bOk &= InSet(Id, { 0x21E, 0x244, 0x245, 0x246 }); List += FString::Printf(TEXT("%x "), Id); }
			Check(bOk && Seen.Num() >= 2, FString::Printf(TEXT("strikes on 0x96 -> %s"), *List));
		}

		// ---- corner grapple (back to the buckle): Up/Down -> slot 41, Left/Right -> 42, none -> whip out
		{
			M.Setup(-400, 400);
			Stage(M.B, 2350, 2350, FSD2Locomotion::AngleToward(2350, 2350, 0, 0), 0x96, 300);
			Stage(M.A, 1850, 1850, FSD2Locomotion::AngleToward(1850, 1850, 2350, 2350));
			M.Step();
			M.Press(SD2Pad::Circle, SD2Pad::Up);
			M.RunUntil([&] { return M.A.State == ESD2FighterState::Paired; }, 20);
			Check(M.A.Runner.Id == M.A.Moveset[41] && M.B.Runner.Sel == 1, FString::Printf(TEXT("corner grapple Up -> slot 41 %x (got %x)"), M.A.Moveset[41], M.A.Runner.Id));
			const int32 Done = M.RunUntil([&] { return M.A.State == ESD2FighterState::Free; }, 250);
			Check(Done >= 0 && M.B.State != ESD2FighterState::Paired, FString::Printf(TEXT("corner move finishes: A %s | B %s"), *M.A.DebugString(), *M.B.DebugString()));
		}

		// ---- climbing: R1 + the corner's diagonal -> 0x9B -> standing on top (0x99, anchor 1000 up)
		{
			M.Setup(-400, 400);
			Stage(M.A, -2300, -2300, Face0);
			Stage(M.B, 1200, 1200, 0);
			M.Step();
			M.Press(SD2Pad::R1, SD2Pad::Down | SD2Pad::Left);
			Check(M.A.Runner.Id == 0x9B, FString::Printf(TEXT("R1 + Down-Left in corner 0 -> climb 9B (got %x, corner %d)"), M.A.Runner.Id, M.A.CornerIdx));
			const int32 Up = M.RunUntil([&] { return M.A.Runner.Id == 0x99; }, 80);
			Check(Up >= 30 && Up <= 45 && M.A.AnchorY == SD2::MatY - 1000 && M.A.InRing(),
				FString::Printf(TEXT("on top after %d frames (37 in the game): %s"), Up, *M.A.DebugString()));

			// ---- a dive off the top: Cross -> slot 48, take-off / flight / landing on the mat
			Stage(M.B, -900, -900, FSD2Locomotion::AngleToward(-900, -900, -2300, -2300));
			for (int32 i = 0; i < 3; ++i) M.Step();
			M.Press(SD2Pad::Cross);
			const int32 Dive = M.A.Runner.Id;
			Check(Dive == M.A.Moveset[48], FString::Printf(TEXT("Cross on top -> dive slot 48 %x (got %x)"), M.A.Moveset[48], Dive));
			bool b111 = false, b112 = false;
			double MinY = 1e9;
			M.RunUntil([&] {
				b111 |= M.A.Runner.Var == 111; b112 |= M.A.Runner.Var == 112;
				MinY = FMath::Min(MinY, M.A.RootWorld().Y);
				return M.A.State == ESD2FighterState::Free || M.A.IsDown(); }, 200);
			Check(b111 && b112, FString::Printf(TEXT("dive flies (111) and lands (112), pelvis peak y %.0f"), MinY));
			M.RunUntil([&] { return M.A.State == ESD2FighterState::Free; }, 200);
			Check(M.A.AnchorY == SD2::MatY && M.A.InRing(), FString::Printf(TEXT("diver back on the mat: %s | victim %s (hits %d)"), *M.A.DebugString(), *M.B.DebugString(), M.A.HitsLanded));
		}

		// ---- knocked off the top: a strike on a man on the turnbuckle -> 0x26C / 0x26D, down on the mat
		{
			M.Setup(-400, 400);
			Stage(M.A, -2650, -2650, Face0, 0x99);
			Stage(M.B, -2500, -2500, FSD2Locomotion::AngleToward(-2500, -2500, -2880, -2880));
			M.Step();
			M.Step(0, 0, SD2Pad::Cross, SD2Pad::Cross);
			M.RunUntil([&] { return M.B.HitsLanded > 0; }, 40);
			Check(M.A.Runner.Id == 0x26C || M.A.Runner.Id == 0x26D, FString::Printf(TEXT("hit on the turnbuckle -> %x"), M.A.Runner.Id));
			M.RunUntil([&] { return M.A.IsDown(); }, 120);
			Check(M.A.IsDown() && M.A.AnchorY == SD2::MatY, FString::Printf(TEXT("knocked down into the ring: %s"), *M.A.DebugString()));
		}

		// ---- superplex: grabbing a man on the top -> 0x16A8, he comes down onto the mat
		{
			auto GrabFrom = [&](int32 X, int32 Z)
			{
				M.Setup(-400, 400);
				Stage(M.A, -2650, -2650, Face0, 0x99);
				Stage(M.B, X, Z, FSD2Locomotion::AngleToward(X, Z, -2880, -2880));
				M.Step();
				M.Step(0, 0, SD2Pad::Circle, SD2Pad::Circle);
				M.RunUntil([&] { return M.B.State == ESD2FighterState::Paired; }, 12);
			};
			GrabFrom(-2500, -2500);
			Check(M.B.Runner.Id == 0x16A8, FString::Printf(TEXT("grapple on the man on top from the middle -> superplex 16A8 (got %x)"), M.B.Runner.Id));
			GrabFrom(-2670, -2385);
			Check(M.B.Runner.Id == 0x16A8, FString::Printf(TEXT("grapple on the man on top from his right -> superplex 16A8 (got %x)"), M.B.Runner.Id));
			M.RunUntil([&] { return M.A.IsDown() || (M.A.Runner.Id >= 0x1C2 && M.A.Runner.Id <= 0x1C9); }, 120);
			Check(M.A.AnchorY == SD2::MatY && M.A.InRing(), FString::Printf(TEXT("superplexed onto the mat: %s"), *M.A.DebugString()));
		}

		// ---- grapple on a man hanging on the ropes: any direction -> slot 39, none -> Irish whip
		{
			M.Setup(-1750, -2100, 1024, 3072);
			Stage(M.B, -2100, 0, 3072, 0x230, 300, 1);
			M.RunUntil([&] { return M.B.Runner.Id == 0x6E; }, 60);
			M.Press(SD2Pad::Circle, SD2Pad::Up);
			M.RunUntil([&] { return M.A.State == ESD2FighterState::Paired; }, 20);
			Check(M.A.Runner.Id == M.A.Moveset[39] && M.A.RopeSide == 1, FString::Printf(TEXT("rope grapple -> slot 39 %x (got %x, rope %d)"), M.A.Moveset[39], M.A.Runner.Id, M.A.RopeSide));
			const int32 Done = M.RunUntil([&] { return M.A.State != ESD2FighterState::Paired && M.B.State != ESD2FighterState::Paired; }, 300);
			Check(Done >= 0 && M.B.InRing(), FString::Printf(TEXT("rope move finishes: A %s | B %s"), *M.A.DebugString(), *M.B.DebugString()));

			M.Setup(-1750, -2100, 1024, 3072);
			Stage(M.B, -2100, 0, 3072, 0x230, 300, 1);
			M.RunUntil([&] { return M.B.Runner.Id == 0x6E; }, 60);
			M.Press(SD2Pad::Circle);
			M.RunUntil([&] { return M.A.State == ESD2FighterState::Paired; }, 20);
			Check(M.A.Runner.Id == 0x320 && M.B.bWhipped, FString::Printf(TEXT("neutral grapple on the ropes -> whip (got %x)"), M.A.Runner.Id));
		}

		// ---- running: Cross -> running strike slot 57, Circle -> running grapple slot 55
		{
			M.Setup(-2000, 0);
			M.Press(SD2Pad::Triangle);
			for (int32 i = 0; i < 4; ++i) M.Step();
			M.Press(SD2Pad::Cross);
			Check(M.A.Runner.Id == M.A.Moveset[57], FString::Printf(TEXT("Cross while running -> slot 57 %x (got %x)"), M.A.Moveset[57], M.A.Runner.Id));

			M.Setup(-2200, 0);
			M.Press(SD2Pad::Triangle);
			int32 Grab = -1;
			for (int32 t = 0; t < 40 && Grab < 0; ++t)
			{
				const bool bClose = SD2::DistXZ(M.A.RootWorld(), M.B.RootWorld()) < 900.0 && M.A.IsRunning() && M.A.State == ESD2FighterState::Free;
				M.Step(bClose ? SD2Pad::Circle : 0, bClose ? SD2Pad::Circle : 0);
				if (M.A.State == ESD2FighterState::Paired) Grab = t;
			}
			Check(Grab >= 0 && M.A.Runner.Id == M.A.Moveset[55], FString::Printf(TEXT("running grapple -> slot 55 %x (got %x): %s"), M.A.Moveset[55], M.A.Runner.Id, *M.A.DebugString()));
		}

		// ---- push off the ropes (0x3D) and Cross early: the springboard, slot 54, over to the floor
		{
			M.Setup(2300, -1500, 1024, 1024);
			Stage(M.A, 2300, 0, 0xC00);
			Stage(M.B, -1500, 0, 0x400);
			M.Step();
			M.Press(SD2Pad::Triangle, SD2Pad::Right);
			Check(M.A.Runner.Id == 0x3D, FString::Printf(TEXT("Triangle at the ropes -> push off 3D (got %x)"), M.A.Runner.Id));
			M.Step();
			M.Press(SD2Pad::Cross);
			Check(M.A.Runner.Id == M.A.Moveset[54], FString::Printf(TEXT("Cross early in 3D -> springboard slot 54 %x (got %x)"), M.A.Moveset[54], M.A.Runner.Id));
			M.RunUntil([&] { return M.A.State == ESD2FighterState::Free || M.A.IsDown(); }, 200);
			Info(FString::Printf(TEXT("after the springboard: %s"), *M.A.DebugString()));
		}

		// ---- running clothesline (slot 57): connecting face to face pairs it (variant 10), the victim goes down
		{
			M.Setup(-2200, 600);
			M.Press(SD2Pad::Triangle);
			int32 Hit = -1;
			for (int32 t = 0; t < 60 && Hit < 0; ++t)
			{
				const bool bClose = M.A.IsRunning() && M.A.State == ESD2FighterState::Free && SD2::DistXZ(M.A.RootWorld(), M.B.RootWorld()) < 1500.0;
				M.Step(bClose ? SD2Pad::Cross : 0, bClose ? SD2Pad::Cross : 0);
				if (M.A.State == ESD2FighterState::Paired) Hit = t;
			}
			Check(Hit >= 0 && M.A.Runner.Id == M.A.Moveset[57] && M.A.Runner.Var == 10 && M.B.Runner.Var == 10,
				FString::Printf(TEXT("running clothesline connects -> paired %x/%d: %s"), M.A.Runner.Id, M.A.Runner.Var, *M.B.DebugString()));
			M.RunUntil([&] { return M.B.IsDown() || (M.B.Runner.Id >= 0x1C2 && M.B.Runner.Id <= 0x1C9); }, 60);
			Check(M.B.IsDown() || (M.B.Runner.Id >= 0x1C2 && M.B.Runner.Id <= 0x1C9), FString::Printf(TEXT("clothesline floors him: %s"), *M.B.DebugString()));
			M.RunUntil([&] { return M.A.State == ESD2FighterState::Free; }, 60);
			Check(M.A.State == ESD2FighterState::Free, FString::Printf(TEXT("attacker back to idle: %s"), *M.A.DebugString()));
		}

		// ---- running grapple: the reach is 750..1000 ahead at chest height; a miss falls on his face
		{
			FString Range;
			for (int32 Dist = 450; Dist <= 1150; Dist += 100)
			{
				M.Setup(-2200, 600);
				M.Press(SD2Pad::Triangle);
				bool bGot = false, bPressed = false;
				for (int32 t = 0; t < 80 && !bGot; ++t)
				{
					const bool bClose = !bPressed && M.A.IsRunning() && M.A.State == ESD2FighterState::Free && SD2::DistXZ(M.A.RootWorld(), M.B.RootWorld()) < Dist;
					bPressed |= bClose;
					M.Step(bClose ? SD2Pad::Circle : 0, bClose ? SD2Pad::Circle : 0);
					bGot = M.A.State == ESD2FighterState::Paired;
				}
				Range += FString::Printf(TEXT(" %d:%s"), Dist, bGot ? TEXT("grab") : TEXT("miss"));
			}
			Info(TEXT("running grapple by press distance:") + Range);
			M.Setup(-2200, 600);
			M.Press(SD2Pad::Triangle);
			int32 Grab = -1;
			for (int32 t = 0; t < 60 && Grab < 0; ++t)
			{
				const bool bClose = M.A.IsRunning() && M.A.State == ESD2FighterState::Free && SD2::DistXZ(M.A.RootWorld(), M.B.RootWorld()) < 850.0;
				M.Step(bClose ? SD2Pad::Circle : 0, bClose ? SD2Pad::Circle : 0);
				if (M.A.State == ESD2FighterState::Paired) Grab = t;
			}
			Check(Grab >= 0 && M.A.Runner.Id == M.A.Moveset[55], FString::Printf(TEXT("running grapple from ~850 away -> slot 55 %x (got %x)"), M.A.Moveset[55], M.A.Runner.Id));

			M.Setup(-2200, 2000);
			M.Press(SD2Pad::Triangle);
			for (int32 i = 0; i < 3; ++i) M.Step();
			M.Press(SD2Pad::Circle);
			Check(M.A.Runner.Id == 0x35, FString::Printf(TEXT("Circle while running -> 0x35 (got %x)"), M.A.Runner.Id));
			M.RunUntil([&] { return M.A.Runner.Id == 1 || M.A.Runner.Id == 0x15; }, 60);
			Check(M.A.Runner.Id == 1 || M.A.Runner.Id == 0x15, FString::Printf(TEXT("a missed running grapple falls on his face: %s"), *M.A.DebugString()));
		}

		// ---- runner trips over a man lying face down (0x34); he stays down
		{
			M.Setup(-2200, 0);
			Stage(M.B, 300, 0, 1024, 2, 300);
			M.Press(SD2Pad::Triangle);
			M.RunUntil([&] { return M.A.Runner.Id == 0x34; }, 60);
			Check(M.A.Runner.Id == 0x34 && M.B.Runner.Id == 0x34 && M.B.Runner.Sel == 1, FString::Printf(TEXT("running into a man face down -> trip 0x34: A %s | B %s"), *M.A.DebugString(), *M.B.DebugString()));
			M.RunUntil([&] { return M.B.Runner.Id == 2; }, 40);
			Check(M.B.Runner.Id == 2, FString::Printf(TEXT("he is still face down: %s"), *M.B.DebugString()));
		}

		// ---- corner placement: dazed with his back to the buckle, the anchor sits on the corner point (2880)
		//      and the body stays clear of the post (pelvis ~550 from it along the diagonal)
		{
			M.Setup(-400, 400);
			Stage(M.B, 2350, 2350, FSD2Locomotion::AngleToward(2350, 2350, 0, 0), 0x96, 300);
			for (int32 i = 0; i < 40; ++i) M.Step();
			const FVector P = M.B.BoneT[0];
			const double FromPost = FVector2D(3130.0 - P.X, 3130.0 - P.Z).Size();
			Check(M.B.Loco.X == 2880 && M.B.Loco.Z == 2880 && FromPost > 450.0 && FromPost < 700.0,
				FString::Printf(TEXT("corner daze: anchor (%d,%d), pelvis %.0f from the post"), M.B.Loco.X, M.B.Loco.Z, FromPost));
		}

		// ---- running at the ring from the floor: slide in under the ropes (0x74), or up the turnbuckle beside a post
		{
			M.Setup(-400, 400);
			Stage(M.A, -4600, 0, 0xC00);
			Stage(M.B, 1500, 0, 0x400);
			M.Step();
			M.Press(SD2Pad::Triangle, SD2Pad::Right);
			M.RunUntil([&] { return M.A.Runner.Id == 0x74; }, 40);
			Check(M.A.Runner.Id == 0x74, FString::Printf(TEXT("run at the apron from the floor -> slide in 0x74 (got %x): %s"), M.A.Runner.Id, *M.A.DebugString()));
			M.RunUntil([&] { return M.A.State == ESD2FighterState::Free; }, 60);
			Check(M.A.InRing() && M.A.AnchorY == SD2::MatY, FString::Printf(TEXT("slid into the ring: %s"), *M.A.DebugString()));

			M.Setup(-400, 400);
			Stage(M.A, -4300, -3000, 0xC00);
			Stage(M.B, 1500, 1500, 0x400);
			M.Step();
			M.Press(SD2Pad::Triangle, SD2Pad::Right);
			M.RunUntil([&] { return M.A.Runner.Id == 0xA4 || M.A.Runner.Id == 0x74; }, 40);
			Check(M.A.Runner.Id == 0xA4, FString::Printf(TEXT("run at the apron beside a post -> climb the turnbuckle 0xA4 (got %x): %s"), M.A.Runner.Id, *M.A.DebugString()));
			M.RunUntil([&] { return M.A.Runner.Id == 0x99; }, 60);
			Check(M.A.Runner.Id == 0x99 && M.A.AnchorY == SD2::MatY - 1000, FString::Printf(TEXT("standing on top: %s"), *M.A.DebugString()));
		}

		// ---- grabbing a downed man lines the grabber up along his body (5C 0A..0D): 1500 behind / in front
		{
			for (int32 Mot : { 0, 1 })
			{
				M.Setup(-400, 400);
				M.B.Stun = 0;
				M.B.PlayMotion(Mot);
				M.B.State = ESD2FighterState::Down;
				M.B.Stun = 300;
				for (int32 i = 0; i < 4; ++i) M.Step();
				M.Press(SD2Pad::Circle);
				M.RunUntil([&] { return M.A.State == ESD2FighterState::Paired; }, 20);
				for (int32 i = 0; i < 6; ++i) M.Step();
				const double D = FVector2D(M.A.Loco.X - M.B.Loco.X, M.A.Loco.Z - M.B.Loco.Z).Size();
				Check(M.A.State == ESD2FighterState::Paired && FMath::Abs(D - 1500.0) < 30.0,
					FString::Printf(TEXT("downed grab %x (victim %s) lines up 1500 from him: %.0f"), M.A.Runner.Id, Mot == 0 ? TEXT("face up") : TEXT("face down"), D));
			}
		}

		// ---- pulled out from the floor: Circle + toward the ring reaches in (0xDC var 1) -> 0x4B2 pull-out
		{
			M.Setup(-400, 400);
			Stage(M.A, -4000, 0, 0xC00);
			Stage(M.B, -2350, 0, 0xC00);
			M.Step();
			M.Press(SD2Pad::Circle, SD2Pad::Right);
			Check(M.A.Runner.Id == 0xDC && M.A.Runner.Var == 1, FString::Printf(TEXT("Circle + toward the ring from the floor -> reach in DC/1 (got %x/%d)"), M.A.Runner.Id, M.A.Runner.Var));
			M.RunUntil([&] { return M.A.State == ESD2FighterState::Paired; }, 20);
			Check(InSet(M.A.Runner.Id, { 0x4B0, 0x4B1, 0x4B2, 0x4B3 }), FString::Printf(TEXT("reach-in grabs him -> pull-out %x"), M.A.Runner.Id));
			M.RunUntil([&] { return M.B.State != ESD2FighterState::Paired; }, 150);
			Info(FString::Printf(TEXT("after the pull-out: A %s | B %s"), *M.A.DebugString(), *M.B.DebugString()));
		}
	}

	/** rolls (0xE0) into the ropes / corners / the apron, and running strikes into the turnbuckle and ropes
	 *  (RE/roll_corner_run_capture.md: checked against the real game in the recomp) */
	void TestRopeRollsAndCornerRuns()
	{
		FMatch M;
		const uint16 DirBits[8] = { SD2Pad::Down, SD2Pad::Down | SD2Pad::Left, SD2Pad::Left, SD2Pad::Left | SD2Pad::Up,
			SD2Pad::Up, SD2Pad::Up | SD2Pad::Right, SD2Pad::Right, SD2Pad::Right | SD2Pad::Down };
		struct FRollOut { bool bRolled = false; bool bOut = false; double MaxX = 0, MaxZ = 0; double MinApronGap = 1e9; };
		// a man lying face down at (X, Z) gets up with the stick held toward Dir: roll 0xE0 (R1 tapped from frame 10)
		auto Roll = [&](int32 X, int32 Z, int32 Dir, bool bR1, bool bFloor) -> FRollOut
		{
			FRollOut O;
			M.Setup(-400, 400);
			Stage(M.B, bFloor ? 0 : 1500 * (X > 0 ? -1 : 1), bFloor ? 0 : 1500 * (Z > 0 ? -1 : 1), 0);
			Stage(M.A, X, Z, (Dir << 9) + 0x800, 1, 300);
			for (int32 i = 0; i < 4; ++i) M.Step();
			M.A.Stun = 0;
			bool bTap = false;
			for (int32 t = 0; t < 90; ++t)
			{
				uint16 Held = DirBits[Dir], Pressed = t == 0 ? Held : 0;
				if (bR1 && M.A.Runner.Id == 0xE0 && M.A.Runner.Frame > 9)
				{
					bTap = !bTap;
					if (bTap) { Held |= SD2Pad::R1; Pressed |= SD2Pad::R1; }
				}
				M.Step(Held, Pressed);
				O.bRolled |= M.A.Runner.Id == 0xE0;
				O.bOut |= M.A.Runner.Id == 0x75;
				if (M.A.Runner.Id == 0xE0)
				{
					O.MaxX = FMath::Max(O.MaxX, FMath::Abs(M.A.BodyCentre().X));
					O.MaxZ = FMath::Max(O.MaxZ, FMath::Abs(M.A.BodyCentre().Z));
					for (int32 k = 0; k < M.A.NumSpheres; ++k) O.MinApronGap = FMath::Min(O.MinApronGap, FMath::Max(FMath::Abs(M.A.Spheres[k].X), FMath::Abs(M.A.Spheres[k].Z)) - 3600.0);
				}
				if (M.A.State == ESD2FighterState::Free && t > 5) break;
			}
			return O;
		};

		// ---- every rope side and every corner: the game clamps the body centre at 2880 - 350 = 2530 (the roll plays
		//      on in place, then he stands up there); the drawn body stays with it
		const int32 SideX[4] = { 0, -1, 0, 1 }, SideZ[4] = { -1, 0, 1, 0 };
		for (int32 Side = 0; Side < 4; ++Side)
		{
			const FRollOut O = Roll(1600 * SideX[Side], 1600 * SideZ[Side], Side * 2, false, false);
			const double Along = SideX[Side] ? O.MaxX : O.MaxZ;
			Check(O.bRolled && !O.bOut && Along <= 2531.0 && Along > 2500.0 && M.A.InRing(),
				FString::Printf(TEXT("roll into rope side %d: body centre held at %.0f (2530), ends %s"), Side, Along, *M.A.DebugString()));
		}
		for (int32 C = 0; C < 4; ++C)
		{
			const int32 SX = (C >= 2) ? 1 : -1, SZ = (C == 1 || C == 2) ? 1 : -1;
			const int32 Dir = C * 2 + 1;
			const FRollOut O = Roll(1500 * SX, 1500 * SZ, Dir, false, false);
			Check(O.bRolled && !O.bOut && O.MaxX <= 2531.0 && O.MaxZ <= 2531.0 && O.MaxX > 2500.0 && O.MaxZ > 2500.0 && M.A.InRing(),
				FString::Printf(TEXT("roll into corner %d: body centre held at (%.0f, %.0f), ends %s"), C, O.MaxX, O.MaxZ, *M.A.DebugString()));
		}

		// ---- R1 during the roll (from frame 10) once the ropes stop it: rolls out under the bottom rope (0x75) to the floor
		for (int32 Side = 0; Side < 4; ++Side)
		{
			const FRollOut O = Roll(1600 * SideX[Side], 1600 * SideZ[Side], Side * 2, true, false);
			const int32 Out = SideX[Side] ? M.A.Loco.X * SideX[Side] : M.A.Loco.Z * SideZ[Side];
			Check(O.bRolled && O.bOut && M.A.Location == 1 && M.A.AnchorY == 0 && Out > 3900 && Out < 4500,
				FString::Printf(TEXT("roll + R1 into rope side %d -> 0x75 under the bottom rope, on the floor %d out: %s"), Side, Out, *M.A.DebugString()));
		}

		// ---- into a corner with R1: out under the bottom rope of the nearest side (the game: corner 0 -> side 1, the
		//      floor at x -4230 with z kept)
		for (int32 C = 0; C < 4; ++C)
		{
			const int32 SX = (C >= 2) ? 1 : -1, SZ = (C == 1 || C == 2) ? 1 : -1;
			const FRollOut O = Roll(1500 * SX, 1500 * SZ, C * 2 + 1, true, false);
			const int32 Out = FMath::Max(M.A.Loco.X * SX, M.A.Loco.Z * SZ);
			Check(O.bRolled && O.bOut && M.A.Location == 1 && M.A.AnchorY == 0 && Out > 3900 && Out < 4500,
				FString::Printf(TEXT("roll + R1 into corner %d -> 0x75 out to the floor %d out: %s"), C, Out, *M.A.DebugString()));
		}

		// ---- on the floor: the roll toward the ring is stopped by the solid apron (+-3600, every sphere); R1 does nothing
		for (bool bR1 : { false, true })
		{
			const FRollOut O = Roll(0, -4800, 4, bR1, true);
			Check(O.bRolled && !O.bOut && O.MinApronGap >= -1.0 && M.A.Location == 1,
				FString::Printf(TEXT("roll on the floor into the apron%s: stopped %.0f outside it, stays outside: %s"), bR1 ? TEXT(" + R1") : TEXT(""), O.MinApronGap, *M.A.DebugString()));
		}

		// ---- Triangle + diagonal at an empty corner: he runs up the turnbuckle (0x9C) onto the top (0x9A)
		{
			M.Setup(-400, 400);
			Stage(M.A, -600, -600, 0);
			Stage(M.B, 1500, 1500, 0);
			M.Step();
			M.Press(SD2Pad::Triangle, SD2Pad::Down | SD2Pad::Left);
			bool b9C = false;
			const int32 Top = M.RunUntil([&] { b9C |= M.A.Runner.Id == 0x9C; return M.A.Runner.Id == 0x9A; }, 80);
			Check(b9C && Top >= 0 && M.A.AnchorY == SD2::MatY - 1000, FString::Printf(TEXT("corner run into an empty corner -> 9C, standing on top 9A: %s"), *M.A.DebugString()));
		}

		// ---- the running strike into an empty turnbuckle: just the strike (slot 57), the body is held at the ring clamp
		//      (2530, 2530); no turnbuckle move, no climb, no rebound; the drawn body does not go into the post
		{
			M.Setup(-400, 400);
			Stage(M.A, -300, -300, 0);
			Stage(M.B, 1500, 1500, 0);
			M.Step();
			M.Press(SD2Pad::Triangle, SD2Pad::Down | SD2Pad::Left);
			int32 Strike = -1;
			TSet<int32> Seen;
			double MaxX = 0, MaxZ = 0;
			for (int32 t = 0; t < 120; ++t)
			{
				const bool bGo = Strike < 0 && M.A.IsRunning() && FVector2D(M.A.Loco.X + 2880.0, M.A.Loco.Z + 2880.0).Size() < 1600.0;
				M.Step(bGo ? SD2Pad::Cross : 0, bGo ? SD2Pad::Cross : 0);
				if (bGo) Strike = M.A.Runner.Id;
				if (Strike >= 0)
				{
					Seen.Add(M.A.Runner.Id);
					MaxX = FMath::Max(MaxX, FMath::Abs(M.A.BodyCentre().X));
					MaxZ = FMath::Max(MaxZ, FMath::Abs(M.A.BodyCentre().Z));
					if (M.A.State == ESD2FighterState::Free) break;
				}
			}
			FString List;
			for (int32 Id : Seen) List += FString::Printf(TEXT("%x "), Id);
			Check(Strike == M.A.Moveset[57] && !Seen.Contains(0x9C) && !Seen.Contains(0x3C) && Seen.Num() <= 3 && MaxX <= 2611.0 && MaxZ <= 2611.0 && M.A.State == ESD2FighterState::Free,
				FString::Printf(TEXT("running strike into an empty corner: %x then idle (motions %s), body held at (%.0f, %.0f)"), Strike, *List, MaxX, MaxZ));
		}

		// ---- the running strike into the ropes: no rebound, held at the rope line
		{
			M.Setup(-400, 400);
			Stage(M.A, 0, 0, 0);
			Stage(M.B, 1500, 1500, 0);
			M.Step();
			M.Press(SD2Pad::Triangle, SD2Pad::Down);
			int32 Strike = -1;
			bool bRebound = false;
			double MaxZ = 0;
			for (int32 t = 0; t < 120; ++t)
			{
				const bool bGo = Strike < 0 && M.A.IsRunning() && M.A.Loco.Z < -1300;
				M.Step(bGo ? SD2Pad::Cross : 0, bGo ? SD2Pad::Cross : 0);
				if (bGo) Strike = M.A.Runner.Id;
				bRebound |= M.A.Runner.Id == 0x3C || M.A.Runner.Id == 0x75;
				if (Strike >= 0)
				{
					MaxZ = FMath::Max(MaxZ, FMath::Abs(M.A.BodyCentre().Z));
					if (M.A.State == ESD2FighterState::Free) break;
				}
			}
			Check(Strike == M.A.Moveset[57] && !bRebound && MaxZ <= 2611.0 && M.A.InRing(),
				FString::Printf(TEXT("running strike into the ropes: %x, no rebound, body held at %.0f: %s"), Strike, MaxZ, *M.A.DebugString()));
		}

		// ---- corner run (no stick: at the opponent's corner) + Cross: sitting (0x98) -> slot 47 paired variant 20;
		//      back to the buckle (0x96) -> the ordinary running strike, he sells it in the corner
		for (int32 Mot : { 0x98, 0x96 })
		{
			M.Setup(-400, 400);
			Stage(M.B, 2350, 2350, FSD2Locomotion::AngleToward(2350, 2350, 0, 0), Mot, 400);
			Stage(M.A, 300, 300, FSD2Locomotion::AngleToward(300, 300, 2350, 2350));
			for (int32 i = 0; i < 3; ++i) M.Step();
			M.Press(SD2Pad::Triangle);
			int32 Strike = -1, Reaction = -1, Var = -1;
			for (int32 t = 0; t < 80 && Reaction < 0; ++t)
			{
				const bool bGo = Strike < 0 && M.A.IsRunning() && SD2::DistXZ(M.A.RootWorld(), M.B.RootWorld()) < 1700.0;
				M.Step(bGo ? SD2Pad::Cross : 0, bGo ? SD2Pad::Cross : 0);
				if (bGo) Strike = M.A.Runner.Id;
				if (Strike >= 0 && (M.A.State == ESD2FighterState::Paired || M.A.HitsLanded > 0 || M.B.Runner.Id != Mot))
				{
					Reaction = M.B.Runner.Id; Var = M.A.Runner.Var;
				}
			}
			if (Mot == 0x98)
			{
				Check(M.A.CornerRun >= 0 && Strike == M.A.Moveset[47] && Var == 20 && M.B.Runner.Var == 20,
					FString::Printf(TEXT("corner run + Cross on a man sitting in the corner -> slot 47 %x var 20 (got %x / var %d, victim %x)"), M.A.Moveset[47], Strike, Var, Reaction));
			}
			else
			{
				Check(Strike == M.A.Moveset[57] && Var == 0 && InSet(Reaction, { 0x21E, 0x244, 0x245, 0x246 }),
					FString::Printf(TEXT("corner run + Cross on a man dazed in the corner -> slot 57 %x, he sells it in the corner %x"), Strike, Reaction));
			}
		}
	}

	/** picked up off the mat (0x3E9 / 0x41B / 0x44D / 0x47F): the victim's track chains to the standing daze (3) after
	 *  the attacker has let go: he must be open to grabs and strikes again, in the ring and outside */
	void TestPickUpDaze()
	{
		FMatch M;
		for (int32 Mode = 0; Mode < 2; ++Mode)
		{
			for (int32 Out = 0; Out < 2; ++Out)
			{
				M.Setup(-400, 400);
				const int32 X0 = Out ? -4600 : 0, Z0 = Out ? 2000 : 0;
				Stage(M.B, X0, Z0, 1024, 0x1C7, 100);
				M.RunUntil([&] { return M.B.IsDown(); }, 60);
				const FVector Head = M.B.BoneT[4], P = M.B.BoneT[0];
				const int32 HX = FMath::RoundToInt(Head.X), HZ = FMath::RoundToInt(Head.Z);
				const double DX = Head.X - P.X, DZ = Head.Z - P.Z, L = FMath::Max(1.0, FMath::Sqrt(DX * DX + DZ * DZ));
				const int32 AX = HX + FMath::RoundToInt(DX / L * 500), AZ = HZ + FMath::RoundToInt(DZ / L * 500);
				Stage(M.A, AX, AZ, FSD2Locomotion::AngleToward(AX, AZ, HX, HZ));
				M.Step();
				M.Press(SD2Pad::Circle);
				const int32 Pick = M.A.Runner.Id;
				const int32 Daze = M.RunUntil([&] { return M.B.Runner.Id == 3 && M.A.State == ESD2FighterState::Free; }, 120);
				const int32 Grabs = M.A.GrapplesLanded, Hits = M.A.HitsLanded;
				M.Step();
				M.Press(Mode == 0 ? SD2Pad::Circle : SD2Pad::Cross);
				const int32 Landed = M.RunUntil([&] { return Mode == 0 ? M.A.GrapplesLanded > Grabs : M.A.HitsLanded > Hits; }, 40);
				Check(Daze >= 0 && Landed >= 0, FString::Printf(TEXT("picked up (%x) %s, dazed (frame %d) -> %s connects (frame %d): B %s"), Pick,
					Out ? TEXT("outside") : TEXT("in the ring"), Daze, Mode == 0 ? TEXT("grab") : TEXT("strike"), Landed, *M.B.DebugString()));
			}
		}
	}

	/** FUN_8003AF0C: the same slam thuds on the mat in the ring (0x0B..0x10) and on the floor outside (0x1C) */
	void TestSurfaceSounds()
	{
		// every sound a motion can ask for, on every floor
		int32 Num = 0, NumRight = 0;
		for (const int32 Location : { 0, 1, 2, 3, 10 })
		{
			for (int32 Id = 0; Id < 0x40; ++Id)
			{
				const bool bFall = (uint32)(Id - 0x0B) < 6;
				const int32 Want = Location == 10 ? (Id >= 1 && Id <= 3 ? 0x20 : bFall || Id == 0x21 ? 0x22 : Id) : Location == 0 ? Id : Id == 3 ? 0x1F : bFall ? 0x1C : Id;
				const FSD2SoundCue Heard = USD2SoundBank::Get().OfMotion(Id, Location);
				++Num;
				NumRight += Heard.Sound == Want && Heard.Volume == ((uint32)(Want - 0x2C) < 7 ? 90 : 100) ? 1 : 0;
			}
		}
		Check(Num == 320 && NumRight == Num, FString::Printf(TEXT("the sounds of the motions on every floor: %d of %d as in FUN_8003AF0C"), NumRight, Num));

		FMatch M;
		for (int32 Out = 0; Out < 2; ++Out)
		{
			M.Setup(-400, 400);
			if (Out)
			{
				Stage(M.A, -5000, 2000, 3072);
				Stage(M.B, -4200, 2000, 1024);
			}
			M.Step();
			M.Sounds.Reset();
			M.Press(SD2Pad::Circle, SD2Pad::Down);
			M.RunUntil([&] { return M.B.IsDown(); }, 200);
			M.RunUntil([&] { return false; }, 10);
			int32 Mat = 0, Floor = 0;
			for (int32 Id : M.Sounds)
			{
				Mat += (Id >= 0x0B && Id <= 0x10) ? 1 : 0;
				Floor += Id == 0x1C ? 1 : 0;
			}
			Check(Out ? (Floor > 0 && Mat == 0) : (Mat > 0 && Floor == 0), FString::Printf(TEXT("slam %x %s: mat thuds %d, floor thuds %d (%s)"), M.A.Runner.PrevId,
				Out ? TEXT("outside") : TEXT("in the ring"), Mat, Floor, *FString::JoinBy(M.Sounds, TEXT(","), [](int32 S) { return FString::FromInt(S); })));
		}
	}

	/** The apron skirt (FSD2RingSim, RE/ring_ropes_findings.md "Apron skirt") against a recomp trace of a power-3 mat impact
	 *  (RE/tools/ring_capture: burst_trace.py + sim_trace.py -> RE/dumps/ring_skirt_trace.json): from the snapshot state,
	 *  draw by draw, every skirt quad the game sent to the GPU (4 vertex colours) must come out of SkirtVertex, and the vertex
	 *  offsets (flap, ripple bulge) must equal the model that lines up with the GP0 screen positions */
	void TestRingSkirt()
	{
		FString Text;
		TSharedPtr<FJsonObject> Root;
		const FString Path = SD2RecordedFile(TEXT("dumps/ring_skirt_trace.json"));
		if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root)
		{
			Check(false, TEXT("ring skirt: trace loaded (") + Path + TEXT(")"));
			return;
		}
		auto Ints = [](const TArray<TSharedPtr<FJsonValue>>& A, int32* Out, int32 N) { for (int32 i = 0; i < N && i < A.Num(); ++i) Out[i] = (int32)A[i]->AsNumber(); };
		FSD2RingSim Sim;
		const TSharedPtr<FJsonObject> Start = Root->GetObjectField(TEXT("start"));
		Ints(Start->GetArrayField(TEXT("rows")), Sim.SkirtRow, FSD2RingSim::SkirtRows);
		Ints(Start->GetArrayField(TEXT("phases")), Sim.SkirtPhase, FSD2RingSim::SkirtPhases);
		Sim.FlapTicks = (int32)Start->GetNumberField(TEXT("flap"));
		Sim.BounceTicks = -1;
		int32 Drawn = 0, Quads = 0, QuadsOk = 0, DrawsOk = 0, OffsetsOk = 0;
		const TArray<TSharedPtr<FJsonValue>>& Draws = Root->GetArrayField(TEXT("draws"));
		for (const TSharedPtr<FJsonValue>& DV : Draws)
		{
			const TSharedPtr<FJsonObject> D = DV->AsObject();
			const int32 Draw = (int32)D->GetNumberField(TEXT("draw"));
			while (Drawn < Draw)
			{
				Sim.Tick();
				++Drawn;
			}
			Sim.Flicker = (int32)D->GetNumberField(TEXT("flicker"));
			int32 Rows[FSD2RingSim::SkirtRows], Phases[FSD2RingSim::SkirtPhases];
			Ints(D->GetArrayField(TEXT("rows")), Rows, FSD2RingSim::SkirtRows);
			Ints(D->GetArrayField(TEXT("phases")), Phases, FSD2RingSim::SkirtPhases);
			const bool bState = FMemory::Memcmp(Rows, Sim.SkirtRow, sizeof(Rows)) == 0 && FMemory::Memcmp(Phases, Sim.SkirtPhase, sizeof(Phases)) == 0;
			int32 Good = 0;
			const TArray<TSharedPtr<FJsonValue>>& Q = D->GetArrayField(TEXT("quads"));
			for (const TSharedPtr<FJsonValue>& QV : Q)
			{
				const TArray<TSharedPtr<FJsonValue>>& A = QV->AsArray();
				const int32 C = (int32)A[0]->AsNumber(), R = (int32)A[1]->AsNumber();
				for (int32 Side = 0; Side < 4; ++Side)
				{
					int32 Col[4], DZ, DY;
					Sim.SkirtVertex(Side, C, R, DZ, DY, Col[0]);
					Sim.SkirtVertex(Side, C + 1, R, DZ, DY, Col[1]);
					Sim.SkirtVertex(Side, C, R + 1, DZ, DY, Col[2]);
					Sim.SkirtVertex(Side, C + 1, R + 1, DZ, DY, Col[3]);
					if (Col[0] == (int32)A[2]->AsNumber() && Col[1] == (int32)A[3]->AsNumber() && Col[2] == (int32)A[4]->AsNumber() && Col[3] == (int32)A[5]->AsNumber())
					{
						++Good;
						break;
					}
				}
			}
			bool bOffsets = true;
			const TArray<TSharedPtr<FJsonValue>>& DZs = D->GetArrayField(TEXT("dz"));
			for (int32 v = 0; v < FSD2RingSim::SkirtColumns && bOffsets; ++v)
			{
				const TArray<TSharedPtr<FJsonValue>>& Col = DZs[v]->AsArray();
				for (int32 r = 0; r < FSD2RingSim::SkirtRows; ++r)
				{
					int32 DZ, DY, Colour;
					Sim.SkirtVertex(0, v, r, DZ, DY, Colour);
					bOffsets &= DZ == (int32)Col[r]->AsNumber();
				}
			}
			Quads += Q.Num();
			QuadsOk += Good;
			DrawsOk += bState ? 1 : 0;
			OffsetsOk += bOffsets ? 1 : 0;
			if (Good != Q.Num() || !bState || !bOffsets)
			{
				Info(FString::Printf(TEXT("ring skirt draw %d (recomp frame %d): quads %d/%d, rows/phases %s, offsets %s"), Draw,
					(int32)D->GetNumberField(TEXT("frame")), Good, Q.Num(), bState ? TEXT("ok") : TEXT("differ"), bOffsets ? TEXT("ok") : TEXT("differ")));
			}
		}
		Check(Quads > 0 && QuadsOk == Quads, FString::Printf(TEXT("ring skirt: %d/%d recomp skirt quads (vertex colours) over %d draws of a power-3 impact"), QuadsOk, Quads, Draws.Num()));
		Check(DrawsOk == Draws.Num(), FString::Printf(TEXT("ring skirt: ripple counters + column phases match %d/%d draws"), DrawsOk, Draws.Num()));
		Check(OffsetsOk == Draws.Num(), FString::Printf(TEXT("ring skirt: flap / bulge vertex offsets match %d/%d draws"), OffsetsOk, Draws.Num()));

		// an impact from rest (FUN_800396B8): counters -1 .. -21, bounce 5p + 15, flap 5p + 30; the ripple runs down the skirt
		// and the rest state comes back (rows 29/30, colour 0x40, no bulge)
		FSD2RingSim R;
		R.MatImpact(3);
		Check(R.SkirtRow[0] == -1 && R.SkirtRow[4] == -21 && R.BounceTicks == 30 && R.FlapTicks == 45, TEXT("ring skirt: MatImpact(3) sets the row counters / countdowns like FUN_800396B8"));
		int32 FirstBulge[FSD2RingSim::SkirtRows] = { -1, -1, -1, -1, -1 };
		for (int32 f = 1; f <= 60; ++f)
		{
			R.Tick();
			for (int32 r = 1; r < FSD2RingSim::SkirtRows; ++r)
			{
				if (FirstBulge[r] < 0 && R.SkirtRowBulge[r] != 0) FirstBulge[r] = f;
			}
		}
		Check(FirstBulge[1] == 3 && FirstBulge[2] == 6 && FirstBulge[3] == 8 && FirstBulge[4] == 11,
			FString::Printf(TEXT("ring skirt: ripple reaches rows 1..4 on frames %d %d %d %d (3 6 8 11)"), FirstBulge[1], FirstBulge[2], FirstBulge[3], FirstBulge[4]));
		bool bRest = R.FlapTicks == -1;
		for (int32 r = 0; r < FSD2RingSim::SkirtRows; ++r) bRest &= R.SkirtRowColour[r] == 0x40 && R.SkirtRowBulge[r] == 0 && (R.SkirtRow[r] == 29 || R.SkirtRow[r] == 30);
		Check(bRest, TEXT("ring skirt: back at rest 60 frames after the impact (rows 29/30, colour 0x40, no bulge, flap -1)"));
	}

	/** the ring-out count (FUN_8004F9D8 / FUN_8004FA80, RE/countout_dq_findings.md): 120 ticks a count, 10 ends it */
	void TestCountOut()
	{
		FMatch M;
		auto Calls = [&M]
		{
			FString Out;
			for (int32 Id : M.Sounds) if (Id >= 0x6B && Id <= 0x74) Out += FString::Printf(TEXT("%x "), Id);
			return Out;
		};

		// one man outside: counted to 10 (one call per count), the man in the ring wins by RING-OUT
		{
			M.Setup(-400, 400);
			Stage(M.B, -4600, 2000, 1024);
			M.Sounds.Reset();
			const int32 Started = M.RunUntil([&] { return M.Ref.State == 4; }, 5);
			const int32 Five = M.RunUntil([&] { return M.Ref.Count == 5; }, 700);
			const int32 Done = M.RunUntil([&] { return M.Ref.Result != ESD2MatchResult::None; }, 700);
			Check(Started >= 0 && Five >= 590 && Five <= 602 && M.Ref.Result == ESD2MatchResult::RingOut && M.Ref.Winner == 0 && M.Ref.Loser == 1,
				FString::Printf(TEXT("counted out: count starts (frame %d), 5 at %d, decided %d later, result %d winner %d loser %d, calls %s"), Started, Five, Done,
					(int32)M.Ref.Result, M.Ref.Winner, M.Ref.Loser, *Calls()));
			int32 N = 0;
			for (int32 Id : M.Sounds) N += (Id >= 0x6B && Id <= 0x74) ? 1 : 0;
			Check(N == 10, FString::Printf(TEXT("ten calls 1..10: %s"), *Calls()));
		}

		// back in before 10 ends the count; going out again starts over from 0
		{
			M.Setup(-400, 400);
			Stage(M.B, -4600, 2000, 1024);
			M.RunUntil([&] { return M.Ref.Count == 4; }, 600);
			Stage(M.B, 400, 0, 1024);
			M.Step();
			M.Step();
			const bool bEnded = M.Ref.State == 0 && M.Ref.Count == 0;
			Stage(M.B, -4600, 2000, 1024);
			M.RunUntil([&] { return M.Ref.State == 4; }, 5);
			M.RunUntil([&] { return false; }, 130);
			Check(bEnded && M.Ref.Count == 1 && M.Ref.Result == ESD2MatchResult::None,
				FString::Printf(TEXT("back in at 4 ends the count (%d), out again restarts it (count %d after 130 frames)"), bEnded, M.Ref.Count));
		}

		// both outside at 10: double count-out, no winner
		{
			M.Setup(-400, 400);
			Stage(M.A, -4600, 1000, 1024);
			Stage(M.B, -4600, 2600, 1024);
			M.RunUntil([&] { return M.Ref.Result != ESD2MatchResult::None; }, 1300);
			Check(M.Ref.Result == ESD2MatchResult::DoubleCountOut && M.Ref.Winner < 0,
				FString::Printf(TEXT("both outside -> double count-out (result %d, winner %d)"), (int32)M.Ref.Result, M.Ref.Winner));
		}

		// the apron is in the ring: no count
		{
			M.Setup(-400, 400);
			Stage(M.B, -3000, 0, 1024);
			M.RunUntil([&] { return false; }, 10);
			Check(M.B.Location == 0 && M.Ref.State == 0, FString::Printf(TEXT("on the apron (loc %d): no count (referee state %d)"), M.B.Location, M.Ref.State));
		}
	}

	/** long hair (FUN_8003D178): every head of hair of the roster swings as the game's own code swings it (RE/tools/hair_ref.py), frame by frame */
	void TestHair()
	{
		TArray<FString> Lines;
		if (!FFileHelper::LoadFileToStringArray(Lines, *SD2RecordedFile(TEXT("work/replay/hair.txt"))))
		{
			Check(false, TEXT("hair: RE/work/replay/hair.txt is missing (python RE/tools/hair_ref.py)"));
			return;
		}
		FSD2HairSim Hair;
		int32 Heads = 0, Frames = 0, Same = 0, OnTheFloor = 0;
		FString First;
		for (const FString& Line : Lines)
		{
			TArray<FString> Words;
			Line.ParseIntoArrayWS(Words);
			auto N = [&](int32 i) { return FCString::Atoi(*Words[i]); };
			auto V = [&](int32 i) { return FIntVector(N(i), N(i + 1), N(i + 2)); };
			if (Words.Num() == 17 && Words[0] == TEXT("H"))
			{
				FSD2HairData Data;
				Data.bSwings = true;
				Data.Root = V(1);
				Data.RootRotation = V(4);
				Data.SwingLimit = N(7);
				Data.Joints = { V(8), V(11), V(14) };
				Hair.Setup(Data);
				++Heads;
			}
			else if (Words.Num() == 1)
			{
				Hair.Reset();
			}
			else if (Words.Num() == 23)
			{
				FSD2HairSim::FFrame Head;
				for (int32 i = 0; i < 9; ++i)
				{
					Head.R.M[i] = N(1 + i);
				}
				Head.T = V(10);
				Hair.Step(Head);
				const bool bSame = Hair.Twist[1] == N(13) && Hair.Swing[1] == N(14) && Hair.Twist[2] == N(15) && Hair.Swing[2] == N(16)
					&& Hair.World[1].T == V(17) && Hair.World[2].T == V(20);
				Same += bSame ? 1 : 0;
				OnTheFloor += Head.T.Y > -200 ? 1 : 0;
				if (!bSame && First.IsEmpty())
				{
					First = FString::Printf(TEXT("; hair %d frame %d: turns %d %d, %d %d at %s, %s, the game %d %d, %d %d at %s, %s"), Heads, Frames, Hair.Twist[1], Hair.Swing[1],
						Hair.Twist[2], Hair.Swing[2], *Hair.World[1].T.ToString(), *Hair.World[2].T.ToString(), N(13), N(14), N(15), N(16), *V(17).ToString(), *V(20).ToString());
				}
				++Frames;
			}
		}
		Check(Heads >= 30 && Frames >= 10000 && OnTheFloor > 500 && Same == Frames,
			FString::Printf(TEXT("%d heads of long hair: %d of %d frames (%d near the floor) as the game swings them%s"), Heads, Same, Frames, OnTheFloor, *First));
	}

	/** the crowd (FUN_8004FE74): frame by frame as loud as the game's own code makes it (RE/tools/crowd_ref.py), and what stirs it up */
	void TestCrowd()
	{
		TArray<FString> Lines;
		if (!FFileHelper::LoadFileToStringArray(Lines, *SD2RecordedFile(TEXT("work/replay/crowd.txt"))))
		{
			Check(false, TEXT("crowd: RE/work/replay/crowd.txt is missing (python RE/tools/crowd_ref.py)"));
			return;
		}
		FSD2Crowd Crowd;
		FString Heard;
		int32 Clock = 0, Matches = 0, Frames = 0, Same = 0, SetsIn = 0;
		FString First;
		for (const FString& Line : Lines)
		{
			if (Line.StartsWith(TEXT("R")))
			{
				Crowd = FSD2Crowd();
				Crowd.OnSetsIn = [&] { ++SetsIn; Heard += TEXT(" in"); };
				Crowd.OnSound = [&](int32 Id, int32 Volume) { Heard = FString::Printf(TEXT(" %d:%d"), Id, Volume) + Heard; };
				Clock = 0;
				++Matches;
				continue;
			}
			if (Line.IsEmpty())
			{
				continue;
			}
			const int32 Stir = FCString::Atoi(*Line);
			Crowd.Impulse = FMath::Max(Crowd.Impulse, Stir);
			Heard.Reset();
			Crowd.Tick(Clock++);
			const FString Now = Crowd.Volumes.Num() == 2 ? FString::Printf(TEXT("%d %d %d %d%s"), Stir, Crowd.Volumes[0], Crowd.Volumes[1], Crowd.Level, *Heard) : FString();
			++Frames;
			Same += Now == Line ? 1 : 0;
			if (Now != Line && First.IsEmpty())
			{
				First = FString::Printf(TEXT("; match %d frame %d: [%s], the game [%s]"), Matches, Clock - 1, *Now, *Line);
			}
		}
		Check(Matches == 5 && Frames == 15000 && Same == Frames && SetsIn == Matches,
			FString::Printf(TEXT("the crowd in %d matches: %d of %d frames are as loud as the game's%s"), Matches, Same, Frames, *First));

		// a run of strikes stirs it up: another mood, its shouts get louder
		Crowd = FSD2Crowd();
		FSD2Fighter F;
		F.Runner.Id = 0xBD5;
		for (int32 t = 0; t < 400; ++t)
		{
			Crowd.Excite(F);
			Crowd.Tick(200 + t);
		}
		Check(Crowd.State >= 1 && Crowd.Level >= 0x68 && Crowd.Excitement[0] > 0x78,
			FString::Printf(TEXT("strikes excite the crowd: %d, state %d level %x"), Crowd.Excitement[0], Crowd.State, Crowd.Level));
	}

	/** a pick-up during a mat sell's face-down phase (FUN_8004AA4C re-aims his facing along his body first,
	 *  RE/pickup_sell_capture.md): he is not spun round and the grabber stays at the end he grabbed */
	void TestSellPickUp()
	{
		FMatch M;
		auto Turn = [](const FSD2Mat3& A, const FSD2Mat3& B)
		{
			double Tr = 0.0;
			for (int32 i = 0; i < 9; ++i) Tr += (double)A.M[i] * B.M[i] / (4096.0 * 4096.0);
			return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp((Tr - 1.0) * 0.5, -1.0, 1.0)));
		};
		for (int32 AtFeet = 0; AtFeet < 2; ++AtFeet)
		{
			M.Setup(-400, 400);
			Stage(M.B, 0, 0, 0x400, 0x1C5, 300);
			M.RunUntil([&] { return false; }, 60);
			const FVector Feet = (M.B.BoneT[24] + M.B.BoneT[30]) * 0.5, Head = M.B.BoneT[4], Pel = M.B.BoneT[0];
			const FVector T = AtFeet ? Feet : Head;
			const double DX = T.X - Pel.X, DZ = T.Z - Pel.Z, L = FMath::Max(1.0, FMath::Sqrt(DX * DX + DZ * DZ));
			const int32 TX = FMath::RoundToInt(T.X), TZ = FMath::RoundToInt(T.Z);
			const int32 AX = TX + FMath::RoundToInt(DX / L * 450), AZ = TZ + FMath::RoundToInt(DZ / L * 450);
			Stage(M.A, AX, AZ, FSD2Locomotion::AngleToward(AX, AZ, TX, TZ));
			M.Press(SD2Pad::Circle);
			FSD2Mat3 Prev = M.B.BoneR[0];
			double Worst = 0.0;
			int32 Move = 0;
			for (int32 t = 0; t < 12; ++t)
			{
				M.Step();
				if (M.B.State == ESD2FighterState::Paired && !Move) Move = M.B.Runner.Id;
				if (Move) Worst = FMath::Max(Worst, Turn(Prev, M.B.BoneR[0]));
				Prev = M.B.BoneR[0];
			}
			const double ToHead = FVector::Dist(M.A.BoneT[0], M.B.BoneT[4]);
			const double ToFeet = FVector::Dist(M.A.BoneT[0], (M.B.BoneT[24] + M.B.BoneT[30]) * 0.5);
			Check(Move == (AtFeet ? 0x47F : 0x41B) && Worst < 20.0 && (AtFeet ? ToFeet < ToHead : ToHead < ToFeet),
				FString::Printf(TEXT("pick-up %x at the %s mid-sell (0x1C5 f60, face down): worst pelvis turn %.1f deg/tick, grabber %.0f from his head, %.0f from his feet"),
					Move, AtFeet ? TEXT("feet") : TEXT("head"), Worst, ToHead, ToFeet));
		}
	}

	/** the part record (FUN_8003CB78 / FUN_8003AF0C / FUN_8004AA4C, RE/part_variants_findings.md): B0 through the table,
	 *  reset at motion start, the thrown elbow pad keeps the bare arm */
	void TestParts()
	{
		FMatch M;
		M.Setup(-400, 400);
		FSD2Fighter& F = M.A;
		// The Rock's model (parts.json): face {0,5,6,7,8}, hands {0..3}, right arm {0,11}, right hand {0..3,11}; pad worn
		const uint32 Avail[8] = { 0x1E1, 0, 0, 0, 0, 0xF, 0x801, 0x80F };
		FMemory::Memcpy(F.PartAvailable, Avail, sizeof(Avail));
		F.PartLoad231 = 1;
		F.Init(-400, 0, 3072);
		FSD2MotionLibrary::Get().SetBank(ESD2MotionBank::Entrance);
		F.bEntrance = true;
		F.PlayMotion(0xBB8, 0, 0);
		F.EntranceThink();
		F.EntranceThink();
		const int32 L = F.PartVariant[5], R = F.PartVariant[7];
		FSD2MotionLibrary::Get().SetBank(ESD2MotionBank::Match);
		F.bEntrance = false;
		F.BackToIdleForTest();
		const int32 L2 = F.PartVariant[5], R2 = F.PartVariant[7];
		Check(L == 1 && R == 1 && L2 == 0 && R2 == 0,
			FString::Printf(TEXT("entrance 0xBB8 f0 b0 15 / b0 17 -> fists (%d, %d); the next motion start resets them (%d, %d)"), L, R, L2, R2));

		// event 6A (the People's Elbow throws the pad): group 6 = 0xB from then on, through resets
		F.PartRule231 = 2;
		F.PlayMotion(0x6AD);
		const uint8 B7 = 0xB7;
		const int32 Before = F.PartVariant[6];
		F.PartVariant[6] = 0;
		// B7 resets group 6: with the pad thrown it shows the bare arm
		F.ApplyPartEventForTest(B7);
		Check(F.PartVariant[6] == 0xB && F.IsPartShown(6), FString::Printf(TEXT("pad thrown: B7 gives the bare arm (%x, was %x)"), F.PartVariant[6], Before));
		// an unavailable value falls back to the saved one
		F.PartVariant[13] = 1;
		F.PartVariant[5] = 9;
		F.ResolveParts();
		Check(F.PartVariant[5] == 1, FString::Printf(TEXT("a variant the model lacks falls back to the saved one (%d)"), F.PartVariant[5]));
	}

	/** The Rock's elbow pad flies off in the People's Elbow (FSD2ThrownOff): every frame of its way as recorded in the real game
	 *  (RE/tools/replay_capture/rec_thrownoff.py). Nobody else has one, and he has it only once */
	void TestThrownOff()
	{
		FMatch M;
		auto Begin = [&M](const TCHAR* Who)
		{
			M.AFile = Who;
			M.BFile = TEXT("StoneCold");
			if (!M.Setup(-500, 500))
			{
				return false;
			}
			M.A.Moveset[3] = 0x173E;
			return true;
		};
		auto Elbow = [&M](bool bBareArm = false)
		{
			M.A.SpecialMaxStock = M.A.SpecialStock = 1;
			Stage(M.B, 1700, 900, 3072, 0, 400);
			Stage(M.A, 700, 900, 3072);
			M.A.PartRule231 = bBareArm ? 2 : M.A.PartRule231;    // (being put there gives it back to him)
			for (int32 i = 0; i < 3; ++i) M.Step();
			M.Press(SD2Pad::L1);
			return M.A.Runner.Id == 0x173E;
		};
		TArray<FString> Lines;
		if (!FFileHelper::LoadFileToStringArray(Lines, *SD2RecordedFile(TEXT("work/replay/thrownoff.txt"))) || Lines.Num() < 100)
		{
			Info(TEXT("parts: no RE/work/replay/thrownoff.txt (RE/tools/replay_capture/rec_thrownoff.py writes it)"));
			return;
		}
		TMap<int32, TArray<int32>> Want;
		for (int32 l = 1; l < Lines.Num(); ++l)
		{
			TArray<FString> Words;
			Lines[l].ParseIntoArray(Words, TEXT(" "));
			TArray<int32> Row;
			for (const FString& W : Words) Row.Add(FCString::Atoi(*W));
			if (Row.Num() == 14) Want.Add(Row[0], MoveTemp(Row));
		}
		const bool bStarted = Begin(TEXT("TheRock")) && Elbow();
		const USD2MoveData* Move = M.A.ThrowsOff;
		Check(bStarted && Move && !Move->ThrowsOff.Mesh.IsNull() && Move->ThrowsOff.Mesh.LoadSynchronous(), TEXT("thrown off: The Rock's elbow pad when his People's Elbow begins"));
		if (!Move)
		{
			return;
		}
		FSD2ThrownOff Pad(*Move, M.A);
		int32 Compared = 0, Apart = 0, WrongSeen = 0, Last = 0;
		double Turn = 0.0, Place = 0.0;
		for (int32 t = 0; t < 400 && !Pad.IsGone(); ++t)
		{
			M.Step();
			Pad.GameFrame({});
			if (Pad.IsGone())
			{
				break;
			}
			Last = Pad.Runner.Frame;
			Apart += M.A.Runner.Id == 0x173E && M.A.Runner.Var == 0 && M.A.Runner.Frame != Last ? 1 : 0;
			if (const TArray<int32>* Row = Want.Find(Last))
			{
				++Compared;
				WrongSeen += Pad.IsSeen() != ((*Row)[1] != 0) ? 1 : 0;
				for (int32 i = 0; i < 9; ++i) Turn = FMath::Max(Turn, FMath::Abs(Pad.ModelR.M[i] - (*Row)[2 + i]));
				for (int32 i = 0; i < 3; ++i) Place = FMath::Max(Place, FMath::Abs(Pad.ModelT[i] - (*Row)[11 + i]));
			}
		}
		Check(Compared == Want.Num() && Compared > 150 && WrongSeen == 0 && Apart == 0 && Last == 177,
			FString::Printf(TEXT("thrown off: %d of %d frames of the pad, %d with the wrong visibility, %d not at The Rock's own frame, the last one %d"),
				Compared, Want.Num(), WrongSeen, Apart, Last));
		Check(Turn <= 8.0 && Place <= 4.0, FString::Printf(TEXT("thrown off: the pad's way is the real game's (turned %.1f / 4096, away %.1f at the most)"), Turn, Place));

		const uint8 Worn = M.A.PartRule231;
		for (const bool bOriginal : { false, true })
		{
			SD2::FOriginalScope Scope(bOriginal);
			const bool bAgain = Begin(TEXT("TheRock")) && Elbow(true);
			Check(bAgain && Worn == 2 && (M.A.ThrowsOff != nullptr) == bOriginal, FString::Printf(TEXT("thrown off: %s (%d, %d)"),
				bOriginal ? TEXT("SD2's Rock throws a pad again that he no longer wears") : TEXT("only once, his arm is bare the second time"), bAgain, Worn));
		}
		const bool bOther = Begin(TEXT("TheUndertaker")) && Elbow();
		Check(bOther && !M.A.ThrowsOff, TEXT("thrown off: The Undertaker does the People's Elbow without a pad"));
	}

	/** every wrestler of the roster: his moves are in the motion packs, his CPU profile is there, his entrance has its motions
	 *  and their cameras. Then Eddie Guerrero (CHAR 12) and Jeff Hardy (CHAR 28): their data, every move of their
	 *  movesets in the packs, their top-rope finishers from L1 (the frog splash pairs into the cover, FUN_8004CA5C
	 *  var 30/40), Jeff's hair object (RE/hair_findings.md); Kurt Angle (CHAR 10): his Olympic Slam (0x139A) is a front
	 *  grapple finisher on a dazed man, and his entrance (table 50: 0xC20 / 0xC21 / 0xC91) is in the entrance bank;
	 *  The Undertaker (CHAR 2: Tombstone 0x13C8, entrance table 112 = single clip 0x3E8) and Triple H (CHAR 3: Pedigree
	 *  0x138C, table 110 = single clip 0x3E9) likewise, plus their hair objects */
	void TestRoster()
	{
		struct FCase { const TCHAR* File; const TCHAR* Name; int32 Ai, Idle, Fin; bool bCover; bool bTopRope = true;
			int32 EntTable = 50; int32 Ent[3] = { 0xC20, 0xC21, 0xC91 }; };
		const FCase Cases[5] = { { TEXT("EddieGuerrero"), TEXT("Eddie"), 32, 0x6A4, 0xDF8, true },
								 { TEXT("JeffHardy"), TEXT("Jeff"), 48, 0x6BC, 0xDF7, false },
								 { TEXT("KurtAngle"), TEXT("Kurt"), 30, 0x6A4, 0x139A, false, false },
								 { TEXT("TheUndertaker"), TEXT("Undertaker"), 23, 0x6A6, 0x13C8, false, false, 112, { 0x3E8, 0, 0 } },
								 { TEXT("TripleH"), TEXT("Triple H"), 24, 0x6A4, 0x138C, false, false, 110, { 0x3E9, 0, 0 } } };
		FSD2MotionLibrary& Lib = FSD2MotionLibrary::Get();
		Lib.EnsureLoaded();
		for (const USD2WrestlerData* W : SD2PlayableWrestlers())
		{
			FSD2Fighter F;
			F.SetCharacter(*W);
			FString Missing;
			for (int32 k = 0; k < F.Moveset.Num(); ++k)
			{
				if (!((k >= 69 && k <= 71) || Lib.Exists(F.Moveset[k] & 0x7FFF, 0, 0)))    // 69 entrance, 70 / 71 codes
				{
					Missing += FString::Printf(TEXT(" [%d]%x"), k, F.Moveset[k]);
				}
			}
			const USD2EntranceData* Entrance = W->Entrance.LoadSynchronous();
			int32 Parts = 0;
			Lib.SetBank(ESD2MotionBank::Entrance);
			for (const int32 Id : Entrance ? Entrance->Motions : TArray<int32>())
			{
				Parts += Lib.Exists(Id, 0, 0) && Lib.Exists(Id, 0, 50) ? 1 : 0;
			}
			Lib.SetBank(ESD2MotionBank::Match);
			// (the two SD2 cut have no complete entrance on the disc: no menu offers them)
			Check(F.Moveset.Num() == 76 && F.BoneOffsets.Num() == 31 && Missing.IsEmpty() && F.CpuProfile && F.CpuProfileAsReferee
				&& Entrance && (Parts > 0 || !SD2IsOffered(W)) && Parts == Entrance->Motions.Num() && Entrance->Movie && !W->VictoryTheme.IsNull(),
				FString::Printf(TEXT("roster %d %s: %d moves (missing from the packs:%s), %d bones, %s, %s with %d of %d parts and cameras, theme %s"),
					W->Number, *W->DisplayName, F.Moveset.Num(), Missing.IsEmpty() ? TEXT(" none") : *Missing, F.BoneOffsets.Num(), *GetNameSafe(F.CpuProfile),
					*GetNameSafe(Entrance), Parts, Entrance ? Entrance->Motions.Num() : 0, *W->VictoryTheme.GetAssetName()));
		}
		for (const FCase& C : Cases)
		{
			FSD2Fighter F;
			const bool bOk = SD2LoadWrestler(F, C.File);
			int32 Missing = 0;
			for (int32 k = 0; k < F.Moveset.Num(); ++k)
			{
				Missing += (k >= 69 && k <= 71) || Lib.Exists(F.Moveset[k] & 0x7FFF, 0, 0) ? 0 : 1;   // 69 entrance, 70/71 codes
			}
			Check(bOk && F.Moveset.Num() == 76 && F.BoneOffsets.Num() == 31 && F.CpuProfile && F.CpuProfile == SD2CpuProfile(C.Ai) && F.CpuProfileAsReferee == SD2CpuProfile(C.Ai + 100)
				&& F.Moveset[0] == C.Idle && F.Moveset[3] == C.Fin && Missing == 0,
				FString::Printf(TEXT("%s: %s loads (moves %d, bones %d), %s, idle %x, finisher %x, %d moves missing from the packs"),
					C.Name, C.File, F.Moveset.Num(), F.BoneOffsets.Num(), *GetNameSafe(F.CpuProfile), F.Moveset.IsValidIndex(0) ? F.Moveset[0] : -1,
					F.Moveset.IsValidIndex(3) ? F.Moveset[3] : -1, Missing));

			if (!C.bTopRope)
			{
				// a front grapple finisher: the man dazed (motion 3) in front, one stock, L1 -> the pair runs, he takes the hit
				FMatch M;
				M.Setup(-500, 500);
				SD2LoadWrestler(M.A, C.File);
				M.A.Init(-500, 0, 3072);
				M.A.SpecialMaxStock = M.A.SpecialStock = 1;
				Stage(M.B, 500, 0, 1024, 3, 300);
				for (int32 i = 0; i < 3; ++i) M.Step();
				const bool bReady = M.A.bSpecialReady;
				const int32 Hp = M.B.Hp[0] + M.B.Hp[1] + M.B.Hp[2] + M.B.Hp[3];
				M.Press(SD2Pad::L1);
				const int32 Started = M.A.Runner.Id;
				const bool bPaired = M.A.State == ESD2FighterState::Paired;
				M.RunUntil([&] { return M.A.State != ESD2FighterState::Paired; }, 400);
				const int32 HpAfter = M.B.Hp[0] + M.B.Hp[1] + M.B.Hp[2] + M.B.Hp[3];
				Check(bReady && Started == C.Fin && bPaired && HpAfter < Hp && M.A.Deeds.SpecialsUsed > 0,
					FString::Printf(TEXT("%s finisher %x on a dazed man in front: ready %d, started %x, paired %d, hp %d -> %d, landed %d -> %s | %s"),
						C.Name, C.Fin, bReady, Started, bPaired, Hp, HpAfter, M.A.Deeds.SpecialsUsed, *M.A.DebugString(), *M.B.DebugString()));

				// his entrance motions are in the entrance bank (ENT/0100..0102; a single clip has ids 0 for parts 1, 2)
				Lib.SetBank(ESD2MotionBank::Entrance);
				bool bEnt = true;
				for (int32 k = 0; k < 3; ++k)
				{
					bEnt &= C.Ent[k] == 0 || (Lib.Exists(C.Ent[k], 0, 0) && Lib.Exists(C.Ent[k], 0, 50));
				}
				Lib.SetBank(ESD2MotionBank::Match);
				const USD2WrestlerData* Who = SD2FindWrestler(C.File);
				const USD2EntranceData* Entrance = Who ? Who->Entrance.LoadSynchronous() : nullptr;
				bool bSame = Entrance && Entrance->Number == C.EntTable;
				for (int32 k = 0; bSame && k < 3; ++k)
				{
					bSame = (Entrance->Motions.IsValidIndex(k) ? Entrance->Motions[k] : 0) == C.Ent[k];
				}
				Check(bEnt && bSame, FString::Printf(TEXT("%s entrance table %d (want %d): %x / %x / %x (with their sel 50 cameras) in the entrance bank (%d)"),
					C.Name, Entrance ? Entrance->Number : -1, C.EntTable, C.Ent[0], C.Ent[1], C.Ent[2], bEnt));
				continue;
			}

			// the finisher: on the top rope of a corner, the man lying 2300 away, one stock, L1
			FMatch M;
			M.Setup(-400, 400);
			SD2LoadWrestler(M.A, C.File);
			M.A.Init(-400, 0, 3072);
			Stage(M.A, -2650, -2650, 2560, 0x99);
			Stage(M.B, -1000, -1000, 1536, 0, 300);
			for (int32 i = 0; i < 24; ++i) M.Step();
			M.A.SpecialMaxStock = M.A.SpecialStock = 1;
			M.Step();
			const bool bReady = M.A.bSpecialReady;
			M.Press(SD2Pad::L1);
			const int32 Started = M.A.Runner.Id;
			bool bCovered = false;
			int32 PairVar = -1;
			for (int32 t = 0; t < 200 && !bCovered; ++t)
			{
				M.Step();
				if (M.A.Runner.Id == C.Fin && (M.A.Runner.Var == 30 || M.A.Runner.Var == 40)) PairVar = M.A.Runner.Var;
				bCovered = M.A.Runner.Id == 0x534 && M.B.Runner.Id == 0x534;
			}
			Check(bReady && Started == C.Fin && (C.bCover ? (PairVar > 0 && bCovered) : M.B.Deeds.HitsTaken > 0),
				FString::Printf(TEXT("%s finisher %x from the top rope: ready %d, started %x, %s (pair var %d, cover %d, hits %d) -> %s | %s"),
					C.Name, C.Fin, bReady, Started, C.bCover ? TEXT("pairs into the cover 0x534") : TEXT("lands on him"),
					PairVar, bCovered, M.B.Deeds.HitsTaken, *M.A.DebugString(), *M.B.DebugString()));
		}

		// the hair objects: Hair0 = Head x [R(90, 180, 0 deg) | head_hair.txt offset], the strands hang down (gravity), the
		// first strand's swing <= its limit (Jeff 004 -> -45, Undertaker 015 -> -170, Triple H 028 -> -318)
		struct FHairCase { const TCHAR* Who; const TCHAR* Name; int32 Limit; FVector Trans; double MinDown1, MinDown2; };
		const FHairCase HairCases[3] = { { TEXT("JeffHardy"), TEXT("Jeff"), -45, FVector(63, 0, 75), 0.5, 0.3 },
										 { TEXT("TheUndertaker"), TEXT("Undertaker"), -170, FVector(106, 0, 90), 0.5, 0.3 },
										 { TEXT("TripleH"), TEXT("Triple H"), -318, FVector(54, 0, 87), 0.5, 0.3 } };
		for (const FHairCase& H : HairCases)
		{
			const USD2WrestlerData* Who = SD2FindWrestler(H.Who);
			const FSD2Costume* Costume = Who ? Who->FindCostume(false) : nullptr;
			FSD2HairSim Hair;
			if (Costume)
			{
				Hair.Setup(Costume->Hair);
			}
			const bool bLoaded = Hair.bActive;
			FMatch M;
			M.Setup(-400, 400);
			SD2LoadWrestler(M.A, H.Who);
			M.A.Init(-400, 0, 3072);
			for (int32 i = 0; i < 90; ++i)
			{
				M.Step();
				Hair.Step(M.A);
			}
			const double Root0 = FVector::Dist(FVector(Hair.World[0].T), M.A.BoneT[4]);
			const double Want = H.Trans.Size() * M.A.BodyScale / 4096.0;
			const double Down1 = Hair.World[1].R.M[3] / 4096.0, Down2 = Hair.World[2].R.M[3] / 4096.0;     // strand x axis, PS1 y = down
			Check(bLoaded && Hair.Limit == H.Limit && FMath::Abs(Root0 - Want) < 3.0 && Down1 > H.MinDown1 && Down2 > H.MinDown2
				&& Hair.Swing[1] <= Hair.Limit && FMath::Abs(Hair.Twist[1]) <= 0x100 && FMath::Abs(Hair.Twist[2]) <= 0x100,
				FString::Printf(TEXT("%s's hair: loaded %d, limit %d, root %.1f from the head (want %.1f), strands down %.2f / %.2f, "
					"eulers (%d, %d) (%d, %d)"), H.Name, bLoaded, Hair.Limit, Root0, Want, Down1, Down2, Hair.Twist[1], Hair.Swing[1],
					Hair.Twist[2], Hair.Swing[2]));
		}
	}

	/** the entrance part switches are camera cuts (RE/entrance_findings.md 2.4 / 5): every part of the roster's entrances
	 *  has its sel 50 shot, and the pose shown on the part's first tick is the part's own first pose whatever came before
	 *  - played after the previous parts' 120 ticks (the real path), or after half a part, it equals the part started
	 *  straight from the idle pose (no blend from the old joints / root, no fading root shift); the game's own key blend,
	 *  which the presentation now skips there, is reported for comparison */
	void TestEntranceCuts()
	{
		FSD2MotionLibrary& Lib = FSD2MotionLibrary::Get();
		auto Begin = [](FSD2Fighter& F, const USD2WrestlerData& W)
		{
			F.SetCharacter(W);
			F.Init(-400, 0, 3072);
			F.EnterStage(false);
		};
		// the pose as the wrestler actor shows it: every bone's local rotation (4.12) and the visible root offset
		// (Free: the bones the part has no key for on its first frame - they stay as they were, in SD2 too)
		auto PoseDiff = [](const FSD2MotionPose& A, const FSD2MotionPose& B, const TSet<int32>& Free)
		{
			const FIntVector D = A.Root - B.Root;
			int32 Worst = FMath::Max3(FMath::Abs(D.X), FMath::Abs(D.Y), FMath::Abs(D.Z));
			for (int32 b = 0; b < FSD2BonePose::NumBones; ++b)
			{
				if (Free.Contains(b))
				{
					continue;
				}
				for (int32 k = 0; k < 9; ++k)
				{
					Worst = FMath::Max(Worst, FMath::Abs(A.Locals[b].M[k] - B.Locals[b].M[k]));
				}
			}
			return Worst;
		};
		const bool bWasSnap = FSD2Fighter::bSnapEntranceParts;
		Lib.SetBank(ESD2MotionBank::Entrance);
		TSet<const USD2EntranceData*> Seen;                        // several wrestlers share an entrance
		for (const USD2WrestlerData* W : SD2PlayableWrestlers())
		{
			const USD2EntranceData* Entrance = W->Entrance.LoadSynchronous();
			if (!Entrance || Seen.Contains(Entrance) || (Entrance->Motions.Num() == 0 && !SD2IsOffered(W)))
			{
				continue;
			}
			Seen.Add(Entrance);
			const TArray<int32>& Part = Entrance->Motions;
			const TCHAR* Name = *W->DisplayName;
			FString Cams;
			bool bCams = true;
			for (const int32 Id : Part)
			{
				const bool bCam = Lib.Exists(Id, 0, 50);
				bCams &= bCam;
				Cams += FString::Printf(TEXT(" %x%s"), Id, bCam ? TEXT("") : TEXT(" (no camera)"));
			}
			Check(bCams && Part.Num() > 0, FString::Printf(TEXT("entrance cuts: %s parts%s each start a sel 50 shot"), Name, *Cams));

			for (int32 Snap = 0; Snap < 2; ++Snap)
			{
				FSD2Fighter::bSnapEntranceParts = Snap == 1;
				FString Text;
				int32 WorstAll = 0;
				for (int32 k = 0; k < Part.Num(); ++k)
				{
					// the real path: part 0 from the set-up, k parts of 120 ticks, then the part's first tick
					FMatch M;
					M.Setup(-400, 400);
					FSD2Fighter& F = M.A;
					Begin(F, *W);
					F.StartEntrancePart(Part[0]);
					for (int32 p = 0; p < k; ++p)
					{
						for (int32 t = 0; t < 120; ++t)
						{
							F.EntranceThink();
						}
						F.StartEntrancePart(Part[p + 1]);
					}
					F.EntranceThink();
					// the part on its own, started straight from the idle pose at the origin
					FMatch R;
					R.Setup(-400, 400);
					FSD2Fighter& G = R.A;
					Begin(G, *W);
					G.StartEntrancePart(Part[k]);
					constexpr int32 NoKey = 10000;
					for (FSD2Joint& J : G.Runner.Pose.Joints)
					{
						J.K = J.N = NoKey;                               // a key sets both
					}
					G.EntranceThink();
					TSet<int32> Free;
					FString FreeNames;
					for (const FSD2Joint& J : G.Runner.Pose.Joints)
					{
						for (int32 b = J.Bone; J.N == NoKey && b <= J.Bone + J.NumExtra; ++b)
						{
							Free.Add(b);
							FreeNames += FString(TEXT(" ")) + SD2BoneName(b);
						}
					}
					// and once more from another pose (half of part 0): the first pose must not depend on what was shown
					FMatch S;
					S.Setup(-400, 400);
					FSD2Fighter& H = S.A;
					Begin(H, *W);
					H.StartEntrancePart(Part[0]);
					for (int32 t = 0; t < 60; ++t)
					{
						H.EntranceThink();
					}
					H.StartEntrancePart(Part[k]);
					H.EntranceThink();
					int32 MaxN = 0;
					for (const FSD2Joint& J : G.Runner.Pose.Joints)
					{
						MaxN = FMath::Max(MaxN, J.N == NoKey ? 0 : J.N);
					}
					const int32 D = FMath::Max(PoseDiff(F.Runner.Pose, G.Runner.Pose, Free), PoseDiff(H.Runner.Pose, G.Runner.Pose, Free));
					WorstAll = FMath::Max(WorstAll, D);
					Text += FString::Printf(TEXT(" part %d %x: first keys over <= %d frames, root %d frames, diff %d%s;"), k, Part[k], MaxN,
						G.Runner.Pose.RootN, D, Free.Num() ? *FString::Printf(TEXT(" (no key:%s)"), *FreeNames) : TEXT(""));
				}
				if (Snap == 0)
				{
					Info(FString::Printf(TEXT("entrance cuts: %s, the game's own blend into each part:%s"), Name, *Text));
				}
				else
				{
					Check(WorstAll == 0, FString::Printf(TEXT("entrance cuts: %s, each part's first tick shows its own first pose:%s"), Name, *Text));
				}
			}
		}
		FSD2Fighter::bSnapEntranceParts = bWasSnap;
		Lib.SetBank(ESD2MotionBank::Match);
	}

	/** the entrance lighting (RE/entrance_lighting_findings.md): script lerp, the sel-10 point light, flashes */
	void TestEntranceLights()
	{
		FSD2EntranceLights Lights;
		const USD2EntranceLibrary* Library = USD2GameData::GetEntrances();
		FMatch M;
		M.Setup(-400, 400);
		FSD2Fighter& F = M.A;
		FSD2MotionLibrary::Get().SetBank(ESD2MotionBank::Entrance);
		F.EnterStage(false);

		// 6002: key black, then from tick 120 a 45-tick fade to 0x500
		Lights.Begin(Library, 6002);
		F.PlayMotion(0xBB8, 0, 0);
		Lights.StartEmitters(0xBB8);
		bool bLerpOk = true;
		FString Lerp;
		for (int32 t = 0; t <= 170; ++t)
		{
			F.EntranceThink();
			Lights.Tick(F);
			if (t >= 120 && t <= 166)
			{
				const int32 K = FMath::Min(t - 120, 45);
				const int32 Want = K >= 45 ? 0x500 : (0x500 * ((K << 12) / 45)) >> 12;
				bLerpOk &= Lights.Key[0] == Want;
				if (t == 121 || t == 140 || t == 165) Lerp += FString::Printf(TEXT(" t%d %x (want %x)"), t, Lights.Key[0], Want);
			}
		}
		Check(Library && bLerpOk, FString::Printf(TEXT("light script 6002 fades the key in from tick 120 over 45 ticks:%s"), *Lerp));

		// The Rock's 0xBB8 sel 10: f0 13 0000 -> 001F over 5 ticks: black, then red 62 / 124 / 186, red 248 on the last tick
		Lights.Begin(Library, 6000);
		F.EnterStage(false);
		F.PlayMotion(0xBB8, 0, 0);
		Lights.StartEmitters(0xBB8);
		FString Seen;
		int32 Reds[6] = { -1, -1, -1, -1, -1, -1 };
		for (int32 t = 0; t < 6; ++t)
		{
			F.EntranceThink();
			Lights.Tick(F);
			Reds[t] = Lights.Lit.Num() > 0 ? Lights.Lit[0].Rgb[0] : -1;
			Seen += FString::Printf(TEXT(" t%d %d"), t, Reds[t]);
		}
		Check(Reds[0] == -1 && Reds[1] == 0 && Reds[2] == 62 && Reds[3] == 124 && Reds[4] == 186 && Reds[5] == 248,
			FString::Printf(TEXT("sel-10 point light shown from the next tick, stepping to red:%s"), *Seen));

		// a flash event (level 2) gives one-tick flashes from a random direction
		int32 Flashes = 0;
		bool bStrong = true;
		Lights.OnFlashEvent(2);
		for (int32 t = 0; t < 60; ++t)
		{
			Lights.Tick(F);
			if (Lights.bFlash)
			{
				++Flashes;
				bStrong &= FMath::Abs(Lights.FlashDir.Size() / 4096.0 - 2.05) < 0.1;
			}
		}
		Check(Flashes > 0 && bStrong, FString::Printf(TEXT("flash level 2: %d one-tick flashes, |L| ~ 2.05"), Flashes));
		FSD2MotionLibrary::Get().SetBank(ESD2MotionBank::Match);
	}

	void TestDiag()
	{
		FMatch M;
		// DIAGPARTS: The Rock's entrance (0xBB8 -> 0xBB9 -> 0xBBA every 120 ticks): per-tick largest bone turn and pelvis move
		{
			M.Setup(-400, 400);
			FSD2Fighter& F = M.A;
			FSD2MotionLibrary::Get().SetBank(ESD2MotionBank::Entrance);
			F.bEntrance = true;
			F.Opponent = nullptr;
			F.BodyScale = 0x1000;
			F.DebugPlace(0, 0, 0);
			F.Runner.Pose.ShiftRootY(F.AnchorY);
			F.AnchorY = 0;
			F.PlayMotion(0xBB8, 0, 0);
			const int32 Ids[3] = { 0xBB8, 0xBB9, 0xBBA };
			auto Turn = [](const FSD2Mat3& A, const FSD2Mat3& B)
			{
				double Tr = 0.0;
				for (int32 i = 0; i < 9; ++i) Tr += (double)A.M[i] * B.M[i] / (4096.0 * 4096.0);
				return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp((Tr - 1.0) * 0.5, -1.0, 1.0)));
			};
			TArray<FSD2Mat3> PrevR;
			TArray<FVector> PrevT;
			FString Line;
			double TypicalTurn = 0.0, TypicalMove = 0.0;
			int32 N = 0;
			for (int32 Tick = 0; Tick < 362; ++Tick)
			{
				if (Tick > 0 && Tick % 120 == 0 && Tick / 120 < 3)
				{
					F.PlayMotion(Ids[Tick / 120], 0, 0);
				}
				F.EntranceThink();
				if (PrevR.Num() == 32)
				{
					double WorstTurn = 0.0;
					int32 WorstBone = -1;
					for (int32 b = 0; b < 32; ++b)
					{
						const double T = Turn(PrevR[b], F.BoneR[b]);
						if (T > WorstTurn) { WorstTurn = T; WorstBone = b; }
					}
					const double Move = FVector::Dist(PrevT[0], F.BoneT[0]);
					if (Tick % 120 <= 3 || Tick % 120 >= 118)
					{
						Line += FString::Printf(TEXT(" [t%d %x f%d turn %.0f (b%d) move %.0f]"), Tick, F.Runner.Id, F.Runner.Frame, WorstTurn, WorstBone, Move);
					}
					else
					{
						TypicalTurn += WorstTurn;
						TypicalMove += Move;
						++N;
					}
				}
				PrevR.SetNum(32);
				PrevT.SetNum(32);
				for (int32 b = 0; b < 32; ++b) { PrevR[b] = F.BoneR[b]; PrevT[b] = F.BoneT[b]; }
			}
			FSD2MotionLibrary::Get().SetBank(ESD2MotionBank::Match);
			Info(FString::Printf(TEXT("DIAGPARTS typical turn %.1f move %.1f per tick |%s"), TypicalTurn / FMath::Max(1, N), TypicalMove / FMath::Max(1, N), *Line));
		}
		// DIAGFLIP: pick-ups during the mat sells 0x1C2..0x1C9 (and motion 0/1/2): the victim's largest per-frame pelvis turn
		{
			auto Turn = [](const FSD2Mat3& A, const FSD2Mat3& B)
			{
				double Tr = 0.0;
				for (int32 i = 0; i < 9; ++i) Tr += (double)A.M[i] * B.M[i] / (4096.0 * 4096.0);
				return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp((Tr - 1.0) * 0.5, -1.0, 1.0)));
			};
			// body bearing (pelvis -> head) relative to the anchor facing through each sell and the motion after it
			{
				const int32 Ids[11] = { 0, 1, 2, 0x1C2, 0x1C3, 0x1C4, 0x1C5, 0x1C7, 0x1C8, 0x1C9, 0x1AE };
				for (int32 Id : Ids)
				{
					M.Setup(-400, 400);
					Stage(M.B, 0, 0, 0x400, Id, 300);
					FString Line;
					int32 Last = -1;
					for (int32 t = 0; t < 200; ++t)
					{
						M.Step();
						const FVector H = M.B.BoneT[4], Q = M.B.BoneT[0];
						const int32 Bear = FSD2Locomotion::AngleToward(FMath::RoundToInt(Q.X), FMath::RoundToInt(Q.Z), FMath::RoundToInt(H.X), FMath::RoundToInt(H.Z));
						const int32 Rel = (Bear - M.B.Loco.Facing) & 0xFFF;
						if (M.B.Runner.Id != Last || t % 8 == 0)
						{
							Line += FString::Printf(TEXT(" %s%x:f%d:%03x/L%d"), M.B.Runner.Id != Last ? TEXT("|") : TEXT(""), M.B.Runner.Id, M.B.Runner.Frame, Rel, M.B.LyingPose());
							Last = M.B.Runner.Id;
						}
						if (M.B.Runner.Id >= 0x6A0 || M.B.Runner.Id == 0x14 || M.B.Runner.Id == 0x15) break;
					}
					Info(FString::Printf(TEXT("DIAGFLIP bearing %x:%s"), Id, *Line));
				}
			}
			// one case frame by frame: 0x1C5 at f60, picked up at the head
			{
				M.Setup(-400, 400);
				Stage(M.B, 0, 0, 0x400, 0x1C5, 300);
				M.RunUntil([&] { return false; }, 60);
				const FVector T = M.B.BoneT[4], Q = M.B.BoneT[0];
				const double DX = T.X - Q.X, DZ = T.Z - Q.Z, Ln = FMath::Max(1.0, FMath::Sqrt(DX * DX + DZ * DZ));
				const int32 TX = FMath::RoundToInt(T.X), TZ = FMath::RoundToInt(T.Z);
				const int32 AX = TX + FMath::RoundToInt(DX / Ln * 450), AZ = TZ + FMath::RoundToInt(DZ / Ln * 450);
				const int32 BodyYaw = FSD2Locomotion::AngleToward(FMath::RoundToInt(Q.X), FMath::RoundToInt(Q.Z), TX, TZ);
				Stage(M.A, AX, AZ, FSD2Locomotion::AngleToward(AX, AZ, TX, TZ));
				M.Press(SD2Pad::Circle);
				FString Prof;
				FSD2Mat3 Prev = M.B.BoneR[0];
				for (int32 t = 0; t < 30; ++t)
				{
					M.Step();
					Prof += FString::Printf(TEXT(" %x:f%d:%.0f"), M.B.Runner.Id, M.B.Runner.Frame, Turn(Prev, M.B.BoneR[0]));
					Prev = M.B.BoneR[0];
				}
				Info(FString::Printf(TEXT("DIAGFLIP profile 1c5@60 head: B anchor facing %d, pelvis->head bearing %d |%s"), M.B.Loco.Facing, BodyYaw, *Prof));
			}
			for (int32 Sell = 0x1C2; Sell <= 0x1C9; ++Sell)
			{
				const int32 Len = FSD2MotionLibrary::Get().NumFrames(Sell, 0, 0);
				for (int32 AtFeet = 0; AtFeet < 2; ++AtFeet)
				{
					FString Line;
					for (int32 Delay = 0; Delay < Len; Delay += 6)
					{
						M.Setup(-400, 400);
						Stage(M.B, 0, 0, 0x400, Sell, 300);
						M.RunUntil([&] { return false; }, Delay);
						if (M.B.Runner.Id != Sell) break;
						const int32 L = M.B.LyingPose();
						const bool bUp = M.B.IsFaceUp();
						const FVector T = AtFeet ? (M.B.BoneT[24] + M.B.BoneT[30]) * 0.5 : M.B.BoneT[4];
						const FVector Q = M.B.BoneT[0];
						const double DX = T.X - Q.X, DZ = T.Z - Q.Z, Ln = FMath::Max(1.0, FMath::Sqrt(DX * DX + DZ * DZ));
						const int32 TX = FMath::RoundToInt(T.X), TZ = FMath::RoundToInt(T.Z);
						const int32 AX = TX + FMath::RoundToInt(DX / Ln * 450), AZ = TZ + FMath::RoundToInt(DZ / Ln * 450);
						Stage(M.A, AX, AZ, FSD2Locomotion::AngleToward(AX, AZ, TX, TZ));
						M.Press(SD2Pad::Circle);
						FSD2Mat3 Prev = M.B.BoneR[0];
						double Worst = 0.0;
						int32 Grab = 0;
						for (int32 t = 0; t < 40; ++t)
						{
							M.Step();
							if (M.B.State == ESD2FighterState::Paired && !Grab) Grab = M.B.Runner.Id;
							if (Grab)
							{
								Worst = FMath::Max(Worst, Turn(Prev, M.B.BoneR[0]));
							}
							Prev = M.B.BoneR[0];
						}
						Line += FString::Printf(TEXT(" [f%d L%d %s %x %.0f]"), Delay, L, bUp ? TEXT("up") : TEXT("dn"), Grab, Worst);
					}
					Info(FString::Printf(TEXT("DIAGFLIP sell %x (%d f) %s:%s"), Sell, Len, AtFeet ? TEXT("feet") : TEXT("head"), *Line));
				}
			}
		}
		// superplex start: per-frame pelvis movement of both (a snap shows as one big step)
		{
			M.Setup(-400, 400);
			const int32 F0 = FSD2Locomotion::AngleToward(-2650, -2650, 0, 0);
			Stage(M.B, -2650, -2650, F0, 0x99);
			Stage(M.A, -1900, -1900, FSD2Locomotion::AngleToward(-1900, -1900, -2650, -2650));
			for (int32 i = 0; i < 3; ++i) M.Step();
			M.Press(SD2Pad::Circle);
			M.RunUntil([&] { return M.A.Runner.Id == 0x16A8; }, 20);
			FVector PA = M.A.BoneT[0], PB = M.B.BoneT[0];
			FString Log;
			for (int32 t = 0; t < 14; ++t)
			{
				M.Step();
				Log += FString::Printf(TEXT(" [f%d A %.0f B %.0f]"), M.A.Runner.Frame, FVector::Dist(M.A.BoneT[0], PA), FVector::Dist(M.B.BoneT[0], PB));
				PA = M.A.BoneT[0]; PB = M.B.BoneT[0];
			}
			Info(FString::Printf(TEXT("DIAG superplex %x start, pelvis step per frame:%s"), M.A.Runner.Id, *Log));
		}
		// running attacks at the ropes: how far past the rope line (2880) the body / any bone gets
		{
			const uint16 Btn[3] = { SD2Pad::Cross, SD2Pad::Circle, SD2Pad::Square };
			const TCHAR* BtnName[3] = { TEXT("Cross"), TEXT("Circle"), TEXT("Square charge") };
			for (int32 k = 0; k < 3; ++k)
			{
				for (int32 Press = 4; Press <= 16; Press += 3)
				{
					M.Setup(-400, 400);
					Stage(M.A, 0, 0, 3072);                               // facing +x
					Stage(M.B, -2000, 1500, 1024);
					M.Step();
					M.Press(SD2Pad::Triangle, SD2Pad::Right);
					double MaxC = -1e9, MaxBone = -1e9;
					FString Mot;
					for (int32 t = 0; t < 80; ++t)
					{
						M.Step(t == Press ? Btn[k] : 0, t == Press ? Btn[k] : 0);
						MaxC = FMath::Max(MaxC, M.A.BodyCentre().X);
						for (int32 b = 0; b < 31; ++b) MaxBone = FMath::Max(MaxBone, M.A.BoneT[b].X);
						if (!Mot.Contains(FString::Printf(TEXT("%x"), M.A.Runner.Id))) Mot += FString::Printf(TEXT(" %x"), M.A.Runner.Id);
					}
					Info(FString::Printf(TEXT("DIAG ropes run %s at t%d: body centre max x %.0f, any bone %.0f (rope 2880) |%s | end %s"), BtnName[k], Press, MaxC, MaxBone, *Mot, *M.A.DebugString()));
				}
			}
		}
		// real play: strike, then mash Circle / Cross (holding toward him) and see when the next one lands
		for (int32 k = 0; k < 2; ++k)
		{
			M.Setup(-400, 400);
			for (int32 i = 0; i < 3; ++i) M.Step();
			M.Press(SD2Pad::Cross);
			const uint16 B = k == 0 ? SD2Pad::Circle : SD2Pad::Cross;
			FString Log;
			int32 LastA = -1, LastB = -1, Landed = -1;
			const int32 G0 = M.A.GrapplesLanded, H0 = M.A.HitsLanded;
			for (int32 t = 0; t < 120 && Landed < 0; ++t)
			{
				const bool bFree = M.A.State == ESD2FighterState::Free;
				M.Step(SD2Pad::Right | ((t & 1) ? 0 : B), (t & 1) ? 0 : B);
				if (M.A.Runner.Id != LastA || M.B.Runner.Id != LastB)
				{
					LastA = M.A.Runner.Id; LastB = M.B.Runner.Id;
					Log += FString::Printf(TEXT(" [t%d A %x%s B %x/%d d%.0f]"), t, LastA, bFree ? TEXT("") : TEXT("*"), LastB, M.B.Runner.Var,
						FVector2D(M.A.BodyCentre().X - M.B.BodyCentre().X, M.A.BodyCentre().Z - M.B.BodyCentre().Z).Size());
				}
				if ((k == 0 && M.A.GrapplesLanded > G0) || (k == 1 && M.A.HitsLanded > H0 + 1)) Landed = t;
			}
			Info(FString::Printf(TEXT("DIAG mash %s after a strike: landed at %d%s"), k == 0 ? TEXT("Circle") : TEXT("Cross"), Landed, *Log));
		}
		// grabs and strikes on a stunned / dazed man
		{
			struct FCase { const TCHAR* Name; int32 Motion; int32 Stun; };
			const FCase Cases[] = { { TEXT("daze 3"), 3, 200 }, { TEXT("hurt idle 6a9"), 0x6A9, 200 }, { TEXT("reaction 12c"), 0x12C, 200 },
				{ TEXT("knockdown 14a"), 0x14A, 200 }, { TEXT("stun idle"), -1, 200 },
				{ TEXT("stagger 3/1"), 3, 201 }, { TEXT("stagger 3/2"), 3, 202 }, { TEXT("stagger 3/3"), 3, 203 }, { TEXT("stagger 3/4"), 3, 204 }, { TEXT("stagger 3/5"), 3, 205 } };
			const uint16 Inputs[3][2] = { { SD2Pad::Circle, 0 }, { SD2Pad::Circle | SD2Pad::Right, SD2Pad::Right }, { SD2Pad::Cross, 0 } };
			const TCHAR* InName[3] = { TEXT("Circle"), TEXT("Circle+Right"), TEXT("Cross") };
			for (const FCase& C : Cases)
			{
				for (int32 k = 0; k < 3; ++k)
				{
					M.Setup(-400, 400);
					Stage(M.A, -350, 0, 3072);
					Stage(M.B, 350, 0, 1024, C.Motion, C.Stun);
					if (C.Motion == 3 && C.Stun > 200)
					{
						M.B.PlayMotion(3, C.Stun - 200);                 // a stagger variant
						M.B.Stun = 200;
					}
					for (int32 i = 0; i < 6; ++i) M.Step();
					const int32 Before = M.B.Runner.Id;
					M.Step(Inputs[k][0] | Inputs[k][1], Inputs[k][0]);
					FString Seen;
					int32 Last = -1;
					for (int32 t = 0; t < 30; ++t)
					{
						M.Step();
						if (M.A.Runner.Id != Last) { Last = M.A.Runner.Id; Seen += FString::Printf(TEXT(" %x"), Last); }
					}
					Info(FString::Printf(TEXT("DIAG stunned %s (%x) %s: A%s | B %s grabs %d hits %d"), C.Name, Before, InName[k], *Seen,
						*M.B.DebugString(), M.A.GrapplesLanded, M.A.HitsLanded));
				}
			}
		}
		// the man in the corner vs the turnbuckles: how deep into corner 2 (post at 3130, 3130) his torso bones go,
		// through the whip, the lean, and each corner grapple on him
		{
			auto Depth = [](const FSD2Fighter& F, FString& Worst)
			{
				// signed distance past the rope square toward the post, along the corner diagonal (0 = rope corner 2880)
				static const int32 Bones[] = { 0, 1, 2, 3, 4, 5, 8, 11, 14, 17 };
				double Best = -1e9;
				for (int32 b : Bones)
				{
					const double D = (F.BoneT[b].X + F.BoneT[b].Z) / FMath::Sqrt(2.0) - 2880.0 * FMath::Sqrt(2.0);
					if (D > Best) { Best = D; Worst = FString::Printf(TEXT("bone %d (%.0f,%.0f,%.0f)"), b, F.BoneT[b].X, F.BoneT[b].Y, F.BoneT[b].Z); }
				}
				return Best;
			};
			for (int32 Move = -1; Move < 4; ++Move)
			{
				M.Setup(-400, 400);
				if (Move < 0)
				{
					M.Press(SD2Pad::Circle);
					for (int32 t = 0; t < 160 && !InSet(M.B.Runner.Id, { 0x276, 0x277, 0x246 }); ++t)
					{
						M.StepWhip(SD2Pad::Up | SD2Pad::Right);
					}
				}
				else
				{
					Stage(M.B, 2600, 2600, 0x200, 0x96, 400);              // leaning in corner 2, facing the ring
				}
				double MaxD = -1e9; FString At, Mot;
				const uint16 Dirs[4] = { SD2Pad::Up, SD2Pad::Left, SD2Pad::Down, SD2Pad::Right };
				bool bGrabbed = false;
				for (int32 t = 0; t < 220; ++t)
				{
					if (Move >= 0 && !bGrabbed && t == 20)
					{
						// walk up and corner-grapple him (slots 41 / 42 by direction)
						Stage(M.A, 1800, 1800, FSD2Locomotion::AngleToward(1800, 1800, 2880, 2880));
						M.Step();
						M.Press(SD2Pad::Circle | Dirs[Move], Dirs[Move]);
						M.RunUntil([&] { return M.A.State == ESD2FighterState::Paired; }, 20);
						Info(FString::Printf(TEXT("DIAG buckle grab dir %d: A %s | B %s"), Move, *M.A.DebugString(), *M.B.DebugString()));
						bGrabbed = true;
					}
					M.Step();
					FString W;
					const double D = Depth(M.B, W);
					if (D > MaxD) { MaxD = D; At = W; Mot = M.B.DebugString(); }
				}
				Info(FString::Printf(TEXT("DIAG buckle %s: deepest %.0f past the rope corner (post at +354) %s | %s"),
					Move < 0 ? TEXT("whip + lean") : *FString::Printf(TEXT("corner grapple dir %d"), Move), MaxD, *At, *Mot));
			}
		}
		// a man lying near a corner (face up / down, head or feet toward the post): Circle beside him grabs him
		{
			static const int32 CX[4] = { -1, -1, 1, 1 }, CZ[4] = { -1, 1, 1, -1 };
			for (int32 c = 0; c < 4; ++c)
			{
				for (int32 Mot : { 0, 1, 0x98 })
				{
					for (int32 Off : { 2300, 2550 })
					{
						M.Setup(-400, 400);
						const int32 VX = CX[c] * Off, VZ = CZ[c] * Off;
						const int32 TowardCentre = FSD2Locomotion::AngleToward(VX, VZ, 0, 0);
						Stage(M.B, VX, VZ, Mot == 0x98 ? (TowardCentre) : TowardCentre, Mot, 300);
						// walk up to him from the ring centre until the bodies touch, then Circle
						const int32 AX = VX - CX[c] * 1400, AZ = VZ - CZ[c] * 1400;
						Stage(M.A, AX, AZ, FSD2Locomotion::AngleToward(AX, AZ, VX, VZ));
						const uint16 Toward = (CX[c] < 0 ? SD2Pad::Left : SD2Pad::Right) | (CZ[c] < 0 ? SD2Pad::Down : SD2Pad::Up);
						int32 LastX = M.A.Loco.X, Still = 0;
						for (int32 i = 0; i < 60 && Still < 3; ++i)
						{
							M.Step(Toward, i == 0 ? Toward : 0);
							Still = FMath::Abs(M.A.Loco.X - LastX) < 5 ? Still + 1 : 0;
							LastX = M.A.Loco.X;
						}
						M.Step();
						M.Press(SD2Pad::Circle);
						const int32 T = M.RunUntil([&] { return M.A.State == ESD2FighterState::Paired || M.A.State == ESD2FighterState::Free; }, 40);
						Info(FString::Printf(TEXT("DIAG corner %d lying %x at %d: %s after %d | A %s | B %s"), c, Mot, Off,
							M.A.State == ESD2FighterState::Paired ? TEXT("GRABBED") : TEXT("missed"), T, *M.A.DebugString(), *M.B.DebugString()));
					}
				}
			}
		}
		// the "pause after an attack": frames from the end of a move until the held stick moves him, per
		// direction (toward / away / sideways), against walking off from a plain idle
		{
			const uint16 Sticks[4] = { SD2Pad::Right, SD2Pad::Left, SD2Pad::Up, SD2Pad::Down };
			for (int32 Case = 0; Case < 3; ++Case)
			{
				for (int32 d = 0; d < 4; ++d)
				{
					M.Setup(-1500, 1500);
					for (int32 i = 0; i < 5; ++i) M.Step();
					if (Case == 1) { M.Press(SD2Pad::Cross); }
					if (Case == 2) { M.Press(SD2Pad::Cross, SD2Pad::Right); }
					const int32 TAction = M.RunUntil([&] { return M.A.State == ESD2FighterState::Free; }, 120);
					const int32 X0 = M.A.Loco.X, Z0 = M.A.Loco.Z;
					const FString At = M.A.DebugString();
					int32 Moved = -1, Walk = -1;
					FString Trace;
					for (int32 t = 0; t < 60; ++t)
					{
						M.Step(Sticks[d], t == 0 ? Sticks[d] : 0);
						if (t < 12)
						{
							Trace += FString::Printf(TEXT(" %x/%d"), M.A.Runner.Id, M.A.Runner.Frame);
						}
						if (Moved < 0 && (FMath::Abs(M.A.Loco.X - X0) > 20 || FMath::Abs(M.A.Loco.Z - Z0) > 20)) Moved = t;
						if (Walk < 0 && (uint32)(M.A.Runner.Id - 0x46) < 4) Walk = t;
					}
					Info(FString::Printf(TEXT("DIAG pause %s stick %d: free after %d, walk motion at %d, moved at %d | from %s |%s"),
						Case == 0 ? TEXT("idle      ") : Case == 1 ? TEXT("after jab ") : TEXT("after dir strike"), d, TAction, Walk, Moved, *At, *Trace));
				}
			}
		}
		const int32 Face0 = FSD2Locomotion::AngleToward(-2300, -2300, 0, 0);
		// dives off the top: look for one-frame jumps of the anchor or the pelvis
		const uint16 Dirs[5] = { 0, SD2Pad::Down, SD2Pad::Left, SD2Pad::Up, SD2Pad::Right };
		for (int32 d = 0; d < 5; ++d)
		{
			for (int32 Target = 0; Target < 3; ++Target)
			{
				M.Setup(-400, 400);
				Stage(M.A, -2650, -2650, Face0, 0x99);
				if (Target == 0) Stage(M.B, -1300, -1300, FSD2Locomotion::AngleToward(-1300, -1300, -3000, -3000));
				if (Target == 1) Stage(M.B, -500, -500, FSD2Locomotion::AngleToward(-500, -500, -3000, -3000));
				if (Target == 2) Stage(M.B, -1100, -1100, 512, 0, 300);
				for (int32 i = 0; i < 3; ++i) M.Step();
				M.Press(SD2Pad::Cross, Dirs[d]);
				const int32 Dive = M.A.Runner.Id;
				FVector PrevP = M.A.BoneT[0];
				FIntVector PrevA(M.A.Loco.X, M.A.AnchorY, M.A.Loco.Z);
				FString Jumps;
				for (int32 t = 0; t < 120 && M.A.State != ESD2FighterState::Free; ++t)
				{
					M.Step();
					const FVector P = M.A.BoneT[0];
					const FIntVector A(M.A.Loco.X, M.A.AnchorY, M.A.Loco.Z);
					const double JP = FVector::Dist(P, PrevP);
					if (JP > 260.0)
					{
						Jumps += FString::Printf(TEXT(" [t%d %x/%d/%d f%d pelvis jump %.0f anchor (%d,%d,%d)->(%d,%d,%d)]"), t, M.A.Runner.Id, M.A.Runner.Var, M.A.Runner.Sel, M.A.Runner.Frame, JP,
							PrevA.X, PrevA.Y, PrevA.Z, A.X, A.Y, A.Z);
					}
					PrevP = P; PrevA = A;
				}
				Info(FString::Printf(TEXT("DIAG dive %x target %d (B %s) ->%s"), Dive, Target, *M.B.DebugString().Left(40), Jumps.IsEmpty() ? TEXT(" smooth") : *Jumps));
			}
		}

		// after a punch: frames until free, then until a held direction moves him
		{
			M.Setup(-450, 450);
			M.Press(SD2Pad::Cross);
			int32 t = 0;
			for (; t < 120 && M.A.State != ESD2FighterState::Free; ++t) M.Step();
			const int32 X0 = M.A.Loco.X;
			int32 u = 0;
			for (; u < 120 && FMath::Abs(M.A.Loco.Z) < 30; ++u) M.Step(SD2Pad::Up, u == 0 ? SD2Pad::Up : 0);
			Info(FString::Printf(TEXT("DIAG punch %x: free after %d frames, walking after %d more (A %s | B %s)"), M.A.Moveset[14], t, u, *M.A.DebugString(), *M.B.DebugString()));
			// punch then hold a direction during the punch
			M.Setup(-450, 450);
			M.Press(SD2Pad::Cross);
			int32 w = 0;
			for (; w < 120 && FMath::Abs(M.A.Loco.Z) < 30; ++w) M.Step(SD2Pad::Up, 0);
			Info(FString::Printf(TEXT("DIAG punch holding Up from the start: moves after %d frames"), w));
		}

		// rapid motion restarts (each restart re-arms the presentation's inertial blend: a burst looks frozen)
		{
			M.Setup(-450, 450);
			struct FIn { int32 From; uint16 Held; uint16 Press; };
			TArray<FIn> Seq = {
				{ 2, 0, SD2Pad::Cross }, { 40, SD2Pad::Right, 0 }, { 55, 0, 0 }, { 60, SD2Pad::Up, SD2Pad::Cross }, { 62, SD2Pad::Up, 0 }, { 100, SD2Pad::Left, 0 },
				{ 120, SD2Pad::Down, 0 }, { 140, 0, SD2Pad::Circle }, { 142, 0, 0 }, { 260, SD2Pad::Right, 0 }, { 290, SD2Pad::Down | SD2Pad::Right, 0 }, { 320, 0, 0 } };
			int32 LastA = M.A.MotionStarts, LastB = M.B.MotionStarts;
			int32 LastFrameA = 0, LastFrameB = 0;
			FString Burst;
			int32 k = 0;
			for (int32 t = 0; t < 360; ++t)
			{
				while (k + 1 < Seq.Num() && Seq[k + 1].From <= t) ++k;
				const FIn& In = Seq[k];
				const uint16 Press = In.From == t ? In.Press : 0;
				M.Step(In.Held | Press, Press);
				if (M.A.MotionStarts != LastA)
				{
					if (t - LastFrameA <= 3) Burst += FString::Printf(TEXT(" [A t%d %x/%d after %d]"), t, M.A.Runner.Id, M.A.Runner.Var, t - LastFrameA);
					LastA = M.A.MotionStarts; LastFrameA = t;
				}
				if (M.B.MotionStarts != LastB)
				{
					if (t - LastFrameB <= 3) Burst += FString::Printf(TEXT(" [B t%d %x/%d after %d]"), t, M.B.Runner.Id, M.B.Runner.Var, t - LastFrameB);
					LastB = M.B.MotionStarts; LastFrameB = t;
				}
			}
			Info(TEXT("DIAG quick restarts:") + (Burst.IsEmpty() ? FString(TEXT(" none")) : Burst));
		}

		// motions that hold their last frame (the safety net returns them to idle after 30 frames)
		{
			auto Held = [&](FSD2Fighter& F) { return F.Runner.IsPastEnd() && (F.State == ESD2FighterState::Action || F.State == ESD2FighterState::Paired) ? 1 : 0; };
			FString Report;
			for (int32 Who = 0; Who < 2; ++Who)
			{
				TSet<int32> Done;
				FMatch Base;
				Base.Setup(-400, 400);
				const TArray<int32> Moves = (Who == 0 ? Base.A : Base.B).Moveset;
				for (int32 Slot = 0; Slot < Moves.Num(); ++Slot)
				{
					const int32 Id = Moves[Slot];
					if (Done.Contains(Id) || Id == Moves[0] || Id < 0x100) continue;
					Done.Add(Id);
					M.Setup(-400, 400);
					FSD2Fighter& A = Who == 0 ? M.A : M.B;
					FSD2Fighter& V = Who == 0 ? M.B : M.A;
					const bool bPaired = FSD2MotionLibrary::Get().Exists(Id, 0, 1);
					if (bPaired) A.DebugStartPaired(V, Id);
					else { A.PlayMotion(Id); A.State = ESD2FighterState::Action; }
					int32 HA = 0, HV = 0;
					for (int32 t = 0; t < 400; ++t)
					{
						M.Step();
						HA += Held(A);
						HV += bPaired ? Held(V) : 0;
						if (A.State != ESD2FighterState::Paired && A.State != ESD2FighterState::Action && V.State != ESD2FighterState::Paired) break;
					}
					if (HA > 2 || HV > 2)
					{
						Report += FString::Printf(TEXT(" [%s slot %d %x: attacker held %d, victim held %d]"), Who == 0 ? TEXT("Rock") : TEXT("Austin"), Slot, Id, HA, HV);
					}
				}
			}
			Info(TEXT("DIAG held motions:") + (Report.IsEmpty() ? FString(TEXT(" none")) : Report));
		}

		// running clothesline: contact frame and distances through the paired move
		for (int32 Press : { 900, 1200, 1500, 1800 })
		{
			M.Setup(-2600, 600);
			M.Press(SD2Pad::Triangle);
			bool bPressed = false;
			int32 StrikeFrame = -1;
			double AtPair = 0;
			FString After;
			for (int32 t = 0; t < 90; ++t)
			{
				const bool bClose = !bPressed && M.A.IsRunning() && M.A.State == ESD2FighterState::Free && SD2::DistXZ(M.A.RootWorld(), M.B.RootWorld()) < Press;
				bPressed |= bClose;
				const int32 PrevFrame = M.A.Runner.Frame;
				const bool bWasPaired = M.A.State == ESD2FighterState::Paired;
				M.Step(bClose ? SD2Pad::Cross : 0, bClose ? SD2Pad::Cross : 0);
				if (!bWasPaired && M.A.State == ESD2FighterState::Paired)
				{
					StrikeFrame = PrevFrame;
					AtPair = SD2::DistXZ(M.A.RootWorld(), M.B.RootWorld());
				}
				if (M.A.State == ESD2FighterState::Paired && M.A.Runner.Var == 10 && (M.A.Runner.Frame % 4) == 0)
				{
					After += FString::Printf(TEXT(" f%d:%.0f"), M.A.Runner.Frame, SD2::DistXZ(M.A.RootWorld(), M.B.RootWorld()));
				}
			}
			Info(FString::Printf(TEXT("DIAG clothesline press<%d: paired at strike frame %d, %.0f apart; var10%s"), Press, StrikeFrame, AtPair, *After));
		}

		// punch, then grab him while he reels
		for (int32 Wait = 0; Wait <= 40; Wait += 5)
		{
			M.Setup(-450, 450);
			M.Press(SD2Pad::Cross);
			for (int32 i = 0; i < Wait; ++i) M.Step();
			const FString Before = M.B.DebugString().Left(30);
			const double Dist = SD2::DistXZ(M.A.RootWorld(), M.B.RootWorld());
			const ESD2FighterState AS = M.A.State;
			int32 Got = -1;
			for (int32 t = 0; t < 40 && Got < 0; ++t)
			{
				const bool bPress = M.A.State == ESD2FighterState::Free && M.A.Runner.Id != 0xDC;
				M.Step(bPress ? (SD2Pad::Circle | SD2Pad::Up) : 0, bPress ? SD2Pad::Circle : 0);
				if (M.A.State == ESD2FighterState::Paired) Got = t;
			}
			Info(FString::Printf(TEXT("DIAG punch, wait %d (A %s, B %s, %.0f apart) -> grab %s"), Wait, AS == ESD2FighterState::Free ? TEXT("free") : TEXT("busy"), *Before, Dist,
				Got >= 0 ? *FString::Printf(TEXT("%x after %d"), M.A.Runner.Id, Got) : TEXT("MISS")));
		}

		// grabbing a stunned man
		for (int32 Mot : { 0x1C7, 0x1C8, 0x1C9, 0x1C2, 0, 1, 2 })
		{
			M.Setup(-400, 400);
			M.B.Stun = 0;
			M.B.PlayMotion(Mot);
			M.B.State = ESD2FighterState::Down;
			M.B.Stun = 300;
			for (int32 i = 0; i < 4; ++i) M.Step();
			M.Press(SD2Pad::Circle);
			const int32 Reach = M.A.Runner.Id;
			const int32 Got = M.RunUntil([&] { return M.A.State == ESD2FighterState::Paired; }, 20);
			Info(FString::Printf(TEXT("DIAG ground grab B in %x (reach %x) -> %s | B %s"), Mot, Reach, Got >= 0 ? *FString::Printf(TEXT("paired %x"), M.A.Runner.Id) : TEXT("MISS"), *M.B.DebugString()));
		}
		for (int32 Mot : { 3, 0x191, 0x12C, 0x14A })
		{
			for (int32 Var : { 0, 2 })
			{
				if (!FSD2MotionLibrary::Get().Exists(Mot, Var, 0)) continue;
				M.Setup(-400, 400);
				M.B.PlayMotion(Mot, Var);
				M.B.State = ESD2FighterState::Action;
				M.B.Stun = 200;
				M.Step();
				M.Press(SD2Pad::Circle, SD2Pad::Up);
				const int32 Got = M.RunUntil([&] { return M.A.State == ESD2FighterState::Paired; }, 20);
				Info(FString::Printf(TEXT("DIAG grab B in %x/%d -> %s (A %s | B %s)"), Mot, Var, Got >= 0 ? *FString::Printf(TEXT("paired %x"), M.A.Runner.Id) : TEXT("MISS"), *M.A.DebugString().Left(50), *M.B.DebugString()));
			}
		}
	}
}

namespace
{
	// ---- reversals (RE/reversal_findings.md) ----------------------------------------------------------------------

	constexpr int32 NoTap = MIN_int32;
	bool bRevLog = false;                                            // -revlog: every frame of every RevRun

	/** what one scripted exchange came to, at the frame A's move met B */
	struct FRevRun
	{
		int32 Contact = -1;          // frame (A acts from t = 0) A's move met B: A paired, B hit, or B countered
		int32 Timer = -2;            // B's +0x350 at that frame
		int32 AMot = -1, AVar = -1, ASel = -1, BMot = -1, BSel = -1;
		int32 BRev = -1;             // B's counter motion (LastReversal), -1 none
		int32 BHits = 0;             // hits B had taken by then
		int32 AStun = 0, BStun = 0;
		bool bAWhipped = false;
		FString Desc;
	};

	/**
	 *  Stage, then step from t = Start: A's pad comes from APad(t) for t >= 0 (pressed = new bits), B taps BTap (one
	 *  frame) at t = BAt, holding BHold from BHoldFrom up to it. Stops at the frame A's move meets B.
	 */
	FRevRun RevRun(FMatch& M, const TFunction<void()>& StageFn, const TFunction<uint16(int32)>& APad, int32 BAt,
		uint16 BTap = SD2Pad::Square | SD2Pad::Down, int32 Start = -16, uint16 BHold = 0, int32 BHoldFrom = NoTap, int32 Limit = 80)
	{
		FRevRun R;
		M.Setup(-450, 450);
		StageFn();
		const int32 H0 = M.B.Deeds.HitsTaken;
		uint16 PrevA = 0, PrevB = 0;
		for (int32 t = Start; t < Limit && R.Contact < 0; ++t)
		{
			const uint16 PA = t >= 0 ? APad(t) : 0;
			uint16 PB = (BHoldFrom != NoTap && t >= BHoldFrom && t < BAt) ? BHold : 0;
			if (t == BAt) PB |= BTap;
			M.Step(PA, PA & ~PrevA, PB, PB & ~PrevB);
			if (bRevLog)
			{
				Info(FString::Printf(TEXT("revrun t%d padA %x padB %x | A %s | B %s timer %d"), t, PA, PB, *M.A.DebugString(), *M.B.DebugString(), M.B.ReverseTimer));
			}
			PrevA = PA;
			PrevB = PB;
			if (t >= 0 && (M.A.State == ESD2FighterState::Paired || M.B.Deeds.HitsTaken != H0 || M.B.LastReversal != -1))
			{
				R.Contact = t;
			}
		}
		R.Timer = M.B.ReverseTimer;
		R.AMot = M.A.Runner.Id; R.AVar = M.A.Runner.Var; R.ASel = M.A.Runner.Sel;
		R.BMot = M.B.Runner.Id; R.BSel = M.B.Runner.Sel;
		R.BRev = M.B.LastReversal;
		R.BHits = M.B.Deeds.HitsTaken - H0;
		R.AStun = M.A.Stun; R.BStun = M.B.Stun;
		R.bAWhipped = M.A.bWhipped;
		R.Desc = FString::Printf(TEXT("contact t%d timer %d | A %x/%d/%d | B %x/%d rev %x hits %d stun %d face %x"),
			R.Contact, R.Timer, R.AMot, R.AVar, R.ASel, R.BMot, R.BSel, R.BRev, R.BHits, R.BStun, M.B.Loco.Facing);
		return R;
	}

	bool Countered(const FRevRun& R, int32 Id)
	{
		return R.BRev == Id && R.AMot == Id && R.ASel == 0 && R.BMot == Id && R.BSel == 1;
	}

	void TestReversals()
	{
		FMatch M;
		if (!M.Setup(-450, 450))
		{
			Check(false, TEXT("reversals: fighters"));
			return;
		}
		const FSD2MotionLibrary& Lib = FSD2MotionLibrary::Get();
		auto Once = [](uint16 Pad) { return TFunction<uint16(int32)>([Pad](int32 t) -> uint16 { return t == 0 ? Pad : 0; }); };
		auto None = [] {};
		int32 DemoOk = 0, DemoN = 0;
		auto Demo = [&](bool bOk, const TCHAR* What)
		{
			++DemoN;
			DemoOk += bOk ? 1 : 0;
			Check(bOk, FString::Printf(TEXT("reversal demo event %s"), What));
		};

		// ---- the window: Square opens +0x350 in a reversible motion, counting 0..20, then -1; only 0..8 counters
		{
			M.Setup(-450, 1450);
			M.Step();
			M.Step(SD2Pad::Square | SD2Pad::Down, SD2Pad::Square | SD2Pad::Down);
			const bool bTap = M.A.Runner.Id == 0xDE && M.A.Runner.Var == 2 && M.A.ReverseTimer == 0;
			int32 Max = 0, Closed = -1;
			for (int32 t = 1; t < 30 && Closed < 0; ++t)
			{
				M.Step();
				Max = FMath::Max(Max, M.A.ReverseTimer);
				if (M.A.ReverseTimer == -1) Closed = t;
			}
			Check(bTap && Max == 20 && Closed == 21, FString::Printf(TEXT("Square + a fresh direction from idle: tap 0xDE var 2, window 0..%d, closed after %d frames"), Max, Closed));

			M.Setup(-450, 1450);
			M.Step();
			M.Press(SD2Pad::Square);
			Check(M.A.Runner.Id == 0xDE && M.A.Runner.Var == 0 && M.A.ReverseTimer == -1 && M.A.State == ESD2FighterState::Blocking,
				FString::Printf(TEXT("plain Square from idle: the block 0xDE var 0, no window (%s, timer %d)"), *M.A.DebugString(), M.A.ReverseTimer));
			M.Step(SD2Pad::Square | SD2Pad::Left, SD2Pad::Left);
			Check(M.A.Runner.Id == 0xDE && M.A.Runner.Var == 2 && M.A.ReverseTimer == 0 && M.A.BlockCooldown == 30,
				FString::Printf(TEXT("blocking + a direction: the tap 0xDE var 2, window open, block cooldown %d"), M.A.BlockCooldown));
			for (int32 t = 0; t < 12; ++t) M.Step();
			M.Press(SD2Pad::Square);
			Check(M.A.Runner.Id != 0xDE, FString::Printf(TEXT("no block during the 30-frame cooldown (%x, cooldown %d)"), M.A.Runner.Id, M.A.BlockCooldown));

			// a held direction is no fresh direction: Square while walking straight is a block
			M.Setup(-450, 1450);
			for (int32 t = 0; t < 6; ++t) M.Step(SD2Pad::Up, t == 0 ? SD2Pad::Up : 0);
			M.Step(SD2Pad::Up | SD2Pad::Square, SD2Pad::Square);
			Check(M.A.Runner.Id == 0xDE && M.A.Runner.Var == 0 && M.A.ReverseTimer == -1,
				FString::Printf(TEXT("Square while holding the same direction: block, no window (%x/%d timer %d)"), M.A.Runner.Id, M.A.Runner.Var, M.A.ReverseTimer));

			// dazed / down: Square alone opens it (FUN_8004578C)
			M.Setup(-450, 1450);
			Stage(M.A, -450, 0, 0xC00, 3, 300);
			M.Step();
			M.Press(SD2Pad::Square);
			Check(M.A.ReverseTimer == 0 && M.A.Runner.Id == 3, FString::Printf(TEXT("dazed (3): Square alone opens the window (timer %d)"), M.A.ReverseTimer));

			// the Square charge in a run is not a reversal press
			M.Setup(-2200, 2000);
			M.Press(SD2Pad::Triangle);
			for (int32 i = 0; i < 4; ++i) M.Step();
			M.Press(SD2Pad::Square);
			Check(M.A.Runner.Id == 0x33 && M.A.ReverseTimer == -1, FString::Printf(TEXT("Square in a run: charge 0x33, window shut (timer %d)"), M.A.ReverseTimer));
		}

		// ---- front grapple (Circle + Up = slot 7): measure the contact, then tap at each distance from it
		const uint16 GrabUp = SD2Pad::Circle | SD2Pad::Up;
		const FRevRun Base = RevRun(M, None, Once(GrabUp), NoTap);
		Check(Base.Contact >= 0 && Base.AMot == M.A.Moveset[7], FString::Printf(TEXT("front grapple baseline: slot 7 %x: %s"), M.A.Moveset[7], *Base.Desc));
		const int32 C = Base.Contact;
		const int32 FrontCounter = (Lib.Exists(M.A.Moveset[7], 90, 0) && Lib.Exists(M.A.Moveset[7], 90, 1)) ? M.A.Moveset[7] : 0x328;
		{
			FString Line;
			bool bOk = true;
			for (int32 K : { 0, 1, 4, 8 })
			{
				const FRevRun R = RevRun(M, None, Once(GrabUp), C - K);
				const bool bGood = R.Contact == C && R.Timer == K && R.BRev == FrontCounter && R.AMot == FrontCounter && R.ASel == 0 && R.BSel == 1 && R.BStun == 0 && R.BHits == 0;
				bOk &= bGood;
				Line += FString::Printf(TEXT(" [tap %d before: %s]"), K, *R.Desc);
			}
			Check(bOk, FString::Printf(TEXT("front grapple countered %x when tapped 0..8 frames before contact:%s"), FrontCounter, *Line));
			Demo(RevRun(M, None, Once(GrabUp), C - 4).BRev == 0x328 && RevRun(M, None, Once(GrabUp), C).BRev == 0x328,
				TEXT("demo1 t444 / demo3 t526: walking / idle victim, Sq+dir 4 / 0 frames before the 0xDC contact -> 0x328"));
			for (int32 K : { 9, 12 })
			{
				const FRevRun R = RevRun(M, None, Once(GrabUp), C - K);
				Check(R.BRev == -1 && R.AMot == M.A.Moveset[7] && R.ASel == 0, FString::Printf(TEXT("front grapple: tapped %d frames before (too early) -> the move lands: %s"), K, *R.Desc));
			}
			const FRevRun Late = RevRun(M, None, Once(GrabUp), C + 1);
			Check(Late.BRev == -1 && Late.AMot == M.A.Moveset[7], FString::Printf(TEXT("front grapple: tapped 1 frame after (too late) -> the move lands: %s"), *Late.Desc));
			const FRevRun Block = RevRun(M, None, Once(GrabUp), C - 3, SD2Pad::Square);
			Check(Block.BRev == -1 && Block.AMot == M.A.Moveset[7], FString::Printf(TEXT("front grapple on a plain Square block -> the move lands: %s"), *Block.Desc));
			const FRevRun Held = RevRun(M, None, Once(GrabUp), C - 3, SD2Pad::Square | SD2Pad::Down, -16, SD2Pad::Down, C - 10);
			Check(Held.BRev == -1 && Held.AMot == M.A.Moveset[7], FString::Printf(TEXT("front grapple, Square with a long-held direction (block) -> the move lands: %s"), *Held.Desc));
		}

		// ---- from behind: 0x387; the whip (no stick): 0x321, the grappler is whipped (stun T[0] + 60 = 120)
		{
			// (a man standing free turns to face his opponent: the back is offered by one in a motion, dazed here)
			auto Behind = [&] { Stage(M.B, 450, 0, 0xC00, 3, 300); };
			const FRevRun B0 = RevRun(M, Behind, Once(GrabUp), NoTap);
			const FRevRun R = RevRun(M, Behind, Once(GrabUp), B0.Contact - 3, SD2Pad::Square);
			Check(B0.AMot == M.A.Moveset[0x15 + 3] && Countered(R, 0x387) && R.BStun == 0,
				FString::Printf(TEXT("rear grapple (slot 24 %x) countered -> 0x387: %s"), M.A.Moveset[0x15 + 3], *R.Desc));
			Demo(Countered(R, 0x387), TEXT("demo1 t1554 / demo2 t1650: grabbed from behind in the window -> 0x387"));

			const FRevRun W0 = RevRun(M, None, Once(SD2Pad::Circle), NoTap);
			const FRevRun W = RevRun(M, None, Once(SD2Pad::Circle), W0.Contact - 4);
			Check(W0.AMot == 0x320 && Countered(W, 0x321) && W.bAWhipped && W.AStun == 120 && W.BStun == 0,
				FString::Printf(TEXT("Irish whip countered -> 0x321, the grappler whipped with stun %d: %s"), W.AStun, *W.Desc));
			Demo(Countered(W, 0x321) && W.AStun == 120, TEXT("demo3 t229 / t978: whip reversed -> 0x321, grappler stun 120"));
			// he is the one who runs
			M.RunUntil([&] { return M.A.Runner.Id == 0x32 || M.A.Runner.Id == 0x3C; }, 120);
			Check(M.A.Runner.Id == 0x32 || M.A.Runner.Id == 0x3C, FString::Printf(TEXT("0x321: the grappler is sent running: A %s | B %s"), *M.A.DebugString(), *M.B.DebugString()));
		}

		// ---- a man running at him (slot 61): 0x32C (or the move's own variant 90)
		{
			// a whipped runner (his Square is no charge: the window opens). 1350 away like demo3 t618 (1440 at the run
			// start, 1106 at the grab start): from 900 the man in the way stops him (in-ring run tail, +0x1FE) and he is
			// standing again by the contact; in demo3 he stops (0x32 var 2) the frame before it and is still "running"
			auto Runner = [&] { Stage(M.B, 900, 0, 0x400, 0x32); M.B.bWhipped = true; };
			const FRevRun R = RevRun(M, Runner, Once(GrabUp), 3, SD2Pad::Square | SD2Pad::Down, -1);
			const int32 Want = (Lib.Exists(M.A.Moveset[61], 90, 0) && Lib.Exists(M.A.Moveset[61], 90, 1)) ? M.A.Moveset[61] : 0x32C;
			Check(R.BRev == Want && R.AMot == Want && R.BStun == 0, FString::Printf(TEXT("grapple on a runner countered -> %x: %s"), Want, *R.Desc));
			Demo(R.BRev == 0x32C, TEXT("demo3 t625 / t1126: a runner grabbed in the window -> 0x32C"));
		}

		// ---- hanging on the ropes: 0x4B5 (thrown over the top); corner: 0x4E2 (back to it) / 0x387 (facing it)
		{
			auto Ropes = [&]
			{
				Stage(M.A, -1750, 0, 1024);
				Stage(M.B, -2100, 0, 3072, 0x230, 300, 1);
				M.RunUntil([&] { return M.B.Runner.Id == 0x6E; }, 60);
			};
			const FRevRun R0 = RevRun(M, Ropes, Once(GrabUp), NoTap, 0, 0);
			const FRevRun R = RevRun(M, Ropes, Once(GrabUp), R0.Contact - 2, SD2Pad::Square, 0);
			Check(R0.AMot == M.A.Moveset[39] && Countered(R, 0x4B5) && R.BStun == 0, FString::Printf(TEXT("rope grapple countered -> 0x4B5: %s"), *R.Desc));
			Demo(Countered(R, 0x4B5), TEXT("demo3 t386: grabbed on the ropes (0x230) in the window -> 0x4B5"));

			auto Corner = [&]
			{
				Stage(M.B, 2350, 2350, FSD2Locomotion::AngleToward(2350, 2350, 0, 0), 0x96, 300);
				Stage(M.A, 1850, 1850, FSD2Locomotion::AngleToward(1850, 1850, 2350, 2350));
			};
			const FRevRun C0 = RevRun(M, Corner, Once(GrabUp), NoTap, 0, 0);
			const FRevRun CR = RevRun(M, Corner, Once(GrabUp), C0.Contact - 2, SD2Pad::Square, 0);
			Check(C0.AMot == M.A.Moveset[41] && Countered(CR, 0x4E2) && CR.BStun == 0, FString::Printf(TEXT("corner grapple countered -> 0x4E2: %s"), *CR.Desc));

			auto Facing = [&]
			{
				Stage(M.B, 2350, 2350, FSD2Locomotion::AngleToward(2350, 2350, 2880, 2880), 0x97, 300);
				Stage(M.A, 1850, 1850, FSD2Locomotion::AngleToward(1850, 1850, 2350, 2350));
			};
			const FRevRun F0 = RevRun(M, Facing, Once(GrabUp), NoTap, 0, 0);
			const FRevRun FR = RevRun(M, Facing, Once(GrabUp), F0.Contact - 2, SD2Pad::Square, 0);
			Check(Countered(FR, 0x387) && FR.BStun == 0, FString::Printf(TEXT("grapple on a man facing the buckle countered -> 0x387 (baseline %x): %s"), F0.AMot, *FR.Desc));
		}

		// ---- ground grapples: slumped in the corner 0x44F; lying 0x3EF (head) / 0x44F (legs); never the cover
		{
			auto Sitting = [&]
			{
				Stage(M.B, 2350, 2350, FSD2Locomotion::AngleToward(2350, 2350, 0, 0), 0x98, 300);
				Stage(M.A, 1700, 1700, FSD2Locomotion::AngleToward(1700, 1700, 2350, 2350));
			};
			const FRevRun S0 = RevRun(M, Sitting, Once(GrabUp), NoTap, 0, 0);
			const FRevRun S = RevRun(M, Sitting, Once(GrabUp), S0.Contact - 2, SD2Pad::Square, 0);
			Check(Countered(S, 0x44F) && S.BStun == 0, FString::Printf(TEXT("ground grapple on 0x98 countered -> 0x44F (baseline %x): %s"), S0.AMot, *S.Desc));
			Demo(Countered(S, 0x44F), TEXT("demo2 t281: slumped in the corner (0x98), 0xDD in the window -> 0x44F"));

			auto Lying = [&] { Stage(M.B, 350, 0, 0x400, 0, 300); };
			const uint16 GrabLeft = SD2Pad::Circle | SD2Pad::Left;
			const FRevRun L0 = RevRun(M, Lying, Once(GrabLeft), NoTap, 0, 0);
			const FRevRun L = RevRun(M, Lying, Once(GrabLeft), L0.Contact - 2, SD2Pad::Square, 0);
			Check((Countered(L, 0x3EF) || Countered(L, 0x44F)) && L.BStun == 0 && L0.BRev == -1,
				FString::Printf(TEXT("ground grapple (Left) on a man down countered -> 0x3EF / 0x44F (baseline %x): %s"), L0.AMot, *L.Desc));
			const uint16 Cover = SD2Pad::Circle | SD2Pad::Down;
			const FRevRun P0 = RevRun(M, Lying, Once(Cover), NoTap, 0, 0);
			const FRevRun P = RevRun(M, Lying, Once(Cover), P0.Contact - 2, SD2Pad::Square, 0);
			Check(P.BRev == -1 && P.AMot == P0.AMot && P.Timer >= 0 && P.Timer < 9, FString::Printf(TEXT("the cover can't be countered (%x): %s"), P0.AMot, *P.Desc));
		}

		// ---- running grapple (0x35): front 0x32D, behind 0x387
		{
			auto Run = [&](bool bBehind)
			{
				return [&M, bBehind] { Stage(M.A, -2200, 0, 0xC00); Stage(M.B, 600, 0, bBehind ? 0xC00 : 0x400, bBehind ? 3 : -1, bBehind ? 300 : 0); };
			};
			bool bPressed = false;
			auto RunGrab = TFunction<uint16(int32)>([&M, &bPressed](int32 t) -> uint16
			{
				if (t == 0) { bPressed = false; return SD2Pad::Triangle; }
				const bool bClose = !bPressed && M.A.IsRunning() && M.A.State == ESD2FighterState::Free && SD2::DistXZ(M.A.RootWorld(), M.B.RootWorld()) < 850.0;
				bPressed |= bClose;
				return bClose ? SD2Pad::Circle : 0;
			});
			const FRevRun G0 = RevRun(M, Run(false), RunGrab, NoTap);
			// (the reach touches on 0x35 f2, two frames after the Circle: a tap three frames before would come before the
			// Circle, while he is still running at the man - the tap's 0xDE var 2 pushes him out of the run's way)
			const FRevRun G = RevRun(M, Run(false), RunGrab, G0.Contact - 2);
			Check(G0.AMot == M.A.Moveset[55] && Countered(G, 0x32D), FString::Printf(TEXT("running grapple countered in front -> 0x32D: %s"), *G.Desc));
			Demo(Countered(G, 0x32D), TEXT("demo4 t1655: running grab 0x35 on a standing man in the window -> 0x32D"));
			const FRevRun H0 = RevRun(M, Run(true), RunGrab, NoTap);
			const FRevRun H = RevRun(M, Run(true), RunGrab, H0.Contact - 3);
			Check(H0.AMot == M.A.Moveset[59] && Countered(H, 0x387), FString::Printf(TEXT("running grapple countered from behind -> 0x387: %s"), *H.Desc));
		}

		// ---- strikes: the standing strike (slot 14), early / late, from behind, a kick (0xBC4), unreversible
		{
			const FRevRun S0 = RevRun(M, None, Once(SD2Pad::Cross), NoTap);
			Check(S0.Contact >= 0 && S0.BHits == 1, FString::Printf(TEXT("strike baseline: %s"), *S0.Desc));
			const int32 SC = S0.Contact;
			FString Line;
			bool bOk = true;
			// (the tap 0xDE var 2 moves his body, so the hit can come a frame sooner than the baseline's)
			for (int32 K : { 0, 3, 8 })
			{
				const FRevRun R = RevRun(M, None, Once(SD2Pad::Cross), SC - K);
				bOk &= (Countered(R, 0x329) || Countered(R, 0x32B)) && R.Timer >= 0 && R.Timer < 9 && R.BHits == 0 && R.BStun == 0;
				Line += FString::Printf(TEXT(" [%d: %s]"), K, *R.Desc);
			}
			Check(bOk, FString::Printf(TEXT("strike countered (0x329 / 0x32B for a kick) when tapped 0..8 before the hit:%s"), *Line));
			for (int32 K : { 12, -1 })
			{
				const FRevRun R = RevRun(M, None, Once(SD2Pad::Cross), SC - K);
				Check(R.BRev == -1 && R.BHits == 1 && (K < 0 || R.Timer >= 9), FString::Printf(TEXT("strike: tapped %d before the hit (%s) -> he takes it: %s"), K, K > 0 ? TEXT("too early") : TEXT("too late"), *R.Desc));
			}
			auto Behind = [&] { Stage(M.B, 450, 0, 0xC00, 3, 300); };
			const FRevRun B0 = RevRun(M, Behind, Once(SD2Pad::Cross), NoTap);
			const FRevRun B = RevRun(M, Behind, Once(SD2Pad::Cross), B0.Contact - 2, SD2Pad::Square);
			Check(Countered(B, 0x387) && B.BHits == 0, FString::Printf(TEXT("strike from behind countered -> 0x387: %s"), *B.Desc));

			if (Lib.Exists(0xBC4, 0, 0))
			{
				auto Kick = TFunction<uint16(int32)>([&M](int32 t) -> uint16
				{
					if (t == 0) { M.A.PlayMotion(0xBC4); M.A.State = ESD2FighterState::Action; }
					return 0;
				});
				const FRevRun K0 = RevRun(M, None, Kick, NoTap);
				const FRevRun K = RevRun(M, None, Kick, K0.Contact - 1);
				Check(Countered(K, 0x32B), FString::Printf(TEXT("kick 0xBC4 (feet volumes) countered -> 0x32B: %s"), *K.Desc));
				Demo(Countered(K, 0x32B), TEXT("demo3 t674: strike 0xBC4 in the window -> 0x32B"));
			}

			// a dive / rope move (0x20000) can't be countered
			auto Unrev = TFunction<uint16(int32)>([&M](int32 t) -> uint16
			{
				if (t == 1) M.A.Flags |= 0x20000;
				return t == 0 ? SD2Pad::Cross : 0;
			});
			const FRevRun U = RevRun(M, None, Unrev, SC - 3);
			Check(U.BRev == -1 && U.BHits == 1 && U.Timer >= 0 && U.Timer < 9, FString::Printf(TEXT("an unreversible (0x20000) strike lands through the window: %s"), *U.Desc));
		}

		// ---- running strikes: 0x32D; a strike on a man down: he rolls away (0xE0); the Square charge: 0x326
		{
			auto Run = [&M] { Stage(M.A, -2200, 0, 0xC00); Stage(M.B, 600, 0, 0x400); };
			bool bPressed = false;
			auto RunStrike = TFunction<uint16(int32)>([&M, &bPressed](int32 t) -> uint16
			{
				if (t == 0) { bPressed = false; return SD2Pad::Triangle; }
				const bool bClose = !bPressed && M.A.IsRunning() && M.A.State == ESD2FighterState::Free && SD2::DistXZ(M.A.RootWorld(), M.B.RootWorld()) < 1500.0;
				bPressed |= bClose;
				return bClose ? SD2Pad::Cross : 0;
			});
			const FRevRun R0 = RevRun(M, Run, RunStrike, NoTap);
			const FRevRun R = RevRun(M, Run, RunStrike, R0.Contact - 3);
			Check(Countered(R, 0x32D) && R.BHits == 0, FString::Printf(TEXT("running strike (slot 57 %x) countered -> 0x32D: %s"), M.A.Moveset[57], *R.Desc));

			if (Lib.Exists(0xCF1, 0, 0))
			{
				auto Corner = [&]
				{
					Stage(M.B, 2350, 2350, FSD2Locomotion::AngleToward(2350, 2350, 0, 0), 0x96, 300);
					Stage(M.A, 1750, 1750, FSD2Locomotion::AngleToward(1750, 1750, 2350, 2350));
				};
				auto Cf1 = TFunction<uint16(int32)>([&M](int32 t) -> uint16
				{
					if (t == 0) { M.A.PlayMotion(0xCF1); M.A.State = ESD2FighterState::Action; }
					return 0;
				});
				const FRevRun D0 = RevRun(M, Corner, Cf1, NoTap, 0, 0);
				const FRevRun D = RevRun(M, Corner, Cf1, D0.Contact - 1, SD2Pad::Square | SD2Pad::Down, 0);
				Demo(Countered(D, 0x32D), *FString::Printf(TEXT("demo1 t833 / demo4 t568: running strike 0xCF1 on a man in the corner (0x96) -> 0x32D: %s"), *D.Desc));
			}

			// stomp on a man down: he rolls toward his stick, no damage, the strike plays on
			auto Down = [&M] { Stage(M.B, 500, 0, 0x400, 0, 300); };
			const FRevRun G0 = RevRun(M, Down, Once(SD2Pad::Cross), NoTap);
			const FRevRun G = RevRun(M, Down, Once(SD2Pad::Cross), G0.Contact - 2, SD2Pad::Square | SD2Pad::Up);
			Check(G0.BHits == 1 && G.BRev == 0xE0 && G.BMot == 0xE0 && G.BHits == 0 && G.AMot == G0.AMot,
				FString::Printf(TEXT("ground strike (%x) on a man down in the window -> he rolls away (0xE0): %s"), G0.AMot, *G.Desc));

			bool bCharged = false;
			auto Charge = TFunction<uint16(int32)>([&M, &bCharged](int32 t) -> uint16
			{
				if (t == 0) { bCharged = false; return SD2Pad::Triangle; }
				const bool bClose = !bCharged && M.A.IsRunning() && M.A.State == ESD2FighterState::Free && SD2::DistXZ(M.A.RootWorld(), M.B.RootWorld()) < 1300.0;
				bCharged |= bClose;
				return bClose ? SD2Pad::Square : 0;
			});
			const FRevRun Q0 = RevRun(M, Run, Charge, NoTap);
			const FRevRun Q = RevRun(M, Run, Charge, Q0.Contact - 2);
			Check(Q0.AMot != 0x326 && Countered(Q, 0x326), FString::Printf(TEXT("Square charge (0x33, baseline %x) countered -> 0x326: %s"), Q0.AMot, *Q.Desc));
		}

		// ---- weapons (FUN_8004DBC8): in the window a standing man blocks it from the front (0x280), a man down rolls
		{
			M.Setup(-450, 450);
			M.Step();
			M.Step(0, 0, SD2Pad::Square | SD2Pad::Down, SD2Pad::Square | SD2Pad::Down);
			const int32 H = M.B.Deeds.HitsTaken;
			M.B.TakeItemHit(&M.A, M.B.BoneT[1] + FVector(-300, 0, 0), 0x2);
			Check(M.B.Runner.Id == 0x280 && M.B.Deeds.HitsTaken == H, FString::Printf(TEXT("item hit in the window -> blocked 0x280, no damage: %s"), *M.B.DebugString()));
			M.Setup(-450, 450);
			M.Step();
			M.B.TakeItemHit(&M.A, M.B.BoneT[1] + FVector(-300, 0, 0), 0x2);
			Check(M.B.Runner.Id != 0x280 && M.B.Deeds.HitsTaken == 1, FString::Printf(TEXT("item hit with no window -> he takes it: %s"), *M.B.DebugString()));
			M.Setup(-450, 450);
			Stage(M.B, 450, 0, 0x400, 0, 300);
			M.Step();
			M.Step(0, 0, SD2Pad::Square, SD2Pad::Square);
			M.B.TakeItemHit(&M.A, M.B.BoneT[1], 0x2);
			Check(M.B.Runner.Id == 0xE0 && M.B.LastReversal == 0xE0, FString::Printf(TEXT("item hit on a man down in the window -> rolls away: %s"), *M.B.DebugString()));
		}

		// ---- counters inside paired moves: 0x329 re-reversed at its frame 20; 0x36E -> 0x372 at its frame 25
		{
			auto Chain = [&](int32 Id, bool bVictimPresses, int32 PressF, int32 CheckF) -> bool
			{
				M.Setup(-450, 450);
				M.Step();
				M.A.DebugStartPaired(M.B, Id);
				FSD2Fighter& W = bVictimPresses ? M.B : M.A;
				bool bPressed = false;
				const int32 Sel = W.Runner.Sel;
				for (int32 t = 0; t < 60 && W.Runner.Frame <= CheckF && W.Runner.Id == Id && W.Runner.Sel == Sel; ++t)
				{
					const bool bNow = !bPressed && W.Runner.Frame == PressF;
					bPressed |= bNow;
					const uint16 Pad = bNow ? SD2Pad::Square : 0;
					if (bVictimPresses) M.Step(0, 0, Pad, Pad); else M.Step(Pad, Pad, 0, 0);
				}
				return true;
			};
			Chain(0x329, false, 15, 20);
			const bool bRe = M.B.Runner.Id == 0x329 && M.B.Runner.Sel == 0 && M.A.Runner.Id == 0x329 && M.A.Runner.Sel == 1 && M.A.LastReversal == 0x329;
			Check(bRe, FString::Printf(TEXT("0x329: the countered man taps at frame 15 -> counters back at frame 20 (roles swap): A %s | B %s"), *M.A.DebugString(), *M.B.DebugString()));
			Chain(0x329, false, 11, 20);
			Check(M.A.Runner.Id == 0x329 && M.A.Runner.Sel == 0 && M.A.LastReversal == -1, FString::Printf(TEXT("0x329: tapped at frame 11 (9 before 20) -> too early: %s"), *M.A.DebugString()));
			Chain(0x329, false, 21, 22);
			Check(M.A.Runner.Sel == 0 && M.A.LastReversal == -1, FString::Printf(TEXT("0x329: tapped at frame 21 -> too late: %s"), *M.A.DebugString()));
			if (Lib.Exists(0x36E, 0, 1) && Lib.Exists(0x372, 0, 1))
			{
				Chain(0x36E, true, 20, 25);
				Check(M.A.Runner.Id == 0x372 && M.B.Runner.Id == 0x372 && M.B.Runner.Sel == 1 && M.B.LastReversal == 0x372,
					FString::Printf(TEXT("0x36E: its victim taps at frame 20 -> both 0x372 at frame 25: A %s | B %s"), *M.A.DebugString(), *M.B.DebugString()));
			}
			// the whip combo that leads there: Cross during the whip -> 0x36E at its frame 25
			M.Setup(-450, 450);
			M.Step();
			M.Press(SD2Pad::Circle);
			M.RunUntil([&] { return M.A.Runner.Id == 0x320; }, 20);
			M.Press(SD2Pad::Cross);
			M.RunUntil([&] { return M.A.Runner.Id != 0x320; }, 40);
			Check(M.A.Runner.Id == 0x36E && M.B.Runner.Id == 0x36E, FString::Printf(TEXT("whip + Cross -> the combo 0x36E at frame 25: %s"), *M.A.DebugString()));
		}

		Info(FString::Printf(TEXT("reversal demo events reproduced: %d / %d"), DemoOk, DemoN));
	}

	/**
	 *  Ground-grapple counters by every roster wrestler (RE/reversal_findings.md 4.3). Recomp ground truth
	 *  (RE/dumps/ground_rev_capture, Rock vs Jeff Hardy and Rikishi vs Blackman, raw disc): whoever counters and
	 *  whoever grabs, FUN_80046924 plays the fixed 0x3EF (head) / 0x44F (feet, or slumped in the corner) on both, var 0,
	 *  the attacker on track 0; a face-down man is first turned over (0x41A / 0x47E, 18 frames) and the counter starts
	 *  again; the reverser's track ends '03 16 00': he gets up with 0x16 at the attacker's frame ~37 and is free while
	 *  the attacker still plays his 68 / 67 frames out. No moveset slot is involved.
	 *  Plus FUN_80045EC8 / FUN_80046F2C: a standing / running grab never takes a man whose body still lies (pose test
	 *  FUN_8003F14C / FUN_8003F1A4, e.g. rolling 0xE0 - recomp demo Rock vs Jeff t391: Rock's 0xDC on Jeff in 0xE0 plays
	 *  out without a grab); the port used to grab him (the Rock's MS[22] from behind = the Atomic Drop 0x14C1).
	 */
	void TestGroundReversalsRoster()
	{
		static const TCHAR* Files[4] = { TEXT("TheRock"), TEXT("StoneCold"), TEXT("EddieGuerrero"), TEXT("JeffHardy") };
		static const TCHAR* Names[4] = { TEXT("Rock"), TEXT("Austin"), TEXT("Eddie"), TEXT("Jeff") };
		struct FCase { const TCHAR* Name; int32 Motion; int32 Facing; int32 First; int32 Counter; };
		static const FCase Cases[] = {
			{ TEXT("face up, at the head"), 0, 3072, 0x3EF, 0x3EF },
			{ TEXT("face up, at the feet"), 0, 1024, 0x44F, 0x44F },
			{ TEXT("face down, at the head"), 1, 1024, 0x41A, 0x3EF },
			{ TEXT("face down, at the feet"), 1, 3072, 0x47E, 0x44F },
			{ TEXT("slumped in the corner"), 0x98, 2560, 0x44F, 0x44F } };
		auto Once = [](uint16 Pad) { return TFunction<uint16(int32)>([Pad](int32 t) -> uint16 { return t == 0 ? Pad : 0; }); };
		int32 Ok = 0, N = 0;
		// (who counters, who grabs): each of the four once, plus Eddie vs Jeff both ways
		static const int32 Pairs[5][2] = { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 }, { 3, 2 } };
		for (int32 p = 0; p < 5; ++p)
		{
			const int32 c = Pairs[p][0], g = Pairs[p][1];
			FMatch M;
			M.AFile = Files[g];                                   // the attacker
			M.BFile = Files[c];                                   // the one who counters
			for (const FCase& K : Cases)
			{
				auto StageFn = [&M, &K]
				{
					if (K.Motion == 0x98)
					{
						Stage(M.B, 2350, 2350, K.Facing, 0x98, 400);
						Stage(M.A, 1700, 1700, FSD2Locomotion::AngleToward(1700, 1700, 2350, 2350));
					}
					else
					{
						Stage(M.B, 400, 0, K.Facing, K.Motion, 400);
						Stage(M.A, -300, 0, 3072);
					}
				};
				const FRevRun R = RevRun(M, StageFn, Once(SD2Pad::Circle), 0, SD2Pad::Square);   // settles 16 frames, Circle + the tap together
				// at contact both start the counter (var 0, A track 0); a face-down man: its first frame's 5C 0A / 0B
				// disagrees with A+0x35C -> the turn-over, then the counter again
				const bool bStart = R.AMot == K.Counter && R.ASel == 0 && R.AVar == 0 && R.BMot == K.Counter && R.BSel == 1
					&& R.BRev == K.Counter && R.BStun == 0;
				// play it out: the attacker's counter motion, the reverser's 0x16 get-up
				int32 AFrameAtGetUp = -1, RestartAt = -1, TurnAt = -1, Moveset = 0;
				bool bBFree = false;
				for (int32 t = 0; t < 110; ++t)
				{
					const int32 BWas = M.B.Runner.Id;
					M.Step();
					if (TurnAt < 0 && K.First != K.Counter && M.A.Runner.Id == K.First && M.B.Runner.Id == K.First && M.B.Runner.Sel == 1)
					{
						TurnAt = t;
					}
					if (RestartAt < 0 && TurnAt >= 0 && M.A.Runner.Id == K.Counter && M.B.Runner.Id == K.Counter && M.B.Runner.Sel == 1)
					{
						RestartAt = t;
					}
					if (AFrameAtGetUp < 0 && BWas != 0x16 && M.B.Runner.Id == 0x16 && M.A.Runner.Id == K.Counter)
					{
						AFrameAtGetUp = M.A.Runner.Frame;
					}
					Moveset += (M.A.Runner.Id >= 0x1388 || M.B.Runner.Id >= 0x1388) ? 1 : 0;
					bBFree |= M.B.State == ESD2FighterState::Free && M.A.Runner.Id == K.Counter;
				}
				const bool bOk = bStart && (K.First == K.Counter || (TurnAt == 0 && RestartAt == 18)) && AFrameAtGetUp >= 35 && AFrameAtGetUp <= 39
					&& Moveset == 0 && bBFree;
				++N;
				Ok += bOk ? 1 : 0;
				Check(bOk, FString::Printf(TEXT("ground counter by %s (%s grabs), %s -> %x%s (recomp: the same fixed ids for everyone): %s | turn-over t%d, restart t%d, 0x16 at A f%d, moveset frames %d, B free %d"),
					Names[c], Names[g], K.Name, K.First, K.First != K.Counter ? *FString::Printf(TEXT(" then %x"), K.Counter) : TEXT(""),
					*R.Desc, TurnAt, RestartAt, AFrameAtGetUp, Moveset, bBFree ? 1 : 0));
			}

			// a standing grab (Circle + Up) on a man rolling on the mat toward the grabber (0xE0, lying by the pose test):
			// never taken while he lies, whatever the timing
			for (int32 Mot : { 0xE0, 0x14 })
			{
				int32 Grabbed = 0, Lying = 0;
				FString Last;
				for (int32 Delay = 0; Delay < 16; ++Delay)
				{
					M.Setup(-450, 450);
					Stage(M.B, Mot == 0xE0 ? 1500 : 400, 0, 1024, Mot, 0);   // the roll goes toward -x; the get-up stands up
					Stage(M.A, -300, 0, 3072);
					for (int32 t = 0; t < Delay; ++t)
					{
						M.Step();
					}
					Stage(M.A, M.A.Loco.X, M.A.Loco.Z, 3072, 0xDC);
					M.A.GrabDir = 3;                              // Up
					for (int32 t = 0; t < 12; ++t)
					{
						const bool bLyingNow = M.B.IsGroundTarget();
						M.Step();
						if (M.A.State == ESD2FighterState::Paired)
						{
							Grabbed += bLyingNow ? 1 : 0;
							Last = FString::Printf(TEXT("delay %d: %s | %s"), Delay, *M.A.DebugString(), *M.B.DebugString());
							break;
						}
						Lying += bLyingNow && M.A.Runner.Id == 0xDC && M.A.Runner.Frame >= 6 && M.A.Runner.Frame <= 8 ? 1 : 0;
					}
				}
				Check(Grabbed == 0 && Lying > 0, FString::Printf(TEXT("%s in %x while lying by the pose: a standing grab never takes him (FUN_80045EC8; recomp demo t391): grabbed %d, live grab frames on him lying %d %s"),
					Names[c], Mot, Grabbed, Lying, *Last));
			}
		}
		Info(FString::Printf(TEXT("ground counters by Rock / Austin / Eddie / Jeff as captured: %d / %d"), Ok, N));

		// ground strikes (Cross on a man down: MS[36] / [37] Up-Down / [38] Left-Right) countered: he rolls away (0xE0,
		// revClass 1 of the lying reactions), the striker's own move plays on. Recomp (jeff_strike): Jeff's 0xF0A /
		// 0xF14 Flip Splash / 0xF12 Double Knee Drop and Rock's 0xF0D on Jeff -> 0xE0 every time
		for (int32 c = 0; c < 4; ++c)
		{
			for (int32 k = 0; k < 3; ++k)
			{
				static const uint16 Dirs[3] = { 0, SD2Pad::Up, SD2Pad::Left };
				FMatch M;
				M.AFile = Files[c];
				M.BFile = Files[(c + 1) % 4];
				auto StageFn = [&M] { Stage(M.B, 400, 0, 1024, 0, 400); Stage(M.A, -300, 0, 3072); };
				const FRevRun R0 = RevRun(M, StageFn, Once(SD2Pad::Cross | Dirs[k]), NoTap, SD2Pad::Square);
				const FRevRun R = RevRun(M, StageFn, Once(SD2Pad::Cross | Dirs[k]), FMath::Max(0, R0.Contact - 3), SD2Pad::Square);
				const int32 Want = M.A.Moveset[36 + k];
				Check(R0.AMot == Want && R0.BHits == 1 && R.AMot == Want && R.BRev == 0xE0 && R.BMot == 0xE0 && R.BHits == 0,
					FString::Printf(TEXT("%s's ground strike MS[%d] %x on a man down who taps -> he rolls away 0xE0 (recomp): %s || %s"),
						Names[c], 36 + k, Want, *R0.Desc, *R.Desc));
			}
		}

		// Eddie vs Jeff, both ways: the standing-grab counters are the same fixed ids (recomp
		// eddie_jeff): front + Up on a man standing -> 0x328, from behind on a dazed man (3, after a pick-up) -> 0x387,
		// front, no direction -> 0x321 (the grappler is whipped); none is a moveset move
		for (int32 p = 0; p < 2; ++p)
		{
			const int32 c = p == 0 ? 3 : 2, g = p == 0 ? 2 : 3;   // Jeff counters Eddie, then Eddie counters Jeff
			FMatch M;
			M.AFile = Files[g];
			M.BFile = Files[c];
			struct FSt { const TCHAR* Name; int32 Motion; int32 Facing; uint16 Pad; int32 Want; };
			static const FSt St[] = {
				{ TEXT("front + Up, standing"), -1, 1024, SD2Pad::Circle | SD2Pad::Up, 0x328 },
				{ TEXT("behind + Up, dazed"), 3, 3072, SD2Pad::Circle | SD2Pad::Up, 0x387 },
				{ TEXT("behind + Left, dazed"), 3, 3072, SD2Pad::Circle | SD2Pad::Left, 0x387 },
				{ TEXT("front, no direction"), -1, 1024, SD2Pad::Circle, 0x321 } };
			for (const FSt& K : St)
			{
				auto StageFn = [&M, &K] { Stage(M.B, 300, 0, K.Facing, K.Motion, K.Motion < 0 ? 0 : 400); Stage(M.A, -300, 0, 3072); };
				const FRevRun R0 = RevRun(M, StageFn, Once(K.Pad), NoTap, SD2Pad::Square);
				const FRevRun R = RevRun(M, StageFn, Once(K.Pad), FMath::Max(0, R0.Contact - 3), K.Motion < 0 ? (uint16)(SD2Pad::Square | SD2Pad::Down) : (uint16)SD2Pad::Square);
				Check((R0.AMot >= 0x1388 || R0.AMot == 0x320) && R.BRev == K.Want && R.AMot == K.Want && R.BMot == K.Want && R.ASel == 0 && R.BSel == 1,
					FString::Printf(TEXT("%s counters %s's grab %s -> %x (recomp; baseline his move %x): %s"), Names[c], Names[g], K.Name, K.Want, R0.AMot, *R.Desc));
			}

			// Circle near him lying / in his get-up: 0xDD while his body lies by the pose test (FUN_8003F510), else 0xDC
			// (recomp demo Rock vs Jeff t1164: Jeff in 0x14 f16 -> Rock's 0xDC, Jeff's tap -> 0x387)
			int32 Bad = 0;
			FString BadAt;
			for (int32 Wait = 0; Wait < 20; ++Wait)
			{
				M.Setup(-450, 450);
				Stage(M.B, 300, 0, 3072, 0x14, 0);
				Stage(M.A, -350, 0, 3072);
				for (int32 t = 0; t < Wait; ++t)
				{
					M.Step();
				}
				const bool bLying = M.B.IsGroundTarget();
				const int32 BFrame = M.B.Runner.Frame;
				M.Step(SD2Pad::Circle | SD2Pad::Up, SD2Pad::Circle | SD2Pad::Up);
				const int32 Got = M.A.Runner.Id;
				if (Got != (bLying ? 0xDD : 0xDC))
				{
					++Bad;
					BadAt += FString::Printf(TEXT(" [0x14 f%d lying %d -> %x]"), BFrame, bLying ? 1 : 0, Got);
				}
			}
			Check(Bad == 0, FString::Printf(TEXT("%s Circle near %s in his get-up 0x14: 0xDD while he lies by the pose, else 0xDC:%s"), Names[g], Names[c], *BadAt));
		}
	}
}

namespace
{
	// ---- CPU AI (SD2CpuController.h, RE/ai_port_notes.md) -------------------------------------------------------

	/** one wrestler of one tick of RE/dumps/ai_capture/demo_<n>.jsonl (the memory at the END of the tick) */
	struct FAiRecW
	{
		bool bAi = false;
		int32 Slot = 0, Mot = -1, Sel = 0, Frame = 0, Stun = 0, Loc = 0, A6 = 0, Rev = -1, Facing = 0, X = 0, Z = 0, OppAng = 0;
		int32 Held = 0, Pad = 0;
		uint32 St = 0, Flags = 0;
		FString ActVt;
		FString ActObj;                    // the action object's address / its bytes at the end of the tick
		TArray<uint8> ActHex;
		uint32 F94 = 0;                    // W+0x94 hit flag
		TArray<uint8> Hex;                 // the AI object (0xD8 bytes, '..' = 0)
		TArray<bool> Known;                // byte recorded (not '..': torn seed, early ticks)
		bool bFinal = false;               // this AI stored its final pad (an override / action ran: ra 0x8005470C)
		bool bFinal54 = false;             // the reversal branch (ra 0x8005477C)
		int32 RngBefore = -1;              // RAND() index before this AI's first table draw this tick (-1 none)
		uint8 U8(int32 O) const { return Hex.IsValidIndex(O) ? Hex[O] : 0; }
		uint16 U16(int32 O) const { return (uint16)(U8(O) | U8(O + 1) << 8); }
		int16 S16(int32 O) const { return (int16)U16(O); }
		uint32 U32(int32 O) const { return (uint32)U16(O) | (uint32)U16(O + 2) << 16; }
		bool AllKnown(int32 From, int32 To) const
		{
			for (int32 i = From; i < To; ++i)
			{
				if (!Known.IsValidIndex(i) || !Known[i]) return false;
			}
			return true;
		}
	};

	struct FAiRecTick
	{
		int32 Bd90 = 0;
		uint32 Lcg = 0;
		int32 RngIdx = 0;
		int32 LcgStores = 0;
		FAiRecW W[2];
	};

	uint32 HexU32(const FString& S)
	{
		return (uint32)FCString::Strtoui64(*S, nullptr, 16);
	}

	bool LoadAiDemo(int32 N, TArray<FAiRecTick>& Out)
	{
		TArray<FString> Lines;
		if (!FFileHelper::LoadFileToStringArray(Lines, *SD2RecordedFile(FString::Printf(TEXT("dumps/ai_capture/demo_%d.jsonl"), N))))
		{
			return false;
		}
		for (const FString& L : Lines)
		{
			TSharedPtr<FJsonObject> R;
			if (L.IsEmpty() || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(L), R) || !R.IsValid())
			{
				continue;
			}
			FAiRecTick& T = Out.AddDefaulted_GetRef();
			const TSharedPtr<FJsonObject> G = R->GetObjectField(TEXT("g"));
			T.Bd90 = (int32)G->GetNumberField(TEXT("bd90"));
			T.Lcg = HexU32(G->GetStringField(TEXT("lcg")));
			T.RngIdx = (int32)G->GetNumberField(TEXT("rng_idx"));
			const TSharedPtr<FJsonObject> Ev = R->GetObjectField(TEXT("ev"));
			T.LcgStores = (int32)Ev->GetNumberField(TEXT("lcg"));
			const TArray<TSharedPtr<FJsonValue>>& Ws = R->GetArrayField(TEXT("W"));
			for (int32 k = 0; k < 2 && k < Ws.Num(); ++k)
			{
				const TSharedPtr<FJsonObject> W = Ws[k]->AsObject();
				FAiRecW& O = T.W[k];
				O.Slot = (int32)W->GetNumberField(TEXT("pad_slot"));
				O.Mot = (int32)W->GetNumberField(TEXT("mot"));
				O.Sel = (int32)W->GetNumberField(TEXT("sel"));
				O.Frame = (int32)W->GetNumberField(TEXT("frame"));
				O.Stun = (int32)W->GetNumberField(TEXT("stun"));
				O.Loc = (int32)W->GetNumberField(TEXT("loc"));
				O.A6 = (int32)W->GetNumberField(TEXT("a6"));
				O.Rev = (int32)W->GetNumberField(TEXT("rev"));
				O.Facing = (int32)W->GetNumberField(TEXT("facing"));
				O.X = (int32)W->GetNumberField(TEXT("x"));
				O.Z = (int32)W->GetNumberField(TEXT("z"));
				O.OppAng = (int32)W->GetNumberField(TEXT("opp_ang"));
				O.Held = (int32)W->GetNumberField(TEXT("held"));
				O.Pad = (int32)W->GetNumberField(TEXT("pad"));
				O.St = HexU32(W->GetStringField(TEXT("st")));
				O.F94 = HexU32(W->GetStringField(TEXT("f94")));
				O.Flags = HexU32(W->GetStringField(TEXT("flags")));
				const TSharedPtr<FJsonObject>* Ai = nullptr;
				if (W->TryGetObjectField(TEXT("ai"), Ai) && Ai && Ai->IsValid())
				{
					O.bAi = true;
					const FString H = (*Ai)->GetStringField(TEXT("hex"));
					for (int32 i = 0; i + 1 < H.Len(); i += 2)
					{
						O.Hex.Add(H[i] == TEXT('.') ? 0 : (uint8)(FParse::HexDigit(H[i]) << 4 | FParse::HexDigit(H[i + 1])));
						O.Known.Add(H[i] != TEXT('.'));
					}
				}
				const TSharedPtr<FJsonObject>* Act = nullptr;
				if (W->TryGetObjectField(TEXT("act"), Act) && Act && Act->IsValid())
				{
					(*Act)->TryGetStringField(TEXT("vt"), O.ActVt);
					(*Act)->TryGetStringField(TEXT("obj"), O.ActObj);
					FString AH;
					if ((*Act)->TryGetStringField(TEXT("hex"), AH))
					{
						for (int32 i = 0; i + 1 < AH.Len(); i += 2)
						{
							O.ActHex.Add(AH[i] == TEXT('.') ? 0 : (uint8)(FParse::HexDigit(AH[i]) << 4 | FParse::HexDigit(AH[i + 1])));
						}
					}
				}
				const FString Phase = FString::Printf(TEXT("AI%d"), k);
				for (const TSharedPtr<FJsonValue>& E : Ev->GetArrayField(TEXT("pad")))
				{
					const TArray<TSharedPtr<FJsonValue>>& A = E->AsArray();
					if ((int32)A[0]->AsNumber() == O.Slot && A[4]->AsString() == Phase)
					{
						const FString Ra = A[3]->AsString();
						O.bFinal |= Ra == TEXT("0x8005470C");
						O.bFinal54 |= Ra == TEXT("0x8005477C");
					}
				}
				for (const TSharedPtr<FJsonValue>& E : Ev->GetArrayField(TEXT("rng")))
				{
					const TArray<TSharedPtr<FJsonValue>>& A = E->AsArray();
					if (A[2]->AsString() == Phase && O.RngBefore < 0)
					{
						O.RngBefore = ((int32)A[1]->AsNumber() - 1) & 0xFF;
					}
				}
			}
		}
		return Out.Num() > 0;
	}

	uint32 LcgAdvance(uint32 X, int32 N)
	{
		for (int32 i = 0; i < N; ++i)
		{
			X = X * 0x41C64E6Du + 0x3039u;
		}
		return X;
	}

	/** the AI fields AI_Perceive left in the recorded object R, the W fields from the previous tick's record */
	void InjectAiRecord(FSD2CpuController& C, const FAiRecW& R, const FAiRecW& PrevSelf, const FAiRecW& PrevTgt, int32 SelfTeam)
	{
		FSD2AiPerception& P = C.P;
		P = FSD2AiPerception();
		for (int32 i = 0; i < 4; ++i)
		{
			P.St[i] = R.U32(0x5C + 4 * i);
			P.Loc[i] = R.U8(0x6C + i);
			P.Pos[i].Facing = R.U16(0x78 + 12 * i + 2) & 0xFFF;
			P.Pos[i].Z = R.S16(0x78 + 12 * i + 6);
			P.Pos[i].X = R.S16(0x78 + 12 * i + 8);
		}
		P.Out[0] = R.U8(0x70); P.Out[1] = R.U8(0x71);
		for (int32 i = 0; i < 3; ++i)
		{
			P.Side[i] = R.U8(0x72 + i);
			P.Corner[i] = R.U8(0x75 + i);
		}
		P.Angle = R.U16(0xA8); P.Dist = R.U16(0xAA); P.DistOther = R.U16(0xAC); P.DistPartner = R.U16(0xAE);
		P.B0 = R.U8(0xB0); P.B1 = R.U8(0xB1); P.B2 = R.U8(0xB2); P.DamageLevel = R.U8(0xB3);
		P.Situation = R.U16(0xBE);
		P.FacingTarget = R.U8(0xC6); P.TargetFacing = R.U8(0xC7);
		P.TeamCount[0] = P.TeamCount[1] = 1;
		const FAiRecW* Src[2] = { &PrevSelf, &PrevTgt };
		for (int32 b = 0; b < 2; ++b)
		{
			FSD2AiBody& B = P.Body[b];
			const FAiRecW& W = *Src[b];
			B.Slot = W.Slot; B.Team = b == 0 ? SelfTeam : 1 - SelfTeam; B.Loc = (uint8)W.Loc; B.Role = (uint8)W.A6;
			B.Motion = W.Mot; B.Sel = W.Sel; B.Frame = W.Frame; B.St = P.St[b]; B.Flags = W.Flags; B.Stun = W.Stun; B.Rev = W.Rev;
			B.Facing = P.Pos[b].Facing; B.AnchorX = W.X; B.AnchorZ = W.Z; B.OppAngle = W.OppAng;   // facing: W+0x146 as the AI read it (the record's lags early)
			B.PelvisX = P.Pos[b].X; B.PelvisZ = P.Pos[b].Z;
			B.StickDir = FSD2Locomotion::PadDirection((uint16)W.Held);
			B.TargetSlot = Src[1 - b]->Slot;
			B.PairedSlot = (P.St[b] & 0x4000000) ? Src[1 - b]->Slot : -1;
		}
		P.Body[0].OppDist = P.Dist;
		P.Body[2] = P.Body[1];
		P.Body[3] = P.Body[0];
	}

	/** profile COM id per demo wrestler (CHAR +0x167 of the setup's characters) */
	const int32 DemoProfiles[4][2] = { { 24, 39 }, { 39, 32 }, { 30, 24 }, { 64, 41 } };

	void TestAiUnits()
	{
		int32 Odd = 0;
		for (const auto& T : SD2CpuProfiles())
		{
			Odd += T.Value->GetRowNames() == USD2AiData::GetChanceNames() ? 0 : 1;
		}
		Check(SD2CpuProfiles().Num() == 141 && Odd == 0 && USD2AiData::GetChanceNames().Num() == 474,
			FString::Printf(TEXT("tables of chances: %d (141), %d of them without the default's %d rows (474)"), SD2CpuProfiles().Num(), Odd, USD2AiData::GetChanceNames().Num()));
		const UDataTable* Rock = SD2CpuProfile(21);
		const UDataTable* Austin = SD2CpuProfile(22);
		Check(SD2ChanceOf(Rock, TEXT("Ring_Stands_Reverse_Reversal")) == 0x4345 && SD2ChanceOf(Rock, TEXT("Busy_Reverse_Reversal")) == 0x5445
			&& SD2ChanceOf(Rock, TEXT("Down_Struggle_CrossAnyWay")) == 0x6356 && SD2ChanceOf(Austin, TEXT("Ring_Stands_Reverse_Reversal")) == 0x4345,
			TEXT("COM/0021 (Rock) / COM/0022 (Austin): reversal 0x4345, busy 0x5445, struggle 0x6356"));
		FSD2Fighter F;
		const bool bRockFile = SD2LoadWrestler(F, TEXT("TheRock"));
		Check(bRockFile && Rock && F.CpuProfile == Rock && F.CpuProfileAsReferee == SD2CpuProfile(121), FString::Printf(TEXT("The Rock's chances: %s (21)"), *GetNameSafe(F.CpuProfile)));
		const bool bAustinFile = SD2LoadWrestler(F, TEXT("StoneCold"));
		Check(bAustinFile && Austin && F.CpuProfile == Austin, FString::Printf(TEXT("Stone Cold's chances: %s (22)"), *GetNameSafe(F.CpuProfile)));

		// RNGs: LCG FUN_8007C12C from 0, the RAND() table
		FSD2Rng Rng;
		const int32 R1 = Rng.Rand(), R2 = Rng.Rand();
		Check(R1 == 0 && R2 == (int32)(((0x3039u * 0x41C64E6Du + 0x3039u) >> 16) & 0x7FFF) && FSD2Rng::Table[0] == 0x29 && FSD2Rng::Table[1] == 0x23,
			FString::Printf(TEXT("LCG %d %d, table %02x %02x"), R1, R2, FSD2Rng::Table[0], FSD2Rng::Table[1]));

		// command table FUN_8005333C (no coin): D+X, U+O, pin cover, L1, R1, R2, Tri, Sq, DL+X, UR+X
		struct FCase { uint16 Cmd, Want; } Cases[] = { { 3, 0x4040 }, { 0xA, 0x1020 }, { 0x11, 0x4020 }, { 0x1D, 4 }, { 0x19, 8 }, { 0x1B, 2 },
			{ 0x15, 0x10 }, { 0x17, 0x80 }, { 0x1F, 0xC040 }, { 0x23, 0x3040 }, { 0x99, 0 } };
		int32 Bad = 0;
		for (const FCase& K : Cases)
		{
			Bad += SD2Ai::CommandButtons(K.Cmd, Rng, -1, 0) != K.Want ? 1 : 0;
		}
		Check(Bad == 0, FString::Printf(TEXT("command buttons table (%d wrong)"), Bad));
		Check(SD2Ai::CommandButtons(0x13, Rng, 3, 0) == (0x80 | 0x1000) && SD2Ai::CommandButtons(0x13, Rng, 3, 0x20000) == 0x80
			&& SD2Ai::CommandButtons(0x13, Rng, -1, 0) == (0x80 | 0x4000), TEXT("reversal 0x13 = Square + stick dir + 1 (just Square on an unreversible move)"));
		Rng.Index = 0;
		const uint16 Coin6 = SD2Ai::CommandButtons(6, Rng, -1, 0);
		Check(Coin6 == ((FSD2Rng::Table[0] & 1) ? 0x8040 : 0x2040) && Rng.Index == 1, TEXT("command 6 coin flip from the RAND() table"));

		// SquareRoot0 against the exact root (it rounds through a 192-entry table)
		int32 Worst = 0;
		for (int32 V : { 1, 2, 100, 1000, 12345, 1000000, 4000000, 33554432, 1000000000 })
		{
			const int32 Exact = (int32)FMath::Sqrt((double)V);
			Worst = FMath::Max(Worst, FMath::Abs(SD2::Sqrt(V) - Exact) * 1000 / FMath::Max(1, Exact));
		}
		Check(Worst <= 10, FString::Printf(TEXT("GTE SquareRoot0 within 1%% (worst %d per mille)"), Worst));

		// registry: a number without an action yields no object and ends at once
		FSD2CpuController C;
		C.InitDetached(SD2CpuProfile(21), 2);
		FSD2AiSlot S;
		S.Make(C, 0x7F);
		Check(S.IsEmpty() && !S.Run(C), TEXT("no action 0x7F: no object, ends at once"));
		S.Make(C, 0x53);
		Check(!S.IsEmpty() && FSD2AiActionRegistry::Get().HasOverride(0x4A), TEXT("struggle 0x53 / finisher override 0x4A registered"));
		S.Obj.Reset();
	}

	void TestAiReplay()
	{
		int32 Ticks = 0, AiTicks = 0;
		int32 FaceUnknown = 0;
		int32 SitBad = 0, BBad = 0, FaceBad = 0, SideBad = 0, DistBad = 0, StBad = 0, StWordBad = 0, LcgBad = 0, LcgTicks = 0;
		int32 EvalTicks = 0, EvalMatch = 0, EvalExact = 0, EvalChose = 0;
		int32 PadTicks = 0, PadBad = 0, RevTicks = 0, RevBad = 0, StrTicks = 0, StrBad = 0;
		TArray<FString> Bads;
		auto Note = [&Bads](const FString& S) { if (Bads.Num() < 40) Bads.Add(S); };
		for (int32 Demo = 1; Demo <= 4; ++Demo)
		{
			TArray<FAiRecTick> T;
			if (!LoadAiDemo(Demo, T))
			{
				Check(false, FString::Printf(TEXT("demo_%d.jsonl readable"), Demo));
				continue;
			}
			FSD2AiShared Sh;
			Sh.Setup.bRingOutCount = false;                          // demo rules 0x800808B4: 02 01 01 00 00 01 ...
			FSD2CpuController C[2];
			for (int32 k = 0; k < 2; ++k)
			{
				C[k].InitDetached(SD2CpuProfile(DemoProfiles[Demo - 1][k]), 2);
				C[k].SetShared(&Sh);
			}
			for (int32 t = 1; t < T.Num(); ++t)
			{
				++Ticks;
				const FAiRecTick& Now = T[t];
				const FAiRecTick& Prev = T[t - 1];
				// the LCG chain: every LCG store of the game is FUN_8007C12C
				if (Now.LcgStores > 0)
				{
					++LcgTicks;
					LcgBad += LcgAdvance(Prev.Lcg, Now.LcgStores) != Now.Lcg ? 1 : 0;
				}
				for (int32 k = 0; k < 2; ++k)
				{
					const FAiRecW& R = Now.W[k];
					const FAiRecW& PR = Prev.W[k];
					const FAiRecW& PO = Prev.W[1 - k];
					if (!R.bAi || !PR.bAi || R.U32(0xCC) != PR.U32(0xCC) + 1)
					{
						continue;                                    // the AI did not perceive this tick
					}
					++AiTicks;
					FSD2CpuController& Ai = C[k];

					// ---- perception from the recorded wrestler state
					InjectAiRecord(Ai, R, PR, PO, k);
					StBad += (R.U32(0x5C) != PR.St || R.U32(0x60) != PO.St) ? 1 : 0;
					{
						FSD2Fighter D;
						D.BoneT[0].Y = D.BoneT[4].Y = -5000.0;                // standing: lying only by motion ids
						D.Runner.Id = PR.Mot;
						D.Flags = PR.Flags;
						D.bWhipped = (PR.St & 0x800000) != 0;
						D.NoteState(true);
						StWordBad += ((D.StateWord ^ PR.St) & ~0x800030u) != 0 ? 1 : 0;
					}
					const FSD2AiPerception Want = Ai.P;
					Ai.PerceiveFromBodies();
					const FSD2AiPerception& Got = Ai.P;
					if (Got.Situation != Want.Situation)
					{
						++SitBad;
						Note(FString::Printf(TEXT("demo %d t %d W%d sit %x want %x (self %08x tgt %08x mot %x)"), Demo, t, k, Got.Situation, Want.Situation, Want.St[0], Want.St[1], PR.Mot));
					}
					if (Got.B0 != Want.B0 || Got.B1 != Want.B1 || Got.B2 != Want.B2)
					{
						++BBad;
						Note(FString::Printf(TEXT("demo %d t %d W%d B %d%d%d want %d%d%d"), Demo, t, k, Got.B0, Got.B1, Got.B2, Want.B0, Want.B1, Want.B2));
					}
					if (!R.AllKnown(0x78, 0x90) || !R.AllKnown(0xC6, 0xC8))
					{
						++FaceUnknown;                                // pos records not recorded (torn seed)
					}
					else if (Got.FacingTarget != Want.FacingTarget || Got.TargetFacing != Want.TargetFacing)
					{
						++FaceBad;
						Note(FString::Printf(TEXT("demo %d t %d W%d facing %d%d want %d%d (self %d,%d f%d tgt %d,%d f%d)"), Demo, t, k, Got.FacingTarget, Got.TargetFacing, Want.FacingTarget, Want.TargetFacing,
							Got.Pos[0].X, Got.Pos[0].Z, Got.Pos[0].Facing, Got.Pos[1].X, Got.Pos[1].Z, Got.Pos[1].Facing));
					}
					SideBad += (Got.Side[0] != Want.Side[0] || Got.Side[1] != Want.Side[1] || Got.Corner[0] != Want.Corner[0] || Got.Corner[1] != Want.Corner[1]
						|| Got.Angle != ((PR.OppAng + 0x2000) & 0xFFF)) ? 1 : 0;
					if (Got.DistOther != Want.DistOther)
					{
						++DistBad;
						Note(FString::Printf(TEXT("demo %d t %d W%d +0xAC %d want %d"), Demo, t, k, Got.DistOther, Want.DistOther));
					}

					// ---- evaluator ticks (no final pad store, or the reversal branch): roll order with the seeded LCG
					if (!R.bFinal || R.bFinal54)
					{
						++EvalTicks;
						Sh.MatchTick = Prev.Bd90;
						bool bMatch = false;
						for (int32 j = 0; j <= Now.LcgStores && !bMatch; ++j)
						{
							InjectAiRecord(Ai, R, PR, PO, k);
							Ai.RevLatchGrab = PR.U8(0xCA);
							Ai.RevLatchStrike = PR.U8(0xCB);
							Sh.Rng.Lcg = LcgAdvance(Prev.Lcg, j);
							Sh.Rng.LcgDraws = 0;
							const uint8 Id = Ai.EvaluateForTest();
							if (Id == R.U8(0xBC) && (Id == 0 || Ai.Param == R.U16(0xB4)) && j + Sh.Rng.LcgDraws <= Now.LcgStores)
							{
								bMatch = true;
								EvalMatch++;
								EvalExact += (k == 0 && j == 0) ? 1 : 0;
								EvalChose += Id ? 1 : 0;
							}
						}
						if (!bMatch)
						{
							InjectAiRecord(Ai, R, PR, PO, k);
							Ai.RevLatchGrab = PR.U8(0xCA);
							Ai.RevLatchStrike = PR.U8(0xCB);
							Sh.Rng.Lcg = Prev.Lcg;
							const uint8 Id = Ai.EvaluateForTest();
							Note(FString::Printf(TEXT("demo %d t %d W%d eval: got %x p %x, want act %x p %x sit %x dist %d C6 %d C7 %d B %d%d%d lv %d (lcg stores %d)"), Demo, t, k, Id, Ai.Param,
								R.U8(0xBC), R.U16(0xB4), R.U16(0xBE), R.U16(0xAA), R.U8(0xC6), R.U8(0xC7), R.U8(0xB0), R.U8(0xB1), R.U8(0xB2), R.U8(0xB3), Now.LcgStores));
						}
					}

					// ---- pad output of the press actions (Act_Press / Act_Mash5 / Act_MashX5) and the reversal
					const uint16 Out = R.U16(0xB6);
					const bool bPressClass = R.ActVt == TEXT("0x800123D4") || R.ActVt == TEXT("0x800123BC") || R.ActVt == TEXT("0x800123A4");
					if ((R.bFinal && bPressClass && Out != 0) || R.bFinal54)
					{
						FSD2Rng Rng;
						Rng.Index = (uint8)FMath::Max(0, R.RngBefore);
						const uint16 Cmd = R.bFinal54 ? 0x13 : R.U16(0xB4);
						const uint16 Want2 = SD2Ai::CommandButtons(Cmd, Rng, FSD2Locomotion::PadDirection((uint16)PR.Held), PO.Flags);
						(R.bFinal54 ? RevTicks : PadTicks)++;
						if (Want2 != Out)
						{
							(R.bFinal54 ? RevBad : PadBad)++;
							Note(FString::Printf(TEXT("demo %d t %d W%d cmd %x -> %04x, recorded %04x"), Demo, t, k, Cmd, Want2, Out));
						}
					}
					// ---- the struggle's buttons (one update of a fresh 0x53)
					if (R.bFinal && R.ActVt == TEXT("0x8001238C"))
					{
						InjectAiRecord(Ai, R, PR, PO, k);
						Sh.MatchTick = Prev.Bd90;
						Sh.Rng.Lcg = Prev.Lcg;
						TUniquePtr<FSD2AiAction> A = FSD2AiActionRegistry::Get().MakeAction(Ai, 0x53);
						Ai.Buttons = 0;
						if (A && A->Update() == FSD2AiAction::Continue)
						{
							++StrTicks;
							if (Ai.Buttons != Out)
							{
								++StrBad;
								Note(FString::Printf(TEXT("demo %d t %d W%d struggle -> %04x, recorded %04x"), Demo, t, k, Ai.Buttons, Out));
							}
						}
					}
				}
			}
		}
		Info(FString::Printf(TEXT("AI replay: %d ticks, %d AI ticks"), Ticks, AiTicks));
		for (const FString& B : Bads)
		{
			Info(TEXT("AI replay difference: ") + B);
		}
		Check(LcgTicks > 1000 && LcgBad == 0, FString::Printf(TEXT("AI replay: LCG chain bit-exact on %d ticks (%d wrong)"), LcgTicks, LcgBad));
		Check(AiTicks > 10000 && StBad == 0, FString::Printf(TEXT("AI replay: the AI's state words = W+0x224 of the previous tick (%d wrong)"), StBad));
		Check(StWordBad * 100 <= AiTicks, FString::Printf(TEXT("AI replay: W+0x224 from motion id + flags (pose bits aside): %d / %d differ"), StWordBad, AiTicks));
		Check(SitBad == 0 && BBad == 0 && FaceBad == 0 && SideBad == 0, FString::Printf(TEXT("AI replay: perception (situation %d, B0..B2 %d, facing %d (%d unrecorded), side / corner / angle %d wrong of %d)"), SitBad, BBad, FaceBad, FaceUnknown, SideBad, AiTicks));
		Check(DistBad == 0, FString::Printf(TEXT("AI replay: SquareRoot0 pelvis distances +0xAC (%d wrong)"), DistBad));
		Check(EvalTicks > 1000 && EvalMatch == EvalTicks, FString::Printf(TEXT("AI replay: evaluator decisions %d / %d (%d with an action, %d from the unshifted LCG)"), EvalMatch, EvalTicks, EvalChose, EvalExact));
		Check(PadTicks > 50 && PadBad == 0, FString::Printf(TEXT("AI replay: press-action pad words %d (%d wrong)"), PadTicks, PadBad));
		Check(RevTicks > 10 && RevBad == 0, FString::Printf(TEXT("AI replay: reversal Square + dir in the decision tick %d (%d wrong)"), RevTicks, RevBad));
		Check(StrBad == 0, FString::Printf(TEXT("AI replay: struggle buttons %d (%d wrong)"), StrTicks, StrBad));
	}

	void TestAiSmokeMatch()
	{
		FMatch M;
		if (!M.Setup(-900, 900))
		{
			Check(false, TEXT("AI smoke: fighters"));
			return;
		}
		M.A.Everyone = { &M.A, &M.B };
		M.B.Everyone = { &M.A, &M.B };
		// no knock-outs / submissions: the match has to end in a pinfall (the AI never mashes out of holds)
		static FSD2MatchRules NoKo;
		NoKo.bKnockOuts = false;
		NoKo.bSubmissions = false;
		M.A.Rules = &NoKo;
		M.B.Rules = &NoKo;
		FSD2AiShared Sh;
		Sh.Referee = &M.Ref;
		Sh.Setup = FSD2AiMatchSetup::FromRules(NoKo, 2);
		Sh.Rng.Index = 34;
		M.A.SharedRng = &Sh.Rng;
		M.B.SharedRng = &Sh.Rng;
		FSD2CpuController CA, CB;
		CA.Init(M.A, nullptr, 2);
		CB.Init(M.B, nullptr, 2);
		CA.SetShared(&Sh);
		CB.SetShared(&Sh);
		Check(CA.Profile && CA.Profile == SD2CpuProfile(21) && CB.Profile == SD2CpuProfile(22), FString::Printf(TEXT("AI smoke: %s / %s (Rock 21, Austin 22)"), *CA.GetProfileName(), *CB.GetProfileName()));

		TMap<int32, int32> Starts;
		int32 Reversals = 0, Struggles = 0, PinTries = 0, Counters = 0, FinisherL1 = 0, PinHolds = 0;
		uint16 PrevA = 0, PrevB = 0;
		uint8 LastId[2] = { 0, 0 };
		int32 Tick = 0;
		const int32 Limit = 40000;
		for (; Tick < Limit && M.Ref.Result == ESD2MatchResult::None; ++Tick)
		{
			const uint16 PadA = CA.Tick(0);
			const uint16 PadB = CB.Tick(0);
			FSD2CpuController* Cs[2] = { &CA, &CB };
			for (int32 w = 0; w < 2; ++w)
			{
				const uint8 Id = Cs[w]->GetActionId();
				if (Id && Id != LastId[w])
				{
					++Starts.FindOrAdd(Id);
					Reversals += Id == 0x54 ? 1 : 0;
					Struggles += Id == 0x53 ? 1 : 0;
					PinTries += Id == 0x11 ? 1 : 0;
				}
				LastId[w] = Id;
				FinisherL1 += (Cs[w]->GetOverrideId() == 0x4A && (Cs[w]->GetPad() & SD2Pad::L1)) ? 1 : 0;
			}
			const int32 RevA = M.A.ReverseTimer, RevB = M.B.ReverseTimer;
			const bool bPinA = (M.A.Flags & 0xC00) == 0x800, bPinB = (M.B.Flags & 0xC00) == 0x800;
			M.Step(PadA, PadA & ~PrevA, PadB, PadB & ~PrevB);
			Counters += (RevA < 0 && M.A.ReverseTimer == 0) + (RevB < 0 && M.B.ReverseTimer == 0);
			PinHolds += (!bPinA && (M.A.Flags & 0xC00) == 0x800) + (!bPinB && (M.B.Flags & 0xC00) == 0x800);
			Sh.EndFrame();
			PrevA = PadA;
			PrevB = PadB;
		}
		FString Hist;
		Starts.KeySort([](int32 L, int32 R) { return L < R; });
		for (const auto& KV : Starts)
		{
			Hist += FString::Printf(TEXT("%x:%d "), KV.Key, KV.Value);
		}
		Info(FString::Printf(TEXT("AI smoke actions: %s"), *Hist));
		Info(FString::Printf(TEXT("AI smoke stats: %d ticks, result %d winner %d | strikes %d/%d grapples %d/%d | reversal tries %d, counter windows %d, counters landed %d, struggles %d, pin tries %d, pin holds %d, finisher L1 %d, finishers %d | hp A %d/%d/%d/%d B %d/%d/%d/%d"),
			Tick, (int32)M.Ref.Result, M.Ref.Winner, M.A.HitsLanded, M.B.HitsLanded, M.A.GrapplesLanded, M.B.GrapplesLanded,
			Reversals, Counters, M.A.ReversalsLanded + M.B.ReversalsLanded, Struggles, PinTries, PinHolds, FinisherL1, M.A.Deeds.SpecialsUsed + M.B.Deeds.SpecialsUsed,
			M.A.Hp[0], M.A.Hp[1], M.A.Hp[2], M.A.Hp[3], M.B.Hp[0], M.B.Hp[1], M.B.Hp[2], M.B.Hp[3]));
		Check(M.A.HitsLanded + M.B.HitsLanded >= 5 && M.A.GrapplesLanded + M.B.GrapplesLanded >= 5, TEXT("AI smoke: strikes and grapples land"));
		Check(Reversals > 0 && Struggles > 0, TEXT("AI smoke: reversals and struggles happen"));
		Check(M.Ref.Result == ESD2MatchResult::Pinfall, FString::Printf(TEXT("AI smoke: the match ends in a pinfall (result %d after %d ticks)"), (int32)M.Ref.Result, Tick));
	}

	void TestAiTree()
	{
		// a match with two controllers, each running the tree of the project for himself, against the same match with bare brains stepped in
		// SD2's order: the same pad word every tick, the same result
		UWorld* World = MakeAiWorld(TEXT("SD2AiTreeTest"));
		struct FRun { TArray<uint16> Pads; int32 Result = 0; int32 Ticks = 0; int32 TreeMisses = 0; int32 Steps[3] = {}; int32 Off = 0; };
		auto RunMatch = [World](bool bTree, FRun& Out) -> bool
		{
			TUniquePtr<FMatch> M = MakeUnique<FMatch>();
			if (!M->Setup(-900, 900))
			{
				return false;
			}
			M->A.Everyone = { &M->A, &M->B };
			M->B.Everyone = { &M->A, &M->B };
			static FSD2MatchRules NoKo;
			NoKo.bKnockOuts = false;
			NoKo.bSubmissions = false;
			M->A.Rules = &NoKo;
			M->B.Rules = &NoKo;
			FSD2AiShared Sh;
			Sh.Referee = &M->Ref;
			Sh.Setup = FSD2AiMatchSetup::FromRules(NoKo, 2);
			Sh.Rng.Index = 34;
			M->A.SharedRng = &Sh.Rng;
			M->B.SharedRng = &Sh.Rng;
			FSD2CpuController CA, CB;
			ASD2AIController* TA = nullptr;
			ASD2AIController* TB = nullptr;
			if (bTree)
			{
				TA = World->SpawnActor<ASD2AIController>();
				TB = World->SpawnActor<ASD2AIController>();
				TA->SetupCpu(M->A, nullptr, &Sh, 2);
				TB->SetupCpu(M->B, nullptr, &Sh, 2);
			}
			else
			{
				CA.Init(M->A, nullptr, 2);
				CB.Init(M->B, nullptr, 2);
				CA.SetShared(&Sh);
				CB.SetShared(&Sh);
			}
			uint16 PrevA = 0, PrevB = 0;
			for (Out.Ticks = 0; Out.Ticks < 40000 && M->Ref.Result == ESD2MatchResult::None; ++Out.Ticks)
			{
				const uint16 PadA = bTree ? TA->StepCpu() : CA.Tick(0);
				const uint16 PadB = bTree ? TB->StepCpu() : CB.Tick(0);
				if (bTree)
				{
					++Out.Steps[(int32)TA->LastStep];
					++Out.Steps[(int32)TB->LastStep];
					// the blackboard says what he does and what is on his pad
					const UBlackboardComponent* Board = TA->GetBlackboardComponent();
					FSD2CpuView View;
					TA->GetBrain()->GetView(View);
					Out.Off += !Board || Board->GetValueAsEnum(GET_MEMBER_NAME_CHECKED(FSD2CpuView, Action)) != (uint8)View.Action || Board->GetValueAsInt(GET_MEMBER_NAME_CHECKED(FSD2CpuView, Pad)) != PadA
						|| Board->GetValueAsInt(GET_MEMBER_NAME_CHECKED(FSD2CpuView, Distance)) != View.Distance ? 1 : 0;
				}
				Out.Pads.Add(PadA);
				Out.Pads.Add(PadB);
				M->Step(PadA, PadA & ~PrevA, PadB, PadB & ~PrevB);
				Sh.EndFrame();
				PrevA = PadA;
				PrevB = PadB;
			}
			Out.Result = (int32)M->Ref.Result;
			if (bTree)
			{
				Out.TreeMisses = TA->TreeMisses + TB->TreeMisses;
				TA->Destroy();
				TB->Destroy();
			}
			return true;
		};
		FRun Core, Tree;
		const bool bOk = RunMatch(false, Core) && RunMatch(true, Tree);
		Check(bOk, TEXT("AI tree: fighters"));
		if (bOk)
		{
			int32 FirstDiff = -1;
			for (int32 i = 0; i < FMath::Min(Core.Pads.Num(), Tree.Pads.Num()) && FirstDiff < 0; ++i)
			{
				FirstDiff = Core.Pads[i] != Tree.Pads[i] ? i : -1;
			}
			Info(FString::Printf(TEXT("AI tree: brains %d ticks result %d | controllers %d ticks result %d | frames with something forced %d, with an action %d, with a decision or nothing %d"),
				Core.Ticks, Core.Result, Tree.Ticks, Tree.Result, Tree.Steps[0], Tree.Steps[1], Tree.Steps[2]));
			Check(FirstDiff < 0 && Core.Pads.Num() == Tree.Pads.Num() && Core.Result == Tree.Result,
				FString::Printf(TEXT("AI tree: the controllers play the brains' match pad for pad (first difference at pad %d, %d / %d pads)"), FirstDiff, Core.Pads.Num(), Tree.Pads.Num()));
			Check(Tree.TreeMisses == 0, FString::Printf(TEXT("AI tree: every frame comes to its end in the tree (%d did not)"), Tree.TreeMisses));
			Check(Tree.Steps[1] > 0 && Tree.Steps[2] > 0, TEXT("AI tree: they go on with something and choose something new"));
			Check(Tree.Off == 0, FString::Printf(TEXT("AI tree: the blackboard says what the brain has in mind (%d ticks off)"), Tree.Off));
		}
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
	}

	// ---- CPU AI wave 2, in-ring offence (SD2AiActionsRing.cpp: 0x14, 0x1B..0x1E, overrides 0x27 / 0x4F) ---------

	/** the action object of one wrestler of one tick of a demo capture (+ W+0x94) */
	struct FAiRecAct
	{
		FString Vt, Obj;
		bool bExact = false;               // src 'trace': the bytes are replayed exactly
		int32 F94 = 0;
		TArray<uint8> Hex;
		TArray<bool> Known;
		uint32 U(int32 O, int32 N) const
		{
			uint32 V = 0;
			for (int32 i = N - 1; i >= 0; --i)
			{
				V = V << 8 | (Hex.IsValidIndex(O + i) ? Hex[O + i] : 0);
			}
			return V;
		}
		bool AllKnown(int32 From, int32 To) const
		{
			for (int32 i = From; i < To; ++i)
			{
				if (!Known.IsValidIndex(i) || !Known[i]) return false;
			}
			return true;
		}
	};

	/** two records per tick (same line rule as LoadAiDemo) */
	bool LoadAiDemoActs(int32 N, TArray<FAiRecAct>& Out)
	{
		TArray<FString> Lines;
		if (!FFileHelper::LoadFileToStringArray(Lines, *SD2RecordedFile(FString::Printf(TEXT("dumps/ai_capture/demo_%d.jsonl"), N))))
		{
			return false;
		}
		for (const FString& L : Lines)
		{
			TSharedPtr<FJsonObject> R;
			if (L.IsEmpty() || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(L), R) || !R.IsValid())
			{
				continue;
			}
			const TArray<TSharedPtr<FJsonValue>>& Ws = R->GetArrayField(TEXT("W"));
			for (int32 k = 0; k < 2; ++k)
			{
				FAiRecAct& O = Out.AddDefaulted_GetRef();
				if (k >= Ws.Num())
				{
					continue;
				}
				const TSharedPtr<FJsonObject> W = Ws[k]->AsObject();
				FString F94;
				if (W->TryGetStringField(TEXT("f94"), F94))
				{
					O.F94 = (int32)HexU32(F94);
				}
				const TSharedPtr<FJsonObject>* Act = nullptr;
				if (W->TryGetObjectField(TEXT("act"), Act) && Act && Act->IsValid())
				{
					FString Src, H;
					(*Act)->TryGetStringField(TEXT("vt"), O.Vt);
					(*Act)->TryGetStringField(TEXT("obj"), O.Obj);
					(*Act)->TryGetStringField(TEXT("src"), Src);
					O.bExact = Src == TEXT("trace");
					if ((*Act)->TryGetStringField(TEXT("hex"), H))
					{
						for (int32 i = 0; i + 1 < H.Len(); i += 2)
						{
							O.Hex.Add(H[i] == TEXT('.') ? 0 : (uint8)(FParse::HexDigit(H[i]) << 4 | FParse::HexDigit(H[i + 1])));
							O.Known.Add(H[i] != TEXT('.'));
						}
					}
				}
			}
		}
		return Out.Num() > 0;
	}

	/** the action base fields (+0x00..+0x28) that differ from the recorded object ("" = all equal) */
	FString ActFieldDiff(const FSD2AiAction& O, const FAiRecAct& R, bool bMask, bool bPoint, bool bDir)
	{
		struct FField { int32 Off, Size; uint32 Got; const TCHAR* Name; };
		const FField Fields[] = {
			{ 0x00, 4, (uint32)O.Counter, TEXT("counter") }, { 0x14, 2, (uint32)(uint16)O.Point, TEXT("point") },
			{ 0x16, 2, (uint32)(uint16)O.DownCooldown, TEXT("+16") }, { 0x18, 4, (uint32)O.Dir, TEXT("dir") },
			{ 0x1C, 2, (uint32)O.LastDir, TEXT("lastdir") }, { 0x1E, 2, (uint32)(uint16)O.Hold, TEXT("hold") },
			{ 0x20, 4, (uint32)O.Flag, TEXT("flag") }, { 0x24, 4, O.AbortMask, TEXT("mask") }, { 0x28, 4, (uint32)O.Stage, TEXT("stage") } };
		FString Why;
		for (const FField& F : Fields)
		{
			if ((F.Off == 0x24 && !bMask) || (F.Off == 0x14 && !bPoint) || (F.Off == 0x18 && !bDir) || !R.AllKnown(F.Off, F.Off + F.Size))
			{
				continue;
			}
			const uint32 Want = R.U(F.Off, F.Size);
			if (Want != F.Got)
			{
				Why += FString::Printf(TEXT(" %s %x want %x"), F.Name, F.Got, Want);
			}
		}
		return Why;
	}

	/** a hand-made perception for the action unit tests (self in the ring) */
	void RingPose(FSD2CpuController& C, int32 SX, int32 SZ, int32 SFacing, int32 TX, int32 TZ, int32 TFacing, uint8 TLoc, uint32 SSt, uint32 TSt)
	{
		FSD2AiPerception& P = C.P;
		P = FSD2AiPerception();
		P.Pos[0].X = SX; P.Pos[0].Z = SZ; P.Pos[0].Facing = SFacing & 0xFFF;
		P.Pos[1].X = TX; P.Pos[1].Z = TZ; P.Pos[1].Facing = TFacing & 0xFFF;
		P.Pos[2] = P.Pos[1];
		P.Pos[3] = P.Pos[0];
		P.Loc[0] = P.Loc[3] = 0;
		P.Loc[1] = P.Loc[2] = TLoc;
		P.Out[0] = 0;
		P.Out[1] = TLoc == 1 ? 1 : 0;
		P.St[0] = P.St[3] = SSt;
		P.St[1] = P.St[2] = TSt;
		P.Side[0] = SD2Ai::RingSide(P.Pos[0]);
		P.Side[1] = SD2Ai::RingSide(P.Pos[1]);
		P.Corner[0] = SD2Ai::NearestCorner(P.Pos[0]);
		P.Corner[1] = SD2Ai::NearestCorner(P.Pos[1]);
		P.Dist = P.DistOther = SD2::Dist(SX, SZ, TX, TZ) & 0xFFFF;
		P.Angle = ((int16)(-0x400 - FSD2Locomotion::RAtan2(TZ - SZ, TX - SX)) + 0x2000) & 0xFFF;
		P.Body[0].Loc = 0;
		P.Body[1].Loc = P.Body[2].Loc = TLoc;
		P.Body[0].St = SSt;
		P.Body[1].St = P.Body[2].St = TSt;
		C.Buttons = 0;
	}

	void TestAiCornerTarget()
	{
		// The report: "I stood in a corner, the CPU ran into me but kept running into the ropes". SD2 has no corner
		// branch for a standing target (EvalInInSit2: approach / run / run attack from afar, grabs / strikes near); the
		// run is the player run (Triangle, no stick: straight at him). Its tail in the ring (FUN_80041E10): a push back
		// against the run that is not the ropes (+0x150 within +-0x27F of straight back, +0x163 clear) counts +0x1FE and
		// stops the run (0x32 var 2) on the second such frame. The port only did that on the floor, so in the ring the
		// runner slid round the man in the corner into the ropes and rebounded (0x3C), and the CPU ran again.
		// RE/ai_corner_target_findings.md (SD2 capture: RE/dumps/ai_capture/corner_run.jsonl).
		const int32 CX = -2530, CZ = -2530;                            // a man standing in corner 0 (rope clamp)
		{
			const int32 Starts[][2] = { { 1500, 1500 }, { 1500, -2300 }, { -2300, 1500 }, { 0, -2000 }, { 2000, 0 }, { -800, -2200 }, { -2200, -800 }, { 300, 300 } };
			int32 Good = 0;
			for (const auto& S : Starts)
			{
				FMatch M;
				if (!M.Setup(-1800, 1000))
				{
					Check(false, TEXT("corner target: fighters"));
					return;
				}
				Stage(M.A, CX, CZ, FSD2Locomotion::AngleToward(CX, CZ, S[0], S[1]));   // facing the runner (no idle auto-turn: FUN_8003F220)
				Stage(M.B, S[0], S[1], FSD2Locomotion::AngleToward(S[0], S[1], CX, CZ));
				for (int32 i = 0; i < 3; ++i) M.Step();
				bool bRan = false, bStop = false, bRebound = false, bRope = false;
				int32 StopAt = -1;
				double StopDist = 0.0;
				for (int32 t = 0; t < 110; ++t)
				{
					M.Step(0, 0, t == 0 ? SD2Pad::Triangle : 0, t == 0 ? SD2Pad::Triangle : 0);
					bRan |= M.B.Runner.Id == 0x32 && M.B.Runner.Var != 2;
					bRebound |= M.B.Runner.Id == 0x3C || M.B.Runner.Id == 0x3D;
					bRope |= M.B.IsRunning() && M.B.bRopeContact;
					if (!bStop && bRan && M.B.Runner.Id == 0x32 && M.B.Runner.Var == 2)
					{
						bStop = true;
						StopAt = t;
						StopDist = FVector2D(M.B.RootWorld().X - M.A.RootWorld().X, M.B.RootWorld().Z - M.A.RootWorld().Z).Size();
					}
				}
				Info(FString::Printf(TEXT("corner target run from (%d, %d): ran %d, stop %d at frame %d, %.0f from him, rebound %d, rope %d | B %s | A %s"),
					S[0], S[1], bRan, bStop, StopAt, StopDist, bRebound, bRope, *M.B.DebugString(), *M.A.DebugString()));
				// (a run that starts right along a rope line (|x| or |z| >= 2200: 330 from it) may brush that rope on its
				// last frame before the stop - since the man standing in the corner no longer turns with the runner (SD2: no
				// idle auto-turn, FUN_8003F220) his push stops the run a frame later there; it never rebounds)
				const bool bAlongRope = FMath::Abs(S[0]) >= 2200 || FMath::Abs(S[1]) >= 2200;
				Good += (bRan && bStop && !bRebound && (!bRope || bAlongRope) && StopDist < 900.0) ? 1 : 0;
			}
			Check(Good == UE_ARRAY_COUNT(Starts), FString::Printf(TEXT("corner target: a run at a man standing in the corner stops at him (0x32 var 2), no rope rebound (%d / %d)"),
				Good, (int32)UE_ARRAY_COUNT(Starts)));
		}

		// the CPU's own run (action 0xA, Act_RunToTarget FUN_8005B4D4: Triangle, then 0xE stops it within 1000) at the
		// man standing in the corner, from the same starts; afterwards the evaluator goes on (SD2 demo 3 t149..t170 of
		// RE/dumps/ai_capture/corner_target_try1.jsonl: 0xA from 2650 away along the -x ropes, 0xE at 790, the run
		// stopped (0x32 var 2) 762 from him, then a grab 0x147E; no rope)
		{
			const int32 Starts[][2] = { { 1500, 1500 }, { -2500, 136 }, { 1500, -2300 }, { -2300, 1500 }, { 0, -2000 }, { 2000, 0 }, { 300, 300 } };
			int32 Good = 0;
			for (const auto& S : Starts)
			{
				FMatch M;
				if (!M.Setup(-1800, 1000))
				{
					return;
				}
				M.A.Everyone = { &M.A, &M.B };
				M.B.Everyone = { &M.A, &M.B };
				M.A.bHuman = true;
				FSD2AiShared Sh;
				Sh.Referee = &M.Ref;
				Sh.Setup = FSD2AiMatchSetup::FromRules(FSD2MatchRules::Default(), 2);
				Sh.MatchTick = 100;
				M.A.SharedRng = &Sh.Rng;
				M.B.SharedRng = &Sh.Rng;
				Stage(M.A, CX, CZ, FSD2Locomotion::AngleToward(CX, CZ, S[0], S[1]));   // facing the runner (no idle auto-turn: FUN_8003F220)
				Stage(M.B, S[0], S[1], FSD2Locomotion::AngleToward(S[0], S[1], CX, CZ));
				M.Step();
				FSD2CpuController CB;
				CB.Init(M.B, nullptr, 2);
				CB.SetShared(&Sh);
				uint16 PrevB = 0;
				bool bRan = false, bStop = false, bRebound = false, bNext = false;
				double StopDist = 0.0;
				uint8 NextAct = 0;
				for (int32 t = 0; t < 120 && !bNext; ++t)
				{
					CB.BeginTick(0);
					CB.RunPreTriggers();
					CB.RunBehaviours();
					if (t == 0)
					{
						CB.Param = 0;
						CB.ActionId = 0xA;
						CB.ActionSlot.Make(CB, 0xA);
					}
					else if (!CB.RunOverride() && !CB.RunAction())
					{
						CB.Evaluate();
					}
					const uint16 PadB = CB.EndTick();
					M.Step(0, 0, PadB, PadB & ~PrevB);
					Sh.EndFrame();
					PrevB = PadB;
					bRan |= M.B.Runner.Id == 0x32 && M.B.Runner.Var != 2;
					bRebound |= M.B.Runner.Id == 0x3C || M.B.Runner.Id == 0x3D;
					if (!bStop && bRan && M.B.Runner.Id == 0x32 && M.B.Runner.Var == 2)
					{
						bStop = true;
						StopDist = FVector2D(M.B.RootWorld().X - M.A.RootWorld().X, M.B.RootWorld().Z - M.A.RootWorld().Z).Size();
					}
					if (bStop && CB.GetActionId() != 0 && CB.GetActionId() != 0xA && CB.GetActionId() != 0xE)
					{
						bNext = true;                                   // the evaluator's next choice, at him
						NextAct = CB.GetActionId();
					}
				}
				Info(FString::Printf(TEXT("corner target CPU run 0xA from (%d, %d): ran %d, stopped %d %.0f from him, rebound %d, next action %x (sit %x dist %d) | B %s"),
					S[0], S[1], bRan, bStop, StopDist, bRebound, NextAct, CB.GetSituation(), CB.GetDistance(), *M.B.DebugString()));
				Good += (bRan && bStop && !bRebound && StopDist < 900.0 && bNext) ? 1 : 0;
			}
			Check(Good == UE_ARRAY_COUNT(Starts), FString::Printf(TEXT("corner target: the CPU's run (0xA) at a man in the corner stops at him, then the evaluator picks a move there, no rope (%d / %d)"),
				Good, (int32)UE_ARRAY_COUNT(Starts)));
		}

		// the CPU against a human who stays in the corner (walks back in when moved out, else no input)
		int32 Runs = 0, Stops = 0, Rebounds = 0, Attacks = 0;
		for (int32 Seed = 0; Seed < 4; ++Seed)
		{
			FMatch M;
			if (!M.Setup(-1800, 1000))
			{
				return;
			}
			M.A.Everyone = { &M.A, &M.B };
			M.B.Everyone = { &M.A, &M.B };
			M.A.bHuman = true;
			static FSD2MatchRules NoEnd;                               // nothing ends the match: he keeps going back in
			NoEnd.Falls = ESD2FallRule::None;
			NoEnd.bKnockOuts = false;
			NoEnd.bSubmissions = false;
			NoEnd.bRingOutCount = false;
			M.A.Rules = &NoEnd;
			M.B.Rules = &NoEnd;
			FSD2AiShared Sh;
			Sh.Referee = &M.Ref;
			Sh.Setup = FSD2AiMatchSetup::FromRules(NoEnd, 2);
			Sh.Rng.Index = 34 + Seed * 7;
			Sh.MatchTick = 100;
			M.A.SharedRng = &Sh.Rng;
			M.B.SharedRng = &Sh.Rng;
			Stage(M.A, CX, CZ, FSD2Locomotion::AngleToward(CX, CZ, 1500 - Seed * 800, 1500));   // facing him
			Stage(M.B, 1500 - Seed * 800, 1500, 0xE00);
			M.Step();
			FSD2CpuController CB;
			CB.Init(M.B, nullptr, 2);
			CB.SetShared(&Sh);
			uint16 PrevB = 0, PrevA = 0;
			bool bRunAtCorner = false;
			TMap<int32, int32> Acts, Dists;
			int32 InCorner = 0;
			for (int32 Tick = 0; Tick < 6000 && M.Ref.Result == ESD2MatchResult::None; ++Tick)
			{
				const uint16 PadB = CB.Tick(0);
				const FVector RA = M.A.RootWorld();
				const bool bInCorner = RA.X < -2300 && RA.Z < -2300;
				uint16 PadA = 0;
				if (M.A.State == ESD2FighterState::Free && !bInCorner)
				{
					PadA = (RA.X > -2400 ? SD2Pad::Left : 0) | (RA.Z > -2400 ? SD2Pad::Down : 0);
				}
				const int32 WasId = M.B.Runner.Id, WasVar = M.B.Runner.Var;
				M.Step(PadA, PadA & ~PrevA, PadB, PadB & ~PrevB);
				Sh.EndFrame();
				PrevB = PadB;
				PrevA = PadA;
				const bool bIdleInCorner = bInCorner && (M.A.StateWord & 3);
				if (bIdleInCorner)
				{
					++InCorner;
					++Acts.FindOrAdd(CB.GetActionId());
					++Dists.FindOrAdd((int32)CB.GetDistance() / 500);
				}
				if (M.B.Runner.Id == 0x32 && M.B.Runner.Var != 2 && WasId != 0x32 && bIdleInCorner)
				{
					bRunAtCorner = true;                                // a run starts at the man standing in the corner
					++Runs;
				}
				if (bRunAtCorner && M.B.Runner.Id != WasId)
				{
					if (M.B.Runner.Id == 0x32 && M.B.Runner.Var == 2 && WasVar != 2) { ++Stops; bRunAtCorner = false; }
					else if (M.B.Runner.Id == 0x3C) { ++Rebounds; bRunAtCorner = false;
						Info(FString::Printf(TEXT("corner target: CPU rebound off the ropes at tick %d | B %s | A %s"), Tick, *M.B.DebugString(), *M.A.DebugString())); }
					else if (M.B.Runner.Id != 0x32) { ++Attacks; bRunAtCorner = false; }   // a running attack / grapple
				}
			}
			auto Text = [](TMap<int32, int32>& Of)
			{
				FString T;
				Of.KeySort(TLess<int32>());
				for (const TPair<int32, int32>& P : Of) T += FString::Printf(TEXT(" %x:%d"), P.Key, P.Value);
				return T;
			};
			Info(FString::Printf(TEXT("corner target seed %d: he stands there in %d ticks; actions%s; distances / 500%s"), Seed, InCorner, *Text(Acts), *Text(Dists)));
		}
		Info(FString::Printf(TEXT("corner target CPU (Austin COM 22, difficulty 2, 4 x 6000 ticks): runs at the man in the corner %d -> stopped at him %d, running attacks %d, rope rebounds %d"),
			Runs, Stops, Attacks, Rebounds));
		Check(Runs > 0 && Rebounds == 0, FString::Printf(TEXT("corner target: the CPU's runs at a man standing in the corner never end in the ropes (%d runs, %d rebounds)"), Runs, Rebounds));
	}

	void TestAiRingActions()
	{
		using FA = FSD2AiAction;
		FSD2AiActionRegistry& Reg = FSD2AiActionRegistry::Get();
		Check(Reg.HasAction(0x14) && Reg.HasAction(0x1B) && Reg.HasAction(0x1C) && Reg.HasAction(0x1D) && Reg.HasAction(0x1E)
			&& Reg.HasOverride(0x27) && Reg.HasOverride(0x4F) && !Reg.HasAction(0x27) && !Reg.HasAction(0x4F) && !Reg.HasOverride(0x14) && !Reg.HasOverride(0x1E),
			TEXT("AI ring: 0x14 / 0x1B..0x1E in the action table, 0x27 / 0x4F only in the override table (0x80012400 / 0x80012560)"));

		// ---- replay: every tick of the demo captures where one of these objects runs, against the recorded object
		{
			struct FCls { const TCHAR* Vt; uint8 Id; };
			const FCls Classes[] = { { TEXT("0x80012224"), 0x14 }, { TEXT("0x8001220C"), 0x1B }, { TEXT("0x800121F4"), 0x1C },
				{ TEXT("0x800121DC"), 0x1D }, { TEXT("0x800121C4"), 0x1E } };
			auto ClassOf = [&Classes](const FString& Vt) -> uint8
			{
				for (const FCls& C : Classes) if (Vt == C.Vt) return C.Id;
				return 0;
			};
			int32 Spans[0x20] = {}, Runs[0x20] = {}, Bad[0x20] = {}, Ends[0x20] = {}, Chains[0x20] = {};
			int32 CtorBad = 0, Loaded = 0;
			TArray<FString> Notes;
			for (int32 Demo = 1; Demo <= 4; ++Demo)
			{
				TArray<FAiRecTick> T;
				TArray<FAiRecAct> Acts;
				if (!LoadAiDemo(Demo, T) || !LoadAiDemoActs(Demo, Acts) || Acts.Num() != T.Num() * 2)
				{
					continue;
				}
				++Loaded;
				FSD2AiShared Sh;
				Sh.Setup.bRingOutCount = false;                      // demo rules (TestAiReplay)
				for (int32 k = 0; k < 2; ++k)
				{
					FSD2CpuController Ai;
					Ai.InitDetached(SD2CpuProfile(DemoProfiles[Demo - 1][k]), 2);
					Ai.SetShared(&Sh);
					TUniquePtr<FA> Obj;
					for (int32 t = 1; t < T.Num(); ++t)
					{
						const FAiRecW& R = T[t].W[k];
						const FAiRecW& PR = T[t - 1].W[k];
						const FAiRecW& PO = T[t - 1].W[1 - k];
						const FAiRecAct& A = Acts[t * 2 + k];
						const FAiRecAct& PA = Acts[(t - 1) * 2 + k];
						if (!R.bAi || !PR.bAi || R.U32(0xCC) != PR.U32(0xCC) + 1)
						{
							Obj.Reset();
							continue;
						}
						const uint8 Id = ClassOf(A.Vt);
						auto Prepare = [&]()
						{
							InjectAiRecord(Ai, R, PR, PO, k);
							Sh.MatchTick = T[t - 1].Bd90;
							Ai.Param = PR.U16(0xB4);
							Ai.Buttons = 0;
							// W+0x94 as the abort check reads it (FUN_800542C0 clears it on its second tick)
							Ai.P.Body[0].HitFlag = (PA.F94 != 0 && PR.U8(0xD0) != 1) ? PA.F94 : 0;
						};
						if (Obj)
						{
							const uint8 Was = Obj->Id;
							Prepare();
							const int32 Ret = Obj->Update();
							++Runs[Was];
							const bool bSame = Id == Was && A.Obj == PA.Obj && R.bFinal;
							FString Why;
							if (bSame)
							{
								if (Ret != FA::Continue) Why += FString::Printf(TEXT(" returned %d, want continue"), Ret);
								if (Ai.Buttons != R.U16(0xB6)) Why += FString::Printf(TEXT(" pad %04x want %04x"), Ai.Buttons, R.U16(0xB6));
								if (A.bExact) Why += ActFieldDiff(*Obj, A, true, Was == 0x14, true);
							}
							else if (R.bFinal)
							{
								++Chains[Was];                       // it ran: chained (or 0x1B's 0 = done, no evaluator)
								if (Ret != (int32)R.U8(0xBC)) Why += FString::Printf(TEXT(" returned %d, want %x"), Ret, R.U8(0xBC));
								if (Ai.Buttons != R.U16(0xB6)) Why += FString::Printf(TEXT(" pad %04x want %04x"), Ai.Buttons, R.U16(0xB6));
							}
							else
							{
								++Ends[Was];                         // ended: the evaluator decided in the same tick
								if (Ret != FA::End) Why += FString::Printf(TEXT(" returned %d, want end"), Ret);
							}
							if (!Why.IsEmpty())
							{
								++Bad[Was];
								if (Notes.Num() < 30) Notes.Add(FString::Printf(TEXT("demo %d t %d W%d act %x stage %d:%s"), Demo, t, k, Was, Obj->Stage, *Why));
							}
							if (!bSame)
							{
								Obj.Reset();
							}
						}
						if (!Obj && Id && (!R.bFinal || PA.Vt != A.Vt || PA.Obj != A.Obj))
						{
							Prepare();
							Obj = Reg.MakeAction(Ai, Id);
							++Spans[Id];
							if (!Obj)
							{
								++CtorBad;
								continue;
							}
							if (A.bExact)
							{
								const FString Why = ActFieldDiff(*Obj, A, Id != 0x14, Id == 0x14, false);
								if (!Why.IsEmpty())
								{
									++CtorBad;
									if (Notes.Num() < 30) Notes.Add(FString::Printf(TEXT("demo %d t %d W%d ctor %x:%s"), Demo, t, k, Id, *Why));
								}
							}
							// what the game's constructor leaves as it was in the heap block
							Obj->Dir = (int32)A.U(0x18, 4);
							if (Id == 0x14) Obj->AbortMask = A.U(0x24, 4);
							else Obj->Point = (int32)A.U(0x14, 2);
						}
					}
				}
			}
			for (const FString& N : Notes)
			{
				Info(TEXT("AI ring replay difference: ") + N);
			}
			FString Sum;
			int32 AllBad = 0;
			for (const FCls& C : Classes)
			{
				Sum += FString::Printf(TEXT("%x: %d objects %d updates %d ended %d chained %d wrong | "), C.Id, Spans[C.Id], Runs[C.Id], Ends[C.Id], Chains[C.Id], Bad[C.Id]);
				AllBad += Bad[C.Id];
			}
			Info(TEXT("AI ring replay: ") + Sum);
			Check(Loaded == 4 && Spans[0x14] > 0 && Spans[0x1B] > 0 && Spans[0x1C] > 0 && Spans[0x1E] > 0,
				TEXT("AI ring replay: the demos run 0x14, 0x1B, 0x1C and 0x1E (0x1D: none)"));
			Check(AllBad == 0 && CtorBad == 0, FString::Printf(TEXT("AI ring replay: every update = the recorded pad word, object fields and return (%d wrong, %d constructors wrong)"), AllBad, CtorBad));
		}

		// ---- 0x1D / 0x1E unit runs: target lying outside side 0 (-z); a walker moves 78 / tick on the held
		// direction, Triangle starts a run (0x1D away from his side and back off the far rope, 0x1E into his ropes)
		for (uint8 Id : { 0x1D, 0x1E })
		{
			FSD2CpuController C;
			C.InitDetached(SD2CpuProfile(21), 2);
			const int32 TX = 500, TZ = -3400;
			int32 X = 700, Z = 0, Vz = 0;
			RingPose(C, X, Z, 0, TX, TZ, 0, 1, 2, 0x10);
			TUniquePtr<FA> A = Reg.MakeAction(C, Id);
			TArray<uint16> Pads;
			TArray<int32> Zs;
			int32 Ret = FA::Continue;
			for (int32 t = 0; t < 300 && Ret == FA::Continue && A; ++t)
			{
				RingPose(C, X, Z, 0, TX, TZ, 0, 1, Vz ? 4 : 2, 0x10);
				Ret = A->Update();
				Pads.Add(C.Buttons);
				Zs.Add(Z);
				if ((C.Buttons & 0x10) && !Vz) Vz = Id == 0x1D ? 150 : -150;
				if (Vz)
				{
					Z += Vz;
					if (Z > 2700) Vz = -150;                         // the far rope sends him back
				}
				else
				{
					X += (C.Buttons & 0x8000) ? -78 : (C.Buttons & 0x2000) ? 78 : 0;
					Z += (C.Buttons & 0x1000) ? 78 : (C.Buttons & 0x4000) ? -78 : 0;
				}
			}
			const int32 N = Pads.Num();
			int32 Tri = -1, Sq = -1, Others = 0;
			for (int32 i = 0; i < N; ++i)
			{
				if (Pads[i] == 0x10 && Tri < 0) Tri = i;
				else if (Pads[i] == 0x80 && Sq < 0) Sq = i;
				else if (i >= 3 && Tri < 0 && Pads[i] != (Id == 0x1D ? 0x1000 : 0x4000)) ++Others;
				else if (Tri >= 0 && Pads[i] != 0) ++Others;
			}
			bool bOk = A && N > 4 && Pads[0] == 0x8000 && Pads[1] == 0x8000 && Pads[2] == 0x8000 && Tri > 3 && Others == 0 && Ret == 1;
			if (bOk && Id == 0x1D)
			{
				// Triangle at the first rope distance >= 0xC81 (z >= 321); Square on the way back within 0x5DC (z < -1380),
				// chain 1 within 800 (z < -2080)
				bOk = Zs[Tri - 1] + 2880 >= 0xC81 && Zs[Tri - 2] + 2880 < 0xC81 && Sq > Tri && Zs[Sq] + 2880 < 0x5DC && Zs[Sq - 1] + 2880 >= 0x5DC
					&& Zs[N - 1] + 2880 < 800 && Zs[N - 2] + 2880 >= 800;
			}
			else if (bOk)
			{
				// walks to his ropes (< 800: z < -2080), Triangle, chain 1 on the next tick
				bOk = Sq < 0 && Zs[Tri - 1] + 2880 < 800 && Zs[Tri - 2] + 2880 >= 800 && N - 1 == Tri + 1;
			}
			Check(bOk, FString::Printf(TEXT("AI ring: 0x%X line up (3 x Left), %s, Triangle at tick %d, %sreturn %d after %d ticks"), Id,
				Id == 0x1D ? TEXT("Up away from his side") : TEXT("Down to his ropes"), Tri, Id == 0x1D ? *FString::Printf(TEXT("Square at %d, "), Sq) : TEXT(""), Ret, N));

			// not lined up at the Triangle -> stage 0; the target back in the ring (abort 0x10000) -> 0xE stop running
			TUniquePtr<FA> B = Reg.MakeAction(C, Id);
			RingPose(C, 2000, 0, 0, TX, TZ, 0, 1, 2, 0x10);
			B->Stage = 2;
			const int32 R1 = B->Update();
			const bool bReset = R1 == FA::Continue && B->Stage == 0 && C.Buttons == 0;
			RingPose(C, 2000, 0, 0, TX, -2000, 0, 0, 2, 0x10);
			const int32 R2 = B->Update();
			Check(bReset && R2 == 0xE, FString::Printf(TEXT("AI ring: 0x%X not lined up at the run -> stage 0; target in the ring -> chain 0xE (got %d)"), Id, R2));
		}

		// ---- 0x1B: hold 90 degrees off the runner's line while he comes at me, 0 once he does not
		{
			FSD2CpuController C;
			C.InitDetached(SD2CpuProfile(21), 2);
			int32 Face = -1;
			for (int32 F = 0; F < 0x1000 && Face < 0; F += 8)
			{
				RingPose(C, 0, 0, F, 1000, 0, 0, 0, 1, 4);
				Face = SD2Ai::IsFacing(C.P.Pos[0], C.P.Pos[1], 0x40) ? F : -1;
			}
			const int32 Angle = C.P.Angle;
			const int32 D8 = SD2Ai::AngleToDir8(Angle);
			struct FCase { int32 V; int32 Ret; uint16 Pad; } Cases[] = {
				{ 0x100, FA::Continue, SD2Ai::DirPad((D8 + 2) & 7) }, { 0x500, FA::Continue, 0 },
				{ 0xF00, FA::Continue, SD2Ai::DirPad((D8 - 2) & 7) }, { 0x40, 0, 0 }, { 0xFC0, 0, 0 } };
			int32 Wrong = 0;
			for (const FCase& K : Cases)
			{
				TUniquePtr<FA> A = Reg.MakeAction(C, 0x1B);
				RingPose(C, 0, 0, FMath::Max(Face, 0), 1000, 0, (Angle + 0x800 - K.V) & 0xFFF, 0, 1, 4);
				const int32 R = A->Update();
				Wrong += (R != K.Ret || C.Buttons != K.Pad) ? 1 : 0;
			}
			TUniquePtr<FA> A = Reg.MakeAction(C, 0x1B);
			RingPose(C, 0, 0, (FMath::Max(Face, 0) + 0x400) & 0xFFF, 1000, 0, (Angle + 0x700) & 0xFFF, 0, 1, 4);
			const int32 RNotFacing = A->Update();
			Check(Face >= 0 && Wrong == 0 && RNotFacing == FA::End, FString::Printf(TEXT("AI ring: 0x1B evade (relative facing < 0x200 -> dir + 2, >= 0xE01 -> dir - 2, outside 0x80..0xF80 -> 0; not facing +-0x80 -> end): %d wrong"), Wrong));
		}

		// ---- 0x1C: step across a rebounding man's line while 70 <= offset <= 0x6A4
		{
			FSD2CpuController C;
			C.InitDetached(SD2CpuProfile(21), 2);
			int32 Wrong = 0;
			for (const int32 Off : { 69, 70, 0x6A4, 0x6A5, -300 })
			{
				TUniquePtr<FA> A = Reg.MakeAction(C, 0x1C);
				RingPose(C, 0, 0, 0, Off, -2500, 0, 0, 1, 0x10000);
				const int32 R = A->Update();
				const bool bIn = FMath::Abs(Off) >= 70 && FMath::Abs(Off) <= 0x6A4;
				Wrong += (R != (bIn ? FA::Continue : FA::End) || C.Buttons != (bIn ? (Off > 0 ? 0x2000 : 0x8000) : 0)) ? 1 : 0;
			}
			Check(Wrong == 0, FString::Printf(TEXT("AI ring: 0x1C line up with the runner: the offset window 70..0x6A4, dir toward his line (%d wrong)"), Wrong));
		}

		// ---- 0x14 with the fighters: B down in the centre, A runs to B's corner (0), climbs, dives with D + X
		{
			FMatch M;
			if (M.Setup(-2000, 0))
			{
				M.A.Everyone = { &M.A, &M.B };
				M.B.Everyone = { &M.A, &M.B };
				Stage(M.B, -300, -300, 0, 0, 2000);                    // nearest corner 0 (-x, -z), 3300 from it
				Stage(M.A, -2000, 600, FSD2Locomotion::AngleToward(-2000, 600, -300, -300));
				M.Step();
				FSD2AiShared Sh;
				Sh.Referee = &M.Ref;
				Sh.Setup = FSD2AiMatchSetup::FromRules(FSD2MatchRules::Default(), 2);
				Sh.MatchTick = 100;
				FSD2CpuController CA;
				CA.Init(M.A, nullptr, 2);
				CA.SetShared(&Sh);
				uint16 Prev = 0;
				int32 Tri = 0, Ran = -1, Stage1 = -1, Climb = -1, Top = -1, Chain = -1, DiveCmd = -1, Dive = -1, R1 = 0, R1Even = 0;
				for (int32 t = 0; t < 600 && Dive < 0; ++t)
				{
					CA.BeginTick(0);
					CA.RunPreTriggers();
					CA.RunBehaviours();
					if (t == 0)
					{
						CA.Param = 3;                                // D + X: the evaluator's 0x0394
						CA.ActionId = 0x14;
						CA.ActionSlot.Make(CA, 0x14);
					}
					else if (!CA.RunOverride() && !CA.RunAction())
					{
						CA.Evaluate();
					}
					const uint16 Pad = CA.EndTick();
					const FSD2AiAction* Act = CA.ActionSlot.Obj.Get();
					if (CA.GetActionId() == 0x14 && Act)
					{
						Tri += (Pad & SD2Pad::Triangle) ? 1 : 0;
						if (Act->Stage == 1 && Stage1 < 0) Stage1 = t;
						if (Pad & SD2Pad::R1)
						{
							++R1;
							R1Even += (Sh.MatchTick & 1) ? 0 : 1;
						}
					}
					if (Chain < 0 && CA.GetActionId() == 1 && Top >= 0) Chain = t;
					if (Chain >= 0 && DiveCmd < 0 && (Pad & 0xF0F0) == 0x4040) DiveCmd = t;
					M.Step(Pad, Pad & ~Prev, 0, 0);
					Sh.EndFrame();
					Prev = Pad;
					if (Ran < 0 && (M.A.StateWord & 4)) Ran = t;
					if (Climb < 0 && (M.A.StateWord & 0x80000)) Climb = t;      // 0x9B..0x9D climbing
					if (Top < 0 && (M.A.StateWord & 0x40000)) Top = t;          // 0x99 / 0x9A on top
					for (int32 s = 48; s <= 52 && DiveCmd >= 0 && Dive < 0; ++s)
					{
						Dive = M.A.Runner.Id == M.A.Moveset[s] ? t : -1;
					}
				}
				Info(FString::Printf(TEXT("AI ring 0x14: Triangle %d, running %d, stage 1 %d, climb %d, top %d, chain 1 %d, D+X %d, dive %d (R1 %d, on even ticks %d) | A %s"),
					Tri, Ran, Stage1, Climb, Top, Chain, DiveCmd, Dive, R1, R1Even, *M.A.DebugString()));
				int32 Hit = -1;
				for (int32 t = 0; t < 90 && Dive >= 0 && Hit < 0; ++t)
				{
					M.Step();
					Hit = M.A.HitsLanded > 0 ? t : -1;
				}
				Check(Tri > 0 && Ran >= 0 && Stage1 > Ran && Climb > Ran && Top > Climb && Chain > Top && DiveCmd == Chain + 1 && Dive >= DiveCmd && R1Even == 0 && Hit >= 0,
					FString::Printf(TEXT("AI ring: 0x14 runs (Triangle) into the corner, walks in / climbs (R1 only on odd ticks), chains 1 on top, dives with D + X and lands on him (%d ticks later)"), Hit));
			}
			else
			{
				Check(false, TEXT("AI ring 0x14: fighters"));
			}
		}

		// ---- 0x27 / 0x4F with the fighters: B in a pin hold, the referee counting (state 1)
		for (uint8 Ovr : { 0x27, 0x4F })
		{
			FMatch M;
			if (!M.Setup(-400, 400))
			{
				Check(false, TEXT("AI ring pin break: fighters"));
				continue;
			}
			M.A.Everyone = { &M.A, &M.B };
			M.B.Everyone = { &M.A, &M.B };
			M.Step();
			M.B.Flags = (M.B.Flags & ~0xC00u) | 0x800u;              // (AC & 0xC00) == 0x800: state 0x4000000
			M.B.NoteState(false);
			M.Ref.State = 1;
			FSD2AiShared Sh;
			Sh.Referee = &M.Ref;
			Sh.MatchTick = 100;
			FSD2CpuController CA;
			CA.Init(M.A, nullptr, 2);
			CA.SetShared(&Sh);
			auto Tick = [&]() -> uint16
			{
				CA.BeginTick(0);
				CA.RunPreTriggers();
				if (CA.GetOverrideId() == 0)
				{
					CA.MakeOverride(Ovr, false);                     // B_SavePartner's request (not made in singles)
				}
				const bool bRan = CA.RunOverride();
				const uint16 Pad = CA.EndTick();
				Sh.EndFrame();
				return bRan ? Pad : 0xFFFF;
			};
			// near (800 < 0x6A5) and facing: sub 1 = Cross (0x27) / Circle + a coin direction (0x4F), every other tick
			const uint16 P1 = Tick(), P2 = Tick(), P3 = Tick();
			const FSD2AiAction* O = CA.OverrideSlot.Obj.Get();
			const bool bNear = Ovr == 0x27 ? (P1 == 0x40 && P2 == 0 && P3 == 0x40) : ((P1 & 0xFF) == 0x20 && (P1 & 0xF000) != 0 && P2 == 0 && (P3 & 0xFF) == 0x20);
			// far (> 0x9C5): 0x27 runs (0xA, re-made every tick), 0x4F runs and presses (0xB, +0xB4 = 9) once the
			// running sub-action is done (stage 0)
			Stage(M.A, -2500, 0, FSD2Locomotion::AngleToward(-2500, 0, 400, 0));
			M.Step();
			M.B.Flags = (M.B.Flags & ~0xC00u) | 0x800u;
			M.B.NoteState(false);
			M.Ref.State = 1;
			uint16 F1 = 0;
			int32 FarStage = -1, FarTick = -1;
			for (int32 i = 0; i < 3 && FarTick < 0; ++i)
			{
				F1 = Tick();
				FarStage = CA.OverrideSlot.Obj ? CA.OverrideSlot.Obj->Stage : -1;
				FarTick = (F1 != 0xFFFF && (F1 & (Ovr == 0x27 ? 0x10 : 0xF000))) ? i : -1;
			}
			// 0x4F in singles: my "partner" is myself (+0xAE = 0 < 0x9C5), so it approaches (5) instead of the run
			const bool bFar = Ovr == 0x27 ? (FarTick == 0 && FarStage == 0xA) : (FarTick == 1 && FarStage == 5 && (F1 & 0xFF) == 0);
			// the referee stops counting: the override ends
			M.Ref.State = 0;
			const uint16 E1 = Tick();
			Check(O && bNear && bFar && E1 == 0xFFFF && CA.GetOverrideId() == 0,
				FString::Printf(TEXT("AI ring: override 0x%X near %04x %04x %04x, far %04x (stage %x), ends with the count (%04x)"), Ovr, P1, P2, P3, F1, FarStage, E1));
		}
	}

	// ---- CPU AI wave 2, outside the ring / weapons (SD2AiActionsOutside.cpp) -------------------------------------

	/** every 0xD/0x55, 0x21..0x24, 0x26 object of the demo captures re-run from its creation record, tick by tick (pad
	 *  word, counter, stage, +0xBC, chain / end), then live stage-0 scenarios: leaving the ring, the floor chases and
	 *  orbits, fetching / throwing an item, the pin with item, the count-out return */
	/** a hand-made perception for the cell action tests: self / target at a place each (0 ring, 1 floor, 10 roof) */
	void CellPose(FSD2CpuController& C, int32 SX, int32 SZ, uint8 SLoc, int32 TX, int32 TZ, uint8 TLoc, uint32 SSt, uint32 TSt)
	{
		RingPose(C, SX, SZ, 0, TX, TZ, 0, TLoc, SSt, TSt);
		FSD2AiPerception& P = C.P;
		P.Loc[0] = P.Loc[3] = SLoc;
		P.Body[0].Loc = SLoc;
		P.Out[0] = SLoc == 1 ? 1 : 0;
		P.Out[1] = TLoc == 1 ? 1 : 0;
	}

	/** LADDER / TLC TITLE CPU AI (rule C7; RE/ladder_tlc_findings.md "CPU AI", SD2AiActionsLadder.cpp): actions 0x3A /
	 *  0x3B, override 0x3E, B_LadderWatch, EvalLadderTop + 0x3D, against the disassembly and the recomp's COM vs COM
	 *  samples (RE/dumps/ladder/rec_ladder_cpu1.jsonl / rec_ladder_cpu2.jsonl / rec_tlc_title_cpu1.jsonl) */
	void TestAiLadder()
	{
		FSD2AiActionRegistry& Reg = FSD2AiActionRegistry::Get();
		Check(Reg.HasAction(0x3A) && Reg.HasAction(0x3B) && Reg.HasOverride(0x3E) && !Reg.HasAction(0x3E) && !Reg.HasOverride(0x3A)
			&& !Reg.HasOverride(0x3B), TEXT("AI ladder: registered as the factory 0x80012400 / 0x80012560 (actions 0x3A, 0x3B; override 0x3E)"));

		FSD2Fighter Holder;
		FSD2Prop Ladder(0x35);                                       // item slot 0 (the ladder 0x35, class 6)
		Ladder.Slot = 0;
		Ladder.Location = 0;
		TArray<FSD2Prop*> Items = { &Ladder };
		Holder.Props = &Items;
		auto SetLadder = [&](int32 Motion, int32 X, int32 Z, uint8 Loc)
		{
			Ladder.Location = Loc;
			Ladder.Start(0x5DC, 6);
			Ladder.Place(X, Z, 0);
			Ladder.Runner.Id = Motion;
		};
		auto NewAi = [&](FSD2CpuController& C, FSD2AiShared& Sh, uint8 C7)
		{
			C.Init(Holder, SD2CpuProfile(22), 2);
			Sh.Setup.bLadder = C7 != 0; Sh.Setup.Falls = ESD2FallRule::None; Sh.Setup.bRingOutCount = false;
			C.SetShared(&Sh);
		};

		// ---- ProposeFilter FUN_80054A24: 0x3A / 0x3B only under C7 (0x3A is in the specials lists 0x8008C0F8 / 0x80088DCC)
		{
			FSD2AiShared Sh0, Sh1;
			FSD2CpuController C0, C1;
			NewAi(C0, Sh0, 0);
			NewAi(C1, Sh1, 1);
			CellPose(C0, 0, 0, 0, 1000, 0, 0, 0x1, 0x1);
			CellPose(C1, 0, 0, 0, 1000, 0, 0, 0x1, 0x1);
			FSD2CpuOption Climb, SetUp;
			Climb.Action = ESD2CpuAction::ClimbTheLadder;
			SetUp.Action = ESD2CpuAction::SetUpTheLadder;
			Check(C0.IsRuledOut(Climb) && C0.IsRuledOut(SetUp) && !C1.IsRuledOut(Climb) && !C1.IsRuledOut(SetUp),
				TEXT("AI ladder: climbing it and setting it up only with C7"));
		}

		// ---- B_LadderWatch 0x80058604 (C7): me standing / walking, the target in 0x640 / 0x641 / 0x642 -> override 0x3E
		{
			FSD2AiShared Sh;
			FSD2CpuController C;
			NewAi(C, Sh, 1);
			C.BuildBehavioursForTest();
			FSD2AiBehaviour* Watch = nullptr;
			for (const TUniquePtr<FSD2AiBehaviour>& B : C.Behaviours)
			{
				if (FCString::Strcmp(B->Name(), TEXT("LadderWatch")) == 0) Watch = B.Get();
			}
			FString Got;
			bool bOk = Watch != nullptr;
			const int32 Mots[6] = { 0x640, 0x641, 0x642, 0x643, 0x645, 0x640 };
			const uint32 Sts[6] = { 0x1, 0x2, 0x1, 0x1, 0x1, 0x4 };
			const uint8 Want[6] = { 0x3E, 0x3E, 0x3E, 0, 0, 0 };
			for (int32 i = 0; i < 6 && Watch; ++i)
			{
				CellPose(C, 800, -800, 0, 200, -50, 0, Sts[i], 0);
				C.P.Body[1].Motion = Mots[i];
				C.OverrideReq = 0;
				Watch->Tick(C);
				Got += FString::Printf(TEXT(" %x"), C.OverrideReq);
				bOk &= C.OverrideReq == Want[i];
			}
			FSD2AiShared Shn;
			FSD2CpuController Cn;
			NewAi(Cn, Shn, 0);
			Cn.BuildBehavioursForTest();
			bool bNone = true;
			for (const TUniquePtr<FSD2AiBehaviour>& B : Cn.Behaviours)
			{
				bNone &= FCString::Strcmp(B->Name(), TEXT("LadderWatch")) != 0;
			}
			Check(bOk && bNone, TEXT("AI ladder: B_LadderWatch (C7 only) -> 0x3E for 0x640 / 0x641 / 0x642 while standing / walking:") + Got);
		}

		// ---- 0x3A (FUN_800605DC): lying -> 0x26, carrying in the ring -> 0x3B, not standing -> end, standing far from the
		// centre -> 0x26, near: Triangle, then R1, the run sets +0x20; the run's end (or 0x641) ends it
		{
			FSD2AiShared Sh;
			FSD2CpuController C;
			NewAi(C, Sh, 1);
			CellPose(C, -665, -881, 0, 1000, 1000, 0, 0x1, 0x1);
			TUniquePtr<FSD2AiAction> A = Reg.MakeAction(C, 0x3A);
			const bool bCtor = A && A->Counter == 0x3C && A->AbortMask == 0x408;
			SetLadder(0x5DC, -1148, -703, 0);
			const int32 RLying = A->Update();
			SetLadder(0x5DE, -1148, -703, 0);
			CellPose(C, -665, -881, 0, 1000, 1000, 0, 0x802, 0x1);
			const int32 RCarry = A->Update();
			CellPose(C, -665, -881, 1, 1000, 1000, 0, 0x802, 0x1);
			const int32 ROut = A->Update();                          // carrying on the floor: the ladder is not standing -> end
			SetLadder(0x5DD, 1200, 1300, 0);                         // 1769 from the centre (> 0x6A4)
			CellPose(C, -665, -881, 0, 1000, 1000, 0, 0x1, 0x1);
			const int32 RFar = A->Update();
			Check(bCtor && RLying == 0x26 && RCarry == 0x3B && ROut == FSD2AiAction::End && RFar == 0x26,
				FString::Printf(TEXT("AI ladder: 0x3A ctor 60 / 0x408, lying -> 0x26 (%x), carrying in the ring -> 0x3B (%x), carried elsewhere -> end (%d), standing far -> 0x26 (%x)"),
					RLying, RCarry, ROut, RFar));

			// recomp rec_ladder_cpu1 clock 2788..2840: the Rock set it up at (-324, 207) (0x5DD); the Undertaker's 0x3A runs
			TUniquePtr<FSD2AiAction> B = Reg.MakeAction(C, 0x3A);
			SetLadder(0x5DD, -446, 345, 0);
			CellPose(C, -665, -881, 0, 494, 404, 0, 0x1, 0x1);
			const int32 R1 = B->Update();
			const uint16 B1 = C.Buttons;
			C.Buttons = 0;
			const int32 R2 = B->Update();
			const uint16 B2 = C.Buttons;
			CellPose(C, -665, -881, 0, 494, 404, 0, 0x4, 0x1);      // running (0x32: st 4 as the recomp)
			const int32 R3 = B->Update();
			const uint16 B3 = C.Buttons;
			const int32 FlagRun = B->Flag;
			CellPose(C, -446, 345, 0, 494, 404, 0, 0x0, 0x1);       // the run became 0x641 (st 0): abort 0x400
			C.P.Body[0].Motion = 0x641;
			const int32 R4 = B->Update();
			Check(R1 == FSD2AiAction::Continue && B1 == 0x10 && R2 == FSD2AiAction::Continue && B2 == 0x8 && R3 == FSD2AiAction::Continue && B3 == 0
				&& FlagRun == 1 && R4 == FSD2AiAction::End,
				FString::Printf(TEXT("AI ladder: 0x3A at a standing ladder: Triangle (%04x), R1 (%04x), nothing while running (%04x, +0x20 %d), ends with the climb 0x641 (%d)"),
					B1, B2, B3, FlagRun, R4));
		}

		// ---- 0x3B (FUN_80060768): the spot 0x6A4 past the centre from the target; walk there, R1 within 399 (mask -> 8),
		// then wait for the ladder to stand and chain 0x3A. Recomp samples (carrying, ring, fresh direction each: the
		// recomp's +-1 smoothing may hold the previous one): the pad's d-pad bits
		{
			struct FSample { int32 Clock, MeX, MeZ, HimX, HimZ; uint16 Btn; };
			const FSample S[] = {
				{ 1904, 342, 1398, 1621, 2276, 0xC000 }, { 1922, -274, 314, 1117, 1772, 0x4000 }, { 1941, -330, -1146, 389, 576, 0xC000 },
				{ 2754, -851, -196, 214, 1167, 0x4000 }, { 3584, 385, 130, 969, -946, 0x9000 }, { 3601, -721, 690, 969, -946, 0x9000 },
				{ 5370, -617, -1331, 58, -880, 0x1000 }, { 5391, -781, 312, 132, -850, 0x1000 }, { 8002, 1214, -612, -132, -601, 0x1000 },
				{ 8018, 598, 394, 1407, -2834, 0x9000 }, { 9262, -1587, -140, 40, 760, 0x6000 }, { 10211, -327, 543, -1416, 185, 0x2000 },
				{ 11519, -223, -1475, 1637, -1679, 0x1000 }, { 15387, 1926, -220, 2487, 1728, 0x8000 } };
			int32 Good = 0;
			FString Bad;
			for (const FSample& X : S)
			{
				FSD2AiShared Sh;
				FSD2CpuController C;
				NewAi(C, Sh, 1);
				SetLadder(0x5E0, X.MeX, X.MeZ, 0);
				CellPose(C, X.MeX, X.MeZ, 0, X.HimX, X.HimZ, 0, 0x802, 0x1);
				TUniquePtr<FSD2AiAction> A = Reg.MakeAction(C, 0x3B);
				const int32 R = A->Update();
				if (R == FSD2AiAction::Continue && C.Buttons == X.Btn) ++Good;
				else Bad += FString::Printf(TEXT(" %d:%04x/%04x"), X.Clock, C.Buttons, X.Btn);
			}
			Check(Good == UE_ARRAY_COUNT(S), FString::Printf(TEXT("AI ladder: 0x3B walks to the spot like the recomp (%d / %d)%s"), Good, (int32)UE_ARRAY_COUNT(S), *Bad));

			// rec_ladder_cpu1 2771: the Rock at (-291, -1380), the Undertaker at (301, 1696): spot (-299, -1674) 294 away ->
			// R1 (the set-up 0x648 at 2788); then the ladder 0x648 -> wait, 0x5DD with me in 0x648 (st 0) -> wait, idle -> 0x3A
			FSD2AiShared Sh;
			FSD2CpuController C;
			NewAi(C, Sh, 1);
			SetLadder(0x5E0, -291, -1380, 0);
			CellPose(C, -291, -1380, 0, 301, 1696, 0, 0x802, 0x1);
			TUniquePtr<FSD2AiAction> A = Reg.MakeAction(C, 0x3B);
			const bool bCtor = A->Counter == 0x78 && A->AbortMask == 0x808;
			const int32 R0 = A->Update();
			const uint16 B0 = C.Buttons;
			const bool bMask = A->AbortMask == 8 && A->Stage == 1;
			SetLadder(0x648, -291, -1380, 0);
			CellPose(C, -291, -1380, 0, 494, 404, 0, 0x0, 0x1);
			const int32 R1 = A->Update();
			SetLadder(0x5DD, -324, 207, 0);
			const int32 R2 = A->Update();
			CellPose(C, -291, -1380, 0, 494, 404, 0, 0x1, 0x1);
			const int32 R3 = A->Update();
			Check(bCtor && R0 == FSD2AiAction::Continue && B0 == 0x8 && bMask && R1 == FSD2AiAction::Continue && R2 == FSD2AiAction::Continue && R3 == 0x3A,
				FString::Printf(TEXT("AI ladder: 0x3B ctor 120 / 0x808, R1 at the spot (%04x), mask 8, waits through 0x648, chains 0x3A when it stands and I stand (%x)"), B0, R3));
		}

		// ---- override 0x3E (FUN_80060B5C / FUN_8005D4A4): rec_ladder_cpu1 3693: the Rock at (819, -802), the Undertaker on
		// top of the ladder (204, -45): within 0x578 he stops and presses Circle (+0x30 = 9) on odd counter values ->
		// his 0xDC at the ladder's foot; ends when the target is off the ladder (abort 0x40)
		{
			FSD2AiShared Sh;
			FSD2CpuController C;
			NewAi(C, Sh, 1);
			SetLadder(0x5DD, 204, -45, 0);
			CellPose(C, 819, -802, 0, 204, -45, 0, 0x1, 0x0);
			C.P.Body[1].Motion = 0x640;
			TUniquePtr<FSD2AiAction> O = Reg.MakeOverride(C, 0x3E);
			const bool bCtor = O && O->Counter == 0xB4 && O->AbortMask == 0x48 && O->Weapon == &Ladder && O->DownCooldown == 0x3C;
			const int32 R1 = O->Update();                             // counter 0xB4 -> 0xB3 (odd): Circle
			const uint16 B1 = C.Buttons;
			C.Buttons = 0;
			const int32 R2 = O->Update();                             // 0xB2: nothing
			const uint16 B2 = C.Buttons;
			CellPose(C, -2000, 1500, 0, 204, -45, 0, 0x1, 0x0);     // far: walk toward it
			C.P.Body[1].Motion = 0x642;
			const int32 R3 = O->Update();
			const uint16 B3 = C.Buttons;
			C.P.Body[1].Motion = 0x294;                              // knocked off
			const int32 R4 = O->Update();
			Check(bCtor && R1 == FSD2AiAction::Continue && B1 == 0x20 && R2 == FSD2AiAction::Continue && B2 == 0 && R3 == FSD2AiAction::Continue
				&& (B3 & 0xF000) != 0 && (B3 & 0x0FFF) == 0 && R4 == FSD2AiAction::End,
				FString::Printf(TEXT("AI ladder: override 0x3E ctor 180 / 0x48 / slot 0, Circle at its foot on odd ticks (%04x, %04x), walks to it from afar (%04x), ends when he is off (%d)"),
					B1, B2, B3, R4));
		}

		// ---- the ladder top: EvalLadderTop FUN_8005623C (self 0x640): target on the mat near -> 5 dives + 0x093D, far -> 0x093D,
		// on the floor -> 0x093D, on top too -> 0x0801 + 0x093D; 0x3D: Circle via action 1 (+ the raw-angle pad word far
		// from the centre: SD2AiPadTableWide)
		{
			FSD2AiShared Sh;
			FSD2CpuController C;
			NewAi(C, Sh, 1);
			uint32 Seed = 0;
			auto Top = [&](int32 TX, int32 TZ, uint8 TLoc, int32 TMotion) -> int32
			{
				CellPose(C, 297, -147, 0, TX, TZ, TLoc, 0x0, 0x1);
				C.P.Body[0].Motion = 0x640;
				C.P.Body[1].Motion = TMotion;
				C.P.Situation = SD2Ai::Situation(C.P.St[0], C.P.St[1], 0x640, false);
				// (nothing is chosen when every throw fails: then all of them were tried)
				int32 Most = 0;
				for (int32 s = 0; s < 64; ++s)
				{
					Sh.Rng.Lcg = 0x4321 + s * 7919;
					C.EvaluateForTest();
					Most = FMath::Max(Most, C.OptionsTried);
				}
				Sh.Rng.Lcg = Seed;
				C.EvaluateForTest();
				return Most;
			};
			const int32 NNear = Top(1000, 500, 0, 0), NFar = Top(2900, 2900, 0, 0), NFloor = Top(4000, 0, 1, 0), NBoth = Top(300, -140, 0, 0x640);
			int32 Chose3D = 0, ChoseOther = 0;
			for (int32 s = 0; s < 64; ++s)
			{
				Seed = 0x1234 + s * 7919;
				Top(4000, 0, 1, 0);
				Chose3D += C.ActionId == 0x3D && C.Param == 9 ? 1 : 0;
				ChoseOther += (C.ActionId != 0x3D && C.ActionId != 0) ? 1 : 0;
			}
			Check(NNear == 6 && NFar == 1 && NFloor == 1 && NBoth == 2 && Chose3D > 0 && ChoseOther == 0,
				FString::Printf(TEXT("AI ladder: EvalLadderTop proposals near %d (6), far %d, floor %d, both on top %d (2); 0x093D chosen %d / 64"),
					NNear, NFar, NFloor, NBoth, Chose3D));

			// 0x3D near the centre: no pad word, chain 1; at (-1337, -746) (rec exp_grab_win's miss spot, 1531 from the centre):
			// the u16 at 0x80088DE0 + 2 * angle
			CellPose(C, 297, -147, 0, 1000, 0, 0, 0x0, 0x1);
			TUniquePtr<FSD2AiAction> A = Reg.MakeAction(C, 0x3D);
			const int32 RNear = A->Update();
			const uint16 BNear = C.Buttons;
			CellPose(C, -1337, -746, 0, 1000, 0, 0, 0x0, 0x1);
			TUniquePtr<FSD2AiAction> B = Reg.MakeAction(C, 0x3D);
			const int32 RFar = B->Update();
			const int32 Ang = (0x1C00 - FSD2Locomotion::RAtan2(746, 1337)) & 0xFFF;
			bool bTable = true;
			for (int32 d = 0; d < 8; ++d)
			{
				bTable &= SD2Ai::DirPadRaw(d) == SD2Ai::DirPad(d);
			}
			Check(RNear == 1 && BNear == 0 && RFar == 1 && C.Buttons == SD2Ai::DirPadRaw(Ang) && bTable && SD2Ai::DirPadRaw(-1) == 0,
				FString::Printf(TEXT("AI ladder: 0x3D grab - near the centre no stick (%04x), far: the raw-angle word of 0x80088DE0 (angle %03x -> %04x)"), BNear, Ang, C.Buttons));
		}
	}

	/** HELL IN A CELL / cage CPU AI (RE/hell_in_a_cell_findings.md "CPU AI", SD2AiActionsCell.cpp): the classes from the
	 *  factory of RE/dumps/cell/cell_match.ram, unit runs against the recomp's samples (RE/dumps/cell/rec_cpu2.jsonl) */
	void TestAiCell()
	{
		FSD2AiActionRegistry& Reg = FSD2AiActionRegistry::Get();
		Check(Reg.HasAction(0x3C) && Reg.HasAction(0x3D) && Reg.HasAction(0x3F) && Reg.HasAction(0x4C) && Reg.HasOverride(0x4D)
			&& !Reg.HasAction(0x3E) && !Reg.HasAction(0x4D) && !Reg.HasOverride(0x3F) && !Reg.HasOverride(0x3C),
			TEXT("AI cell: registered as the factory 0x80012400 / 0x80012560 (0x3C, 0x3D, 0x3F = 0x4C; override 0x4D; no 0x3E / 0x4D action)"));

		// rules: C9 forces BC (FUN_80013A60), BB from the cage byte
		{
			FSD2MatchRules R;
			R.bCell = true;
			R.bCage = true;
			R.Falls = ESD2FallRule::InTheRing;
			const FSD2AiMatchSetup S = FSD2AiMatchSetup::FromRules(R, 2);
			Check(S.bCell && S.bNoExits && S.bCage && !S.bOverTheTop && S.Falls == ESD2FallRule::InTheRing, TEXT("AI cell: FromRules takes C9 / BB / BC (C9 forces BC)"));
		}

		// the stage-0 table halves (item slots 6 / 7) for the floor walks' detour (FUN_80059EAC)
		FSD2Fighter Holder;
		FSD2AnnounceTable T6, T7;
		T6.Place(-1500, -7000, 0);
		T7.Place(1500, -7000, 0);
		T6.Slot = 6; T7.Slot = 7;
		TArray<FSD2Prop*> Items = { &T6, &T7 };
		Holder.Props = &Items;
		auto NewAi = [&](FSD2CpuController& C, FSD2AiShared& Sh)
		{
			C.Init(Holder, SD2CpuProfile(22), 2);
			Sh.Setup.bCell = true; Sh.Setup.bCage = true; Sh.Setup.bNoExits = true; Sh.Setup.Falls = ESD2FallRule::InTheRing; Sh.Setup.bRingOutCount = false;
			C.SetShared(&Sh);
		};

		// ---- 0x3F on the floor, recomp rec_cpu2 clock 7342..7423 (W1, The Undertaker, side 2, the Rock on the roof):
		// x 4904 / 3968 / 3110 -> Left (0x8000, along the apron toward x 0), x 2174 (< 0x883) -> Down (0x4000, at the cell);
		// at the apron (+0x160) R1 on odd counter values (-> 0x687 in the fighter)
		{
			FSD2AiShared Sh;
			FSD2CpuController C;
			NewAi(C, Sh);
			C.ActionId = 0x3F;
			TUniquePtr<FSD2AiAction> A = Reg.MakeAction(C, 0x3F);
			const bool bCtor = A && A->Counter == 0x78 && A->AbortMask == 0x1008;
			const int32 Xs[5] = { 4904, 3968, 3110, 2174, 2105 };
			const uint16 Want[5] = { 0x8000, 0x8000, 0x8000, 0x4000, 0x4000 | 0x8 };
			bool bOk = bCtor;
			FString Got;
			for (int32 i = 0; i < 5 && A; ++i)
			{
				CellPose(C, Xs[i], i < 3 ? 6076 : 4000, 1, 1420, 2630, 10, 0x2, 0x1);
				C.P.Body[0].bApron = i == 4;
				if (i == 4 && (A->Counter & 1))
				{
					--A->Counter;                                    // odd after the abort check's decrement: the R1 tick
				}
				const int32 Ret = A->Update();
				Got += FString::Printf(TEXT(" %04x"), C.Buttons);
				bOk &= Ret == FSD2AiAction::Continue && C.Buttons == Want[i];
			}
			Check(bOk, TEXT("AI cell: 0x3F on the floor walks along the apron (Left), then at the cell (Down), R1 at the apron (recomp rec_cpu2 7342..7423):") + Got);

			// the Rock's side-0 walk past the table nook (rec_cpu2 7471..7483: x -3262 z -8294, btn 0x3000 UR)
			CellPose(C, -3262, -8294, 1, 1420, 2630, 10, 0x2, 0x1);
			TUniquePtr<FSD2AiAction> B = Reg.MakeAction(C, 0x3F);
			B->Update();
			Check(C.Buttons == 0x3000, FString::Printf(TEXT("AI cell: 0x3F behind the announce table steers round it (UR 0x3000 as the recomp, got %04x)"), C.Buttons));

			// in the ring 0x3F ends at once (AI+0xBC == 0x3F, location 0)
			CellPose(C, 0, 0, 0, 1420, 2630, 10, 0x1, 0x1);
			Check(B->Update() == FSD2AiAction::End, TEXT("AI cell: 0x3F ends in the ring"));

			// cage climb state (0x60E..0x61A, W+0x224 & 0x400000): the mask clears, stage 1 mashes the side direction every
			// (5 - difficulty) match ticks; the climb over -> end
			FSD2CpuController Cg;
			FSD2AiShared Shg;
			NewAi(Cg, Shg);
			Shg.Setup.bCell = false;
			Cg.ActionId = 0x4C;
			CellPose(Cg, 0, -2500, 0, 0, 2000, 0, 0x400000, 0x1);
			TUniquePtr<FSD2AiAction> Cl = Reg.MakeAction(Cg, 0x4C);
			Cl->Update();
			const bool bStage = Cl->Stage == 1 && Cl->AbortMask == 0;
			int32 Mashes = 0;
			for (int32 t = 0; t < 12; ++t)
			{
				Shg.MatchTick = 100 + t;
				Cg.Buttons = 0;
				Cl->Update();
				Mashes += Cg.Buttons == SD2Ai::DirPad(0) ? 1 : 0;
			}
			CellPose(Cg, 0, -2500, 0, 0, 2000, 0, 0x1, 0x1);
			Check(bStage && Mashes == 4 && Cl->Update() == FSD2AiAction::End,
				FString::Printf(TEXT("AI cell: 0x4C cage climb: stage 1, the side direction every 3rd tick at difficulty 2 (%d of 12), ends with the climb"), Mashes));
		}

		// ---- 0x3C (rec_cpu2 clock 7233..7282, the Rock in the ring, The Undertaker on the floor at side 2): walk to the
		// centre (Up 0x1000 from z -1343), within 400 Triangle with the direction away from his side (Down: run to side 0),
		// running near my side's ropes Square (0x33 -> 0x686 through the side-0 door)
		{
			FSD2AiShared Sh;
			FSD2CpuController C;
			NewAi(C, Sh);
			C.ActionId = 0x3C;
			CellPose(C, -11, -1343, 0, 1139, 6251, 1, 0x2, 0x1);
			TUniquePtr<FSD2AiAction> A = Reg.MakeAction(C, 0x3C);
			const bool bCtor = A && A->Counter == 0x3C && A->AbortMask == 0x409;
			A->Update();
			const uint16 Walk = C.Buttons;
			CellPose(C, -11, -329, 0, 1139, 6251, 1, 0x2, 0x1);
			A->Update();                                             // within 400? (329: yes) -> stage 1 at once
			const int32 StageAfter = A->Stage;
			C.Buttons = 0;
			A->Update();                                             // stage 1: away from his side + Triangle
			const uint16 Go = C.Buttons;
			// running toward side 0, 1700 from its rope line: nothing; 1500 from it on an odd counter: Square
			CellPose(C, -17, -1180, 0, 1139, 6251, 1, 0x4, 0x1);
			if (A->Counter & 1) --A->Counter;
			A->Update();
			const uint16 Far = C.Buttons;
			CellPose(C, -17, -1690, 0, 1139, 6251, 1, 0x4, 0x1);
			if (A->Counter & 1) --A->Counter;
			A->Update();
			const uint16 Near = C.Buttons;
			// crashed out (0x686: not running, +0x20 set) -> abort 0x400
			CellPose(C, 222, -2280, 1, 1139, 6251, 1, 0x0, 0x1);
			const int32 RetOut = A->Update();
			Check(bCtor && Walk == 0x1000 && StageAfter == 1 && Go == (0x4000 | 0x10) && Far == 0 && Near == 0x80 && RetOut == FSD2AiAction::End,
				FString::Printf(TEXT("AI cell: 0x3C walk to the centre (%04x), run away from his side (%04x), Square near the ropes (%04x / %04x), ends out of the run (%d)"),
					Walk, Go, Far, Near, RetOut));
			// the second capture (clock 7637..7686): target on the roof at side 3 -> the run goes Left (side 1)
			FSD2CpuController C2;
			FSD2AiShared Sh2;
			NewAi(C2, Sh2);
			CellPose(C2, -79, -259, 0, 1981, 1550, 10, 0x2, 0x1);
			TUniquePtr<FSD2AiAction> B = Reg.MakeAction(C2, 0x3C);
			B->Update();
			C2.Buttons = 0;
			B->Update();
			Check(C2.Buttons == (0x8000 | 0x10), FString::Printf(TEXT("AI cell: 0x3C with him on the roof at side 3 runs to side 1 (recomp: facing 0x400 into the side-1 door; got %04x)"), C2.Buttons));
		}

		// ---- 0x3D: chains action 1 at once
		{
			FSD2AiShared Sh;
			FSD2CpuController C;
			NewAi(C, Sh);
			CellPose(C, 0, -2000, 0, 0, 2000, 0, 0x1, 0x1);
			TUniquePtr<FSD2AiAction> A = Reg.MakeAction(C, 0x3D);
			Check(A && A->Update() == 1, TEXT("AI cell: 0x3D chains action 1"));
		}

		// ---- override 0x4D / B_CageClimbWatch (rule BB): the target climbing the cage at side 1, me standing -> 0x4D;
		// far: walk to his side + Triangle on odd ticks; within 800 of his rope line: cmd 6 on odd ticks; he stops -> end
		{
			FSD2AiShared Sh;
			FSD2CpuController C;
			NewAi(C, Sh);
			Sh.Setup.bCell = false;
			C.BuildBehavioursForTest();
			CellPose(C, 2000, 0, 0, -2600, 0, 0, 0x1, 0x400000);
			FSD2AiBehaviour* Watch = nullptr;
			for (const TUniquePtr<FSD2AiBehaviour>& B : C.Behaviours)
			{
				if (FCString::Strcmp(B->Name(), TEXT("CageClimbWatch")) == 0) Watch = B.Get();
			}
			C.OverrideReq = 0;
			if (Watch) Watch->Tick(C);
			const uint8 Req = C.OverrideReq;
			TUniquePtr<FSD2AiAction> O = Reg.MakeOverride(C, 0x4D);
			Sh.MatchTick = 11;
			C.Buttons = 0;
			O->Update();
			const uint16 Far = C.Buttons;                            // 4880 from his rope line, walking: Left + Tri
			CellPose(C, -2300, 0, 0, -2600, 0, 0, 0x2, 0x400000);   // 580 from it
			C.Buttons = 0;
			O->Update();
			const uint16 Near = C.Buttons;
			CellPose(C, -2300, 0, 0, -2600, 0, 0, 0x2, 0x1);
			const int32 Ret = O->Update();
			Check(Watch && Req == 0x4D && Far == (0x8000 | 0x10) && (Near == 0x8040 || Near == 0x2040) && Ret == FSD2AiAction::End,
				FString::Printf(TEXT("AI cell: B_CageClimbWatch -> override 0x4D (%x): walk + run to his side (%04x), strike him off near the ropes (%04x), ends when he stops climbing"), Req, Far, Near));
		}

		// ---- 0xD / 0x55 in the cell: in the ring chain 0x3C before anything else; on the roof they go on (the roof edge)
		{
			FSD2AiShared Sh;
			FSD2CpuController C;
			NewAi(C, Sh);
			CellPose(C, 0, 1000, 0, 0, 5000, 1, 0x1, 0x1);
			TUniquePtr<FSD2AiAction> A = Reg.MakeAction(C, 0x55);
			const int32 InRing = A->Update();
			CellPose(C, 0, 2500, 10, 0, 5000, 1, 0x1, 0x1);
			C.P.Body[0].bRope = true;
			TUniquePtr<FSD2AiAction> B = Reg.MakeAction(C, 0xD);
			if (B->Counter & 1) --B->Counter;
			C.Buttons = 0;
			const int32 OnRoof = B->Update();
			Check(InRing == 0x3C && OnRoof == FSD2AiAction::Continue && (C.Buttons & 0x8) && (C.Buttons & 0x1000),
				FString::Printf(TEXT("AI cell: 0x55 in the ring chains 0x3C (%x); 0xD on the roof walks to its edge and presses R1 there (%04x)"), InRing, C.Buttons));
		}

		// ---- 0x1F under C9: the door hunt (table 0x80088E00): no door out -> no orbit, waits; side-0 door out, me on the
		// floor at side 1 near corner 0 -> orbit toward side 0 (0x80088DF0[0 * 4 + 0] = 0 -> 0x2C), range 400, 240 ticks
		{
			FSD2AiShared Sh;
			FSD2CpuController C;
			NewAi(C, Sh);
			CellPose(C, -4000, -2000, 1, 0, 0, 0, 0x1, 0x1);
			TUniquePtr<FSD2AiAction> A = Reg.MakeAction(C, 0x1F);
			const bool bNoDoor = A->Counter == 0xF0 && A->SubA->IsEmpty();
			C.Buttons = 0;
			A->Update();
			const uint16 Idle = C.Buttons;
			Sh.CellDoors[0] = 1;
			TUniquePtr<FSD2AiAction> B = Reg.MakeAction(C, 0x1F);
			const bool bOrbit = !B->SubA->IsEmpty() && B->SubA->Obj->Id == 0x2C;
			C.Buttons = 0;
			B->Update();
			Check(bNoDoor && Idle == 0 && bOrbit && B->Stage == 0 && C.Buttons != 0,
				FString::Printf(TEXT("AI cell: 0x1F door hunt (no door: waits %04x; side-0 door out: orbit 0x2C, walks %04x)"), Idle, C.Buttons));
		}

		// ---- the recomp's cell matches: every CPU climb (0x687) comes out of action 0x3F, every CPU door crash out of the
		// ring (0x686 from the CPU's own run) out of 0x3C (RE/dumps/cell/rec_cpu2/4.jsonl, ~20 frame samples)
		{
			int32 Climbs = 0, ClimbsBy3F = 0, Crashes = 0, CrashesBy3C = 0, Files = 0;
			for (const TCHAR* Name : { TEXT("rec_cpu2.jsonl"), TEXT("rec_cpu4.jsonl") })
			{
				FString Text;
				if (!FFileHelper::LoadFileToString(Text, *SD2RecordedFile(FString(TEXT("dumps/cell/")) + Name)))
				{
					continue;
				}
				++Files;
				TArray<FString> Lines;
				Text.ParseIntoArrayLines(Lines);
				int32 PrevMot[2] = { -1, -1 }, PrevAct[2] = { 0, 0 };
				for (const FString& L : Lines)
				{
					TSharedPtr<FJsonObject> O;
					if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(L), O) || !O.IsValid())
					{
						continue;
					}
					const TArray<TSharedPtr<FJsonValue>>* Ws = nullptr;
					if (!O->TryGetArrayField(TEXT("W"), Ws))
					{
						continue;
					}
					for (int32 k = 0; k < FMath::Min(2, Ws->Num()); ++k)
					{
						const TSharedPtr<FJsonObject> W = (*Ws)[k]->AsObject();
						const int32 Mot = FCString::Strtoi(*W->GetStringField(TEXT("mot")), nullptr, 16);
						const TSharedPtr<FJsonObject> Ai = W->GetObjectField(TEXT("ai"));
						const int32 Act = (int32)Ai->GetNumberField(TEXT("act"));
						if (Mot == 0x687 && PrevMot[k] != 0x687)
						{
							++Climbs;
							ClimbsBy3F += (Act == 0x3F || PrevAct[k] == 0x3F) ? 1 : 0;
						}
						if (Mot == 0x686 && PrevMot[k] != 0x686 && PrevAct[k] != 0)   // (0: a whipped man, no action of his own)
						{
							++Crashes;
							CrashesBy3C += PrevAct[k] == 0x3C ? 1 : 0;
						}
						PrevMot[k] = Mot;
						PrevAct[k] = Act;
					}
				}
			}
			Info(FString::Printf(TEXT("AI cell recomp samples: %d climbs (%d during 0x3F), %d door crashes out of an AI action (%d out of 0x3C)"), Climbs, ClimbsBy3F, Crashes, CrashesBy3C));
			Check(Files == 2 && Climbs > 0 && ClimbsBy3F == Climbs && Crashes > 0 && CrashesBy3C == Crashes,
				TEXT("AI cell: in the recomp's cell matches the CPU climbs only from 0x3F and runs out through the doors only from 0x3C"));
		}
	}

	void TestAiOutsideActions()
	{
		FSD2AiActionRegistry& Reg = FSD2AiActionRegistry::Get();
		bool bAll = true;
		for (uint8 Id : { 0x0D, 0x55, 0x21, 0x22, 0x23, 0x24, 0x26, 0x2C, 0x2D, 0x2E, 0x2F, 0x37, 0x4E })
		{
			bAll &= Reg.HasAction(Id);
		}
		Check(bAll && Reg.HasOverride(0x0D) && Reg.HasOverride(0x20) && !Reg.HasAction(0x20) && Reg.HasOverride(0x3E) && !Reg.HasAction(0x3E),
			TEXT("AI outside: registered as in 0x80012400 / 0x80012560 (0xD/0x55, 0x21..0x24, 0x26, 0x2C..0x2F, 0x37, 0x4E; overrides 0xD, 0x20, 0x3E the ladder)"));

		// ---- 1. the demos
		FSD2Fighter Holder;                                          // the AI's wrestler: only its item slots are read
		FSD2RingSteps S4, S5;
		FSD2AnnounceTable T6, T7;
		S4.Place(3250, 3400, 2560);
		S5.Place(-3250, -3400, 512);
		T6.Place(-1500, -7000, 0);
		T7.Place(1500, -7000, 0);
		S4.Slot = 4; S5.Slot = 5; T6.Slot = 6; T7.Slot = 7;          // item slots 0x80080668 in the demos' RAM dumps
		TArray<FSD2Prop*> Items = { &S4, &S5, &T6, &T7 };
		Holder.Props = &Items;

		struct FStepOut { int32 Ret = 0; uint16 Buttons = 0; int32 Counter = 0; int32 Stage = 0; uint8 ActId = 0; uint32 Mask = 0; int32 Cool = 0; int32 Dir = 0; bool bWeapon = false; };
		auto U32At = [](const TArray<uint8>& H, int32 O) -> uint32
		{
			return H.Num() >= O + 4 ? (uint32)H[O] | (uint32)H[O + 1] << 8 | (uint32)H[O + 2] << 16 | (uint32)H[O + 3] << 24 : 0xFFFFFFFFu;
		};
		auto Simulate = [&](const TArray<FAiRecTick>& T, int32 K, int32 T0, int32 Profile, const TArray<int32>& Js, TArray<FStepOut>& Out, FStepOut& Made) -> bool
		{
			Out.Reset();
			FSD2AiShared Sh;
			Sh.Setup.bRingOutCount = false;                          // demo rules 0x800808B4: 02 01 01 00 ...
			FSD2CpuController C;
			C.Init(Holder, SD2CpuProfile(Profile), 2);
			C.SetShared(&Sh);
			const FAiRecW& R0 = T[T0].W[K];
			InjectAiRecord(C, R0, T[T0 - 1].W[K], T[T0 - 1].W[1 - K], K);
			C.ActionId = R0.U8(0xBC);
			C.Param = R0.U16(0xB4);
			C.OverrideRun = T[T0 - 1].W[K].U8(0xBB);
			Sh.MatchTick = T[T0 - 1].Bd90;
			Sh.Rng.Lcg = T[T0 - 1].Lcg;
			Sh.Rng.Index = (uint8)FMath::Max(0, R0.RngBefore);
			TUniquePtr<FSD2AiAction> A = FSD2AiActionRegistry::Get().MakeAction(C, R0.U8(0xBC));
			if (!A)
			{
				return false;
			}
			Made.Counter = A->Counter; Made.Stage = A->Stage; Made.Mask = A->AbortMask; Made.Cool = A->DownCooldown; Made.Dir = A->Dir; Made.bWeapon = A->Weapon != nullptr;
			const uint8 Id0 = R0.U8(0xBC);
			const bool bEdgeOracle = Id0 == 0x0D || Id0 == 0x55 || Id0 == 0x26;   // W+0x160 / +0x163 are not in the capture
			for (int32 i = 0; i < Js.Num(); ++i)
			{
				const int32 u = T0 + 1 + i;
				const FAiRecW& R = T[u].W[K];
				const FAiRecW& PR = T[u - 1].W[K];
				InjectAiRecord(C, R, PR, T[u - 1].W[1 - K], K);
				FSD2AiBody& Me = C.P.Body[0];
				Me.HitFlag = (PR.F94 != 0 && PR.U8(0xD0) != 1) ? (int32)PR.F94 : 0;   // as FUN_800542C0's ack leaves it
				if (bEdgeOracle)
				{
					Me.bRope = Me.bApron = (R.U16(0xB6) & 0x18) != 0;
				}
				C.RevLatchGrab = PR.U8(0xCA);
				C.RevLatchStrike = PR.U8(0xCB);
				C.OverrideRun = PR.U8(0xBB);
				C.Buttons = 0;
				C.Base = 0;
				Sh.MatchTick = T[u - 1].Bd90;
				Sh.Rng.Lcg = LcgAdvance(T[u - 1].Lcg, Js[i]);
				Sh.Rng.Index = (uint8)FMath::Max(0, R.RngBefore);
				FStepOut O;
				O.Ret = A->Update();
				O.Buttons = C.Buttons;
				O.Counter = A->Counter;
				O.Stage = A->Stage;
				O.ActId = C.ActionId;
				Out.Add(O);
				if (O.Ret != FSD2AiAction::Continue)
				{
					break;
				}
			}
			return true;
		};

		const uint32 MyVts[6] = { 0x8001229C, 0x80012194, 0x8001217C, 0x80012164, 0x8001214C, 0x80012104 };
		TMap<int32, int32> InstById, TicksById;
		int32 Judged = 0, Bad = 0, Shifted = 0, CtorBad = 0, Preempted = 0, EndsJudged = 0, Instances = 0, WithWeapon = 0;
		TArray<FString> Bads;
		for (int32 Demo = 1; Demo <= 4; ++Demo)
		{
			TArray<FAiRecTick> T;
			if (!LoadAiDemo(Demo, T))
			{
				Check(false, FString::Printf(TEXT("AI outside: demo_%d.jsonl readable"), Demo));
				continue;
			}
			for (int32 K = 0; K < 2; ++K)
			{
				const int32 Profile = DemoProfiles[Demo - 1][K];
				for (int32 T0 = 1; T0 + 1 < T.Num(); ++T0)
				{
					const FAiRecW& R0 = T[T0].W[K];
					const FAiRecW& P0 = T[T0 - 1].W[K];
					if (!R0.bAi || R0.ActHex.Num() < 0x30)
					{
						continue;
					}
					const uint32 Vt = HexU32(R0.ActVt);
					bool bMine = false;
					for (uint32 V : MyVts)
					{
						bMine |= V == Vt;
					}
					const bool bNew = P0.ActObj != R0.ActObj || P0.ActVt != R0.ActVt || U32At(R0.ActHex, 0) + 1 != U32At(P0.ActHex, 0);
					if (!bMine || !bNew)
					{
						continue;
					}
					// the span it lives: the same object, its counter down by one each tick
					int32 Alive = 0;
					for (int32 u = T0 + 1; u < T.Num(); ++u)
					{
						const FAiRecW& R = T[u].W[K];
						const FAiRecW& PR = T[u - 1].W[K];
						if (!R.bAi || R.ActObj != R0.ActObj || R.ActVt != R0.ActVt || U32At(R.ActHex, 0) + 1 != U32At(PR.ActHex, 0))
						{
							break;
						}
						++Alive;
					}
					const int32 E = T0 + 1 + Alive;
					bool bEnd = E < T.Num() && T[E].W[K].bAi && T[E - 1].W[K].bAi && T[E].W[K].U32(0xCC) == T[E - 1].W[K].U32(0xCC) + 1;
					if (bEnd && (T[E].W[K].U8(0xBB) != 0 || T[E].W[K].U8(0xBC) == 0x25))
					{
						bEnd = false;                                    // killed by an override / retarget before it ran
						++Preempted;
					}
					const uint8 Id0 = R0.U8(0xBC);
					++Instances;
					++InstById.FindOrAdd(Id0);
					TArray<int32> Js;
					TArray<FStepOut> Out;
					FStepOut Made;
					if (!Simulate(T, K, T0, Profile, Js, Out, Made))
					{
						++CtorBad;
						Bads.Add(FString::Printf(TEXT("demo %d t %d W%d: no object for %x"), Demo, T0, K, Id0));
						continue;
					}
					const bool bCtorOk = Made.Counter == (int32)U32At(R0.ActHex, 0) && Made.Mask == U32At(R0.ActHex, 0x24)
						&& Made.Cool == (int32)(U32At(R0.ActHex, 0x14) >> 16) && Made.Stage == (int32)U32At(R0.ActHex, 0x28)
						&& ((Id0 != 0x0D && Id0 != 0x55) || Made.Dir == (int32)U32At(R0.ActHex, 0x18))
						&& (Id0 != 0x26 || Made.bWeapon == (U32At(R0.ActHex, 4) != 0));
					WithWeapon += (Id0 == 0x26 && U32At(R0.ActHex, 4) != 0) ? 1 : 0;
					if (!bCtorOk)
					{
						++CtorBad;
						Bads.Add(FString::Printf(TEXT("demo %d t %d W%d ctor %x: counter %d mask %x cool %d stage %d dir %d, recorded %s"), Demo, T0, K, Id0,
							Made.Counter, Made.Mask, Made.Cool, Made.Stage, Made.Dir, *BytesToHex(R0.ActHex.GetData(), 0x30)));
					}
					const int32 NJudge = Alive + (bEnd ? 1 : 0);
					for (int32 i = 0; i < NJudge; ++i)
					{
						const int32 u = T0 + 1 + i;
						const FAiRecW& R = T[u].W[K];
						const bool bAliveTick = i < Alive;
						bool bMatch = false;
						for (int32 j = 0; j <= T[u].LcgStores && !bMatch; ++j)
						{
							Js.Add(j);
							Simulate(T, K, T0, Profile, Js, Out, Made);
							if (Out.Num() == i + 1)
							{
								const FStepOut& O = Out[i];
								if (bAliveTick)
								{
									bMatch = O.Ret == FSD2AiAction::Continue && O.Buttons == R.U16(0xB6) && O.Counter == (int32)U32At(R.ActHex, 0)
										&& O.Stage == (int32)U32At(R.ActHex, 0x28) && O.ActId == R.U8(0xBC);
								}
								else
								{
									bMatch = O.Ret != FSD2AiAction::Continue && (O.Ret < 0 || O.Ret == R.U8(0xBC)) && (R.U8(0xBC) == 0x54 || O.Buttons == R.U16(0xB6));
								}
							}
							if (!bMatch)
							{
								Js.Pop();
							}
							else
							{
								Shifted += j ? 1 : 0;
							}
						}
						++Judged;
						++TicksById.FindOrAdd(Id0);
						EndsJudged += bAliveTick ? 0 : 1;
						if (!bMatch)
						{
							++Bad;
							Js.Add(0);
							Simulate(T, K, T0, Profile, Js, Out, Made);
							const FStepOut O = Out.Num() ? Out.Last() : FStepOut();
							if (Bads.Num() < 30)
							{
								Bads.Add(FString::Printf(TEXT("demo %d t %d W%d act %x (+%d%s): got ret %d pad %04x cnt %d stage %x id %x, recorded pad %04x cnt %d stage %x id %x (self %d,%d side %d tgt side %d corner %d loc %d st %08x)"),
									Demo, u, K, Id0, i + 1, bAliveTick ? TEXT("") : TEXT(" end"), O.Ret, O.Buttons, O.Counter, O.Stage, O.ActId,
									R.U16(0xB6), (int32)U32At(R.ActHex, 0), U32At(R.ActHex, 0x28), R.U8(0xBC), R.S16(0x80), R.S16(0x7E), R.U8(0x72), R.U8(0x73), R.U8(0x75), R.U8(0x6C), R.U32(0x5C)));
							}
							break;
						}
					}
				}
			}
		}
		FString Hist;
		InstById.KeySort([](int32 L, int32 R) { return L < R; });
		for (const auto& KV : InstById)
		{
			Hist += FString::Printf(TEXT("%x:%d/%d "), KV.Key, KV.Value, TicksById.FindRef(KV.Key));
		}
		Info(FString::Printf(TEXT("AI outside replay: %d objects (id:objects/ticks %s), %d ticks judged (%d ends, %d pre-empted), %d with a shifted LCG, %d of 0x26 found an item"),
			Instances, *Hist, Judged, EndsJudged, Preempted, Shifted, WithWeapon));
		for (const FString& B : Bads)
		{
			Info(TEXT("AI outside replay difference: ") + B);
		}
		Check(Instances > 50 && Judged > 500 && CtorBad == 0, FString::Printf(TEXT("AI outside replay: constructors (counter, abort mask, hold-off, stage, dir, item) of %d objects (%d wrong)"), Instances, CtorBad));
		Check(Bad == 0, FString::Printf(TEXT("AI outside replay: pad word, counter, stage, +0xBC and chain / end on %d ticks (%d wrong)"), Judged, Bad));

		// ---- 2. live stage-0 scenarios: CPU Rock (A) against an idle Austin (B)
		struct FLive
		{
			FMatch M;
			FSD2AiShared Sh;
			FSD2CpuController CA;
			uint16 Prev = 0;
		};
		auto NewLive = [](int32 AX, int32 AZ, int32 AF, int32 BX, int32 BZ, int32 BF, int32 BMotion = -1, int32 BStun = 0) -> TUniquePtr<FLive>
		{
			TUniquePtr<FLive> L = MakeUnique<FLive>();
			if (!L->M.Setup(-400, 400))
			{
				return nullptr;
			}
			L->M.A.Everyone = { &L->M.A, &L->M.B };
			L->M.B.Everyone = { &L->M.A, &L->M.B };
			Stage(L->M.A, AX, AZ, AF);
			Stage(L->M.B, BX, BZ, BF, BMotion, BStun);
			L->Sh.Referee = &L->M.Ref;
			L->Sh.Setup = FSD2AiMatchSetup::FromRules(FSD2MatchRules::Default(), 2);
			L->Sh.Rng.Index = 34;
			L->Sh.MatchTick = 100;
			L->M.A.SharedRng = &L->Sh.Rng;
			L->M.B.SharedRng = &L->Sh.Rng;
			L->CA.Init(L->M.A, nullptr, 2);
			L->CA.SetShared(&L->Sh);
			L->M.Step();
			return L;
		};
		struct FForced
		{
			FSD2AiAction* A = nullptr;
			uint8 Id = 0;
			int32 Cnt = 0;
			FSD2AiAction* operator->() const { return A; }
			explicit operator bool() const { return A != nullptr; }
		};
		auto RunTick = [](FLive& L) -> uint16
		{
			const uint16 Pad = L.CA.Tick(0);
			L.M.Step(Pad, Pad & ~L.Prev, 0, 0);
			L.Sh.EndFrame();
			L.Prev = Pad;
			return Pad;
		};
		auto IdleTick = [](FLive& L)
		{
			L.M.Step(0, 0, 0, 0);
			L.Sh.EndFrame();
			L.Prev = 0;
		};
		auto Force = [](FLive& L, uint8 Id) -> FForced
		{
			// a decision tick that chose Id: base pad only, its first update next tick
			L.CA.BeginTick(0);
			L.CA.RunPreTriggers();
			L.CA.RunBehaviours();
			L.CA.ActionId = Id;
			L.CA.ActionSlot.Make(L.CA, Id);
			const uint16 Pad = L.CA.EndTick();
			L.M.Step(Pad, Pad & ~L.Prev, 0, 0);
			L.Sh.EndFrame();
			L.Prev = Pad;
			FSD2AiAction* O = L.CA.ActionSlot.Obj.Get();
			return FForced{ O, Id, O ? O->Counter : 0 };
		};
		// the forced object still runs: the same object, its counter down by at most one since the last look (an ended
		// object's address can come straight back from the allocator for the next action)
		auto Running = [](const FLive& L, FForced& F) -> bool
		{
			const FSD2AiAction* O = L.CA.ActionSlot.Obj.Get();
			if (!F.A || O != F.A || O->Id != F.Id || (O->Counter != F.Cnt && O->Counter != F.Cnt - 1))
			{
				F.A = nullptr;
				return false;
			}
			F.Cnt = O->Counter;
			return true;
		};
		auto SideOf = [](const FSD2Fighter& F)
		{
			FSD2AiPosRec R;
			R.X = FMath::RoundToInt(F.BoneT[0].X);
			R.Z = FMath::RoundToInt(F.BoneT[0].Z);
			return (int32)SD2Ai::RingSide(R);
		};

		// 0x55: in the ring, he is outside on side 1 -> walk to the side-1 ropes (Left), R1 there on odd counter values, out
		if (TUniquePtr<FLive> L = NewLive(-600, 0, 3072, -4600, 1500, 1024))
		{
			FForced A = Force(*L, 0x55);
			const int32 Dir0 = A ? A->Dir : -1;
			int32 R1 = 0, R1Bad = 0, DirBad = 0, Ticks = 0;
			while (Running(*L, A) && Ticks < 80)
			{
				const bool bRope = L->M.A.bRopeContact;
				const uint16 Pad = RunTick(*L);
				++Ticks;
				if (!Running(*L, A))
				{
					break;
				}
				if (Pad & SD2Pad::R1)
				{
					++R1;
					R1Bad += (!bRope || !(A->Counter & 1)) ? 1 : 0;
				}
				DirBad += (Pad & 0xF000) != SD2Pad::Left ? 1 : 0;
			}
			int32 OutAt = -1;
			for (int32 t = 0; t < 150 && OutAt < 0; ++t)
			{
				if (L->M.A.Location == 1) OutAt = t;
				else IdleTick(*L);
			}
			Check(Dir0 == 2 && R1 > 0 && R1Bad == 0 && DirBad == 0 && OutAt >= 0,
				FString::Printf(TEXT("AI outside: 0x55 holds Left to his side's ropes (dir %d), R1 at the ropes on odd counter values (%d, %d off), ended after %d ticks, outside %d ticks later: %s"),
					Dir0, R1, R1Bad + DirBad, Ticks, OutAt, *L->M.A.DebugString()));
		}

		// the count interplay: he has been counted to 5 -> 0x55 ends at once (abort 0x20000000), no R1
		if (TUniquePtr<FLive> L = NewLive(-2000, 0, 3072, -4600, 1500, 1024))
		{
			const int32 Five = L->M.RunUntil([&] { return L->M.Ref.State == 4 && L->M.Ref.Count >= 5; }, 800);
			FForced A = Force(*L, 0x55);
			// its first update through the step API: RunAction false = it returned End (the evaluator decides next)
			L->CA.BeginTick(0);
			L->CA.RunPreTriggers();
			L->CA.RunBehaviours();
			const bool bOvr = L->CA.RunOverride();
			const bool bRan = !bOvr && L->CA.RunAction();
			const uint16 Btn = L->CA.Buttons;
			Check(Five >= 0 && A && !bOvr && !bRan && !(Btn & SD2Pad::R1),
				FString::Printf(TEXT("AI outside: at count %d (frame %d) 0x55 ends on its first update (buttons %04x)"), L->M.Ref.Count, Five, Btn));
		}

		// 0x22 with a clear path along the floor: approach (stage 5) until close
		if (TUniquePtr<FLive> L = NewLive(-4600, -1800, 0, -4600, 1800, 2048))
		{
			FForced A = Force(*L, 0x22);
			int32 Ticks = 0, Stage5 = 0;
			double MinD = 1e9;
			while (Running(*L, A) && Ticks < 60)
			{
				RunTick(*L);
				++Ticks;
				if (!Running(*L, A)) break;
				Stage5 += A->Stage == 5 ? 1 : 0;
				MinD = FMath::Min(MinD, FVector2D(L->M.A.BoneT[0].X - L->M.B.BoneT[0].X, L->M.A.BoneT[0].Z - L->M.B.BoneT[0].Z).Size());
			}
			// (it ends by abort bit 1: TargetDownNear(0x6A4) counts a standing / walking man too, state & 0x77F)
			Check(Stage5 > 0 && Stage5 == Ticks - 1 && Ticks < 48 && MinD < 0x6A4 + 100 && L->M.A.Location == 1,
				FString::Printf(TEXT("AI outside: 0x22 on a clear floor approaches (stage 5 on %d of %d ticks), ends within 0x6A4 of him (closest %.0f), still outside"), Stage5, Ticks, MinD));
		}

		// 0x22 / 0x23 / 0x21 with the ring in the way: walk round it (sub 0x2C / 0x2D by 0x80088DF0 / the coin), never in
		for (uint8 Id : { 0x22, 0x23, 0x21 })
		{
			TUniquePtr<FLive> L = NewLive(-4600, -600, 3072, Id == 0x23 ? -4600 : 4600, Id == 0x23 ? 1500 : 0, 1024);
			if (!L) continue;
			const int32 Z0 = L->M.A.Loco.Z;
			const int32 Side0 = SideOf(L->M.A);
			FForced A = Force(*L, Id);
			int32 Ticks = 0, Way = 0, In = 0, Sides = 0, LastSide = Side0;
			while (Running(*L, A) && Ticks < 130)
			{
				RunTick(*L);
				++Ticks;
				In += L->M.A.Location != 1 ? 1 : 0;
				const int32 S = SideOf(L->M.A);
				Sides += S != LastSide ? 1 : 0;
				LastSide = S;
				if (Running(*L, A) && Id != 0x21)
				{
					Way = A->Stage == 0x2C ? -1 : (A->Stage == 0x2D ? 1 : 0);
				}
			}
			const int32 DZ = L->M.A.Loco.Z - Z0;
			const bool bMoved = Id == 0x21 ? Sides > 0 : (Way != 0 && DZ * Way > 600);
			Check(bMoved && In == 0 && Ticks >= (Id == 0x22 ? 48 : (Id == 0x23 ? 30 : 120)),
				FString::Printf(TEXT("AI outside: 0x%X round the ring (way %d, z moved %d, side changes %d, %d ticks, in the ring %d)"), Id, Way, DZ, Sides, Ticks, In));
		}

		// 0x24: run at him along the floor (sub 10, Triangle), done -> chain 0xE (stop running)
		if (TUniquePtr<FLive> L = NewLive(-4600, -2400, 0, -4600, 2400, 2048))
		{
			FForced A = Force(*L, 0x24);
			int32 Ticks = 0, Ran = 0, Stop = 0;
			while (Ticks < 140 && (Running(*L, A) || L->CA.GetActionId() == 0xE))
			{
				RunTick(*L);
				++Ticks;
				Ran += (L->M.A.Runner.Id == 0x32 || L->M.A.Runner.Id == 0x33) ? 1 : 0;
				Stop += L->CA.GetActionId() == 0xE ? 1 : 0;
			}
			Check(Ran > 10 && Stop > 0, FString::Printf(TEXT("AI outside: 0x24 runs at him (%d ticks running), then 0xE stops the run (%d ticks), %d ticks: %s"), Ran, Stop, Ticks, *L->M.A.DebugString()));
		}

		// 0x26 / 0x4E: an item lying on the floor, one the AI does go for (0x01)
		auto MakeItem = [](FLive& L, int32 X, int32 Z) -> FSD2Prop&
		{
			FSD2Prop& W = L.M.StepsA;
			W.BecomeA(0x01);
			W.Location = 1;
			PutThing(W, X, Z);
			return W;
		};
		for (int32 FromRing = 0; FromRing < 2; ++FromRing)
		{
			TUniquePtr<FLive> L = FromRing ? NewLive(-1500, 600, 1024, 400, 0, 1024) : NewLive(-4600, -1500, 0, 400, 0, 1024);
			if (!L) continue;
			FSD2Prop& W = MakeItem(*L, -4600, 1500);
			FForced A = Force(*L, 0x26);
			const bool bFound = A && A->Weapon == &W;
			int32 Ticks = 0, R1 = 0, R1Bad = 0, ExitR1 = 0, Got = -1, Stopped = 0;
			while (Running(*L, A) && Ticks < 200)
			{
				const bool bIdle = (L->M.A.StateWord & 1) != 0;
				const bool bOut = L->M.A.Location == 1;
				const double D = FVector2D(W.Centre.X - L->M.A.BoneT[0].X, W.Centre.Z - L->M.A.BoneT[0].Z).Size();
				const uint16 Pad = RunTick(*L);
				++Ticks;
				if (!Running(*L, A)) break;
				if (D < 0x578 && bOut)
				{
					Stopped += (Pad & 0xF000) == 0 ? 1 : 0;
				}
				if (Pad & SD2Pad::R1)
				{
					if (!bOut) ++ExitR1;
					else
					{
						++R1;
						R1Bad += (!bIdle || D >= 0x578 + 2 || !(A->Counter & 1)) ? 1 : 0;
					}
				}
			}
			for (int32 t = 0; t < 60 && Got < 0; ++t)
			{
				if (L->M.A.Carried() == &W) Got = t;
				else IdleTick(*L);
			}
			Check(bFound && R1 > 0 && R1Bad == 0 && Stopped > 0 && (FromRing == 0 || ExitR1 > 0) && Got >= 0,
				FString::Printf(TEXT("AI outside: 0x26 %s finds the item, %s walks to it, stops (%d), R1 from idle on odd counter values (%d, %d off), carrying it %d ticks after the action (%d ticks): %s"),
					FromRing ? TEXT("from the ring") : TEXT("on the floor"), FromRing ? *FString::Printf(TEXT("leaves the ring (R1 at the ropes %d),"), ExitR1) : TEXT(""),
					Stopped, R1, R1Bad, Got, Ticks, *L->M.A.DebugString()));
			if (FromRing == 0 && Got >= 0)
			{
				// 0x4E: carrying it, on odd counter values the direction to him + Square -> the throw 0x5E5, the item flies
				L->M.RunUntil([&] { return L->M.A.Runner.Id == 0x5DE; }, 60);
				FForced Th = Force(*L, 0x4E);
				int32 Sq = 0, SqBad = 0, Throw = -1, Flew = -1;
				for (int32 t = 0; t < 40; ++t)
				{
					const bool bRun = Running(*L, Th);
					const uint16 Pad = bRun ? RunTick(*L) : 0;
					if (!bRun) IdleTick(*L);
					if (bRun && Running(*L, Th) && (Pad & SD2Pad::Square))
					{
						++Sq;
						SqBad += (!(Th->Counter & 1) || !(Pad & 0xF000)) ? 1 : 0;
					}
					if (Throw < 0 && L->M.A.Runner.Id == 0x5E5) Throw = t;
					if (Flew < 0 && W.GetState() == ESD2PropState::Flying) Flew = t;
				}
				Check(Sq > 0 && SqBad == 0 && Throw >= 0 && Flew >= 0,
					FString::Printf(TEXT("AI outside: 0x4E dir + Square on odd counter values (%d, %d off) -> throw 0x5E5 (tick %d), the item flies (tick %d)"), Sq, SqBad, Throw, Flew));
			}
		}

		// override 0x20: he is down and stunned -> approach, then D + Circle: the cover
		if (TUniquePtr<FLive> L = NewLive(-4600, -900, 0, -4600, 600, 0, 0, 300))
		{
			L->CA.OverrideReq = 0x20;
			int32 Ticks = 0, Seen = 0, Cover = -1;
			for (; Ticks < 160 && Cover < 0; ++Ticks)
			{
				const uint16 Pad = RunTick(*L);
				Seen += L->CA.GetOverrideId() == 0x20 ? 1 : 0;
				if ((Pad & 0x4020) == 0x4020 && Cover < 0 && L->CA.GetOverrideId() == 0x20) Cover = Ticks;
			}
			const int32 Pin = L->M.RunUntil([&] { return (L->M.A.Flags & 0xC00) == 0x800 || L->M.Ref.State == 1; }, 60);
			Check(Seen > 0 && Cover >= 0 && Pin >= 0,
				FString::Printf(TEXT("AI outside: override 0x20 approaches (%d ticks) and covers with D + Circle (tick %d), pin %d: %s"), Seen, Cover, Pin, *L->M.A.DebugString()));
		}

		// 0x37: on the floor (side 1), him in the ring further along: line up along the apron (z within 100), toward the
		// ring, Circle within 0x6A4 -> the grab through the ropes (0xDC var 1)
		if (TUniquePtr<FLive> L = NewLive(-4300, -400, 3072, -2300, 300, 1024))
		{
			FForced A = Force(*L, 0x37);
			int32 Ticks = 0, Circle = 0, CircleBad = 0, Lined = -1, Reach = -1;
			while (Running(*L, A) && Ticks < 40)
			{
				const uint16 Pad = RunTick(*L);
				++Ticks;
				if (!Running(*L, A)) break;
				const FSD2AiPerception& P = L->CA.P;
				if (Lined < 0 && FMath::Abs((int16)P.Pos[0].Z - (int16)P.Pos[1].Z) < 100) Lined = Ticks;
				if (Pad & SD2Pad::Circle)
				{
					++Circle;
					CircleBad += (uint16)P.Dist >= 0x6A4 ? 1 : 0;
				}
				if (Reach < 0 && L->M.A.Runner.Id == 0xDC && L->M.A.Runner.Var == 1) Reach = Ticks;
			}
			for (int32 t = 0; t < 10 && Reach < 0; ++t)
			{
				IdleTick(*L);
				if (L->M.A.Runner.Id == 0xDC && L->M.A.Runner.Var == 1) Reach = Ticks + t;
			}
			Check(Lined >= 0 && Circle > 0 && CircleBad == 0 && Reach >= 0,
				FString::Printf(TEXT("AI outside: 0x37 lines up along the apron (tick %d), Circle within 0x6A4 (%d, %d off) -> reach-in 0xDC var 1 (tick %d): %s"),
					Lined, Circle, CircleBad, Reach, *L->M.A.DebugString()));
		}

		// the count-out return: kept outside (0x21) until the count reaches 5, then B_CountOut -> override 0x1F, back in
		if (TUniquePtr<FLive> L = NewLive(-4600, -600, 3072, 400, 0, 1024))
		{
			int32 OvrAt = -1, OvrCount = -1, InAt = -1, Forced = 0;
			for (int32 t = 0; t < 1300 && InAt < 0 && L->M.Ref.Result == ESD2MatchResult::None; ++t)
			{
				const bool bCounting = L->M.Ref.State == 4;
				if (OvrAt < 0 && L->CA.OverrideRun == 0 && L->CA.GetActionId() != 0x21 && (!bCounting || L->M.Ref.Count < 5) && L->M.A.Location == 1)
				{
					Force(*L, 0x21);
					++Forced;
				}
				else
				{
					RunTick(*L);
				}
				if (OvrAt < 0 && L->CA.GetOverrideId() == 0x1F)
				{
					OvrAt = t;
					OvrCount = L->M.Ref.Count;
				}
				if (OvrAt >= 0 && L->M.A.Location == 0) InAt = t;
			}
			Check(OvrAt >= 0 && OvrCount == 5 && InAt >= 0 && L->M.Ref.Result == ESD2MatchResult::None,
				FString::Printf(TEXT("AI outside: kept on the floor (0x21 x%d), override 0x1F at count %d (frame %d), back in at frame %d before 10 (result %d)"),
					Forced, OvrCount, OvrAt, InAt, (int32)L->M.Ref.Result));
		}
	}

	/** top-rope dives against the real game (RE/dive_findings.md, recomp captures RE/dumps/dive_capture): the diver
	 *  stands on the turnbuckle of corner 0, the man ~2300 away on the diagonal at (-1000, -1000) */
	struct FDiveCase
	{
		const TCHAR* Diver = TEXT("EddieGuerrero");
		const TCHAR* Victim = TEXT("JeffHardy");
		int32 VictimMotion = 0;          // 0 lying face up, 3 standing dazed
		int32 VictimFacing = 0x600;
		int32 VictimStun = 400;
		bool bFinisher = true;           // L1 (moveset slot 3) or Cross (slot 48.. by the stick)
		int32 Slot48 = -1;               // Cross: poke moveset slot 48 (no stick) to this move
		uint16 Stick = 0;
		int32 StunAtDiveFrame = -1;      // set the man's stun to StunAfter on this frame of the dive (v0 frame count)
		int32 StunAfter = 0;
		int32 MoveAtDiveFrame = -1;      // move the man by (MoveX, MoveZ) on this dive frame
		int32 MoveX = 0, MoveZ = 0;
	};

	struct FDiveResult
	{
		int32 Move = -1;
		int32 PairVar = -1;              // var 30/40/50 the dive paired into
		int32 PairDiverVar = -1;         // the diver's variant when it paired (110 take-off / 111 flight)
		double PairPelvisHeight = 0.0;   // diver's pelvis above the mat when it paired
		int32 VictimMotionAtPair = -1;
		int32 Reaction = -1;             // generic hit: the man's reaction
		bool bVictimRoseDuringDive = false;
		int32 StunBeforeCover = -1, StunAfterCover = -1;
		bool bCoverAligned = false;      // in the pin loop: one anchor and one facing for both
		double Fwd = 0.0, Lat = 0.0;     // diver pelvis - victim pelvis in the victim's facing frame, in the pin loop
		int32 AlignFrames = -1;          // frames until the anchors met after the cover started
		double MaxCoverAboveMat = 0.0;   // highest diver pelvis above the mat during the cover
		int32 DiverHpLost = 0, DiverStun = 0;
		int32 EndMotion = -1;
		int32 EndAnchorY = 0;
		bool bLanded = false;
		FVector LandAt = FVector::ZeroVector;
		int32 FramesToFree = -1;         // until the diver is back on his feet (idle / free) or in the pin loop
	};

	FDiveResult RunDive(const FDiveCase& C, bool bLog = false)
	{
		FDiveResult R;
		FMatch M;
		M.Setup(-400, 400);
		SD2LoadWrestler(M.A, C.Diver);
		SD2LoadWrestler(M.B, C.Victim);
		M.A.Init(-400, 0, 3072);
		M.B.Init(400, 0, 1024);
		Stage(M.A, -2650, -2650, 2560, 0x99);
		Stage(M.B, -1000, -1000, C.VictimFacing, C.VictimMotion, C.VictimStun);
		for (int32 i = 0; i < 24; ++i) M.Step();
		M.B.Stun = C.VictimStun;
		if (C.Slot48 >= 0) M.A.Moveset[48] = C.Slot48;
		int32 HpBefore = 0;
		for (int32 k = 0; k < 4; ++k) HpBefore += M.A.Hp[k];
		M.A.OnNotify = [&R](FName N, int32 V)
		{
			if (N == FName(TEXT("HitLanded")) && R.Reaction < 0) R.Reaction = V;
		};
		if (C.bFinisher)
		{
			M.A.SpecialMaxStock = M.A.SpecialStock = 1;
			M.Step();
			M.Press(SD2Pad::L1);
		}
		else
		{
			M.Press(SD2Pad::Cross, C.Stick);
		}
		R.Move = M.A.Runner.Id;
		int32 DiveFrame = 0, CoverFrame = -1, PinFrames = 0;
		int32 PrevVar = M.A.Runner.Var, PrevId = M.A.Runner.Id, PrevVictim = M.B.Runner.Id;
		double PrevPelvisY = M.A.BoneT[0].Y;
		for (int32 t = 0; t < 400; ++t)
		{
			if (DiveFrame == C.StunAtDiveFrame) M.B.Stun = C.StunAfter;
			if (DiveFrame == C.MoveAtDiveFrame)
			{
				M.B.Loco.X += C.MoveX;
				M.B.Loco.Z += C.MoveZ;
			}
			const int32 VictimStun = M.B.Stun;
			M.Step();
			++DiveFrame;
			if (bLog && t < 80)
			{
				TArray<FSD2Sphere> Atk, Body;
				M.A.BuildAttackSpheres(Atk);
				M.B.BuildBodySpheres(Body);
				double Best = 1e9;
				for (const FSD2Sphere& X : Atk) for (const FSD2Sphere& Y : Body) Best = FMath::Min(Best, FVector::Dist(X.Center, Y.Center) - X.Radius - Y.Radius);
				Info(FString::Printf(TEXT("dive t=%d att %d mask %x done %d gap %.0f A %s pel(%.0f %.0f %.0f) | B %s pel(%.0f %.0f %.0f)"), t, M.A.IsAttacking(), M.A.AttackMask, M.A.Touched.Num() > 0, Best,
					*M.A.DebugString(), M.A.BoneT[0].X, M.A.BoneT[0].Y, M.A.BoneT[0].Z, *M.B.DebugString(), M.B.BoneT[0].X, M.B.BoneT[0].Y, M.B.BoneT[0].Z));
			}
			if (R.PairVar < 0 && PrevId == R.Move && M.A.Runner.Id == R.Move && (M.A.Runner.Var == 30 || M.A.Runner.Var == 40 || M.A.Runner.Var == 50))
			{
				R.PairVar = M.A.Runner.Var;
				R.PairDiverVar = PrevVar;
				R.PairPelvisHeight = SD2::MatY - PrevPelvisY;
				R.VictimMotionAtPair = PrevVictim;
			}
			if (R.PairVar < 0 && M.A.Runner.Id == 0x534 && PrevId == R.Move)
			{
				R.PairVar = M.A.Runner.Var;                      // the 1-frame pairing variant already switched (6E)
				R.PairDiverVar = PrevVar;
				R.PairPelvisHeight = SD2::MatY - PrevPelvisY;
				R.VictimMotionAtPair = PrevVictim;
			}
			if (R.PairVar < 0 && R.Reaction < 0 && (M.B.Runner.Id == 0x14 || M.B.Runner.Id == 0x15 || M.B.Runner.Id == 0xE0))
			{
				R.bVictimRoseDuringDive = true;
			}
			if (M.A.Runner.Id == 0x534 && CoverFrame < 0)
			{
				CoverFrame = t;
				R.StunBeforeCover = VictimStun;
			}
			if (CoverFrame >= 0 && t == CoverFrame + 1)
			{
				R.StunAfterCover = M.B.Stun;
			}
			if (M.A.Runner.Id == 0x534)
			{
				R.MaxCoverAboveMat = FMath::Max(R.MaxCoverAboveMat, SD2::MatY - M.A.BoneT[0].Y);
				if (R.AlignFrames < 0 && M.A.Loco.X == M.B.Loco.X && M.A.Loco.Z == M.B.Loco.Z && M.A.Loco.Facing == M.B.Loco.Facing)
				{
					R.AlignFrames = t - CoverFrame;
				}
			}
			if (M.A.Runner.Id == 0x534 && (M.A.Runner.Var == 31 || M.A.Runner.Var == 41) && M.B.Runner.Id == 0x534)
			{
				++PinFrames;
				if (PinFrames == 30 || (PinFrames > 0 && PinFrames < 30 && !R.bCoverAligned))
				{
					R.bCoverAligned = M.A.Loco.X == M.B.Loco.X && M.A.Loco.Z == M.B.Loco.Z && M.A.AnchorY == M.B.AnchorY
						&& M.A.Loco.Facing == M.B.Loco.Facing;
					int32 S, Co;
					SD2::SinCos(M.B.Loco.Facing, S, Co);
					const double DX = M.A.BoneT[0].X - M.B.BoneT[0].X, DZ = M.A.BoneT[0].Z - M.B.BoneT[0].Z;
					R.Fwd = (DX * -S + DZ * -Co) / 4096.0;
					R.Lat = (DX * Co + DZ * -S) / 4096.0;
				}
			}
			if (!R.bLanded && PrevVar == 111 && M.A.Runner.Var == 112)
			{
				R.bLanded = true;
				R.LandAt = FVector(M.A.Loco.X, M.A.AnchorY, M.A.Loco.Z);
			}
			if (R.FramesToFree < 0 && (M.A.State == ESD2FighterState::Free || PinFrames > 0) && t > 5)
			{
				R.FramesToFree = t;
			}
			PrevVar = M.A.Runner.Var;
			PrevId = M.A.Runner.Id;
			PrevVictim = M.B.Runner.Id;
			PrevPelvisY = M.A.BoneT[0].Y;
			if (PinFrames >= 30 || (R.FramesToFree >= 0 && PinFrames == 0 && t > R.FramesToFree + 2))
			{
				break;
			}
		}
		int32 HpAfter = 0;
		for (int32 k = 0; k < 4; ++k) HpAfter += M.A.Hp[k];
		R.DiverHpLost = HpBefore - HpAfter;
		R.DiverStun = M.A.Stun;
		R.EndMotion = M.A.Runner.Id;
		R.EndAnchorY = M.A.AnchorY;
		M.A.OnNotify = nullptr;
		return R;
	}

	FString DiveText(const FDiveResult& R)
	{
		return FString::Printf(TEXT("move %x pair var %d (from v%d, pelvis %.0f above the mat, victim in %x), reaction %x, rose %d, cover aligned %d after %d f (fwd %.0f lat %.0f, cover peak %.0f), stun %d -> %d, landed %d at (%.0f %.0f %.0f), diver hp -%d stun %d, end %x y %d, free at %d"),
			R.Move, R.PairVar, R.PairDiverVar, R.PairPelvisHeight, R.VictimMotionAtPair, R.Reaction, R.bVictimRoseDuringDive,
			R.bCoverAligned, R.AlignFrames, R.Fwd, R.Lat, R.MaxCoverAboveMat, R.StunBeforeCover, R.StunAfterCover, R.bLanded,
			R.LandAt.X, R.LandAt.Y, R.LandAt.Z, R.DiverHpLost, R.DiverStun, R.EndMotion, R.EndAnchorY, R.FramesToFree);
	}

	/** running dives to the outside (RE/running_attacks_findings.md §9, recomp captures RE/dumps/rope_dive_capture): a
	 *  runner in the ring, the man on the floor beyond the faced rope (side 0, -z).
	 *  Kind 0: the real input path, Triangle, Square (0x33), Cross once the anchor is past CrossAtZ -> MS[53];
	 *  Kind 1: Triangle at the ropes (0x3D push-off), Cross at once -> MS[54];
	 *  Kind 2 / 3: the capture's take-off staged exactly: in 0x33 at (SX, SZ, SFac) + Cross / in 0x3D at (0, -2280) facing
	 *  0x800 + Cross; Kind 4: on top of corner 0 (0x99) + Cross -> MS[48], the dive start faces the man outside */
	struct FRopeDiveCase
	{
		const TCHAR* Diver = TEXT("JeffHardy");
		const TCHAR* Victim = TEXT("EddieGuerrero");
		int32 Kind = 0;
		int32 SX = 0, SZ = 600, SFac = 0;
		int32 VX = 0, VZ = -4200;        // the man on the floor
		int32 VFacing = 0x800;           // facing the ring
		int32 VMotion = 3;               // 3 standing dazed, 0 lying
		int32 VStun = 400;
		int32 CrossAtZ = -1500;
		int32 VOff = -1;                 // >= 0: his motion frame = the dive's frame + VOff (the capture's sway phase)
		int32 ForceFac = -1;             // >= 0: the take-off facing of the capture (a top dive faces his pelvis from the
		                                 // diver's pelvis, which depends on the 0x99 frame the Cross came on)
	};

	struct FRopeDiveResult
	{
		int32 Move = -1;
		int32 StartX = 0, StartZ = 0, StartFac = 0, StartY = 0;
		int32 Reaction = -1, ReactionVar = -1, HitFrame = -1, HitVar = -1;
		int32 VictimHpLost[4] = { 0, 0, 0, 0 };
		int32 VictimStun = 0;
		int32 LandMotion = -1, LandX = 0, LandZ = 0, LandY = 0, LandFac = 0, LandLoc = -1, LandFrames = -1;
		int32 DiverHpLost = 0, DiverStun = 0;
		int32 MaxLocDuring = 0;          // the diver's Location during the dive (0 in the ring, 1 on the floor)
		int32 FreeAfter = -1;            // frames from the landing until he is back on his feet (free)
		int32 Hits = 0;                  // hits landed during the dive
		int32 VOffAtStart = 0;
		int32 HitAngle = -1;             // his bearing to the diver at the first hit (0 = in front)
		FVector HitA = FVector::ZeroVector, HitV = FVector::ZeroVector;   // body centres (+0x132) at the first hit
		int32 VictimHpTotal = 0;         // all the hp he lost during the dive
		int32 RuleFac = 0;                // the facing the dive start chose
		int32 V112X = 0, V112Z = 0, V112Y = 1;   // top-rope dives: the anchor at the landing (variant 112)
	};

	FRopeDiveResult RunRopeDive(const FRopeDiveCase& C, bool bLog)
	{
		FRopeDiveResult R;
		FMatch M;
		M.Setup(0, 3000);
		SD2LoadWrestler(M.A, C.Diver);
		SD2LoadWrestler(M.B, C.Victim);
		M.A.Init(C.SX, C.SZ, C.SFac);
		M.B.Init(C.VX, C.VZ, C.VFacing);
		Stage(M.B, C.VX, C.VZ, C.VFacing, C.VMotion, C.VStun);
		if (C.Kind == 2)
		{
			// one run frame (160 forward) before the Cross: the take-off anchor is (SX, SZ)
			int32 S, Co;
			SD2::SinCos(C.SFac, S, Co);
			Stage(M.A, C.SX + ((160 * S) >> 12), C.SZ + ((160 * Co) >> 12), C.SFac, 0x33);
		}
		else if (C.Kind == 3)
		{
			Stage(M.A, 0, -2280, 0x800, 0x3D);
		}
		else if (C.Kind == 4)
		{
			// on top of corner 0 (as TestDives / the recomp climb: the 54 04 snap puts him at (-2880, -2880) y -2200)
			Stage(M.A, -2650, -2650, 2560, 0x99);
			for (int32 i = 0; i < 24; ++i) M.Step();
			Stage(M.B, C.VX, C.VZ, C.VFacing, C.VMotion, C.VStun);
			if (C.VOff > 0)
			{
				// his sway phase already at the take-off: the dive start faces his pelvis (two steps to the dive's frame 1)
				M.B.PlayMotion(C.VMotion, 0, 0, C.VOff - 1);
				M.B.Stun = C.VStun;
			}
		}
		else
		{
			Stage(M.A, C.SX, C.SZ, C.SFac);
		}
		int32 HpA = 0;
		int16 HpB[4];
		for (int32 k = 0; k < 4; ++k) { HpA += M.A.Hp[k]; HpB[k] = M.B.Hp[k]; }
		const int32 Want = C.Kind == 4 ? M.A.Moveset[48] : (C.Kind == 1 || C.Kind == 3) ? M.A.Moveset[54] : M.A.Moveset[53];
		if (C.Kind >= 2)
		{
			M.Step();
			M.Press(SD2Pad::Cross);
		}
		else
		{
			M.Step();
			M.Press(SD2Pad::Triangle);
			for (int32 t = 0; t < 60 && M.A.Runner.Id != Want; ++t)
			{
				uint16 P = 0;
				if (C.Kind == 1)
				{
					if (M.A.Runner.Id == 0x3D) P = SD2Pad::Cross;
				}
				else if (M.A.Runner.Id == 0x32 && M.A.Runner.Var != 2 && t >= 2)
				{
					P = SD2Pad::Square;
				}
				else if (M.A.Runner.Id == 0x33 && M.A.Loco.Z < C.CrossAtZ)
				{
					P = SD2Pad::Cross;
				}
				M.Step(P, P);
				if (bLog) Info(FString::Printf(TEXT("ropedive run t=%d pad %x A %s"), t, P, *M.A.DebugString()));
			}
		}
		R.Move = M.A.Runner.Id;
		R.VOffAtStart = M.B.Runner.Frame - M.A.Runner.Frame;
		R.RuleFac = M.A.Loco.Facing & 0xFFF;
		if (C.ForceFac >= 0)
		{
			M.A.Loco.Facing = (int16)C.ForceFac;
		}
		if (C.VOff >= 0 && M.B.Runner.Id == C.VMotion && C.Kind != 4)
		{
			const int32 Stun = M.B.Stun;
			M.B.PlayMotion(C.VMotion, 0, 0, M.A.Runner.Frame + C.VOff);
			M.B.Stun = Stun;
		}
		R.StartX = M.A.Loco.X;
		R.StartZ = M.A.Loco.Z;
		R.StartY = M.A.AnchorY;
		R.StartFac = M.A.Loco.Facing;
		const int32 Hits0 = M.A.HitsLanded;
		for (int32 t = 0; t < 260; ++t)
		{
			M.Step();
			if (M.A.Runner.Id == R.Move && M.A.Runner.Var == 112 && R.V112Y == 1)
			{
				R.V112X = M.A.Loco.X;
				R.V112Z = M.A.Loco.Z;
				R.V112Y = M.A.AnchorY;
			}
			if (M.A.Runner.Id == R.Move && R.LandMotion < 0)
			{
				R.MaxLocDuring = FMath::Max(R.MaxLocDuring, (int32)M.A.Location);
			}
			if (R.Reaction < 0 && M.A.HitsLanded > Hits0)
			{
				R.Reaction = M.B.Runner.Id;
				R.ReactionVar = M.B.Runner.Var;
				R.HitFrame = M.A.Runner.Id == R.Move ? M.A.Runner.Frame : -1;
				R.HitVar = M.A.Runner.Var;
				for (int32 k = 0; k < 4; ++k) R.VictimHpLost[k] = HpB[k] - M.B.Hp[k];
				R.VictimStun = M.B.Stun;
				R.HitAngle = M.A.LastHitAngle;
				R.HitA = M.A.BodyCentre();
				R.HitV = M.B.BodyCentre();
			}
			if (bLog)
			{
				Info(FString::Printf(TEXT("ropedive t=%d A %s pel(%.0f %.0f %.0f) c(%.0f %.0f) flags %x | B %s pel(%.0f %.0f %.0f) c(%.0f %.0f)"), t, *M.A.DebugString(),
					M.A.BoneT[0].X, M.A.BoneT[0].Y, M.A.BoneT[0].Z, M.A.BodyCentre().X, M.A.BodyCentre().Z, M.A.Flags, *M.B.DebugString(),
					M.B.BoneT[0].X, M.B.BoneT[0].Y, M.B.BoneT[0].Z, M.B.BodyCentre().X, M.B.BodyCentre().Z));
			}
			if (R.LandMotion < 0 && M.A.Runner.Id != R.Move)
			{
				R.LandFrames = t;
				R.LandMotion = M.A.Runner.Id;
				R.LandX = M.A.Loco.X;
				R.LandZ = M.A.Loco.Z;
				R.LandY = M.A.AnchorY;
				R.LandFac = M.A.Loco.Facing & 0xFFF;
				R.LandLoc = M.A.Location;
			}
			if (R.LandMotion >= 0 && M.A.State == ESD2FighterState::Free)
			{
				R.FreeAfter = t - R.LandFrames;
				break;
			}
		}
		int32 HpA2 = 0;
		for (int32 k = 0; k < 4; ++k) HpA2 += M.A.Hp[k];
		R.DiverHpLost = HpA - HpA2;
		R.Hits = M.A.HitsLanded - Hits0;
		for (int32 k = 0; k < 4; ++k) R.VictimHpTotal += HpB[k] - M.B.Hp[k];
		R.DiverStun = M.A.Stun;
		return R;
	}

	FString RopeDiveText(const FRopeDiveResult& R)
	{
		return FString::Printf(TEXT("move %x from (%d %d y %d) fac %03x (floor during %d) | %s %x v%d at dive v%d f%d (hp -%d/%d/%d/%d stun %d) | then %x at (%d %d y %d) fac %03x loc %d after %d f, free %d f later, diver hp -%d stun %d"),
			R.Move, R.StartX, R.StartZ, R.StartY, R.StartFac & 0xFFF, R.MaxLocDuring, R.Reaction >= 0 ? TEXT("HIT") : TEXT("miss"), R.Reaction, R.ReactionVar,
			R.HitVar, R.HitFrame, R.VictimHpLost[0], R.VictimHpLost[1], R.VictimHpLost[2], R.VictimHpLost[3], R.VictimStun, R.LandMotion, R.LandX, R.LandZ,
			R.LandY, R.LandFac, R.LandLoc, R.LandFrames, R.FreeAfter, R.DiverHpLost, R.DiverStun);
	}

	void TestRopeDives(bool bLog)
	{
		FSD2MotionLibrary::Get().EnsureLoaded();
		const TCHAR* Files[5] = { TEXT("TheRock"), TEXT("StoneCold"), TEXT("KurtAngle"),
			TEXT("EddieGuerrero"), TEXT("JeffHardy") };
		const TCHAR* Jeff = Files[4];
		const TCHAR* Eddie = Files[3];

		// ---- the captures, staged exactly (Jeff 0xE76 / 0xEA7 on Eddie, Eddie 0xE79 / 0xEA6 on Jeff)
		struct FCap
		{
			const TCHAR* Name; const TCHAR* Diver; const TCHAR* Victim; int32 Kind, SX, SZ, SFac, VX, VZ, VMot;
			int32 Move, Reaction, RVar, HitFrame, HpGroup, Hp;          // Reaction -1 = a miss
			int32 Land, LX, LZ, LFac;                                   // the motion after the dive, his anchor and facing
			bool bPos;                                                  // the recomp sample is the landing motion's frame 1
			int32 VOff;                                                 // his sway phase: motion frame - dive frame (capture)
		};
		const FCap Caps[] = {
			{ TEXT("jeff rope, dazed 2240 out: flies over him"), Jeff, Eddie, 2, -54, -1960, 0x009, 0, -4200, 3, 0xE76, -1, 0, 0, 0, 0, 0, -326, -5718, 0x2E9, true, 26 },
			{ TEXT("jeff rope, dazed at the side (aimed run)"), Jeff, Eddie, 2, 1400, -1736, 0xE99, 3000, -4200, 3, 0xE76, 0x186, 1, 17, 0, 10, 0, 2279, -5056, 0x179, true, 26 },
			{ TEXT("jeff rope, lying 3440 out"), Jeff, Eddie, 2, 0, -1960, 0x000, 0, -5400, 0, 0xE76, 0x1AE, 0, 24, 3, 1, 0x14, 150, -5722, 0x2E0, false, -1 },
			{ TEXT("jeff springboard, dazed at -4200"), Jeff, Eddie, 3, 0, -2280, 0x800, 0, -4200, 3, 0xEA7, 0x186, 1, 52, 0, 10, 2, -165, -4993, 0x6D0, true, 11 },
			{ TEXT("jeff springboard, dazed at -5000"), Jeff, Eddie, 3, 0, -2280, 0x800, 0, -5000, 3, 0xEA7, 0x14A, 0, 57, 0, 10, 2, -379, -4993, 0x6D0, true, 11 },
			{ TEXT("jeff springboard, nobody near (-7000)"), Jeff, Eddie, 3, 0, -2280, 0x800, 0, -7000, 3, 0xEA7, -1, 0, 0, 0, 0, 0x15, -125, -5076, 0x6D0, false, 12 },
			{ TEXT("eddie rope, dazed at -4200"), Eddie, Jeff, 2, -60, -1960, 0x009, 0, -4200, 3, 0xE79, 0x17C, 0, 12, 0, 12, 0x17, -663, -6125, 0x709, true, 28 },
			{ TEXT("eddie rope, lying at -5600: over him"), Eddie, Jeff, 2, 2, -1800, 0x000, 0, -5600, 0, 0xE79, -1, 0, 0, 0, 0, 0x17, -409, -6031, 0x700, false, -1 },
			{ TEXT("eddie springboard, dazed at -4200"), Eddie, Jeff, 3, 0, -2280, 0x800, 0, -4200, 3, 0xEA6, 0x186, 1, 30, 0, 12, 1, -443, -4701, 0x9D0, true, 14 },
			{ TEXT("eddie springboard, dazed at -5000"), Eddie, Jeff, 3, 0, -2280, 0x800, 0, -5000, 3, 0xEA6, 0x14A, 0, 30, 2, 12, 1, -334, -4701, 0x9D0, true, 15 },
			{ TEXT("eddie springboard, nobody near (-7000)"), Eddie, Jeff, 3, 0, -2280, 0x800, 0, -7000, 3, 0xEA6, -1, 0, 0, 0, 0, 0x15, -231, -4770, 0x9D0, false, 12 },
		};
		for (const FCap& Cp : Caps)
		{
			FRopeDiveCase C;
			C.Diver = Cp.Diver; C.Victim = Cp.Victim; C.Kind = Cp.Kind; C.SX = Cp.SX; C.SZ = Cp.SZ; C.SFac = Cp.SFac;
			C.VX = Cp.VX; C.VZ = Cp.VZ; C.VMotion = Cp.VMot; C.VOff = Cp.VOff;
			const FRopeDiveResult R = RunRopeDive(C, bLog);
			const bool bHitOk = Cp.Reaction < 0 ? R.Reaction < 0
				: (R.Reaction == Cp.Reaction && R.ReactionVar == Cp.RVar && FMath::Abs(R.HitFrame - Cp.HitFrame) <= 2
					&& R.VictimHpLost[Cp.HpGroup] == Cp.Hp);
			const double Off = FVector2D(R.LandX - Cp.LX, R.LandZ - Cp.LZ).Size();
			const bool bLandOk = R.LandLoc == 1 && R.LandY == 0 && R.DiverHpLost == 0 && R.FreeAfter >= 0
				&& (Cp.bPos ? (R.LandMotion == Cp.Land && R.LandFac == Cp.LFac && Off <= 100.0) : Off <= 200.0);
			Check(R.Move == Cp.Move && R.StartY == SD2::MatY && R.MaxLocDuring == 1 && bHitOk && bLandOk,
				FString::Printf(TEXT("rope dive like the recomp: %s (recomp %x %s %x v%d f%d hp[%d] -%d, then %x at (%d %d) fac %03x; port off by %.0f): %s"),
					Cp.Name, Cp.Move, Cp.Reaction < 0 ? TEXT("miss") : TEXT("hit"), Cp.Reaction, Cp.RVar, Cp.HitFrame, Cp.HpGroup, Cp.Hp,
					Cp.Land, Cp.LX, Cp.LZ, Cp.LFac, Off, *RopeDiveText(R)));
		}

		// ---- from the top of corner 0 to the floor: Cross -> MS[48] (Jeff 0xDE4, Eddie 0xDE2); the dive start faces the
		// man's pelvis outright (FUN_8004AA4C, 0xDAC..0xE73), 42 n stretches the take-off toward him, the flight comes down
		// on the floor (ground 0, Location 1). Recomp (RE/dumps/rope_dive_capture/jeff3, eddie3): a dazed man is hit twice
		// (the take-off's 57 window, then the flight's own 57 clears the hit list again), a lying man once; landing anchors
		// at variant 112. Alt: the other reaction the recomp can give (heavy front hits pick 0x14A / 0x14B at random; Jeff
		// lands right on top of him, his centre within ~50 of the man's, so the side / back split is decided by a few units)
		struct FTop
		{
			const TCHAR* Name; const TCHAR* Diver; const TCHAR* Victim; int32 VX, VZ, VMot, VOff;
			int32 Move, Fac, Reaction, Alt, RVar, HpGroup, Hp, Hits, LX, LZ;
		};
		const FTop Tops[] = {
			{ TEXT("jeff top dive, dazed on the floor at (-1800, -4200)"), Jeff, Eddie, -1800, -4200, 3, 12, 0xDE4, 0xE20, 0x186, 0x17C, 1, 0, 10, 2, -1539, -4362 },
			{ TEXT("jeff top dive, lying at (-1800, -4400)"), Jeff, Eddie, -1800, -4400, 0, -1, 0xDE4, 0xE29, 0x1AE, 0x1AE, 0, 3, 3, 1, -1347, -4620 },
			{ TEXT("eddie top dive, dazed at (-1800, -4200)"), Eddie, Jeff, -1800, -4200, 3, 9, 0xDE2, 0xE12, 0x187, 0x187, 1, 0, 6, 2, -1322, -4528 },
			{ TEXT("eddie top dive, lying at (-1800, -4400)"), Eddie, Jeff, -1800, -4400, 0, -1, 0xDE2, 0xE2A, 0x1AE, 0x1AE, 0, 3, 6, 1, -1322, -4656 },
			{ TEXT("eddie top dive, dazed at (-4300, -1800) (the other side)"), Eddie, Jeff, -4300, -1800, 3, 9, 0xDE2, 0x5D3, 0x14B, 0x14A, 0, 0, 6, 2, -4592, -1391 },
			// exact (write-trace) captures: RE/dumps/grab_capture/dive1 (RE/grab_contact_findings.md §5); hp not traced (-1)
			{ TEXT("eddie top dive (traced), dazed at (-1800, -4200)"), Eddie, Jeff, -1800, -4200, 3, 30, 0xDE2, 0xE15, 0x17C, 0x17C, 0, 0, -1, 2, -1454, -4401 },
			{ TEXT("eddie top dive (traced), lying at (-1800, -4400)"), Eddie, Jeff, -1800, -4400, 0, -1, 0xDE2, 0xE2B, 0x1AE, 0x1AE, 0, 3, -1, 1, -1329, -4658 },
			{ TEXT("eddie top dive (traced), dazed at (-4300, -1800)"), Eddie, Jeff, -4300, -1800, 3, 30, 0xDE2, 0x5CA, 0x186, 0x186, 1, 0, -1, 2, -4654, -1383 },
		};
		for (const FTop& Tp : Tops)
		{
			FRopeDiveCase C;
			C.Diver = Tp.Diver; C.Victim = Tp.Victim; C.Kind = 4; C.VX = Tp.VX; C.VZ = Tp.VZ; C.VMotion = Tp.VMot; C.VOff = Tp.VOff; C.ForceFac = Tp.Fac;
			const FRopeDiveResult R = RunRopeDive(C, bLog);
			const double Off = FVector2D(R.V112X - Tp.LX, R.V112Z - Tp.LZ).Size();
			const int32 DFac = FMath::Abs(((R.RuleFac - Tp.Fac + 0x800) & 0xFFF) - 0x800);
			const bool bVarOk = R.ReactionVar == ((R.Reaction == 0x186 || R.Reaction == 0x187) ? 1 : 0);   // dive flag 0x80000: 0x186 / 0x187 var 1
			// the landing anchor (variant 112) within 20 (Jeff's and Eddie's alike since the root height keys of the dives play
			// unscaled, 51 1A: Eddie's flight used to last a frame (~100) longer)
			Check(R.Move == Tp.Move && DFac <= 0x40 && (R.Reaction == Tp.Reaction || R.Reaction == Tp.Alt) && bVarOk && (Tp.Hp < 0 || R.VictimHpLost[Tp.HpGroup] == Tp.Hp)
				&& R.Hits == Tp.Hits && R.V112Y == 0 && Off <= 20.0 && R.LandLoc == 1 && R.LandY == 0 && R.DiverHpLost == 0,
				FString::Printf(TEXT("top-rope dive to the outside like the recomp: %s (recomp %x fac %03x, %x v%d hp[%d] -%d, %d hits, lands (%d %d); port off by %.0f): %s, hits %d, v112 at (%d %d y %d), his phase %d, the start chose facing %03x, bearing %03x A (%.0f %.0f) V (%.0f %.0f), hp lost in all %d"),
					Tp.Name, Tp.Move, Tp.Fac, Tp.Reaction, Tp.RVar, Tp.HpGroup, Tp.Hp, Tp.Hits, Tp.LX, Tp.LZ, Off, *RopeDiveText(R), R.Hits, R.V112X, R.V112Z, R.V112Y,
					R.VOffAtStart, R.RuleFac, R.HitAngle, R.HitA.X, R.HitA.Z, R.HitV.X, R.HitV.Z, R.VictimHpTotal));
		}

		// ---- every wrestler, the real input path: Triangle / Square / Cross at the ropes -> MS[53] (Rock / Angle 0xE74
		// baseball slide stays in the ring, the others go over / through to the floor); Triangle at the ropes (0x3D), Cross
		// early -> MS[54] (0xEA6 / Jeff 0xEA7) to the floor
		const int32 Want53[5] = { 0xE74, 0xE75, 0xE74, 0xE79, 0xE76 };
		const int32 Want54[5] = { 0xEA6, 0xEA6, 0xEA6, 0xEA6, 0xEA7 };
		for (int32 w = 0; w < 5; ++w)
		{
			for (int32 Spring = 0; Spring < 2; ++Spring)
			{
				FRopeDiveCase C;
				C.Diver = Files[w];
				C.Victim = Files[w == 3 ? 4 : 3];
				C.Kind = Spring;
				if (Spring) C.SZ = -2100;
				C.VZ = -7000;
				const FRopeDiveResult R = RunRopeDive(C, false);
				const bool bInRing = !Spring && Want53[w] == 0xE74;
				Check(R.Move == (Spring ? Want54[w] : Want53[w]) && R.Reaction < 0 && R.FreeAfter >= 0
					&& (bInRing ? (R.LandLoc == 0 && R.LandY == SD2::MatY && R.MaxLocDuring == 0) : (R.LandLoc == 1 && R.LandY == 0)),
					FString::Printf(TEXT("%s %s through the pad (%s): %s"), Files[w], Spring ? TEXT("Triangle at the ropes + Cross: springboard")
						: TEXT("Triangle, Square, Cross at the ropes: rope dive"), bInRing ? TEXT("stays in the ring") : TEXT("lands on the floor"), *RopeDiveText(R)));
			}
		}

		// ---- the run aims at him (recomp: a man at (3000, -4200), the run from (0, 600) set facing 0xE99): the rope dive
		// goes his way and hits him from the side (0x186 v1)
		{
			FRopeDiveCase C;
			C.VX = 3000;
			const FRopeDiveResult R = RunRopeDive(C, false);
			Check(R.Move == 0xE76 && (uint32)((R.StartFac & 0xFFF) - 0xE60) < 0x70 && R.Reaction == 0x186 && R.ReactionVar == 1,
				FString::Printf(TEXT("the run aims at a man on the floor to the side (recomp facing 0xE99, 0x186 v1): %s"), *RopeDiveText(R)));
		}

		// ---- CPU: 0x1E (walk to his ropes, Triangle -> 0x3D, Cross -> springboard MS[54]; RE/dumps/ai_capture demos 1 / 4:
		// 0x1E -> 0x3D -> 0xEA6) and 0x1D (back off, run, Square near his rope -> 0x33, Cross within 800 -> MS[53]) with the
		// fighters, the man lying outside side 0
		for (uint8 Id : { 0x1E, 0x1D })
		{
			FMatch M;
			M.AFile = Eddie;
			M.BFile = Jeff;
			if (!M.Setup(700, 0))
			{
				Check(false, TEXT("AI rope run setup"));
				continue;
			}
			M.A.Everyone = { &M.A, &M.B };
			M.B.Everyone = { &M.A, &M.B };
			Stage(M.B, 500, -4000, 0x800, 0, 2000);
			Stage(M.A, 700, 0, FSD2Locomotion::AngleToward(700, 0, 500, -4000));
			M.Step();
			FSD2AiShared Sh;
			Sh.Referee = &M.Ref;
			Sh.Setup = FSD2AiMatchSetup::FromRules(FSD2MatchRules::Default(), 2);
			Sh.MatchTick = 100;
			FSD2CpuController CA;
			CA.Init(M.A, nullptr, 2);
			CA.SetShared(&Sh);
			uint16 Prev = 0;
			const int32 Want = M.A.Moveset[Id == 0x1E ? 54 : 53];
			int32 Run = -1, Lead = -1, Dive = -1, Land = -1;
			TArray<int32> Seen;
			for (int32 t = 0; t < 500 && Land < 0; ++t)
			{
				CA.BeginTick(0);
				CA.RunPreTriggers();
				CA.RunBehaviours();
				if (t == 0)
				{
					CA.Param = 1;                                    // Cross: the evaluator's 0x019D / 0x019E
					CA.ActionId = Id;
					CA.ActionSlot.Make(CA, Id);
				}
				else if (!CA.RunOverride() && !CA.RunAction())
				{
					CA.Evaluate();
				}
				const uint16 Pad = CA.EndTick();
				M.Step(Pad, Pad & ~Prev, 0, 0);
				Sh.EndFrame();
				Prev = Pad;
				if (Seen.Num() == 0 || Seen.Last() != M.A.Runner.Id) Seen.Add(M.A.Runner.Id);
				if (Run < 0 && M.A.Runner.Id == 0x32) Run = t;
				if (Lead < 0 && M.A.Runner.Id == (Id == 0x1E ? 0x3D : 0x33)) Lead = t;
				if (Dive < 0 && M.A.Runner.Id == Want) Dive = t;
				if (Dive >= 0 && Land < 0 && M.A.Runner.Id != Want) Land = t;
			}
			FString Seq;
			for (int32 S : Seen) Seq += FString::Printf(TEXT(" %x"), S);
			Check(Lead >= 0 && Dive > Lead && Land > Dive && M.A.Location == 1 && M.A.AnchorY == 0,
				FString::Printf(TEXT("AI ring 0x%X with the fighters: %s -> %s %x, lands on the floor (motions%s) | A %s"), Id,
					Id == 0x1E ? TEXT("walk to his ropes, Triangle (0x3D), Cross") : TEXT("run-up, Triangle, Square (0x33), Cross"),
					Id == 0x1E ? TEXT("springboard") : TEXT("rope dive"), Want, *Seq, *M.A.DebugString()));
		}
	}

	/** dives: Eddie's frog splash and Jeff's Swanton (finishers and Cross), a Rock dive; the cover after a frog splash
	 *  shares one anchor and facing (5C 05) wherever the touch happened; a man getting up during it */
	void TestDives()
	{
		FSD2MotionLibrary::Get().EnsureLoaded();

		// A: frog splash finisher on a man lying face up (facing 0x600, the diver's feet at his head end -> var 40):
		// recomp: pairs on the touch, 5C 05 eases the diver's anchor onto his over 4 frames, the pin loop has one anchor and
		// facing and the diver's pelvis 95 forward / 547 to the side of his (var 30 mirrors it: -547)
		{
			FDiveCase C;
			const FDiveResult R = RunDive(C);
			Check(R.Move == 0xDF8 && R.PairVar == 40 && R.bCoverAligned && R.AlignFrames >= 1 && R.AlignFrames <= 4
				&& FMath::Abs(R.Fwd - 95.0) <= 12.0 && FMath::Abs(R.Lat - 547.0) <= 12.0 && R.MaxCoverAboveMat < 900.0,
				FString::Printf(TEXT("dive A frog splash finisher -> cover 0x534 v40 aligned (recomp fwd 95 lat 547): %s"), *DiveText(R)));
			C.VictimFacing = 0xE00;
			const FDiveResult R2 = RunDive(C);
			Check(R2.PairVar == 30 && R2.bCoverAligned && FMath::Abs(R2.Fwd - 95.0) <= 12.0 && FMath::Abs(R2.Lat + 547.0) <= 12.0
				&& R2.MaxCoverAboveMat < 900.0,
				FString::Printf(TEXT("dive A2 frog splash finisher, man facing 0xE00 -> cover v30 aligned (recomp fwd 95 lat -547): %s"), *DiveText(R2)));
		}

		// B: finisher on a man whose stun runs out mid-dive: B0 0x800000 puts his get-up back down (stun 30), he is
		// covered (recomp: never rose, paired var 40)
		{
			FDiveCase C;
			C.StunAtDiveFrame = 1;
			C.StunAfter = 5;
			const FDiveResult R = RunDive(C);
			Check(R.PairVar == 40 && !R.bVictimRoseDuringDive && R.bCoverAligned && R.StunBeforeCover > 0,
				FString::Printf(TEXT("dive B frog splash finisher, his stun runs out: held down (no get-up), covered: %s"), *DiveText(R)));
		}

		// C: frog splash from Cross (no finisher tracker), the man's stun runs out during the dive at different times:
		// recomp: still low in his get-up (0x14 f2..4) -> covered (var 40); risen (0x14 f12) -> plain hit 0x295, the diver
		// flies on and lands (0x15); already up and away -> a miss, the diver lands, no damage to him. Whatever the
		// timing the diver never hangs in the air: any cover is aligned and on the mat, any miss lands
		{
			bool bAllSane = true, bSawCoverInGetUp = false, bSaw295 = false, bSawMiss = false;
			FString Bad;
			for (int32 Frame = 0; Frame <= 40; Frame += 2)
			{
				FDiveCase C;
				C.bFinisher = false;
				C.Slot48 = 0xDF8;
				C.StunAtDiveFrame = Frame;
				C.StunAfter = 1;
				const FDiveResult R = RunDive(C);
				const bool bCover = R.PairVar == 30 || R.PairVar == 40;
				const bool bSane = R.Move == 0xDF8 && R.DiverHpLost == 0
					&& (bCover ? (R.bCoverAligned && R.MaxCoverAboveMat < 900.0) : (R.bLanded && R.EndAnchorY == SD2::MatY));
				bAllSane &= bSane;
				if (!bSane) Bad += FString::Printf(TEXT(" [%d: %s]"), Frame, *DiveText(R));
				bSawCoverInGetUp |= bCover && R.VictimMotionAtPair == 0x14;
				bSaw295 |= R.Reaction == 0x295;
				bSawMiss |= !bCover && R.Reaction < 0 && R.bLanded;
				Info(FString::Printf(TEXT("dive C stun out at dive frame %d: %s"), Frame, *DiveText(R)));
			}
			Check(bAllSane && bSawCoverInGetUp && bSaw295,
				FString::Printf(TEXT("dive C frog splash (Cross) on a man getting up: covered while he is low in 0x14 (%d), hit 0x295 once risen (%d), a miss lands (%d); no hanging diver%s"),
					bSawCoverInGetUp, bSaw295, bSawMiss, *Bad));

			// Cm: he is moved 1500 / -1500 at the take-off (recomp: miss, the diver lands where he aimed, no damage)
			FDiveCase M;
			M.bFinisher = false;
			M.Slot48 = 0xDF8;
			M.VictimStun = 400;
			M.MoveAtDiveFrame = 14;
			M.MoveX = 1500;
			M.MoveZ = -1500;
			const FDiveResult R = RunDive(M);
			Check(R.PairVar < 0 && R.Reaction < 0 && R.bLanded && R.DiverHpLost == 0 && R.DiverStun == 0 && R.EndAnchorY == SD2::MatY
				&& FVector2D(R.LandAt.X + 1033.0, R.LandAt.Z + 1210.0).Size() < 400.0,
				FString::Printf(TEXT("dive Cm frog splash, the man moved away: a miss, lands near (-1033, -1210) like the recomp, no damage: %s"), *DiveText(R)));
		}

		// D: Jeff's Swanton (no cover variants): the finisher on a man lying face up -> a plain hit 0x1AE, Jeff lands
		// beyond him and gets up (recomp: lands (-776, -756), 0x16); Dm: the man moved before the homing frames -> it
		// follows him (51 12 at v0 f25, 50 12 at f32) and still lands on him
		{
			FDiveCase C;
			C.Diver = TEXT("JeffHardy");
			C.Victim = TEXT("EddieGuerrero");
			const FDiveResult R = RunDive(C);
			Check(R.Move == 0xDF7 && R.PairVar < 0 && R.Reaction == 0x1AE && R.bLanded && R.DiverHpLost == 0 && R.EndAnchorY == SD2::MatY,
				FString::Printf(TEXT("dive D Swanton finisher on a lying man: hit 0x1AE, lands, gets up: %s"), *DiveText(R)));
			C.MoveAtDiveFrame = 20;
			C.MoveX = 1500;
			C.MoveZ = -1500;
			const FDiveResult Rm = RunDive(C);
			Check(Rm.Reaction == 0x1AE && Rm.bLanded && FVector2D(Rm.LandAt.X - 500.0, Rm.LandAt.Z + 2500.0).Size() < 900.0,
				FString::Printf(TEXT("dive Dm Swanton, the man moved before the homing: follows him and hits (recomp lands (92, -2542)): %s"), *DiveText(Rm)));
		}

		// E: Jeff's crossbody 0xDB5 (Cross + Right) on a man standing dazed facing him: the recomp's diver was already lower
		// than him at the touch, so no var 50 pair: a plain hit 0x19A, the diver lands short
		{
			FDiveCase C;
			C.Diver = TEXT("JeffHardy");
			C.Victim = TEXT("EddieGuerrero");
			C.bFinisher = false;
			C.Stick = SD2Pad::Right;
			C.VictimMotion = 3;
			C.VictimFacing = 0x200;
			const FDiveResult R = RunDive(C);
			Check(R.Move == 0xDB5 && R.PairVar < 0 && R.Reaction == 0x19A && R.bLanded && R.DiverHpLost == 0,
				FString::Printf(TEXT("dive E crossbody 0xDB5 on a standing man: plain hit 0x19A, lands: %s"), *DiveText(R)));
		}

		// F: The Rock's Cross + Down dive (0xDDE, no pairing variants) on Austin lying: a plain hit, lands, gets up, no damage
		{
			FDiveCase C;
			C.Diver = TEXT("TheRock");
			C.Victim = TEXT("StoneCold");
			C.bFinisher = false;
			C.Stick = SD2Pad::Down;
			const FDiveResult R = RunDive(C);
			Check(R.Move == 0xDDE && R.PairVar < 0 && R.Reaction == 0x1AE && R.bLanded && R.DiverHpLost == 0 && R.EndAnchorY == SD2::MatY,
				FString::Printf(TEXT("dive F Rock 0xDDE on Austin lying: hit 0x1AE, lands on the mat: %s"), *DiveText(R)));
		}
	}

	// ---- grab contacts (RE/grab_contact_findings.md) ---------------------------------------------------------------

	/** one captured grab attempt: the attacker idle at (AX, AZ) facing AFac (Kind 0 standing grab, 2 ground grab: Circle
	 *  + Dir; Kind 1 running grab: Triangle, Circle once the anchors are RunAt apart), the man at (VX, VZ) facing VFac in
	 *  VMot (-1 his idle) at frame VFrame (-1 any) on the tick before the grab motion's frame 1 */
	struct FGrabCase
	{
		const TCHAR* Name = TEXT("");
		const TCHAR* AFile = TEXT("TheRock");
		const TCHAR* VFile = TEXT("StoneCold");
		int32 Kind = 0;
		int32 AX = 0, AZ = 0, AFac = 0, VX = 0, VZ = 0, VFac = 0x400, VMot = -1, VFrame = -1;
		uint16 Dir = 0;
		int32 RunAt = 0;
		int32 Result = -1, Frame = -1;   // the capture: the attacker's motion after the contact (-1 a miss), the grab frame
	};

	struct FGrabResult
	{
		int32 Result = -1, Frame = -1, GrabMotion = -1, VResult = -1;
		int32 StartX = 0, StartZ = 0, StartFac = 0, VFrameAtStart = -1;
		FString Log;
	};

	FGrabResult RunGrab(const FGrabCase& C, bool bLog)
	{
		FGrabResult R;
		FMatch M;
		M.AFile = C.AFile;
		M.BFile = C.VFile;
		if (!M.Setup(0, 3000))
		{
			R.Log = TEXT("setup failed");
			return R;
		}
		M.A.Init(C.AX, C.AZ, C.AFac);
		M.B.Init(C.VX, C.VZ, C.VFac);
		const int32 VStun = C.VMot == 3 ? 400 : (C.VMot == 0 || C.VMot == 1) ? 600 : 0;
		Stage(M.B, C.VX, C.VZ, C.VFac, C.VMot, VStun);
		if (C.VMot < 0)
		{
			M.B.PlayMotion(M.B.IdleMotion());
		}
		Stage(M.A, C.AX, C.AZ, C.AFac);
		const int32 Want = C.Kind == 1 ? 0x35 : C.Kind == 2 ? 0xDD : 0xDC;
		bool bPressed = false;
		int32 LastFrame = -1;
		for (int32 t = 0; t < 160; ++t)
		{
			uint16 Pad = 0;
			if (!bPressed && (C.VFrame < 0 || M.B.Runner.Frame == C.VFrame || t > 100))
			{
				bPressed = true;
				R.VFrameAtStart = M.B.Runner.Frame;
				if (C.Kind == 1)
				{
					// the running grapple from the capture's last run frame (anchor (AX, AZ) = the run pelvis): Circle in the
					// run handler latches the direction, rebases and starts 0x35 (HandleRunInput)
					M.A.GrabDir = C.Dir ? (FSD2Locomotion::PadDirection(C.Dir) >> 1) + 1 : 0;
					M.A.PlayMotion(0x35);
					M.A.Loco.X = C.AX;
					M.A.Loco.Z = C.AZ;
					M.A.State = ESD2FighterState::Action;
				}
				else
				{
					Pad = SD2Pad::Circle | C.Dir;
				}
			}
			M.Step(Pad, Pad);
			if (bLog)
			{
				R.Log += FString::Printf(TEXT("\n   t%d A %x/%d f%d (%d %d) fac %03x %s | B %x f%d (%d %d) fac %03x"), t, M.A.Runner.Id, M.A.Runner.Var,
					M.A.Runner.Frame, M.A.Loco.X, M.A.Loco.Z, M.A.Loco.Facing & 0xFFF, *M.A.DebugString(), M.B.Runner.Id, M.B.Runner.Frame,
					M.B.Loco.X, M.B.Loco.Z, M.B.Loco.Facing & 0xFFF);
			}
			if (bLog && M.A.Runner.Id == Want && M.A.Runner.Frame >= 6 && M.A.Runner.Frame <= 8)
			{
				TArray<FSD2Sphere> Body, Grab;
				M.B.BuildBodySpheres(Body);
				M.A.BuildGrabSpheres(C.Kind == 1 ? 3 : C.Kind == 2 ? 2 : 1, Grab);
				for (const FSD2Sphere& S : Body) R.Log += FString::Printf(TEXT("\n      hurt p%d r%.0f (%.0f %.0f %.0f)"), S.Part, S.Radius, S.Center.X, S.Center.Y, S.Center.Z);
				for (const FSD2Sphere& S : Grab) R.Log += FString::Printf(TEXT("\n      grab r%.0f (%.0f %.0f %.0f)"), S.Radius, S.Center.X, S.Center.Y, S.Center.Z);
			}
			if (M.A.Runner.Id == Want)
			{
				if (R.GrabMotion < 0)
				{
					R.GrabMotion = Want;
					R.StartX = M.A.Loco.X;
					R.StartZ = M.A.Loco.Z;
					R.StartFac = M.A.Loco.Facing & 0xFFF;
				}
				LastFrame = M.A.Runner.Frame;
				continue;
			}
			if (R.GrabMotion >= 0)
			{
				if (M.A.State == ESD2FighterState::Paired || M.B.State == ESD2FighterState::Paired)
				{
					R.Result = M.A.Runner.Id;
					R.VResult = M.B.Runner.Id;
					R.Frame = LastFrame + 1;                           // the frame the reach was on when it touched
				}
				break;
			}
		}
		return R;
	}

	void TestGrabContacts(bool bLog)
	{
		FSD2MotionLibrary::Get().EnsureLoaded();
		static const FGrabCase Cases[] =
		{
			{ TEXT("rock/austin st_0_900"), TEXT("TheRock"), TEXT("StoneCold"), 0, -922, 0, 0xC00, 22, 0, 0x400, -1, 12, 0, 0, 0x320, 6 },
			{ TEXT("rock/austin st_0_1200"), TEXT("TheRock"), TEXT("StoneCold"), 0, -1200, 0, 0xC00, 0, 0, 0x400, -1, 32, 0, 0, 0x320, 6 },
			{ TEXT("rock/austin st_0_1400"), TEXT("TheRock"), TEXT("StoneCold"), 0, -1400, 0, 0xC00, 0, 0, 0x400, -1, 33, 0, 0, 0x320, 6 },
			{ TEXT("rock/austin st_800_1000"), TEXT("TheRock"), TEXT("StoneCold"), 0, 1000, 0, 0x400, 0, 0, 0x400, -1, 12, 0, 0, 0x320, 6 },
			{ TEXT("rock/austin st_0_1500"), TEXT("TheRock"), TEXT("StoneCold"), 0, -1500, 0, 0xC00, 0, 0, 0x400, -1, 12, 0, 0, 0x320, 6 },
			{ TEXT("rock/austin st_0_1600"), TEXT("TheRock"), TEXT("StoneCold"), 0, -1600, 0, 0xC00, 0, 0, 0x400, -1, 34, 0, 0, 0x320, 6 },
			{ TEXT("rock/austin st_0_1700"), TEXT("TheRock"), TEXT("StoneCold"), 0, -1700, 0, 0xC00, 0, 0, 0x400, -1, 34, 0, 0, -1, -1 },
			{ TEXT("rock/austin st_0_1800"), TEXT("TheRock"), TEXT("StoneCold"), 0, -1800, 0, 0xC00, 0, 0, 0x400, -1, 34, 0, 0, -1, -1 },
			{ TEXT("rock/austin st_800_1300"), TEXT("TheRock"), TEXT("StoneCold"), 0, 1300, 0, 0x400, 0, 0, 0x400, -1, 12, 0, 0, -1, -1 },
			{ TEXT("rock/austin st_800_1500"), TEXT("TheRock"), TEXT("StoneCold"), 0, 1500, 0, 0x400, 0, 0, 0x400, -1, 34, 0, 0, -1, -1 },
			{ TEXT("rock/austin st_800_1700"), TEXT("TheRock"), TEXT("StoneCold"), 0, 1700, 0, 0x400, 0, 0, 0x400, -1, 13, 0, 0, -1, -1 },
			{ TEXT("rock/austin st_400_1300"), TEXT("TheRock"), TEXT("StoneCold"), 0, 0, 1300, 0x000, 0, 0, 0x400, -1, 33, 0, 0, 0x320, 6 },
			{ TEXT("rock/austin st_400_1500"), TEXT("TheRock"), TEXT("StoneCold"), 0, 0, 1500, 0x000, 0, 0, 0x400, -1, 33, 0, 0, 0x320, 6 },
			{ TEXT("rock/austin st_400_1700"), TEXT("TheRock"), TEXT("StoneCold"), 0, 0, 1700, 0x000, 0, 0, 0x400, -1, 34, 0, 0, -1, -1 },
			{ TEXT("rock/austin st_c00_1500"), TEXT("TheRock"), TEXT("StoneCold"), 0, 0, -1500, 0x800, 0, 0, 0x400, -1, 34, 0, 0, 0x320, 6 },
			{ TEXT("rock/austin st_0_1000_up"), TEXT("TheRock"), TEXT("StoneCold"), 0, -1000, 0, 0xC00, 14, 3, 0x400, -1, 12, SD2Pad::Up, 0, 0x1475, 6 },
			{ TEXT("rock/austin fa_0_1400"), TEXT("TheRock"), TEXT("StoneCold"), 0, -1400, 0, 0xD00, 0, 0, 0x400, -1, 33, 0, 0, 0x320, 6 },
			{ TEXT("rock/austin st_800_1300"), TEXT("TheRock"), TEXT("StoneCold"), 0, 1300, 0, 0x400, 0, 0, 0x400, -1, 15, 0, 0, -1, -1 },
			{ TEXT("rock/austin st_800_1200"), TEXT("TheRock"), TEXT("StoneCold"), 0, 1200, 0, 0x400, 0, 0, 0x400, -1, 12, 0, 0, 0x320, 6 },
			{ TEXT("rock/austin st_800_1100"), TEXT("TheRock"), TEXT("StoneCold"), 0, 1100, 0, 0x400, 0, 0, 0x400, -1, 13, 0, 0, 0x320, 6 },
			{ TEXT("rock/austin st_400_1700"), TEXT("TheRock"), TEXT("StoneCold"), 0, 0, 1700, 0x000, 0, 0, 0x400, -1, 13, 0, 0, -1, -1 },
			{ TEXT("rock/austin st_0_1650"), TEXT("TheRock"), TEXT("StoneCold"), 0, -1650, 0, 0xC00, 0, 0, 0x400, -1, 34, 0, 0, 0x320, 7 },
			{ TEXT("rock/austin st_400_1600"), TEXT("TheRock"), TEXT("StoneCold"), 0, 0, 1600, 0x000, 0, 0, 0x400, -1, 13, 0, 0, -1, -1 },
			{ TEXT("rock/austin gu_0_600"), TEXT("TheRock"), TEXT("StoneCold"), 2, 789, -151, 0x3EC, -200, 168, 0x400, 0, 11, 0, 0, 0x3E9, 3 },
			{ TEXT("rock/austin gu_0_900"), TEXT("TheRock"), TEXT("StoneCold"), 2, 1002, 8, 0x3EC, -113, 18, 0x400, 0, 12, 0, 0, 0x3E9, 3 },
			{ TEXT("rock/austin gu_0_1100"), TEXT("TheRock"), TEXT("StoneCold"), 2, 1106, 26, 0x3EC, -17, 6, 0x400, 0, 12, 0, 0, 0x3E9, 3 },
			{ TEXT("rock/austin gu_0_1300"), TEXT("TheRock"), TEXT("StoneCold"), 2, 1289, 38, 0x3EC, 0, 0, 0x400, 0, 11, 0, 0, 0x3E9, 3 },
			{ TEXT("rock/austin gu_800_600"), TEXT("TheRock"), TEXT("StoneCold"), 2, -803, 19, 0xBEC, 194, -36, 0x400, 0, 12, 0, 0, 0x44D, 3 },
			{ TEXT("rock/austin gu_800_900"), TEXT("TheRock"), TEXT("StoneCold"), 2, -960, -22, 0xBEC, 51, -4, 0x400, 0, 11, 0, 0, 0x44D, 3 },
			{ TEXT("rock/austin gu_800_1100"), TEXT("TheRock"), TEXT("StoneCold"), 2, -1109, -32, 0xBEC, 0, 0, 0x400, 0, 10, 0, 0, 0x44D, 3 },
			{ TEXT("rock/austin gu_800_1300"), TEXT("TheRock"), TEXT("StoneCold"), 2, -1309, -38, 0xBEC, 0, 0, 0x400, 0, 11, 0, 0, 0x44D, 3 },
			{ TEXT("rock/austin gu_400_700"), TEXT("TheRock"), TEXT("StoneCold"), 2, 9, -731, 0x7EC, 1, 32, 0x400, 0, 10, 0, 0, 0x44D, 3 },
			{ TEXT("rock/austin gu_400_1000"), TEXT("TheRock"), TEXT("StoneCold"), 2, 19, -999, 0x7EC, 0, 0, 0x400, 0, 9, 0, 0, 0x44D, 3 },
			{ TEXT("rock/austin gu_c00_1000"), TEXT("TheRock"), TEXT("StoneCold"), 2, -39, 999, 0xFEC, 0, 0, 0x400, 0, 11, 0, 0, 0x44D, 3 },
			{ TEXT("rock/austin gd_0_900"), TEXT("TheRock"), TEXT("StoneCold"), 2, -1034, -15, 0xC08, 135, 26, 0x400, 1, 11, 0, 0, 0x41B, 3 },
			{ TEXT("rock/austin gd_800_900"), TEXT("TheRock"), TEXT("StoneCold"), 2, 919, -23, 0x408, -20, 12, 0x400, 1, 12, 0, 0, 0x47F, 3 },
			{ TEXT("rock/austin gd_400_900"), TEXT("TheRock"), TEXT("StoneCold"), 2, 11, 899, 0x008, 0, 0, 0x400, 1, 12, 0, 0, 0x47F, 3 },
			{ TEXT("rock/austin gu_0_900_up"), TEXT("TheRock"), TEXT("StoneCold"), 2, 1001, 2, 0x3EC, -112, 24, 0x400, 0, 11, SD2Pad::Up, 0, 0x1746, 3 },
			{ TEXT("rock/austin gu_800_900_left"), TEXT("TheRock"), TEXT("StoneCold"), 2, -960, -24, 0xBEC, 51, -2, 0x400, 0, 11, SD2Pad::Left, 0, 0x17D6, 3 },
			{ TEXT("rock/austin dz_0_1500"), TEXT("TheRock"), TEXT("StoneCold"), 0, -1500, 0, 0xC00, 0, 0, 0x400, 3, 36, 0, 0, 0x320, 6 },
			{ TEXT("rock/austin dz_800_1200"), TEXT("TheRock"), TEXT("StoneCold"), 0, 1200, 0, 0x400, 0, 0, 0x400, 3, 35, 0, 0, 0x320, 6 },
			{ TEXT("rock/austin rn_1500_3500"), TEXT("TheRock"), TEXT("StoneCold"), 1, -1498, 0, 0xC00, 0, 0, 0x400, -1, 22, 0, 1500, 0x15AE, 3 },
			{ TEXT("rock/austin rn_1200_3500"), TEXT("TheRock"), TEXT("StoneCold"), 1, -1180, 0, 0xC00, 0, 0, 0x400, -1, 22, 0, 1200, 0x15AE, 2 },
			{ TEXT("rock/austin rn_2000_3500"), TEXT("TheRock"), TEXT("StoneCold"), 1, -1974, 0, 0xC00, 0, 0, 0x400, -1, 20, 0, 2000, -1, -1 },
			{ TEXT("rock/austin rn_1800_3500"), TEXT("TheRock"), TEXT("StoneCold"), 1, -1498, 0, 0xC00, 0, 0, 0x400, -1, 21, 0, 1800, 0x15AE, 3 },
			{ TEXT("rock/austin rn_1000_3500"), TEXT("TheRock"), TEXT("StoneCold"), 1, -862, 0, 0xC00, 0, 0, 0x400, -1, 26, 0, 1000, 0x15AE, 2 },
			{ TEXT("rock/austin gu_0_1500"), TEXT("TheRock"), TEXT("StoneCold"), 2, 1489, 44, 0x3EC, 0, 0, 0x400, 0, 10, 0, 0, 0x3E9, 3 },
			{ TEXT("rock/austin gu_0_1700"), TEXT("TheRock"), TEXT("StoneCold"), 2, 1689, 50, 0x3EC, 0, 0, 0x400, 0, 10, 0, 0, 0x3E9, 3 },
			{ TEXT("rock/austin gu_0_1900"), TEXT("TheRock"), TEXT("StoneCold"), 2, 1889, 56, 0x3EC, 0, 0, 0x400, 0, 10, 0, 0, 0x3E9, 3 },
			{ TEXT("rock/austin gu_800_1500"), TEXT("TheRock"), TEXT("StoneCold"), 2, -1509, -44, 0xBEC, 0, 0, 0x400, 0, 12, 0, 0, 0x44D, 3 },
			{ TEXT("rock/austin gu_800_1700"), TEXT("TheRock"), TEXT("StoneCold"), 2, -1709, -50, 0xBEC, 0, 0, 0x400, 0, 10, 0, 0, 0x44D, 3 },
			{ TEXT("rock/austin gu_400_1200"), TEXT("TheRock"), TEXT("StoneCold"), 2, 25, -1199, 0x7EC, 0, 0, 0x400, 0, 10, 0, 0, 0x44D, 3 },
			{ TEXT("rock/austin gu_400_1400"), TEXT("TheRock"), TEXT("StoneCold"), 2, 31, -1399, 0x7EC, 0, 0, 0x400, 0, 12, 0, 0, 0x44D, 3 },
			{ TEXT("rock/austin gu_c00_1300"), TEXT("TheRock"), TEXT("StoneCold"), 2, -48, 1299, 0xFEC, 0, 0, 0x400, 0, 11, 0, 0, 0x44D, 3 },
			{ TEXT("rock/austin gd_0_1500"), TEXT("TheRock"), TEXT("StoneCold"), 2, -1499, 19, 0xC08, 0, 0, 0x400, 1, 12, 0, 0, 0x41B, 3 },
			{ TEXT("rock/austin gd_800_1500"), TEXT("TheRock"), TEXT("StoneCold"), 2, 1499, -19, 0x408, 0, 0, 0x400, 1, 11, 0, 0, 0x47F, 3 },
			{ TEXT("rock/austin gd_400_1300"), TEXT("TheRock"), TEXT("StoneCold"), 2, 16, 1299, 0x008, 0, 0, 0x400, 1, 13, 0, 0, 0x47F, 3 },
			{ TEXT("rock/austin st_800_1000_up"), TEXT("TheRock"), TEXT("StoneCold"), 0, 1000, 0, 0x400, 0, 0, 0x400, -1, 15, SD2Pad::Up, 0, 0x1518, 6 },
			{ TEXT("rock/austin st_400_1300_left"), TEXT("TheRock"), TEXT("StoneCold"), 0, 0, 1300, 0x000, 0, 0, 0x400, -1, 14, SD2Pad::Left, 0, 0x14B4, 6 },
			{ TEXT("rock/austin dz_400_1600"), TEXT("TheRock"), TEXT("StoneCold"), 0, 0, 1600, 0x000, 0, 0, 0x400, 3, 36, 0, 0, -1, -1 },
			{ TEXT("rock/austin dz_800_1300"), TEXT("TheRock"), TEXT("StoneCold"), 0, 1300, 0, 0x400, 0, 0, 0x400, 3, 36, 0, 0, 0x320, 6 },
			{ TEXT("rock/austin dz_0_1650"), TEXT("TheRock"), TEXT("StoneCold"), 0, -1650, 0, 0xC00, 0, 0, 0x400, 3, 36, 0, 0, -1, -1 },
			{ TEXT("eddie/jeff st_0_1400"), TEXT("EddieGuerrero"), TEXT("JeffHardy"), 0, -1400, 0, 0xC00, 0, 0, 0x400, -1, 35, 0, 0, 0x320, 6 },
			{ TEXT("eddie/jeff st_0_1500"), TEXT("EddieGuerrero"), TEXT("JeffHardy"), 0, -1500, 0, 0xC00, 0, 0, 0x400, -1, 16, 0, 0, 0x320, 6 },
			{ TEXT("eddie/jeff st_0_1600"), TEXT("EddieGuerrero"), TEXT("JeffHardy"), 0, -1600, 0, 0xC00, 0, 0, 0x400, -1, 35, 0, 0, 0x320, 6 },
			{ TEXT("eddie/jeff st_0_1700"), TEXT("EddieGuerrero"), TEXT("JeffHardy"), 0, -1700, 0, 0xC00, 0, 0, 0x400, -1, 35, 0, 0, -1, -1 },
			{ TEXT("eddie/jeff st_800_1100"), TEXT("EddieGuerrero"), TEXT("JeffHardy"), 0, 1100, 0, 0x400, 0, 0, 0x400, -1, 13, 0, 0, 0x320, 6 },
			{ TEXT("eddie/jeff st_800_1300"), TEXT("EddieGuerrero"), TEXT("JeffHardy"), 0, 1300, 0, 0x400, 0, 0, 0x400, -1, 15, 0, 0, -1, -1 },
			{ TEXT("eddie/jeff st_400_1500"), TEXT("EddieGuerrero"), TEXT("JeffHardy"), 0, 0, 1500, 0x000, 0, 0, 0x400, -1, 35, 0, 0, 0x320, 6 },
			{ TEXT("eddie/jeff st_400_1700"), TEXT("EddieGuerrero"), TEXT("JeffHardy"), 0, 0, 1700, 0x000, 0, 0, 0x400, -1, 35, 0, 0, -1, -1 },
			{ TEXT("eddie/jeff dz_800_1200"), TEXT("EddieGuerrero"), TEXT("JeffHardy"), 0, 1200, 0, 0x400, 0, 0, 0x400, 3, 34, 0, 0, 0x320, 6 },
			{ TEXT("eddie/jeff dz_400_1500"), TEXT("EddieGuerrero"), TEXT("JeffHardy"), 0, 0, 1500, 0x000, 0, 0, 0x400, 3, 36, 0, 0, 0x320, 6 },
			{ TEXT("eddie/jeff gu_0_1500"), TEXT("EddieGuerrero"), TEXT("JeffHardy"), 2, 1489, 46, 0x3EC, 0, 0, 0x400, 0, 12, 0, 0, 0x3E9, 3 },
			{ TEXT("eddie/jeff gu_0_2100"), TEXT("EddieGuerrero"), TEXT("JeffHardy"), 2, 2088, 65, 0x3EC, 0, 0, 0x400, 0, 13, 0, 0, 0x3E9, 8 },
			{ TEXT("eddie/jeff gu_800_1500"), TEXT("EddieGuerrero"), TEXT("JeffHardy"), 2, -1509, -46, 0xBEC, 0, 0, 0x400, 0, 11, 0, 0, 0x44D, 3 },
			{ TEXT("eddie/jeff gu_400_1200"), TEXT("EddieGuerrero"), TEXT("JeffHardy"), 2, 28, -1199, 0x7EC, 0, 0, 0x400, 0, 14, 0, 0, 0x44D, 3 },
			{ TEXT("eddie/jeff gd_0_1000"), TEXT("EddieGuerrero"), TEXT("JeffHardy"), 2, -1077, 12, 0xC09, 78, 1, 0x400, 1, 10, 0, 0, 0x41B, 3 },
			{ TEXT("eddie/jeff gd_800_1300"), TEXT("EddieGuerrero"), TEXT("JeffHardy"), 2, 1299, -17, 0x409, 0, 0, 0x400, 1, 16, 0, 0, 0x47F, 3 },
			{ TEXT("eddie/jeff rn_1200_3500"), TEXT("EddieGuerrero"), TEXT("JeffHardy"), 1, -1028, 0, 0xC00, 0, 0, 0x400, -1, 24, 0, 1200, 0x15B5, 2 },
			{ TEXT("eddie/jeff rn_1500_3500"), TEXT("EddieGuerrero"), TEXT("JeffHardy"), 1, -1187, 0, 0xC00, 0, 0, 0x400, -1, 23, 0, 1500, 0x15B5, 2 },
			{ TEXT("eddie/jeff st_0_1000_up"), TEXT("EddieGuerrero"), TEXT("JeffHardy"), 0, -1000, 0, 0xC00, 0, 0, 0x400, -1, 13, SD2Pad::Up, 0, 0x145B, 6 },
		};
		for (const FGrabCase& C : Cases)
		{
			const FGrabResult R = RunGrab(C, bLog);
			Check(R.Result == C.Result && R.Frame == C.Frame,
				FString::Printf(TEXT("grab like the recomp: %s (recomp %x at f%d): port %x (him %x) at %x f%d, start (%d %d) fac %03x, his frame %d%s"),
					C.Name, C.Result, C.Frame, R.Result, R.VResult, R.GrabMotion, R.Frame, R.StartX, R.StartZ, R.StartFac, R.VFrameAtStart, *R.Log));
		}
	}

	/** the CASKET match (rule C8, RE/casket_match_findings.md, ground truth: recomp captures RE/tools/casket_capture):
	 *  the casket's spot / apron push-out, getting in (run into its side 0x673 / end 0x677, a standing hit reaction
	 *  near it), lying in it until the stun runs out (0x672 -> 0x676 -> 0x16), hits on him (0x674, or 0x675 by health:
	 *  the lid closes, he is hidden, the match is decided as a KO), the rules (no falls / count-out), the casket as a
	 *  weapon, and the CPU (hits the man in it, never pins, a CPU vs CPU match ends with the lid) */
#include "SD2/Tests/SD2DecisionTests.inl"
#include "SD2/Tests/SD2LadderTests.inl"
#include "SD2/Tests/SD2TlcTests.inl"
#include "SD2/Tests/SD2TableTests.inl"
#include "SD2/Tests/SD2IQuitTests.inl"
#include "SD2/Tests/SD2IronManTests.inl"
#include "SD2/Tests/SD2RunInTests.inl"
#include "SD2/Tests/SD2EntranceTests.inl"
#include "SD2/Tests/SD2MatchEndTests.inl"
#include "SD2/Tests/SD2PadTests.inl"
#include "SD2/Tests/SD2TournamentTests.inl"
#include "SD2/Tests/SD2SeasonTests.inl"
#include "SD2/Tests/SD2PpvTests.inl"
#include "SD2/Tests/SD2OurSeasonTests.inl"
#include "SD2/Tests/SD2FaultsTests.inl"
#include "SD2/Tests/SD2StoryTests.inl"
#include "SD2/Tests/SD2RumbleTests.inl"
#include "SD2/Tests/SD2CrowdSignsTests.inl"
#include "SD2/Tests/SD2HudTests.inl"
#include "SD2/Tests/SD2PauseTests.inl"
#include "SD2/Tests/SD2OptionsTests.inl"
#include "SD2/Tests/SD2SaveTests.inl"
#include "SD2/Tests/SD2TeamTests.inl"
#include "SD2/Tests/SD2CageTests.inl"
#include "SD2/Tests/SD2RefereeTests.inl"
#include "SD2/Tests/SD2HardcoreTests.inl"
#include "SD2/Tests/SD2BackstageAiTests.inl"
#include "SD2/Tests/SD2BackstageExitTests.inl"
#include "SD2/Tests/SD2BackstageTests.inl"

	void TestCasketMatch()
	{
		FMatch M;
		static FSD2MatchRules CasketRules;
		CasketRules.Falls = ESD2FallRule::None;
		CasketRules.bKnockOuts = false;
		CasketRules.bRopeBreaks = false;
		CasketRules.bRingOutCount = false;
		CasketRules.bSubmissions = false;
		CasketRules.bCasket = true;
		FSD2Casket Casket;
		auto Reset = [&](int32 CX, int32 CZ, int32 CF)
		{
			M.Setup(-400, 400);
			M.RefRules = &CasketRules;
			M.A.Rules = &CasketRules;
			M.B.Rules = &CasketRules;
			M.A.Everyone = { &M.A, &M.B };
			M.B.Everyone = { &M.A, &M.B };
			Casket = FSD2Casket();
			Casket.Slot = 0;
			Casket.Place(CX, CZ, CF);
			M.Props.Insert(&Casket, 0);
		};
		auto Far = [&](FSD2Fighter& F) { Stage(F, -5000, -4200, 0); };

		// ---- the spot: (-3289, 2520) facing 0 (the capture's load spot) is pushed out of the apron box to x -4200
		{
			Reset(-3289, 2520, 0);
			Far(M.A);
			Stage(M.B, 5000, -4200, 0);
			for (int32 t = 0; t < 3; ++t) M.Step();
			Check(Casket.X == -4200 && Casket.Z == 2520 && Casket.GetState() == ESD2PropState::Resting && Casket.IsPickable(),
				FString::Printf(TEXT("casket: load spot (-3289, 2520) -> pushed out of the apron to (%d, %d) (recomp: -4200, 2520), resting %d"),
					Casket.X, Casket.Z, (int32)Casket.GetState()));
			Check(FSD2AiMatchSetup::FromRules(CasketRules, 2).bCasket && M.A.MatchRules().Falls == ESD2FallRule::None && M.A.MatchRules().bCasket,
				TEXT("casket: rule C8 reaches the fighters and the AI, no falls"));
		}

		// ---- own run into its long side: 0x673 (+55 stun), he takes its transform; 0x672; the stun runs out: 0x676 -> 0x16
		{
			Reset(0, 5300, 0);
			Stage(M.A, 0, 3800, 0x800);                              // on the floor, facing +z at the casket's long side
			Far(M.B);
			M.Step();
			M.Press(SD2Pad::Triangle, SD2Pad::Up);
			const int32 In = M.RunUntil([&] { return FSD2Casket::IsCasketMotion(M.A.Runner.Id); }, 90);
			const int32 Got = M.A.Runner.Id;
			Check(In >= 0 && Got == 0x673 && M.A.Runner.Var == 7 && M.A.IsLinkedTo(&Casket) && M.A.Loco.X == Casket.X && M.A.Loco.Z == Casket.Z
				&& (M.A.Loco.Facing == 0 || M.A.Loco.Facing == 0x800) && M.A.Stun >= 50 && Casket.Runner.Id == 0x673 && !Casket.IsPickable(),
				FString::Printf(TEXT("casket: run into its side -> %x var %d (want 0x673 var 7) after %d frames, on it %d, facing %x, stun %d, casket motion %x: %s"),
					Got, M.A.Runner.Var, In, M.A.IsLinkedTo(&Casket), M.A.Loco.Facing, M.A.Stun, Casket.Runner.Id, *M.A.DebugString()));
			const int32 Lying = M.RunUntil([&] { return M.A.Runner.Id == 0x672; }, 40);
			Check(Lying >= 20 && M.A.Loco.X == Casket.X && M.A.Loco.Z == Casket.Z, FString::Printf(TEXT("casket: 0x673 -> 0x672 after %d frames (26), anchor on the casket"), Lying));
			const int32 Out = M.RunUntil([&] { return M.A.Runner.Id == 0x676; }, 400);
			const int32 Up = M.RunUntil([&] { return M.A.Runner.Id == 0x16; }, 40);
			M.Step();
			Check(Out >= 0 && Up >= 0 && !M.A.IsLinked() && !Casket.bOccupied && Casket.Runner.Id == 0x5DC && Casket.IsPickable(),
				FString::Printf(TEXT("casket: stun out -> 0x676 (frame %d) -> 0x16 (frame %d); casket free again (motion %x)"), Out, Up, Casket.Runner.Id));
		}

		// ---- own run at its end -> 0x677 (+70 stun)
		{
			Reset(0, 5600, 0x400);                                   // long axis along z: its end faces the runner
			Stage(M.A, 0, 3800, 0x800);
			Far(M.B);
			M.Step();
			M.Press(SD2Pad::Triangle, SD2Pad::Up);
			const int32 In = M.RunUntil([&] { return FSD2Casket::IsCasketMotion(M.A.Runner.Id); }, 90);
			Check(In >= 0 && M.A.Runner.Id == 0x677 && M.A.Stun >= 60 && (M.A.Loco.Facing == 0x400 || M.A.Loco.Facing == 0xC00),
				FString::Printf(TEXT("casket: run into its end -> %x (want 0x677), stun %d, facing %x: %s"), M.A.Runner.Id, M.A.Stun, M.A.Loco.Facing, *M.A.DebugString()));
		}

		// ---- a back-hit reaction with the casket ahead of him (within 2000) puts him in; with it behind, not
		{
			Reset(0, 5300, 0);
			Far(M.A);
			Stage(M.B, 0, 4300, 0x800, 0x172);                       // facing +z, the casket 1000 ahead
			M.RunUntil([&] { return M.B.Runner.Id == 0x673; }, 3);   // (it looks from the second frame of its rest on)
			Check(M.B.Runner.Id == 0x673 && M.B.IsLinkedTo(&Casket), FString::Printf(TEXT("casket: back-hit reaction 0x172 with it ahead -> %x (want 0x673): %s"), M.B.Runner.Id, *M.B.DebugString()));
			Reset(0, 5300, 0);
			Far(M.A);
			Stage(M.B, 0, 4300, 0, 0x172);                           // facing -z, the casket behind him
			M.RunUntil([&] { return M.B.Runner.Id != 0x172; }, 3);
			Check(M.B.Runner.Id == 0x172 && !Casket.bOccupied, FString::Printf(TEXT("casket: back-hit reaction with it behind -> no entry (%x)"), M.B.Runner.Id));
		}

		// ---- hits on the man in it: healthy he always stays in (0x674); beaten (health level 4: 75 %) the lid closes
		// (0x675): casket record 1 at its frame 23, 0x5DD; he is hidden at frame 24; the referee: KO for the attacker
		{
			Reset(0, 5300, 0);
			Stage(M.B, 0, 4500, 0x800);
			Stage(M.A, 1500, 4300, 0);
			Casket.PutIn(M.B);
			M.RunUntil([&] { return M.B.Runner.Id == 0x672; }, 40);
			M.RunUntil([&] { return false; }, 5);
			Check(!M.B.IsGroundTarget(), FString::Printf(TEXT("casket: the man in it is no ground-grab target (recomp: 0xDD on him does nothing; pose %d)"), M.B.LyingPose()));
			int32 Stay = 0, Close = 0;
			for (int32 k = 0; k < 16; ++k)
			{
				M.B.Stun = 2000;
				M.B.TakeItemHit(&M.A, M.B.BodyCentre(), 0x3);
				Stay += M.B.Runner.Id == 0x674;
				Close += M.B.Runner.Id == 0x675;
				M.RunUntil([&] { return M.B.Runner.Id == 0x672; }, 30);
			}
			Check(Stay == 16 && Close == 0 && M.B.Runner.Var == 7, FString::Printf(TEXT("casket: hits on a healthy man in it -> 0x674 %d of 16, 0x675 %d (never at >= 76 %%)"), Stay, Close));
			for (int32 k = 0; k < 4; ++k) M.B.Hp[k] = 10;
			Check(FSD2Casket::HealthLevel5(M.B) == 4, TEXT("casket: 8 % health = level 4"));
			int32 Tries = 0;
			for (; Tries < 40 && M.B.Runner.Id != 0x675; ++Tries)
			{
				M.B.Stun = 2000;
				M.B.TakeItemHit(&M.A, M.B.BodyCentre(), 0x3);
				if (M.B.Runner.Id != 0x675) M.RunUntil([&] { return M.B.Runner.Id == 0x672; }, 30);
			}
			const int32 Rec = M.RunUntil([&] { return Casket.Record == 1; }, 40);
			const bool bShownAtRec = (M.B.Flags & SD2Flags::Solid) != 0;
			const int32 Hidden = M.RunUntil([&] { return !(M.B.Flags & SD2Flags::Solid); }, 10);
			M.RunUntil([&] { return false; }, 5);
			Check(M.B.Runner.Id == 0x675 && Rec >= 20 && Rec <= 24 && bShownAtRec && Hidden >= 0 && Casket.Runner.Id == 0x5DD && Casket.Record == 1 && !Casket.IsPickable(),
				FString::Printf(TEXT("casket: beaten man -> 0x675 after %d hits; lid record 1 after %d frames (23), hidden %d frames later, casket %x rec %d"),
					Tries, Rec, Hidden, Casket.Runner.Id, Casket.Record));
			Check(M.Ref.Result == ESD2MatchResult::KnockOut && M.Ref.Winner == M.A.Index && M.Ref.Loser == M.B.Index && M.B.Decided == 1,
				FString::Printf(TEXT("casket: the closed lid decides the match: result %d (KO 2) winner %d loser %d"), (int32)M.Ref.Result, M.Ref.Winner, M.Ref.Loser));
			const FVector Inside = M.B.BodyCentre();
			M.RunUntil([&] { return false; }, 60);
			Check(M.B.Runner.Id == 0x675 && Casket.Record == 1 && !(M.B.Flags & SD2Flags::Solid) && M.B.BodyCentre() == Inside,
				FString::Printf(TEXT("casket: he stays shut in (0x675 loops at its frame 24): %s | lid %d, in it at (%.0f, %.0f), was (%.0f, %.0f)"), *M.B.DebugString(), Casket.Record,
					M.B.BodyCentre().X, M.B.BodyCentre().Z, Inside.X, Inside.Z));
		}

		// ---- no falls, no count-out: a pin hold is not counted (the pinned man's stun goes), a man outside starts no count
		{
			Reset(-4800, 0, 0x400);
			Stage(M.A, 0, 0, 0);
			Stage(M.B, 400, 0, 0, 0, 300);
			M.A.Partner = &M.B;
			M.A.Flags |= SD2Flags::PinHold;
			FSD2Referee R;
			R.Tick({ &M.A, &M.B }, CasketRules);
			Check(R.State == 0 && M.B.Stun == 0, FString::Printf(TEXT("casket: a pin is not counted (referee state %d, his stun %d)"), R.State, M.B.Stun));
			Stage(M.B, 4800, 3000, 0);
			M.A.Flags &= ~SD2Flags::PinHold;
			R.Tick({ &M.A, &M.B }, CasketRules);
			Check(R.State == 0, TEXT("casket: no ring-out count"));
		}

		// ---- the casket is a weapon too: R1 picks it up (carry idle 0x5DE var 7)
		{
			Reset(0, 5300, 0);
			Stage(M.A, 0, 4300, 0x400);
			Far(M.B);
			M.Step();
			M.Press(SD2Pad::R1);
			const int32 Got = M.RunUntil([&] { return M.A.Carried() == &Casket; }, 60);
			const int32 Idle = M.RunUntil([&] { return M.A.Runner.Id == 0x5DE; }, 90);
			Check(Got >= 0 && Idle >= 0 && M.A.Runner.Var == 7 && Casket.GetState() == ESD2PropState::Carried,
				FString::Printf(TEXT("casket: R1 picks it up (frame %d), carry idle 0x5DE var %d: %s"), Got, M.A.Runner.Var, *M.A.DebugString()));
			// carry run at the ring: blocked by the apron while facing the ring -> 0x5EE, into the ring with it (the
			// recomp's CPUs carried it in this way, rec_cpu1 tick ~120)
			M.Press(SD2Pad::Triangle, SD2Pad::Down);
			const int32 Enter = M.RunUntil([&] { return M.A.Runner.Id == 0x5EE; }, 60, 0, 0);
			const int32 InRing = M.RunUntil([&] { return M.A.Location == 0 && M.A.Runner.Id != 0x5EE; }, 90);
			Check(Enter >= 0 && InRing >= 0 && M.A.Carried() == &Casket && M.A.Runner.Var == 7,
				FString::Printf(TEXT("casket: carry run into the apron -> 0x5EE (frame %d), in the ring with it (frame %d): %s"), Enter, InRing, *M.A.DebugString()));
			// and out again through the ropes it runs at (0x5EF)
			M.RunUntil([&] { return M.A.Runner.Id == 0x5DE; }, 60);
			M.Press(SD2Pad::Triangle, SD2Pad::Down);
			const int32 Exit = M.RunUntil([&] { return M.A.Runner.Id == 0x5EF; }, 90, 0, 0);
			const int32 Out = M.RunUntil([&] { return M.A.Location == 1 && M.A.Runner.Id != 0x5EF; }, 90);
			Check(Exit >= 0 && Out >= 0 && M.A.Carried() == &Casket,
				FString::Printf(TEXT("casket: carry run at the ropes -> 0x5EF (frame %d), out on the floor with it (frame %d): %s"), Exit, Out, *M.A.DebugString()));
		}

		// ---- the CPU and the man in the casket (FUN_80055C5C proposals): it goes for him; it never pins (Act_Pin ends at C8)
		{
			Reset(-1200, 1300, 0);
			PutThing(Casket, -1200, 1300);
			Stage(M.B, -1200, 900, 0x800);
			Stage(M.A, 900, -600, 0xC00);
			Casket.PutIn(M.B);
			M.RunUntil([&] { return M.B.Runner.Id == 0x672; }, 40);
			FSD2AiShared Sh;
			Sh.Referee = &M.Ref;
			Sh.Setup = FSD2AiMatchSetup::FromRules(CasketRules, 2);
			Sh.Rng.Index = 34;
			M.A.SharedRng = &Sh.Rng;
			M.B.SharedRng = &Sh.Rng;
			FSD2CpuController CA;
			CA.Init(M.A, nullptr, 2);
			CA.SetShared(&Sh);
			int32 HitT = -1;
			uint16 Prev = 0;
			for (int32 t = 0; t < 900 && HitT < 0; ++t)
			{
				M.B.Stun = FMath::Max(M.B.Stun, 300);
				const uint16 Pad = CA.Tick(0);
				M.Step(Pad, Pad & ~Prev, 0, 0);
				Sh.EndFrame();
				Prev = Pad;
				if (M.B.Runner.Id == 0x674 || M.B.Runner.Id == 0x675) HitT = t;
			}
			Check(HitT >= 0, FString::Printf(TEXT("casket: the CPU goes for the man in the casket and hits him (tick %d): A %s"), HitT, *M.A.DebugString()));
		}

		// ---- CPU vs CPU casket match, The Rock vs The Undertaker like the recomp capture (RE/tools/casket_capture
		// rec_cpu1: 15 pick-ups of the casket and 3 entries in the first ~6700 ticks, then every part poked to 5 hp at
		// tick ~8270 and the lid closed at 8812): the same here, so the match ends; nobody pins, the lid ends it
		{
			M.BFile = TEXT("TheUndertaker");
			Reset(0, 0, 0);
			M.BFile = TEXT("StoneCold");
			Casket.Place(-3289, 2520, 0);                            // the capture's load spot
			Stage(M.A, -1200, 0, 0xC00);
			Stage(M.B, 1200, 0, 0x400);
			FSD2AiShared Sh;
			Sh.Referee = &M.Ref;
			Sh.Setup = FSD2AiMatchSetup::FromRules(CasketRules, 2);
			Sh.Rng.Index = 34;
			M.A.SharedRng = &Sh.Rng;
			M.B.SharedRng = &Sh.Rng;
			FSD2CpuController CA, CB;
			CA.Init(M.A, nullptr, 2);
			CB.Init(M.B, nullptr, 2);
			CA.SetShared(&Sh);
			CB.SetShared(&Sh);
			int32 Entries = 0, Carries = 0, PinHolds = 0, Tick = 0;
			bool bWasIn[2] = { false, false }, bWasCarry[2] = { false, false };
			uint16 PrevA = 0, PrevB = 0;
			int32 LoserMotion = -1;
			TMap<int32, int32> Starts;
			uint8 LastId[2] = { 0, 0 };
			for (; Tick < 40000 && M.Ref.Result == ESD2MatchResult::None; ++Tick)
			{
				if (Tick == 8270)
				{
					Info(FString::Printf(TEXT("casket CPU match at tick 8270 (full health): casket entries %d, pick-ups %d (recomp by ~6700: 3 / 15)"), Entries, Carries));
					for (int32 k = 0; k < 4; ++k) { M.A.Hp[k] = 5; M.B.Hp[k] = 5; }
				}
				const uint16 PadA = CA.Tick(0);
				const uint16 PadB = CB.Tick(0);
				M.Step(PadA, PadA & ~PrevA, PadB, PadB & ~PrevB);
				Sh.EndFrame();
				PrevA = PadA;
				PrevB = PadB;
				FSD2Fighter* F[2] = { &M.A, &M.B };
				FSD2CpuController* Cs[2] = { &CA, &CB };
				for (int32 w = 0; w < 2; ++w)
				{
					const uint8 Id = Cs[w]->GetActionId();
					if (Id && Id != LastId[w])
					{
						++Starts.FindOrAdd(Id);
					}
					LastId[w] = Id;
					const bool bIn = F[w]->Runner.Id == 0x673 || F[w]->Runner.Id == 0x677;
					Entries += bIn && !bWasIn[w];
					bWasIn[w] = bIn;
					const bool bCarry = F[w]->Carried() == &Casket;
					Carries += bCarry && !bWasCarry[w];
					bWasCarry[w] = bCarry;
					PinHolds += (F[w]->Flags & 0xC00) == 0x800;
				}
			}
			if (M.Ref.Loser >= 0)
			{
				LoserMotion = (M.Ref.Loser == M.A.Index ? M.A : M.B).Runner.Id;
			}
			M.RunUntil([&] { return false; }, 30);                   // the lid's own track closes it at its frame 23
			FString Hist;
			Starts.KeySort([](int32 L, int32 R) { return L < R; });
			for (const auto& KV : Starts)
			{
				Hist += FString::Printf(TEXT("%x:%d "), KV.Key, KV.Value);
			}
			Info(FString::Printf(TEXT("casket CPU match actions: %s"), *Hist));
			Info(FString::Printf(TEXT("casket CPU match: %d ticks, result %d winner %d loser motion %x, casket entries %d, casket pick-ups %d, pin-hold frames %d, casket at (%d, %d) rec %d"),
				Tick, (int32)M.Ref.Result, M.Ref.Winner, LoserMotion, Entries, Carries, PinHolds, Casket.X, Casket.Z, Casket.Record));
			Check(Entries > 0 && M.Ref.Result == ESD2MatchResult::KnockOut && LoserMotion == 0x675 && Casket.Record == 1,
				FString::Printf(TEXT("casket: CPU vs CPU - someone goes in (%d entries) and the lid ends it (result %d, loser in %x)"), Entries, (int32)M.Ref.Result, LoserMotion));
		}
	}

	/** HELL IN A CELL (RE/hell_in_a_cell_findings.md): rule row 31 (B4 1, BB 1, BC 1, C9 1), the cell's doors / roof and
	 *  location 10, climbing up (0x687) and down (0x688), crashing through a door (0x686), the doors as the only way in and
	 *  out, the roof's edge staggers / falls (0x68D / 0x68E / 0x294), the reversal throw off it (0x68C), the dive off it, the
	 *  roof crash (0x68A), the shakes, no exits / no count-out, falls in the ring only, the winner's 0x8C6 and a CPU vs CPU
	 *  cell match - against the recomp's captures in RE/dumps/cell (exp_*.json, rec_cpu*.jsonl) */
	void TestCellMatch()
	{
		FMatch M;
		static FSD2MatchRules CellRules;
		CellRules.Falls = ESD2FallRule::InTheRing;
		CellRules.bKnockOuts = false;
		CellRules.bRopeBreaks = false;
		CellRules.bRingOutCount = false;
		CellRules.bSubmissions = false;
		CellRules.bCage = true;
		CellRules.bNoExits = true;
		CellRules.bCell = true;
		FSD2Cell Cell;
		TArray<TUniquePtr<FSD2CellPanel>> Panels;
		auto Reset = [&](int32 AX = -1200, int32 BX = 1200, int32 Seed = 0)
		{
			M.Setup(AX, BX, 3072, 1024, Seed);
			M.RefRules = &CellRules;
			for (FSD2Fighter* F : { &M.A, &M.B })
			{
				F->Rules = &CellRules;
				F->Everyone = { &M.A, &M.B };
				F->Cell = &Cell;
				F->ApplyRuleMovesetPatches();
				SD2SwapCageMoves(*F, TEXT("MT_HellInACell"));
			}
			Cell.Reset();
			M.Cage = &Cell;
			Panels.Reset();
			M.Props = { &M.TableL, &M.TableR };                     // FUN_80033854: no ring steps under BB
			for (int32 i = 0; i < 5; ++i)
			{
				Panels.Add(MakeUnique<FSD2CellPanel>(i));
				FSD2CellPanel* P = Panels.Last().Get();
				Cell.Panels[i] = P;
				M.Props.Insert(P, i);
			}
			for (FSD2Prop* P : M.Props)
			{
				P->bCageRules = true;
			}
		};
		auto Far = [&](FSD2Fighter& F) { Stage(F, 6000, 6000, 0); };
		auto RoofStage = [&](FSD2Fighter& F, int32 X, int32 Z, int32 Facing)
		{
			F.DebugPlaceRoof(X, Z, Facing);
			F.Stun = 0;
			F.PlayMotion(F.IdleMotion());
			F.State = ESD2FighterState::Free;
		};
		auto Near = [](int32 A, int32 B, int32 Tol) { return FMath::Abs(A - B) <= Tol; };
		FSD2MotionLibrary::Get().EnsureLoaded();

		// ---- the rules: the menu's bytes for type 102 (row 31) and what the match / the AI take from them
		{
			const FSD2MatchRules R = SD2MenuMatch(TEXT("MT_HellInACell")).Rules;
			Check(SD2SameRules(R, TEXT("0100000000000F0101010000000000000000000000010000000008")),
				FString::Printf(TEXT("cell: HELL IN A CELL (type 102, row 31) -> bytes %s (recomp live: 01 00 00 00 00 00 0F 01 01 01 .. C9 01 .. CE 08)"), *SD2RuleBytes(R)));
			const FSD2AiMatchSetup Ai = FSD2AiMatchSetup::FromRules(CellRules, 2);
			Check(Ai.bCell && Ai.bCage && Ai.bNoExits && Ai.Falls == ESD2FallRule::InTheRing, TEXT("cell: the AI reads C9 / BB / BC / B4 from the rules"));
		}

		// ---- the load (FUN_8001611C under BB / BC): the cage moveset patches
		{
			M.BFile = TEXT("TheUndertaker");
			Reset();
			M.BFile = TEXT("StoneCold");
			Check(M.A.Moveset[39] == 0x320 && M.A.Moveset[41] == 0x1616 && M.A.Moveset[42] == 0x1617 && M.A.Moveset[44] == 0x1679
				&& M.B.Moveset[41] == 0x1616 && M.B.Moveset[42] == 0x1617,
				FString::Printf(TEXT("cell: BB moveset patches MS[39] %x [41] %x [42] %x [44] %x (Undertaker [41] %x)"), M.A.Moveset[39], M.A.Moveset[41],
					M.A.Moveset[42], M.A.Moveset[44], M.B.Moveset[41]));
			M.Step();
			Check(Cell.Panels[0]->IsFixed() && !Collides(*Cell.Panels[0]) && !Cell.Panels[0]->IsPickable() && Cell.Panels[4]->Type == 201
				&& Cell.Panels[2]->Z == 3180 && Cell.Panels[1]->X == -3180 && Cell.Panels[4]->ModelT.Y == -4700,
				FString::Printf(TEXT("cell: doors (type 200) at +-3180 (%d, %d) and the hatch (%d) at y -4700 (%.0f), fixed (%d), no collision (%d), not pickable (%d)"),
					Cell.Panels[2]->Z, Cell.Panels[1]->X, Cell.Panels[4]->Type, Cell.Panels[4]->ModelT.Y, Cell.Panels[0]->IsFixed(), Collides(*Cell.Panels[0]),
					Cell.Panels[0]->IsPickable()));
		}

		// ---- up the wall: R1 + toward the cell at a closed door (exp_climb.json: 0x687, anchor (0, -4000) facing 0x800, location 10
		// at its frame 53, ends 0x15 at (519, -2675, -4700) facing 0x420)
		{
			Reset();
			Stage(M.A, 0, -3900, 0x800);
			Far(M.B);
			M.Step();
			M.Press(SD2Pad::R1, SD2Pad::Up);
			const bool bStart = M.A.Runner.Id == 0x687 && M.A.Loco.Facing == 0x800;
			M.Step();
			const bool bSnap = M.A.Loco.Z == -4000 && M.A.Loco.X == 0;
			int32 At10 = -1, Frame = 0;
			for (; Frame < 90 && M.A.Runner.Id == 0x687; ++Frame)
			{
				M.Step();
				if (At10 < 0 && M.A.Location == 10) At10 = M.A.Runner.Frame;
			}
			Check(bStart && bSnap && At10 >= 48 && At10 <= 58 && M.A.Runner.Id == 0x15 && M.A.Location == 10 && M.A.AnchorY == -4700
				&& Near(M.A.Loco.X, 519, 250) && Near(M.A.Loco.Z, -2675, 250) && M.A.Loco.Facing == 0x420,
				FString::Printf(TEXT("cell: climb 0x687 (start %d, snap %d), location 10 at its frame %d (53), on the roof %s (recomp 0x15 at (519, -2675, -4700) facing 420)"),
					bStart, bSnap, At10, *M.A.DebugString()));
			// the roof clamp: walking at the edge he stays inside 3180 - R
			M.RunUntil([&] { return M.A.State == ESD2FighterState::Free; }, 60);
			for (int32 t = 0; t < 60; ++t) M.Step(SD2Pad::Down, 0);
			Check(M.A.Location == 10 && M.A.AnchorY == -4700 && M.A.BodyCentre().Z > -2880.0 && M.A.BodyCentre().Z < -2700.0,
				FString::Printf(TEXT("cell: walking to the roof edge he stops at the roof line (body z %.0f, 3180 - R): %s"), M.A.BodyCentre().Z, *M.A.DebugString()));
		}

		// ---- down the wall: R1 + a stick past +-2200 on the roof (exp_down.json: 0x688, anchor z -2280 facing 0, location 1 at its
		// frame ~30, ends at (697, -4209, 0) facing 0x800)
		{
			Reset();
			RoofStage(M.A, 697, -2628, 0x420);
			Far(M.B);
			M.Step();
			M.Press(SD2Pad::R1, SD2Pad::Down);
			const bool bStart = M.A.Runner.Id == 0x688;
			M.Step();
			const bool bSnap = M.A.Loco.Z == -2280 && M.A.Loco.Facing == 0;
			int32 At1 = -1;
			for (int32 t = 0; t < 110 && M.A.Runner.Id == 0x688; ++t)
			{
				M.Step();
				if (At1 < 0 && M.A.Location == 1) At1 = M.A.Runner.Frame;
			}
			Check(bStart && bSnap && At1 >= 24 && At1 <= 36 && M.A.Location == 1 && M.A.AnchorY == 0 && Near(M.A.Loco.X, 697, 150) && Near(M.A.Loco.Z, -4209, 200)
				&& M.A.Loco.Facing == 0x800,
				FString::Printf(TEXT("cell: climb down 0x688 (start %d, snap %d), location 1 at its frame %d (~30), on the floor %s (recomp (697, -4209, 0) facing 800)"),
					bStart, bSnap, At1, *M.A.DebugString()));
			// on the roof without a stick past 2200: no climb down
			Reset();
			RoofStage(M.A, 0, -1500, 0);
			Far(M.B);
			M.Step();
			M.Press(SD2Pad::R1, SD2Pad::Down);
			M.Step();
			Check(M.A.Runner.Id != 0x688, TEXT("cell: R1 on the roof away from the edge does not climb down"));
		}

		// ---- through a door: run + Square into the closed +z door (exp_run_sq.json: 0x33 -> 0x686, the door knocked out, its item
		// 0x5EC -> 0x5ED -> 0x5DC on the floor (z 4732 -> 5144), he lands on the floor (A5 1 at its frame ~4) and gets up 0x15)
		{
			Reset();
			Stage(M.A, 0, 1200, 0x800);
			Far(M.B);
			M.Step();
			M.Press(SD2Pad::Triangle, SD2Pad::Up);
			for (int32 t = 0; t < 4; ++t) M.Step(SD2Pad::Up, 0);
			M.Press(SD2Pad::Square, SD2Pad::Up);
			const int32 Crash = M.RunUntil([&] { return M.A.Runner.Id == 0x686; }, 40);
			const bool bDoor = Cell.Door[2] == 1 && Cell.Door[0] == 0 && !Cell.Panels[2]->IsFixed();
			int32 At1 = -1;
			for (int32 t = 0; t < 60 && M.A.Runner.Id == 0x686; ++t)
			{
				M.Step();
				if (At1 < 0 && M.A.Location == 1) At1 = M.A.Runner.Frame;
			}
			M.RunUntil([&] { return Cell.Panels[2]->Runner.Id == 0x5DC; }, 120);
			const FSD2CellPanel& P = *Cell.Panels[2];
			Check(Crash >= 0 && bDoor && At1 >= 2 && At1 <= 8 && M.A.Location == 1 && M.A.AnchorY == 0 && Near(M.A.Loco.Z, 6185, 400),
				FString::Printf(TEXT("cell: Square charge into a closed door -> 0x686 (frame %d), door 2 out %d, floor at its frame %d (~4), lands %s (recomp z ~6185)"),
					Crash, bDoor, At1, *M.A.DebugString()));
			Check(P.Runner.Id == 0x5DC && P.Location == 1 && P.Y == 0 && P.Z > 3600 && P.IsPickable() && Collides(P),
				FString::Printf(TEXT("cell: the door item flew out and lies on the floor at (%d, %d) (recomp (837, 5144)), resting %x, pickable %d"),
					P.X, P.Z, P.Runner.Id, P.IsPickable()));
			// a second charge at the same (open) door: 0x686 again, nothing more knocked out
			M.RunUntil([&] { return M.A.State == ESD2FighterState::Free; }, 120);
		}

		// ---- the doors are the only way: R1 at a closed door in the ring does nothing (exp_exit_closed.json), at an open one 0x73
		// to the floor (exp_exit_open.json: ends (343, 4017, 0)); from the floor R1 at an open door 0x72 into the ring
		// (exp_enter_open.json: ends (303, 2154, -1200)), at a closed one up the wall
		{
			Reset();
			Stage(M.A, 0, -2335, 0);
			Far(M.B);
			M.Step();
			M.Press(SD2Pad::R1, SD2Pad::Down);
			for (int32 t = 0; t < 10; ++t) M.Step(SD2Pad::Down, 0);
			Check(M.A.Location == 0 && M.A.Runner.Id != M.A.Moveset[73], FString::Printf(TEXT("cell: R1 at a closed door stays in the ring: %s"), *M.A.DebugString()));
			Reset();
			Cell.KnockDoorOut(2);
			{
				// the door item already lying where the recomp's did (837, 5144): out of the way
				PutThing(*Cell.Panels[2], 837, 5144);
			}
			Stage(M.A, 0, 2339, 0x800);
			Far(M.B);
			M.Step();
			M.Press(SD2Pad::R1, SD2Pad::Up);
			const bool bExit = M.A.Runner.Id == 0x73;
			M.RunUntil([&] { return M.A.Runner.Id != 0x73; }, 80);
			Check(bExit && M.A.Location == 1 && M.A.AnchorY == 0 && Near(M.A.Loco.X, 343, 200) && Near(M.A.Loco.Z, 4017, 200),
				FString::Printf(TEXT("cell: R1 at an open door -> 0x73 (%d), out on the floor %s (recomp (343, 4017))"), bExit, *M.A.DebugString()));
			Stage(M.A, 0, 3863, 0);
			M.Step();
			M.Press(SD2Pad::R1, SD2Pad::Down);
			const bool bEnter = M.A.Runner.Id == 0x72;
			M.RunUntil([&] { return M.A.Runner.Id != 0x72; }, 80);
			Check(bEnter && M.A.Location == 0 && M.A.AnchorY == -1200 && Near(M.A.Loco.X, 303, 200) && Near(M.A.Loco.Z, 2154, 200),
				FString::Printf(TEXT("cell: R1 from the floor at an open door -> 0x72 (%d), in the ring %s (recomp (303, 2154))"), bEnter, *M.A.DebugString()));
			// the rope exits are off: rope rebound R1, a reach in from a closed door's side
			Stage(M.A, 1500, 2200, 0x800, 0x3C, 0, 2);
			M.Press(SD2Pad::R1);
			Check(M.A.Runner.Id != 0x75, TEXT("cell: no roll out of the ring off the ropes (0x3C + R1, BC)"));
		}

		// ---- a run into the apron from the floor at a closed door climbs the cell (FUN_8004AA4C: 0x74 -> 0x687); whipped there:
		// the wall (0x6F -> 0x298)
		{
			Reset();
			Stage(M.A, 0, 5600, 0);
			Far(M.B);
			M.Step();
			M.Press(SD2Pad::Triangle, SD2Pad::Down);
			const int32 Up = M.RunUntil([&] { return M.A.Runner.Id == 0x687 || M.A.Runner.Id == 0x74; }, 60, 0, 0);
			Check(Up >= 0 && M.A.Runner.Id == 0x687, FString::Printf(TEXT("cell: a run into the apron at a closed door -> %x (want 0x687)"), M.A.Runner.Id));
		}

		// ---- whipped into the ropes: at a door through it (0x686), elsewhere never over / through them (BC): 0x6E at once, then
		// 0x3C / 0x230; a Square charge at the ropes away from a door rebounds (0x3C, not the roll out 0x75)
		{
			int32 Over = 0, Rebound = 0, Crash = 0, Daze = 0;
			for (int32 k = 0; k < 12; ++k)
			{
				Reset();
				Far(M.A);
				Stage(M.B, k < 6 ? 1500 : 0, 1500, 0x800, 0x32);
				M.B.Runner.Ticks = (k & 1) ? 1 : 10;
				M.B.bWhipped = true;
				M.B.Stun = 60;
				M.RunUntil([&] { return M.B.Runner.Id != 0x32; }, 40);
				const int32 Id = M.B.Runner.Id;
				Over += Id == 0x70 || Id == 0x71 || Id == 0x21E;
				Rebound += Id == 0x3C || Id == 0x230;
				Crash += Id == 0x686;
				Daze += Id == 0x6E;
			}
			Check(Over == 0 && Crash >= 5 && Rebound + Daze >= 5,
				FString::Printf(TEXT("cell: whipped into the ropes: through a door %d (of 6 at it), rebound %d, rope daze %d, over / through %d (never)"), Crash, Rebound, Daze, Over));
			Reset();
			Stage(M.A, 1500, 1000, 0x800);
			Far(M.B);
			M.Step();
			M.Press(SD2Pad::Triangle, SD2Pad::Up);
			for (int32 t = 0; t < 3; ++t) M.Step(SD2Pad::Up, 0);
			M.Press(SD2Pad::Square, SD2Pad::Up);
			M.RunUntil([&] { return M.A.Runner.Id == 0x3C || M.A.Runner.Id == 0x75 || M.A.Runner.Id == 0x686; }, 40);
			Check(M.A.Runner.Id == 0x3C && Cell.Door[2] == 0, FString::Printf(TEXT("cell: Square charge into the ropes away from a door -> %x (0x3C)"), M.A.Runner.Id));
		}

		// ---- the roof edge: a blow driving a man at the edge out staggers him (0x68D facing in / 0x68E facing out) or, one time in
		// two, knocks him off the roof (0x294 var 1, A5 1: exp_roofedge2.json, he lands on the floor)
		{
			int32 Stagger = 0, Fall = 0, Landed = 0, Other = 0;
			FString Seen;
			for (int32 k = 0; k < 16; ++k)
			{
				Reset(-1200, 1200, k + 1);
				RoofStage(M.B, 0, -2650, 0x800);
				RoofStage(M.A, 0, -2050, 0);
				M.Step();
				M.Press(SD2Pad::Cross);
				const int32 Hit = M.RunUntil([&] { return M.B.Runner.Id != M.B.IdleMotion() && M.B.Runner.Id != 0x46; }, 30);
				const int32 Id = M.B.Runner.Id;
				Seen += FString::Printf(TEXT("%x "), Id);
				if (Id == 0x68D || Id == 0x68E)
				{
					++Stagger;
					M.RunUntil([&] { return M.B.Runner.Id != Id; }, 60);
					Other += M.B.Location != 10;
				}
				else if (Id == 0x294)
				{
					++Fall;
					M.RunUntil([&] { return M.B.Runner.Id != 0x294; }, 80);
					Landed += M.B.Location == 1 && M.B.AnchorY == 0;
				}
				else if (Hit >= 0)
				{
					++Other;
				}
			}
			Check(Stagger > 0 && Fall > 0 && Landed == Fall && Other == 0,
				FString::Printf(TEXT("cell: blows at the roof edge -> stagger %d, off the roof %d (landed on the floor %d), other %d: %s"), Stagger, Fall, Landed, Other, *Seen));
		}

		// ---- running into the roof's edge: he teeters there (0x68E)
		{
			Reset();
			RoofStage(M.A, 0, -1000, 0);
			Far(M.B);
			M.Step();
			M.Press(SD2Pad::Triangle, SD2Pad::Down);
			const int32 Edge = M.RunUntil([&] { return M.A.Runner.Id == 0x68E; }, 40, 0, 0);
			Check(Edge >= 0 && M.A.Location == 10, FString::Printf(TEXT("cell: a run into the roof edge -> 0x68E (frame %d): %s"), Edge, *M.A.DebugString()));
		}

		// ---- the reversal at the edge: the man at the edge, back to it, counters a strike (0x329) -> 0x68C, the attacker thrown
		// off the roof to the floor
		{
			Reset();
			RoofStage(M.B, 0, -2600, 0x800);
			RoofStage(M.A, 0, -2000, 0);
			M.Step();
			M.Press(SD2Pad::Cross);
			int32 Thrown = -1;
			for (int32 t = 0; t < 20 && Thrown < 0; ++t)
			{
				M.B.ReverseTimer = 0;                                   // his Square in time (the counter window open)
				M.Step();
				if (M.A.Runner.Id == 0x68C) Thrown = t;
			}
			const bool bPair = M.A.Runner.Sel == 0 && M.B.Runner.Id == 0x68C && M.B.Runner.Sel == 1;
			M.RunUntil([&] { return M.A.Runner.Id != 0x68C; }, 120);
			Check(Thrown >= 0 && bPair && M.A.Location == 1 && M.A.AnchorY == 0 && M.B.Location == 10,
				FString::Printf(TEXT("cell: countered at the roof edge -> 0x68C (frame %d, pair %d), the attacker off the roof: %s | B %s"), Thrown, bPair, *M.A.DebugString(), *M.B.DebugString()));
		}

		// ---- the dive off the roof: Cross at the edge with the man on the floor below (FUN_800452A0 -> slot 48)
		{
			Reset();
			RoofStage(M.A, 0, -2830, 0);
			Stage(M.B, 0, -5200, 0x800);
			M.Step();
			M.Press(SD2Pad::Cross);
			const bool bDive = M.A.Runner.Id == M.A.Moveset[48];
			M.RunUntil([&] { return M.A.Location == 1 && M.A.Runner.Var == 112; }, 120);
			M.RunUntil([&] { return M.A.Runner.Var != 112; }, 120);
			Check(bDive && M.A.Location == 1 && M.A.AnchorY == 0, FString::Printf(TEXT("cell: Cross at the roof edge over the man below -> dive %x (%d), on the floor: %s"),
				M.A.Moveset[48], bDive, *M.A.DebugString()));
		}

		// ---- the roof crash: a standing grapple near the centre (5000..5199) breaks through 1 time in 8 (RAND() < 0x20 at its 56
		// event): both at (0, 0) in 0x68A, the roof broken, the hatch drops into the ring; both end in the ring (exp_roofcrash.json)
		{
			int32 Tries = 0;
			bool bCrash = false, bStart = false;
			for (; Tries < 60 && !bCrash; ++Tries)
			{
				Reset(-1200, 1200, Tries + 1);
				RoofStage(M.A, 0, -500, 0x800);
				RoofStage(M.B, 0, 500, 0);
				M.Step();
				M.A.DebugStartPaired(M.B, 0x1392);
				for (int32 t = 0; t < 120 && M.A.Runner.Id == 0x1392; ++t)
				{
					M.Step();
				}
				bCrash = M.A.Runner.Id == 0x68A;
				bStart = bCrash && M.A.Runner.Sel == 0 && M.B.Runner.Id == 0x68A && M.B.Runner.Sel == 1 && Near(M.A.Loco.X, 0, 900) && Near(M.A.Loco.Z, 0, 900);   // (0, 0), then the roof hole's push (recomp: (-15, 0) -> (-15, -695) -> (-248, -794))
			}
			const bool bBroken = Cell.bRoofBroken && !Cell.Panels[4]->IsFixed() && Cell.Panels[4]->Location == 0;
			M.RunUntil([&] { return M.A.Runner.Id != 0x68A && M.B.Runner.Id != 0x68A; }, 120);
			M.RunUntil([&] { return Cell.Panels[4]->Runner.Id == 0x5DC; }, 120);
			Check(bCrash && bStart && bBroken && M.A.Location == 0 && M.A.AnchorY == -1200 && M.B.Location == 0 && Near(M.B.AnchorY, -1200, 20)
				&& Near(Cell.Panels[4]->Y, -1200, 40) && Cell.Panels[4]->IsPickable(),
				FString::Printf(TEXT("cell: roof crash 0x68A after %d grapples (1 in 8), start at (0, 0) %d, roof broken %d, both in the ring: A %s | B %s | hatch %d %d y %d mot %x"),
					Tries, bStart, bBroken, *M.A.DebugString(), *M.B.DebugString(), Cell.Panels[4]->X, Cell.Panels[4]->Z, Cell.Panels[4]->Y, Cell.Panels[4]->Runner.Id));
			// the hole: a man on the roof is kept out of it (+0x164)
			RoofStage(M.A, 100, 300, 0);
			M.Step();
			Check(FMath::Abs(M.A.BodyCentre().Z) >= 790.0 || FMath::Abs(M.A.BodyCentre().X) >= 790.0,
				FString::Printf(TEXT("cell: the broken roof's hole pushes him out (body %.0f, %.0f)"), M.A.BodyCentre().X, M.A.BodyCentre().Z));
		}

		// ---- every slam that may break the roof does so when the roll wins and he comes down near the middle (1299 on both axes), and none that
		// throws him further away. The pair starts in the middle of the roof, face to face or behind him
		{
			int32& Odds = const_cast<int32&>(SD2::Fight().Odds.RoofBreaks);
			TGuardValue<int32> Always(Odds, 256);
			int32 Moves = 0, Broke = 0, Fell = 0, TooFar = 0;
			FString Wrong;
			for (int32 Id = 5000; Id < 5400; ++Id)
			{
				if (!SD2::Motions().Moves.BreakTheRoof.Has(Id) || !FSD2MotionLibrary::Get().Exists(Id, 0, 0) || !FSD2MotionLibrary::Get().Exists(Id, 0, 1))
				{
					continue;
				}
				++Moves;
				bool bBroke = false;
				bool bInTheMiddle = false, bAtTheEdge = false;
				FString Where;
				Reset(-1200, 1200, Id);
				RoofStage(M.A, 0, -350, 0x800);
				RoofStage(M.B, 0, 350, Id < 5300 ? 0 : 0x800);
				M.Step();
				M.A.DebugStartPaired(M.B, Id);
				for (int32 t = 0; t < 400 && !bBroke && (M.A.Partner || t < 4); ++t)
				{
					// (his body goes on within the frame that hurts him: at the edge it is one or the other)
					auto IsInTheMiddle = [&M] { return FMath::Abs(M.B.BodyCentre().X) < 1299 && FMath::Abs(M.B.BodyCentre().Z) < 1299; };
					const float Hp = M.B.Hp[0] + M.B.Hp[1] + M.B.Hp[2] + M.B.Hp[3];
					const bool bWasInTheMiddle = IsInTheMiddle();
					M.Step();
					bBroke = M.A.Runner.Id == 0x68A;
					if (Hp != M.B.Hp[0] + M.B.Hp[1] + M.B.Hp[2] + M.B.Hp[3])
					{
						bInTheMiddle |= bBroke || (bWasInTheMiddle && IsInTheMiddle());
						bAtTheEdge |= !bBroke && bWasInTheMiddle != IsInTheMiddle();
						Where += FString::Printf(TEXT(" hurt at %d (%.0f, %.0f)%s"), t, M.B.BodyCentre().X, M.B.BodyCentre().Z, bAtTheEdge ? TEXT(", at the edge") : TEXT(""));
					}
				}
				Broke += bBroke;
				TooFar += !bInTheMiddle;
				if (bBroke != bInTheMiddle)
				{
					Wrong += FString::Printf(TEXT(" | %d%s"), Id, *Where);
				}
				if (bBroke)
				{
					M.RunUntil([&] { return M.A.Runner.Id != 0x68A && M.B.Runner.Id != 0x68A; }, 200);
					Fell += M.A.Location == 0 && M.B.Location == 0 && M.A.AnchorY == -1200 && M.B.AnchorY == -1200;
				}
			}
			Check(Broke > 100 && Broke + TooFar == Moves && Fell == Broke && Wrong.IsEmpty(), FString::Printf(
				TEXT("cell: %d slams that may break the roof: %d do and both land in the ring (%d), %d put him down too far from its middle%s"), Moves, Broke, Fell, TooFar, *Wrong));
		}

		// ---- falls count in the ring only (B4 1): a pin on the roof is no count; no ring-out count (B7 0)
		{
			Reset();
			RoofStage(M.A, 0, 0, 0);
			RoofStage(M.B, 400, 0, 0);
			M.B.Stun = 300;
			M.A.Partner = &M.B;
			M.A.Flags |= SD2Flags::PinHold;
			FSD2Referee R;
			R.Tick({ &M.A, &M.B }, CellRules);
			Check(R.State == 0 && M.B.Stun == 0, FString::Printf(TEXT("cell: a pin on the roof is not counted (state %d, his stun %d)"), R.State, M.B.Stun));
			Stage(M.A, 0, 0, 0);
			Stage(M.B, 400, 0, 0, 0, 300);
			M.A.Partner = &M.B;
			M.A.Flags |= SD2Flags::PinHold;
			R.Tick({ &M.A, &M.B }, CellRules);
			Check(R.State == 1 && M.A.Location == 0, TEXT("cell: a pin in the ring is counted"));
			M.A.Flags &= ~SD2Flags::PinHold;
			Stage(M.B, 0, 5200, 0);
			FSD2Referee R2;
			R2.Tick({ &M.A, &M.B }, CellRules);
			Check(R2.State == 0, TEXT("cell: no ring-out count"));
		}

		// ---- the shakes (FUN_80033DBC): a strike reaching past the -z wall shakes it for 60 ticks, a mat impact on the roof shakes
		// the roof for 40
		{
			Reset();
			Stage(M.A, 0, -1200, 0);
			Far(M.B);
			M.Step();
			M.Press(SD2Pad::Triangle, SD2Pad::Down);
			for (int32 t = 0; t < 3; ++t) M.Step(SD2Pad::Down, 0);
			M.Press(SD2Pad::Square, SD2Pad::Down);
			int32 MaxT = 0, MaxOff = 0, Frames = 0;
			double MinZ = 0.0;
			for (int32 t = 0; t < 30; ++t)
			{
				M.Step();
				TArray<FSD2Sphere> Atk;
				if (M.A.IsRunning()) M.A.BuildAttackSpheresMask(Atk, 0x3F);
				for (const FSD2Sphere& Sp : Atk) MinZ = FMath::Min(MinZ, Sp.Center.Z - Sp.Radius);
				MaxT = FMath::Max(MaxT, Cell.WallShake[0]);
				MaxOff = FMath::Max(MaxOff, FMath::Abs(Cell.WallOffset[0]));
			}
			for (; Frames < 80 && Cell.WallShake[0] > 0; ++Frames)
			{
				M.Step();
			}
			Check(MaxT >= 55 && MaxOff > 20 && MaxOff <= 80 && Cell.WallOffset[0] == 0 && Cell.WallShake[1] == 0 && Frames < 60,
				FString::Printf(TEXT("cell: the charge through the -z door shakes its wall (rec_cpu2 7282: wall 0 -57, -32, 18, 23..) (timer %d, offset up to %d), still after %d more ticks (attack reached z %.0f)"), MaxT, MaxOff, Frames, MinZ));
			RoofStage(M.A, 0, -1500, 0);
			M.Step();
			const uint8 Impact = 0x61;
			M.A.HandleMotionEvents(&Impact, 1);
			Check(Cell.RoofShake == 0x28, FString::Printf(TEXT("cell: a mat impact on the roof shakes the roof (40 ticks: %d): %s"), Cell.RoofShake, *M.A.DebugString()));
		}

		// ---- the winner (FUN_800186A0 with C9): 0x8C6 from where he stands, A5 1, outside the cell 4000 out on his dominant side,
		// facing away (win_cpu3: x -4000 facing 0x400)
		{
			Reset();
			Stage(M.A, -1500, 600, 0);
			Far(M.B);
			M.A.StartCellWinPose(USD2GameData::GetMatchEnd()->CellPose);
			for (int32 t = 0; t < 4; ++t) M.Step();
			Check(M.A.Runner.Id == 0x8C6 && M.A.Location == 1 && M.A.AnchorY == 0 && M.A.Loco.X == -4000 && M.A.Loco.Facing == 0x400,
				FString::Printf(TEXT("cell: winner pose 0x8C6 outside the cell: %s (recomp x -4000 facing 400)"), *M.A.DebugString()));
		}

		// ---- CPU vs CPU, The Rock vs The Undertaker, difficulty 2, 15 minutes (27000 ticks) like the recomp's rec_cpu2 (hp guard:
		// a part under 30 goes back to 60, so nobody is pinned and they play the cell out): doors knocked out (4 by ~8000),
		// climbs (7423, 8161), a long roof fight with edge staggers, the roof crash (17040), TIME-UP
		{
			M.BFile = TEXT("TheUndertaker");
			Reset();
			M.BFile = TEXT("StoneCold");
			Stage(M.A, -1200, 0, 0xC00);
			Stage(M.B, 1200, 0, 0x400);
			FSD2AiShared Sh;
			Sh.Referee = &M.Ref;
			Sh.Setup = FSD2AiMatchSetup::FromRules(CellRules, 2);
			Sh.Rng.Index = 34;
			M.A.SharedRng = &Sh.Rng;
			M.B.SharedRng = &Sh.Rng;
			FSD2CpuController CA, CB;
			CA.Init(M.A, nullptr, 2);
			CB.Init(M.B, nullptr, 2);
			CA.SetShared(&Sh);
			CB.SetShared(&Sh);
			int32 DoorCrash = 0, Climbs = 0, Downs = 0, RoofTicks = 0, Staggers = 0, RoofFalls = 0, Crashes = 0, PanelPicks = 0, Dives = 0;
			int32 FirstDoor = -1, FirstClimb = -1, FirstCrash = -1;
			int32 Prev[2] = { -1, -1 };
			uint16 PrevA = 0, PrevB = 0;
			TMap<int32, int32> Starts;
			uint8 LastId[2] = { 0, 0 };
			int32 Tick = 0;
			for (; Tick < 27000 && M.Ref.Result == ESD2MatchResult::None; ++Tick)
			{
				for (FSD2Fighter* F : { &M.A, &M.B })
				{
					for (int32 k = 0; k < 4; ++k)
					{
						if (F->Hp[k] < 30)
						{
							for (int32 j = 0; j < 4; ++j) F->Hp[j] = FMath::Max<int16>(F->Hp[j], 60);
							break;
						}
					}
				}
				const uint16 PadA = CA.Tick(0);
				const uint16 PadB = CB.Tick(0);
				M.Step(PadA, PadA & ~PrevA, PadB, PadB & ~PrevB);
				Sh.EndFrame();
				PrevA = PadA;
				PrevB = PadB;
				FSD2Fighter* F[2] = { &M.A, &M.B };
				FSD2CpuController* Cs[2] = { &CA, &CB };
				for (int32 w = 0; w < 2; ++w)
				{
					const uint8 Id = Cs[w]->GetActionId();
					if (Id && Id != LastId[w]) ++Starts.FindOrAdd(Id);
					LastId[w] = Id;
					const int32 Mo = F[w]->Runner.Id;
					if (Mo != Prev[w])
					{
						if (Mo == 0x686) { ++DoorCrash; if (FirstDoor < 0) FirstDoor = Tick; }
						if (Mo == 0x687) { ++Climbs; if (FirstClimb < 0) FirstClimb = Tick; }
						if (Mo == 0x688) ++Downs;
						if (Mo == 0x68D || Mo == 0x68E) ++Staggers;
						if (Mo == 0x294 && F[w]->Location == 1 && Prev[w] != 0x294) ++RoofFalls;
						if (Mo == 0x68A && F[w]->Runner.Sel == 0) { ++Crashes; if (FirstCrash < 0) FirstCrash = Tick; }
						if (Mo == 0x5E4) ++PanelPicks;
						if ((uint32)(Mo - 0xDAC) < 200 && F[w]->Location == 10) ++Dives;
					}
					Prev[w] = Mo;
					RoofTicks += F[w]->Location == 10;
				}
			}
			FString Hist;
			Starts.KeySort([](int32 L, int32 R) { return L < R; });
			for (const auto& KV : Starts) Hist += FString::Printf(TEXT("%x:%d "), KV.Key, KV.Value);
			Info(FString::Printf(TEXT("cell CPU match actions: %s"), *Hist));
			Info(FString::Printf(TEXT("cell CPU match: %d ticks, result %d, door crashes %d (first %d), doors out %d%d%d%d, climbs %d (first %d), climb-downs %d, roof ticks %d, edge staggers %d, falls %d, roof crashes %d (first %d), pick-ups %d, roof dives %d"),
				Tick, (int32)M.Ref.Result, DoorCrash, FirstDoor, Cell.Door[0], Cell.Door[1], Cell.Door[2], Cell.Door[3], Climbs, FirstClimb, Downs, RoofTicks,
				Staggers, RoofFalls, Crashes, FirstCrash, PanelPicks, Dives));
			Info(TEXT("cell CPU match recomp rec_cpu2: 4 doors out by ~8065, climbs at 7423 / 8161, ~9000 ticks on the roof, edge staggers, the roof crash at 17040, TIME-UP at 27000"));
			Check(DoorCrash > 0 && Climbs > 0 && RoofTicks > 0, FString::Printf(TEXT("cell: CPU vs CPU - doors crashed through (%d), the cell climbed (%d), time on the roof (%d)"), DoorCrash, Climbs, RoofTicks));
		}
	}

	/** HELL IN A CELL, a human standing on the roof (pad idle) and the CPU (A) in the ring / on the floor: the CPU must get up
	 *  to him (EvalCage 0 -> 0x3C out through a door, EvalCage 1 -> 0x3F climb) the way SD2's CPU does
	 *  (RE/dumps/cell/exp_roofhuman_*.json, RE/tools/cell_capture/e_roofhuman.py: out through a door, the floor walk, back in
	 *  through an open door now and then, up the wall away from a door), not run in and out of the doors forever.
	 *  bLog: every change of the CPU's action / override / motion / location per tick (-aicellroof -aicellrooflog) */
	struct FCellRoofRun
	{
		static FSD2MatchRules& Rules()
		{
			static FSD2MatchRules R;
			R.Falls = ESD2FallRule::InTheRing;
			R.bKnockOuts = false;
			R.bRopeBreaks = false;
			R.bRingOutCount = false;
			R.bSubmissions = false;
			R.bCage = true;
			R.bNoExits = true;
			R.bCell = true;
			return R;
		}
		FMatch M;
		FSD2Cell Cell;
		TArray<TUniquePtr<FSD2CellPanel>> Panels;
		FSD2AiShared Sh;
		FSD2CpuController CA;
		uint16 PrevA = 0;

		bool Setup(const TCHAR* CpuFile, int32 Diff, int32 RngIndex, uint8 Doors)
		{
			M.AFile = CpuFile;
			M.BFile = TEXT("TheRock");
			if (!M.Setup(-1200, 1200, 3072, 1024, 0))
			{
				return false;
			}
			M.RefRules = &Rules();
			M.Cage = &Cell;
			for (FSD2Fighter* F : { &M.A, &M.B })
			{
				F->Rules = &Rules();
				F->Everyone = { &M.A, &M.B };
				F->Cell = &Cell;
				F->ApplyRuleMovesetPatches();
				SD2SwapCageMoves(*F, TEXT("MT_HellInACell"));
			}
			M.Props = { &M.TableL, &M.TableR };
			for (int32 i = 0; i < 5; ++i)
			{
				Panels.Add(MakeUnique<FSD2CellPanel>(i));
				FSD2CellPanel* P = Panels.Last().Get();
				Cell.Panels[i] = P;
				M.Props.Insert(P, i);
			}
			for (FSD2Prop* P : M.Props)
			{
				P->bCageRules = true;
			}
			for (int32 d = 0; d < 4; ++d)
			{
				if (Doors & (1 << d)) Cell.KnockDoorOut(d);
			}
			for (int32 t = 0; t < 150; ++t)                          // let knocked-out panels come to rest
			{
				Cell.Tick({ &M.A, &M.B }, M.Props);
				for (FSD2Prop* P : M.Props) P->GameFrame({ &M.A, &M.B });
			}
			Sh.Referee = &M.Ref;
			Sh.Setup = FSD2AiMatchSetup::FromRules(Rules(), Diff);
			Sh.Rng.Index = RngIndex;
			Sh.Rng.Lcg = (uint32)RngIndex * 2654435761u;
			M.A.SharedRng = &Sh.Rng;
			M.B.SharedRng = &Sh.Rng;
			CA.Init(M.A, nullptr, Diff);
			CA.SetShared(&Sh);
			return true;
		}

		struct FResult { int32 Up = -1; int32 Crashes = 0; int32 Enters = 0; int32 Ticks = 0; int32 After[4] = { 0, 0, 0, 0 }; FString Acts, Events; };

		/** one trial: the CPU placed at (AX, AZ) (ring or floor), the human (B, pad idle) on the roof at (BX, BZ); runs
		 *  until the CPU stands on the roof (location 10) or MaxT ticks */
		FResult Trial(int32 AX, int32 AZ, int32 BX, int32 BZ, int32 MaxT, bool bLog, int32 LogId)
		{
			FResult R;
			for (int32 k = 0; k < 4; ++k)
			{
				M.A.Hp[k] = 100;
				M.B.Hp[k] = 100;
			}
			for (FSD2Fighter* F : { &M.A, &M.B })
			{
				F->Stun = 0;
				F->PlayMotion(F->IdleMotion());
				F->State = ESD2FighterState::Free;
			}
			Stage(M.A, AX, AZ, 0);
			M.B.DebugPlaceRoof(BX, BZ, 0x800);
			M.B.Stun = 0;
			M.B.PlayMotion(M.B.IdleMotion());
			M.B.State = ESD2FighterState::Free;
			int32 PrevMo = -1, PrevLoc = -1, PrevAct = -1, PrevOvr = -1;
			bool bAfterCrash = false;
			TMap<int32, int32> Acts;
			for (int32 t = 0; t < MaxT && (R.Up < 0 || t < R.Up + 200); ++t)          // (200 more ticks on the roof, as the recomp's trials)
			{
				const uint16 PadA = CA.Tick(0);
				M.Step(PadA, PadA & ~PrevA, 0, 0);
				Sh.EndFrame();
				PrevA = PadA;
				R.Ticks = t;
				const int32 Mo = M.A.Runner.Id;
				const int32 Act = CA.GetActionId(), Ovr = CA.GetOverrideId();
				if (Act && Act != PrevAct) ++Acts.FindOrAdd(Act);
				if (Act && Act != PrevAct)
				{
					R.Events += FString::Printf(TEXT("%d:a%02x "), t, Act);
					if (bAfterCrash && Act != 0x53)
					{
						++R.After[Act == 0x3F ? 0 : Act == 0x21 ? 1 : Act == 0x01 ? 2 : 3];   // the first choice after a door crash
						bAfterCrash = false;
					}
				}
				bAfterCrash |= Mo == 0x686;
				if (Mo != PrevMo && (Mo == 0x686 || Mo == 0x687 || Mo == 0x33 || Mo == M.A.Moveset[72] || Mo == 0x74 || Mo == 0x15))
				{
					R.Events += FString::Printf(TEXT("%d:%x(%d,%d) "), t, Mo, M.A.Loco.X, M.A.Loco.Z);
				}
				if (Mo != PrevMo)
				{
					R.Crashes += Mo == 0x686;
					R.Enters += Mo == M.A.Moveset[72] || Mo == 0x74;
				}
				if (bLog && (Mo != PrevMo || M.A.Location != PrevLoc || Act != PrevAct || Ovr != PrevOvr))
				{
					Info(FString::Printf(TEXT("cellroof %d t=%4d act %02x/%02x ovr %02x sit %03x pad %04x | %s"), LogId, t, Act, CA.GetActionParam(), Ovr,
						CA.GetSituation(), PadA, *M.A.DebugString()));
				}
				PrevMo = Mo;
				PrevLoc = M.A.Location;
				PrevAct = Act;
				PrevOvr = Ovr;
				if (M.A.Location == 10 && R.Up < 0) R.Up = t;
			}
			Acts.KeySort([](int32 L, int32 Rr) { return L < Rr; });
			for (const auto& KV : Acts) R.Acts += FString::Printf(TEXT("%x:%d "), KV.Key, KV.Value);
			return R;
		}

		FString Doors() const { return FString::Printf(TEXT("%d%d%d%d"), Cell.Door[0], Cell.Door[1], Cell.Door[2], Cell.Door[3]); }
	};

	void TestAiCellRoof(bool bLog)
	{
		FSD2MotionLibrary::Get().EnsureLoaded();

		// ---- the roster x difficulty x start (ring / floor) x door states
		{
			const TCHAR* Files[] = { TEXT("TheRock"), TEXT("StoneCold"), TEXT("TheUndertaker"),
				TEXT("KurtAngle"), TEXT("EddieGuerrero"), TEXT("JeffHardy") };
			const int32 Starts[3][2] = { { -1200, 0 }, { 5200, 1500 }, { -900, -5600 } };
			const int32 Roofs[3][2] = { { 1400, 2600 }, { -2200, 400 }, { 300, -2000 } };
			const uint8 DoorSets[4] = { 0x0, 0x5, 0xF, 0x2 };
			int32 Worst = 0, Stuck = 0, n = 0;
			FString Fails;
			for (const TCHAR* File : Files)
			{
				for (int32 Diff = 0; Diff < 3; ++Diff)
				{
					for (int32 s = 0; s < 3; ++s, ++n)
					{
						const int32 r = (n / 3 + s) % 3;
						const uint8 D = DoorSets[n % 4];
						TUniquePtr<FCellRoofRun> Run = MakeUnique<FCellRoofRun>();
						if (!Run->Setup(File, Diff, 17 + n * 5, D))
						{
							Check(false, TEXT("AI cell roof: fighters"));
							return;
						}
						const FCellRoofRun::FResult R = Run->Trial(Starts[s][0], Starts[s][1], Roofs[r][0], Roofs[r][1], 15000, bLog && n < 4, n);
						Info(FString::Printf(TEXT("AI cell roof case %2d %s diff %d CPU (%d,%d) human roof (%d,%d) doors %x: on the roof at %d, door crashes %d, in %d, doors now %s | acts %s"),
							n, File, Diff, Starts[s][0], Starts[s][1], Roofs[r][0], Roofs[r][1], D, R.Up, R.Crashes, R.Enters, *Run->Doors(), *R.Acts));
						if (R.Up < 0)
						{
							++Stuck;
							Fails += FString::Printf(TEXT(" %d"), n);
						}
						Worst = FMath::Max(Worst, R.Up);
					}
				}
			}
			Check(Stuck == 0, FString::Printf(TEXT("AI cell roof: the CPU gets up to a human on the roof in every case (54 cases, slowest %d ticks; stuck in%s)"), Worst, *Fails));
		}

		// ---- the recomp's experiments (RE/tools/cell_capture/e_roofhuman.py, RE/dumps/cell/exp_roofhuman_a/b.json): The Undertaker
		// (CPU, difficulty 1) vs The Rock standing idle on the roof, trials in a row (each re-stages both, the doors stay as the
		// trials leave them), every one until the CPU stands on the roof. SD2's own CPU loops through the doors: it runs out
		// through the door opposite the human (0x3C), then on the floor 0x3F (proposed first by EvalCage 1, 31 / 256 a tick
		// against 12 / 256 for the taunt and 0x21) walks straight at the cell from where 0x686 dropped him - in line with that
		// door - and its R1 at an open door is the way in (MS[72], FUN_80047850), not the climb; only 0x21 (the orbit) or a
		// landing more than 800 off the door's middle ends it. Recomp: set a (doors closed at the start, 8 trials) 3371 ticks,
		// 11 crashes, 4 entries; set b (all four doors out, 7 trials) 6573 ticks, 28 crashes, 21 entries, worst trial 8 crashes
		// (1882 ticks).
		struct FSet { const TCHAR* Name; uint8 Doors; TArray<FIntVector4> T; int32 RecTicks, RecCrashes, RecEnters; };
		const FSet Sets[2] = {
			{ TEXT("a"), 0x0, { { -1200, 0, 1400, 2600 }, { 0, 1500, -2200, 400 }, { 800, -800, 300, -2000 }, { 1200, 0, 1400, 2600 },
				{ -300, 600, 2300, -300 }, { 5200, 1500, -2200, 400 }, { 0, 0, 0, 2400 }, { -1500, -1500, -2400, -2400 } }, 3371, 11, 4 },
			{ TEXT("b"), 0xF, { { -1200, 0, 1400, 2600 }, { 0, 1500, -2200, 400 }, { 800, -800, 300, -2000 }, { 1200, 0, 1400, 2600 },
				{ -300, 600, 2300, -300 }, { 0, 0, 0, 2400 }, { -1500, -1500, -2400, -2400 } }, 6573, 28, 21 },
		};
		constexpr int32 Runs = 24;
		int32 AllCrashes = 0, AllEnters = 0, AllUp = 0, AllTrials = 0, After[4] = { 0, 0, 0, 0 };
		for (const FSet& Set : Sets)
		{
			int32 Up = 0, Ticks = 0, Crashes = 0, Enters = 0, Trials = 0, WorstCrashes = 0, WorstTicks = 0;
			for (int32 Seed = 0; Seed < Runs; ++Seed)
			{
				TUniquePtr<FCellRoofRun> Run = MakeUnique<FCellRoofRun>();
				if (!Run->Setup(TEXT("TheUndertaker"), 1, Seed * 37 + 5, Set.Doors))
				{
					Check(false, TEXT("AI cell roof: fighters"));
					return;
				}
				for (int32 i = 0; i < Set.T.Num(); ++i)
				{
					const FIntVector4& K = Set.T[i];
					const FCellRoofRun::FResult R = Run->Trial(K.X, K.Y, K.Z, K.W, 15000, false, i);     // (a long row of crashes is rare, not wrong)
					++Trials;
					Up += R.Up >= 0;
					Ticks += R.Up >= 0 ? R.Up : R.Ticks;
					Crashes += R.Crashes;
					Enters += R.Enters;
					WorstCrashes = FMath::Max(WorstCrashes, R.Crashes);
					WorstTicks = FMath::Max(WorstTicks, R.Up);
					for (int32 k = 0; k < 4; ++k) After[k] += R.After[k];
					if (bLog && Seed < 3)
					{
						Info(FString::Printf(TEXT("cellroof set %s seed %d trial %d up %d crashes %d in %d doors %s: %s"), Set.Name, Seed, i, R.Up, R.Crashes, R.Enters, *Run->Doors(), *R.Events));
					}
				}
			}
			AllCrashes += Crashes;
			AllEnters += Enters;
			AllUp += Up;
			AllTrials += Trials;
			Info(FString::Printf(TEXT("AI cell roof, recomp set %s x%d: %d / %d trials up; per set %.0f ticks, %.1f door crashes, %.1f entries (worst trial %d crashes, %d ticks) | recomp: %d ticks, %d crashes, %d entries"),
				Set.Name, Runs, Up, Trials, Ticks / (double)Runs, Crashes / (double)Runs, Enters / (double)Runs, WorstCrashes, WorstTicks, Set.RecTicks, Set.RecCrashes, Set.RecEnters));
			// every trial ends with the CPU on the roof; set b (all doors out: the most door traffic) within a factor of 2 of the
			// recomp's run (set a's recomp run is one short sample - 0x21 came first on half of its crashes - so only its
			// per-crash rate counts, below)
			const double C = Crashes / (double)Runs, E = Enters / (double)Runs, T = Ticks / (double)Runs;
			const bool bNear = Set.Doors == 0 || (C > Set.RecCrashes * 0.5 && C < Set.RecCrashes * 2.0 && E > Set.RecEnters * 0.5
				&& E < Set.RecEnters * 2.0 && T > Set.RecTicks * 0.5 && T < Set.RecTicks * 2.0);
			Check(Up == Trials && bNear,
				FString::Printf(TEXT("AI cell roof: recomp set %s - the CPU always gets up, with SD2's door traffic (%.1f crashes / %.1f entries / %.0f ticks vs %d / %d / %d)"),
					Set.Name, C, E, T, Set.RecCrashes, Set.RecEnters, Set.RecTicks));
		}
		// the first choice after a door crash, EvalCage 1's three proposals: recomp 21 x 0x3F, 10 x 0x21, 8 taunts (sets a + b, 39 crashes, 25 entries)
		const int32 Choices = FMath::Max(1, After[0] + After[1] + After[2] + After[3]);
		Info(FString::Printf(TEXT("AI cell roof: first choice after a door crash 0x3F %d, 0x21 %d, taunt %d, other %d; entries per crash %.2f (recomp 21 / 10 / 8, 0.64)"),
			After[0], After[1], After[2], After[3], AllEnters / (double)FMath::Max(1, AllCrashes)));
		const double PerCrash = AllEnters / (double)FMath::Max(1, AllCrashes);
		Check(After[3] == 0 && After[0] * 100 / Choices > 45 && After[0] * 100 / Choices < 80 && PerCrash > 0.45 && PerCrash < 0.85,
			FString::Printf(TEXT("AI cell roof: after a door crash the CPU picks 0x3F / 0x21 / a taunt as EvalCage 1 rolls them (0x3F first %d %%, recomp 54 %%) and comes back in through the door as often as SD2 (%.2f per crash, recomp 0.64)"),
				After[0] * 100 / Choices, PerCrash));
	}

	/** the winner screen (FUN_800186A0, RE/winner_screen_findings.md): every ported wrestler's victory pose starts with
	 *  him at the ring centre (anchor 0, 0 on the mat, facing 0, root offset 0) wherever the match ended, spawns its own
	 *  camera track when SD2 has one (sel 50..54, role 0), and never jumps; a MOT/WIN pose ends the screen with its
	 *  last frame (no return to idle, no slide back to the centre), anything else runs the 500 frames */
	void TestWinnerPoses()
	{
		struct FCase { const TCHAR* Name; const TCHAR* File; int32 Pose; bool bCamera; };
		const FCase Cases[] = {
			{ TEXT("Rock"), TEXT("TheRock"), 0x8AA, true },
			{ TEXT("Austin"), TEXT("StoneCold"), 0x898, true },
			{ TEXT("Undertaker"), TEXT("TheUndertaker"), 0x8AC, true },
			{ TEXT("Triple H"), TEXT("TripleH"), 0x8B4, true },
			{ TEXT("Kurt"), TEXT("KurtAngle"), 0x8C2, true },
			{ TEXT("Eddie"), TEXT("EddieGuerrero"), 0x78B, false },
			{ TEXT("Jeff"), TEXT("JeffHardy"), 0x8C4, true },
		};
		const FSD2MotionLibrary& Lib = FSD2MotionLibrary::Get();
		for (const FCase& C : Cases)
		{
			FMatch M;
			M.AFile = C.File;
			M.BFile = FString(C.File) == TEXT("StoneCold") ? TEXT("TheRock") : TEXT("StoneCold");
			if (!M.Setup(-400, 400))
			{
				Check(false, FString::Printf(TEXT("winner pose %s: setup"), C.Name));
				continue;
			}
			// the match ended away from the centre, mid-motion (a cover: root offset not committed)
			Stage(M.A, 1700, -1100, 0x500, 0x47E);
			for (int32 t = 0; t < 12; ++t)
			{
				M.Step();
			}
			TArray<FIntVector> Cams;                                  // id, var, sel of the mover at each motion start
			M.A.OnMotionCamera = [&M, &Cams](int32 Id, int32 Var, int32) { Cams.Add(FIntVector(Id, Var, M.A.Runner.Sel)); };

			FSD2Rng Rng;
			while ((FSD2Rng(Rng).Next() & 3) != 2)                    // (the corner his pose has in mind is drawn)
			{
				++Rng.Index;
			}
			M.A.SharedRng = &Rng;
			FSD2MatchEnding Ending;
			Ending.BeginWinners({ &M.A, &M.B }, 0, ESD2MatchResult::Pinfall, FSD2MatchRules::Default());
			const FVector Root0 = M.A.RootWorld();
			const int32 Pose = M.A.Moveset.IsValidIndex(68) ? M.A.Moveset[68] & 0x7FFF : -1;
			Check(Pose == C.Pose && M.A.Runner.Id == Pose && M.A.Runner.Frame == 0 && M.A.Runner.Sel == 0 && M.A.State == ESD2FighterState::Action,
				FString::Printf(TEXT("winner pose %s: MS[68] %x (SD2 %x) started: %s"), C.Name, Pose, C.Pose, *M.A.DebugString()));
			Check(M.A.Loco.X == 0 && M.A.Loco.Z == 0 && M.A.AnchorY == SD2::MatY && M.A.Loco.Facing == 0 && M.A.Location == 0
				&& FMath::Abs(Root0.X) < 1.0 && FMath::Abs(Root0.Z) < 1.0 && M.A.CornerIdx == 2 && M.A.RopeSide == 2,
				FString::Printf(TEXT("winner pose %s: at the centre before its first frame (anchor %d %d %d facing %d, root (%.0f, %.0f), side %d corner %d)"),
					C.Name, M.A.Loco.X, M.A.Loco.Z, M.A.AnchorY, M.A.Loco.Facing, Root0.X, Root0.Z, M.A.RopeSide, M.A.CornerIdx));
			const bool bTrack = Pose < 7000 && Lib.Exists(Pose, 0, 50);
			Check(bTrack == C.bCamera && Cams.Contains(FIntVector(Pose, 0, 0)),
				FString::Printf(TEXT("winner pose %s: its camera shot spawned at the pose start (role 0): track sel 50 %d (SD2 %d), %d motion starts seen"),
					C.Name, bTrack, C.bCamera, Cams.Num()));

			// the screen, tick by tick (FUN_800186A0's loop: the check, then a game frame)
			const bool bWinPose = USD2GameData::GetMatchEnd()->EndsWithThePose(Pose);
			const int32 Frames = Lib.NumFrames(Pose, 0, 0);
			int32 Ticks = 0, LeftPose = -1;
			double MaxJump = 0.0;
			FString JumpAt, CutJumps;
			FVector Prev = M.A.BoneT[0];
			for (; Ticks < 1500; ++Ticks)
			{
				if (Ending.IsOver(0))
				{
					break;
				}
				M.Step();
				Ending.Tick([](const FSD2TimedSound&) {});
				if (LeftPose < 0 && M.A.Runner.Id != Pose)
				{
					LeftPose = Ticks;
				}
				// an authored jump of the root (a key of 1 frame) on a frame where every camera track of the pose cuts too
				// (a key of 0 / 1 frame: 0x898 f139, 0x8C2 f163) is a cut in the pose, as in SD2; anything else is a jump
				bool bCameraCut = bTrack;
				for (int32 Sel = 50; Sel < 55 && bCameraCut; ++Sel)
				{
					int32 Len = 0;
					const uint8* K = Lib.Exists(Pose, 0, Sel) ? Lib.GetFrame(Pose, 0, Sel, Ticks, Len) : nullptr;
					bCameraCut = !Lib.Exists(Pose, 0, Sel) || (K && Len >= 10 && K[0] <= 1);
				}
				const double Jump = FVector2D(M.A.BoneT[0].X - Prev.X, M.A.BoneT[0].Z - Prev.Z).Size();
				if (Jump > 250.0 && bCameraCut)
				{
					CutJumps += FString::Printf(TEXT(" f%d:%.0f"), Ticks, Jump);
				}
				else if (Ticks > 0 && Jump > MaxJump)                // (tick 0: a pose's own corner snap, 54 04 / 05)
				{
					MaxJump = Jump;
					JumpAt = M.A.DebugString();
				}
				Prev = M.A.BoneT[0];
			}
			if (bWinPose)
			{
				Check(Ticks == Frames && LeftPose < 0,
					FString::Printf(TEXT("winner pose %s: the screen ends with the pose (%d ticks, %d frames), never back to idle (left at %d)"),
						C.Name, Ticks, Frames, LeftPose));
			}
			else
			{
				Check(Ticks == 501 && LeftPose >= Frames - 1,
					FString::Printf(TEXT("winner pose %s: not a WIN pose: the 500-frame screen (%d ticks), idle after the pose (left at %d of %d)"),
						C.Name, Ticks, LeftPose, Frames));
			}
			Check(MaxJump < 250.0, FString::Printf(TEXT("winner pose %s: no jump on the winner screen (largest pelvis move %.0f / tick at %s; under a camera cut:%s)"),
				C.Name, MaxJump, *JumpAt, CutJumps.IsEmpty() ? TEXT(" none") : *CutJumps));
			if (Pose == 0x8AC)
			{
				// recomp (RE/dumps/winner_capture/pose_taker): he walks the ring on the anchor (0, 0) and ends at root
				// (457, 1207), where the screen ends
				const FVector R = M.A.RootWorld();
				Check(M.A.Loco.X == 0 && M.A.Loco.Z == 0 && FMath::Abs(R.X - 457) <= 2 && FMath::Abs(R.Z - 1207) <= 2,
					FString::Printf(TEXT("winner pose %s: last frame like the recomp: anchor (%d, %d) root (%.0f, %.0f) (recomp 0, 0 / 457, 1207)"),
						C.Name, M.A.Loco.X, M.A.Loco.Z, R.X, R.Z));
			}
		}
	}

	/** all 43 victory poses against the real game's winners' screen (RE/tools/replay_capture/rec_winners.py): Stone Cold does each of them; in
	 *  every tick the frame, where he stands and the 23 points of his body are the recorded ones */
	void TestRecordedWinnerPoses()
	{
		TArray<FString> Lines;
		if (!FFileHelper::LoadFileToStringArray(Lines, *SD2RecordedFile(TEXT("work/replay/winposes.txt"))))
		{
			Info(TEXT("winnerposes: no RE/work/replay/winposes.txt (RE/tools/replay_capture/rec_winners.py writes it)"));
			return;
		}
		int32 Poses = 0, AllTicks = 0;
		for (int32 l = 0; l < Lines.Num();)
		{
			TArray<FString> Head;
			Lines[l++].ParseIntoArray(Head, TEXT(" "));
			if (Head.Num() != 3)
			{
				break;
			}
			const int32 Pose = FParse::HexNumber(*Head[1].Left(3)), Num = FCString::Atoi(*Head[2]);
			// whose own it is not: "8A1/1" is what the second of a team does, and the cage and the cell have theirs
			const int32 Member = Head[1].Len() > 4 ? FCString::Atoi(*Head[1].Mid(4)) : 0;
			const USD2MatchEndData* End = USD2GameData::GetMatchEnd();
			const bool bTeam = End && Pose == End->TeamPose, bEscape = End && Pose == End->EscapePose, bCell = End && Pose == End->CellPose;
			FSD2MatchRules Rules = FSD2MatchRules::Default();
			Rules.bCell = bCell;
			TArray<TArray<int32>> Want;
			for (int32 t = 0; t < Num && Lines.IsValidIndex(l); ++t, ++l)
			{
				TArray<FString> Words;
				Lines[l].ParseIntoArray(Words, TEXT(" "));
				TArray<int32>& Row = Want.AddDefaulted_GetRef();
				for (const FString& W : Words)
				{
					Row.Add(FCString::Atoi(*W));
				}
			}
			// (which frame of his stance he was in when the match was over, the recording does not say: the pose blends in from there)
			TUniquePtr<FMatch> Found, Others;
			FSD2Rng Rng;
			FSD2MatchEnding Ending;
			for (int32 Later = 0; Later < 90; ++Later)
			{
				Found = MakeUnique<FMatch>();
				FMatch& T = *Found;
				T.AFile = !bTeam ? TEXT("StoneCold") : Member == 0 ? TEXT("TheUndertaker") : Member == 1 ? TEXT("TripleH") : TEXT("TheRock");      // (as recorded)
				T.BFile = TEXT("TheUndertaker");
				if (Want.Num() < 4 || !T.Setup(-400, 400) || T.A.Moveset.Num() <= 68)
				{
					Found.Reset();
					break;
				}
				for (int32 t = 0; t < 120 + Later; ++t)
				{
					T.Step();
				}
				if (!bTeam && !bEscape && !bCell)
				{
					T.A.Moveset[68] = Pose;
				}
				TArray<FSD2Fighter*> Men = { &T.A, &T.B };
				if (bTeam)
				{
					Others = MakeUnique<FMatch>();
					Others->Setup(-400, 400);
					Men = { &T.B, &Others->A, &Others->B };
					Men.Insert(&T.A, 1 + Member);
					T.B.Team = 0;
					for (int32 k = 1; k < Men.Num(); ++k)
					{
						Men[k]->Team = 1;
					}
				}
				if (bEscape || bCell)
				{
					// (he stands at the side he comes out of)
					T.A.RopeSide = Want[0][5];
					T.A.Loco.X = Want[0][5] == 1 ? -2280 : Want[0][5] == 3 ? 2280 : 0;
					T.A.Loco.Z = Want[0][5] == 0 ? -2280 : Want[0][5] == 2 ? 2280 : 0;
				}
				auto Begin = [&]
				{
					Rng = FSD2Rng();
					while ((FSD2Rng(Rng).Next() & 3) != Want[0][6])
					{
						++Rng.Index;
					}
					T.A.SharedRng = Men[bTeam ? 1 : 0]->SharedRng = &Rng;       // (the first of the winners draws the corner)
					Ending = FSD2MatchEnding();
					Ending.BeginWinners(Men, bTeam ? 1 : 0, bEscape ? ESD2MatchResult::Special : ESD2MatchResult::Pinfall, Rules);
				};
				Begin();
				const FSD2MotionRunner Start = T.A.Runner;
				bool bThis = true;
				for (int32 t = 0; t < 4 && bThis; ++t)
				{
					T.Step();
					TArray<FSD2Sphere> Points;
					T.A.BuildBodySpheres(Points);
					for (int32 i = 0; i < Points.Num() * 3 && bThis; ++i)
					{
						bThis = Want[t].IsValidIndex(7 + i) && FMath::FloorToInt32(Points[i / 3].Center[i % 3]) == Want[t][7 + i];
					}
				}
				if (bThis || Later == 89)
				{
					T.A.Runner = Start;
					Begin();
					T.A.Runner.Pose = Start.Pose;
					break;
				}
			}
			if (!Found)
			{
				Check(false, FString::Printf(TEXT("victory pose %x: setup"), Pose));
				continue;
			}
			FMatch& M = *Found;
			int32 Ticks = 0, Wrong = 0, Off = 0;
			FString First;
			for (; Ticks < Want.Num() && !Ending.IsOver(0); ++Ticks)
			{
				M.Step();
				Ending.Tick([](const FSD2TimedSound&) {});
				const TArray<int32>& Row = Want[Ticks];
				const int32 Got[] = { M.A.Runner.Frame, M.A.Loco.X, M.A.Loco.Z, M.A.AnchorY, M.A.Loco.Facing & 0xFFF, M.A.RopeSide, M.A.CornerIdx };
				for (int32 i = 0; i < UE_ARRAY_COUNT(Got); ++i)
				{
					if (Got[i] != (i == 4 ? Row[i] & 0xFFF : Row[i]))
					{
						Wrong++;
						if (First.IsEmpty())
						{
							First = FString::Printf(TEXT(" (tick %d frame %d: value %d is %d, SD2 %d)"), Ticks, M.A.Runner.Frame, i, Got[i], Row[i]);
						}
					}
				}
				TArray<FSD2Sphere> Points;
				M.A.BuildBodySpheres(Points);
				bool bOff = Points.Num() * 3 + 7 != Row.Num();
				FString Where;
				for (int32 i = 0; i < Points.Num() * 3 && !bOff; ++i)
				{
					const int32 Mine = FMath::FloorToInt32(Points[i / 3].Center[i % 3]);
					if (Mine != Row[7 + i])
					{
						bOff = true;
						Where = FString::Printf(TEXT(" (tick %d frame %d: point %d %c is %d, SD2 %d)"), Ticks, M.A.Runner.Frame, i / 3, TEXT("xyz")[i % 3], Mine, Row[7 + i]);
					}
				}
				Off += bOff;
				if (bOff && First.IsEmpty())
				{
					First = Where;
				}
			}
			Check(Wrong == 0 && Off == 0 && Ticks == Want.Num(), FString::Printf(TEXT("victory pose %s: %d of %d ticks, %d values and %d bodies other than SD2's%s"),
				*Head[1], Ticks, Want.Num(), Wrong, Off, *First));
			++Poses;
			AllTicks += Ticks;
		}
		Info(FString::Printf(TEXT("winnerposes: %d recorded poses, %d ticks"), Poses, AllTicks));
	}

#include "SD2/Tests/SD2OurMatchTests.inl"
#include "SD2/Tests/SD2DisqualificationTests.inl"
}

USD2CombatTestCommandlet::USD2CombatTestCommandlet()
{
	IsEditor = WITH_EDITOR;                      // (it runs in the packaged game too, on the cooked data)
	IsClient = false;
	IsServer = false;
	LogToConsole = true;
}

namespace
{
	/** one group of the suite: its name (-only=name,name or just -name), its run time in seconds on the project's PC (how
	 *  -part=i/n splits the suite; the run prints the real times) and its tests. bLog: the per-frame log was asked for with
	 *  -<name>log */
#include "SD2/Tests/SD2LocomotionTests.inl"

	struct FTestGroup
	{
		const TCHAR* Name;
		float Seconds;
		TFunction<void(const FString& Params, bool bLog)> Run;
		bool bInSuite = true;
		/** laid beside the original, with its mistakes and its locks; else the game as the port plays it (as all of them do with -ourgame) */
		bool bLikeTheOriginal = true;
	};

	TArray<FTestGroup> TestGroups()
	{
		TArray<FTestGroup> G;
		auto Add = [&G](const TCHAR* Name, float Seconds, TFunction<void(const FString&, bool)> Run, bool bInSuite = true)
		{
			G.Add({ Name, Seconds, MoveTemp(Run), bInSuite });
		};
		auto AddOurs = [&G](const TCHAR* Name, float Seconds, TFunction<void(const FString&, bool)> Run)
		{
			G.Add({ Name, Seconds, MoveTemp(Run), true, false });
		};
		Add(TEXT("decoder"), 1, [](const FString& Params, bool)
		{
			FString Ref = SD2RecordedFile(TEXT("dumps/ref_pose.json"));
			FParse::Value(*Params, TEXT("ref="), Ref);
			TestDecoder(Ref);
		});
		Add(TEXT("conversion"), 1, [](const FString&, bool) { TestConversion(); });
		Add(TEXT("fights"), 1, [](const FString&, bool) { TestFights(); });
		Add(TEXT("corners"), 1, [](const FString&, bool) { TestCornersAndRopes(); });
		Add(TEXT("locomotion"), 1, [](const FString&, bool) { TestLocomotion(); });
		Add(TEXT("cornerruns"), 1, [](const FString&, bool) { TestRopeRollsAndCornerRuns(); });
		Add(TEXT("pins"), 1, [](const FString&, bool) { TestPinsAndTurnOver(); });
		Add(TEXT("floorprops"), 1, [](const FString&, bool) { TestFloorProps(); });
		Add(TEXT("pickups"), 1, [](const FString&, bool) { TestPickUpDaze(); TestSellPickUp(); });
		Add(TEXT("parts"), 1, [](const FString&, bool) { TestParts(); TestThrownOff(); });
		Add(TEXT("roster"), 1, [](const FString&, bool) { TestRoster(); });
		Add(TEXT("looks"), 1, [](const FString&, bool) { SD2TestLooks(Check, Info); });         // every costume's meshes
		Add(TEXT("posescan"), 30, [](const FString&, bool) { SD2TestPoseScan(Check, Info); });  // every motion on every body: nothing squishes / flips
		Add(TEXT("dives"), 1, [](const FString&, bool) { TestDives(); });
		Add(TEXT("ropedives"), 1, [](const FString&, bool bLog) { TestRopeDives(bLog); });       // the running dives to the outside
		Add(TEXT("grabs"), 1, [](const FString&, bool bLog) { TestGrabContacts(bLog); });
		Add(TEXT("entrances"), 1, [](const FString&, bool) { TestEntranceLights(); TestEntranceLightsLive(); TestEntranceCuts(); });
		Add(TEXT("entranceplan"), 1, [](const FString&, bool) { TestEntrancePlan(); });           // who comes out with whom
		Add(TEXT("surfacesounds"), 1, [](const FString&, bool) { TestSurfaceSounds(); });
		Add(TEXT("countout"), 1, [](const FString&, bool) { TestCountOut(); });
		Add(TEXT("ringskirt"), 1, [](const FString&, bool) { TestRingSkirt(); });
		Add(TEXT("crowd"), 1, [](const FString&, bool) { TestCrowd(); TestCrowdSigns(); });
		Add(TEXT("hair"), 1, [](const FString&, bool) { TestHair(); });
		Add(TEXT("reversals"), 1, [](const FString& Params, bool) { bRevLog = FParse::Param(*Params, TEXT("revlog")); TestReversals(); });
		Add(TEXT("groundreversals"), 1, [](const FString&, bool) { TestGroundReversalsRoster(); });
		Add(TEXT("aiunits"), 1, [](const FString&, bool) { TestAiUnits(); });
		Add(TEXT("aireplay"), 1, [](const FString&, bool) { TestAiReplay(); });
		Add(TEXT("aismoke"), 1, [](const FString&, bool) { TestAiSmokeMatch(); });
		Add(TEXT("aitree"), 1, [](const FString&, bool) { TestAiTree(); });
		Add(TEXT("decisions"), 1, [](const FString&, bool) { TestDecisions(); });
		Add(TEXT("aioutside"), 1, [](const FString&, bool) { TestAiOutsideActions(); });
		Add(TEXT("airing"), 1, [](const FString&, bool) { TestAiRingActions(); });
		Add(TEXT("cornertarget"), 1, [](const FString&, bool) { TestAiCornerTarget(); });
		Add(TEXT("aicell"), 1, [](const FString&, bool) { TestAiCell(); });                       // the cell / cage CPU AI
		Add(TEXT("aicellroof"), 1, [](const FString&, bool bLog) { TestAiCellRoof(bLog); });      // the CPU vs a human on the cell roof
		Add(TEXT("ailadder"), 1, [](const FString&, bool) { TestAiLadder(); });                   // the LADDER / TLC TITLE CPU AI (rule C7)
		Add(TEXT("ainav"), 1, [](const FString&, bool) { TestBackstageAiNav(); });                // the backstage AI navigation (region tables)
		Add(TEXT("backstage"), 1, [](const FString&, bool) { TestBackstageStage(); TestThingLight(); TestStageObjects(); });            // backstage collision / locations / stage objects
		Add(TEXT("matchend"), 1, [](const FString&, bool) { TestMatchEnd(); TestRecords(); });                    // the message, the bell, the winners' screen
		Add(TEXT("hud"), 1, [](const FString&, bool) { TestHud(); });                             // what is drawn over a match
		Add(TEXT("pads"), 1, [](const FString&, bool) { TestPads(); });                           // up to four players
		Add(TEXT("pause"), 1, [](const FString&, bool) { TestPause(); });                         // the pause menu, PLAYER'S INDICATOR
		Add(TEXT("options"), 4, [](const FString&, bool) { TestOptions(); });                     // the OPTIONS: every value, and what a match gets of it
		Add(TEXT("tournament"), 1, [](const FString&, bool) { TestTournament(); });              // KING OF THE RING
		AddOurs(TEXT("saves"), 2, [](const FString&, bool) { TestSaves(); });                         // the profile, the saved games and SAVE DATA
		AddOurs(TEXT("teams"), 2, [](const FString&, bool) { TestTeams(); });                       // stables and managers, CREATE A STABLE, CREATE A MANAGER
		AddOurs(TEXT("ourrankings"), 1, [](const FString&, bool) { TestOurRankings(); });
		AddOurs(TEXT("ourmatches"), 2, [](const FString&, bool) { TestOurMatches(); });
		AddOurs(TEXT("fouls"), 4, [](const FString&, bool) { TestDisqualification(); });
		AddOurs(TEXT("ourseason"), 2, [](const FString&, bool) { TestOurSeason(); });             // everything unlocked, without SD2's mistakes
		AddOurs(TEXT("skipped"), 4, [](const FString&, bool) { TestSkippedMatches(); });          // the gauges of a match that is skipped, and Cross
		Add(TEXT("season"), 2, [](const FString&, bool) { TestSeason(); });                       // the SEASON's rules
		Add(TEXT("ppv"), 2, [](const FString&, bool) { TestPpv(); });                             // CREATE A P.P.V.'s
		Add(TEXT("story"), 40, [](const FString&, bool) { TestStory(); });                        // the scenes of its stories
		Add(TEXT("rumble"), 1, [](const FString&, bool) { TestRumble(); });                      // ROYAL RUMBLE
		Add(TEXT("winnerposes"), 1, [](const FString&, bool) { TestWinnerPoses(); TestRecordedWinnerPoses(); });
		Add(TEXT("casket"), 1, [](const FString&, bool) { TestCasketMatch(); });
		Add(TEXT("iquit"), 1, [](const FString&, bool bLog) { TestIQuitMatch(bLog); });
		Add(TEXT("ironman"), 1, [](const FString&, bool bLog) { TestIronManSlobber(bLog); });     // IRON MAN / SLOBBER KNOCKER
		Add(TEXT("runins"), 1, [](const FString&, bool bLog) { TestRunIns(bLog); });              // friends who run in
		Add(TEXT("cell"), 1, [](const FString&, bool) { TestCellMatch(); });
		Add(TEXT("cage"), 1, [](const FString&, bool bLog) { TestCageMatch(bLog); });
		Add(TEXT("ladder"), 1, [](const FString&, bool bLog) { TestLadderMatch(bLog); TestTlcItems(bLog); });
		Add(TEXT("laddercpu"), 1, [](const FString&, bool bLog) { TestLadderCpuMatches(bLog); });
		Add(TEXT("table"), 1, [](const FString&, bool bLog) { TestTableMatch(bLog); });
		Add(TEXT("tablecpu"), 1, [](const FString&, bool bLog) { TestTableCpuMatches(bLog); });
		Add(TEXT("specialref"), 1, [](const FString&, bool) { TestSpecialRefereeCounts(); TestAiReferee(); TestSpecialRefereeCpuMatch(); });
		Add(TEXT("hardcore"), 1, [](const FString&, bool bLog) { TestHardcoreMatch(bLog); TestHardcoreRulesMulti(); });
		Add(TEXT("hardcorecpu"), 1, [](const FString&, bool bLog) { TestHardcoreCpuMatch(bLog); });
		Add(TEXT("exits"), 1, [](const FString&, bool) { TestBackstageExits(); });
		Add(TEXT("replay"), 1, [](const FString& Params, bool bLog) { SD2TestReplay(Params, bLog, Check, Info); });      // recorded matches of the real game
		Add(TEXT("diag"), 1, [](const FString&, bool) { TestDiag(); }, false);
		return G;
	}

	/** the groups this run does: -only=a,b / -a (any group's name as a switch), else the suite, or its part i of n (-part=i/n,
	 *  the same total time per part: the longest groups are dealt out first, each to the part with the least so far) */
	TArray<int32> PickGroups(const TArray<FTestGroup>& Groups, const FString& Params)
	{
		TArray<int32> Out;
		FString Only;
		TArray<FString> Names;
		if (FParse::Value(*Params, TEXT("only="), Only, false))
		{
			Only.ParseIntoArray(Names, TEXT(","));
		}
		for (int32 i = 0; i < Groups.Num(); ++i)
		{
			if (Names.Contains(Groups[i].Name) || FParse::Param(*Params, Groups[i].Name))
			{
				Out.Add(i);
				Names.Remove(Groups[i].Name);
			}
		}
		for (const FString& Unknown : Names)
		{
			Check(false, FString::Printf(TEXT("no test group \"%s\""), *Unknown));
		}
		if (Out.Num() || Names.Num())
		{
			return Out;
		}
		for (int32 i = 0; i < Groups.Num(); ++i)
		{
			if (Groups[i].bInSuite)
			{
				Out.Add(i);
			}
		}
		FString Part, Index, Count;
		if (FParse::Value(*Params, TEXT("part="), Part) && Part.Split(TEXT("/"), &Index, &Count))
		{
			const int32 N = FMath::Max(1, FCString::Atoi(*Count)), Mine = FCString::Atoi(*Index) - 1;
			TArray<int32> ByTime = Out;
			ByTime.StableSort([&Groups](int32 A, int32 B) { return Groups[A].Seconds > Groups[B].Seconds; });
			TArray<float> Load;
			Load.SetNumZeroed(N);
			TSet<int32> Keep;
			for (int32 i : ByTime)
			{
				int32 Least = 0;
				for (int32 k = 1; k < N; ++k)
				{
					Least = Load[k] < Load[Least] ? k : Least;
				}
				Load[Least] += Groups[i].Seconds;
				if (Least == Mine)
				{
					Keep.Add(i);
				}
			}
			Out.RemoveAll([&Keep](int32 i) { return !Keep.Contains(i); });
		}
		return Out;
	}
}

int32 USD2CombatTestCommandlet::Main(const FString& Params)
{
	bTraceMotions = FParse::Param(*Params, TEXT("trace"));
	Check(FSD2MotionLibrary::Get().EnsureLoaded(), TEXT("motion packs loaded"));
	Check(FSD2CombatData::Get().EnsureLoaded(), FString::Printf(TEXT("move attributes loaded (%d)"), FSD2CombatData::Get().MoveAttrs.Num()));

	const TArray<FTestGroup> Groups = TestGroups();
	const TArray<int32> Run = PickGroups(Groups, Params);
	TOptional<FTestDecider> Decider(InPlace);
	for (int32 i : Run)
	{
		const int32 Before = Failures, NotBefore = NotCompared;
		FSD2Recordings::bMissed = false;
		const double Start = FPlatformTime::Seconds();
		const SD2::FOriginalScope Scope(Groups[i].bLikeTheOriginal && !FParse::Param(*Params, TEXT("ourgame")));
		Groups[i].Run(Params, FParse::Param(*Params, *(FString(Groups[i].Name) + TEXT("log"))));
		UE_LOG(LogTemp, Display, TEXT("SD2COMBAT group %s: %.1f s, %d failures"), Groups[i].Name, FPlatformTime::Seconds() - Start, Failures - Before);
		if (FSD2Recordings::bMissed)
		{
			Info(FString::Printf(TEXT("%s: the recordings of the original game are not here, %d checks left out"), Groups[i].Name, NotCompared - NotBefore));
		}
	}
	FSD2Recordings::bMissed = false;
	Decider.Reset();
	Check(Run.Num() > 0, FString::Printf(TEXT("%d test groups run"), Run.Num()));
	UE_LOG(LogTemp, Display, TEXT("SD2COMBAT %s (%d failures)"), Failures == 0 ? TEXT("ALL PASSED") : TEXT("FAILED"), Failures);
	return Failures == 0 ? 0 : 1;
}

#else

USD2CombatTestCommandlet::USD2CombatTestCommandlet() = default;

int32 USD2CombatTestCommandlet::Main(const FString& Params)
{
	return 1;
}

#endif
