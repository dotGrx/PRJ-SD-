// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Match/SD2MatchView.h"
#include "SD2/Data/SD2CameraRules.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/Data/SD2StateMotions.h"
#include "SD2/Match/SD2MatchRules.h"
#include "SD2/Wrestler/SD2Fighter.h"

namespace
{
	FSD2Mat3 TurnOf(int16 Rx, int16 Ry, int16 Rz)
	{
		const SD2::FFixedMatrix From = SD2::RotMatrixXYZ(Rx, Ry, Rz);
		FSD2Mat3 M;
		FMemory::Memcpy(M.M, From.R, sizeof(M.M));
		return M;
	}

	double DegreesBetween(const FSD2Mat3& A, const FSD2Mat3& B)
	{
		double Trace = 0.0;
		for (int32 i = 0; i < 9; ++i)
		{
			Trace += (A.M[i] / 4096.0) * (B.M[i] / 4096.0);
		}
		return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp((Trace - 1.0) * 0.5, -1.0, 1.0)));
	}
}

SD2::FFixedMatrix FSD2MatchView::Drawn(const SD2::FFixedMatrix& InView)
{
	SD2::FFixedMatrix Drawn = InView;
	for (int32& Y : Drawn.R[1])
	{
		Y = Y * 0xEC0 >> 12;
	}
	Drawn.T[1] = Drawn.T[1] * 0x3B >> 6;
	return Drawn;
}

bool FSD2MatchView::Faces(const FSD2Mat3& Turn, const FVector& At, TConstArrayView<FIntVector> Corners) const
{
	const SD2::FFixedMatrix Drawn = GetDrawn();
	FSD2Mat3 Eye;
	FMemory::Memcpy(Eye.M, Drawn.R, sizeof(Eye.M));
	const FSD2Mat3 R = FSD2MotionPose::Mul(Eye, Turn);
	const FVector T = FSD2MotionPose::MulPoint(Eye, FVector(Drawn.T[0], Drawn.T[1], Drawn.T[2]), FIntVector((int32)At.X, (int32)At.Y, (int32)At.Z));
	SD2::FFixedMatrix M;
	FMemory::Memcpy(M.R, R.M, sizeof(M.R));
	for (int32 i = 0; i < 3; ++i)
	{
		M.T[i] = (int32)T[i];
	}
	FIntPoint P[3];
	for (int32 i = 0; i < 3; ++i)
	{
		int32 Depth;
		SD2::RotTransPers(M, Corners[i], P[i].X, P[i].Y, Depth);
	}
	return (P[1].X - P[0].X) * (P[2].Y - P[0].Y) - (P[2].X - P[0].X) * (P[1].Y - P[0].Y) > 0;
}

// ------------------------------------------------------------------------------------------ a motion's camera

void FSD2CameraPath::Feed(const uint8* Key, int32 Scale)
{
	auto Word = [Key](int32 i) { return (int32)(int16)(Key[i] | (Key[i + 1] << 8)); };
	PlaceFrames = Key[0];
	PlaceCount = 0;
	To = FIntVector(Word(1), Word(3), Word(5));
	if (Scale != 0x1000)
	{
		To = FIntVector((int16)(To.X * Scale >> 12), (int16)(To.Y * Scale >> 12), (int16)(To.Z * Scale >> 12));
	}
	// FUN_80021880. (In a mirrored motion the game negates two of the angles and then takes the key as it is)
	TurnFrames = Key[0];
	TurnCount = 0;
	TurnTo = FSD2Joint::KeyTurn(Key + 7);
	FSD2Joint::Split(Turn, TurnTo, Blend, true);
}

void FSD2CameraPath::Step()
{
	if (++PlaceCount < PlaceFrames)
	{
		const int32 T = (PlaceCount << 12) / PlaceFrames;
		auto Way = [T](int32 A, int32 B) { return (int32)(int16)(A + ((B - A) * T >> 12)); };
		At = FIntVector(Way(From.X, To.X), Way(From.Y, To.Y), Way(From.Z, To.Z));
	}
	else
	{
		From = At = To;
		PlaceCount = PlaceFrames + 1;
	}
	Turn = ++TurnCount < TurnFrames ? FSD2Joint::OnTheWay(TurnTo, Blend, 0x1000 - (TurnCount << 12) / TurnFrames) : TurnTo;
}

