// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2MenuCommon.h"
#include "SD2/Data/SD2FontData.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2InputData.h"
#include "SD2/Data/SD2PpvScreensData.h"
#include "SD2/Data/SD2TeamScreensData.h"
#include "SD2/Data/SD2SeasonScreensData.h"
#include "SD2/Wrestler/SD2Locomotion.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#if WITH_EDITOR
#include "TextureCompiler.h"
#endif

using namespace SD2Menu;

// ================================================================================================================ data

uint32 SD2Menu::Pulse(const FColor& Base, int32 Count)
{
	// 0x800C8BE0: k = (triangle >> 1) + 0x40, channel = base * k >> 7
	const uint32 K = uint32(Triangle(Count) >> 1) + 0x40;
	return ((Base.R * K) >> 7) | ((Base.G * K) >> 7) << 8 | ((Base.B * K) >> 7) << 16;
}

FIntPoint SD2Menu::SizeOf(const UTexture2D* Picture)
{
	return Picture ? Picture->GetImportedSize() : FIntPoint::ZeroValue;
}

bool FSD2MenuArt::Load()
{
	if (Look)
	{
		return true;
	}
	const USD2GameData* Game = USD2GameData::Get();
	Look = Game ? Game->FrontEnd.LoadSynchronous() : nullptr;
	if (!Look)
	{
		UE_LOG(LogTemp, Error, TEXT("SD2: DA_SD2_Game has no front end (Scripts/sd2_import_data.py makes it)"));
	}
#if WITH_EDITOR
	FTextureCompilingManager::Get().FinishAllCompilation();
#endif
	return Look != nullptr;
}

const USD2SeasonScreensData* FSD2MenuArt::LoadSeason()
{
	if (!Season && Load())
	{
		Season = Look->Season.LoadSynchronous();
#if WITH_EDITOR
		FTextureCompilingManager::Get().FinishAllCompilation();
#endif
	}
	return Season;
}

const USD2PpvScreensData* FSD2MenuArt::LoadPpv()
{
	if (!Ppv && LoadSeason())
	{
		Ppv = Look->Ppv.LoadSynchronous();
#if WITH_EDITOR
		FTextureCompilingManager::Get().FinishAllCompilation();
#endif
	}
	return Ppv;
}

const USD2TeamScreensData* FSD2MenuArt::LoadTeams()
{
	if (!Teams && Load())
	{
		Teams = Look->Teams.LoadSynchronous();
#if WITH_EDITOR
		FTextureCompilingManager::Get().FinishAllCompilation();
#endif
	}
	return Teams;
}

bool FSD2MenuArt::Glows(const UTexture2D* Picture) const
{
	return Picture && (Look->Glowing.Contains(Picture) || (Season && Season->Glowing.Contains(Picture)) || (Ppv && Ppv->Glowing.Contains(Picture))
		|| (Teams && Teams->Glowing.Contains(Picture)));
}

UObject* FSD2MenuArt::Keep(const FSoftObjectPath& Path) const
{
	if (Path.IsNull())
	{
		return nullptr;
	}
	if (const TObjectPtr<UObject>* Known = Kept.Find(Path))
	{
		return *Known;
	}
	UObject* New = Path.TryLoad();
#if WITH_EDITOR
	if (UTexture* Picture = Cast<UTexture>(New))
	{
		UTexture* const Pictures[] = { Picture };
		FTextureCompilingManager::Get().FinishCompilation(Pictures);
	}
#endif
	Kept.Add(Path, New);
	return New;
}

void FSD2MenuArt::AddReferencedObjects(FReferenceCollector& Collector)
{
	Collector.AddReferencedObject(Look);
	Collector.AddReferencedObject(Season);
	Collector.AddReferencedObject(Ppv);
	Collector.AddReferencedObject(Teams);
	Collector.AddReferencedObjects(Kept);
}

// ================================================================================================================ canvas

void FSD2MenuCanvas::Sprite(UTexture2D* Picture, int32 X, int32 Y, uint32 Colour, int32 Z)
{
	const FIntPoint S = SizeOf(Picture);
	if (S.X <= 0 || S.Y <= 0)
	{
		return;
	}
	FSD2MenuPrim& P = Prims.AddDefaulted_GetRef();
	P.Tex = Picture;
	P.X = int16(X); P.Y = int16(Y); P.W = int16(S.X); P.H = int16(S.Y);
	P.UW = int16(S.X); P.VH = int16(S.Y);
	P.Colour = Colour;
	P.Z = Z;
}

void FSD2MenuCanvas::Quad(UTexture2D* Picture, int32 X, int32 Y, int32 W, int32 H, uint32 Colour, int32 Z)
{
	// FUN_800d1674 with corners (x, y) .. (x + w - 1, y + h - 1) and uv 0 .. size - 1: the GPU fills w - 1 x h - 1 pixels
	if (!Picture || W <= 1 || H <= 1)
	{
		return;
	}
	const FIntPoint S = SizeOf(Picture);
	if (X < 0)
	{
		// a corner is one word, (y << 16) + x: left of the screen it comes out a line higher
		const int32 X1 = X + W - 1, Y1 = Y + H - 1, U1 = S.X - 1, V1 = S.Y - 1, Up = X1 < 0 ? 1 : 0;
		Poly(Picture, { X, Y - 1, X1, Y - Up, X, Y1 - 1, X1, Y1 - Up }, { 0, 0, U1, 0, 0, V1, U1, V1 }, Colour, Z);
		return;
	}
	FSD2MenuPrim& P = Prims.AddDefaulted_GetRef();
	P.Tex = Picture;
	P.X = int16(X); P.Y = int16(Y); P.W = int16(W - 1); P.H = int16(H - 1);
	P.UW = int16(S.X - 1); P.VH = int16(S.Y - 1);
	P.Colour = Colour;
	P.Z = Z;
}

