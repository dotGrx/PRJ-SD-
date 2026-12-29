// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Tests/SD2Replay.h"

#if !UE_BUILD_SHIPPING

#include "SD2/AI/SD2CpuController.h"
#include "SD2/Arena/SD2ArenaData.h"
#include "SD2/Arena/SD2Backstage.h"
#include "SD2/Arena/SD2Prop.h"
#include "SD2/Arena/SD2RingSim.h"
#include "SD2/Arena/SD2StageObjects.h"
#include "SD2/Core/SD2Rng.h"
#include "SD2/Data/SD2MovesetData.h"
#include "SD2/Data/SD2ItemData.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/Match/Types/RunIns/SD2RunInFeature.h"
#include "SD2/Match/SD2Match.h"
#include "SD2/Match/SD2MatchView.h"
#include "SD2/Match/Types/Continuous/SD2ContinuousFeatures.h"
#include "SD2/Match/Types/Continuous/SD2ContinuousMatch.h"
#include "SD2/Match/Types/HellInACell/SD2CageFeature.h"
#include "SD2/Match/Types/HellInACell/SD2Cell.h"
#include "SD2/Match/Types/Ladder/SD2Ladder.h"
#include "SD2/Match/Types/Rumble/SD2RumbleFeature.h"
#include "SD2/Match/Types/Teams/SD2TeamFeatures.h"
#include "SD2/Tests/SD2TestData.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Wrestler/SD2ObjectPass.h"
#include "HAL/FileManager.h"
#include "Misc/ScopeExit.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

/** a recorded match (to_replay.py describes the file) */
struct FSD2Recording
{
	int32 Men = 0, Ticks = 0, Stage = 0, Slots = 0;
	TArray<uint8> Rules;
	TArray<FString> Names;
	TArray<int32> Data;
	int32 NumW = 0, NumG = 0, NumI = 0;

	bool Load(const FString& Path)
	{
		TArray<uint8> B;
		if (!FFileHelper::LoadFileToArray(B, *Path) || B.Num() < 68 || FMemory::Memcmp(B.GetData(), "SD2R", 4) != 0)
		{
			return false;
		}
		int32 At = 4;
		auto Int = [&B, &At] { int32 V; FMemory::Memcpy(&V, &B[At], 4); At += 4; return V; };
		const int32 Version = Int();
		Men = Int();
		Ticks = Int();
		NumW = Int();
		NumG = Int();
		Stage = Int();
		Rules.Append(&B[At], 27);
		At += 28;
		Slots = Int();
		NumI = Int();
		const int32 Len = Int();
		if (Version != 2 || Len < 0 || At + Len > B.Num())
		{
			return false;
		}
		const FString Text = FString::ConstructFromPtrSize((const ANSICHAR*)&B[At], Len);
		At += Len;
		Text.ParseIntoArray(Names, TEXT("\n"));
		const int32 Num = Ticks * Row();
		if (Names.Num() != NumW + NumG + NumI || B.Num() != At + Num * 4)
		{
			return false;
		}
		Data.SetNumUninitialized(Num);
		FMemory::Memcpy(Data.GetData(), &B[At], Num * 4);
		return true;
	}

	int32 Row() const { return NumG + Men * NumW + Slots * NumI; }

	/** a column of a man / of the match / of a thing's slot, by its name: a literal (0 when the recording does not have it) */
	int32 W(int32 T, int32 Man, const TCHAR* Name) const { return Value(T, 0, NumG + Man * NumW, Name); }
	int32 G(int32 T, const TCHAR* Name) const { return Value(T, 1, 0, Name); }
	int32 I(int32 T, int32 Slot, const TCHAR* Name) const { return Value(T, 2, NumG + Men * NumW + Slot * NumI, Name); }
	bool Has(int32 Kind, const TCHAR* Name) const { return Column(Kind, Name) >= 0; }
	/** the place in the match of a man of the file */
	int32 Place(int32 Man) const
	{
		static const TCHAR* const Places[4] = { TEXT("s0"), TEXT("s1"), TEXT("s2"), TEXT("s3") };
		return Has(1, Places[Man]) ? G(0, Places[Man]) : Man;
	}

private:
	int32 Value(int32 T, int32 Kind, int32 Offset, const TCHAR* Name) const
	{
		const int32 C = Column(Kind, Name);
		return C >= 0 ? Data[T * Row() + Offset + C] : 0;
	}
	int32 Column(int32 Kind, const TCHAR* Name) const
	{
		if (const int32* C = Known[Kind].Find(Name))
		{
			return *C;
		}
		const int32 First = Kind == 0 ? 0 : Kind == 1 ? NumW : NumW + NumG, Num = Kind == 0 ? NumW : Kind == 1 ? NumG : NumI;
		int32 C = -1;
		for (int32 i = 0; i < Num && C < 0; ++i)
		{
			C = Names[First + i] == Name ? i : -1;
		}
		return Known[Kind].Add(Name, C);
	}
	mutable TMap<const void*, int32> Known[3];                   // by the literal's address
};

namespace
{
	const TCHAR* const HpNames[4] = { TEXT("hp0"), TEXT("hp1"), TEXT("hp2"), TEXT("hp3") };
	const TCHAR* const HandledNames[4] = { TEXT("o0"), TEXT("o1"), TEXT("o2"), TEXT("o3") };
	const TCHAR* const ContactNames[20] = { TEXT("l0"), TEXT("l1"), TEXT("l2"), TEXT("l3"), TEXT("l4"), TEXT("l5"), TEXT("l6"), TEXT("l7"),
		TEXT("l8"), TEXT("l9"), TEXT("l10"), TEXT("l11"), TEXT("l12"), TEXT("l13"), TEXT("l14"), TEXT("l15"), TEXT("l16"), TEXT("l17"), TEXT("l18"), TEXT("l19") };

	const TCHAR* const LinkNames[10] = { TEXT("k0"), TEXT("k1"), TEXT("k2"), TEXT("k3"), TEXT("k4"), TEXT("k5"), TEXT("k6"), TEXT("k7"), TEXT("k8"), TEXT("k9") };
	const TCHAR* const BodyNames[16] = { TEXT("u0"), TEXT("u1"), TEXT("u2"), TEXT("u3"), TEXT("u4"), TEXT("u5"), TEXT("u6"), TEXT("u7"),
		TEXT("u8"), TEXT("u9"), TEXT("u10"), TEXT("u11"), TEXT("u12"), TEXT("u13"), TEXT("u14"), TEXT("u15") };
	const TCHAR* const QueueNames[3] = { TEXT("q0"), TEXT("q1"), TEXT("q2") };
	const TCHAR* const CursorNames[4] = { TEXT("cur0"), TEXT("cur1"), TEXT("cur2"), TEXT("cur3") };
	const TCHAR* const DoorNames[4] = { TEXT("dr0"), TEXT("dr1"), TEXT("dr2"), TEXT("dr3") };
	const TCHAR* const ShakeNames[4] = { TEXT("ws0"), TEXT("ws1"), TEXT("ws2"), TEXT("ws3") };
	const TCHAR* const WaveNames[4] = { TEXT("ww0"), TEXT("ww1"), TEXT("ww2"), TEXT("ww3") };
	constexpr int32 NumPoints = 23;                              // the points a man can be hit at

	/** the column of one of them: q0x, q0y, q0z, q1x... */
	const TCHAR* PointName(int32 Point, int32 Axis)
	{
		static TArray<FString> Made;
		if (Made.Num() == 0)
		{
			for (int32 i = 0; i < NumPoints * 3; ++i)
			{
				Made.Add(FString::Printf(TEXT("q%d%c"), i / 3, TEXT("xyz")[i % 3]));
			}
		}
		return *Made[Point * 3 + Axis];
	}

	struct FReplayDiff
	{
		const TCHAR* What;
		int32 Got, Want;
		FString More = FString();                                    // (the other hit points that differ)
	};
}

/** puts the wrestlers and things into a recorded state and compares them with one */
struct FSD2ReplayMan
{
	/** the pose of a recorded tick: the keys of the last seconds' motions once more, and the root as recorded (+0xE8..+0xF6). A thing also
	 *  hears its events again: what it hangs on, which of its shapes it shows */
	/** what a man's motion has switched about his height so far (51 19, 51 1A: its keys are not scaled by his size from there on) */
	struct FHeightSwitch : public ISD2MotionEvents
	{
		FSD2MotionPose& Pose;
		explicit FHeightSwitch(FSD2MotionPose& InPose) : Pose(InPose) {}
		virtual bool HandleMotionEvents(const uint8* E, int32 Length) override
		{
			for (int32 p = 0; p + 1 < Length; p += FMath::Max(1, EventLength(E[p])))
			{
				Pose.bRootYUnscaled |= E[p] == 0x51 && (E[p + 1] == 0x19 || E[p + 1] == 0x1A);
			}
			return true;
		}
	};

	static void PutPose(FSD2MotionRunner& M, int32 T, int32 First, TFunctionRef<int32(int32, const TCHAR*)> At, FSD2Prop* Thing = nullptr, const FSD2Recording* Jumps = nullptr)
	{
		FHeightSwitch Switch(M.Pose);
		ISD2MotionEvents* Events = Thing ? static_cast<ISD2MotionEvents*>(Thing) : &Switch;
		auto Id = [&](int32 t) { return (int32)(int16)At(t, TEXT("mot")); };
		auto Same = [&](int32 a, int32 b) { return Id(a) == Id(b) && At(a, TEXT("var")) == At(b, TEXT("var")) && At(a, TEXT("sel")) == At(b, TEXT("sel")); };
		int32 Prev = -1;
		const int32 Begin = FMath::Max(FMath::Max(1, First), T - 150);
		for (int32 t = Begin; t <= T; ++t)
		{
			const int32 Fr = At(t, TEXT("fr"));
			const bool bSame = Same(t, t - 1);
			// the frame this tick fed: the one before the recorded number; a motion that a contact started after the step has fed none,
			// but the one before it has; a motion past its end holds its pose
			const int32 From = Fr > 0 ? t : t - 1;
			const int32 Frame = Fr > 0 ? (bSame && Fr == At(t - 1, TEXT("fr")) ? 0x7FFF : Fr - 1) : At(t - 1, TEXT("fr"));
			if (Thing && (t == Begin || !bSame))
			{
				Thing->AttachBone = At(t, TEXT("car")) < 0 || Id(t) == 0x5E4 || Id(t) == 0x60A ? -1 : 0xFF;
				Thing->Record = Id(t) == 0x5DD ? 1 : Thing->Record;
			}
			if (Id(From) >= 0)
			{
				M.Pose.bRootYUnscaled &= t > Begin && Same(From, From - 1);
				// (it was in the middle of it already: what the frames before had set)
				for (int32 f = 0; t == Begin && !Thing && Frame != 0x7FFF && f < Frame; ++f)
				{
					M.Start(Id(From), At(From, TEXT("var")), At(From, TEXT("sel")), f);
					M.Tick(Events);
				}
				// (ticks are missing before this one. Who stands about has done so for a while, and a limb may need some rounds until it moves the same
				// way in each: where the round ends and where it goes on, the ticks to come show. When he has not, the trial finds his body elsewhere)
				if (Jumps && t > Begin && Frame != 0x7FFF && Jumps->G(t, TEXT("jump")) == 1)
				{
					const int32 Var = At(From, TEXT("var")), Sel = At(From, TEXT("sel"));
					int32 End = t + 1;
					while (End < FMath::Min(t + 150, Jumps->Ticks) && Same(End, t) && At(End, TEXT("fr")) == At(End - 1, TEXT("fr")) + 1) ++End;
					const bool bRound = End < Jumps->Ticks && Same(End, t) && At(End, TEXT("fr")) > 0 && At(End, TEXT("fr")) < At(End - 1, TEXT("fr"));
					const int32 Last = At(End - 1, TEXT("fr")), Again = bRound ? At(End, TEXT("fr")) - 1 : 0;
					for (int32 Round = 0; Round < 8 && bRound; ++Round)
					{
						for (int32 f = Round ? Again : 0; f < (Round < 7 ? Last : Frame); ++f)
						{
							M.Start(Id(From), Var, Sel, f);
							M.Tick(Events);
						}
					}
				}
				M.Start(Id(From), At(From, TEXT("var")), At(From, TEXT("sel")), Frame);
				M.Tick(Events);
			}
			if (Id(t) != Id(t - 1))
			{
				Prev = Id(t - 1);
			}
		}
		M.Start(Id(T), At(T, TEXT("var")), At(T, TEXT("sel")), At(T, TEXT("fr")));
		M.PrevId = Prev;
		M.Ticks = At(T, TEXT("fr"));
		FSD2MotionPose& P = M.Pose;
		P.AnchorStepX = P.AnchorStepZ = 0;
		P.RootN = At(T, TEXT("r0")) & 0xFF;
		P.RootK = (At(T, TEXT("r0")) >> 8) & 0xFF;
		P.RootStart = FIntVector(At(T, TEXT("r1")), At(T, TEXT("r2")), At(T, TEXT("r3")));
		P.RootTarget = FIntVector(At(T, TEXT("r4")), At(T, TEXT("r5")), At(T, TEXT("r6")));
		P.RootMode = At(T, TEXT("r7")) & 0xFF;
		if (P.RootMode == 1)
		{
			P.Root = FIntVector(P.RootStart.X, P.RootK >= P.RootN ? P.RootTarget.Y
				: P.RootStart.Y + ((P.RootTarget.Y - P.RootStart.Y) * (((P.RootK + 1) << 12) / (P.RootN + 1)) >> 12), P.RootStart.Z);
		}
		else
		{
			const int32 q = P.RootK < P.RootN ? (P.RootK << 12) / P.RootN : 0x1000;
			P.Root = FIntVector(P.RootStart.X + ((P.RootTarget.X - P.RootStart.X) * q >> 12), P.RootStart.Y + ((P.RootTarget.Y - P.RootStart.Y) * q >> 12),
				P.RootStart.Z + ((P.RootTarget.Z - P.RootStart.Z) * q >> 12));
		}
	}

	/** the record of his last move: a motion that starts in another variant, or that is no move, leaves the one before in place */
	/** Has he started anything that brings a move's record since the recording last jumped? What he did in between nobody saw. */
	static bool KnowsRecord(const FSD2Fighter& F, const FSD2Recording& R, int32 T, int32 k)
	{
		for (int32 t = T; t > 0; --t)
		{
			if (R.G(t, TEXT("jump")) != 0)
			{
				return false;
			}
			FSD2MoveAttr Found;
			if (R.W(t, k, TEXT("mot")) != R.W(t - 1, k, TEXT("mot")) && R.W(t, k, TEXT("var")) == 0 && R.W(t, k, TEXT("sel")) <= 1 && F.FindMoveAttr(R.W(t, k, TEXT("mot")), Found))
			{
				return true;
			}
		}
		return true;
	}
	static void PutRecord(FSD2Fighter& F, const FSD2Recording& R, int32 T, int32 k)
	{
		const int32 Id = F.Runner.Id, Var = F.Runner.Var, Sel = F.Runner.Sel;
		const uint32 Flags = F.Flags;
		TArray<int32> Starts;
		bool bFound = false;
		for (int32 t = T; t > 0 && T - t < 9000; --t)
		{
			const bool bSame = R.W(t, k, TEXT("mot")) == R.W(t - 1, k, TEXT("mot")) && R.W(t, k, TEXT("sel")) == R.W(t - 1, k, TEXT("sel"))
				&& R.W(t, k, TEXT("fr")) >= R.W(t - 1, k, TEXT("fr"));
			if (bSame || R.W(t, k, TEXT("var")) != 0 || R.W(t, k, TEXT("sel")) > 1)
			{
				continue;
			}
			Starts.Add(t);
			FSD2MoveAttr Found;
			if (F.FindMoveAttr(R.W(t, k, TEXT("mot")), Found))
			{
				F.Attr = FSD2MoveAttr();
				bFound = true;
				break;
			}
		}
		// none since the recording began: whatever he does at its first tick stands for it, unless it is something that never brings one (with a
		// thing in his hands he is in its variant from the start)
		if (!bFound && R.W(0, k, TEXT("var")) != 0 && F.IsCarryMotion(R.W(0, k, TEXT("mot"))))
		{
			F.Attr = FSD2MoveAttr();
		}
		for (int32 i = Starts.Num() - 1; i >= 0; --i)
		{
			F.Runner.Id = R.W(Starts[i], k, TEXT("mot"));
			F.Runner.Var = 0;
			F.Runner.Sel = R.W(Starts[i], k, TEXT("sel"));
			F.FinisherTimer = R.W(Starts[i], k, TEXT("fin"));
			F.MatchRole = (uint8)R.W(Starts[i], k, TEXT("A6"));
			F.TakeMoveRecord();
		}
		F.Runner.Id = Id;
		F.Runner.Var = Var;
		F.Runner.Sel = Sel;
		F.Flags = Flags;
	}

	/** the moves he has, when the recording says them (rec_moves.py gives a man other ones all the time) */
	static void PutMoves(FSD2Fighter& F, const FSD2Recording& R, int32 T, int32 k)
	{
		static const TArray<FString> Names = []
		{
			TArray<FString> S;
			for (int32 i = 0; i < USD2MovesetData::NumSlots; ++i) S.Add(FString::Printf(TEXT("m%d"), i));
			return S;
		}();
		if (!R.Has(0, *Names[0])) return;
		for (int32 i = 0; i < Names.Num() && i < F.Moveset.Num(); ++i) F.Moveset[i] = R.W(T, k, *Names[i]);
	}

