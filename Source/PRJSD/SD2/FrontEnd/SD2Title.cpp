// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2Title.h"
#include "SD2/Core/SD2Math.h"
#include "SD2/Core/SD2Rng.h"

namespace
{
	/** the GTE's perspective divide (UNR table + Newton-Raphson, as the hardware does it) */
	uint32 GteDivide(uint32 N, uint32 D)
	{
		static uint8 Unr[257];
		static bool bInit = false;
		if (!bInit)
		{
			for (int32 i = 0; i < 257; ++i)
			{
				Unr[i] = uint8(FMath::Max(0, (0x40000 / (i + 0x100) + 1) / 2 - 0x101));
			}
			bInit = true;
		}
		if (D == 0 || N >= D * 2)
		{
			return 0x1FFFF;
		}
		int32 Shift = 0;
		while (((D << Shift) & 0x8000) == 0)
		{
			++Shift;
		}
		const uint64 N2 = uint64(N) << Shift;
		const uint32 D2 = D << Shift;
		const uint32 U = uint32(Unr[(D2 - 0x7FC0) >> 7]) + 0x101;
		uint32 D3 = uint32((0x2000080 - uint64(D2) * U) >> 8);
		D3 = uint32((0x0000080 + uint64(D3) * U) >> 8);
		return uint32(FMath::Min<uint64>(0x1FFFF, (N2 * D3 + 0x8000) >> 16));
	}
}

using namespace SD2Menu;

uint32 FSD2TitleScreen::Scale(uint32 Base, int32 V)
{
	// FUN_800a7288: every channel x v >> 12, the top byte (semi-transparency) kept
	const uint32 R = ((Base & 0xFF) * uint32(V)) >> 12 & 0xFF;
	const uint32 G = (((Base >> 8) & 0xFF) * uint32(V)) >> 4 & 0xFF00;
	const uint32 B = (((Base >> 16) & 0xFF) * uint32(V)) >> 12 & 0xFF;
	return R | G | (B << 16) | (Base & 0xFF000000);
}

void FSD2TitleScreen::Begin(const FSD2TitleLook& InLook)
{
	Look = &InLook;
	Parts.Reset();
	LogoGlows.Reset();
	Planes.Reset();
	// FUN_800a5c04: the picture, the parts of the logo each with its glow a step behind it, PRESS START and its glow
	for (const FSD2MenuPictureLook& P : Look->Background)
	{
		Parts.Add({ P, 0, true });
	}
	auto Add = [this](const FSD2TitlePart& Part)
	{
		for (const bool bGlow : { false, true })
		{
			FPart& P = Parts.AddDefaulted_GetRef();
			P.Where.Picture = bGlow ? Part.Glow : Part.Picture;
			const FIntPoint Size = SizeOf(P.Where.Picture);
			P.Where.Place = Part.Middle - FIntPoint(Size.X >> 1, Size.Y >> 1);
			P.Where.Depth = Look->LogoDepth + (bGlow ? 1 : 0);
			P.Colour = Full | (bGlow ? Semi : 0u);
		}
		return Parts.Num() - 1;
	};
	for (const FSD2TitlePart& Part : Look->Logo)
	{
		LogoGlows.Add(Add(Part));
	}
	PressGlow = Add(Look->PressStart);
	for (const FSD2TitlePlane& P : Look->Planes)
	{
		Planes.Add({ P.Place, P.Shape });
	}
	BgColour = Word(Look->FirstColour);
	bCycler = false;
	CycleT = 0;
	CycleIdx = 1;
	Sway = 0xC00;
	RndIdx = 0;
	LogoPulse = PressPulse = 0x80;
	MainFrames = 0;
	StartFades(true);
	Phase = EPhase::Intro;
	Result = EResult::None;
	PhaseFrame = 0;
}

void FSD2TitleScreen::StartFades(bool bIn)
{
	// FUN_800a6124: a fade object (FUN_800a7628) per logo part and glow, PRESS START and its glow, then the picture's colour,
	// from the colour they have now or to it
	Fades.Reset();
	for (int32 i = 0; i < Parts.Num(); ++i)
	{
		if (!Parts[i].bBackground)
		{
			Fades.Add({ i, Parts[i].Colour, bIn, 0 });
		}
	}
	Fades.Add({ -1, BgColour, bIn, 0 });
}

