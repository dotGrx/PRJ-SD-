// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Match/SD2MatchCameraSolver.h"
#include "SD2/Data/SD2CameraRules.h"

namespace
{
	/** C integer abs */
	int32 IAbs(int32 V) { return V < 0 ? -V : V; }
}

void FSD2MatchCameraSolver::Reset()
{
	const TArray<int32>& Start = USD2CameraRules::Get().Framing.Start;
	Current.Rx = (int16)SD2::Pick(Start, 0);
	Current.Ry = (int16)SD2::Pick(Start, 1);
	Current.Rz = (int16)SD2::Pick(Start, 2);
	Current.Tx = (int16)SD2::Pick(Start, 3);
	Current.Ty = (int16)SD2::Pick(Start, 4);
	Current.Tz = (int16)SD2::Pick(Start, 5);
	Target = Current;
	FrameCount = 0;
	bStarted = true;
}

void FSD2MatchCameraSolver::Tick(const TArray<FSD2CameraSubject>& Subjects)
{
	if (!bStarted)
	{
		Reset();
	}
	const FSD2CameraFraming& Rule = USD2CameraRules::Get().Framing;
	// gather the points to frame and the lateral average
	struct FPoint { int16 X, Y, Z; };
	TArray<FPoint, TInlineAllocator<4>> Points;
	int32 OutsideCount = 0;
	int32 SumX = 0;

	for (const FSD2CameraSubject& S : Subjects)
	{
		FPoint P { (int16)S.Root.X, (int16)S.Root.Y, (int16)S.Root.Z };
		if (FrameCount == 0)
		{
			P = { (int16)S.Ground.X, (int16)(S.Ground.Y - Rule.StartsAbove), (int16)S.Ground.Z };
		}
		Points.Add(P);
		if (S.bPrizePoint)
		{
			Points.Add({ 0, (int16)-Rule.Prize, 0 });                  // counted in the average's divisor, not in its sum
		}

		if (!bIgnoreOutsideRing && S.bOutsideRing)
		{
			const int16 Z = (int16)S.Ground.Z;
			const bool bHigh = Target.Rx == Rule.Outside;
			if (Z > (bHigh ? SD2::Pick(Rule.OutsideUntil, 0) : Rule.OutsideFrom) || Z < -(bHigh ? SD2::Pick(Rule.OutsideUntil, 1) : Rule.OutsideFrom))
			{
				++OutsideCount;
			}
		}

		SumX += (int16)S.Root.X;
	}

	if (Points.Num() == 0)
	{
		return;
	}

	const int32 AvgX = SumX / Points.Num();

	// start from the current target
	FSD2CameraVector V = Target;
	V.Ry = (int16)(-AvgX / FMath::Max(1, Rule.TurnPer));
	if (OutsideCount == 0)
	{
		V.Rx = Pitch;                                            // (0xE0 on stage 0x12, else 0x100)
	}
	else
	{
		V.Rx = (int16)Rule.Outside;
	}
	V.Ry = FMath::Clamp<int16>(V.Ry, (int16)-Rule.MostTurn, (int16)Rule.MostTurn);

	// iterative framing
	const TArray<int32>& Steps = FrameCount == 0 ? Rule.FirstSteps : Rule.Steps;
	const int32 Zoom = FrameCount == 0 ? Rule.FirstZoomSteps : Rule.ZoomSteps;
	const int32 CentreX = SD2::Pick(Rule.Centre, 0), CentreY = SD2::Pick(Rule.Centre, 1);
	// the game fits a 320-wide screen; wider screens extend either side of the same centre
	const int32 Wider = ScreenWidth - SD2::ScreenOffsetX * 2;
	for (const int32 Step : Steps)
	{
		SD2::FFixedMatrix M = SD2::RotMatrixXYZ(V.Rx, V.Ry, V.Rz);
		M.T[0] = V.Tx;
		M.T[1] = V.Ty;
		M.T[2] = V.Tz;

		int32 MinX = 10000, MaxX = -10000, MinY = 10000, MaxY = -10000;
		for (const FPoint& P : Points)
		{
			int32 Sx, Sy, Sz;
			SD2::RotTransPers(M, FIntVector(P.X, P.Y, P.Z), Sx, Sy, Sz);

			const int16 SzS = (int16)Sz;
			const int16 Radius = SzS < 0x140 ? 0x80 : (int16)(Rule.ManSize * SD2::ProjH / SzS);
			const int16 X = (int16)Sx;
			const int16 Y = (int16)Sy;

			MinX = FMath::Min(MinX, X - Radius);
			MinY = FMath::Min(MinY, Y - Radius);
			MaxX = FMath::Max(MaxX, X + Radius);
			MaxY = FMath::Max(MaxY, Y + Radius);
		}

		const int32 W = MaxX - MinX;
		const int32 H = MaxY - MinY;
		const int32 CenterX = MinX + W / 2;
		const int32 CenterY = MinY + H / 2;

		if (CenterX > CentreX + 1) V.Tx -= Step;
		if (CenterX < CentreX - 1) V.Tx += Step;
		if (CenterY > CentreY + 1) V.Ty -= Step;
		if (CenterY < CentreY - 1) V.Ty += Step;

		if (W < Wider + SD2::Pick(Rule.Most, 0) && H < SD2::Pick(Rule.Most, 1))
		{
			if (W < Wider + SD2::Pick(Rule.Least, 0) && H < SD2::Pick(Rule.Least, 1))
			{
				V.Tz += Step * -Zoom;
			}
		}
		else
		{
			V.Tz += Step * Zoom;
		}
	}

	// target update with dead zone
	Target.Ry = V.Ry;
	if (Current.Tx != Target.Tx || Current.Ty != Target.Ty || Current.Tz != Target.Tz)
	{
		Target = V;
	}

	const int32 Away = V.Tz - Target.Tz;
	if (IAbs(V.Tx - Target.Tx) >= SD2::Pick(Rule.Stays, 0) || IAbs(V.Ty - Target.Ty) >= SD2::Pick(Rule.Stays, 1)
		|| -Away >= SD2::Pick(Rule.Stays, 2) || Away >= SD2::Pick(Rule.Stays, 3))
	{
		Target = V;
	}

	// ease toward the target
	const int32 Eases = FMath::Max(1, Rule.Eases), TurnEases = FMath::Max(1, Rule.TurnEases);
	Current.Tx += (int16)((Target.Tx - Current.Tx) / Eases);
	Current.Ty += (int16)((Target.Ty - Current.Ty) / Eases);
	Current.Tz += (int16)((Target.Tz - Current.Tz) / Eases);
	if (IAbs(Target.Tx - Current.Tx) < Rule.NearEnough) Current.Tx = Target.Tx;
	if (IAbs(Target.Ty - Current.Ty) < Rule.NearEnough) Current.Ty = Target.Ty;
	if (IAbs(Target.Tz - Current.Tz) < Rule.NearEnough) Current.Tz = Target.Tz;
	Current.Rx += (int16)((Target.Rx - Current.Rx) / TurnEases);
	Current.Ry += (int16)((Target.Ry - Current.Ry) / TurnEases);

	// first frame snaps
	if (FrameCount < 1)
	{
		Target = V;
		Current = V;
		++FrameCount;
	}
}