void FSD2MenuCanvas::Rect(int32 X, int32 Y, int32 W, int32 H, uint32 Colour, int32 Z)
{
	if (W <= 0 || H <= 0)
	{
		return;
	}
	FSD2MenuPrim& P = Prims.AddDefaulted_GetRef();
	P.X = int16(X); P.Y = int16(Y); P.W = int16(W); P.H = int16(H);
	P.Colour = Colour;
	P.Z = Z;
}

void FSD2MenuCanvas::Shine(int32 X, int32 Y, int32 W, int32 H, const FColor& Colour, int32 Z)
{
	const int32 First = Prims.Num();
	Rect(X, Y, W, H, Word(Colour, Semi), Z);
	for (int32 i = First; i < Prims.Num(); ++i)
	{
		Prims[i].bShines = true;
	}
}

void FSD2MenuCanvas::Line(int32 X0, int32 Y0, int32 X1, int32 Y1, uint32 Colour, int32 Z)
{
	if (X0 != X1 && Y0 != Y1)
	{
		FSD2MenuPrim& P = Prims.AddDefaulted_GetRef();
		P.bLine = true;
		P.PX[0] = int16(X0);
		P.PY[0] = int16(Y0);
		P.PX[1] = int16(X1);
		P.PY[1] = int16(Y1);
		P.Colour = Colour;
		P.Z = Z;
		return;
	}
	Rect(FMath::Min(X0, X1), FMath::Min(Y0, Y1), FMath::Abs(X1 - X0) + 1, FMath::Abs(Y1 - Y0) + 1, Colour, Z);
}

void FSD2MenuCanvas::Bar(int32 X, int32 Y, int32 Len, uint32 Colour, int32 Z)
{
	if (Len < 1)
	{
		Rect(X - 1, Y, 2, 1 - Len, Colour, Z);
	}
	else
	{
		Rect(X, Y - 1, Len + 1, 2, Colour, Z);
	}
}

void FSD2MenuCanvas::Text(const USD2FontData* Font, const FString& S, int32 X, int32 Y, uint32 Colour, int32 Z)
{
	Font = Letters.Of(Font);
	const int32 Bottom = Font ? Y + Font->Cell.Y : 0;
	if (!Font || Bottom < 0 || (bCutsAtTheEdge ? Y : Bottom) > ScreenHeight || X + Font->Cell.X > ScreenWidth)
	{
		return;
	}
	for (int32 At = 0; At < S.Len();)
	{
		const FSD2FontLetter* L = Font->Next(S, At);
		if (!L)
		{
			continue;
		}
		if (L->Size.X > 0 && uint32(X + Font->Cell.X - 1) < uint32(ScreenWidth + 19))
		{
			FSD2MenuPrim& P = Prims.AddDefaulted_GetRef();
			P.Tex = Font->Picture;
			P.X = int16(X); P.Y = int16(Y); P.W = int16(L->Size.X); P.H = int16(L->Size.Y);
			P.U = int16(L->Corner.X); P.V = int16(L->Corner.Y); P.UW = P.W; P.VH = P.H;
			P.Colour = Colour;
			P.Z = Z;
		}
		X += Font->StepOf(*L);
	}
}

void FSD2MenuCanvas::Poly(UTexture2D* Picture, const int32 (&XY)[8], const int32 (&UV)[8], uint32 Colour, int32 Z)
{
	FSD2MenuPrim& P = Prims.AddDefaulted_GetRef();
	P.Tex = Picture;
	P.bPoly = true;
	for (int32 k = 0; k < 4; ++k)
	{
		P.PX[k] = XY[2 * k];
		P.PY[k] = XY[2 * k + 1];
		P.PU[k] = UV[2 * k];
		P.PV[k] = UV[2 * k + 1];
	}
	P.Colour = Colour;
	P.Z = Z;
}

int32 FSD2MenuCanvas::TextUp(const USD2FontData* Font, const FString& S, int32 X, int32 Y, uint32 Colour, int32 Z, int32 Stretch)
{
	// FUN_800a8cd0: glyph (u, v, w, h) as a 0x2C quad: (x, y - w) uv (u + w, v), (x + h + stretch, y - w) uv (u + w, v + h),
	// (x, y) uv (u, v), (x + h + stretch, y) uv (u, v + h); the pen moves up by w
	Font = Letters.Of(Font);
	if (!Font || Y >= 0x277 || Y + Font->Cell.Y < 0 || X + Font->Cell.X > ScreenWidth)
	{
		return 0;
	}
	for (int32 At = 0; At < S.Len();)
	{
		const FSD2FontLetter* L = Font->Next(S, At);
		if (!L)
		{
			continue;
		}
		const int32 U = L->Corner.X, V = L->Corner.Y, W = L->Size.X, H = L->Size.Y, X1 = X + H + Stretch;
		Poly(Font->Picture, { X, Y - W, X1, Y - W, X, Y, X1, Y }, { U + W, V, U + W, V + H, U, V, U, V + H }, Colour, Z);
		Prims.Last().Abr = 0;               // the glyph quad's tpage has no ABR bits: semi-transparent = average
		Y -= W + Font->Gap;
	}
	return Y;
}

/** cuts a polygon with a picture at two parallel lines: along x (its corners 0 and 1, 2 and 3) or y (0 and 2, 1 and 3). False: nothing of it is left */
static bool Cut(FSD2MenuPrim& P, const float (&Along)[4], int32 Step, float From, float To)
{
	for (int32 k = 0; k < 2; ++k)
	{
		const int32 A = Step == 1 ? 2 * k : k, B = A + Step;
		const float Length = Along[B] - Along[A];
		const float T0 = Length > 0.f ? (From - Along[A]) / Length : 1.f, T1 = Length > 0.f ? (To - Along[A]) / Length : 0.f;
		if (T0 >= 1.f || T1 <= 0.f)
		{
			return false;
		}
		for (float (*Of)[4] : { &P.PX, &P.PY, &P.PU, &P.PV })
		{
			const float Start = (*Of)[A], End = (*Of)[B];
			(*Of)[A] = T0 > 0.f ? FMath::Lerp(Start, End, T0) : Start;
			(*Of)[B] = T1 < 1.f ? FMath::Lerp(Start, End, T1) : End;
		}
	}
	return true;
}