void FSD2TitleScreen::UpdateObjects()
{
	// FUN_800a31d0: priority 4 the colour cycle, 5 the planes, 6 the fades, 7 the sprites (nothing) and the sway
	const int32 NumColours = Look->Colours.Num();
	if (bCycler && NumColours > 0)
	{
		// FUN_800a68b4: a linear blend from the colour before
		const uint32 To = Word(Look->Colours[CycleIdx % NumColours]);
		if (CycleT >= Look->ColourFrames)
		{
			BgColour = To;
			CycleIdx = (CycleIdx + 1) % NumColours;
			CycleT = 0;
		}
		else
		{
			const uint32 From = Word(Look->Colours[(CycleIdx + NumColours - 1) % NumColours]);
			BgColour = 0;
			for (int32 c = 0; c < 24; c += 8)
			{
				const int32 A = int32((From >> c) & 0xFF), B = int32((To >> c) & 0xFF);
				BgColour |= uint32((A + (((B - A) * CycleT * 0x100 / Look->ColourFrames) >> 8)) & 0xFF) << c;
			}
			++CycleT;
		}
	}
	for (FPlane& P : Planes)
	{
		// 0x800A69D4: towards the camera; past the end back to the start at a new random place (table 0x800DB1FC)
		P.Place.Z += Look->PlaneSpeed;
		if (P.Place.Z > Look->TunnelEnd && Look->Shapes.IsValidIndex(P.Shape))
		{
			P.Place.Z -= Look->TunnelLength;
			const int32 R = int32(FSD2Rng::Table[RndIdx++]) - 0x80;
			const FIntPoint Scatter = Look->Shapes[P.Shape].Scatter;
			P.Place.X = Scatter.X != 0 ? R * Scatter.X : P.Place.X;
			P.Place.Y = Scatter.Y != 0 ? R * Scatter.Y : P.Place.Y;
		}
	}
	for (int32 i = Fades.Num() - 1; i >= 0; --i)
	{
		FFade& F = Fades[i];
		const bool bDone = F.T >= Look->FadeFrames;
		const int32 From = F.bIn ? 0 : 0x1000, To = F.bIn ? 0x1000 : 0;
		const uint32 C = Scale(F.Base, bDone ? To : From + (((To - From) * F.T * 0x100 / Look->FadeFrames) >> 8));
		++F.T;
		(Parts.IsValidIndex(F.Part) ? Parts[F.Part].Colour : BgColour) = C;
		if (bDone)
		{
			Fades.RemoveAt(i);
		}
	}
	// FUN_800a7044: the middle of the tunnel goes round the middle of the screen
	Sway = (Sway + Look->SwaySpeed) & 0xFFF;
	int32 S = 0, C = 0;
	SD2::SinCos(Sway, S, C);
	Middle = FIntPoint((C * Look->Sway >> 12) + ScreenWidth / 2, (S * Look->Sway >> 12) + ScreenHeight / 2);
}

int32 FSD2TitleScreen::Project(const FIntVector& V, int32& OutX, int32& OutY) const
{
	// RTPS with the title matrix: only the height is scaled
	const int32 Y = (FMath::RoundToInt32(Look->HeightScale * 4096.0f) * V.Y) >> 12;
	const int32 Z = FMath::Clamp(V.Z + Look->EyeDistance, 0, 0xFFFF);
	const int32 Div = int32(GteDivide(uint32(Look->ScreenDistance), uint32(Z)));
	OutX = FMath::Clamp(int32((int64(Middle.X) * 0x10000 + int64(V.X) * Div) >> 16), -0x400, 0x3FF);
	OutY = FMath::Clamp(int32((int64(Middle.Y) * 0x10000 + int64(Y) * Div) >> 16), -0x400, 0x3FF);
	return Z;
}

