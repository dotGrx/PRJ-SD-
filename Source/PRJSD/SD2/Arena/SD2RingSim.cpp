// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Arena/SD2RingSim.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Arena/SD2ArenaData.h"
#include "SD2/Core/SD2Math.h"
#include "SD2/Core/SD2Rng.h"
#include "SD2/Data/SD2CrowdData.h"
#include "SD2/Data/SD2FightRules.h"
#include "SD2/Data/SD2GameData.h"

const FSD2RingPlaces& SD2::Places()
{
	static const FSD2RingPlaces Usual;
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	return Catalog ? Catalog->Places : Usual;
}

namespace
{
	/** half-sine: angle = (phase & 0xFF) * 8 covers 0..180 degrees; the sign comes from the amplitude flips */
	int32 HalfSin(uint16 Phase)
	{
		int32 S, C;
		SD2::SinCos((Phase & 0xFF) * 8, S, C);
		return S;
	}

	/** the skirt ripple table @0x80086AC0: a grey colour word (r = g = b) whose high half doubles as the bulge step */
	const int32 SkirtRipple[31] =
	{
		0x080808, 0x101010, 0x181818, 0x202020, 0x282828, 0x303030, 0x383838, 0x404040,
		0x383838, 0x303030, 0x282828, 0x202020, 0x181818, 0x101010, 0x080808, 0,
		(int32)0xFFF7F7F8, (int32)0xFFF7F7F8, (int32)0xFFEFEFF0, (int32)0xFFEFEFF0, (int32)0xFFE7E7E8, (int32)0xFFE7E7E8,
		(int32)0xFFDFDFE0, (int32)0xFFE7E7E8, (int32)0xFFE7E7E8, (int32)0xFFEFEFF0, (int32)0xFFEFEFF0, (int32)0xFFF7F7F8,
		(int32)0xFFF7F7F8, 0, 0,
	};

	int32 HalfCycle(uint16 Phase)
	{
		return (int16)Phase >> 8;
	}

	/** how it gives, from the arenas' catalog */
	const FSD2RingMovement& Movement()
	{
		static const FSD2RingMovement Usual;
		const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
		return Catalog ? Catalog->Movement : Usual;
	}
}

FSD2RingSim::FSD2RingSim()
{
	Rest();
}

void FSD2RingSim::Rest()
{
	// FUN_800393F4 -> FUN_80039730
	for (FRope& R : Ropes)
	{
		R = FRope();
	}
	for (FTurnbuckle& T : Turnbuckles)
	{
		T = FTurnbuckle();
	}
	BounceTicks = FlapTicks = MatOffset = 0;
}

int32 FSD2RingSim::Rand()
{
	const int32 R = FSD2Rng::Table[RandIndex & 0xFF];
	RandIndex = (RandIndex + 1) & 0xFF;
	return R;
}

void FSD2RingSim::CameraFlash(int32 Level)
{
	const USD2CrowdData* Crowd = USD2GameData::GetCrowd();
	if (Crowd && Crowd->Flashes.IsValidIndex(Level))
	{
		FlashLevel = Level;
		FlashTimer = Crowd->Flashes[Level].Frames;
	}
}