	static void Put(FSD2Fighter& F, const FSD2Recording& R, int32 T, int32 k, FSD2Fighter* Men)
	{
		PutMoves(F, R, T, k);
		for (int32 i = 0; i < 4; ++i)
		{
			F.Hp[i] = (int16)R.W(T, k, HpNames[i]);
		}
		F.SlotProp = nullptr;
		if (R.W(T, k, TEXT("x484")) > 0)
		{
			F.DropPose();                                        // he waits to run in
		}
		else
		{
			F.MatchRole = (uint8)R.W(T, k, TEXT("A6"));              // (his move's record: a man who is not legal knocks nobody out)
			F.PlayMotion(R.W(T, k, TEXT("mot")), 0, R.W(T, k, TEXT("sel")));
			PutPose(F.Runner, T, 1, [&R, k](int32 t, const TCHAR* Name) { return R.W(t, k, Name); }, nullptr, &R);
			PutRecord(F, R, T, k);
		}
		F.Unlink();
		F.FinisherTimer = R.W(T, k, TEXT("fin"));
		F.BodyBottom = 0;
		{
			TArray<FSD2Sphere> Body;                             // (in a hold the box may be older: nobody knows)
			F.BuildBodySpheres(Body);
			F.NoteBodyBottom(Body);
		}
		F.Divers.Reset();
		F.AlignTask = FSD2Fighter::FAlignTask();
		F.RopeTracks.Reset();
		F.Touched = FSD2TouchList();
		F.AttackMask = 0;
		for (int32 i = 0; i < 32; ++i)
		{
			F.StickHist[i] = T >= i ? (int8)FSD2Locomotion::PadDirection((uint16)R.W(T - i, k, TEXT("held"))) : -1;
		}
		F.bHuman = R.W(T, k, TEXT("hum")) != 0;
		F.bHumanSlot = R.W(T, k, TEXT("hslot")) != 0;
		F.ControlType = ESD2MatchRole(R.W(T, k, TEXT("ctl")));
		F.Team = R.W(T, k, TEXT("team"));
		F.StunPower = R.W(T, k, TEXT("spow"));
		F.GrabDir = R.W(T, k, TEXT("grab"));
		F.GroundGrabFaceUp = R.W(T, k, TEXT("gface")) != 0;
		F.SpecialMotion = R.W(T, k, TEXT("spmot"));
		F.BlockedFrames = R.W(T, k, TEXT("x1fe"));
		F.PushAccum = FVector2D(R.W(T, k, TEXT("pushx")), R.W(T, k, TEXT("pushz")));
		F.bRopeContact = R.W(T, k, TEXT("rope")) != 0;
		F.bApronContact = R.W(T, k, TEXT("apron")) != 0;
		F.WallId = (uint8)R.W(T, k, TEXT("wall"));
		F.HeadYaw = R.W(T, k, TEXT("heady"));
		F.HeadPitch = R.W(T, k, TEXT("headp"));
		F.bPinArmed = R.W(T, k, TEXT("A9")) != 0;
		F.DecidedBy = R.W(T, k, TEXT("A8"));
		F.TumbleVel = FIntVector((int16)R.W(T, k, TEXT("v0")), (int16)R.W(T, k, TEXT("v1")), (int16)R.W(T, k, TEXT("v2")));
		F.TumbleVY = R.W(T, k, TEXT("fallv"));
		F.CageStepZ = R.W(T, k, TEXT("cagev"));
		F.RefCounting = R.W(T, k, TEXT("count"));
		F.TableFacing = R.W(T, k, TEXT("tabf"));
		const int32 Other = R.W(T, k, TEXT("par"));
		F.Partner = Other >= 0 && Other < R.Men ? &Men[Other] : &F;
		F.State = ArePair(R, T, k, Other) ? ESD2FighterState::Paired : ESD2FighterState::Action;
		PutValues(F, R, T, k, Men);
		F.UpdateWorldBones();
		if (F.HeadYaw || F.HeadPitch)
		{
			F.LookWhereHeLooks();
		}
		F.UpdateRadius();
		F.UpdateSpheres();
		// the anchor has moved since the bones were built (its track's step) and with the body (a push): what is missing at the centre,
		// if it is no more than the anchor moved in this tick
		const int32 DX = R.W(T, k, TEXT("bx")) - FMath::RoundToInt(F.Spheres[0].X), DZ = R.W(T, k, TEXT("bz")) - FMath::RoundToInt(F.Spheres[0].Z);
		const int32 AX = R.W(T, k, TEXT("x")) - R.W(T - 1, k, TEXT("x")), AZ = R.W(T, k, TEXT("z")) - R.W(T - 1, k, TEXT("z"));
		if (FMath::Abs(DX) > 1 || FMath::Abs(DZ) > 1)
		{
			if (FMath::Abs(DX + AX) <= FMath::Abs(AX) + 2 && FMath::Abs(DZ + AZ) <= FMath::Abs(AZ) + 2)
			{
				for (FVector& B : F.BoneT) B += FVector(DX, 0.0, DZ);
				F.UpdateSpheres();
			}
		}
		F.NoteState(true);
	}

	/** the two are in a move together */
	static bool ArePair(const FSD2Recording& R, int32 T, int32 a, int32 b)
	{
		return a != b && b >= 0 && b < R.Men && R.W(T, a, TEXT("par")) == b && R.W(T, b, TEXT("par")) == a && (R.W(T, a, TEXT("AC")) & R.W(T, b, TEXT("AC")) & 4);
	}

	/** the plain values */
	static void PutValues(FSD2Fighter& F, const FSD2Recording& R, int32 T, int32 k, FSD2Fighter* Men)
	{
		F.Loco.X = R.W(T, k, TEXT("x"));
		F.Loco.Z = R.W(T, k, TEXT("z"));
		F.AnchorY = R.W(T, k, TEXT("y"));
		F.Loco.Facing = (int16)R.W(T, k, TEXT("fac"));
		F.TargetAngle = R.W(T, k, TEXT("ang"));
		F.TargetDist = R.W(T, k, TEXT("dist"));
		F.RopeSide = R.W(T, k, TEXT("side"));
		F.Location = (uint8)R.W(T, k, TEXT("loc"));
		F.CornerIdx = R.W(T, k, TEXT("corner"));
		F.MatchRole = (uint8)R.W(T, k, TEXT("A6"));
		F.Decided = (uint8)R.W(T, k, TEXT("A7"));
		F.Flags = (uint32)R.W(T, k, TEXT("AC"));
		F.BaseFlags = (uint32)R.W(T, k, TEXT("B0"));
		F.Stun = R.W(T, k, TEXT("stun"));
		F.ReverseTimer = R.W(T, k, TEXT("rev"));
		F.BlockCooldown = R.W(T, k, TEXT("x206"));
		F.bWhipped = R.W(T, k, TEXT("x1fb")) != 0;
		F.Loco.RunLock = (uint8)R.W(T, k, TEXT("x1fd"));
		F.SpecialMeter = R.W(T, k, TEXT("meter"));
		F.SpecialStock = R.W(T, k, TEXT("stock"));
		F.LastAttacker = R.W(T, k, TEXT("last"));
		F.PressLatch = (uint16)R.W(T, k, TEXT("latch"));
		F.ComboStep = R.W(T, k, TEXT("combo"));
		F.CornerRun = R.W(T, k, TEXT("x1fa"));
		F.TapDir = R.W(T, k, TEXT("tapd"));
		F.TapTimer = R.W(T, k, TEXT("tapt"));
		F.TurnOverMove = R.W(T, k, TEXT("turn"));
		F.HandOver = R.W(T, k, TEXT("c200"));
		F.EntryTimer = R.W(T, k, TEXT("x203"));
		F.ArrivesIn = R.W(T, k, TEXT("x484"));
		F.SpecialBurnWindow = R.W(T, k, TEXT("x207"));
		F.R2Held = (uint8)R.W(T, k, TEXT("r2held"));
		F.bAtRopes = R.W(T, k, TEXT("atrope")) != 0;
		F.StickDir = R.W(T, k, TEXT("stick"));
		F.TargetSlot = R.W(T, k, TEXT("tgt"));
		F.Opponent = nullptr;
		for (int32 i = 0; i < R.Men; ++i)
		{
			F.Opponent = Men[i].Index == F.TargetSlot && &Men[i] != &F ? &Men[i] : F.Opponent;
		}
		for (int32 i = 0; i < 4; ++i)
		{
			F.Hp[i] = (int16)R.W(T, k, HpNames[i]);
		}
	}

	inline static int32 Slack = 1;                               // of the body's centre (-slack=)

	/** what differs from the recorded tick, the motion first */
	static TArray<FReplayDiff> Compare(const FSD2Fighter& F, const FSD2Recording& R, int32 T, int32 k, const FSD2Fighter* Men)
	{
		TArray<FReplayDiff> D;
		auto Is = [&](const TCHAR* Name, int32 Got, int32 Mask = -1, int32 Off = 0)
		{
			const int32 Want = R.W(T, k, Name);
			if (R.Has(0, Name) && FMath::Abs((Got & Mask) - (Want & Mask)) > Off)
			{
				D.Add({ Name, Got & Mask, Want & Mask });
			}
		};
		Is(TEXT("x484"), F.ArrivesIn);
		if (!(R.W(T, k, TEXT("AC")) & 1) && !(F.Flags & 1))
		{
			return D;                                            // he is not there
		}
		Is(TEXT("mot"), F.Runner.Id);
		Is(TEXT("var"), F.Runner.Var);
		Is(TEXT("sel"), F.Runner.Sel);
		if (D.Num())
		{
			return D;
		}
		Is(TEXT("fr"), F.Runner.Frame);
		Is(TEXT("x"), F.Loco.X);
		Is(TEXT("z"), F.Loco.Z);
		Is(TEXT("y"), F.AnchorY);
		Is(TEXT("fac"), F.Loco.Facing, 0xFFF);
		Is(TEXT("side"), F.RopeSide);
		Is(TEXT("loc"), F.Location);
		Is(TEXT("A6"), F.MatchRole);
		Is(TEXT("hum"), F.bHuman ? 1 : 0);
		Is(TEXT("hslot"), F.bHumanSlot ? 1 : 0);
		Is(TEXT("A7"), F.Decided);
		Is(TEXT("AC"), (int32)F.Flags, 0x5F7FFFFF);
		Is(TEXT("B0"), (int32)F.BaseFlags);
		Is(TEXT("stun"), F.Stun);
		Is(TEXT("hp0"), F.Hp[0]);
		Is(TEXT("hp1"), F.Hp[1]);
		Is(TEXT("hp2"), F.Hp[2]);
		Is(TEXT("hp3"), F.Hp[3]);
		Is(TEXT("meter"), F.SpecialMeter);
		Is(TEXT("stock"), F.SpecialStock);
		Is(TEXT("rev"), F.ReverseTimer);
		Is(TEXT("spow"), F.StunPower);
		Is(TEXT("corner"), F.CornerIdx);
		Is(TEXT("x1fb"), F.bWhipped ? 1 : 0);
		Is(TEXT("x1fd"), F.Loco.RunLock, 0xFF);
		Is(TEXT("ang"), F.TargetAngle, 0xFFF);
		Is(TEXT("dist"), F.TargetDist);
		Is(TEXT("tgt"), F.TargetSlot);                           // (his own: nobody)
		if (R.W(T, k, TEXT("last")) != -1)
		{
			Is(TEXT("last"), F.LastAttacker);                    // (the computer player takes it away again)
		}
		Is(TEXT("latch"), F.PressLatch, 0xFFFF);
		Is(TEXT("combo"), F.ComboStep);
		Is(TEXT("x1fa"), F.CornerRun);
		Is(TEXT("x203"), F.EntryTimer);
		Is(TEXT("x206"), F.BlockCooldown);
		Is(TEXT("x207"), F.SpecialBurnWindow);
		Is(TEXT("c200"), F.HandOver);
		Is(TEXT("tapd"), F.TapDir);
		Is(TEXT("tapt"), F.TapTimer);
		Is(TEXT("turn"), F.TurnOverMove);
		Is(TEXT("atrope"), F.bAtRopes ? 1 : 0);
		Is(TEXT("stick"), F.StickDir);
		Is(TEXT("r2held"), F.R2Held);
		Is(TEXT("par"), F.Partner ? (int32)(F.Partner - Men) : -1);
		// the root offset's key: frames, frame, from, to, mode
		const FSD2MotionPose& P = F.Runner.Pose;
		const int32 r0 = R.W(T, k, TEXT("r0"));
		auto Root = [&](const TCHAR* Name, int32 Got, int32 Want)
		{
			if (Got != Want)
			{
				D.Add({ Name, Got, Want });
			}
		};
		Root(TEXT("rn"), P.RootN, r0 & 0xFF);
		Root(TEXT("rk"), FMath::Min(P.RootK, P.RootN), FMath::Min((r0 >> 8) & 0xFF, r0 & 0xFF));
		Is(TEXT("r1"), P.RootStart.X);
		Is(TEXT("r2"), P.RootStart.Y);
		Is(TEXT("r3"), P.RootStart.Z);
		Is(TEXT("r4"), P.RootTarget.X);
		Is(TEXT("r5"), P.RootTarget.Y);
		Is(TEXT("r6"), P.RootTarget.Z);
		Root(TEXT("r7"), P.RootMode, R.W(T, k, TEXT("r7")) & 0xFF);
		const FVector C = F.BodyCentre();
		Is(TEXT("by"), FMath::RoundToInt(C.Y), -1, Slack);
		Is(TEXT("bx"), FMath::RoundToInt(C.X), -1, Slack);
		Is(TEXT("bz"), FMath::RoundToInt(C.Z), -1, Slack);
		Is(TEXT("pushx"), FMath::RoundToInt32(F.PushAccum.X));
		Is(TEXT("pushz"), FMath::RoundToInt32(F.PushAccum.Y));
		Is(TEXT("heady"), F.HeadYaw, 0xFFFF);
		Is(TEXT("headp"), F.HeadPitch, 0xFFFF);
		Is(TEXT("sw"), (int32)F.StateWord);
		return D;
	}

	/** where he can be hit against the recorded points: the first one that lies elsewhere. A man in a move is no body for the contacts:
	 *  his points are those the rope test took before he was handled, so the ones of the tick before (Before) */
	static bool ComparePoints(const FSD2Fighter& F, const TArray<FSD2Sphere>& Before, bool bRopeTest, const FSD2Recording& R, int32 T, int32 k, FReplayDiff& Out)
	{
		const TArray<FSD2Sphere>& Mine = F.HurtVolumes.Num() ? F.HurtVolumes : Before;
		if (!R.Has(0, PointName(0, 0)) || !(F.Flags & SD2Flags::Solid) || (F.HurtVolumes.Num() == 0 && !bRopeTest) || Mine.Num() != NumPoints)
		{
			return true;
		}
		bool bSame = true;
		for (int32 i = 0; i < NumPoints; ++i)
		{
			int32 By[3];
			for (int32 a = 0; a < 3; ++a)
			{
				const int32 Got = FMath::FloorToInt32(Mine[i].Center[a]), Want = R.W(T, k, PointName(i, a));
				By[a] = Got - Want;
				if (By[a] != 0 && bSame)
				{
					Out = { PointName(i, a), Got, Want };
					bSame = false;
				}
			}
			if (By[0] != 0 || By[1] != 0 || By[2] != 0)
			{
				Out.More += FString::Printf(TEXT(" q%d %d %d %d"), i, By[0], By[1], By[2]);
			}
		}
		return bSame;
	}

	// ---- the things
	static constexpr uint32 ThingFlags = SD2Flags::Solid | SD2Flags::Grappled | SD2Flags::Attacking | SD2Flags::NoBoundary | SD2Flags::Immovable
		| SD2Flags::NoCollide;

	/** his hands hold it (whose it stays for the contacts) */
	static bool IsHeld(int32 Id)
	{
		return (Id >= 0x5DE && Id <= 0x5EB && Id != 0x5E4) || Id == 0x5EE || Id == 0x5EF || Id == 0x5FD || Id == 0x607 || Id == 0x648 || (Id >= 0x65E && Id <= 0x661);
	}

	/** whoever comes in a tick, and what is made in it: his turn among all of them */
	static int32 Turn(int32 T, int32 Place) { return T * 16 + 1 + Place; }

