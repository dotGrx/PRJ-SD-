// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Core/SD2PsxCanvas.h"
#include "SD2/Core/SD2SceneGate.h"
#include "SD2/Data/SD2FontData.h"
#include "SD2/Data/SD2GameData.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Framework/Application/SlateApplication.h"

namespace
{
	/** the colour of a corner as Slate has to be told it: its shader takes it for sRGB and makes it linear before it mixes, the console mixes
	 *  the colours as one sees them */
	FColor CornerColour(const FColor& C)
	{
		return FLinearColor(C.R / 255.0f, C.G / 255.0f, C.B / 255.0f, 1.0f).ToFColorSRGB();
	}
}

void USD2PsxCanvasWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// a native widget has no designer tree: an empty canvas root makes it fill the viewport, NativePaint draws
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		WidgetTree->RootWidget = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	}
	SetVisibility(ESlateVisibility::HitTestInvisible);
	if (const USD2GameData* Game = USD2GameData::Get())
	{
		AlphaMat = Game->Canvas.Covers.LoadSynchronous();
		AddMat = Game->Canvas.Shines.LoadSynchronous();
		TexelMat = Game->Canvas.Both.LoadSynchronous();
		White = Game->Canvas.White.LoadSynchronous();
	}
	for (UMaterialInterface* M : { AlphaMat.Get(), AddMat.Get(), TexelMat.Get() })
	{
		FSD2SceneGate::Precompile(M);
	}
	if (!AlphaMat || !AddMat || !TexelMat || !White)
	{
		UE_LOG(LogTemp, Warning, TEXT("SD2: DA_SD2_Game > Canvas has not everything a 2D screen is drawn with"));
	}
}

FString USD2PsxCanvasWidget::DescribePrims() const
{
	FString S;
	for (const FSD2PsxPrim& P : GetPrims())
	{
		if (P.Line.Num() > 0)
		{
			S += TEXT("line");
			for (const FSD2PsxPoint& L : P.Line)
			{
				S += FString::Printf(TEXT(" %g,%g/%02X%02X%02X"), L.At.X, L.At.Y, L.Colour.R, L.Colour.G, L.Colour.B);
			}
			S += FString::Printf(TEXT(" b%d z%d\n"), int32(P.Blend), P.Z);
			continue;
		}
		S += P.Texture ? P.Texture->GetName() : FString(TEXT("-"));
		if (P.bFree)
		{
			for (int32 k = 0; k < P.NumVerts; ++k)
			{
				S += FString::Printf(TEXT(" %g,%g/%g,%g"), P.Verts[k].X, P.Verts[k].Y, P.Texels[k].X, P.Texels[k].Y);
				S += P.bShaded ? FString::Printf(TEXT("/%02X%02X%02X"), P.Shades[k].R, P.Shades[k].G, P.Shades[k].B) : FString();
			}
		}
		else
		{
			S += FString::Printf(TEXT(" %g,%g %gx%g/%g,%g %gx%g"), P.Pos.X, P.Pos.Y, P.Size.X, P.Size.Y, P.UV.X, P.UV.Y, P.UVSize.X, P.UVSize.Y);
		}
		S += FString::Printf(TEXT(" %02X%02X%02X b%d z%d%s\n"), P.Colour.R, P.Colour.G, P.Colour.B, int32(P.Blend), P.Z, P.bRaw ? TEXT(" raw") : TEXT(""));
	}
	return S;
}

FSD2PsxPrim* USD2PsxCanvasWidget::AddSprite(TArray<FSD2PsxPrim>& Out, UTexture2D* Tex, float X, float Y, float U, float V, float W, float H,
	FColor Colour, ESD2PsxBlend Blend, int32 Z, bool bRaw, float ScaleX, float ScaleY)
{
	if (!Tex || W <= 0 || H <= 0)
	{
		return nullptr;
	}
	FSD2PsxPrim& P = Out.AddDefaulted_GetRef();
	P.Texture = Tex;
	P.Pos = FVector2f(X, Y);
	P.Size = FVector2f(W * ScaleX, H * ScaleY);
	P.UV = FVector2f(U, V);
	P.UVSize = FVector2f(W, H);
	P.Colour = Colour;
	P.bRaw = bRaw;
	P.Blend = Blend;
	P.Z = Z;
	P.Seq = Out.Num();
	return &P;
}