void FSD2RingSim::Tick()
{
	const FSD2RingMovement& Rule = Movement();
	// ---- ropes (FUN_80037A6C)
	for (FRope& R : Ropes)
	{
		for (int32 k = 0; k < 2; ++k)
		{
			R.bPushed[k] = false;
			FSlot& S = R.Slot[k];
			if (S.Count <= 0)
			{
				continue;
			}
			const int32 H = HalfSin(S.Phase);
			S.CurB = (S.AmpB * H) >> 16;
			S.CurA = (S.AmpA * H) >> 16;
			const uint16 Old = S.Phase;
			S.Phase = (uint16)(S.Phase + Rule.RopeSpeed - 3 + (Rand() & 7));
			if (HalfCycle(Old) != HalfCycle(S.Phase))
			{
				// half cycle done: flip, damp (more in the first five halves), mix 1/16 between the axes
				const int32 F = SD2::Pick(Rule.RopeKeeps, HalfCycle(S.Phase) > 5 ? 1 : 0);
				const int32 B = -(S.AmpB * F) >> 7;
				const int32 A = -(S.AmpA * F) >> 7;
				S.AmpB = FMath::Sign(B) * ((15 * FMath::Abs(B) + FMath::Abs(A)) / 16);
				S.AmpA = FMath::Sign(A) * ((15 * FMath::Abs(A) + FMath::Abs(B)) / 16);
				--S.Count;
			}
		}
		if (R.Slot[0].Count < 1 && R.Slot[1].Count > 0)
		{
			R.Slot[0] = R.Slot[1];
			R.Slot[1].Count = 0;
		}
	}

	// ---- turnbuckle pads (FUN_80037CBC)
	for (FTurnbuckle& T : Turnbuckles)
	{
		T.Cur = (T.Amp * HalfSin(T.Phase)) >> 16;
		const uint16 Old = T.Phase;
		T.Phase = (uint16)(T.Phase + Rule.TurnbuckleSpeed - 3 + (Rand() & 7));
		if (HalfCycle(Old) != HalfCycle(T.Phase))
		{
			T.Amp = (T.Amp * -Rule.TurnbuckleKeeps) >> 5;
			if (T.Count > 0 && --T.Count == 0)
			{
				T.Cur = 0;
				T.Amp = 0;
			}
		}
	}

	// ---- mat bounce (FUN_800397B8): 8-frame oscillation under a t^2 envelope
	MatOffset = 0;
	if (BounceTicks >= 0)
	{
		const int32 T = BounceTicks;
		int32 S, C;
		SD2::SinCos(((31 - T) * 0x200) & 0xFFF, S, C);
		MatOffset = (int16)((S * T * T / 900) >> 5);
	}

	// ---- apron skirt ripple: each row counter runs +2 per frame up to 29/30 and shows its table entry (colour word / 2
	// added to the row's 0x3C404040, hi16 x 2 = outward bulge)
	for (int32 r = 0; r < SkirtRows; ++r)
	{
		SkirtRowColour[r] = 0x40;
		SkirtRowBulge[r] = 0;
		if (SkirtRow[r] < 29)
		{
			SkirtRow[r] += 2;
			if (SkirtRow[r] >= 0)
			{
				const int32 Word = (int32)(0x3C404040u + (uint32)(SkirtRipple[SkirtRow[r]] / 2));
				SkirtRowColour[r] = Word & 0xFF;
				SkirtRowBulge[r] = (int32)(int16)(SkirtRipple[SkirtRow[r]] >> 16) * 2;
			}
		}
	}

	// ---- apron skirt flap: while the countdown runs (t = new value, down to -1) the first 8 column phases turn forward and
	// the last 8 back by 0x28 + 4 t
	if (FlapTicks >= 0)
	{
		const int32 T = --FlapTicks;
		for (int32 i = 0; i < 8; ++i)
		{
			SkirtPhase[i] = (SkirtPhase[i] + 0x28 + T * 4) & 0xFFF;
		}
		for (int32 i = 8; i < SkirtPhases; ++i)
		{
			SkirtPhase[i] = (SkirtPhase[i] + 0xFD8 - T * 4) & 0xFFF;
		}
	}
	--BounceTicks;
}

int32 FSD2RingSim::SkirtLight(int32 Side) const
{
	// FUN_800397B8: a flash frame brightens the side facing away from the flash yaw (side normal Ry(-yaw) . n, z < 0 ->
	// -z >> 7), plus the stage flicker >> 5; clamped to 0..32
	int32 L = 0;
	if (LightYaw != -1)
	{
		static const int32 NX[4] = { 0, -4096, 0, 4096 };
		static const int32 NZ[4] = { -4096, 0, 4096, 0 };
		int32 S, C;
		SD2::SinCos((-LightYaw) & 0xFFF, S, C);
		const int32 Z = (-S * NX[Side & 3] + C * NZ[Side & 3]) >> 12;
		if (Z < 0)
		{
			L = (-Z) >> 7;
		}
	}
	return FMath::Clamp(L + (Flicker >> 5), 0, 32);
}

void FSD2RingSim::SkirtVertex(int32 Side, int32 Column, int32 Row, int32& OutDZ, int32& OutDY, int32& OutColour) const
{
	Column = FMath::Clamp(Column, 0, SkirtColumns - 1);
	Row = FMath::Clamp(Row, 0, SkirtRows - 1);
	// column phase: the last column (x = +3200) reads past the table into the "/RING/0000" string (bytes "/R" = 0x522F)
	// (it stands still there; here it is a corner like the first one: it stays where it is, its light goes along)
	const bool bCorner = Column >= SkirtPhases && !SD2::HasOriginalFaults();
	const int32 Phase = Column < SkirtPhases ? SkirtPhase[Column] : bCorner ? SkirtPhase[SkirtPhases - 1] : 0x522F;
	int32 S, C;
	SD2::SinCos(Phase & 0xFFF, S, C);
	const bool bInner = Column >= 2 && Column <= 15;     // FUN_800397B8: strips 1..14 (their right edge, v = 2..15)
	OutDZ = 0;
	OutDY = 0;
	if (Row >= 1 && Column >= 1 && !bCorner)
	{
		OutDZ = (int32)(int16)(C >> 7) - (bInner ? SkirtRowBulge[Row] : 0);   // flap (+-32) and ripple bulge (outward = -z)
	}
	if (Row == 0 && bInner)
	{
		OutDY = MatOffset >> 2;                          // the top edge follows the mat rim
	}
	OutColour = SkirtRowColour[Row] + ((C + 0x1000) >> 8) + SkirtLight(Side);
}

