// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Tests/SD2PoseScan.h"

#if !UE_BUILD_SHIPPING

#include "SD2/Tests/SD2TestData.h"
#include "Algo/Count.h"
#include "Async/ParallelFor.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Motion/SD2MotionPlayer.h"
#include "SD2/Motion/SD2AnimInstance.h"
#include "SD2/Wrestler/SD2Wrestler.h"
#include "SD2/Core/SD2Math.h"
#include "Engine/AssetManager.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StreamableManager.h"
#include "ReferenceSkeleton.h"
#include "HAL/PlatformTime.h"

namespace
{
	/** plays a track straight through (no loop jumps, no other events): every key of it is reached once */
	struct FNoEvents : public ISD2MotionEvents
	{
		virtual bool HandleMotionEvents(const uint8*, int32) override { return true; }
	};

	struct FMeshBones
	{
		const USkeletalMesh* Mesh = nullptr;
		TArray<FTransform> Local;          // reference local transforms
		TArray<FTransform> Component;      // reference component-space transforms
		TArray<int32> Parent;
		TArray<int32> GameBone;            // SD2 bone id (0..30) or -1
		TArray<FName> Names;

		bool Build(const USkeletalMesh* InMesh)
		{
			Mesh = InMesh;
			if (!Mesh)
			{
				return false;
			}
			const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();
			const int32 N = Ref.GetNum();
			Local = Ref.GetRefBonePose();
			Component.SetNum(N);
			Parent.SetNum(N);
			GameBone.SetNum(N);
			Names.SetNum(N);
			for (int32 i = 0; i < N; ++i)
			{
				Parent[i] = Ref.GetParentIndex(i);
				Names[i] = Ref.GetBoneName(i);
				Component[i] = Parent[i] == INDEX_NONE ? Local[i] : Local[i] * Component[Parent[i]];
				GameBone[i] = -1;
				for (int32 b = 0; b < FSD2BonePose::NumBones; ++b)
				{
					if (Names[i] == FName(SD2BoneName(b)))
					{
						GameBone[i] = b;
					}
				}
			}
			return N > 0;
		}
	};

	struct FWorst
	{
		double Value = 0.0;
		FString Where;
		int32 Bad = 0;
		void Add(double V, double Limit, TFunctionRef<FString()> Describe)
		{
			if (V > Limit)
			{
				++Bad;
			}
			if (V > Value)
			{
				Value = V;
				Where = Describe();
			}
		}
		/** what another worker found */
		void Merge(const FWorst& O)
		{
			Bad += O.Bad;
			if (O.Value > Value)
			{
				Value = O.Value;
				Where = O.Where;
			}
		}
	};

	/** the 4.12 matrix: worst column length error, worst column dot, det */
	void MatrixQuality(const FSD2Mat3& M, double& OutLen, double& OutDot, double& OutDet)
	{
		FVector C[3];
		for (int32 c = 0; c < 3; ++c)
		{
			C[c] = FVector(M.M[c], M.M[3 + c], M.M[6 + c]) / 4096.0;
		}
		OutLen = 0.0;
		OutDot = 0.0;
		for (int32 c = 0; c < 3; ++c)
		{
			OutLen = FMath::Max(OutLen, FMath::Abs(C[c].Size() - 1.0));
			OutDot = FMath::Max(OutDot, FMath::Abs(C[c] | C[(c + 1) % 3]));
		}
		OutDet = C[0] | (C[1] ^ C[2]);
	}
}

namespace
{
	struct FLook
	{
		const USD2WrestlerData* Who = nullptr;
		const FSD2Costume* Costume = nullptr;
		FString Name;
	};

	/** everything the roster can wear: of each wrestler the costume he wrestles in first, then the others, then the referee's */
	TArray<FLook> AllLooks()
	{
		TArray<FLook> Looks;
		for (const USD2WrestlerData* Who : SD2PlayableWrestlers())
		{
			auto Add = [&](const FSD2Costume& C) { Looks.Add({ Who, &C, FString::Printf(TEXT("%s (%s)"), *Who->DisplayName, *C.Name) }); };
			Add(Who->Costumes[Who->MatchCostume]);
			for (int32 i = 0; i < Who->Costumes.Num(); ++i)
			{
				if (i != Who->MatchCostume)
				{
					Add(Who->Costumes[i]);
				}
			}
			if (Who->RefereeCostume.IsSet())
			{
				Add(Who->RefereeCostume);
			}
		}
		return Looks;
	}