FSD2PsxPrim* USD2PsxCanvasWidget::AddQuad(TArray<FSD2PsxPrim>& Out, UTexture2D* Tex, float X, float Y, float W, float H, float U, float V,
	float UW, float VH, FColor Colour, ESD2PsxBlend Blend, int32 Z, bool bRaw)
{
	if (!Tex || W <= 0 || H <= 0)
	{
		return nullptr;
	}
	FSD2PsxPrim& P = Out.AddDefaulted_GetRef();
	P.Texture = Tex;
	P.Pos = FVector2f(X, Y);
	P.Size = FVector2f(W, H);
	P.UV = FVector2f(U, V);
	P.UVSize = FVector2f(UW, VH);
	P.Colour = Colour;
	P.bRaw = bRaw;
	P.Blend = Blend;
	P.Z = Z;
	P.Seq = Out.Num();
	return &P;
}

FSD2PsxPrim* USD2PsxCanvasWidget::AddPoly(TArray<FSD2PsxPrim>& Out, UTexture2D* Tex, const FVector2f (&Verts)[4], const FVector2f (&Texels)[4],
	FColor Colour, ESD2PsxBlend Blend, int32 Z, bool bRaw)
{
	if (!Tex)
	{
		return nullptr;
	}
	FSD2PsxPrim& P = Out.AddDefaulted_GetRef();
	P.Texture = Tex;
	P.bFree = true;
	for (int32 i = 0; i < 4; ++i)
	{
		P.Verts[i] = Verts[i];
		P.Texels[i] = Texels[i];
	}
	P.Colour = Colour;
	P.bRaw = bRaw;
	P.Blend = Blend;
	P.Z = Z;
	P.Seq = Out.Num();
	return &P;
}

FSD2PsxPrim* USD2PsxCanvasWidget::AddRect(TArray<FSD2PsxPrim>& Out, float X, float Y, float W, float H, FColor Colour, ESD2PsxBlend Blend, int32 Z)
{
	if (W <= 0 || H <= 0)
	{
		return nullptr;
	}
	FSD2PsxPrim& P = Out.AddDefaulted_GetRef();
	P.Texture = nullptr;
	P.Pos = FVector2f(X, Y);
	P.Size = FVector2f(W, H);
	P.Colour = Colour;
	P.Blend = Blend;
	P.Z = Z;
	P.Seq = Out.Num();
	return &P;
}

FSD2PsxPrim* USD2PsxCanvasWidget::AddShape(TArray<FSD2PsxPrim>& Out, TConstArrayView<FVector2f> Corners, TConstArrayView<FColor> Colours, ESD2PsxBlend Blend, int32 Z)
{
	const int32 Num = Corners.Num();
	if (Num < 3 || Num > UE_ARRAY_COUNT(FSD2PsxPrim::Verts) || Colours.IsEmpty())
	{
		return nullptr;
	}
	FSD2PsxPrim& P = Out.AddDefaulted_GetRef();
	P.bFree = true;
	P.NumVerts = Num;
	P.bShaded = Colours.Num() > 1;
	for (int32 i = 0; i < Num; ++i)
	{
		P.Verts[i] = Corners[i];
		P.Texels[i] = FVector2f::ZeroVector;
		P.Shades[i] = Colours[FMath::Min(i, Colours.Num() - 1)];
	}
	P.Colour = Colours[0];
	P.Blend = Blend;
	P.Z = Z;
	P.Seq = Out.Num();
	return &P;
}

FSD2PsxPrim& USD2PsxCanvasWidget::AddLine(TArray<FSD2PsxPrim>& Out, TArray<FSD2PsxPoint>&& Points, int32 Z, ESD2PsxBlend Blend)
{
	FSD2PsxPrim& P = Out.AddDefaulted_GetRef();
	P.Line = MoveTemp(Points);
	P.Blend = Blend;
	P.Z = Z;
	P.Seq = Out.Num();
	return P;
}

int32 USD2PsxCanvasWidget::AddText(TArray<FSD2PsxPrim>& Out, const USD2FontData* Font, const FString& Text, int32 X, int32 Y, FColor Colour, ESD2PsxBlend Blend,
	int32 Z, float Anchor)
{
	for (int32 At = 0; Font && At < Text.Len();)
	{
		if (const FSD2FontLetter* L = Font->Next(Text, At))
		{
			if (FSD2PsxPrim* P = AddSprite(Out, Font->Picture, X, Y, L->Corner.X, L->Corner.Y, L->Size.X, L->Size.Y, Colour, Blend, Z))
			{
				P->Anchor = Anchor;
			}
			X += Font->StepOf(*L);
		}
	}
	return X;
}

