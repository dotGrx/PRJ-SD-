// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Entrance/SD2EntranceLights.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Data/SD2CrowdData.h"
#include "SD2/Data/SD2EntranceData.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "SD2/Core/SD2Math.h"
#include "SD2/Core/SD2Rng.h"

void FSD2EntranceLights::SetDefault(int32 OutKey[3], int32 OutAmbient[3]) const
{
	// the table at 0x800A1224
	const FColor Lamp = Data ? Data->LampColour : FColor::Black, Around = Data ? Data->AmbientColour : FColor::Black;
	OutKey[0] = Lamp.R << 4;
	OutKey[1] = Lamp.G << 4;
	OutKey[2] = Lamp.B << 4;
	OutAmbient[0] = Around.R;
	OutAmbient[1] = Around.G;
	OutAmbient[2] = Around.B;
}

void FSD2EntranceLights::Begin(const USD2EntranceLibrary* Library, int32 ScriptNumber)
{
	// every team start resets the block to the default table (tick 0 always renders with it)
	Data = Library;
	Script = Data ? Data->FindLightScript(ScriptNumber) : nullptr;
	SetDefault(Key, Ambient);
	KeyLerp = FLerp();
	AmbientLerp = FLerp();
	Tick0 = 0;
	Registered.Reset();
	Shown.Reset();
	Lit.Reset();
	bFlash = false;
	FlashTimer = 0;
	PendingFlashAngle = -1;
	PendingTile = -1;
	TileGrey = -1;
	Emitters.Reset();
}

void FSD2EntranceLights::StartEmitters(int32 Id)
{
	for (int32 Sel = 10; Sel < 12; ++Sel)
	{
		if (FSD2MotionLibrary::Get().Exists(Id, 0, Sel))
		{
			Emitters.AddDefaulted_GetRef().Start(Id, 0, Sel, 0);
		}
	}
}

void FSD2EntranceLights::LerpStep(FLerp& L, int32 Out[3])
{
	// at tick f + k: s + ((e - s) * ((k << 12) / n) >> 12); e at f + n
	if (!L.bActive)
	{
		return;
	}
	++L.K;
	if (L.K >= L.N)
	{
		for (int32 c = 0; c < 3; ++c) Out[c] = L.E[c];
		L.bActive = false;
		return;
	}
	const int32 T = (L.K << 12) / L.N;
	for (int32 c = 0; c < 3; ++c)
	{
		Out[c] = L.S[c] + (((L.E[c] - L.S[c]) * T) >> 12);
	}
}

void FSD2EntranceLights::OnFlashEvent(int32 Level)
{
	const USD2CrowdData* Crowd = USD2GameData::GetCrowd();
	if (Crowd && Crowd->Flashes.IsValidIndex(Level))
	{
		FlashLevel = Level;
		FlashTimer = Crowd->Flashes[Level].Frames;
	}
}

void FSD2EntranceLights::OnFadeEvent(bool bToBlack, int32 N)
{
	// 1B / 1C: keys and ambient to black / to the default table over n ticks (the fill untouched)
	KeyLerp.bActive = AmbientLerp.bActive = true;
	KeyLerp.N = AmbientLerp.N = FMath::Max(1, N);
	KeyLerp.K = AmbientLerp.K = 0;
	for (int32 c = 0; c < 3; ++c)
	{
		KeyLerp.S[c] = Key[c];
		AmbientLerp.S[c] = Ambient[c];
		KeyLerp.E[c] = AmbientLerp.E[c] = 0;
	}
	if (!bToBlack)
	{
		SetDefault(KeyLerp.E, AmbientLerp.E);
	}
}

bool FSD2EntranceLights::HandleMotionEvents(const uint8* R, int32 L)
{
	// the emitter's events: 13 c1 c2 n (RGB555 -> RGB555 over n ticks) registers a light at the emitter
	int32 P = 0;
	while (P < L)
	{
		const uint8 Op = R[P];
		if (Op == 0x13 && P + 6 <= L)
		{
			const int32 A = R[P + 1] | (R[P + 2] << 8), B = R[P + 3] | (R[P + 4] << 8);
			const int32 N = FMath::Max(1, (int32)R[P + 5]);
			if (Registered.Num() < 11)
			{
				FRegistered Reg;
				Reg.Pos = EmitterPos;
				Reg.N = N;
				for (int32 c = 0; c < 3; ++c)
				{
					Reg.C1[c] = ((A >> (5 * c)) & 0x1F) << 3;
					Reg.C2[c] = ((B >> (5 * c)) & 0x1F) << 3;
					Reg.Step[c] = N > 1 ? (Reg.C2[c] - Reg.C1[c]) / (N - 1) : 0;
				}
				Registered.Add(Reg);
			}
			P += 6;
			continue;
		}
		// lengths of the other records an emitter track may carry (entrance event table)
		switch (Op)
		{
		case 0x14: case 0x15: P += 4; break;
		case 0x06: case 0x1B: case 0x1C: case 0x26: case 0x50: case 0x51: case 0x5C: case 0xB0: case 0x5A: case 0x01: case 0x30: P += 2; break;
		case 0x02: case 0x03: case 0x0A: case 0x31: case 0x53: P += 3; break;
		case 0x32: P += 4; break;
		case 0x33: P += 5; break;
		case 0x52: P += 6; break;
		case 0x4F: P += 8; break;
		default: P += 1; break;
		}
	}
	return true;
}