	/** Rank: its place among the things in the order the match makes them */
	static void PutThing(FSD2Prop& P, const FSD2Recording& R, int32 T, int32 Slot, int32 Rank, FSD2Fighter* Men)
	{
		auto At = [&R, Slot](int32 t, const TCHAR* Name) { return R.I(t, Slot, Name); };
		const int32 Type = At(T, TEXT("type"));
		if (Type < 0)
		{
			P.Empty();
			return;
		}
		if (P.Type != Type)
		{
			P.BecomeA(Type);
		}
		// it is that thing since... (what came during the match is pushed after the men)
		int32 Since = T;
		while (Since > 0 && At(Since - 1, TEXT("type")) == Type)
		{
			--Since;
		}
		const FSD2MatchRules Rules = FSD2MatchRules::FromBlock(R.Rules);
		const bool bBrought = Slot < 4 && (Rules.bHardcore || (Rules.bTlc && !(Rules.bLadder && Slot == 0)));         // made after the men
		P.Made = Since || bBrought ? Turn(Since, Rank) : 0;
		P.Entered = Since ? P.Made : 0;
		P.Unlink();
		auto ManOf = [&](int32 t) { const int32 By = At(t, TEXT("car")); return By >= 0 && By < R.Men ? &Men[By] : nullptr; };
		P.Holder = nullptr;
		for (int32 t = T; t >= Since && !P.Holder; --t)
		{
			P.Holder = IsHeld(At(t, TEXT("mot"))) ? ManOf(t) : nullptr;
		}
		P.Record = 0;
		// a table somebody has gone through stays in pieces: the frame of its track that has the event B0 10 (barricade_table_findings.md B.4)
		static const int32 Breaks[][2] = { { 0x626, 4 }, { 0x62C, 88 }, { 0x62E, 78 }, { 0x62F, 98 } };
		for (int32 t = Since; t <= T && (P.Rules.bFlatWhenBroken || P.Rules.bWoodenTable); ++t)
		{
			for (const auto& B : Breaks)
			{
				P.Record |= At(t, TEXT("mot")) == B[0] && At(t, TEXT("var")) == 5 && At(t, TEXT("fr")) > B[1];
			}
		}
		P.Runner.Pose = FSD2MotionPose();
		P.Runner.Pose.MakeOneBone();
		PutPose(P.Runner, T, Since + 1, At, &P);
		P.Runner.Pose.bIgnoreRootY = P.Runner.Id == 0x5EC || (P.Rules.bOnShelf && P.Runner.Id == 0x5DC);
		P.Unlink();
		P.Carrier = ManOf(T);
		P.Occupant = nullptr;
		P.TouchedMen = FSD2TouchList();
		PutThingValues(P, R, T, Slot);
		P.UpdateModel();
		P.BuildSpheres();
		PutThingValues(P, R, T, Slot);
	}

	static void PutThingValues(FSD2Prop& P, const FSD2Recording& R, int32 T, int32 Slot)
	{
		P.X = R.I(T, Slot, TEXT("x"));
		P.Y = R.I(T, Slot, TEXT("y"));
		P.Z = R.I(T, Slot, TEXT("z"));
		P.Facing = R.I(T, Slot, TEXT("fac")) & 0xFFF;
		P.Location = (uint8)R.I(T, Slot, TEXT("loc"));
		P.BodyRadius = R.I(T, Slot, TEXT("rad"));
		P.Flags = (P.Flags & ~ThingFlags) | ((uint32)R.I(T, Slot, TEXT("flags")) & ThingFlags);
		P.VX = R.I(T, Slot, TEXT("vx"));
		P.VY = R.I(T, Slot, TEXT("vy"));
		P.VZ = R.I(T, Slot, TEXT("vz"));
		P.bOccupied = R.I(T, Slot, TEXT("f0")) != 0;
		P.bHitSomething = R.I(T, Slot, TEXT("hit")) == 1;
		P.DismountAngle = R.I(T, Slot, TEXT("dis"));
		const FVector Body(R.I(T, Slot, TEXT("bx")), R.I(T, Slot, TEXT("by")), R.I(T, Slot, TEXT("bz")));
		for (FVector& S : P.Spheres)
		{
			S += Body - P.Centre;
		}
		P.Centre = Body;
	}

	static TArray<FReplayDiff> CompareThing(const FSD2Prop& P, const FSD2Recording& R, int32 T, int32 Slot, const FSD2Fighter* Men)
	{
		TArray<FReplayDiff> D;
		auto Is = [&](const TCHAR* Name, int32 Got, int32 Mask = -1, int32 Off = 0)
		{
			const int32 Want = R.I(T, Slot, Name);
			if (FMath::Abs((Got & Mask) - (Want & Mask)) > Slack)
			{
				D.Add({ Name, Got & Mask, Want & Mask });
			}
		};
		Is(TEXT("type"), P.Type);
		if (P.Type < 0 || D.Num())
		{
			return D;
		}
		Is(TEXT("mot"), P.Runner.Id, 0xFFFF);
		if (D.Num() == 0 && P.Runner.Id >= 0)
		{
			Is(TEXT("var"), P.Runner.Var);
			Is(TEXT("sel"), P.Runner.Sel);
			Is(TEXT("fr"), P.Runner.Frame);
		}
		Is(TEXT("x"), P.X);
		Is(TEXT("z"), P.Z);
		Is(TEXT("y"), P.Y);
		Is(TEXT("fac"), P.Facing, 0xFFF);
		Is(TEXT("loc"), P.Location);
		if (R.G(T, TEXT("jump")) == 2)
		{
			return D;                                            // the area has just been built: the rest is still whatever the memory held
		}
		Is(TEXT("rad"), P.BodyRadius);
		Is(TEXT("flags"), (int32)P.Flags, (int32)ThingFlags);
		Is(TEXT("vx"), P.VX);
		Is(TEXT("vy"), P.VY);
		Is(TEXT("vz"), P.VZ);
		Is(TEXT("car"), P.Carrier ? (int32)(P.Carrier - Men) : -1);
		Is(TEXT("f0"), P.bOccupied ? 1 : 0);
		if (((uint32)R.I(T, Slot, TEXT("hit")) | 1) == 1)
		{
			Is(TEXT("hit"), P.bHitSomething ? 1 : 0);            // (nobody sets it for an arena's things: it is whatever the memory held)
		}
		if (R.I(T, Slot, TEXT("dis")) >= -1 && R.I(T, Slot, TEXT("dis")) < 0x1000)
		{
			Is(TEXT("dis"), P.DismountAngle);                    // (only set for what a man can lie on: the others' is whatever the memory held)
		}
		Is(TEXT("bx"), FMath::RoundToInt32(P.Centre.X), -1, 1);
		Is(TEXT("by"), FMath::RoundToInt32(P.Centre.Y), -1, 1);
		Is(TEXT("bz"), FMath::RoundToInt32(P.Centre.Z), -1, 1);
		const FSD2MotionPose& Pose = P.Runner.Pose;
		Is(TEXT("r1"), Pose.RootStart.X);
		Is(TEXT("r2"), Pose.RootStart.Y);
		Is(TEXT("r3"), Pose.RootStart.Z);
		Is(TEXT("r4"), Pose.RootTarget.X);
		Is(TEXT("r5"), Pose.RootTarget.Y);
		Is(TEXT("r6"), Pose.RootTarget.Z);
		return D;
	}

	/** the end of a frame's volumes, after everybody and everything is in place */
	static void Finish(FSD2Fighter& F)
	{
		F.BuildVolumes();
	}
};

namespace
{
	/** the computer players of a recorded match: the port's think along from the bell on, with the game's own random numbers, and what they
	 *  decide is compared with what SD2's had in mind. After a difference a man's is left alone until he has nothing going on */
	struct FReplayCpus
	{
		FSD2AiShared Shared;
		TUniquePtr<FSD2CpuController> Cpu[4];
		bool bOn[4] = {};
		bool bKnown[4] = {};                                     // the recording has seen him make up his mind
		bool bNumbers = true;                                    // they drew as many random numbers as SD2's
		int32 Drawn[4] = {};                                     // how many each of them
		bool bOthers = false;                                    // numbers were drawn while somebody's mind is not known: perhaps by him

		/** a new mind's three values that nobody has set yet: they are whatever the memory held */
		void PutUnset(const FSD2Recording& R, int32 T, int32 k)
		{
			Cpu[k]->Param = (uint16)R.W(T, k, TEXT("apar"));
			Cpu[k]->SwitchSlot = (uint8)R.W(T, k, TEXT("aswi"));
			Cpu[k]->RefCooldown = (uint16)R.W(T, k, TEXT("arfc"));
		}

		static bool Recorded(const FSD2Recording& R) { return R.Has(1, TEXT("lcg")) && R.Has(0, TEXT("aact")); }

		/** (of a man who has only just come in the recording knows neither what he has in mind nor his points for a few ticks) */
		static bool IsSeen(const FSD2Recording& R, int32 T, int32 k) { return !R.Has(0, TEXT("amind")) || R.W(T, k, TEXT("amind")) != 0; }

		/** what is going on in his mind has no object: everything else about it is in the recording. (A recording can begin while he is
		 *  thinking, with half of it noted: only what was written since then counts) */
		bool IsFree(const FSD2Recording& R, int32 T, int32 k)
		{
			if (!IsSeen(R, T, k))
			{
				return false;
			}
			bKnown[k] |= T > 0 && R.G(T, TEXT("clock")) > R.G(0, TEXT("clock")) && (R.W(T, k, TEXT("aact")) != R.W(T - 1, k, TEXT("aact")) || !IsSeen(R, T - 1, k));
			return bKnown[k] && R.W(T, k, TEXT("aobj")) == 0 && R.W(T, k, TEXT("aoob")) == 0;
		}

		void Init(const FSD2Recording& R, FSD2Fighter* Men, int32 Num, const FSD2MatchRules& Rules, const FSD2Referee& Ref)
		{
			const int32 Skill = R.G(0, TEXT("diff"));
			Shared.Setup = FSD2AiMatchSetup::FromRules(Rules, Skill);
			Shared.Referee = &Ref;
			for (int32 k = 0; k < Num; ++k)
			{
				Make(Men[k], k, Skill);
			}
		}
		void Make(FSD2Fighter& Man, int32 k, int32 Skill)
		{
			Cpu[k] = MakeUnique<FSD2CpuController>();
			Cpu[k]->Init(Man, nullptr, Skill);
			Cpu[k]->SetShared(&Shared);
			bOn[k] = bKnown[k] = false;
		}

		/** his mind as recorded (when nothing is going on) */
		void Put(const FSD2Recording& R, int32 T, int32 k)
		{
			PutValues(R, T, k);
			bOn[k] = true;
		}
		void PutValues(const FSD2Recording& R, int32 T, int32 k)
		{
			FSD2CpuController& C = *Cpu[k];
			C.ActionSlot.Make(C, 0);
			C.OverrideSlot.Obj.Reset();
			C.ActionId = (uint8)R.W(T, k, TEXT("aact"));
			C.OverrideReq = (uint8)R.W(T, k, TEXT("aovq"));
			C.OverrideRun = (uint8)R.W(T, k, TEXT("aovr"));
			C.Param = (uint16)R.W(T, k, TEXT("apar"));
			C.RetargetCooldown = (uint16)R.W(T, k, TEXT("artc"));
			C.SwitchSlot = (uint8)R.W(T, k, TEXT("aswi"));
			C.RefCooldown = (uint16)R.W(T, k, TEXT("arfc"));
			C.RevLatchGrab = (uint8)R.W(T, k, TEXT("arvg"));
			C.RevLatchStrike = (uint8)R.W(T, k, TEXT("arvs"));
			C.AiTicks = (uint32)R.W(T, k, TEXT("aitk"));
			C.HitLatch = (uint8)R.W(T, k, TEXT("ahit"));
			C.GetSelf()->HitFlag = WasHit(R, T, k);
			C.GetSelf()->LastAttacker = R.W(T, k, TEXT("last"));
		}

		/** the hit counter after a tick. Older recordings do not have it, but the latch follows it: a tick later it is on, and one more tick
		 *  later both are off */
		static int32 WasHit(const FSD2Recording& R, int32 T, int32 k)
		{
			if (R.Has(0, TEXT("hit94"))) return R.W(T, k, TEXT("hit94"));
			return R.W(T, k, TEXT("ahit")) == 1 || (T + 1 < R.Ticks && R.W(T + 1, k, TEXT("ahit")) == 1) ? 1 : 0;
		}

		/** the computer players' part of a tick; the men are as they were after the tick before */
		void Tick(const FSD2Recording& R, int32 T, int32 Num, FSD2Rng& Rng)
		{
			Shared.MatchTick = R.G(T - 1, TEXT("clock"));
			const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
			Shared.Setup.Arena = Catalog ? Catalog->FindArena(R.G(T - 1, TEXT("stage"))) : nullptr;      // (at the end of a tick they can be in the next one)
			Shared.Rng = Rng;
			Shared.Rng.Index = (uint8)R.G(T, TEXT("rand"));
			Shared.Rng.Lcg = (uint32)R.G(T - 1, TEXT("lcg"));
			bool bAll = true;
			// (whoever came later thinks later)
			TArray<int32> Turns;
			for (int32 k = 0; k < Num; ++k) Turns.Add(k);
			Turns.StableSort([this](int32 A, int32 B) { return Cpu[A]->GetSelf()->Made < Cpu[B]->GetSelf()->Made; });
			for (const int32 k : Turns)
			{
				// (a referee draws nothing while he does his work, only when he makes up his mind)
				bAll &= bOn[k] || (Cpu[k]->GetSelf()->ControlType == ESD2MatchRole::Referee && R.W(T, k, TEXT("aovr")) != 0) || !(Cpu[k]->GetSelf()->Flags & SD2Flags::Solid);
				// (what a player presses while the computer has his man: the recording knows as much of it as SD2 let through)
				const uint16 Pad = Cpu[k]->GetSelf()->bHumanSlot ? (uint16)R.W(T, k, TEXT("abase")) : 0;
				const int32 Drawn0 = Shared.Rng.TableDraws + Shared.Rng.LcgDraws;
				ON_SCOPE_EXIT { Drawn[k] = Shared.Rng.TableDraws + Shared.Rng.LcgDraws - Drawn0; };
				if (bOn[k])
				{
					Cpu[k]->Tick(Pad);
				}
				else
				{
					// what he is doing is not known, but what he waits for is counted all the same (and he sees that he was hit)
					if (IsSeen(R, T - 1, k)) PutValues(R, T - 1, k);
					Cpu[k]->BeginTick(Pad);
					Cpu[k]->RunBehaviours();
				}
			}
			const bool bSame = Shared.Rng.Lcg == (uint32)R.G(T, TEXT("lcg")) && Shared.Rng.Index == (uint8)R.G(T, TEXT("rand0"));
			bNumbers = !bAll || bSame;
			bOthers = !bAll && !(bSame && Shared.Rng.LcgDraws == 0 && Shared.Rng.Lcg == (uint32)R.G(T - 1, TEXT("lcg")));
		}

		/** the first thing he has in mind that SD2's man had not, or nothing */
		FReplayDiff Differ(const FSD2Recording& R, int32 T, int32 k) const
		{
			const FSD2CpuController& C = *Cpu[k];
			const FReplayDiff All[] = {
				{ TEXT("aact"), C.ActionId, R.W(T, k, TEXT("aact")) }, { TEXT("aovq"), C.OverrideReq, R.W(T, k, TEXT("aovq")) }, { TEXT("aovr"), C.OverrideRun, R.W(T, k, TEXT("aovr")) },
				{ TEXT("aobj"), !C.ActionSlot.IsEmpty(), R.W(T, k, TEXT("aobj")) }, { TEXT("aoob"), !C.OverrideSlot.IsEmpty(), R.W(T, k, TEXT("aoob")) },
				{ TEXT("abtn"), C.Buttons, R.W(T, k, TEXT("abtn")) }, { TEXT("abase"), C.Base, R.W(T, k, TEXT("abase")) }, { TEXT("apar"), C.Param, R.W(T, k, TEXT("apar")) },
				{ TEXT("artc"), C.RetargetCooldown, R.W(T, k, TEXT("artc")) }, { TEXT("aswi"), C.SwitchSlot, R.W(T, k, TEXT("aswi")) }, { TEXT("arfc"), C.RefCooldown, R.W(T, k, TEXT("arfc")) },
				{ TEXT("arvg"), C.RevLatchGrab, R.W(T, k, TEXT("arvg")) }, { TEXT("arvs"), C.RevLatchStrike, R.W(T, k, TEXT("arvs")) }, { TEXT("aitk"), (int32)C.AiTicks, R.W(T, k, TEXT("aitk")) },
				{ TEXT("ahit"), C.HitLatch, R.W(T, k, TEXT("ahit")) }, { TEXT("asit"), C.P.Situation, C.IsRunning() ? R.W(T, k, TEXT("asit")) : C.P.Situation } };
			for (const FReplayDiff& X : All)
			{
				if (X.Got != X.Want) return X;
			}
			return { nullptr, 0, 0 };
		}
	};

	/** what stands in an area, and how many random numbers it drew in its last turn */
	struct FReplayStand : public FSD2StageObjects
	{
		int32 Draws = 0;
		virtual void LateStep() override
		{
			const int32 Before = Rng->TableDraws;
			FSD2StageObjects::LateStep();
			Draws = Rng->TableDraws - Before;
		}
	};