/** what is left of a line between its two ends (both belong to it) inside of an area; false: nothing */
static bool CutLine(FSD2MenuPrim& P, const FBox2f& Area)
{
	const FVector2f From(P.PX[0], P.PY[0]), Way = FVector2f(P.PX[1], P.PY[1]) - From;
	float T0 = 0.0f, T1 = 1.0f;
	for (int32 k = 0; k < 2; ++k)
	{
		if (Way[k] == 0.0f)
		{
			if (From[k] < Area.Min[k] || From[k] > Area.Max[k])
			{
				return false;
			}
			continue;
		}
		const float A = (Area.Min[k] - From[k]) / Way[k], B = (Area.Max[k] - From[k]) / Way[k];
		T0 = FMath::Max(T0, FMath::Min(A, B));
		T1 = FMath::Min(T1, FMath::Max(A, B));
	}
	for (int32 i = 0; i < 2; ++i)
	{
		const FVector2f At = From + Way * (i ? T1 : T0);
		P.PX[i] = At.X;
		P.PY[i] = At.Y;
	}
	return T0 < T1;
}

void FSD2MenuCanvas::Clip(int32 First, int32 X, int32 Y, int32 W, int32 H)
{
	for (int32 i = Prims.Num() - 1; i >= First; --i)
	{
		FSD2MenuPrim& P = Prims[i];
		if (P.bLine)
		{
			if (!CutLine(P, FBox2f(FVector2f(X, Y), FVector2f(X + W - 1, Y + H - 1))))
			{
				Prims.RemoveAt(i);
			}
			continue;
		}
		if (P.bPoly && !P.Tex)
		{
			continue;
		}
		if (P.Tex && !P.bPoly && (P.W != P.UW || P.H != P.VH))
		{
			// stretched: what is cut off is no whole number of texels
			P.bPoly = true;
			for (int32 k = 0; k < 4; ++k)
			{
				P.PX[k] = P.X + (k & 1 ? P.W : 0);
				P.PY[k] = P.Y + (k & 2 ? P.H : 0);
				P.PU[k] = P.U + (k & 1 ? P.UW : 0);
				P.PV[k] = P.V + (k & 2 ? P.VH : 0);
			}
		}
		if (P.bPoly)
		{
			if (!Cut(P, P.PX, 1, X, X + W) || !Cut(P, P.PY, 2, Y, Y + H))
			{
				Prims.RemoveAt(i);
			}
			continue;
		}
		const int32 X0 = FMath::Max<int32>(P.X, X), Y0 = FMath::Max<int32>(P.Y, Y);
		const int32 X1 = FMath::Min<int32>(P.X + P.W, X + W), Y1 = FMath::Min<int32>(P.Y + P.H, Y + H);
		if (X1 <= X0 || Y1 <= Y0)
		{
			Prims.RemoveAt(i);
			continue;
		}
		if (P.Tex)
		{
			// a sprite at its own size: a pixel is a texel
			P.U += int16(X0 - P.X);
			P.V += int16(Y0 - P.Y);
			P.UW = int16(X1 - X0);
			P.VH = int16(Y1 - Y0);
		}
		P.X = int16(X0);
		P.Y = int16(Y0);
		P.W = int16(X1 - X0);
		P.H = int16(Y1 - Y0);
	}
}

// ================================================================================================================ message box

bool FSD2MenuBox::Open(const FSD2MenuBoxLook& InLook, const FSD2MenuMessage& InMessage, TArray<ESD2MenuSound>& Sounds)
{
	if (InMessage.IsEmpty() || !InLook.TitleFont || !InLook.LineFont)
	{
		return false;
	}
	Look = &InLook;
	Message = &InMessage;
	Answer = Message->FirstAnswer;
	// FUN_800c40f4: as wide as the longest line, as high as its lines (the answers are one more), in the middle of the screen
	int32 W = Look->LineFont->WidthOf(Message->Widest);
	for (const FString& L : Message->Lines)
	{
		W = FMath::Max(W, Look->LineFont->WidthOf(L));
	}
	const int32 Picture = SizeOf(Message->Picture).X;
	const int32 NumLines = Message->Lines.Num() + (Message->Answers.Num() > 0 ? 1 : 0);
	W += Picture + 3 * Look->Margin;
	const int32 H = Look->MarginAbove + Look->TitleFont->Cell.Y + Look->TitleGap
		+ FMath::Max(Picture, (Look->LineFont->Cell.Y + Look->LineGap) * NumLines) + Look->MarginAbove;
	const FIntPoint At = Look->Middle - FIntPoint(W / 2, H / 2);
	Whole = FIntRect(At, At + FIntPoint(W, H));
	Phase = EPhase::Opening;
	T = 0;
	Show(Look->OpenFrames);
	Sounds.Add(ESD2MenuSound::BoxOpen);
	return true;
}

void FSD2MenuBox::Close()
{
	Phase = EPhase::Closing;
	T = 0;
}

void FSD2MenuBox::Show(int32 Of)
{
	// FUN_800c48d8 / FUN_800c4a40: x, y, w and h each on a tween of their own (FUN_800c9a1c) between the middle and the box
	auto Tween = [this, Of](int32 From, int32 To) { return T >= Of ? To : From + (((To - From) * T * 0x100 / Of) >> 8); };
	const FIntPoint Size = Whole.Size(), Mid = Whole.Min + Size / 2;
	const bool bOpen = Phase != EPhase::Closing;
	const int32 X = bOpen ? Tween(Mid.X, Whole.Min.X) : Tween(Whole.Min.X, Mid.X);
	const int32 Y = bOpen ? Tween(Mid.Y, Whole.Min.Y) : Tween(Whole.Min.Y, Mid.Y);
	const int32 W = bOpen ? Tween(0, Size.X) : Tween(Size.X, 0);
	const int32 H = bOpen ? Tween(0, Size.Y) : Tween(Size.Y, 0);
	Frame = FIntRect(X, Y, X + W, Y + H);
}