bool FSD2CameraPath::Follow(const uint8* Keys, int32 Length, int32 Scale)
{
	const FIntVector Was = At;
	const FSD2Mat3 WasTurn = Turn;
	bool bAtOnce = false;
	for (; Keys && Length >= KeyBytes; Keys += KeyBytes, Length -= KeyBytes)
	{
		Feed(Keys, Scale);
		bAtOnce = PlaceFrames <= 1;
	}
	Step();
	return bAtOnce && (FVector::Dist(FVector(Was), FVector(At)) > USD2CameraRules::Get().Moves.CutDistance
		|| DegreesBetween(WasTurn, Turn) > USD2CameraRules::Get().Moves.CutAngle);
}

SD2::FFixedMatrix FSD2CameraPath::ViewFrom(const FVector& Base, int32 Facing) const
{
	// FUN_800216D0: the way back from there
	const FSD2Mat3 Ground = TurnOf(0, (int16)Facing, 0);
	const FVector Place = FSD2MotionPose::MulPoint(Ground, Base, At);
	const FSD2Mat3 Eye = FSD2MotionPose::Mul(FSD2MotionPose::Mul(Ground, Turn), TurnOf(0, -0x400, 0));
	const int64 P[3] = { (int64)Place.X, (int64)Place.Y, (int64)Place.Z };
	SD2::FFixedMatrix View;
	for (int32 r = 0; r < 3; ++r)
	{
		for (int32 c = 0; c < 3; ++c)
		{
			View.R[r][c] = Eye.M[3 * c + r];
		}
		View.T[r] = -(int32)FMath::Clamp<int64>((View.R[r][0] * P[0] + View.R[r][1] * P[1] + View.R[r][2] * P[2]) >> 12, -0x8000, 0x7FFF);
	}
	return View;
}

bool FSD2MotionCamera::Tick(bool bEntrance, SD2::FFixedMatrix& OutView)
{
	bJumped = false;
	if (!Owner || Owner->Runner.Id != Id)
	{
		bDead = true;                                            // he does something else now
		return false;
	}
	const FSD2MotionLibrary& Lib = FSD2MotionLibrary::Get();
	const int32 Frames = Lib.NumFrames(Id, Var, Sel);
	const int32 Scale = Owner->BodyScale > 0x1000 ? SD2::Sqrt(Owner->BodyScale - 0x1000) + 0x1000 : 0x1000;      // a bigger man is seen from farther away
	int32 Length = 0;
	const uint8* Keys = Frame < Frames ? Lib.GetFrame(Id, Var, Sel, Frame++, Length) : nullptr;
	bJumped = Path.Follow(Keys, Length, Scale);

	const bool bShows = bEntrance || Id <= USD2CameraRules::Get().Moves.QuickUpTo || Frame > USD2CameraRules::Get().Moves.OthersAfter;
	if (bShows)
	{
		OutView = Path.ViewFrom(FVector(Owner->Loco.X, Owner->AnchorY, Owner->Loco.Z), Owner->Loco.Facing);      // where he stands in this tick
	}
	bDead = Frame >= Frames;                                     // that was its last one
	return bShows;
}

// ------------------------------------------------------------------------------------------ what is shown

bool FSD2MatchView::Follows(const FSD2Fighter& Man)
{
	const bool bOutOfIt = Man.MatchRole == SD2Role::Beaten || Man.MatchRole == SD2Role::Out;
	const bool bHelperOnTheFloor = Man.Location == SD2Location::Ringside && (Man.ControlType == ESD2MatchRole::Manager || Man.ControlType == ESD2MatchRole::ComesLater);
	const bool bComputersReferee = Man.ControlType == ESD2MatchRole::Referee && !Man.bHuman;
	return (Man.Flags & SD2Flags::Solid) && !bOutOfIt && !bHelperOnTheFloor && !bComputersReferee && !Man.WaitsOnTheApron();
}