	struct FReplayMatch
	{
		FSD2Fighter W[4];
		int32 N = 2;
		FSD2Arena Arena;
		FSD2RingSim Ring;
		FSD2Referee Ref;
		FSD2ContinuousMatch Continuous;                          // falls that do not end the match
		FSD2ObjectPass Pass;
		FSD2MatchRules Rules;
		FSD2Rng Rng;
		FSD2Cell Cage;                                           // the walls and doors around the ring
		FSD2Prize Title;                                         // what hangs over it
		bool bTitle = false;
		FReplayCpus Cpus;
		bool bCpus = false;
		const USD2RunInFeature* RunIns = nullptr;                // how somebody runs in...
		const FSD2AisleEnd* Aisle = nullptr;                     // ...and where
		const USD2SlobberFeature* Slobber = nullptr;             // what is special about the opponents of the slobber knocker
		const USD2RumbleFeature* Rumble = nullptr;               // the royal rumble's numbers...
		FSD2Rumble Flow;                                         // ...and how it goes
		FSD2MatchPads Pads;                                      // (nobody presses anything)
		TArray<int32> PadOfPlace;
		TArray<TUniquePtr<FSD2Prop>> Owned;
		TArray<FSD2Prop*> Props;                                 // in the order the match makes them
		TArray<int32> SlotOf;                                    // the recording's slot of each, -1 = it has lost its place to another
		const USD2ArenaCatalog* Catalog = nullptr;
		const USD2ArenaData* Data = nullptr;                     // the area they are in
		int32 Home = 0;                                          // the arena the match belongs to
		TSet<int32> BrokenWalls;                                 // the areas whose weak wall is broken through
		TArray<FSD2ExitTrigger> Exits;                           // the ways out...
		int32 LeadsTo = -1;                                      // ...and where they go in this tick
		FIntVector ComeIn = FIntVector::ZeroValue;
		TUniquePtr<FReplayStand> Stand;                          // what else stands there; null = nothing
		TArray<int32> Untimed;                                   // its steam and traffic of which nobody knows when it comes next
		TArray<FSD2Prop*> InMatch;                               // all of it, what the men know of
		int32 Now = 0, StandDraws = 0;
		bool bWhole = false;                                     // the tick's random numbers were the port's own from its first handler on
		/** it is decided: FALL, KNOCK OUT, ... stands over the men, who go on with what they do (FUN_80018520 and the like) */
		bool bOver = false;
		/** the match loop ends before it reads the pads and the message's starts with a step: the tick of the decision has two */
		void BeginMessage(const FSD2Recording& R, int32 T)
		{
			bOver = true;
			for (int32 i = 0; i < N; ++i) W[i].bHuman = true;        // (no computer player moves anybody now)
			Step(R, T, false, Rng.Index);
		}
		bool bTrial = false;                                     // (nobody goes anywhere)
		int32 Chars[4] = { -1, -1, -1, -1 };
		int32 HandlerDraws = 0, ContactDraws = 0;
		int32 Masks[4] = {};                                     // the parts each man hit with before this tick's contacts
		TArray<FSD2Sphere> Before[4];                            // where each man could be hit before his turn
		bool bRopeTest[4] = {};                                  // and whether the game looked if he reaches the ropes
		FSD2MatchView View;                                      // what the camera shows
		int32 OldShot[4] = { -1, -1, -1, -1 };                   // the motion a man was put into, when it may have a camera nobody knows of
		int32 Refused = 0;
		FString Missing;
		FString NotIn;                                           // why the last moment was no way in

		TArray<FSD2Fighter*> All()
		{
			TArray<FSD2Fighter*> R;
			for (int32 i = 0; i < N; ++i) R.Add(&W[i]);
			return R;
		}
		TArray<FSD2Fighter*> ByPlace()
		{
			TArray<FSD2Fighter*> R;
			R.Init(nullptr, 4);
			for (int32 i = 0; i < N; ++i) R[W[i].Index] = &W[i];
			return R;
		}

		bool Setup(const FSD2Recording& R)
		{
			N = R.Men;
			Rules = FSD2MatchRules::FromBlock(R.Rules);
			Ref.Continuous = &Continuous;
			Catalog = USD2ArenaCatalog::Get();
			Home = Catalog ? Catalog->HomeOf(R.Stage) : 0;
			RunIns = Feature<USD2RunInFeature>(TEXT("Single"));
			Slobber = Rules.bSlobber ? Feature<USD2SlobberFeature>(TEXT("SlobberKnocker")) : nullptr;
			Rumble = Rules.bOverTheTop ? Feature<USD2RumbleFeature>(TEXT("RoyalRumble")) : nullptr;
			if (Rumble) Flow.Begin(N, Rumble->Entrants - N);
			Build(R.Stage, R.Slots);
			if (!People(R, 0) || !Things(R, 0))
			{
				return false;
			}
			if (Rules.bTag)
			{
				for (int32 i = 0; i < N; ++i)
				{
					W[i].PadIndex = R.W(0, i, TEXT("pad"));
					W[i].bHumanSlot = R.W(0, i, TEXT("hslot")) != 0;
				}
				USD2TagFeature::PairUp(ByPlace());                   // (what else it does to them is in the recording)
				for (int32 i = 0; i < N; ++i) W[i].bSharesPad = (R.G(0, TEXT("share")) >> (W[i].Index >> 1) & 1) != 0;
			}
			if (FReplayCpus::Recorded(R))
			{
				bCpus = true;
				Cpus.Init(R, W, N, Rules, Ref);
			}
			bTitle = Rules.bLadder && R.Has(1, TEXT("tx"));
			Title.Rng = &Rng;
			Title.HitThisFrame = [this] { return All().ContainsByPredicate([](const FSD2Fighter* F) { return F->bPadShakes; }); };
			return true;
		}

		/** an area: its floor, its ways out, what stands there. Slots: how many places the things have */
		void Build(int32 Stage, int32 Slots)
		{
			Data = Catalog ? Catalog->LoadArena(Stage) : nullptr;
			Rules.Stage = Stage;
			Arena = Data ? Data->MakeArena(Rules) : FSD2Arena::Default();
			Aisle = Data && Data->bHasAisle ? &Data->AisleEnd : nullptr;
			FSD2Prop::ExtraItemTypes().Reset();
			for (const FSD2ArenaItemType& X : Data ? Data->ItemTypes : TArray<FSD2ArenaItemType>())
			{
				FSD2Prop::ExtraItemTypes().Add(X.Type, X);
			}
			Owned.Reset();
			Props.Reset();
			SlotOf.Reset();
			// what the match brings, then what the arena places, in the order the game makes them
			const TArray<FSD2ArenaPropSetup> Placed = Data ? ASD2ArenaThingActor::Placements(*Data, Rules) : TArray<FSD2ArenaPropSetup>();
			auto Add = [&](TUniquePtr<FSD2Prop> P, int32 Slot)
			{
				P->Slot = Slot;
				SlotOf.Add(Slot);
				Wire(*P);
				Props.Add(P.Get());
				Owned.Add(MoveTemp(P));
			};
			for (const bool bMatch : { true, false })
			{
				for (const FSD2ArenaPropSetup& S : bMatch ? TArray<FSD2ArenaPropSetup>() : Placed)
				{
					if (S.Slot < Slots && !SlotOf.Contains(S.Slot)) Add(ASD2ArenaThingActor::MakePlaced(S, &Arena), S.Slot);
				}
				for (int32 s = 0; s < (bMatch ? FMath::Min(4, Slots) : Slots); ++s)
				{
					if (SlotOf.Contains(s) || (bMatch && Placed.ContainsByPredicate([s](const FSD2ArenaPropSetup& S) { return S.Slot == s; }))) continue;
					Add(MakeUnique<FSD2Prop>(-1), s);
					Props.Last()->Empty();
				}
			}
			BuildExits();
			Untimed.Reset();
			Stand.Reset();
			if (Data && Data->StageObjects.Num())
			{
				Stand = MakeUnique<FReplayStand>();
				Stand->Objects = Data->StageObjects;
				Stand->bWallBroken = BrokenWalls.Contains(Stage);
				Stand->Referee = &Ref;
				Wire(*Stand);
				Stand->SpawnItem = [this](int32 Type, const FVector& At) { return MakeThing(Type, At, INDEX_NONE); };
				Stand->BreakSlot = [this](int32 Slot) { if (FSD2Prop* P = FSD2Prop::InSlot(Props, Slot)) P->Record = 1; };
				Stand->SendVehicle = [this](int32 Type, const FVector& At, int32 Slot)
				{
					FSD2Prop* P = FSD2Prop::InSlot(Props, Slot) ? nullptr : FSD2Prop::Vacate(Props, Slot);
					if (P) P->ComeBy(Type, At, Data->ComesInAt());
					if (P) Number(*P);
					return P != nullptr;
				};
				Stand->WallBroken = [this]
				{
					BrokenWalls.Add(Rules.Stage);
					BuildExits();
				};
			}
			Gather();
		}
		void BuildExits()
		{
			Exits = Rules.bExits && Catalog ? SD2Backstage::BuildTriggers(*Catalog, Rules.Stage, Home, false, BrokenWalls.Contains(Rules.Stage)) : TArray<FSD2ExitTrigger>();
		}
		void Wire(FSD2Prop& P)
		{
			P.Arena = &Arena;
			P.Ring = &Ring;
			P.Rng = &Rng;
			P.bCageRules |= Rules.bCage;
			P.DropItem = [this](int32 Slot, int32 Type, const FVector& At) { MakeThing(Type, At, Slot); };
			P.IsSeen = [this](const FSD2Mat3& Turn, const FVector& At, TConstArrayView<FIntVector> Corners) { return View.Faces(Turn, At, Corners); };
		}
		void Gather()
		{
			InMatch = Props;
			if (Stand) InMatch.Insert(Stand.Get(), 0);
		}
		/** it has come in this tick */
		void Number(FSD2Prop& P) { P.Entered = P.Made = FSD2ReplayMan::Turn(Now, SlotOf.IndexOfByKey(P.Slot)); }

		/** ASD2MatchGameMode::MakeThing */
		bool MakeThing(int32 Type, const FVector& At, int32 Slot)
		{
			Slot = Slot < 0 ? FSD2Prop::FreeSlot(Props) : Slot;
			if (Slot < 0) return false;
			FSD2Prop* P = FSD2Prop::Vacate(Props, Slot);
			if (!P)
			{
				SlotOf[SlotOf.IndexOfByKey(Slot)] = INDEX_NONE;      // (what was there has no place any more)
				Owned.Add(MakeUnique<FSD2Prop>(-1));
				P = Owned.Last().Get();
				P->Slot = Slot;
				Wire(*P);
				Props.Add(P);
				SlotOf.Add(Slot);
				Gather();
			}
			P->Make(Type, At, Data->StartsAt());
			Number(*P);
			return true;
		}

		/** the area they are in is newer than the men: its turn is after theirs */
		void AreaComes()
		{
			Pass.PutStage(FSD2ReplayMan::Turn(Now, -1));
			if (Stand) Stand->Entered = Stand->Made = FSD2ReplayMan::Turn(Now, -1);
		}

		/** the match goes into another area, as ASD2MatchGameMode::ChangeStage */
		void ChangeArea(int32 Slots)
		{
			const int32 Dest = LeadsTo;
			LeadsTo = -1;
			const USD2ArenaData* Next = Catalog->LoadArena(Dest);
			SD2Backstage::Arrive(ByPlace(), ComeIn, Catalog->ExitRules, Next ? Next->ComesInAt() : 1);
			for (int32 i = 0; i < N; ++i) W[i].SlotProp = nullptr;
			Pass.ForgetThings();
			Build(Dest, Slots);
			AreaComes();
			View.Reset(MenByPlace());
			for (FSD2Prop* P : Props) Number(*P);
			if (Stand) Stand->Begin();
			Pass.NoteThings();
		}

		/** an area where the random numbers of the whole tick are known: no camera and no crowd draws any */
		bool IsBackstage(const FSD2Recording& R) const { return Data && !Data->bHasRing && R.Has(1, TEXT("rando")); }

		/** what stands in the area, before the things. When its steam or its traffic comes next the recording does not say: it comes when
		 *  the game draws more numbers than the rest of them needs */
		void Foresee(const FSD2Recording& R, int32 T)
		{
			if (!Stand || Untimed.Num() == 0) return;
			auto Draws = [&](uint32 Come)
			{
				FSD2StageObjects Try(*Stand);
				FSD2Rng Own = Rng;
				Own.TableDraws = 0;
				Try.Rng = &Own;
				Try.SpawnItem = nullptr;
				Try.BreakSlot = nullptr;
				Try.SendVehicle = nullptr;
				Try.WallBroken = nullptr;
				for (int32 u = 0; u < Untimed.Num(); ++u) Try.State[Untimed[u]].Timer = Come >> u & 1 ? 1 : 0x7FFF;
				Try.TickObjects(All());
				return Own.TableDraws;
			};
			const int32 Want = R.G(T, TEXT("no"));
			uint32 Come = 0;
			while (Come < (1u << Untimed.Num()) && Draws(Come) != Want) ++Come;
			for (int32 u = Untimed.Num() - 1; u >= 0; --u)
			{
				const bool bComes = Come < (1u << Untimed.Num()) && (Come >> u & 1);
				Stand->State[Untimed[u]].Timer = bComes ? 1 : 0x7FFF;
				if (bComes) Untimed[u] = -1;
			}
			Untimed.Remove(-1);
		}
		/** how far a fountain is at the end of a tick: the count from which it takes the numbers the recording has in the ticks that follow */
		void FindFountain(const FSD2Recording& R, int32 T, int32 Index)
		{
			const FSD2ArenaStageObject& O = Stand->Objects[Index];
			FSD2Referee Clock;
			FSD2Rng Own;
			FSD2Fighter Seen[4];
			TArray<FSD2Fighter*> Men;
			for (int32 i = 0; i < N; ++i) Men.Add(&Seen[i]);
			FSD2StageObjects::FState Best;
			int32 Most = -1;
			for (int32 Start = -O.Frames; Start < 2 * O.Frames + 4; ++Start)
			{
				for (const bool bLow : { false, true })
				{
					FSD2StageObjects Try;
					Try.Objects.Add(O);
					Try.Rng = &Own;
					Try.Referee = &Clock;
					Try.Begin();
					Try.State[0].Timer = Start;
					Try.State[0].bLow = bLow;
					const FSD2StageObjects::FState Begun = Try.State[0];
					int32 Right = 0;
					for (int32 t = T + 1; t < FMath::Min(T + 200, R.Ticks) && R.G(t, TEXT("jump")) == 0 && R.G(t, TEXT("result")) == 0; ++t)
					{
						for (int32 i = 0; i < N; ++i)
						{
							Seen[i].Loco.X = R.W(t, i, TEXT("x"));
							Seen[i].Loco.Z = R.W(t, i, TEXT("z"));
							Seen[i].AnchorY = R.W(t, i, TEXT("y"));
						}
						Clock.Clock = R.G(t, TEXT("clock"));
						Own.Index = (uint8)R.G(t, TEXT("rando"));
						Own.TableDraws = 0;
						Try.TickObjects(Men);
						const int32 Others = R.G(t, TEXT("no")) - Own.TableDraws;
						Right += Others == 0 || Others == 2;         // (a car that comes takes two)
					}
					if (Right > Most)
					{
						Most = Right;
						Best = Begun;
					}
				}
			}
			Stand->State[Index] = Best;
		}
		/** the recording begins, or ticks are missing: when everything comes nobody knows. It is the end of a tick */
		void Forget(const FSD2Recording& R, int32 T)
		{
			Now = T;
			Untimed.Reset();
			LeadsTo = -1;
			BuildExits();
			if (!Stand) return;
			FSD2Rng Own;
			Stand->Rng = &Own;
			Stand->Begin();
			Stand->Rng = &Rng;
			Stand->Spray.Reset();
			Stand->bLeaving = false;
			for (int32 i = 0; i < Stand->Objects.Num(); ++i)
			{
				const ESD2StageObjectKind Kind = Stand->Objects[i].Kind;
				if (Kind == ESD2StageObjectKind::Steam || Kind == ESD2StageObjectKind::Traffic) Untimed.Add(i);
				if (Kind == ESD2StageObjectKind::Fountain) FindFountain(R, T, i);
			}
		}
		/** the ways out and what stands there in a tick that is not played: the men are put where they are */
		void TickArea(const FSD2Recording& R, int32 T)
		{
			Now = T;
			Rng.Index = (uint8)R.G(T, TEXT("rando"));
			TickExits();
			LeadsTo = -1;
			if (!Stand) return;
			Foresee(R, T);
			Stand->TickObjects(All());
			Stand->LastStep();
		}
		/** ticks until every drop of its showers is one that somebody has seen fall */
		int32 Settles() const
		{
			int32 T = 0;
			for (const FSD2ArenaStageObject& O : Stand ? Stand->Objects : TArray<FSD2ArenaStageObject>())
			{
				T = O.Kind == ESD2StageObjectKind::Shower ? FMath::Max(T, O.Frames) : T;
			}
			return T;
		}
		void TickExits()
		{
			if (Exits.Num() == 0) return;
			if (const FSD2ExitTrigger* Out = SD2Backstage::TickExits(Exits, ByPlace(), Ref.State == 1, Catalog->ExitRules, [](const FSD2ExitTrigger&, const FSD2ExitArrowLook&) {}))
			{
				LeadsTo = Out->Dest;
				ComeIn = Out->Arrive;
				if (Stand) Stand->bLeaving = true;
			}
		}

		template <typename T> static const T* Feature(const TCHAR* TypeName)
		{
			const USD2MatchTypeData* Type = USD2MatchTypeData::FindByName(TypeName);
			for (const USD2MatchFeature* X : Type ? Type->Features : decltype(Type->Features)())
			{
				if (const T* Found = Cast<T>(X)) return Found;
			}
			return nullptr;
		}

