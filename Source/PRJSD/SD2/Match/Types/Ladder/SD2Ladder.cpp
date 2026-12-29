// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Match/Types/Ladder/SD2Ladder.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Match/SD2Match.h"
#include "SD2/Data/SD2ItemData.h"
#include "SD2/Data/SD2StateMotions.h"
#include "SD2/Core/SD2Math.h"
#include "SD2/Core/SD2Rng.h"
#include "SD2/Wrestler/SD2Locomotion.h"
#include "SD2/Motion/SD2MotionPlayer.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

namespace
{
	/** PS1 (GTE) rotations, exact trig: Ry = [c 0 s; 0 1 0; -s 0 c], Rz = [c -s 0; s c 0; 0 0 1], Rx = [1 0 0; 0 c -s; 0 s c] */
	struct FM3
	{
		double M[3][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
		FM3 operator*(const FM3& B) const
		{
			FM3 R;
			for (int32 i = 0; i < 3; ++i) for (int32 j = 0; j < 3; ++j)
			{
				R.M[i][j] = M[i][0] * B.M[0][j] + M[i][1] * B.M[1][j] + M[i][2] * B.M[2][j];
			}
			return R;
		}
		FVector operator*(const FVector& V) const
		{
			return FVector(M[0][0] * V.X + M[0][1] * V.Y + M[0][2] * V.Z, M[1][0] * V.X + M[1][1] * V.Y + M[1][2] * V.Z,
				M[2][0] * V.X + M[2][1] * V.Y + M[2][2] * V.Z);
		}
	};
	void SC(int32 A, double& S, double& C) { FMath::SinCos(&S, &C, (A & 0xFFF) * (2.0 * UE_DOUBLE_PI / 4096.0)); }
	FM3 Ry(int32 A) { double s, c; SC(A, s, c); FM3 R; R.M[0][0] = c; R.M[0][2] = s; R.M[2][0] = -s; R.M[2][2] = c; return R; }
	FM3 Rz(int32 A) { double s, c; SC(A, s, c); FM3 R; R.M[0][0] = c; R.M[0][1] = -s; R.M[1][0] = s; R.M[1][1] = c; return R; }
	FM3 Rx(int32 A) { double s, c; SC(A, s, c); FM3 R; R.M[1][1] = c; R.M[1][2] = -s; R.M[2][1] = s; R.M[2][2] = c; return R; }
	FSD2Mat3 ToGame(const FM3& R)
	{
		FSD2Mat3 M;
		for (int32 i = 0; i < 9; ++i)
		{
			M.M[i] = FMath::RoundToInt(R.M[i / 3][i % 3] * 4096.0);
		}
		return M;
	}