void FSD2MenuBox::Tick(uint16 Edge, TArray<ESD2MenuSound>& Sounds)
{
	// FUN_800c4798: the drawing area is an object, it is set before the new frame is known
	Area = Frame;
	switch (Phase)
	{
	case EPhase::Opening:
		Show(Look->OpenFrames);
		++T;
		if (IsThrough(Look->OpenFrames))
		{
			Phase = EPhase::Waiting;
		}
		break;
	case EPhase::Waiting:
	{
		const bool bAsks = Message->Answers.Num() > 1;
		if (bAsks && (Edge & (SD2Pad::Left | SD2Pad::Right)))
		{
			Answer = Answer == 0 ? 1 : 0;                             // FUN_800c5364
			Sounds.Add(ESD2MenuSound::Move);
		}
		if (Edge & SD2Pad::Cross)
		{
			Sounds.Add(!bAsks ? ESD2MenuSound::BoxClose : Answer == 0 ? ESD2MenuSound::Select : ESD2MenuSound::Back);
			Close();                                                   // (this frame still shows all of it)
		}
		break;
	}
	case EPhase::Closing:
		Show(Look->CloseFrames);
		++T;
		if (IsThrough(Look->CloseFrames))
		{
			Phase = EPhase::Closed;
		}
		break;
	default:
		break;
	}
}

void FSD2MenuBox::Draw(FSD2MenuCanvas& C, bool bBeforeItMoves) const
{
	// the picture (an object: before the rest), FUN_800c4448, the texts FUN_800c4d08 / FUN_800c5024
	if (!Look || !Message)
	{
		return;
	}
	const USD2FontData* Big = Look->TitleFont;
	const USD2FontData* Small = Look->LineFont;
	const int32 First = C.Prims.Num(), Depth = Look->Depth;
	const int32 X = Whole.Min.X, Y = Whole.Min.Y, W = Whole.Width(), H = Whole.Height();
	const int32 Below = Y + Look->MarginAbove + Big->Cell.Y, LinesY = Below + Look->TitleGap;       // the title's foot, the first line
	const int32 Step = Small->Cell.Y + Look->LineGap;
	const uint32 White = Word(Look->TextColour);
	C.Sprite(Message->Picture, X + Look->Margin, LinesY, Plain, Depth);
	C.Rect(X, Y, W, H, Word(Look->BackColour), Depth + 1);
	C.Text(Big, Message->Title, X + W / 2 - Big->WidthOf(Message->Title) / 2, Y + Look->MarginAbove, White, Depth);
	const int32 TextX = X + SizeOf(Message->Picture).X + 2 * Look->Margin;
	for (int32 i = 0; i < Message->Lines.Num(); ++i)
	{
		C.Text(Small, Message->Lines[i], TextX, LinesY + i * Step, White, Depth);
	}
	if (Message->Answers.Num() > 1)
	{
		// the chosen answer is lit; each in the middle of its half of the text column
		const int32 Right = X + W - Look->Margin, Mid = (TextX + Right) / 2, AtY = LinesY + Message->Lines.Num() * Step;
		const uint32 Lit = Word(Look->ChosenColour), Dark = Word(Look->OtherColour);
		C.Text(Small, Message->Answers[0], (TextX + Mid) / 2 - Small->WidthOf(Message->Answers[0]) / 2, AtY, Answer == 0 ? Lit : Dark, Depth);
		C.Text(Small, Message->Answers[1], (Right + Mid) / 2 - Small->WidthOf(Message->Answers[1]) / 2, AtY, Answer == 0 ? Dark : Lit, Depth);
		C.Text(Small, Message->Between, Mid - Small->WidthOf(Message->Between) / 2, AtY, White, Depth);
	}
	// the frame: lines L from the edge and L thick, and what shines round them, half as bright
	const FIntRect Now = bBeforeItMoves ? Area : Frame;
	const int32 L = Look->FrameLine, AX = Now.Min.X, AY = Now.Min.Y, AW = Now.Width(), AH = Now.Height();
	const uint32 Colour = Word(Message->Colour), Half = (Colour >> 1) & 0x7F7F7F, Glow = Semi | Half;
	// (GP0 0x60 counts a length below zero round: for a picture there are bits of lines where the frame has closed)
	auto Bar = [&C, Depth](int32 X0, int32 Y0, int32 W0, int32 H0, uint32 Of) { C.Rect(X0, Y0, W0 & 0x3FF, H0 & 0x1FF, Of, Depth); };
	Bar(AX + 2 * L, AY + L, AW - 4 * L, L, Colour);
	Bar(AX + 2 * L, AY + AH - 2 * L, AW - 4 * L, L, Colour);
	Bar(AX + L, AY + 2 * L, L, AH - 4 * L, Colour);
	Bar(AX + AW - 2 * L, AY + 2 * L, L, AH - 4 * L, Colour);
	Bar(AX + L, AY, AW - 2 * L, 3 * L, Glow);
	Bar(AX + L, AY + AH - 3 * L, AW - 2 * L, 3 * L, Glow);
	Bar(AX, AY + L, 3 * L, AH - 2 * L, Glow);
	Bar(AX + AW - 3 * L, AY + L, 3 * L, AH - 2 * L, Glow);
	C.Rect(X + 2 * L, Below + Look->TitleLine, W - 4 * L, L, Half, Depth);
	C.Rect(X + 2 * L, Below + Look->TitleLine - L, W - 4 * L, 3 * L, Glow, Depth);
	C.Clip(First, Area.Min.X, Area.Min.Y, Area.Width() + 1, Area.Height() + 1);        // (GP0 0xE4 names the last pixel that is still drawn)
}

FString FSD2MenuBox::DebugState() const
{
	static const TCHAR* Names[] = { TEXT("closed"), TEXT("opening"), TEXT("waiting"), TEXT("closing") };
	return FString::Printf(TEXT("box %s %d '%s' %d,%d %dx%d answer=%d"), Names[int32(Phase)], T, Message ? *Message->Title : TEXT(""),
		Frame.Min.X, Frame.Min.Y, Frame.Width(), Frame.Height(), Answer);
}