		/** what the match type makes of a man's moves */
		void FitMoves(FSD2Fighter& F) const
		{
			F.ApplyRuleMovesetPatches();
			if (!Rules.bCage) return;
			const USD2MatchTypeData* Type = USD2MatchTypeData::FindByName(Rules.bCell ? TEXT("HellInACell") : TEXT("Cage"));
			for (const USD2MatchFeature* X : Type ? Type->Features : decltype(Type->Features)())
			{
				if (const USD2CageFeature* AsCage = Cast<USD2CageFeature>(X)) AsCage->SwapMoves(F);
			}
		}

		TArray<const FSD2Fighter*, TInlineAllocator<4>> MenByPlace()
		{
			TArray<const FSD2Fighter*, TInlineAllocator<4>> R;
			for (const FSD2Fighter* F : ByPlace()) if (F) R.Add(F);
			return R;
		}

		/** the motions that have a camera of their own in one of their variants */
		static bool HasACamera(int32 Motion)
		{
			static const TSet<int32> With = []
			{
				TSet<int32> S;
				FSD2MotionLibrary::Get().ForEachTrack([&S](int32 Id, int32 Var, int32 Sel) { if ((Sel >= 50 && Sel < 55) || Sel == 60) S.Add(Id); });
				return S;
			}();
			return With.Contains(Motion);
		}

		/** the match camera as it was after a tick. Of the motions' own cameras the recording only has what they show */
		void PutView(const FSD2Recording& R, int32 T)
		{
			if (!R.Has(1, TEXT("cn"))) return;
			View.DropMotionCameras();
			View.Solver.SetState(FSD2CameraVector{ (int16)R.G(T, TEXT("cc0")), (int16)R.G(T, TEXT("cc1")), (int16)R.G(T, TEXT("cc2")), (int16)R.G(T, TEXT("cc3")), (int16)R.G(T, TEXT("cc4")), (int16)R.G(T, TEXT("cc5")) },
				FSD2CameraVector{ (int16)R.G(T, TEXT("ct0")), (int16)R.G(T, TEXT("ct1")), (int16)R.G(T, TEXT("ct2")), (int16)R.G(T, TEXT("ct3")), (int16)R.G(T, TEXT("ct4")), (int16)R.G(T, TEXT("ct5")) },
				(int16)R.G(T, TEXT("cn")));
			for (int32 i = 0; i < 4; ++i) OldShot[i] = i < N && HasACamera(W[i].Runner.Id) ? W[i].Runner.Id : -1;
		}

		/** the match camera: what it shows, where it wants to be, whether it has looked yet */
		FString CameraText(const FSD2Recording* R, int32 T) const
		{
			if (R)
			{
				return FString::Printf(TEXT("%d %d %d / %d %d %d -> %d %d %d / %d %d %d (%d)"), R->G(T, TEXT("cc0")), R->G(T, TEXT("cc1")), R->G(T, TEXT("cc2")), R->G(T, TEXT("cc3")), R->G(T, TEXT("cc4")), R->G(T, TEXT("cc5")),
					R->G(T, TEXT("ct0")), R->G(T, TEXT("ct1")), R->G(T, TEXT("ct2")), R->G(T, TEXT("ct3")), R->G(T, TEXT("ct4")), R->G(T, TEXT("ct5")), R->G(T, TEXT("cn")));
			}
			const FSD2CameraVector& C = View.Solver.GetCurrent();
			const FSD2CameraVector& G = View.Solver.GetTarget();
			return FString::Printf(TEXT("%d %d %d / %d %d %d -> %d %d %d / %d %d %d (%d)"), C.Rx, C.Ry, C.Rz, C.Tz, C.Tx, C.Ty, G.Rx, G.Ry, G.Rz, G.Tz, G.Tx, G.Ty, View.Solver.GetFrameCount());
		}

		/** what is seen: the turn row by row, then z, x and y of the place, as the game draws with it */
		FString ViewText(const FSD2Recording* R, int32 T) const
		{
			if (R)
			{
				return FString::Printf(TEXT("%d %d %d, %d %d %d, %d %d %d / %d %d %d"), R->G(T, TEXT("cv0")), R->G(T, TEXT("cv1")), R->G(T, TEXT("cv2")), R->G(T, TEXT("cv3")), R->G(T, TEXT("cv4")), R->G(T, TEXT("cv5")),
					R->G(T, TEXT("cv6")), R->G(T, TEXT("cv7")), R->G(T, TEXT("cv8")), R->G(T, TEXT("cv9")), R->G(T, TEXT("cv10")), R->G(T, TEXT("cv11")));
			}
			const SD2::FFixedMatrix V = View.GetDrawn();
			return FString::Printf(TEXT("%d %d %d, %d %d %d, %d %d %d / %d %d %d"), V.R[0][0], V.R[0][1], V.R[0][2], V.R[1][0], V.R[1][1], V.R[1][2], V.R[2][0], V.R[2][1], V.R[2][2], V.T[2], V.T[0], V.T[1]);
		}

		/** is everything known that could set the view? */
		bool KnowsTheShot()
		{
			bool bKnown = true;
			for (int32 i = 0; i < N; ++i)
			{
				if (OldShot[i] != W[i].Runner.Id) OldShot[i] = -1;
				bKnown &= OldShot[i] < 0;
			}
			return bKnown;
		}

		/** the man of a place as the match makes him; false when the port does not know him */
		bool MakeMan(const FSD2Recording& R, int32 T, int32 i)
		{
			FSD2Fighter& F = W[i];
			F.Unlink();
			F = FSD2Fighter();
			Chars[i] = R.W(T, i, TEXT("char"));
			if (!SD2LoadWrestler(F, FString::FromInt(Chars[i])))
			{
				Missing = FString::Printf(TEXT("wrestler %d"), Chars[i]);
				return false;
			}
			F.Index = R.Place(i);
			F.Ring = &Ring;
			F.Rules = &Rules;
			F.Props = &InMatch;
			F.Referee = &Ref;
			F.SharedRng = &Rng;
			F.Arena = &Arena;
			F.Everyone = All();
			F.Opponent = &W[i == 0 ? 1 : 0];
			F.CageWalls = Rules.bCage ? &Cage : nullptr;
			F.Cell = Rules.bCell ? &Cage : nullptr;
			F.OnMotionCamera = [this, &F](int32 Id, int32 Var, int32 Shot) { View.OnMotionStart(&F, Id, Var, Shot); };
			FitMoves(F);
			F.Init(0, 0, 0);                                         // (what is recorded about him follows)
			F.ControlType = ESD2MatchRole(R.W(T, i, TEXT("ctl")));   // (a manager and a helper have a mind of their own kind)
			F.MeterSpeed = R.Has(1, TEXT("speed")) ? R.G(0, TEXT("speed")) : 0;
			if (Slobber) Slobber->SetUp(F);
			if (Rumble) Rumble->SetUp(F);
			return true;
		}

		/** the wrestlers of a tick (some matches bring new ones); false when the port does not know one of them */
		bool People(const FSD2Recording& R, int32 T)
		{
			for (int32 i = 0; i < N; ++i)
			{
				const int32 Char = R.W(T, i, TEXT("char"));
				if (Char != Chars[i])
				{
					if (!MakeMan(R, T, i)) return false;
					if (bCpus) Cpus.Make(W[i], i, R.G(0, TEXT("diff")));
				}
				// he is there since... (whoever comes later comes last)
				int32 Since = T;
				while (Since > 0 && R.W(Since - 1, i, TEXT("char")) == Char) --Since;
				W[i].Entered = W[i].Made = Since ? FSD2ReplayMan::Turn(Since, i) : 0;
			}
			return true;
		}

		/** the royal rumble's next man, as ASD2MatchGameMode::BringIn makes him; who it is the recording says */
		void SendIn(const FSD2Recording& R, int32 T)
		{
			const int32 i = FMath::Max(0, ByPlace()[Flow.Place] ? int32(ByPlace()[Flow.Place] - W) : 0);
			const FSD2Fighter Gone = W[i];
			if (!MakeMan(R, T, i)) return;
			const USD2MatchTypeData* Type = USD2MatchTypeData::FindByName(TEXT("RoyalRumble"));
			W[i].Team = Gone.Team;
			W[i].TargetFirstEnemy();
			Rumble->Arrival.BringIn(W[i], *Aisle, Type->StartSpecials, Type->MaxSpecials, Gone);
			W[i].Entered = W[i].Made = FSD2ReplayMan::Turn(T, i);    // (as People counts)
			for (int32 k = 0; k < N; ++k) W[k].ResolveTarget();
			Ref.bMoreToCome = Flow.IsMoreToCome();
			if (bCpus)
			{
				Cpus.Make(W[i], i, R.G(0, TEXT("diff")));
				Cpus.bOn[i] = true;                                  // (there is nothing in his mind yet)
			}
		}
		bool SamePeople(const FSD2Recording& R, int32 T) const
		{
			bool bSame = true;
			for (int32 i = 0; i < N; ++i) bSame &= R.W(T, i, TEXT("char")) == Chars[i];
			return bSame;
		}

		/** the right sort of thing in every slot of a tick; false when the port does not know one of the things */
		bool Things(const FSD2Recording& R, int32 T)
		{
			for (int32 p = SlotOf.Num() - 1; p >= 0; --p)            // (what lost its place is no longer of interest)
			{
				if (SlotOf[p] >= 0) continue;
				SlotOf.RemoveAt(p);
				Props.RemoveAt(p);
				Owned.RemoveAt(p);
			}
			for (int32 p = 0; p < SlotOf.Num(); ++p)
			{
				const int32 Type = R.I(T, SlotOf[p], TEXT("type"));
				const bool bPanel = Rules.bCell && SlotOf[p] < UE_ARRAY_COUNT(Cage.Panels);
				if (bPanel ? Cage.Panels[SlotOf[p]] == Props[p] : Type < 0 || Owned[p]->Type == Type)
				{
					continue;
				}
				const USD2ItemData* Item = USD2ItemLibrary::FindItem(Type);
				TUniquePtr<FSD2Prop> P = bPanel ? MakeUnique<FSD2CellPanel>(SlotOf[p])
					: Item && !FSD2Prop::ExtraItemTypes().Contains(Type) ? ASD2PropActor::MakeItemLogic(Item)
					: Type < 0 || FSD2Prop::ExtraItemTypes().Contains(Type) ? MakeUnique<FSD2Prop>(Type) : nullptr;
				if (!P)
				{
					Missing = FString::Printf(TEXT("item 0x%X"), Type);
					return false;
				}
				P->Slot = SlotOf[p];
				Wire(*P);
				if (bPanel) Cage.Panels[SlotOf[p]] = static_cast<FSD2CellPanel*>(P.Get());
				Props[p] = P.Get();
				Owned[p] = MoveTemp(P);
			}
			Gather();
			return true;
		}

		/** a contact list number of the recording (by item slot) <-> the port's (by place among the things) */
		int32 ToPort(int32 Number) const
		{
			const int32 i = Number >= 0x100 ? SlotOf.IndexOfByKey((Number >> 8) - 1) : -1;
			return Number < 0x100 ? Number : i >= 0 ? (0x100 * (i + 1)) | (Number & 0xFF) : -1;
		}
		/** things have come of which the recorder did not know yet where they are in the memory: their places, in the order they were made */
		TArray<int32> Unknown(const FSD2Recording& R, int32 T) const
		{
			bool bIs = false;
			for (const TCHAR* Name : ContactNames) bIs |= R.Has(1, Name) && R.G(T, Name) == 0x1FFF;
			TArray<const FSD2Prop*> New;
			for (int32 p = 0; bIs && p < Props.Num(); ++p)
			{
				// (in the tick it is made in the recorder may have it already, and the lists not)
				if (SlotOf[p] >= 0 && Props[p]->Type >= 0 && (R.I(T, SlotOf[p], TEXT("type")) < 0 || R.I(FMath::Max(T - 1, 0), SlotOf[p], TEXT("type")) < 0))
				{
					New.Add(Props[p]);
				}
			}
			New.StableSort([](const FSD2Prop& A, const FSD2Prop& B) { return A.Made < B.Made; });
			TArray<int32> Out;
			for (const FSD2Prop* P : New) Out.Add(SlotOf[Props.IndexOfByKey(P)]);
			return Out;
		}
		/** a list of the game with names for them: the one the port has at the same place, else the first that is still missing.
		 *  bAttacks: a thing's attack and its body are in this list, not only its body */
		static void NameThem(TArray<int32>& List, const TArray<int32>& Mine, const TArray<int32>& New, int32 Nameless, bool bAttacks)
		{
			for (int32 i = 0; i < List.Num(); ++i)
			{
				if (List[i] != Nameless) continue;
				if (Mine.IsValidIndex(i) && New.Contains((Mine[i] >> 8) - 1) && !List.Contains(Mine[i]))
				{
					List[i] = Mine[i];
					continue;
				}
				for (const int32 Slot : New)
				{
					const int32 First = 0x100 * (Slot + 1) | (bAttacks ? 0x10 : 0);
					if (!List.Contains(First)) { List[i] = First; break; }
				}
				for (const int32 Slot : New)
				{
					if (List[i] == Nameless && bAttacks && !List.Contains(0x100 * (Slot + 1))) List[i] = 0x100 * (Slot + 1);
				}
			}
		}
		TArray<int32> Contacts(const FSD2Recording& R, int32 T) const
		{
			TArray<int32> Out, Mine;
			bool bCut = true;
			for (const int32 Number : Pass.GetContacts(Props))
			{
				Mine.Add(Number >= 0x100 && Number < 0x1000 ? 0x100 * (SlotOf[(Number >> 8) - 1] + 1) | (Number & 0xFF) : Number);
			}
			for (const TCHAR* Name : ContactNames)
			{
				if (!R.Has(1, Name)) break;
				const int32 Number = R.G(T, Name);
				bCut = Number != -1;
				if (Number >= 0) Out.Add(Number);
			}
			NameThem(Out, Mine, Unknown(R, T), 0x1FFF, true);
			Out.RemoveAll([](int32 Number) { return Number >= 0x1000 && Number != FSD2ObjectPass::Idle; });
			for (int32& Number : Out) if (Number != FSD2ObjectPass::Idle) Number = ToPort(Number);
			if (bCut)
			{
				// (the list was longer than the recording has room for: the rest as the port has it)
				for (const int32 Number : Pass.GetContacts(Props)) Out.AddUnique(Number);
			}
			return Out;
		}
		TArray<FSD2Fighter*> Handled(const FSD2Recording& R, int32 T)
		{
			TArray<FSD2Fighter*> Out;
			for (const TCHAR* Name : HandledNames)
			{
				const int32 k = R.G(T, Name);
				if (k >= 0 && k < N) Out.Add(&W[k]);
			}
			return Out;
		}
		void PutOrders(const FSD2Recording& R, int32 T)
		{
			Pass.SetOrder(Handled(R, T));
			Pass.SetContacts(Contacts(R, T), Props);
		}

		/** a body by the recording's number: a man, 0x100 * (slot + 1) a thing */
		FSD2Body* BodyOf(int32 Number)
		{
			const int32 i = Number >= 0x100 ? SlotOf.IndexOfByKey((Number >> 8) - 1) : -1;
			return Number >= 0 && Number < N ? (FSD2Body*)&W[Number] : i >= 0 && Props[i] ? (FSD2Body*)Props[i] : nullptr;
		}
		int32 NumberOf(const FSD2Body* B) const
		{
			for (int32 i = 0; i < N; ++i)
			{
				if (B == &W[i]) return i;
			}
			for (int32 p = 0; p < Props.Num(); ++p)
			{
				if (B == Props[p]) return 0x100 * (SlotOf[p] + 1);
			}
			return -1;
		}

		/** the order the bodies are pushed in */
		void PutBodies(const FSD2Recording& R, int32 T)
		{
			if (!R.Has(1, TEXT("u0"))) return;
			int32 Turn = 0;
			for (const TCHAR* Name : BodyNames)
			{
				if (FSD2Body* B = BodyOf(R.G(T, Name))) B->Entered = ++Turn;
			}
		}
		TArray<int32> Bodies(const FSD2Recording* R, int32 T) const
		{
			TArray<int32> Out;
			if (R)
			{
				for (const TCHAR* Name : BodyNames)
				{
					const int32 Number = R->G(T, Name);
					if (Number >= 0) Out.Add(Number);
				}
				NameThem(Out, Bodies(nullptr, T), Unknown(*R, T), 0x7FFF, false);
				return Out;
			}
			TArray<const FSD2Body*> All;
			for (const FSD2Prop* P : Props)
			{
				if (P && P->Type >= 0 && P->Slot >= 0) All.Add(P);
			}
			for (int32 i = 0; i < N; ++i) All.Add(&W[i]);
			All.StableSort([](const FSD2Body& A, const FSD2Body& B) { return A.Entered < B.Entered; });
			for (const FSD2Body* B : All) Out.Add(NumberOf(B));
			return Out;
		}