FSD2CameraSubject FSD2MatchView::SubjectOf(const FSD2Fighter& Man)
{
	const USD2StateMotions& Mo = SD2::Motions();
	FSD2CameraSubject S;
	S.Ground = Man.Base();
	S.bOutsideRing = Man.Location == SD2Location::Ringside;      // (the cell's roof is not outside)
	const FVector Hips = Man.RootWorld();
	S.Root = FIntVector(FMath::RoundToInt32(Hips.X), FMath::RoundToInt32(Hips.Y), FMath::RoundToInt32(Hips.Z));
	const int32 Motion = Man.Runner.Id;
	S.bPrizePoint = Man.MatchRules().bLadder && Mo.Ladder.Up.Has(Motion) && Motion != Mo.Ladder.SetsItUp && Motion != Mo.Ladder.ClimbsUp;
	return S;
}

void FSD2MatchView::Gather(TConstArrayView<const FSD2Fighter*> Men, TArray<FSD2CameraSubject>& Out)
{
	Solver.bIgnoreOutsideRing = Men.Num() > 0 && Men[0]->MatchRules().bOverTheTop;      // (whoever is outside is out)
	for (const FSD2Fighter* Man : Men)
	{
		if (Follows(*Man))
		{
			Out.Add(SubjectOf(*Man));
		}
	}
}

void FSD2MatchView::Reset(TConstArrayView<const FSD2Fighter*> Men)
{
	Solver.Reset();
	OrbitFrame = INDEX_NONE;
	ShownSource = Nobody;
	TArray<FSD2CameraSubject> Subjects;
	Gather(Men, Subjects);
	FSD2MatchCameraSolver First = Solver;
	First.Tick(Subjects);
	View = First.GetViewMatrix();
	bCut = true;
}

void FSD2MatchView::StartWinnerOrbit()
{
	OrbitFrame = 0;
	ShownSource = Nobody;                                        // a cut, not a blend from the match view
}

void FSD2MatchView::OnMotionStart(const FSD2Fighter* Mover, int32 Id, int32 Var, int32 Shot)
{
	auto Make = [&](int32 Sel)
	{
		FSD2MotionCamera& C = MotionCameras.AddDefaulted_GetRef();
		C.Serial = NextSerial++;
		C.Owner = Mover;
		C.Id = Id;
		C.Var = Var;
		C.Sel = Sel;
	};
	if (Shot >= 0)
	{
		if (bEntrances)
		{
			MotionCameras.Reset();                               // a new one destroys the old
		}
		Make(Shot);
	}
	if (!bEntrances && FSD2MotionLibrary::Get().Exists(Id, Var, 60))
	{
		Make(60);
	}
}

void FSD2MatchView::DropMotionCameras()
{
	MotionCameras.Reset();
	Source = ShownSource = Nobody;
}

void FSD2MatchView::TickMatchCamera(TConstArrayView<const FSD2Fighter*> Men)
{
	if (OrbitFrame >= 0)
	{
		// FUN_80021804: the parameters are set outright each frame (no follow, no easing)
		FSD2CameraVector P;
		const FSD2WinnerCamera& Rule = USD2CameraRules::Get().Winners;
		P.Rx = (int16)Rule.LooksDown;
		P.Ry = (int16)(OrbitFrame++ * Rule.Speed + Rule.From);
		P.Tz = (int16)Rule.Away;
		P.Ty = (int16)Rule.Down;
		Solver.SetState(P, P, 0);
		Source = WinnerOrbit;
	}
	else
	{
		TArray<FSD2CameraSubject> Subjects;
		Gather(Men, Subjects);
		Solver.Tick(Subjects);
		Source = MatchCamera;
	}
	View = Solver.GetViewMatrix();
}

void FSD2MatchView::TickMotionCameras()
{
	// (a camera is told by its serial: the same motion started again - an entrance whose last two parts are one clip - is a new shot, and a camera
	// keeps its identity when an older one in the list goes)
	bool bJumped = false;
	for (FSD2MotionCamera& C : MotionCameras)
	{
		if (C.Tick(bEntrances, View))
		{
			Source = C.Serial;
			bJumped = C.bJumped;
		}
	}
	MotionCameras.RemoveAll([](const FSD2MotionCamera& C) { return C.bDead; });
	bCut = Source != ShownSource || bJumped;
	ShownSource = Source;
}