// ================================================================================================================ pad

void FSD2MenuPad::Read(uint16 NewHeld)
{
	// FUN_800cd804
	const USD2InputData* Data = USD2GameData::GetInput();
	Repeat = Data ? Data->MenuRepeat.Tick(NewHeld, Count) : 0;
	Prev = Held;
	Held = NewHeld;
	Pressed = uint16((Held & ~Prev) | Repeat);
}

// ================================================================================================================ objects

void FSD2MenuText::Draw(FSD2MenuWorld& Wd)
{
	if (bVisible)
	{
		Wd.C->Text(Font, Text, X, Y, Colour, Z);
	}
}

void FSD2MenuBar::Draw(FSD2MenuWorld& Wd)
{
	if (bVisible)
	{
		Wd.C->Rect(X, Y, W, H, Colour, Z);
	}
}

void FSD2MenuSprite::Update(FSD2MenuWorld& Wd)
{
	// FUN_800a7f80: counter, after-image (FUN_800a805c: every 2nd frame while visible and accelerating) at the old
	// position, move, accelerate, life time
	Counter = (Counter + 1) & 0x3FF;
	if (bTrails && bVisible && (Counter & 1) == 0 && (AX + AY) != 0)
	{
		Wd.Trail(*this);
	}
	X += VX >> 8;
	Y += VY >> 8;
	VX += AX;
	VY += AY;
	if (bVisible && Life != 0 && --Life == 0)
	{
		bVisible = false;
	}
}

void FSD2MenuSprite::Draw(FSD2MenuWorld& Wd)
{
	DrawSprite(*Wd.C);
}

void FSD2MenuSprite::DrawSprite(FSD2MenuCanvas& C) const
{
	// FUN_800a80d4: on screen (x < 640, right edge >= 0), depth >= 0, visible
	if (!bVisible || X >= ScreenWidth || X + W < 0 || Z < 0 || !C.Shows(Y, H))
	{
		return;
	}
	if (bMirrored)
	{
		// FUN_800d1320: a pixel wider and higher than the picture, its texels from right to left
		const int32 X1 = X + W + 1, Y1 = Y + H + 1;
		C.Poly(Picture, { X, Y, X1, Y, X, Y1, X1, Y1 }, { W, 0, 0, 0, W, H, 0, H }, Colour, Z);
	}
	else if (bScaled)
	{
		C.Quad(Picture, X, Y, W, H, Colour, Z);
	}
	else
	{
		C.Sprite(Picture, X, Y, Colour, Z);
	}
}

void FSD2MenuTrail::Update(FSD2MenuWorld& Wd)
{
	// FUN_800a8428: fade; gone at <= the fade step or after its time
	++Age;
	S.Colour -= Grey(Fade);
	if ((S.Colour & 0xFFFFFF) <= Grey(Fade) || Age > Wd.Look->Trails.Frames)
	{
		bAlive = false;
	}
}

void FSD2MenuTrail::Draw(FSD2MenuWorld& Wd)
{
	const int32 First = Wd.C->Prims.Num();
	S.DrawSprite(*Wd.C);
	if (Window)
	{
		Wd.C->Clip(First, *Window);
	}
}

void FSD2MenuTween::Update(FSD2MenuWorld& Wd)
{
	// FUN_800c9a1c: value = from + trunc((to - from) * t * 256 / frames) >> 8 for t = 0 .. frames - 1, then to
	const TSharedPtr<FSD2MenuPlaced> S = Target.Pin();
	int32 V = To;
	if (T < Frames)
	{
		const int32 Q = (To - From) * T * 0x100 / Frames;
		V = From + (Q >> 8);
		++T;
	}
	else
	{
		bAlive = false;
	}
	if (S)
	{
		switch (What)
		{
		case EWhat::X: S->X = V; break;
		case EWhat::Y: S->Y = V; break;
		case EWhat::Grey: S->Colour = SD2Menu::Grey(V); break;
		case EWhat::FadeOut:
			S->Colour = SD2Menu::Grey(V, Semi);
			S->bVisible &= bAlive;
			break;
		}
	}
	if (!bAlive && Then)
	{
		Then(Wd);
	}
}

TSharedPtr<FSD2MenuTween> FSD2MenuWorld::Tween(const TSharedPtr<FSD2MenuPlaced>& Target, FSD2MenuTween::EWhat What, int32 From, int32 To, int32 Frames)
{
	TSharedPtr<FSD2MenuTween> T = Spawn<FSD2MenuTween>();
	T->Target = Target;
	T->What = What;
	T->From = From;
	T->To = To;
	T->Frames = Frames;
	return T;
}

TSharedPtr<FSD2MenuSprite> FSD2MenuWorld::Sprite(UTexture2D* Picture, uint32 Colour)
{
	TSharedPtr<FSD2MenuSprite> S = Spawn<FSD2MenuSprite>();
	S->SetPicture(Picture);
	S->Colour = Colour;
	return S;
}

TSharedPtr<FSD2MenuSprite> FSD2MenuWorld::Sprite(UTexture2D* Picture, int32 X, int32 Y, int32 Z, uint32 Colour)
{
	TSharedPtr<FSD2MenuSprite> S = Sprite(Picture, Colour);
	S->Put(X, Y, Z);
	return S;
}

TSharedPtr<FSD2MenuTrail> FSD2MenuWorld::Trail(const FSD2MenuSprite& Src)
{
	TSharedPtr<FSD2MenuTrail> T = Spawn<FSD2MenuTrail>();
	T->S = Src;
	T->S.VX = T->S.VY = T->S.AX = T->S.AY = 0;
	T->S.Life = 0;
	T->S.bVisible = true;
	T->S.Colour = Grey(Look->Trails.Brightness, Semi);
	T->Fade = Look->Trails.Fade;
	return T;
}