		/** who hangs on whom, in the order they were linked: of every man and thing, as text */
		FString Links(const FSD2Recording* R, int32 T) const
		{
			TArray<TArray<int32>> Of;
			Of.SetNum(4 + 8);
			auto Place = [](int32 Number) { return Number < 0x100 ? Number : 3 + (Number >> 8); };
			if (R)
			{
				for (const TCHAR* Name : LinkNames)
				{
					const int32 v = R->G(T, Name);
					if (v < 0 || (v >> 16) == 0x7FFF || (v & 0xFFFF) == 0x7FFF) continue;
					Of[Place(v >> 16)].Add(v & 0xFFFF);
					Of[Place(v & 0xFFFF)].Add(v >> 16);
				}
			}
			else
			{
				for (int32 i = 0; i < N; ++i)
				{
					for (const FSD2Body* B : W[i].Links) Of[i].Add(NumberOf(B));
				}
				for (int32 p = 0; p < Props.Num(); ++p)
				{
					if (!Props[p]) continue;
					for (const FSD2Body* B : SlotOf[p] >= 0 ? Props[p]->Links : decltype(Props[p]->Links)()) Of[4 + SlotOf[p]].Add(NumberOf(B));
				}
			}
			FString S;
			for (int32 i = 0; i < Of.Num(); ++i)
			{
				if (Of[i].Num() == 0) continue;
				S += i < 4 ? FString::Printf(TEXT(" W%d:"), i) : FString::Printf(TEXT(" item%d:"), i - 4);
				for (const int32 n : Of[i]) S += FString::Printf(TEXT(" %x"), n);
			}
			return S;
		}

		/** who hangs on whom (an older recording does not say it, but their motions do) */
		void PutLinks(const FSD2Recording& R, int32 T)
		{
			if (R.Has(1, TEXT("k0")))
			{
				for (const TCHAR* Name : LinkNames)
				{
					const int32 v = R.G(T, Name);
					FSD2Body* A = v >= 0 ? BodyOf(v >> 16) : nullptr;
					FSD2Body* B = v >= 0 ? BodyOf(v & 0xFFFF) : nullptr;
					if (!A || !B) continue;
					A->Link(*B);
					// (whoever lies on a thing or stands on it)
					FSD2Prop* P = (v >> 16) >= 0x100 ? (FSD2Prop*)A : (v & 0xFFFF) >= 0x100 ? (FSD2Prop*)B : nullptr;
					const int32 Man = (v >> 16) < 0x100 ? v >> 16 : v & 0xFFFF;
					if (P && !P->Carrier && Man < N && W[Man].SlotProp == P) P->Occupant = &W[Man];
				}
				return;
			}
			for (int32 i = 0; i < N; ++i)
			{
				for (int32 j = i + 1; j < N; ++j)
				{
					if (FSD2ReplayMan::ArePair(R, T, i, j)) W[i].Link(W[j]);
				}
			}
			for (FSD2Prop* P : Props)
			{
				if (P->Carrier && P->Runner.Sel == 1)
				{
					// (a man who was hit keeps the thing's number until the thing falls, a tick later; but he holds it no more)
					if (P->Carrier->Runner.Id == P->Runner.Id) P->Link(*P->Carrier);
					continue;
				}
				for (int32 i = 0; i < N; ++i)
				{
					const int32 Id = W[i].Runner.Id;
					const bool bOnIt = Id == 0x100 || (Id >= 0x622 && Id <= 0x62A) || (Id >= 0xDAC && Id <= 0xE73 && W[i].Runner.Var == 0)
						|| (Id >= 0x640 && Id <= 0x65D && Id != 0x648) || (Id >= 0x672 && Id <= 0x677);
					if (W[i].SlotProp == P && bOnIt)
					{
						P->Link(W[i]);
						P->Occupant = &W[i];
					}
				}
			}
		}

		/** the ring as the last falls left it: how far the mat is down is not recorded */
		void PutRing(const FSD2Recording& R, int32 T)
		{
			Ring = FSD2RingSim();
			if (R.Has(1, TEXT("matt")))
			{
				Ring.BounceTicks = R.G(T, TEXT("matt"));
				Ring.MatOffset = R.G(T, TEXT("maty")) + 1200;
				return;
			}
			for (int32 t = FMath::Max(1, T - 45); t <= T; ++t)
			{
				for (int32 i = 0; i < N; ++i)
				{
					int32 L = 0;
					const uint8* E = FSD2MotionLibrary::Get().GetFrame(R.W(t, i, TEXT("mot")), R.W(t, i, TEXT("var")), R.W(t, i, TEXT("sel")), R.W(t, i, TEXT("fr")) - 1, L);
					const int32 Size = E && L > 1 && (E[0] & 0x80) ? FMath::Min((E[0] + 1) & 0x7F, L) : 0;   // (as FSD2MotionRunner::Tick)
					for (int32 P = 1; P < Size; P += ISD2MotionEvents::EventLength(E[P]))
					{
						if (E[P] >= 0x60 && E[P] <= 0x63) Ring.MatImpact(E[P] - 0x60);
					}
				}
				Ring.Tick();
			}
		}

		/** the walls, the doors and the title as they are */
		void PutCage(const FSD2Recording& R, int32 T)
		{
			for (int32 i = 0; i < 4; ++i)
			{
				Cage.Door[i] = R.G(T, DoorNames[i]);
				Cage.WallShake[i] = R.G(T, ShakeNames[i]);
				Cage.WallWave[i] = R.G(T, WaveNames[i]);
			}
			Cage.bRoofBroken = R.G(T, TEXT("dr4")) != 0;
			Cage.RoofShake = R.G(T, TEXT("ws4"));
			Title.Theta = R.G(T, TEXT("th"));
			Title.H = R.G(T, TEXT("tx"));
			Title.V = R.G(T, TEXT("ty"));
			Title.VH = R.G(T, TEXT("tvx"));
			Title.VV = R.G(T, TEXT("tvy"));
			Title.Yaw1C = R.G(T, TEXT("t1c"));
			Title.PlaneYaw = R.G(T, TEXT("tpl"));
			Title.Timer = R.G(T, TEXT("ttm"));
			Title.Spin = R.G(T, TEXT("tsp"));
			Title.bGrabbed = false;
		}
		/** the same as text */
		FString CageText(const FSD2Recording* R, int32 T) const
		{
			FString S;
			if (Rules.bCage && (!R || R->Has(1, TEXT("ws0"))))
			{
				for (int32 i = 0; i < 4; ++i)
				{
					S += FString::Printf(TEXT("%d/%d/%d "), R ? R->G(T, DoorNames[i]) : Cage.Door[i], R ? R->G(T, ShakeNames[i]) : Cage.WallShake[i], R ? R->G(T, WaveNames[i]) : Cage.WallWave[i]);
				}
				S += FString::Printf(TEXT("roof %d/%d"), R ? R->G(T, TEXT("dr4")) != 0 : Cage.bRoofBroken, R ? R->G(T, TEXT("ws4")) : Cage.RoofShake);
			}
			if (bTitle)
			{
				S += FString::Printf(TEXT("title %d (%d %d) (%d %d) plane %d timer %d spin %d"), R ? R->G(T, TEXT("th")) : Title.Theta, R ? R->G(T, TEXT("tx")) : Title.H,
					R ? R->G(T, TEXT("ty")) : Title.V, R ? R->G(T, TEXT("tvx")) : Title.VH, R ? R->G(T, TEXT("tvy")) : Title.VV, R ? R->G(T, TEXT("tpl")) : Title.PlaneYaw,
					R ? R->G(T, TEXT("ttm")) : Title.Timer, (R ? R->G(T, TEXT("tsp")) : Title.Spin) & 0xFFF);
			}
			return S;
		}

		void Put(const FSD2Recording& R, int32 T)
		{
			PutRing(R, T);
			PutCage(R, T);
			Ref.Reset();
			PutReferee(R, T);
			PutRumble(R, T);
			for (int32 i = 0; i < N; ++i)
			{
				FSD2ReplayMan::Put(W[i], R, T, i, W);
			}
			for (int32 i = 0; i < N * N; ++i)
			{
				const FSD2Fighter& By = W[i / N];
				if (W[i % N].IsHeldDownByDive() && By.Runner.Id == (By.Moveset[3] & 0x7FFF)) W[i % N].Divers.Add({ &By, By.Runner.Id });
			}
			for (int32 p = 0; p < Props.Num(); ++p)
			{
				if (SlotOf[p] >= 0) FSD2ReplayMan::PutThing(*Props[p], R, T, SlotOf[p], p, W);
			}
			for (int32 i = 0; i < N; ++i)
			{
				const int32 Item = SlotOf.IndexOfByKey(R.W(T, i, TEXT("item")));
				W[i].SlotProp = Item >= 0 ? Props[Item] : nullptr;
			}
			PutLinks(R, T);
			PutBodies(R, T);
			for (int32 i = 0; i < N; ++i)
			{
				FSD2ReplayMan::Finish(W[i]);
				Before[i].Reset();
				bRopeTest[i] = false;
			}
			const int32 Stage = Pass.GetStage();
			Pass = FSD2ObjectPass();
			Pass.PutStage(Stage);
			Pass.SetFighters(All());
			PutOrders(R, T);
		}

		/** into the recorded match at a tick; false when what a recording cannot hold (a pose that is still blending, a running alignment)
		 *  makes this moment unfit: the state or one of the next ticks comes out wrong. After five seconds without a way in a body may be a
		 *  little off (somebody has been standing about since before the recording), after ten it takes what it gets, so that something the
		 *  port always does wrong does not go unnoticed */
		bool Enter(const FSD2Recording& R, int32 T)
		{
			if (!People(R, T) || !Things(R, T))
			{
				return false;
			}
			// (a motion blends in from the pose before it, which the recording does not know: the same one for the trial and for the match)
			TArray<FSD2MotionRunner> Poses;
			for (int32 i = 0; i < N; ++i) Poses.Add(W[i].Runner);
			for (const FSD2Prop* P : Props) Poses.Add(P->Runner);
			const int32 Places = Props.Num();
			const TUniquePtr<FReplayStand> Stood = Stand ? MakeUnique<FReplayStand>(*Stand) : nullptr;
			const TArray<int32> Timers = Untimed, Slots = SlotOf;
			const TArray<FSD2ExitTrigger> Ways = Exits;
			const TSet<int32> Broken = BrokenWalls;
			const int32 WasNow = Now;
			bTrial = true;
			Put(R, T);
			const bool bBodies = Refused < 150;
			FString Why = Differ(R, T, bBodies);
			for (int32 t = T + 1; Why.IsEmpty() && t < FMath::Min(T + 13, R.Ticks) && R.G(t, TEXT("jump")) == 0 && R.G(t, TEXT("result")) == 0 && SamePeople(R, t); ++t)
			{
				Step(R, t);
				Why = Differ(R, t, bBodies);
			}
			bTrial = false;
			Now = WasNow;
			LeadsTo = -1;
			Props.SetNum(Places);
			Owned.SetNum(Places);
			SlotOf = Slots;
			for (int32 p = 0; p < Places; ++p) Props[p]->Slot = SlotOf[p];
			Untimed = Timers;
			Exits = Ways;
			BrokenWalls = Broken;
			if (Stand) *Stand = *Stood;
			Gather();
			for (int32 i = 0; i < N; ++i) W[i].Runner = Poses[i];
			for (int32 p = 0; p < Props.Num(); ++p) Props[p]->Runner = Poses[N + p];
			if (!Why.IsEmpty())
			{
				NotIn = FString::Printf(TEXT("t%d %s"), T, *Why);
				if (++Refused < 300)
				{
					return false;
				}
			}
			Refused = 0;
			Put(R, T);
			return true;
		}

		/** the first thing that is different, or nothing */
		FString Differ(const FSD2Recording& R, int32 T, bool bBodies = true) const
		{
			auto Text = [T](const TCHAR* Who, int32 k, const FReplayDiff& X)
			{
				return FString::Printf(TEXT("(t%d %s%d %s: port %d, game %d)%s"), T, Who, k, X.What, X.Got, X.Want, *X.More);
			};
			for (int32 i = 0; i < N; ++i)
			{
				const TArray<FReplayDiff> D = FSD2ReplayMan::Compare(W[i], R, T, i, W);
				if (D.Num()) return Text(TEXT("W"), i, D[0]);
			}
			const TArray<int32> New = Unknown(R, T);
			for (int32 p = 0; p < Props.Num(); ++p)
			{
				if (SlotOf[p] < 0 || New.Contains(SlotOf[p])) continue;
				const TArray<FReplayDiff> D = FSD2ReplayMan::CompareThing(*Props[p], R, T, SlotOf[p], W);
				if (D.Num()) return Text(TEXT("item "), SlotOf[p], D[0]);
			}
			for (int32 i = 0; bBodies && i < N; ++i)
			{
				FReplayDiff X;
				if (!FSD2ReplayMan::ComparePoints(W[i], Before[i], bRopeTest[i], R, T, i, X)) return Text(TEXT("W"), i, X);
			}
			return FString();
		}

		/** how far the parts a man hits with are from touching each of the others (0 and less = they touch), and which parts these are */
		FString Reach(int32 k) const
		{
			FString S;
			TArray<FSD2Sphere> Atk, Hurt;
			W[k].BuildAttackSpheresMask(Atk, Masks[k] ? Masks[k] : W[k].AttackMask);
			for (int32 j = 0; j < N && Atk.Num(); ++j)
			{
				Hurt.Reset();
				W[j].BuildBodySpheres(Hurt);
				double Best = 1e9;
				FString Which;
				for (const FSD2Sphere& A : Atk)
				{
					for (const FSD2Sphere& B : Hurt)
					{
						const FVector D = (A.Center - B.Center).GetAbs();
						const double Gap = D.GetMax() - A.Radius - B.Radius;
						if (Gap < Best)
						{
							Best = Gap;
							Which = FString::Printf(TEXT("%d (%.0f %.0f %.0f r%.0f) on %d (%.0f %.0f %.0f r%.0f)"), A.Part, A.Center.X, A.Center.Y, A.Center.Z, A.Radius, B.Part, B.Center.X, B.Center.Y, B.Center.Z, B.Radius);
						}
					}
				}
				if (j != k) S += FString::Printf(TEXT(" | to W%d %.0f: %s"), j, Best, *Which);
			}
			// and how far his body reaches (past 2980 = at the ropes, for the next tick)
			Hurt.Reset();
			W[k].BuildBodySpheres(Hurt);
			double Far = 0.0;
			int32 Part = 0;
			for (const FSD2Sphere& B : Hurt)
			{
				const double D = FMath::Max(FMath::Abs(B.Center.X), FMath::Abs(B.Center.Z)) + B.Radius;
				if (D > Far)
				{
					Far = D;
					Part = B.Part;
				}
			}
			S += FString::Printf(TEXT(" | reaches %.0f (part %d)"), Far, Part);
			return S;
		}

		/** whom the referee is counting down (his number in the recording), if the pin still holds */
		int32 PinnedMan() const
		{
			for (int32 i = 0; i < N; ++i)
			{
				if (W[i].Index == Ref.Pinner && W[i].Partner && (W[i].Flags & SD2Flags::HoldEnded) == SD2Flags::PinHold)
				{
					return (int32)(W[i].Partner - W);
				}
			}
			return -1;
		}

		/** the referee's state: the clock, what he is doing, frames, count, shown count, whose pin, who is outside */
		FString Referee(const FSD2Recording* R, int32 T) const
		{
			auto Out = [&](int32 i) { return R ? ((R->G(T, i < 2 ? TEXT("f24") : TEXT("f26")) >> (i & 1 ? 8 : 0)) & 0xFF) != 0 : Ref.bOut[i]; };
			const int32 Does = R ? R->G(T, TEXT("f18")) : Ref.State;
			return FString::Printf(TEXT("clock %d: %d f%d count %d shown %d pin of %d out %d%d%d%d"), R ? R->G(T, TEXT("clock")) : Ref.Clock, Does, R ? R->G(T, TEXT("f1a")) : Ref.Frames, R ? R->G(T, TEXT("f1c")) : Ref.Count,
				R ? R->G(T, TEXT("f1e")) : Ref.ShownCount, Does != 1 ? -1 : R ? R->G(T, TEXT("f22")) : Ref.Pinner, Out(0), Out(1), Out(2), Out(3));
		}

		/** the message about a fall that runs over the match: its frame, what it says; the falls of the first place */
		FString Message(const FSD2Recording* R, int32 T) const
		{
			const int32 Msg = R ? R->G(T, TEXT("msg")) : Continuous.Msg;
			return FString::Printf(TEXT("%d kind %d falls %d"), Msg, Msg < 0 ? 0 : R ? R->G(T, TEXT("kind")) : (int32)Continuous.Kind, R ? R->G(T, TEXT("falls0")) : Continuous.Falls[0]);
		}