void FSD2EntranceLights::Tick(const FSD2Fighter& Member0)
{
	// ---- what shows this tick: the lights registered and the flash rolled on the last tick
	Lit = Shown;
	bFlash = PendingFlashAngle >= 0;
	if (bFlash)
	{
		// a white light (0x800) from (-2 sin a, e, -2 cos a) for one tick
		const int32 A = PendingFlashAngle;
		int32 S, C;
		SD2::SinCos(A, S, C);
		const int32 E = ((A & 0x3F) - 0x20) * 10 - 0x708;
		FlashDir = FVector(-2 * S, E, -2 * C);
	}
	TileGrey = PendingTile >= 0 ? (PendingTile & 0x1F) << 3 : -1;
	PendingTile = -1;
	PendingFlashAngle = -1;

	// ---- the light script (its own track: frame = entrance tick)
	LerpStep(KeyLerp, Key);
	LerpStep(AmbientLerp, Ambient);
	for (const FSD2LightCue& Cue : Script ? Script->Cues : TArray<FSD2LightCue>())
	{
		if (Cue.Frame != Tick0)
		{
			continue;
		}
		FLerp& Lerp = Cue.bAmbient ? AmbientLerp : KeyLerp;
		const int32* Cur = Cue.bAmbient ? Ambient : Key;
		const int32 Rgb[3] = { Cue.Colour.R, Cue.Colour.G, Cue.Colour.B };
		Lerp.bActive = true;
		Lerp.N = FMath::Max(1, Cue.Frames);
		Lerp.K = 0;
		for (int32 c = 0; c < 3; ++c)
		{
			Lerp.S[c] = Cur[c];
			Lerp.E[c] = Cue.bAmbient ? Rgb[c] : Rgb[c] << 4;
		}
	}
	++Tick0;

	// ---- the emitters: member 0's anchor x their track's root; their 13 events register new lights (shown from next tick)
	for (int32 i = 0; i < Emitters.Num(); ++i)
	{
		int32 S, C;
		SD2::SinCos(Member0.Loco.Facing, S, C);
		auto Place = [&]
		{
			const FIntVector& R = Emitters[i].Pose.Root;
			EmitterPos = FVector(Member0.Loco.X + ((C * R.X + S * R.Z) >> 12), Member0.AnchorY + R.Y, Member0.Loco.Z + ((-S * R.X + C * R.Z) >> 12));
		};
		const bool bFirst = Emitters[i].Frame <= 0;
		const int32 Had = Registered.Num();
		Place();
		Emitters[i].Tick(this);
		if (bFirst && !SD2::HasOriginalFaults())
		{
			Place();                                             // (SD2 lights the first one before the emitter is anywhere)
			for (int32 k = Had; k < Registered.Num(); ++k)
			{
				Registered[k].Pos = EmitterPos;
			}
		}
	}
	Emitters.RemoveAll([](const FSD2MotionRunner& E) { return E.IsPastEnd(); });

	// ---- the registry: each light lives max(n, 1) ticks, c1 + j * step, then c2 on its last tick
	Shown.Reset();
	for (int32 i = Registered.Num() - 1; i >= 0; --i)
	{
		FRegistered& Reg = Registered[i];
		FPoint Pt;
		Pt.Pos = Reg.Pos;
		for (int32 c = 0; c < 3; ++c)
		{
			Pt.Rgb[c] = Reg.J >= Reg.N - 1 ? Reg.C2[c] : Reg.C1[c] + Reg.J * Reg.Step[c];
		}
		Shown.Insert(Pt, 0);
		if (++Reg.J >= Reg.N)
		{
			Registered.RemoveAt(i);
		}
	}

	// ---- the flash object (FUN_800B4BB8): a hit lights the next tick
	const USD2CrowdData* Crowd = USD2GameData::GetCrowd();
	if (FlashTimer > 0 && Crowd && Crowd->Flashes.IsValidIndex(FlashLevel))
	{
		const FSD2FlashStrength& Strength = Crowd->Flashes[FlashLevel];
		const bool bLast = --FlashTimer <= Crowd->LastFrames;
		const int32 Div = FMath::Max(1, bLast ? Strength.LastLightOneIn : Strength.LightOneIn);
		if (Rng.Next() % Div == 0)
		{
			PendingFlashAngle = Rng.Next() << 4;
		}
		Rng.Index += 4 * (bLast ? Strength.LastStars : Strength.Stars);          // (the numbers of the stars, which only the match has)
	}
}