	/** how far two meshes' bones (matched by name) are apart in the reference pose, cm + deg */
	void CompareBinds(const FMeshBones& B, const FMeshBones& L, TFunctionRef<void(int32, double)> Visit)
	{
		for (int32 i = 0; i < B.Local.Num(); ++i)
		{
			const int32 k = L.Names.IndexOfByKey(B.Names[i]);
			if (k != INDEX_NONE)
			{
				Visit(i, FVector::Dist(B.Component[i].GetTranslation(), L.Component[k].GetTranslation())
					+ FMath::RadiansToDegrees(B.Component[i].GetRotation().AngularDistance(L.Component[k].GetRotation())));
			}
		}
	}
}

void SD2TestLooks(TFunctionRef<void(bool, const FString&)> Check, TFunctionRef<void(const FString&)> Info)
{
	const double StartTime = FPlatformTime::Seconds();
	const TArray<FLook> Looks = AllLooks();
	TArray<FSoftObjectPath> Meshes;
	for (const FLook& Look : Looks)
	{
		Meshes.Add(Look.Costume->FullBody.ToSoftObjectPath());
		Meshes.Add(Look.Costume->Body.ToSoftObjectPath());
		for (const FSD2BodyPartMesh& P : Look.Costume->Parts)
		{
			Meshes.Add(P.Mesh.ToSoftObjectPath());
		}
	}
	const TSharedPtr<FStreamableHandle> Loaded = UAssetManager::GetStreamableManager().RequestSyncLoad(MoveTemp(Meshes));      // all at once is much faster
	for (const FLook& Look : Looks)
	{
		const USkeletalMesh* Base = Look.Costume->FullBody.Get();
		const USkeletalMesh* NoParts = Look.Costume->Body.Get();
		TArray<const USkeletalMesh*> All;
		int32 NoMesh = 0;
		for (const FSD2BodyPartMesh& P : Look.Costume->Parts)
		{
			All.Add(P.Mesh.Get());
			NoMesh += P.Mesh.Get() ? 0 : 1;
		}
		const int32 NumParts = All.Num();
		All.Add(Base);
		All.Add(NoParts);
		FMeshBones Leader;                                       // the game shows the part-less body and puts the parts on it
		Leader.Build(NoParts);
		// the meshes: reference bone scales 1; every follower (and the full mesh) binds its bones where the leader does
		int32 BadScale = 0, BadBind = 0, Num = 0;
		double WorstBind = 0.0;
		FString WorstBindAt;
		for (const USkeletalMesh* M : All)
		{
			FMeshBones B;
			if (!B.Build(M))
			{
				continue;
			}
			++Num;
			for (const FTransform& T : B.Local)
			{
				BadScale += T.GetScale3D().Equals(FVector::OneVector, 1e-3) ? 0 : 1;
			}
			CompareBinds(B, Leader, [&](int32 i, double D)
			{
				if (D > WorstBind)
				{
					WorstBind = D;
					WorstBindAt = FString::Printf(TEXT("%s %s"), *M->GetName(), *B.Names[i].ToString());
				}
				BadBind += D > 0.01 ? 1 : 0;
			});
		}
		Check(Base && NoParts && NoMesh == 0 && NumParts > 0 && BadScale == 0 && BadBind == 0,
			FString::Printf(TEXT("look %s: %d meshes (%d part shapes, %d missing): reference bone scales 1 (%d not), followers bound like the leader "
				"(worst %.4f cm+deg at %s, %d bones off)"), *Look.Name, Num, NumParts, NoMesh, BadScale, WorstBind, *WorstBindAt, BadBind));
	}
	Info(FString::Printf(TEXT("%d looks took %.1f s"), Looks.Num(), FPlatformTime::Seconds() - StartTime));
}