void FSD2TitleScreen::Draw(FSD2MenuCanvas& C) const
{
	// the draw list in creation order: the picture, the logo and its glows, PRESS START and its glow, the planes
	for (const FPart& P : Parts)
	{
		C.Sprite(P.Where, P.bBackground ? BgColour : P.Colour);
	}
	const FIntPoint Texels = SizeOf(Look->PlanePicture);
	const int32 Half = Texels.X >> 1, V1 = Texels.Y - 1;
	for (const FPlane& P : Planes)
	{
		// FUN_800a6a88: the 4 corners, projected; drawn in two halves (the texture split at its middle), additive, in the
		// picture's colour, faded far away
		const TArray<FIntVector>* Corners = Look->Shapes.IsValidIndex(P.Shape) ? &Look->Shapes[P.Shape].Corners : nullptr;
		if (!Corners || Corners->Num() < 4)
		{
			continue;
		}
		int32 X[4], Y[4], SumZ = 0;
		for (int32 k = 0; k < 4; ++k)
		{
			SumZ += Project((*Corners)[k] + P.Place, X[k], Y[k]);
		}
		const bool bAnyX0 = X[0] >= 0 || X[1] >= 0 || X[2] >= 0 || X[3] >= 0;
		const bool bAnyY0 = Y[0] >= 0 || Y[1] >= 0 || Y[2] >= 0 || Y[3] >= 0;
		const bool bAnyX1 = X[0] <= ScreenWidth || X[1] <= ScreenWidth || X[2] <= ScreenWidth || X[3] <= ScreenWidth;
		const bool bAnyY1 = Y[0] <= ScreenHeight || Y[1] <= ScreenHeight || Y[2] <= ScreenHeight || Y[3] <= ScreenHeight;
		if (!(bAnyX0 && bAnyY0 && bAnyX1 && bAnyY1 && (SumZ >> 6) > 0))
		{
			continue;
		}
		uint32 Colour = BgColour;
		if (P.Place.Z > Look->FadeFrom)
		{
			const uint32 K = uint32(FMath::Max(0, Look->FadeTo - P.Place.Z)), Of = uint32(FMath::Max(1, Look->FadeTo - Look->FadeFrom));
			Colour = ((Colour & 0xFF) * K / Of) | (((Colour >> 8) & 0xFF) * K / Of) << 8 | (((Colour >> 16) & 0xFF) * K / Of) << 16;
		}
		Colour |= Semi;
		const int32 MX0 = (X[0] + X[1]) >> 1, MY0 = (Y[0] + Y[1]) >> 1, MX1 = (X[2] + X[3]) >> 1, MY1 = (Y[2] + Y[3]) >> 1;
		const int32 A[8] = { X[0], Y[0], MX0, MY0, X[2], Y[2], MX1, MY1 };
		const int32 UA[8] = { 0, 0, Half - 1, 0, 0, V1, Half - 1, V1 };
		const int32 B[8] = { MX0, MY0, X[1], Y[1], MX1, MY1, X[3], Y[3] };
		const int32 UB[8] = { Half, 0, Half + Half - 1, 0, Half, V1, Half + Half - 1, V1 };
		auto TooBig = [](const int32 (&P8)[8])
		{
			const int32 MinX = FMath::Min(FMath::Min(P8[0], P8[2]), FMath::Min(P8[4], P8[6])), MaxX = FMath::Max(FMath::Max(P8[0], P8[2]), FMath::Max(P8[4], P8[6]));
			const int32 MinY = FMath::Min(FMath::Min(P8[1], P8[3]), FMath::Min(P8[5], P8[7])), MaxY = FMath::Max(FMath::Max(P8[1], P8[3]), FMath::Max(P8[5], P8[7]));
			return MaxX - MinX >= 0x400 || MaxY - MinY >= 0x200;          // the GPU drops such polygons
		};
		if (!TooBig(A)) C.Poly(Look->PlanePicture, A, UA, Colour, Look->PlaneDepth);
		if (!TooBig(B)) C.Poly(Look->PlanePicture, B, UB, Colour, Look->PlaneDepth);
	}
}

void FSD2TitleScreen::Tick(uint16 Held, FSD2MenuCanvas& C)
{
	if (Phase == EPhase::Finished || !Look)
	{
		return;
	}
	const uint16 Edge = Held & ~PrevHeld;
	PrevHeld = Held;
	// FUN_800a1898: the plane respawn index also moves by the vblank count every frame
	++VBlank;
	RndIdx = uint8(RndIdx + uint8(VBlank));
	switch (Phase)
	{
	case EPhase::Intro:
		UpdateObjects();
		Draw(C);
		if (++PhaseFrame >= Look->InFrames)
		{
			// the colour cycle starts (FUN_800a686c)
			bCycler = true;
			CycleT = 0;
			CycleIdx = 1;
			Phase = EPhase::Main;
			PhaseFrame = 0;
		}
		break;
	case EPhase::Main:
		if (Edge & 0x800)
		{
			Result = EResult::Start;
		}
		if (++MainFrames > Look->WaitFrames && Result == EResult::None)
		{
			Result = EResult::Timeout;
		}
		// the glows pulse: the logo's never go out, PRESS START's does
		LogoPulse = uint8(LogoPulse + Look->LogoGlowSpeed);
		for (const int32 i : LogoGlows)
		{
			Parts[i].Colour = Grey((Triangle(LogoPulse) >> 1) + 0x40, Semi);
		}
		PressPulse = uint8(PressPulse + Look->PressStartGlowSpeed);
		Parts[PressGlow].Colour = Grey(Triangle(PressPulse), Semi);
		UpdateObjects();
		Draw(C);
		if (Result != EResult::None)
		{
			// leaving: the cycle goes, everything fades out from its colour now
			bCycler = false;
			StartFades(false);
			Phase = EPhase::Outro;
			PhaseFrame = 0;
		}
		break;
	case EPhase::Outro:
		UpdateObjects();
		Draw(C);
		if (++PhaseFrame >= Look->OutFrames)
		{
			Phase = EPhase::Finished;
		}
		break;
	default:
		break;
	}
}

FString FSD2TitleScreen::DebugState() const
{
	return FString::Printf(TEXT("title phase %d/%d main %d result %d colour %06X sway %d (%d, %d)"), int32(Phase), PhaseFrame, MainFrames,
		int32(Result), BgColour, Sway, Middle.X, Middle.Y);
}

// ================================================================================================================ widget

USD2TitleWidget::USD2TitleWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void USD2TitleWidget::Begin()
{
	if (LoadArt())
	{
		Title.Begin(Art->Title);
	}
}

void USD2TitleWidget::GameFrame(uint16 Pad)
{
	if (!Art.IsLoaded())
	{
		return;
	}
	Frame.Reset();
	Title.Tick(Pad, Frame);
}
