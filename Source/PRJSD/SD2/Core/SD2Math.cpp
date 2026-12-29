// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Core/SD2Math.h"

namespace
{
	const int16 TrigTable[4096][2] =
	{
#include "SD2/Core/SD2TrigTable.inl"
	};

	const int16 SqrtTable[192] =                                 // 0x80088E70
	{
#include "SD2/Core/SD2SqrtTable.inl"
	};

	/** GTE reciprocal table (psx-spx "unr_table") */
	struct FUnrTable
	{
		uint8 V[257];
		FUnrTable()
		{
			for (int32 i = 0; i < 257; ++i)
			{
				V[i] = (uint8)FMath::Max(0, (0x40000 / (i + 0x100) + 1) / 2 - 0x101);
			}
		}
	};

	const FUnrTable& Unr()
	{
		static FUnrTable Table;
		return Table;
	}

	/** GTE perspective divide: (H * 0x10000 / SZ) with the hardware Newton-Raphson rounding */
	uint32 GteDivide(uint32 Numerator, uint32 Denominator)
	{
		if (Numerator >= Denominator * 2)
		{
			return 0x1FFFF;
		}

		int32 Shift = 0;
		while (((Denominator << Shift) & 0x8000) == 0 && Shift < 16)
		{
			++Shift;
		}

		const int64 N = (int64)Numerator << Shift;
		int64 D = (int64)Denominator << Shift;
		const int64 U = (int64)Unr().V[(D - 0x7FC0) >> 7] + 0x101;
		D = (0x2000080 - D * U) >> 8;
		D = (0x0000080 + D * U) >> 8;
		return (uint32)FMath::Min<int64>(0x1FFFF, (N * D + 0x8000) >> 16);
	}
}

void SD2::SinCos(int32 Angle, int32& OutSin, int32& OutCos)
{
	const int16* E = TrigTable[(Angle + 0x4000) & 0xFFF];
	OutSin = E[0];
	OutCos = E[1];
}

SD2::FFixedMatrix SD2::RotMatrixXYZ(int16 Rx, int16 Ry, int16 Rz)
{
	FFixedMatrix M;

	// FUN_80023EA4 short-cuts (identity, X only, X+Y) keep the game's exact rounding
	if (Rx == 0 && Ry == 0 && Rz == 0)
	{
		return M;
	}

	int32 Sx, Cx, Sy, Cy, Sz, Cz;
	SinCos(Rx, Sx, Cx);
	SinCos(Ry, Sy, Cy);
	SinCos(Rz, Sz, Cz);

	if (Rx != 0 && Ry == 0 && Rz == 0)
	{
		M.R[1][1] = Cx; M.R[1][2] = -Sx;
		M.R[2][1] = Sx; M.R[2][2] = Cx;
		return M;
	}

	if (Rx != 0 && Ry != 0 && Rz == 0)
	{
		const int32 NegSy = -Sy;
		M.R[0][0] = Cy;                        M.R[0][1] = 0;   M.R[0][2] = Sy;
		M.R[1][0] = -((NegSy * Sx) >> 12);     M.R[1][1] = Cx;  M.R[1][2] = (-(Cy * Sx)) >> 12;
		M.R[2][0] = (NegSy * Cx) >> 12;        M.R[2][1] = Sx;  M.R[2][2] = (Cy * Cx) >> 12;
		return M;
	}

	// general case, same multiply/shift order as the MIPS code
	const int32 A3 = (Sz * -Sy) >> 12;
	const int32 V0 = (Cz * -Sy) >> 12;
	M.R[0][0] = (Cz * Cy) >> 12;
	M.R[0][1] = (-(Sz * Cy)) >> 12;
	M.R[0][2] = Sy;
	M.R[1][0] = ((Sz * Cx) >> 12) - ((V0 * Sx) >> 12);
	M.R[1][1] = ((Cz * Cx) >> 12) + ((A3 * Sx) >> 12);
	M.R[1][2] = (-(Cy * Sx)) >> 12;
	M.R[2][0] = ((Sz * Sx) >> 12) + ((V0 * Cx) >> 12);
	M.R[2][1] = ((Cz * Sx) >> 12) - ((A3 * Cx) >> 12);
	M.R[2][2] = (Cy * Cx) >> 12;
	return M;
}