SD2::FFixedMatrix FSD2MatchCameraSolver::GetViewMatrix() const
{
	SD2::FFixedMatrix M = SD2::RotMatrixXYZ(Current.Rx, Current.Ry, Current.Rz);
	M.T[0] = Current.Tx;
	M.T[1] = Current.Ty;
	M.T[2] = Current.Tz;
	return M;
}

FTransform FSD2MatchCameraSolver::ViewMatrixToWorld(const SD2::FFixedMatrix& View)
{
	// view = R * world + T  ->  camera position = -R^T T, axes = rows of R (x right, y down, z forward)
	double R[3][3];
	for (int32 r = 0; r < 3; ++r)
	{
		for (int32 c = 0; c < 3; ++c)
		{
			R[r][c] = View.R[r][c] / 4096.0;
		}
	}

	FVector CamPsx = FVector::ZeroVector;
	for (int32 c = 0; c < 3; ++c)
	{
		CamPsx[c] = -(R[0][c] * View.T[0] + R[1][c] * View.T[1] + R[2][c] * View.T[2]);
	}

	const FVector Forward = SD2::PsxDirToWorld(FVector(R[2][0], R[2][1], R[2][2])).GetSafeNormal();
	const FVector Up = -SD2::PsxDirToWorld(FVector(R[1][0], R[1][1], R[1][2])).GetSafeNormal();

	return FTransform(FRotationMatrix::MakeFromXZ(Forward, Up).ToQuat(), SD2::PsxToWorld(CamPsx));
}