		/** the royal rumble: the countdown, whose place is next, how many have come in, who waits; the players' cursors */
		FString RumbleText(const FSD2Recording* R, int32 T) const
		{
			FString S = FString::Printf(TEXT("countdown %d for place %d, %d came in, out:"), R ? R->G(T, TEXT("T")) : Flow.Countdown, R ? R->G(T, TEXT("slot")) : Flow.Place,
				R ? R->G(T, TEXT("E46")) : Flow.CameIn);
			for (int32 i = 0; i < (R ? R->G(T, TEXT("qlen")) : Ref.ThrownOut.Num()); ++i) S += FString::Printf(TEXT(" %d"), R ? R->G(T, QueueNames[FMath::Min(i, 2)]) : Ref.ThrownOut[i]);
			S += TEXT(", cursors");
			for (int32 i = 0; i < SD2::NumPads; ++i) S += FString::Printf(TEXT(" %d"), R ? R->G(T, CursorNames[i]) : Flow.Cursors[i]);
			return S;
		}
		void PutRumble(const FSD2Recording& R, int32 T)
		{
			if (!Rumble) return;
			Flow.Countdown = R.G(T, TEXT("T"));
			Flow.Place = R.G(T, TEXT("slot"));
			Flow.CameIn = R.G(T, TEXT("E46"));
			Ref.ThrownOut.Reset();
			for (int32 i = 0; i < FMath::Min(R.G(T, TEXT("qlen")), 3); ++i) Ref.ThrownOut.Add(R.G(T, QueueNames[i]));
			for (int32 i = 0; i < SD2::NumPads; ++i) Flow.Cursors[i] = R.G(T, CursorNames[i]);
		}

		void PutReferee(const FSD2Recording& R, int32 T)
		{
			Ref.Result = ESD2MatchResult::None;
			Ref.Clock = R.G(T, TEXT("clock"));
			Ref.bClockStopped = false;
			Continuous.Msg = R.G(T, TEXT("msg"));
			Continuous.Kind = (ESD2MatchResult)R.G(T, TEXT("kind"));
			Continuous.Falls[0] = (int16)R.G(T, TEXT("falls0"));
			Ref.State = R.G(T, TEXT("f18"));
			Ref.Frames = R.G(T, TEXT("f1a"));
			Ref.Count = R.G(T, TEXT("f1c"));
			Ref.ShownCount = R.G(T, TEXT("f1e"));
			Ref.bMoreToCome = Rules.bOverTheTop && R.G(T, TEXT("E46")) <= 0x19;
			Ref.Pinner = R.G(T, TEXT("f22"));
			for (int32 i = 0; i < 4; ++i)
			{
				Ref.bOut[i] = ((R.G(T, i < 2 ? TEXT("f24") : TEXT("f26")) >> (i & 1 ? 8 : 0)) & 0xFF) != 0;
			}
		}

		/** Again: the tick's second step (BeginMessage); the random numbers stand there before the men */
		void Step(const FSD2Recording& R, int32 T, bool bThink = false, int32 Again = -1)
		{
			if (RunIns && !bOver && R.G(T, TEXT("clock")) >= RunIns->NotCounted)
			{
				RunIns->Tick(ByPlace(), Aisle);
			}
			if (bThink) Cpus.Tick(R, T, N, Rng);
			for (int32 i = 0; i < N; ++i)
			{
				if (bCpus && Cpus.bOn[i]) continue;
				W[i].ControlType = ESD2MatchRole(R.W(FMath::Min(T + 1, R.Ticks - 1), i, TEXT("ctl"))); // (his computer player makes a manager of a helper)
			}
			for (int32 i = 0; i < N; ++i)
			{
				Masks[i] = W[i].AttackMask;
				Before[i].Reset();
				bRopeTest[i] = false;
			}
			Rng.Index = (uint8)(Again >= 0 ? Again : R.G(T, TEXT("rand0")));
			Rng.TableDraws = 0;
			Pass.SetFighters(All());
			Pass.Think([&](FSD2Fighter& F)
			{
				const int32 k = (int32)(&F - W);
				// (whoever is drawn into a move may have a second turn: what counts is how he stood before the last one)
				Before[k].Reset();
				F.BuildBodySpheres(Before[k]);
				bRopeTest[k] = F.Location == 0 && Rules.bRopeBreaks;
				uint16 Held = (uint16)R.W(T, k, TEXT("held")), Pressed = (uint16)R.W(T, k, TEXT("press"));
				static const TCHAR* const PadWords[4] = { TEXT("pad0"), TEXT("pad1"), TEXT("pad2"), TEXT("pad3") };
				const int32 Pad = R.W(T, k, TEXT("pad"));
				if (F.EntryTimer != 0 && Pad >= 0 && Pad < 4 && R.Has(1, PadWords[Pad]))
				{
					// (on his way to the ring his pad does nothing, but his stick is read)
					Held = (uint16)R.G(T, PadWords[Pad]);
					Pressed = Held & ~(uint16)R.G(T - 1, PadWords[Pad]);
				}
				if (Again < 0 && !bOver && R.G(T, TEXT("result")) && !R.G(T - 1, TEXT("result")))
				{
					// (the tick of the decision has two steps, and the recording only what he saw in the second, where nobody is a computer's man any more)
					const uint16 Last = (uint16)R.W(T - 1, k, TEXT("held"));
					if (R.W(T - 1, k, TEXT("hum")) != 0)
					{
						const bool bHis = Pad >= 0 && Pad < 4 && R.Has(1, PadWords[Pad]) && Last == (uint16)R.G(T - 1, PadWords[Pad]);
						Held = bHis ? (uint16)R.G(T, PadWords[Pad]) : Held;
						Pressed = Held & ~Last;
					}
					else
					{
						Held = bThink && Cpus.bOn[k] ? Cpus.Cpu[k]->GetPad() : Last;
						Pressed = Held & ~Last;
					}
				}
				F.Think(Held, Pressed);
			});
			// (counting a pin he looks at the pinned man's body once more)
			const int32 Down = Ref.State == 1 ? PinnedMan() : -1;
			if (Down >= 0)
			{
				Before[Down].Reset();
				W[Down].BuildBodySpheres(Before[Down]);
			}
			Now = T;
			View.Solver.Pitch = Data ? (int16)FMath::RoundToInt(Data->CameraPitch * 4096.0f / 360.0f) : 0x100;
			View.TickMatchCamera(MenByPlace());
			Ref.Tick(ByPlace(), Rules);
			Pass.TickThings();
			View.TickMotionCameras();
			HandlerDraws = Rng.TableDraws;
			bWhole = IsBackstage(R);
			if (!bWhole) Rng.Index = (uint8)R.G(T, Again >= 0 ? TEXT("rand2") : TEXT("rand1"));   // (nobody knows what the camera and the crowd drew)
			Rng.TableDraws = Rng.SparkDraws = 0;
			Pass.Finish([&]
			{
				// (the lamps and screens of the ramp draw some; the port's have their own)
				if (bWhole && Again >= 0 && R.G(T, TEXT("rando2")) >= 0) Rng.Index = (uint8)R.G(T, TEXT("rando2"));
				else if (bWhole && R.G(T, TEXT("nv")) > 0) Rng.Index = (uint8)R.G(T, TEXT("rando"));
				if (!Data || Data->bHasRing) Ring.Tick();
				TickExits();
				if (bWhole) Foresee(R, T);
				if (Rules.bCage) Cage.Tick(All(), Props);
				if (bTitle) Title.GameFrame(All());
			});
			StandDraws = Stand ? Stand->Draws : 0;
			ContactDraws = Rng.TableDraws - Rng.SparkDraws - StandDraws - 2;
			if (bOver) return;
			// the match loop: the message, then a fall of a match that goes on is scored and everybody's decision is over
			Continuous.TickMessage();
			if (Rules.bContinuous && !Rules.bSlobber) Continuous.ScoreFall(Ref, ByPlace(), Rules);
			if (Rumble)
			{
				Flow.TickPlayers(ByPlace(), Pads, PadOfPlace);
				if (Flow.TickCountdown(*Rumble, Ref.ThrownOut, Rng)) SendIn(R, T);
			}
			if (LeadsTo >= 0 && !bTrial) ChangeArea(R.Slots);
		}
	};

	struct FKind
	{
		int32 Count = 0;
		FString Example;
	};
}