void FSD2MenuWorld::Ghost(const FSD2MenuSprite& Src, int32 DY)
{
	const TSharedPtr<FSD2MenuTrail> T = Trail(Src);
	T->Fade = Look->Trails.RowFade;
	T->S.Y += DY;
	T->Update(*this);
}

void FSD2MenuWorld::Update()
{
	// update: priority 0..7, each list in creation order; the background is the first priority-6 object
	for (int32 Prio = 0; Prio < 8; ++Prio)
	{
		if (Prio == 6 && Bg)
		{
			Bg->Update(GetBackground());
		}
		for (int32 i = 0; i < Objects.Num(); ++i)          // grows while iterating: new objects join this pass
		{
			const TSharedPtr<FSD2MenuObject> O = Objects[i];
			if (O->bAlive && O->Prio == Prio)
			{
				O->Update(*this);
			}
		}
	}
	Objects.RemoveAll([](const TSharedPtr<FSD2MenuObject>& O) { return !O->bAlive; });
}

void FSD2MenuWorld::Draw()
{
	// creation order, the background first
	if (Bg)
	{
		Bg->Draw(GetBackground(), *C);
	}
	for (int32 i = 0; i < Objects.Num(); ++i)
	{
		Objects[i]->Draw(*this);
	}
}

void FSD2MenuShot::Start(FSD2MenuWorld& Wd, const FSD2MenuShotLook& Look)
{
	Glow = Wd.Sprite(Look.Glow, Word(Look.GlowColour, Semi));
	Ball = Wd.Sprite(Look.Ball);
	for (const TSharedPtr<FSD2MenuSprite>& S : { Glow, Ball })
	{
		S->VX = FMath::RoundToInt32(Look.Speed * 256.0f);
		S->AX = FMath::RoundToInt32(Look.Gain * 256.0f);
		S->Life = Look.Frames;
	}
}

void FSD2MenuShot::Stop()
{
	for (const TSharedPtr<FSD2MenuSprite>& S : { Glow, Ball })
	{
		if (S)
		{
			S->bAlive = false;
		}
	}
	Glow.Reset();
	Ball.Reset();
}

// ================================================================================================================ ball menu

void FSD2BallMenu::Build(FSD2MenuWorld& Wd, const FSD2BallMenuLook& InLook, TConstArrayView<UTexture2D*> Words, FIntPoint InPlace, FIntPoint InStep,
	int32 InDepth)
{
	// FUN_800b9a04: the glow, the chosen ball, a ball and its ring for each of the others, the words
	Look = &InLook;
	Balls.Reset();
	Rings.Reset();
	Labels.Reset();
	Marks.Reset();
	Cursor = 0;
	GlowCount = 0;
	OtherBall = OtherWord = Full;
	bGlows = true;
	Place = InPlace;
	Step = InStep;
	Depth = InDepth;
	Glow = Wd.Sprite(Look->Glow, Semi);
	Chosen = Wd.Sprite(Look->Chosen);
	for (int32 i = 1; i < Words.Num(); ++i)
	{
		Balls.Add(Wd.Sprite(Look->Ball));
		Rings.Add(Wd.Sprite(Look->Ring));
	}
	for (UTexture2D* Word : Words)
	{
		Labels.Add(Wd.Sprite(Word));
	}
	Layout();
}

void FSD2BallMenu::SetVisible(bool bVisible)
{
	for (int32 i = 0; i < Num(); ++i)
	{
		for (const TSharedPtr<FSD2MenuSprite>& S : Of(i))
		{
			S->bVisible = bVisible;
		}
	}
}

TArray<TSharedPtr<FSD2MenuSprite>> FSD2BallMenu::Of(int32 Item) const
{
	const int32 Other = Item < Cursor ? Item : Item - 1;
	return Item == Cursor ? TArray<TSharedPtr<FSD2MenuSprite>>({ Glow, Chosen, Labels[Item] })
		: TArray<TSharedPtr<FSD2MenuSprite>>({ Balls[Other], Rings[Other], Labels[Item] });
}

void FSD2BallMenu::Mark(int32 Item, EMark Mark, const FColor& Colour)
{
	Marks.SetNum(FMath::Max(Marks.Num(), Item + 1));
	Marks[Item] = { Mark, Word(Colour, Mark == EMark::Empty ? Semi : 0) };
	Layout();
}

void FSD2BallMenu::Layout()
{
	// FUN_800ba5ec; under each other (OPTIONS): FUN_800acafc
	for (int32 i = 0; i < Num(); ++i)
	{
		const int32 CX = Place.X + Step.X * i + Look->Middle.X, CY = Place.Y + Step.Y * i + Look->Middle.Y;
		const TArray<TSharedPtr<FSD2MenuSprite>> S = Of(i);
		const bool bChosen = i == Cursor;
		S[0]->Centre(CX + (bChosen ? Look->GlowRight : Look->BallRight), CY);
		S[0]->Z = Depth + 1;
		S[1]->Centre(CX, CY);
		S[1]->Z = Depth;
		S[2]->Centre(CX, CY);
		S[2]->Y -= bChosen ? Look->ChosenWordUp : 0;
		if (const int32 End = bChosen ? Look->ChosenWordEnd : Look->WordEnd)
		{
			S[2]->Put(End - S[2]->W, CY - (S[2]->H / 2 - Look->WordDown), Depth);
		}
		S[2]->Z = Depth - 1;
		S[2]->Colour = bChosen ? Full : OtherWord;
		if (!bChosen)
		{
			S[1]->Colour = OtherBall;
			if (Marks.Num() > 0)
			{
				// EXE/0009 0x800acbb4: an empty place has only its small ball. Neither can be told from the others while something beside them has the buttons, but for what leads nowhere
				const FMark Its = Marks.IsValidIndex(i) ? Marks[i] : FMark();
				const bool bEmpty = Its.Mark == EMark::Empty && bGlows;
				S[0]->bVisible = !bEmpty;
				if (bEmpty || Its.Mark == EMark::Nowhere)
				{
					S[1]->Colour = S[2]->Colour = Its.Colour;
				}
			}
		}
		for (const TSharedPtr<FSD2MenuSprite>& Each : S)
		{
			Each->VX = Each->VY = 0;
		}
	}
}

