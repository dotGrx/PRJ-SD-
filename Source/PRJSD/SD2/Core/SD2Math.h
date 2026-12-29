// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"

/**
 *  PS1 GTE / fixed-point helpers ported 1:1 from SmackDown! 2.
 *  Angles are 12-bit (4096 = 360 deg), matrices are 4.12 fixed point.
 *  PS1 world space: +X right, +Y down, +Z forward; the ring mat sits at Y = -1200.
 */
namespace SD2
{
	/** One PS1 world unit in Unreal centimetres (1 unit = 1 mm) */
	constexpr double UnitToCm = 0.1;

	/** the game's clock: frames a second */
	constexpr double FrameRate = 30.0;

	/** PS1 world Y of the ring mat; mapped to Unreal Z = 0 */
	constexpr int32 MatY = -1200;

	/** GTE projection used by the match (SetGeomScreen 320 @0x80022D68, SetGeomOffset 160,112 @0x80022E88) */
	constexpr int32 ProjH = 320;
	constexpr int32 ScreenOffsetX = 160;
	constexpr int32 ScreenOffsetY = 112;

	/** Fixed-point rotation + translation, GTE layout (R row-major, T = TRX/TRY/TRZ) */
	struct FFixedMatrix
	{
		int32 R[3][3] = { { 4096, 0, 0 }, { 0, 4096, 0 }, { 0, 0, 4096 } };
		int32 T[3] = { 0, 0, 0 };
	};

	/** Game sin/cos lookup (table @0x800810EC) */
	void SinCos(int32 Angle, int32& OutSin, int32& OutCos);

	/** RotMatrix used by the camera (FUN_80023EA4): R = Rx * Ry * Rz, including its special cases and rounding */
	FFixedMatrix RotMatrixXYZ(int16 Rx, int16 Ry, int16 Rz);

	/** GTE RTPS (sf=1, lm=0) with the hardware UNR division. Returns screen X/Y and SZ3. */
	void RotTransPers(const FFixedMatrix& M, const FIntVector& V, int32& OutSx, int32& OutSy, int32& OutSz);

	/** PS1 world position -> Unreal world position */
	FVector PsxToWorld(const FVector& P);

	/** Unreal world position -> PS1 world position */
	FVector WorldToPsx(const FVector& W);

	/** PS1 direction -> Unreal direction (no offset, no scale) */
	FVector PsxDirToWorld(const FVector& D);

	/** a turn of something in the PS1's world -> the same turn in the imported meshes' frame (x, -z, -y) */
	FQuat PsxTurnToMesh(const FQuat& Q);
	/** how that frame stands in the world */
	constexpr double MeshYaw = 90.0;

	/** the game's square root (FUN_80066C38, SquareRoot0: a table of 192 values, up to 0.8 % off) */
	PRJSD_API int32 Sqrt(int32 V);
	/** the distance on the ground as the game measures it (FUN_80023594 / FUN_80024F9C) */
	PRJSD_API int32 Dist(int32 X0, int32 Z0, int32 X1, int32 Z1);
	/** and the distance in space (FUN_800236A8 and its kind) */
	PRJSD_API int32 Dist3(const FVector& A, const FVector& B);

	/** Ground-plane distance between two PS1 positions, exact (x / z; y is height) */
	inline double DistXZ(const FVector& A, const FVector& B)
	{
		return FMath::Sqrt(FMath::Square(A.X - B.X) + FMath::Square(A.Z - B.Z));
	}
}