void SD2::RotTransPers(const FFixedMatrix& M, const FIntVector& V, int32& OutSx, int32& OutSy, int32& OutSz)
{
	int64 Mac[3];
	const int32 Vin[3] = { V.X, V.Y, V.Z };
	for (int32 Row = 0; Row < 3; ++Row)
	{
		Mac[Row] = (((int64)M.T[Row] << 12) + (int64)M.R[Row][0] * Vin[0] + (int64)M.R[Row][1] * Vin[1] + (int64)M.R[Row][2] * Vin[2]) >> 12;
	}

	const int64 Ir1 = FMath::Clamp<int64>(Mac[0], -0x8000, 0x7FFF);
	const int64 Ir2 = FMath::Clamp<int64>(Mac[1], -0x8000, 0x7FFF);
	const uint32 Sz3 = (uint32)FMath::Clamp<int64>(Mac[2], 0, 0xFFFF);

	const int64 Div = GteDivide(ProjH, Sz3);
	OutSx = (int32)FMath::Clamp<int64>(((int64)ScreenOffsetX * 0x10000 + Ir1 * Div) >> 16, -0x400, 0x3FF);
	OutSy = (int32)FMath::Clamp<int64>(((int64)ScreenOffsetY * 0x10000 + Ir2 * Div) >> 16, -0x400, 0x3FF);
	OutSz = (int32)Sz3;
}

FVector SD2::PsxToWorld(const FVector& P)
{
	return FVector(P.Z, P.X, -(P.Y - MatY)) * UnitToCm;
}

FVector SD2::WorldToPsx(const FVector& W)
{
	return FVector(W.Y / UnitToCm, -(W.Z / UnitToCm) + MatY, W.X / UnitToCm);
}

FVector SD2::PsxDirToWorld(const FVector& D)
{
	return FVector(D.Z, D.X, -D.Y);
}

FQuat SD2::PsxTurnToMesh(const FQuat& Q)
{
	const FMatrix R = FQuatRotationMatrix(Q);                     // rows = images of the PS1 axes
	const int32 Map[3] = { 0, 2, 1 };
	const double Sign[3] = { 1.0, -1.0, -1.0 };
	FMatrix M = FMatrix::Identity;
	for (int32 r = 0; r < 3; ++r)
	{
		for (int32 c = 0; c < 3; ++c)
		{
			M.M[c][r] = Sign[r] * Sign[c] * R.M[Map[c]][Map[r]];
		}
	}
	return FQuat(M).GetNormalized();
}

int32 SD2::Sqrt(int32 V)
{
	// FUN_80066C38: GTE LZCS, even shift into 0x40..0xFF, table 0x80088E70
	if (V == 0)
	{
		return 0;
	}
	int32 Lz = 0;
	const uint32 U = V < 0 ? ~(uint32)V : (uint32)V;
	while (Lz < 32 && !(U & (0x80000000u >> Lz)))
	{
		++Lz;
	}
	if (Lz == 32)
	{
		return 0;
	}
	Lz &= ~1;
	int32 N = (Lz - 24 < 0) ? (V >> (24 - Lz)) : (V << (Lz - 24));
	N = FMath::Clamp(N, 0x40, 0xFF);
	return (int32)(((uint32)(int32)SqrtTable[N - 0x40] << ((31 - Lz) >> 1)) >> 12);
}

int32 SD2::Dist(int32 X0, int32 Z0, int32 X1, int32 Z1)
{
	const int32 DX = X0 - X1, DZ = Z0 - Z1;
	return Sqrt(DX * DX + DZ * DZ);                                  // FUN_80024F9C
}

int32 SD2::Dist3(const FVector& A, const FVector& B)
{
	const int32 DX = FMath::FloorToInt32(A.X) - FMath::FloorToInt32(B.X), DY = FMath::FloorToInt32(A.Y) - FMath::FloorToInt32(B.Y),
		DZ = FMath::FloorToInt32(A.Z) - FMath::FloorToInt32(B.Z);
	return Sqrt(DX * DX + DY * DY + DZ * DZ);
}