void FSD2BallMenu::Go(int32 By, TArray<ESD2MenuSound>& Sounds)
{
	const int32 Before = Cursor;
	for (int32 i = 0; i < Num(); ++i)
	{
		Cursor = (Cursor + By + Num()) % Num();
		if (!IsNowhere(Cursor))
		{
			break;
		}
	}
	if (Cursor != Before)
	{
		Sounds.Add(ESD2MenuSound::Move);
	}
	Layout();
}

void FSD2BallMenu::FlyIn(FSD2MenuWorld& Wd, int32 Frames, TArray<ESD2MenuSound>& Sounds)
{
	Sounds.Add(ESD2MenuSound::Whoosh);
	Layout();
	for (int32 i = 0; i < Num(); ++i)
	{
		for (const TSharedPtr<FSD2MenuSprite>& S : Of(i))
		{
			Wd.Tween(S, Look->bFromBelow ? FSD2MenuTween::EWhat::Y : FSD2MenuTween::EWhat::X, Look->From + Look->Apart * i, Look->bFromBelow ? S->Y : S->X, Frames);
		}
	}
}

void FSD2BallMenu::FlyOut(int32 Frames, TArray<ESD2MenuSound>& Sounds)
{
	// each one a little faster than the one before it
	Sounds.Add(ESD2MenuSound::Whoosh);
	Layout();
	const int32 V = ((Look->To - (Look->bFromBelow ? Glow->Y : Glow->X)) * 0x100 / Frames) >> 8;
	for (int32 i = 0; i < Num(); ++i)
	{
		for (const TSharedPtr<FSD2MenuSprite>& S : Of(i))
		{
			(Look->bFromBelow ? S->VY : S->VX) = (V + Look->Faster * i) << 8;
		}
	}
}

void FSD2BallMenu::Darken(const FColor& Ball, const FColor& Label)
{
	OtherBall = Word(Ball);
	OtherWord = Word(Label);
	bGlows = false;
	Layout();
}

void FSD2BallMenu::Brighten()
{
	OtherBall = OtherWord = Full;
	bGlows = true;
	Layout();
}

void FSD2BallMenu::Pulse()
{
	// (0x800c8858: a glow that goes out still runs to the end of its pulse)
	GlowCount = bGlows || GlowCount != 0 ? uint8(GlowCount + Look->GlowSpeed) : 0;
	Glow->Colour = Grey(Triangle(GlowCount), Semi);
}

// ================================================================================================================ background

void FSD2MenuBackground::Start(const FSD2MenuBackgroundLook& Look)
{
	*this = FSD2MenuBackground();
	Slide = -SizeOf(Look.LeftColumn).X;
	Columns = EColumns::SlideIn;
	FadePromptsIn();
}

void FSD2MenuBackground::Update(const FSD2MenuBackgroundLook& Look)
{
	// FUN_800aa8f8
	++Frame;
	if (Columns == EColumns::SlideIn)
	{
		Slide += Look.ColumnSpeed;
		if (Slide > 0)
		{
			Slide = 0;
			Columns = EColumns::Scroll;
			Rest = Look.ColumnRest;
		}
	}
	else if (Columns == EColumns::SlideOut)
	{
		// (the SPECIAL wheel, the character select): once they are outside the header goes
		const int32 Outside = -SizeOf(Look.LeftColumn).X;
		Slide -= Look.ColumnSpeed;
		if (Slide < Outside - Look.ColumnSpeed)
		{
			Slide = Outside;
			Columns = EColumns::Scroll;
			Header.Reset();
		}
	}
	if (Columns == EColumns::Scroll && --Rest < 0)
	{
		Rest = 0;
		if (--Scroll <= -SizeOf(Look.LeftColumn).Y)
		{
			Scroll = 0;
		}
	}
	PromptLevel = FMath::Min(PromptLevel, Look.PromptBrightness);
	if (!bPromptsGo)
	{
		PromptLevel = FMath::Min(Look.PromptBrightness, PromptLevel + Look.PromptFadeIn);
	}
	else
	{
		PromptLevel -= Look.PromptFadeOut;
		if (PromptLevel < 0)
		{
			PromptLevel = 0;
			Prompts = ESD2MenuPrompts::None;
		}
	}
}

void FSD2MenuBackground::Draw(const FSD2MenuBackgroundLook& Look, FSD2MenuCanvas& C) const
{
	const int32 ColumnHeight = SizeOf(Look.LeftColumn).Y;
	int32 U = Frame & 0xFF;
	if (U > 0x7F)
	{
		U = 0xFF - U;
	}
	if (FreezeTint >= 0)
	{
		U = 0x7F - FreezeTint;                                // pinned: the globe follows the columns
	}
	// its sprites in creation order: the globe, the prompts, the side columns (each twice, one under the other)
	if (bGlobe)
	{
		C.Quad(Look.Globe, Look.GlobePlace.X, Look.GlobePlace.Y, Look.GlobeSize.X, Look.GlobeSize.Y, Grey(U), Look.GlobeDepth);
	}
	// the header (the bg object's own draw, FUN_800aaae4): the screen's name up the left side
	if (!Header.IsEmpty())
	{
		C.TextUp(Look.Name.Font, Header, Look.Name.Place.X, Look.Name.Place.Y, Word(Look.Name.Colour, Semi), Look.Name.Depth, Look.NameStretch);
	}
	const int32 Level = FMath::Min(PromptLevel, Look.PromptBrightness);
	if (Prompts != ESD2MenuPrompts::None)                    // (going out they are black for a frame before they are gone)
	{
		// FUN_800aa654 (on the right, over the columns) / FUN_800aa734 (below)
		const bool bRight = Prompts == ESD2MenuPrompts::OnTheRight || Prompts == ESD2MenuPrompts::OnTheRightNoBack;
		const bool bBack = Prompts == ESD2MenuPrompts::OnTheRight || Prompts == ESD2MenuPrompts::Below;
		const FSD2MenuPromptPlaces& At = bRight ? Look.PromptsOnTheRight : Look.PromptsBelow;
		const FIntPoint Select = bBack ? At.Select : At.SelectAlone;
		C.Sprite(Look.SelectPrompt, Select.X, Select.Y, Grey(Level), At.Depth);
		if (bBack)
		{
			C.Sprite(Look.BackPrompt, At.Back.X, At.Back.Y, Grey(Level), At.Depth);
		}
	}
	const uint32 B = Grey(FreezeTint >= 0 ? FreezeTint : 0x7F - U);
	const int32 Y0 = FreezeTint >= 0 ? FreezeTop : Scroll;
	for (int32 k = 0; k < 2; ++k)
	{
		C.Sprite(Look.LeftColumn, Slide, Y0 + ColumnHeight * k, B, Look.ColumnDepth);
	}
	for (int32 k = 0; k < 2 && bRightColumn; ++k)
	{
		C.Sprite(Look.RightColumn, ScreenWidth - SizeOf(Look.RightColumn).X - Slide, Y0 + ColumnHeight * k, B, Look.ColumnDepth);
	}
}