void USD2PsxCanvasWidget::CutOff(TArray<FSD2PsxPrim>& Prims, int32 First, const FBox2f& Area)
{
	for (int32 i = Prims.Num() - 1; i >= First; --i)
	{
		FSD2PsxPrim& P = Prims[i];
		if (P.bFree || P.Line.Num() > 0)
		{
			continue;
		}
		const FVector2f From = FVector2f::Max(P.Pos, Area.Min), To = FVector2f::Min(P.Pos + P.Size, Area.Max);
		if (To.X <= From.X || To.Y <= From.Y)
		{
			Prims.RemoveAt(i);
			continue;
		}
		const FVector2f Texels = P.UVSize / P.Size;
		P.UV += (From - P.Pos) * Texels;
		P.UVSize = (To - From) * Texels;
		P.Pos = From;
		P.Size = To - From;
	}
}

TArray<FSD2PsxPrim> USD2PsxCanvasWidget::PixelsOf(const FSD2PsxPrim& Line)
{
	// one pixel per step along the longer side; the colours go over into each other in the GPU's 5 bits
	TArray<FSD2PsxPrim> Out;
	for (int32 i = 1; i < Line.Line.Num(); ++i)
	{
		const FSD2PsxPoint& A = Line.Line[i - 1], & B = Line.Line[i];
		auto Pixel = [](const FVector2f& At) { return FIntPoint(FMath::RoundToInt32(At.X), FMath::RoundToInt32(At.Y)); };
		const FIntPoint From = Pixel(A.At), D = Pixel(B.At) - From;
		const int32 Steps = FMath::Max(FMath::Abs(D.X), FMath::Abs(D.Y));
		for (int32 s = 0; s <= Steps; ++s)
		{
			auto Along = [s, Steps](int32 First, int32 Last) { return Steps > 0 ? First + (Last - First) * s / Steps : First; };
			auto Level = [&Along](uint8 First, uint8 Last) { const int32 L = Along(First >> 3, Last >> 3); return uint8(L << 3 | L >> 2); };
			auto Near = [s, Steps](int32 First, int32 Way) { return Steps > 0 ? First + FMath::RoundToInt32(float(Way) * s / Steps) : First; };
			const FVector2f At(Near(From.X, D.X), Near(From.Y, D.Y));
			const FColor Colour(Level(A.Colour.R, B.Colour.R), Level(A.Colour.G, B.Colour.G), Level(A.Colour.B, B.Colour.B));
			FSD2PsxPrim* Last = s > 0 ? &Out.Last() : nullptr;
			if (Last && Last->Colour == Colour && D.Y == 0)
			{
				Last->Pos.X = FMath::Min(Last->Pos.X, At.X);
				Last->Size.X += 1.0f;
			}
			else if (Last && Last->Colour == Colour && D.X == 0)
			{
				Last->Pos.Y = FMath::Min(Last->Pos.Y, At.Y);
				Last->Size.Y += 1.0f;
			}
			else if (FSD2PsxPrim* P = AddRect(Out, At.X, At.Y, 1, 1, Colour, Line.Blend, Line.Z))
			{
				P->Anchor = Line.Anchor;
			}
		}
	}
	return Out;
}

void USD2PsxCanvasWidget::Sort(TArray<FSD2PsxPrim>& Prims)
{
	Prims.StableSort([](const FSD2PsxPrim& A, const FSD2PsxPrim& B) { return A.Z != B.Z ? A.Z > B.Z : A.Seq > B.Seq; });
}

UMaterialInstanceDynamic* USD2PsxCanvasWidget::Mid(UTexture2D* Tex, const FLinearColor& Mod, ESD2PsxBlend Blend, EColour Colour) const
{
	const bool bAdd = Blend == ESD2PsxBlend::Additive || Blend == ESD2PsxBlend::AddQuarter;
	UMaterialInterface* Base = bAdd ? AddMat.Get() : Blend == ESD2PsxBlend::ByTexel ? TexelMat.Get() : AlphaMat.Get();
	if (!Base || !Tex)
	{
		return nullptr;
	}
	const FString Key = FString::Printf(TEXT("%s|%s%d|%.5f,%.5f,%.5f,%.3f"), *Tex->GetName(), *Base->GetName(), int32(Colour), Mod.R, Mod.G, Mod.B, Mod.A);
	if (const TObjectPtr<UMaterialInstanceDynamic>* Found = Mids.Find(Key))
	{
		return Found->Get();
	}
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, const_cast<USD2PsxCanvasWidget*>(this));
	M->SetTextureParameterValue(TEXT("Tex"), Tex);
	M->SetVectorParameterValue(TEXT("Mod"), Mod);
	M->SetScalarParameterValue(TEXT("Flat"), float(Colour));
	const_cast<USD2PsxCanvasWidget*>(this)->Mids.Add(Key, M);
	return M;
}

