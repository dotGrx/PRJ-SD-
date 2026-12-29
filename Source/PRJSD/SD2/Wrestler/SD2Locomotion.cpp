// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Wrestler/SD2Locomotion.h"
#include "SD2/Core/SD2Math.h"

namespace
{
	const int16 AtanTable[1025] =
	{
#include "SD2/Core/SD2AtanTable.inl"
	};

	/** pad bits -> direction (DAT_80088D80), index = down|left<<1|up<<2|right<<3 */
	const int8 DirectionTable[16] = { -1, 0, 2, 1, 4, -1, 3, -1, 6, 7, -1, -1, 5, -1, -1, -1 };
}

int32 FSD2Locomotion::PadDirection(uint16 Held)
{
	int32 Index = (Held & SD2Pad::Down) ? 1 : 0;
	if (Held & SD2Pad::Up) Index |= 4;
	if (Held & SD2Pad::Left) Index |= 2;
	if (Held & SD2Pad::Right) Index |= 8;
	return DirectionTable[Index];
}

int16 FSD2Locomotion::TurnToward(int16 Current, int32 Target, int32 MaxStep)
{
	uint32 T = (uint32)(Target + 0x2000) & 0xFFF;
	uint32 C = (uint32)((uint16)Current + 0x2000) & 0xFFF;
	const int32 Diff = (int32)(T - C);
	if (Diff > 0x800)
	{
		C |= 0x1000;
	}
	else if (Diff < -0x800)
	{
		C |= 0xF000;
	}
	const int32 Delta = (int32)T - (int32)(int16)C;
	if (FMath::Abs(Delta) > MaxStep)
	{
		T = Delta < 0 ? (uint32)((int32)C - MaxStep) : (uint32)((int32)C + MaxStep);
	}
	return (int16)(((uint16)T + 0x2000) & 0xFFF);
}

int32 FSD2Locomotion::RAtan2(int32 Y, int32 X)
{
	const bool bNegX = X < 0;
	const bool bNegY = Y < 0;
	uint32 Ux = (uint32)(bNegX ? -X : X);
	uint32 Uy = (uint32)(bNegY ? -Y : Y);
	if (Ux == 0 && Uy == 0)
	{
		return 0;
	}

	int32 R;
	if ((int32)Uy < (int32)Ux)
	{
		const int32 I = (Uy & 0x7FE00000) == 0 ? (int32)(Uy << 10) / (int32)Ux : (int32)Uy / ((int32)Ux >> 10);
		R = AtanTable[I];
	}
	else
	{
		const int32 I = (Ux & 0x7FE00000) == 0 ? (int32)(Ux << 10) / (int32)Uy : (int32)Ux / ((int32)Uy >> 10);
		R = 0x400 - AtanTable[I];
	}
	if (bNegX) R = 0x800 - R;
	if (bNegY) R = -R;
	return R;
}

int16 FSD2Locomotion::AngleToward(int32 FromX, int32 FromZ, int32 ToX, int32 ToZ)
{
	return (int16)(-0x400 - RAtan2(ToZ - FromZ, ToX - FromX));
}