// ================================================================================================================ widget

USD2MenuScreenWidget::USD2MenuScreenWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	ScreenSize = FVector2D(ScreenWidth, ScreenHeight);
}

void USD2MenuScreenWidget::PlayMenuSound(ESD2MenuSound Id)
{
	Heard.Add(Id);
	const TObjectPtr<USoundBase>* S = Art.IsLoaded() ? Art->Sounds.Find(Id) : nullptr;
	if (S && *S)
	{
		UGameplayStatics::PlaySound2D(this, *S);
	}
}

void USD2MenuScreenWidget::AddFrame(TArray<FSD2PsxPrim>& Out, const FSD2MenuCanvas& C) const
{
	for (const FSD2MenuPrim& P : C.Prims)
	{
		// a semi-transparent picture blends where its texels carry the STP bit: all of them do or none (Glows)
		const FColor Col = Ps1(P.Colour);
		const bool bSemi = (P.Colour & Semi) != 0, bRaw = (P.Colour & Raw) != 0;
		const bool bBlends = bSemi && Art.Glows(P.Tex);
		if (P.bLine)
		{
			AddLine(Out, { { FVector2f(P.PX[0], P.PY[0]), Col }, { FVector2f(P.PX[1], P.PY[1]), Col } }, P.Z, bSemi ? ESD2PsxBlend::Average : ESD2PsxBlend::Opaque);
		}
		else if (P.bPoly)
		{
			const ESD2PsxBlend Blend = !bBlends ? ESD2PsxBlend::Opaque : P.Abr == 0 ? ESD2PsxBlend::Average : ESD2PsxBlend::Additive;
			const FVector2f V[4] = { FVector2f(P.PX[0], P.PY[0]), FVector2f(P.PX[1], P.PY[1]), FVector2f(P.PX[2], P.PY[2]), FVector2f(P.PX[3], P.PY[3]) };
			const FVector2f T[4] = { FVector2f(P.PU[0], P.PV[0]), FVector2f(P.PU[1], P.PV[1]), FVector2f(P.PU[2], P.PV[2]), FVector2f(P.PU[3], P.PV[3]) };
			AddPoly(Out, P.Tex ? P.Tex : GetWhite(), V, T, Col, Blend, P.Z, bRaw);
		}
		else if (!P.Tex)
		{
			AddRect(Out, P.X, P.Y, P.W, P.H, Col, P.bShines ? ESD2PsxBlend::Additive : bSemi ? ESD2PsxBlend::Average : ESD2PsxBlend::Opaque, P.Z);
		}
		else
		{
			AddQuad(Out, P.Tex, P.X, P.Y, P.W, P.H, P.U, P.V, P.UW, P.VH, Col, bBlends ? ESD2PsxBlend::Additive : ESD2PsxBlend::Opaque, P.Z, bRaw);
		}
	}
}

FString USD2MenuScreenWidget::Describe(const FSD2MenuCanvas& C)
{
	FString S;
	auto Whole = [](float V) { return FMath::RoundToInt32(V); };
	for (const FSD2MenuPrim& P : C.Prims)
	{
		const FString Name = P.Tex ? P.Tex->GetName() : FString();
		if (P.bLine)
		{
			S += FString::Printf(TEXT("{\"t\":\"\",\"line\":[%d,%d,%d,%d],\"c\":%u,\"z\":%d}\n"), Whole(P.PX[0]), Whole(P.PY[0]), Whole(P.PX[1]), Whole(P.PY[1]), P.Colour, P.Z);
			continue;
		}
		if (P.bPoly)
		{
			S += FString::Printf(TEXT("{\"t\":\"%s\",\"poly\":[%d,%d,%d,%d,%d,%d,%d,%d],\"uv\":[%d,%d,%d,%d,%d,%d,%d,%d],\"c\":%u,\"z\":%d}\n"),
				*Name, Whole(P.PX[0]), Whole(P.PY[0]), Whole(P.PX[1]), Whole(P.PY[1]), Whole(P.PX[2]), Whole(P.PY[2]), Whole(P.PX[3]), Whole(P.PY[3]),
				Whole(P.PU[0]), Whole(P.PV[0]), Whole(P.PU[1]), Whole(P.PV[1]), Whole(P.PU[2]), Whole(P.PV[2]), Whole(P.PU[3]), Whole(P.PV[3]), P.Colour, P.Z);
			continue;
		}
		S += FString::Printf(TEXT("{\"t\":\"%s\",\"x\":%d,\"y\":%d,\"w\":%d,\"h\":%d,\"u\":%d,\"v\":%d,\"c\":%u,\"z\":%d}\n"),
			*Name, P.X, P.Y, P.W, P.H, P.U, P.V, P.Colour, P.Z);
	}
	return S;
}