int32 USD2PsxCanvasWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	const FVector2f Local = FVector2f(AllottedGeometry.GetLocalSize());
	if (Local.X <= 0.0f || Local.Y <= 0.0f)
	{
		return LayerId;
	}
	const float Scale = Local.Y / float(ScreenSize.Y);
	const FVector2f Zoom(bOverTheGame ? FMath::Min(Scale, Local.X / float(ScreenSize.X)) : Scale, Scale);
	const FVector2f Origin(bOverTheGame ? 0.0f : (Local.X - float(ScreenSize.X) * Scale) * 0.5f, 0.0f);
	const float Wider = bOverTheGame ? FMath::Max(0.0f, Local.X / Scale - float(ScreenSize.X)) : 0.0f;
	auto Place = [&](const FSD2PsxPrim& P, const FVector2f& At) { return Origin + FVector2f(At.X + Wider * P.Anchor, At.Y) * Zoom; };

	const FSlateRenderTransform& RT = AllottedGeometry.GetAccumulatedRenderTransform();
	if (!bOverTheGame)
	{
		// the whole viewport black (the PS1 border), then the screen clipped to its 4:3 area
		FSlateDrawElement::MakeBox(OutDrawElements, ++LayerId, AllottedGeometry.ToPaintGeometry(), &Black, ESlateDrawEffect::None, FLinearColor::Black);
		const FVector2f TL = RT.TransformPoint(Origin);
		const FVector2f BR = RT.TransformPoint(Origin + FVector2f(ScreenSize) * Scale);
		OutDrawElements.PushClip(FSlateClippingZone(FSlateRect(TL.X, TL.Y, BR.X, BR.Y)));
	}

	TArray<FSD2PsxPrim> Prims;
	Prims.Reserve(1024);
	BuildPrims(Prims);
	Sort(Prims);

	auto Draw = [&](const FSD2PsxPrim& P)
	{
		UTexture2D* Tex = P.Texture ? P.Texture : White.Get();
		if (!Tex)
		{
			return;
		}
		// GP0 colour -> material: textures modulate by colour / 128 (0x80 = x1, clamped at 31 in 5 bits), rects are the colour
		FLinearColor Mod = P.bShaded || (P.Texture && P.bRaw) ? FLinearColor(1, 1, 1, 1)
			: P.Texture ? FLinearColor(P.Colour.R / 128.0f, P.Colour.G / 128.0f, P.Colour.B / 128.0f, 1.0f)
			: FLinearColor(P.Colour.R / 255.0f, P.Colour.G / 255.0f, P.Colour.B / 255.0f, 1.0f);
		Mod.A = P.Blend == ESD2PsxBlend::Average ? 0.5f : P.Blend == ESD2PsxBlend::AddQuarter ? 0.25f : 1.0f;
		UMaterialInstanceDynamic* M = Mid(Tex, Mod, P.Blend, P.bShaded ? EColour::ComesWithTheCorners : P.Texture ? EColour::Tints : EColour::Is);
		if (!M)
		{
			return;
		}
		const float TW = Tex->GetSizeX(), TH = Tex->GetSizeY();
		FSlateBrush B;
		B.SetResourceObject(M);
		B.ImageSize = FVector2D(TW, TH);
		B.DrawAs = ESlateBrushDrawType::Image;
		if (P.bFree)
		{
			// a GP0 4-point polygon: two triangles (0 1 2) and (1 2 3) with affine texture coordinates like the GPU; or one with three
			const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(B);
			TArray<FSlateVertex> Verts;
			for (int32 k = 0; k < P.NumVerts; ++k)
			{
				Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(RT, Place(P, P.Verts[k]),
					FVector2f(P.Texels[k].X / TW, P.Texels[k].Y / TH), FVector2f(1.0f, 1.0f), P.bShaded ? CornerColour(P.Shades[k]) : FColor::White));
			}
			TArray<SlateIndex> Idx = { 0, 1, 2 };
			if (P.NumVerts > 3)
			{
				Idx.Append({ 1, 3, 2 });
			}
			FSlateDrawElement::MakeCustomVerts(OutDrawElements, ++LayerId, Handle, Verts, Idx, nullptr, 0, 0);
			return;
		}
		if (P.Texture)
		{
			B.SetUVRegion(FBox2f(FVector2f(P.UV.X / TW, P.UV.Y / TH), FVector2f((P.UV.X + P.UVSize.X) / TW, (P.UV.Y + P.UVSize.Y) / TH)));
		}
		FSlateDrawElement::MakeBox(OutDrawElements, ++LayerId,
			AllottedGeometry.ToPaintGeometry((P.Size + FVector2f(Wider * P.Widen, 0.0f)) * Zoom, FSlateLayoutTransform(Place(P, P.Pos))),
			&B, ESlateDrawEffect::None, FLinearColor::White);
	};
	// a slanted line from the middle of a pixel to the middle of another, a pixel wide; its edges fade over one pixel of the window
	auto Stroke = [&](const FSD2PsxPrim& P)
	{
		const FColor& C = P.Line[0].Colour;
		FLinearColor Mod(C.R / 255.0f, C.G / 255.0f, C.B / 255.0f, P.Blend == ESD2PsxBlend::Average ? 0.5f : P.Blend == ESD2PsxBlend::AddQuarter ? 0.25f : 1.0f);
		UMaterialInstanceDynamic* M = Mid(White, Mod, P.Blend, EColour::Is);
		if (!M)
		{
			return;
		}
		FSlateBrush B;
		B.SetResourceObject(M);
		const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(B);
		const FVector2f Middle(0.5f, 0.5f);
		const FVector2f From = Place(P, P.Line[0].At + Middle), To = Place(P, P.Line[1].At + Middle);
		const FVector2f Along = (To - From).GetSafeNormal();
		const FVector2f Aside(-Along.Y, Along.X);
		const float Half = Zoom.Y * 0.5f, Soft = 0.5f / FMath::Max(AllottedGeometry.Scale, UE_SMALL_NUMBER);
		const float Away[4] = { -Half - Soft, -Half + Soft, Half - Soft, Half + Soft };
		TArray<FSlateVertex> Verts;
		TArray<SlateIndex> Idx;
		for (int32 k = 0; k < 4; ++k)
		{
			const FColor Seen(255, 255, 255, k == 0 || k == 3 ? 0 : 255);
			for (const FVector2f& End : { From - Along * Half, To + Along * Half })
			{
				Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(RT, End + Aside * Away[k], FVector2f::ZeroVector, FVector2f(1.0f, 1.0f), Seen));
			}
			if (k > 0)
			{
				const SlateIndex At = SlateIndex(2 * k);
				Idx.Append({ SlateIndex(At - 2), SlateIndex(At - 1), At, SlateIndex(At - 1), SlateIndex(At + 1), At });
			}
		}
		FSlateDrawElement::MakeCustomVerts(OutDrawElements, ++LayerId, Handle, Verts, Idx, nullptr, 0, 0);
	};
	for (const FSD2PsxPrim& P : Prims)
	{
		if (P.Line.IsEmpty())
		{
			Draw(P);
			continue;
		}
		if (P.Line.Num() == 2 && P.Line[0].Colour == P.Line[1].Colour && P.Line[0].At.X != P.Line[1].At.X && P.Line[0].At.Y != P.Line[1].At.Y)
		{
			Stroke(P);
			continue;
		}
		for (const FSD2PsxPrim& Run : PixelsOf(P))
		{
			Draw(Run);
		}
	}

	if (!bOverTheGame)
	{
		OutDrawElements.PopClip();
	}
	return LayerId;
}

int32 USD2PsxCanvasWidget::PaintBlack(float HowMuch, const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const
{
	if (HowMuch > 0.0f)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, ++LayerId, AllottedGeometry.ToPaintGeometry(), &Black, ESlateDrawEffect::None,
			FLinearColor(0.0f, 0.0f, 0.0f, FMath::Min(HowMuch, 1.0f)));
	}
	return LayerId;
}

void USD2PsxCanvasCopy::Show(const USD2PsxCanvasWidget& Which)
{
	Shown = &Which;
	ScreenSize = Which.ScreenSize;
	bOverTheGame = Which.bOverTheGame;
}

void USD2PsxCanvasCopy::BuildPrims(TArray<FSD2PsxPrim>& Out) const
{
	if (Shown)
	{
		Out = Shown->GetPrims();
	}
}