void FSD2RingSim::Excite(int32 Side, int32 Rope, int32 Along, int32 A, int32 B)
{
	const int32 Seg = FMath::Clamp((Along + SD2::Places().Ropes) / SegmentLength, 1, 5);
	int32 NumSlots = 2;
	uint16 Phase = 0x80;
	if (B == 10000)
	{
		NumSlots = 1;
		B = 0;
		Phase = 0;
	}
	FRope& R = Ropes[(Side & 3) * NumRopes + FMath::Clamp(Rope, 0, NumRopes - 1)];
	if (R.bPushed[0] || R.bPushed[1])
	{
		return;                                          // first push of the frame wins
	}
	for (int32 k = 0; k < NumSlots; ++k)
	{
		FSlot& S = R.Slot[k];
		S.Index = Seg + k;
		S.CurB = B;
		S.CurA = A;
		S.AmpB = B << 4;
		S.AmpA = A << 4;
		S.Phase = Phase;
		S.Count = Movement().RopeSwings;
		R.bPushed[k] = true;
	}
	if (R.Slot[1].Index < R.Slot[0].Index && R.Slot[0].Count > 0 && R.Slot[1].Count > 0)
	{
		Swap(R.Slot[0], R.Slot[1]);
	}
}

void FSD2RingSim::ExciteTurnbuckle(int32 Corner, int32 Rope, int32 V)
{
	FTurnbuckle& T = Turnbuckles[(Corner & 3) * NumRopes + FMath::Clamp(Rope, 0, NumRopes - 1)];
	T.Count = Movement().RopeSwings;
	T.Phase = 0x80;
	T.Cur = V;
	T.Amp = V << 4;
}

void FSD2RingSim::MatImpact(int32 Power)
{
	const FSD2RingMovement& Rule = Movement();
	ImpactPower = Power;
	for (int32 r = 0; r < SkirtRows; ++r)
	{
		SkirtRow[r] = -1 - Rule.RippleDelay * r;                        // the ripple starts at the top row and runs down the skirt
	}
	BounceTicks = Rule.LongerPerStrength * Power + Rule.Bounces;
	FlapTicks = Rule.LongerPerStrength * Power + Rule.Flaps;
	if (Power >= Rule.PluckedFrom)
	{
		// FUN_80038890: every rope is plucked in the middle
		for (int32 s = 0; s < NumSides; ++s)
		{
			for (int32 r = 0; r < NumRopes; ++r)
			{
				Excite(s, r, 0, SD2::Pick(Rule.Plucked, Power - Rule.PluckedFrom), 10000);
			}
		}
	}
}

void FSD2RingSim::RopePoints(int32 Side, int32 Rope, FIntPoint Out[NumSegments + 1]) const
{
	// control points (vertex index, a, b): turnbuckle end, active slots, other turnbuckle end
	struct FCtrl { int32 I, A, B; };
	FCtrl Ctrl[4];
	int32 N = 0;
	const FRope& R = Ropes[Side * NumRopes + Rope];
	Ctrl[N++] = { 0, Turnbuckles[Side * NumRopes + Rope].Cur, 0 };
	for (int32 k = 0; k < 2; ++k)
	{
		const FSlot& S = R.Slot[k];
		if (S.Count > 0 && S.Index > Ctrl[N - 1].I && S.Index < NumSegments)
		{
			Ctrl[N++] = { S.Index, S.CurA, S.CurB };
		}
	}
	Ctrl[N++] = { NumSegments, Turnbuckles[((Side + 3) & 3) * NumRopes + Rope].Cur, 0 };

	int32 c = 0;
	for (int32 i = 0; i <= NumSegments; ++i)
	{
		while (c < N - 2 && i > Ctrl[c + 1].I)
		{
			++c;
		}
		const FCtrl& L = Ctrl[c];
		const FCtrl& H = Ctrl[c + 1];
		const int32 Span = FMath::Max(1, H.I - L.I);
		const int32 T = ((i - L.I) << 12) / Span;
		Out[i] = FIntPoint(L.A + (((H.A - L.A) * T) >> 12), L.B + (((H.B - L.B) * T) >> 12));
	}
}

int32 FSD2RingSim::NearestSide(int32 X, int32 Z)
{
	// FUN_80038D04 (on the 45 degree line, a corner's clamp, the x side)
	if (FMath::Abs(X) < FMath::Abs(Z))
	{
		return Z > 0 ? 2 : 0;
	}
	return X > 0 ? 3 : 1;
}

void FSD2RingSim::ToSideFrame(int32 Side, int32 X, int32 Z, int32& OutX, int32& OutZ)
{
	// FUN_8003ABDC: quarter turns by swapping (the sine table is one short of 4096 at 0x800 and 0xC00)
	switch (Side & 3)
	{
	case 0: OutX = X; OutZ = Z; break;
	case 1: OutX = -Z; OutZ = X; break;
	case 2: OutX = -X; OutZ = -Z; break;
	default: OutX = Z; OutZ = -X; break;
	}
}