void SD2TestPoseScan(TFunctionRef<void(bool, const FString&)> Check, TFunctionRef<void(const FString&)> Info)
{
	FSD2MotionLibrary& Lib = FSD2MotionLibrary::Get();
	Lib.EnsureLoaded();
	const ESD2MotionBank OldBank = Lib.GetBank();
	const float YawOffset = GetDefault<ASD2Wrestler>()->MeshYawOffset;
	const double StartTime = FPlatformTime::Seconds();

	// the tracks: every skeleton track (sel 0..9; 10+ are rope / camera tracks) of both banks
	struct FTrack { ESD2MotionBank Bank; int32 Id, Var, Sel; };
	TArray<FTrack> Tracks;
	for (const ESD2MotionBank Bank : { ESD2MotionBank::Match, ESD2MotionBank::Entrance })
	{
		Lib.SetBank(Bank);
		Lib.ForEachTrack([&](int32 Id, int32 Var, int32 Sel)
		{
			if (Sel < 10)
			{
				Tracks.Add({ Bank, Id, Var, Sel });
			}
		});
	}
	Lib.SetBank(OldBank);
	// the bank is one switch for the whole library: the tracks of one bank at a time, each bank's on every core
	const int32 NumMatchTracks = Algo::CountIf(Tracks, [](const FTrack& T) { return T.Bank == ESD2MotionBank::Match; });
	auto ForTracks = [&](auto& Contexts, auto Body)
	{
		for (const ESD2MotionBank Bank : { ESD2MotionBank::Match, ESD2MotionBank::Entrance })
		{
			Lib.SetBank(Bank);
			const int32 First = Bank == ESD2MotionBank::Match ? 0 : NumMatchTracks;
			const int32 Num = Bank == ESD2MotionBank::Match ? NumMatchTracks : Tracks.Num() - NumMatchTracks;
			ParallelForWithExistingTaskContext(TEXT("SD2PoseScan"), MakeArrayView(Contexts), Num, 8, [&](auto& Context, int32 i) { Body(Context, Tracks[First + i]); });
		}
		Lib.SetBank(OldBank);
	};
	const int32 Workers = FMath::Max(1, FMath::Min(FPlatformMisc::NumberOfCoresIncludingHyperthreads() - 2, 12));
	auto Name = [](const FTrack& T, bool bMirror, int32 Frame)
	{
		return FString::Printf(TEXT("%s%s %x/%d/%d f%d"), T.Bank == ESD2MotionBank::Entrance ? TEXT("ENT ") : TEXT(""),
			bMirror ? TEXT("mirrored") : TEXT(""), T.Id, T.Var, T.Sel, Frame);
	};

	// 1. the decoded joint matrices (wrestler independent)
	{
		struct FFound { FWorst Len, Dot, Det; int64 Frames = 0; };
		TArray<FFound> Found;
		Found.SetNum(Workers);
		ForTracks(Found, [&](FFound& W, const FTrack& T)
		{
			const int32 N = Lib.NumFrames(T.Id, T.Var, T.Sel);
			FSD2MotionRunner R;
			FNoEvents Ev;
			R.Start(T.Id, T.Var, T.Sel);
			for (int32 f = 0; f < N; ++f)
			{
				R.Tick(&Ev);
				++W.Frames;
				for (int32 b = 0; b < FSD2BonePose::NumBones; ++b)
				{
					double L, D, De;
					MatrixQuality(R.Pose.Locals[b], L, D, De);
					auto Where = [&] { return FString::Printf(TEXT("%s bone %s"), *Name(T, false, f), SD2BoneName(b)); };
					W.Len.Add(L, 0.03, Where);
					W.Dot.Add(D, 0.03, Where);
					W.Det.Add(FMath::Abs(De - 1.0), 0.06, Where);
				}
			}
		});
		for (int32 i = 1; i < Found.Num(); ++i)
		{
			Found[0].Len.Merge(Found[i].Len);
			Found[0].Dot.Merge(Found[i].Dot);
			Found[0].Det.Merge(Found[i].Det);
			Found[0].Frames += Found[i].Frames;
		}
		const FWorst &Len = Found[0].Len, &Dot = Found[0].Dot, &Det = Found[0].Det;
		const int64 Frames = Found[0].Frames;
		Check(Tracks.Num() > 2500 && Len.Bad == 0 && Dot.Bad == 0 && Det.Bad == 0,
			FString::Printf(TEXT("pose scan: %d skeleton tracks, %lld frames: joint matrices stay rotations (column length err %.4f at %s, "
				"column dot %.4f at %s, |det - 1| %.4f at %s; bad %d / %d / %d)"), Tracks.Num(), Frames, Len.Value, *Len.Where,
				Dot.Value, *Dot.Where, Det.Value, *Det.Where, Len.Bad, Dot.Bad, Det.Bad));
	}

	// 2. every track as the mesh shows it vs the game's skeleton, once per different body: the skeleton, how the mesh is bound to
	// it and the size are all that counts, so men who have the same are done together
	struct FBody
	{
		FSD2Fighter Fighter;
		FMeshBones Leader;
		FString Name;
		TArray<const USD2WrestlerData*> Men;                     // who wrestle with it
	};
	TArray<TUniquePtr<FBody>> Bodies;
	const TArray<FLook> Looks = AllLooks();
	{
		TArray<FSoftObjectPath> Meshes;
		for (const FLook& Look : Looks)
		{
			Meshes.Add(Look.Costume->Body.ToSoftObjectPath());
		}
		UAssetManager::GetStreamableManager().RequestSyncLoad(MoveTemp(Meshes));
	}
	for (const FLook& Look : Looks)
	{
		TUniquePtr<FBody> Body = MakeUnique<FBody>();
		Body->Fighter.SetCharacter(*Look.Who, Look.Costume);
		if (!Body->Leader.Build(Look.Costume->Body.LoadSynchronous()))
		{
			Check(false, FString::Printf(TEXT("pose scan %s: mesh"), *Look.Name));
			continue;
		}
		const TUniquePtr<FBody>* Known = Bodies.FindByPredicate([&](const TUniquePtr<FBody>& B)
		{
			if (B->Fighter.BodyScale != Body->Fighter.BodyScale || B->Fighter.BoneOffsets != Body->Fighter.BoneOffsets || B->Leader.Names != Body->Leader.Names)
			{
				return false;
			}
			double D = 0.0;
			CompareBinds(Body->Leader, B->Leader, [&D](int32, double V) { D = FMath::Max(D, V); });
			return D < 0.01;
		});
		FBody* At = Known ? Known->Get() : Body.Get();
		if (Look.Costume == &Look.Who->Costumes[Look.Who->MatchCostume])
		{
			At->Men.Add(Look.Who);
		}
		if (!Known)
		{
			Body->Name = Look.Name;
			Bodies.Add(MoveTemp(Body));
		}
	}
	for (const TUniquePtr<FBody>& Body : Bodies)
	{
		FSD2Fighter& F = Body->Fighter;
		const FMeshBones& Leader = Body->Leader;
		const FString LookName = Body->Name + (Body->Men.Num() > 1 ? FString::Printf(TEXT(" and %d more"), Body->Men.Num() - 1) : FString());

		// every track on this wrestler, unmirrored and mirrored
		// every track on this wrestler, unmirrored and mirrored
		const double S = F.BodyScale / 4096.0;
		const FIntVector BasePsx(300, SD2::MatY, -200);
		const int32 Facing = 1000;
		const FTransform Placement(FRotator(0.0f, Facing * 360.0f / 4096.0f + YawOffset, 0.0f), SD2::PsxToWorld(FVector(BasePsx)));
		const FTransform ParentRef = ASD2Wrestler::HipsParentRefOf(Leader.Mesh);
		const FVector LocalAxis[3] = { FVector(1, 0, 0), FVector(0, 0, -1), FVector(0, -1, 0) };   // PS1 bone axes in the mesh's bone frame
		struct FFound
		{
			FWorst Pos, Axis, Scale;
			int32 BadDet = 0;
			FString BadDetAt;
			int64 Frames = 0;
			TSet<uint32> BadTracks;                              // (mirror << 31 | bank << 30 | key)
			TArray<FTransform> CS;
		};
		TArray<FFound> Found;
		Found.SetNum(Workers);
		for (FFound& W : Found)
		{
			W.CS.SetNum(Leader.Local.Num());
		}
		FTransform Actor = Placement;                            // the mesh component: body scale, never negative
		Actor.SetScale3D(FVector(S));
		const FMatrix ActorM = Actor.ToMatrixWithScale();

		// evaluates one frame the way the wrestler shows it (ASD2Wrestler::EndGameFrame / Present, USD2AnimInstance)
		auto Evaluate = [&](TArray<FTransform>& CS, const FSD2MotionPose& Pose, double& OutPos, double& OutAxis, double& OutScale, bool& bOutDet)
		{
			FSD2Mat3 GR[32];
			FVector GT[32];
			Pose.WorldBones(F.BoneOffsets, BasePsx, Facing, GR, GT);
			FSD2BonePose BP;
			BP.FromMotionPose(Pose, F.BoneOffsets[0]);
			const FTransform HipsWorld = ASD2Wrestler::HipsWorldOf(BP, ParentRef, Placement);
			const FTransform HipsLocal = ASD2Wrestler::HipsLocalOf(HipsWorld, ParentRef, Actor);
			OutPos = OutAxis = OutScale = 0.0;
			bOutDet = true;
			for (int32 i = 0; i < CS.Num(); ++i)
			{
				FTransform L = Leader.Local[i];
				const int32 b = Leader.GameBone[i];
				if (b == 0)
				{
					L.SetRotation(HipsLocal.GetRotation().GetNormalized());
					L.SetTranslation(HipsLocal.GetTranslation());
				}
				else if (b > 0)
				{
					L.SetRotation(BP.Rotation[b]);
				}
				CS[i] = Leader.Parent[i] == INDEX_NONE ? L : L * CS[Leader.Parent[i]];
				if (b < 0)
				{
					continue;
				}
				const FMatrix W = CS[i].ToMatrixWithScale() * ActorM;
				OutPos = FMath::Max(OutPos, FVector::Dist(W.GetOrigin(), SD2::PsxToWorld(GT[b])));
				for (int32 a = 0; a < 3; ++a)
				{
					const FVector Shown = W.TransformVector(LocalAxis[a]);
					OutScale = FMath::Max(OutScale, FMath::Abs(Shown.Size() / S - 1.0));
					const FVector Want = SD2::PsxDirToWorld(FVector(GR[b].M[a], GR[b].M[3 + a], GR[b].M[6 + a])).GetSafeNormal();
					OutAxis = FMath::Max(OutAxis, FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Shown.GetSafeNormal() | Want, -1.0, 1.0))));
				}
				const double Det = W.Determinant();
				bOutDet &= Det > 0.0;
			}
		};

		ForTracks(Found, [&](FFound& W, const FTrack& T)
		{
			const int32 N = Lib.NumFrames(T.Id, T.Var, T.Sel);
			for (const bool bMirror : { false, true })
			{
				FSD2MotionRunner R;
				FNoEvents Ev;
				R.Pose.BodyScale = F.BodyScale;
				R.Start(T.Id, T.Var, T.Sel);
				R.Pose.bMirror = bMirror;
				for (int32 f = 0; f < N; ++f)
				{
					R.Tick(&Ev);
					++W.Frames;
					double P, A, Sc;
					bool bDet;
					Evaluate(W.CS, R.Pose, P, A, Sc, bDet);
					auto Where = [&] { return Name(T, bMirror, f); };
					const int32 Before = W.Pos.Bad + W.Axis.Bad + W.Scale.Bad + W.BadDet;
					W.Pos.Add(P, 2.0, Where);
					W.Axis.Add(A, 4.0, Where);
					W.Scale.Add(Sc, 0.005, Where);
					if (!bDet)
					{
						if (W.BadDet++ == 0) W.BadDetAt = Where();
					}
					if (W.Pos.Bad + W.Axis.Bad + W.Scale.Bad + W.BadDet != Before)
					{
						W.BadTracks.Add((bMirror ? 0x80000000u : 0u) | (T.Bank == ESD2MotionBank::Entrance ? 0x40000000u : 0u)
							| FSD2MotionLibrary::MakeKey(T.Id, T.Var, T.Sel));
					}
				}
			}
		});
		for (int32 i = 1; i < Found.Num(); ++i)
		{
			FFound& W = Found[i];
			Found[0].Pos.Merge(W.Pos);
			Found[0].Axis.Merge(W.Axis);
			Found[0].Scale.Merge(W.Scale);
			Found[0].BadDetAt = Found[0].BadDet ? Found[0].BadDetAt : W.BadDetAt;
			Found[0].BadDet += W.BadDet;
			Found[0].Frames += W.Frames;
			Found[0].BadTracks.Append(W.BadTracks);
		}
		const FWorst &Pos = Found[0].Pos, &Axis = Found[0].Axis, &Scale = Found[0].Scale;
		const TSet<uint32>& BadTracks = Found[0].BadTracks;
		const int32 BadDet = Found[0].BadDet;
		const FString& BadDetAt = Found[0].BadDetAt;
		const int64 Frames = Found[0].Frames;

		// which of their moveset slots use a bad track (played the way the slot plays it: bit 15 = mirrored)
		FString BadSlots;
		for (const USD2WrestlerData* Man : BadTracks.Num() ? Body->Men : TArray<const USD2WrestlerData*>())
		{
			F.SetCharacter(*Man);
			for (int32 k = 0; k < F.Moveset.Num(); ++k)
			{
				if (k >= 69 && k <= 71)
				{
					continue;                                        // entrance table / appearance codes, not motions
				}
				const int32 Id = F.Moveset[k] & 0x7FFF;
				const uint32 M = (F.Moveset[k] & 0x8000) ? 0x80000000u : 0u;
				for (const uint32 Key : BadTracks)
				{
					if ((Key & 0x80000000u) == M && (int32)((Key & 0x3FFFFFFF) >> 16) == Id && !(Key & 0x40000000u))
					{
						BadSlots += FString::Printf(TEXT(" %s [%d]%x"), *Man->DisplayName, k, F.Moveset[k]);
						break;
					}
				}
			}
		}
		Check(Pos.Bad == 0 && Axis.Bad == 0 && Scale.Bad == 0 && BadDet == 0 && BadSlots.IsEmpty(),
			FString::Printf(TEXT("pose scan %s (body scale %d): %lld frames (all tracks, plain + mirrored) shown like the game's skeleton: "
				"joints off by %.3f cm (%s), bone axes %.2f deg (%s), scale err %.5f (%s), reflected %d (%s); %d bad tracks, moveset slots:%s"),
				*LookName, F.BodyScale, Frames, Pos.Value, *Pos.Where, Axis.Value, *Axis.Where, Scale.Value, *Scale.Where, BadDet, *BadDetAt,
				BadTracks.Num(), BadSlots.IsEmpty() ? TEXT(" none") : *BadSlots));

		// the strike 0xBC7 mirrored (Eddie's [14] = 0x8BC7, which once squished / turned over), of everyone who has it: standing
		// upright, head above the hips
		for (const USD2WrestlerData* Man : Body->Men)
		{
			F.SetCharacter(*Man);
			const int32 MirroredSlot = F.Moveset.IndexOfByKey(0x8BC7);
			if (MirroredSlot == INDEX_NONE)
			{
				continue;
			}
			FSD2MotionRunner R;
			FNoEvents Ev;
			R.Pose.BodyScale = F.BodyScale;
			R.Start(F.Moveset[0]);                               // from his idle, like the game (not from the fresh pose)
			for (int32 f = 0; f < 30; ++f) R.Tick(&Ev);
			R.Start(0xBC7);
			R.Pose.bMirror = true;
			double WorstPos = 0.0, LowestHead = 1e9;
			for (int32 f = 0; f < Lib.NumFrames(0xBC7, 0, 0); ++f)
			{
				R.Tick(&Ev);
				double P, A, Sc;
				bool bDet;
				Evaluate(Found[0].CS, R.Pose, P, A, Sc, bDet);
				WorstPos = FMath::Max(WorstPos, P);
				FSD2Mat3 GR[32];
				FVector GT[32];
				R.Pose.WorldBones(F.BoneOffsets, BasePsx, Facing, GR, GT);
				LowestHead = FMath::Min(LowestHead, GT[0].Y - GT[4].Y);   // PS1 y is down
			}
			Check(WorstPos < 2.0 && LowestHead > 400.0,
				FString::Printf(TEXT("pose scan: %s, strike [%d] 8bc7 (0xBC7 mirrored) shown like the game (%.3f cm), head always >= %.0f above the hips"),
					*Man->DisplayName, MirroredSlot, WorstPos, LowestHead));
		}
	}
	Info(FString::Printf(TEXT("pose scan: %d looks have %d different bodies"), Looks.Num(), Bodies.Num()));

	// 3. the mirror (FUN_800206f4: keys onto the other side's joints, sideways angles and root x negated) is the reflection of
	// the plain motion across the wrestler's sideways plane with left and right swapped, for every track
	{
		auto OtherSide = [](int32 b) { return b >= 5 && b <= 11 ? b + 7 : b >= 12 && b <= 18 ? b - 7 : b >= 19 && b <= 24 ? b + 6 : b >= 25 ? b - 6 : b; };
		FSD2Fighter F;
		SD2LoadWrestler(F, TEXT("EddieGuerrero"));
		const FIntVector BasePsx(300, SD2::MatY, -200);
		const int32 Facing = 1000;
		int32 SinF, CosF;
		SD2::SinCos(Facing, SinF, CosF);
		const FVector N(CosF / 4096.0, 0.0, -SinF / 4096.0);            // Ry(facing) (1, 0, 0)
		struct FFound { FWorst Mirror; TArray<FString> Bad; int32 EarlyOff = 0; };
		TArray<FFound> Found;
		Found.SetNum(Workers);
		// both from the idle (B's mirrored too): from the fresh pose (identity joints, not left-right symmetric under
		// the mirror's hips key a2 -> 180 - a2) the first keys would blend in differently
		FSD2MotionRunner IdleA, IdleB;
		IdleA.Pose.BodyScale = IdleB.Pose.BodyScale = F.BodyScale;
		IdleA.Start(0x6A4);
		IdleB.Start(0x6A4);
		IdleB.Pose.bMirror = true;
		{
			FNoEvents Ev;
			for (int32 f = 0; f < 30; ++f) { IdleA.Tick(&Ev); IdleB.Tick(&Ev); }
		}
		ForTracks(Found, [&](FFound& W, const FTrack& T)
		{
			FSD2MotionRunner A = IdleA, B = IdleB;
			FNoEvents Ev;
			A.Start(T.Id, T.Var, T.Sel);
			B.Start(T.Id, T.Var, T.Sel);
			B.Pose.bMirror = true;
			for (int32 f = 0; f < Lib.NumFrames(T.Id, T.Var, T.Sel); ++f)
			{
				A.Tick(&Ev);
				B.Tick(&Ev);
				FSD2Mat3 RA[32], RB[32];
				FVector TA[32], TB[32];
				A.Pose.WorldBones(F.BoneOffsets, BasePsx, Facing, RA, TA);
				B.Pose.WorldBones(F.BoneOffsets, BasePsx, Facing, RB, TB);
				double Worst = 0.0;
				for (int32 b = 0; b < FSD2BonePose::NumBones; ++b)
				{
					const FVector P = TA[OtherSide(b)] - FVector(BasePsx);
					const FVector Reflected = FVector(BasePsx) + P - 2.0 * (P | N) * N;
					Worst = FMath::Max(Worst, FVector::Dist(Reflected, TB[b]));
				}
				if (f < 4)
				{
					// still blending in from the idle: the swing-twist blend (FUN_8001FB9C) of a large hips turn can go the other way
					// round in the mirror (0x14DA/1/1: 3 frames) - the game's own decoder, not a pose error
					W.EarlyOff += Worst > 20.0 ? 1 : 0;
					continue;
				}
				if (Worst > 20.0 && W.Bad.Num() < 8)
				{
					W.Bad.Add(FString::Printf(TEXT("%s (%.0f)"), *Name(T, true, f), Worst));
				}
				W.Mirror.Add(Worst, 20.0, [&] { return Name(T, true, f); });
			}
		});
		FWorst Mirror;
		TArray<FString> MirrorBad;
		int32 EarlyOff = 0;
		for (const FFound& W : Found)
		{
			Mirror.Merge(W.Mirror);
			MirrorBad.Append(W.Bad);
			EarlyOff += W.EarlyOff;
		}
		Check(Mirror.Bad == 0, FString::Printf(TEXT("pose scan: every mirrored track is the left-right reflection of the plain one "
			"(worst joint %.1f PS1 units at %s, %d frames over 20: %s; %d blend-in frames 0..3 differ)"), Mirror.Value, *Mirror.Where, Mirror.Bad,
			*FString::Join(MirrorBad, TEXT(", ")), EarlyOff));
	}
	Info(FString::Printf(TEXT("pose scan took %.1f s"), FPlatformTime::Seconds() - StartTime));
}

#endif