	/** FUN_80065B34: Ry(Z) Rx(X) Ry(Y) in the game's whole numbers */
	FSD2Mat3 Lean(int32 X, int32 Y, int32 Z)
	{
		int32 sx, cx, sy, cy, sz, cz;
		SD2::SinCos(X & 0xFFF, sx, cx);
		SD2::SinCos(Y & 0xFFF, sy, cy);
		SD2::SinCos(Z & 0xFFF, sz, cz);
		auto M = [](int32 A, int32 B) { return (A * B) >> 12; };
		const int32 a0 = M(sz, cx), a1 = M(sz, sx), a2 = M(sz, cy), a3 = M(sy, cz);
		const int32 t0 = M(cz, cx), t1 = M(cz, sx), t2 = M(cz, cy);
		const int32 v0 = M(sy, sz), v1 = M(sy, sx), t3 = M(sy, t0), t5 = M(sy, a0);
		const int32 p = M(cy, t0), q = M(cy, sx), r = M(cy, a0);
		FSD2Mat3 R;
		const int32 Rows[9] = { t2 - t5, a1, a3 + r, v1, cx, -q, -a2 - t3, t1, p - v0 };
		FMemory::Memcpy(R.M, Rows, sizeof(Rows));
		return R;
	}
}

// ------------------------------------------------------------------------------------------ the ladder

FSD2Ladder::FSD2Ladder()
	: FSD2Prop(SD2Item::Ladder)
{
	Slot = 0;                                                    // DAT_80080668[0]: every ladder rule reads slot 0
}

void FSD2Ladder::OnTouched(FSD2Fighter& By, const TArray<FSD2Fighter*>& Men)
{
	// (flag 4: it lies on somebody)
	const USD2StateMotions& Mo = SD2::Motions();
	if ((Flags & SD2Flags::Grappled) || !(Flags & SD2Flags::Solid))
	{
		return;
	}
	++TouchCount;
	CommitRoot();
	if (Location == By.Location && By.IsRunning())
	{
		if (Runner.Id == Mo.Things.Rests)
		{
			By.StartPlain(Mo.Run.Reaches);                                 // over it, it lies on the floor
			return;
		}
		if (Runner.Id == Mo.Things.Stands)
		{
			if (!By.bWhipped)
			{
				By.SlotProp = this;
				By.StartPlain(Mo.Ladder.ClimbsUp);                            // up
				By.Notify(TEXT("LadderClimb"), 0x641);
			}
			else if (RandByte() % FMath::Max(1, SD2::Fight().Ladder.MissesHimOneIn) != 0)
			{
				// it falls on him
				Start(Mo.Ladder.FallsOnHim, 6, 1);
				X = By.Loco.X;
				Y = By.AnchorY;
				Z = By.Loco.Z;
				Facing = By.Loco.Facing & 0xFFF;
				RotX = RotZ = 0;
				Flags |= SD2Flags::Grappled;
				By.SlotProp = this;
				By.React(Mo.Ladder.FallsOnHim, 6, 0, 0);
				By.Notify(TEXT("LadderFallOn"), 0x65F);
			}
			else
			{
				Start(Mo.Things.FallsOver, Runner.Var);                        // it falls over
				By.StartPlain(Mo.Feet.Stumbles);
				Event(TEXT("Knocked"), 0x647);
			}
			return;
		}
	}
	// it stands and something else touched it: every man on a ladder keeps it steady with a coin, else it falls (1 in 4) or wobbles
	if (Record == 0 || (Runner.Id != Mo.Things.FallsOver && Runner.Id != Mo.Things.Stands))
	{
		return;
	}
	for (FSD2Fighter* F : Men)
	{
		if (F && IsLadderMotion(F->Runner.Id) && Coin())
		{
			return;
		}
	}
	const int32 Var = RandByte() % FMath::Max(1, SD2::Fight().Ladder.FallsOneIn) == 0 ? 6 : 0;
	Start(Mo.Things.FallsOver, Var);
	Event(TEXT("Knocked"), Var);
}

void FSD2Ladder::AfterTick()
{
	const USD2StateMotions& Mo = SD2::Motions();
	FSD2Prop::AfterTick();
	if (Runner.Id != Mo.Things.FallsOver || Runner.Var != 0)
	{
		return;
	}
	const FSD2LadderRules& Rule = SD2::Fight().Ladder;
	// the end of FUN_8002D764: the wobble has no track. The model leans, its balls and points stay
	if (Runner.Frame == 0)
	{
		WobbleAxis = RandByte() << 4;
		WobblePhase = 0;
		WobbleAmp = Rule.Wobble;
		++Runner.Frame;
	}
	WobblePhase += Rule.WobbleSpeed;
	int32 S, C;
	SD2::SinCos(WobblePhase & 0xFFF, S, C);
	const FSD2Mat3 R = Lean(S * WobbleAmp / 4096, -WobbleAxis, WobbleAxis);
	const FVector Foot(X, Y, Z);
	ModelT = FSD2MotionPose::MulPoint(R, Foot, FIntVector(FMath::FloorToInt(ModelT.X) - X, FMath::FloorToInt(ModelT.Y) - Y,
		FMath::FloorToInt(ModelT.Z) - Z));
	ModelR = FSD2MotionPose::Mul(R, ModelR);
	WobbleAmp -= Rule.WobbleLess;
	if (WobbleAmp <= 0)
	{
		Start(Mo.Things.Stands, 6);
	}
}

// ------------------------------------------------------------------------------------------ the prize

FSD2Prize::FSD2Prize()
	: FSD2Prop(SD2Item::TitleBelt)
{
	BodyRadius = BaseRadius = 0;                                 // no collision: an object of its own, not an item slot
	Flags = BaseFlags = SD2Flags::Solid | SD2Flags::Immovable | SD2Flags::NoCollide;
	Runner.Id = -1;
	Location = SD2Location::Ring;
}

void FSD2Prize::Init()
{
	// FUN_80030D24: pendulum and timers zeroed, +0x1C = RAND() << 4
	H = V = VH = VV = 0;
	Timer = 0;
	PlaneYaw = 0;
	Spin = 0;
	Yaw1C = RandByte() << 4;
	bGrabbed = false;
	Grabber = nullptr;
	bMatchOver = false;
	Flags |= SD2Flags::Solid;
	Theta = 0x400;
	X = Z = 0;
	Y = -SD2::Fight().Prize.Height;
	Hang();
}

void FSD2Prize::Hang()
{
	// Ry(+0x34) Rz(theta + 0x400) ((0, -3000, 0) + the belt) + (0, -9200, 0); the belt itself is turned Rz(0x400) Rx(spin) (FUN_8002487C)
	const FSD2PrizeRules& Rule = SD2::Fight().Prize;
	const FM3 Cable = Ry(PlaneYaw) * Rz(Theta + 0x400);
	ModelT = Cable * FVector(0.0, -Rule.Rope, 0.0) + FVector(0.0, -Rule.HangsFrom, 0.0);
	ModelR = ToGame(Cable * Rz(0x400) * Rx(Spin));
}

FVector FSD2Prize::HandPoint(const FSD2Fighter& W)
{
	// a point along bone 11
	return FSD2MotionPose::MulPoint(W.BoneR[11], W.BoneT[11], FIntVector(SD2::Fight().Prize.Hand, 0, 0));
}

bool FSD2Prize::InGrabWindow(const FSD2Fighter& W)
{
	const USD2StateMotions& Mo = SD2::Motions();
	const FSD2PrizeRules& Rule = SD2::Fight().Prize;
	const int32 F = W.Runner.Frame;
	return (W.Runner.Id == Mo.Ladder.ReachesForThePrize && F >= Rule.GrabsFrom && F <= Rule.GrabsTo)
		|| (W.Runner.Id == Mo.Ladder.JumpsForThePrize && W.Runner.Var == SD2Variant::TakeOff && F <= Rule.JumpGrabsTo);
}

void FSD2Prize::GameFrame(const TArray<FSD2Fighter*>& Men)
{
	// FUN_80030EC4 (nothing at all once the match is over, DAT_8008BD0C: not even drawn)
	if (bMatchOver)
	{
		Flags &= ~SD2Flags::Solid;
		return;
	}
	const FSD2PrizeRules& Rule = SD2::Fight().Prize;
	// the pendulum: one step of (h, v) + its velocity + gravity, back onto the 4096 circle at angle atan2(v, h)
	const int32 SH = (int16)(H + VH);
	const int32 SV = (int16)(V + Rule.Falls + VV);
	const int32 Th = (-FSD2Locomotion::RAtan2(-SV, SH)) & 0xFFF;
	int32 S, C;
	SD2::SinCos(Th, S, C);
	const int32 NH = C, NV = S;
	VH = NH - H;
	VV = NV - V;
	H = NH;
	V = NV;
	if (--Timer < 1)
	{
		const int32 R1 = RandByte();
		const int32 R2 = RandByte();
		VV = 0;
		VH += Rule.Push + (R1 - 0x80) / 2;
		Timer = (R2 >> 3) + Rule.PushEvery;
	}
	if (HitThisFrame && HitThisFrame())
	{
		int32 D = (RandByte() - 0x80) / 2 + Rule.Rumble;
		if (!Coin())
		{
			D = -D;
		}
		VH += D;
		VV = 0;
	}
	Theta = Th;
	Spin = (Spin + Rule.Spins) & 0xFFF;
	PlaneYaw += Rule.Turns;
	Hang();
	if (bGrabbed && Grabber)
	{
		ModelR = FSD2MotionPose::Scaled(Grabber->BoneR[11], 0x1000000 / Grabber->BodyScale);   // in his hand
		ModelT = Grabber->BoneT[11];
		return;
	}
	for (FSD2Fighter* W : Men)
	{
		if (W && InGrabWindow(*W) && SD2::Dist3(HandPoint(*W), ModelT) < Rule.Reach)
		{
			// FUN_8003EF34(W+0x328, 6, W+0x318): his target's match is decided, 6 - by him
			if (W->Opponent && !W->Opponent->Decided)
			{
				W->Opponent->Decide(SD2Defeat::Prize, W->Index);
			}
			bGrabbed = true;
			Grabber = W;
			Event(TEXT("Grabbed"), W->Index);
			W->Notify(TEXT("PrizeGrabbed"), 6);
		}
	}
}

// ------------------------------------------------------------------------------------------ actors

void ASD2LadderActor::DebugStand(int32 X, int32 Z, int32 Facing)
{
	const USD2StateMotions& Mo = SD2::Motions();
	DebugPlace(X, Z, Facing);
	if (FSD2Prop* L = GetLogic())
	{
		L->Start(Mo.Things.Stands, 6);
		L->GameFrame({});
		EndGameFrame();
		EndGameFrame();
		Present(1.0f);
	}
}

ASD2PrizeActor::ASD2PrizeActor()
{
	bIsItem = false;                                             // FUN_80030CBC: an object of its own, not in the item list
}

ASD2PrizeActor* ASD2PrizeActor::SpawnForMatch(UWorld* World, const USD2ItemData* Prize, FSD2Rng& Rng)
{
	ASD2PrizeActor* P = World ? World->SpawnActorDeferred<ASD2PrizeActor>(ASD2PrizeActor::StaticClass(), FTransform::Identity, nullptr,
		nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn) : nullptr;
	if (P)
	{
		P->Item = Prize;
		P->FinishSpawning(FTransform::Identity);
		if (FSD2Prize* L = static_cast<FSD2Prize*>(P->GetLogic()))
		{
			L->Rng = &Rng;
			L->Init();
		}
	}
	return P;
}