void SD2TestReplay(const FString& Params, bool bLog, TFunctionRef<void(bool, const FString&)> Check, TFunctionRef<void(const FString&)> Info)
{
	const FString Dir = SD2RecordedFile(TEXT("work/replay/"));
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(Dir + TEXT("*.rep")), true, false);
	Files.Sort();
	FString Only;
	FParse::Value(*Params, TEXT("rep="), Only);
	int32 From = -1, To = -1, Show = 40;
	FParse::Value(*Params, TEXT("from="), From);
	FParse::Value(*Params, TEXT("to="), To);
	FParse::Value(*Params, TEXT("kinds="), Show);
	FParse::Value(*Params, TEXT("slack="), FSD2ReplayMan::Slack);
	FString StretchFile;                                         // which ticks were played, stretch by stretch (RE/tools/replay_capture/proven.py)
	FParse::Value(*Params, TEXT("stretches="), StretchFile);
	TArray<FString> Stretches;
	// the moves that were recorded one by one: the port has to be there from the first tick of each to its last (RE/tools/replay_capture/proven.py list)
	struct FMove { int32 From, To, Id; };
	TMap<FString, TArray<FMove>> MovesOf;
	TArray<FString> MoveLines;
	FFileHelper::LoadFileToStringArray(MoveLines, *(Dir + TEXT("moves.txt")));
	for (const FString& Line : MoveLines)
	{
		TArray<FString> Words;
		if (Line.ParseIntoArray(Words, TEXT(" ")) == 4)
		{
			MovesOf.FindOrAdd(Words[0]).Add({ FCString::Atoi(*Words[1]), FCString::Atoi(*Words[2]), (int32)FParse::HexNumber(*Words[3]) });
		}
	}
	int32 AllMoves = 0, AllThrough = 0;

	TMap<FString, FKind> Kinds;
	int32 AllTicks = 0, AllSeen = 0, AllMotions = 0, AllValues = 0, AllOfThings = 0, AllPoints = 0;
	for (const FString& File : Files)
	{
		if (!Only.IsEmpty() && !File.Contains(Only))
		{
			continue;
		}
		const double Started = FPlatformTime::Seconds();
		const FString Name = FPaths::GetBaseFilename(File);
		FSD2Recording R;
		TUniquePtr<FReplayMatch> Match = MakeUnique<FReplayMatch>();
		FReplayMatch& M = *Match;
		if (!R.Load(Dir + File) || !M.Setup(R))
		{
			Check(false, FString::Printf(TEXT("replay %s: readable, its wrestlers are there %s"), *Name, *M.Missing));
			continue;
		}
		int32 Seen = 0, Motions = 0, Values = 0, OfThings = 0, Points = 0, Entries = 0, Thoughts = 0, Wrong = 0, Looks = 0, Shots = 0, Unseen = 0;
		auto Man = [&](int32 T, int32 k)
		{
			return FString::Printf(TEXT("%x/%d/%d f%d"), R.W(T, k, TEXT("mot")), R.W(T, k, TEXT("var")), R.W(T, k, TEXT("sel")), R.W(T, k, TEXT("fr")));
		};
		auto Everyone = [&](int32 T)
		{
			FString S;
			for (int32 k = 0; k < M.N; ++k) S += (k ? TEXT(" | ") : TEXT("")) + Man(T, k);
			return S;
		};
		auto Note = [&](const FString& Kind, const FString& Example)
		{
			FKind& K = Kinds.FindOrAdd(Kind);
			if (K.Count++ == 0)
			{
				K.Example = Example;
			}
			if (bLog)
			{
				Info(FString::Printf(TEXT("%s | %s"), *Example, *Kind));
			}
		};
		bool bIn = false;
		int32 Since = -1;                                            // from when on somebody has looked after the area
		int32 InFrom = -1;
		TArray<FIntPoint> Inside;
		auto Stretch = [&](int32 T)                                  // (T = the first tick that is not looked at yet)
		{
			if (bIn == (InFrom >= 0)) return;
			if (InFrom >= 0)
			{
				Stretches.Add(FString::Printf(TEXT("%s %d %d"), *Name, InFrom, T));
				Inside.Add(FIntPoint(InFrom, T));
			}
			InFrom = bIn ? T - 1 : -1;
		};
		for (int32 T = 2; T < R.Ticks; ++T)
		{
			Stretch(T);
			const int32 Result = R.G(T, TEXT("result"));
			if (Result && !bIn)
			{
				continue;                                        // (behind the end is no way in)
			}
			if (R.G(T, TEXT("jump")) == 1)
			{
				Since = -1;                                          // (ticks are missing before it)
			}
			if (Since < 0 || (!M.Rumble && !M.SamePeople(R, T)))
			{
				bIn = false;
				Stretch(T);
			}
			if (!bIn && M.Rules.Stage != R.G(T, TEXT("stage")))
			{
				M.Now = T;
				M.Build(R.G(T, TEXT("stage")), R.Slots);             // (they went there while nothing was played)
				M.AreaComes();
				Since = -1;
			}
			if (!bIn)
			{
				if (M.People(R, T) && M.Things(R, T))
				{
					// (what stands around them goes on; how it has fared where ticks are missing its next ones show)
					if (Since < 0 || M.Now < T - 1)
					{
						M.Forget(R, T);
						Since = T;
					}
					M.Put(R, T);
					if (M.Now < T) M.TickArea(R, T);
					bIn = T >= Since + M.Settles() && M.Enter(R, T);
					if (bIn) M.PutView(R, T);
				}
				Entries += bIn ? 1 : 0;
				for (int32 k = 0; k < M.N && M.bCpus; ++k)
				{
					M.Cpus.bOn[k] = false;
					if (M.Cpus.IsFree(R, T, k) && bIn) M.Cpus.Put(R, T, k);
				}
				if (bLog && !bIn)
				{
					Info(FString::Printf(TEXT("no way in: %s %s"), *Name, *M.NotIn));
				}
				continue;
			}
			const int32 Came = M.Flow.CameIn;
			M.Step(R, T, M.bCpus && !M.bOver);
			const bool bCame = M.Flow.CameIn != Came;
			bool bTwice = false;                                 // (the draws of a tick's two steps cannot be told apart by who drew them)
			if (Result && !R.G(T - 1, TEXT("result")))
			{
				// the end (a match that goes on after a fall clears it)
				if ((int32)M.Ref.Result != Result || M.Ref.Clock != R.G(T, TEXT("clock"))
					|| (Result != 8 && (M.Ref.Winner != R.G(T, TEXT("b0")) || (Result != 6 && M.Ref.Loser != R.G(T, TEXT("b1"))))))
				{
					++Values;
					Note(TEXT("the result"), FString::Printf(TEXT("%s t%d %s: port %d, winner %d, loser %d, clock %d, game %d, %d, %d, %d"), *Name, T, *Everyone(T), (int32)M.Ref.Result, M.Ref.Winner,
						M.Ref.Loser, M.Ref.Clock, Result, R.G(T, TEXT("b0")), R.G(T, TEXT("b1")), R.G(T, TEXT("clock"))));
					bIn = false;
					continue;
				}
				if (M.Rules.bContinuous || M.Rules.bElimination)
				{
					bIn = false;
					continue;
				}
				if (Result == (int32)ESD2MatchResult::Special)
				{
					break;                                       // (out of the cage: no message, the winners' screen is there in this tick, test group "winnerposes")
				}
				M.BeginMessage(R, T);
				bTwice = true;
			}
			++Seen;
			if (!M.SamePeople(R, T))
			{
				// (the royal rumble: the port should have sent in the next man)
				++Values;
				Note(TEXT("the next man"), FString::Printf(TEXT("%s t%d %s: port %s, game %s"), *Name, T, *Everyone(T), *M.RumbleText(nullptr, T), *M.RumbleText(&R, T)));
				bIn = false;
				--T;
				continue;
			}
			if (M.Rules.Stage != R.G(T, TEXT("stage")))
			{
				++Values;
				Note(TEXT("the area"), FString::Printf(TEXT("%s t%d %s: the port is in %d, the game in %d"), *Name, T, *Everyone(T), M.Rules.Stage, R.G(T, TEXT("stage"))));
				bIn = false;
				continue;
			}
			const bool bShow = bLog && T >= From && T <= To;
			bool bLost = false;
			for (int32 k = 0; k < M.N && M.bCpus && !M.bOver; ++k)
			{
				FReplayCpus& C = M.Cpus;
				if (!C.IsSeen(R, T, k)) continue;
				if (!C.IsSeen(R, T - 1, k)) C.PutUnset(R, T, k);
				const FReplayDiff X = C.bOn[k] ? C.Differ(R, T, k) : FReplayDiff{ nullptr, 0, 0 };
				if (C.bOn[k] && (!X.What || !C.bOthers))
				{
					++Thoughts;
					if (!X.What) continue;
					++Wrong;
					Note(FString::Printf(TEXT("the CPU's %s: action %x/%x, the port %x/%x, before %x/%x"), X.What, R.W(T, k, TEXT("aact")), R.W(T, k, TEXT("aovq")), C.Cpu[k]->ActionId, C.Cpu[k]->OverrideReq,
							R.W(T - 1, k, TEXT("aact")), R.W(T - 1, k, TEXT("aovq"))),
						FString::Printf(TEXT("%s t%d W%d: port %d (%x), game %d (%x); parameter %x / %x, buttons %x / %x, situation %x / %x, numbers %d + %d of %d; %s"), *Name, T, k, X.Got, X.Got, X.Want, X.Want,
							C.Cpu[k]->Param, R.W(T, k, TEXT("apar")), C.Cpu[k]->Buttons, R.W(T, k, TEXT("abtn")), C.Cpu[k]->P.Situation, R.W(T, k, TEXT("asit")), C.Shared.Rng.TableDraws,
							C.Shared.Rng.LcgDraws, R.G(T, TEXT("na")), *Everyone(T - 1)));
				}
				C.bOn[k] = false;
				if (C.IsFree(R, T, k)) C.Put(R, T, k);
			}
			if (M.bCpus && !M.bOver && !M.Cpus.bNumbers)
			{
				M.Cpus.bNumbers = true;
				++Wrong;
				Note(TEXT("the CPUs' random numbers"), FString::Printf(TEXT("%s t%d %s: %d + %d of %d (%d %d %d %d)"), *Name, T, *Everyone(T - 1), M.Cpus.Shared.Rng.TableDraws, M.Cpus.Shared.Rng.LcgDraws, R.G(T, TEXT("na")),
					M.Cpus.Drawn[0], M.Cpus.Drawn[1], M.Cpus.Drawn[2], M.Cpus.Drawn[3]));
			}
			for (int32 k = 0; k < M.N; ++k)
			{
				const TArray<FReplayDiff> D = FSD2ReplayMan::Compare(M.W[k], R, T, k, M.W);
				const int32 Other = M.W[k].Opponent ? (int32)(M.W[k].Opponent - M.W) : k == 0 ? 1 : 0;
				const FString Where = FString::Printf(TEXT("%s t%d W%d %s -> %s (W%d %s -> %s)"), *Name, T, k, *Man(T - 1, k), *Man(T, k), Other, *Man(T - 1, Other), *Man(T, Other));
				if (bShow)
				{
					Info(FString::Printf(TEXT("%s pad %x/%x | port %s%s"), *Where, (uint16)R.W(T, k, TEXT("held")), (uint16)R.W(T, k, TEXT("press")), *M.W[k].DebugString(), *M.Reach(k)));
				}
				if (D.Num() == 0)
				{
					continue;
				}
				const bool bMotion = FCString::Strcmp(D[0].What, TEXT("mot")) == 0 || FCString::Strcmp(D[0].What, TEXT("var")) == 0 || FCString::Strcmp(D[0].What, TEXT("sel")) == 0;
				if (bMotion)
				{
					bLost = true;
					++Motions;
					Note(FString::Printf(TEXT("motion %x/%d: %x/%d/%d, the port %x/%d/%d"), R.W(T - 1, k, TEXT("mot")), R.W(T - 1, k, TEXT("var")), R.W(T, k, TEXT("mot")), R.W(T, k, TEXT("var")),
						R.W(T, k, TEXT("sel")), M.W[k].Runner.Id, M.W[k].Runner.Var, M.W[k].Runner.Sel),
						FString::Printf(TEXT("%s [random numbers: %d and %d, the port %d and %d]"), *Where, R.G(T, TEXT("n0")), R.G(T, TEXT("n1")), M.HandlerDraws, M.ContactDraws));
					continue;
				}
				// (what a blow does comes from the last move its man has started)
				const bool bKnown = FSD2ReplayMan::KnowsRecord(M.W[k], R, T, k) && FSD2ReplayMan::KnowsRecord(M.W[Other], R, T, Other);
				for (const FReplayDiff& X : D)
				{
					static const TCHAR* const OfABlow[] = { TEXT("hp0"), TEXT("hp1"), TEXT("hp2"), TEXT("hp3"), TEXT("spow"), TEXT("stun"), TEXT("meter") };
					if (!bKnown && MakeArrayView(OfABlow).ContainsByPredicate([&](const TCHAR* What) { return FCString::Strcmp(What, X.What) == 0; }))
					{
						++Unseen;
						continue;
					}
					++Values;
					Note(FString::Printf(TEXT("%s in %x/%d/%d"), X.What, R.W(T, k, TEXT("mot")), R.W(T, k, TEXT("var")), R.W(T, k, TEXT("sel"))),
						FString::Printf(TEXT("%s: port %d (%x), game %d (%x)"), *Where, X.Got, X.Got, X.Want, X.Want));
				}
				FSD2ReplayMan::PutValues(M.W[k], R, T, k, M.W);
			}
			for (int32 k = 0; k < M.N && !bLost; ++k)
			{
				FReplayDiff X;
				if (FReplayCpus::IsSeen(R, T, k) && !FSD2ReplayMan::ComparePoints(M.W[k], M.Before[k], M.bRopeTest[k], R, T, k, X))
				{
					++Points;
					Note(FString::Printf(TEXT("point %s in %x/%d/%d"), X.What, R.W(T, k, TEXT("mot")), R.W(T, k, TEXT("var")), R.W(T, k, TEXT("sel"))),
						FString::Printf(TEXT("%s t%d W%d %s -> %s: port %d, game %d, off by%s"), *Name, T, k, *Man(T - 1, k), *Man(T, k), X.Got, X.Want, *X.More));
				}
			}
			if (!bLost && R.Has(1, TEXT("matt")) && (M.Ring.BounceTicks != R.G(T, TEXT("matt")) || M.Ring.MatOffset != R.G(T, TEXT("maty")) + 1200))
			{
				++Values;
				Note(TEXT("the mat"), FString::Printf(TEXT("%s t%d %s: port %d %d, game %d %d"), *Name, T, *Everyone(T), M.Ring.BounceTicks, M.Ring.MatOffset, R.G(T, TEXT("matt")), R.G(T, TEXT("maty")) + 1200));
				M.PutRing(R, T);
			}
			if (!bLost && R.Has(1, TEXT("ws0")) && M.CageText(nullptr, T) != M.CageText(&R, T))
			{
				++Values;
				Note(M.bTitle ? TEXT("the title over the ring") : TEXT("the cage"), FString::Printf(TEXT("%s t%d %s: port %s, game %s"), *Name, T, *Everyone(T), *M.CageText(nullptr, T), *M.CageText(&R, T)));
				M.PutCage(R, T);
			}
			if (!bLost && R.Has(1, TEXT("cn")))
			{
				++Looks;
				const bool bShot = M.KnowsTheShot() && R.G(T, TEXT("jump")) != 2;       // (behind a change of area the last picture stands still)
				const bool bCamera = M.CameraText(nullptr, T) == M.CameraText(&R, T);
				Shots += bShot && M.View.ShowsAMove() ? 1 : 0;
				if (!bCamera || (bShot && M.ViewText(nullptr, T) != M.ViewText(&R, T)))
				{
					++Values;
					Note(bCamera ? TEXT("what a move's own camera shows") : TEXT("the match camera"), FString::Printf(TEXT("%s t%d %s: port %s, game %s"), *Name, T, *Everyone(T),
						*(bCamera ? M.ViewText(nullptr, T) : M.CameraText(nullptr, T)), *(bCamera ? M.ViewText(&R, T) : M.CameraText(&R, T))));
					if (!bCamera) M.PutView(R, T);
				}
			}
			if (!bLost && M.Referee(nullptr, T) != M.Referee(&R, T))
			{
				++Values;
				Note(TEXT("the referee"), FString::Printf(TEXT("%s t%d %s: port %s, game %s"), *Name, T, *Everyone(T), *M.Referee(nullptr, T), *M.Referee(&R, T)));
				M.PutReferee(R, T);
			}
			if (!bLost && M.Rumble && M.RumbleText(nullptr, T) != M.RumbleText(&R, T))
			{
				++Values;
				Note(TEXT("the royal rumble"), FString::Printf(TEXT("%s t%d %s: port %s, game %s"), *Name, T, *Everyone(T), *M.RumbleText(nullptr, T), *M.RumbleText(&R, T)));
				M.PutRumble(R, T);
			}
			if (!bLost && !Result && ((M.Rules.bContinuous || M.Rules.bElimination) ? M.Message(nullptr, T) != M.Message(&R, T) : M.Ref.Result != ESD2MatchResult::None))
			{
				++Values;
				Note(TEXT("a fall"), FString::Printf(TEXT("%s t%d %s: port %s (result %d), game %s"), *Name, T, *Everyone(T), *M.Message(nullptr, T), (int32)M.Ref.Result, *M.Message(&R, T)));
				M.PutReferee(R, T);
			}
			bool bAnew = false;
			const TArray<int32> New = M.Unknown(R, T);
			for (int32 p = 0; p < M.Props.Num(); ++p)
			{
				const int32 s = M.SlotOf[p];
				if (s < 0 || New.Contains(s)) continue;
				const TArray<FReplayDiff> D = FSD2ReplayMan::CompareThing(*M.Props[p], R, T, s, M.W);
				for (const FReplayDiff& X : D)
				{
					++OfThings;
					Note(FString::Printf(TEXT("item %s in %x/%d type %x"), X.What, (uint16)R.I(T, s, TEXT("mot")), R.I(T, s, TEXT("var")), R.I(T, s, TEXT("type"))),
						FString::Printf(TEXT("%s t%d item %d %x f%d -> %x f%d (%s): port %d (%x), game %d (%x)"), *Name, T, s, (uint16)R.I(T - 1, s, TEXT("mot")), R.I(T - 1, s, TEXT("fr")),
							(uint16)R.I(T, s, TEXT("mot")), R.I(T, s, TEXT("fr")), *Everyone(T), X.Got, X.Got, X.Want, X.Want));
				}
				bAnew |= D.Num() > 0;
				if (D.Num())
				{
					FSD2ReplayMan::PutThing(*M.Props[p], R, T, s, p, M.W);
				}
			}
			if (bAnew && !bLost)
			{
				for (FSD2Fighter& X : M.W) X.Unlink();
				M.PutLinks(R, T);
			}
			if (!bLost && R.Has(1, TEXT("k0")))
			{
				if (M.Links(nullptr, T) != M.Links(&R, T))
				{
					++Values;
					Note(TEXT("who is linked to whom"), FString::Printf(TEXT("%s t%d %s: port%s, game%s"), *Name, T, *Everyone(T), *M.Links(nullptr, T), *M.Links(&R, T)));
					for (FSD2Fighter& X : M.W) X.Unlink();
					for (FSD2Prop* P : M.Props) if (P) P->Unlink();
					M.PutLinks(R, T);
				}
				if (M.Bodies(nullptr, T) != M.Bodies(&R, T))
				{
					++Values;
					auto Text = [](const TArray<int32>& A) { FString S; for (const int32 n : A) S += FString::Printf(TEXT(" %x"), n); return S; };
					Note(TEXT("the order bodies are pushed in"), FString::Printf(TEXT("%s t%d %s: port%s, game%s"), *Name, T, *Everyone(T), *Text(M.Bodies(nullptr, T)), *Text(M.Bodies(&R, T))));
					M.PutBodies(R, T);
				}
			}
			if (!bLost)
			{
				const int32 H = R.G(T, TEXT("n0")), C = R.G(T, TEXT("n1")), O = R.G(T, TEXT("no"));
				if (!bTwice && M.bWhole && (M.StandDraws != O || M.HandlerDraws + M.ContactDraws != H + C))
				{
					++Values;
					Note(FString::Printf(TEXT("random numbers backstage: port %d + %d, game %d + %d"), M.StandDraws, M.HandlerDraws + M.ContactDraws, O, H + C),
						FString::Printf(TEXT("%s t%d %s"), *Name, T, *Everyone(T)));
				}
				if (!bTwice && !M.bWhole && M.HandlerDraws != H)
				{
					Note(FString::Printf(TEXT("random numbers of the handlers: port %d, game %d (%x %x)"), M.HandlerDraws, H, R.G(T, TEXT("h0")), R.G(T, TEXT("h1"))),
						FString::Printf(TEXT("%s t%d %s"), *Name, T, *Everyone(T)));
				}
				if (!bTwice && !M.bWhole && M.ContactDraws != C)
				{
					Note(FString::Printf(TEXT("random numbers of the contacts: port %d, game %d (%x %x)"), M.ContactDraws, C, R.G(T, TEXT("c0")), R.G(T, TEXT("c1"))),
						FString::Printf(TEXT("%s t%d %s"), *Name, T, *Everyone(T)));
				}
				if (M.Rng.Index != (uint8)R.G(T, TEXT("rng")))
				{
					Note(TEXT("random numbers of the whole tick"), FString::Printf(TEXT("%s t%d %s: the port is at %d, the game at %d"), *Name, T, *Everyone(T), M.Rng.Index, R.G(T, TEXT("rng"))));
				}
				const bool bHandled = M.Pass.GetOrder() == M.Handled(R, T), bContacts = M.Pass.GetContacts(M.Props) == M.Contacts(R, T);
				if ((!bHandled || !bContacts) && !bCame)         // (somebody new takes his turn from the next tick on)
				{
					++Values;
					auto Text = [](const TArray<int32>& A) { FString S; for (const int32 n : A) S += FString::Printf(TEXT(" %x"), n); return S; };
					Note(bHandled ? TEXT("the order contacts are tested in") : TEXT("the order the men are handled in"), FString::Printf(TEXT("%s t%d %s: port%s, game%s"),
						*Name, T, *Everyone(T), *Text(M.Pass.GetContacts(M.Props)), *Text(M.Contacts(R, T))));
					M.PutOrders(R, T);
				}
			}
			bIn = !bLost;
			if (bLost)
			{
				--T;                                             // this very tick may be a way in again
			}
		}
		bIn = false;
		Stretch(R.Ticks);
		Info(FString::Printf(TEXT("replay %s: %d of %d ticks played, %d ways in, %d wrong motions, %d wrong values, %d of things, %s, %.1f s %s"), *Name, Seen, R.Ticks, Entries, Motions, Values, OfThings,
			*((R.Has(0, PointName(0, 0)) ? FString::Printf(TEXT("%d bodies off"), Points) : FString(TEXT("bodies not recorded"))) +
				(M.bCpus ? FString::Printf(TEXT(", CPU players: %d of %d thoughts wrong"), Wrong, Thoughts) : FString()) +
				(Unseen ? FString::Printf(TEXT(", %d values of blows whose move began in a gap"), Unseen) : FString()) +
				(Looks ? FString::Printf(TEXT(", the camera looked at in %d (a move's own in %d)"), Looks, Shots) : FString())), FPlatformTime::Seconds() - Started, *M.Missing));
		// Ticks are missing in some recordings. What a man counts for himself in the meantime nobody knows afterwards: how sure a computer player
		// is that he wants a tag (his choices then come from other chances than the port's; the recorder of the moves even changes it).
		static const TMap<FString, FIntPoint> Unknown = { { TEXT("play_ontag_pair"), { 0, 1 } }, { TEXT("play_tag_scotty"), { 0, 5 } }, { TEXT("play_tag_edge"), { 0, 2 } } };
		const FIntPoint Known = Name.StartsWith(TEXT("play_moves_tag_")) ? FIntPoint(0, 3) : Unknown.FindRef(Name);      // X bodies, Y thoughts
		// (behind a gap in the recording nobody knows for a while what the men's limbs were on their way to)
		int32 Blind = 0;
		for (int32 T = 1, Last = 0; T < R.Ticks; ++T)
		{
			Last = R.G(T, TEXT("jump")) == 1 ? T : Last;
			Blind += T - Last < 60 ? 1 : 0;
		}
		bool bEnough = Seen >= ((R.Ticks - Blind) * 9) / 10;
		if (const TArray<FMove>* Moves = MovesOf.Find(Name))
		{
			// (between them the men are put in their places by hand: how much of that is played says nothing)
			FString Not;
			int32 Through = 0;
			for (const FMove& Move : *Moves)
			{
				const bool bThrough = Inside.ContainsByPredicate([&Move](const FIntPoint& S) { return S.X < Move.From && S.Y >= Move.To; });
				Through += bThrough;
				Not += bThrough ? FString() : FString::Printf(TEXT(" %X"), Move.Id);
			}
			Info(FString::Printf(TEXT("replay %s: %d of %d moves played from beginning to end%s%s"), *Name, Through, Moves->Num(), Not.IsEmpty() ? TEXT("") : TEXT(", not:"), *Not));
			bEnough = Through == Moves->Num();
			AllMoves += Moves->Num();
			AllThrough += Through;
		}
		Check(Motions + Values + OfThings == 0 && Points <= Known.X && Wrong <= Known.Y && bEnough, FString::Printf(TEXT("replay %s: as the real game"), *Name));
		AllPoints += Points;
		AllTicks += R.Ticks;
		AllSeen += Seen;
		AllMotions += Motions;
		AllValues += Values;
		AllOfThings += OfThings;
	}
	if (!StretchFile.IsEmpty()) FFileHelper::SaveStringArrayToFile(Stretches, *StretchFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	Kinds.ValueSort([](const FKind& A, const FKind& B) { return A.Count > B.Count; });
	int32 Shown = 0;
	for (const TPair<FString, FKind>& K : Kinds)
	{
		if (Shown++ >= Show)
		{
			break;
		}
		Info(FString::Printf(TEXT("%5d x %s   e.g. %s"), K.Value.Count, *K.Key, *K.Value.Example));
	}
	if (AllMoves > 0)
	{
		Info(FString::Printf(TEXT("replay: %d of %d moves recorded one by one played from beginning to end"), AllThrough, AllMoves));
	}
	Check(AllSeen > 0, FString::Printf(TEXT("replay: %d of %d recorded ticks played, %d wrong motions, %d wrong values, %d of things, %d bodies off, %d kinds"), AllSeen, AllTicks, AllMotions, AllValues,
		AllOfThings, AllPoints, Kinds.Num()));
}

#endif
