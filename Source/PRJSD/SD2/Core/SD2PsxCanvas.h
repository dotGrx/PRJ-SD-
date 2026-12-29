// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SD2PsxCanvas.generated.h"

class UTexture2D;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class USD2FontData;

/** PS1 GPU blending of a primitive (GP0 semi-transparency bit + the E1 draw mode's ABR field) */
UENUM()
enum class ESD2PsxBlend : uint8
{
	Opaque,         // no semi-transparency (texel 0 is still transparent)
	Average,        // ABR 0: B/2 + F/2
	Additive,       // ABR 1: B + F
	AddQuarter,     // ABR 3: B + F/4
	ByTexel,        // ABR 1, but only for the texels that have the STP bit (alpha 128 in the picture); the others cover what is behind
};

/** a point of a shaded line: the pixel it goes through */
struct FSD2PsxPoint
{
	FVector2f At = FVector2f::ZeroVector;
	FColor Colour = FColor::Black;
};

/** one 2D primitive in PS1 screen pixels: a sprite / scaled textured quad, or a flat rectangle (texture null) */
struct FSD2PsxPrim
{
	UTexture2D* Texture = nullptr;
	FVector2f Pos = FVector2f::ZeroVector;      // top left
	FVector2f Size = FVector2f::ZeroVector;     // on screen
	FVector2f UV = FVector2f::ZeroVector;       // texels
	FVector2f UVSize = FVector2f::ZeroVector;   // texels
	FColor Colour = FColor(128, 128, 128);      // GP0 colour: modulation for textures (128 = x1), the colour itself for rects
	bool bRaw = false;                          // "raw texture": no modulation
	ESD2PsxBlend Blend = ESD2PsxBlend::Opaque;
	int32 Z = 0;                                // ordering table depth: higher is drawn first
	int32 Seq = 0;                              // insertion order (AddPrim prepends: later = drawn first in the same depth)
	/** over the game, on a window wider than the screen: 0 it keeps to the left side, 0.5 to the middle, 1 to the right */
	float Anchor = 0.5f;
	/** and how much of that a flat rectangle gets wider: 1 with Anchor 0 = it goes from side to side */
	float Widen = 0.0f;
	/** a free 4-point textured polygon (GP0 0x2C..0x2F: two triangles v0 v1 v2 and v1 v2 v3, affine texture mapping):
	 *  Pos / Size / UV / UVSize are unused, Verts / Texels hold the four corners */
	bool bFree = false;
	FVector2f Verts[4];
	FVector2f Texels[4];
	/** a free polygon without a picture: three or four corners, and with bShaded a colour in each of them that go over into each other
	 *  (GP0 0x20, 0x28, 0x30, 0x38), in between finer than in the console's five bits */
	int32 NumVerts = 4;
	bool bShaded = false;
	FColor Shades[4];
	/** lines from each of these points to the next, one pixel wide, their colours going over into each other (GP0 0x40..0x58): of the rest
	 *  only Blend, Z, Seq and Anchor count. A slanted line in one colour is a smooth stroke, not a stair of pixels */
	TArray<FSD2PsxPoint> Line;
};

/**
 *  A UMG widget that draws a PS1 screen the way the console's GPU did: sprites, scaled textured quads and flat
 *  rectangles on a fixed virtual screen (ScreenSize, e.g. 640 x 480 for the interlaced front end), ordered like a PS1
 *  ordering table, with the GPU's 5-bit colour math (texel x colour >> 7, 0x80 = x1, up to x2 with clamping; flat
 *  colours >> 3) and its semi-transparency modes done in display (gamma) space like the console. Textures are
 *  point-sampled like the console (no bilinear filtering). The screen keeps its 4:3 shape: it is scaled to the viewport
 *  height, centred, clipped, and the rest of the viewport is black - unless it is drawn over the game (bOverTheGame).
 *
 *  Subclasses add their primitives in BuildPrims every paint. Drawing goes through the three UI materials of
 *  USD2GameData::Canvas (one for opaque and average, one for additive primitives, one for pictures that have both) that take the
 *  texture (sRGB off: the raw PS1 colours) and the GP0 colour as parameters; one dynamic instance per texture / colour / blend is cached.
 */
UCLASS(Abstract)
class PRJSD_API USD2PsxCanvasWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** the PS1 screen in pixels (the GP1 display range of the screen being ported) */
	UPROPERTY(EditAnywhere, Category="SD2")
	FVector2D ScreenSize = FVector2D(640, 480);

	/** the game is behind it: nothing is blacked out, on a wider window everything goes to its side (FSD2PsxPrim::Anchor), a narrower one
	 *  squeezes it */
	UPROPERTY(EditAnywhere, Category="SD2")
	bool bOverTheGame = false;

	/** what it draws now, unsorted (testing) */
	TArray<FSD2PsxPrim> GetPrims() const { TArray<FSD2PsxPrim> Out; BuildPrims(Out); return Out; }
	/** the same as text, a line each: to compare two versions of a screen */
	FString DescribePrims() const;

	/** in the order they are drawn: deeper first; inside one depth the primitive added last is drawn first (AddPrim prepends) */
	static void Sort(TArray<FSD2PsxPrim>& Prims);

	/** the pixels of a line, as flat rectangles as long as the colour stays the same */
	static TArray<FSD2PsxPrim> PixelsOf(const FSD2PsxPrim& Line);

	/** helpers for BuildPrims; null: there is nothing to draw */
	static FSD2PsxPrim* AddSprite(TArray<FSD2PsxPrim>& Out, UTexture2D* Tex, float X, float Y, float U, float V, float W, float H,
		FColor Colour, ESD2PsxBlend Blend, int32 Z, bool bRaw = false, float ScaleX = 1.0f, float ScaleY = 1.0f);
	static FSD2PsxPrim* AddRect(TArray<FSD2PsxPrim>& Out, float X, float Y, float W, float H, FColor Colour, ESD2PsxBlend Blend, int32 Z);
	/** a textured quad: texels (U, V) + (UW, VH) stretched onto W x H screen pixels */
	static FSD2PsxPrim* AddQuad(TArray<FSD2PsxPrim>& Out, UTexture2D* Tex, float X, float Y, float W, float H, float U, float V, float UW, float VH,
		FColor Colour, ESD2PsxBlend Blend, int32 Z, bool bRaw = false);
	/** a free textured 4-point polygon (vertex order as GP0: v0 v1 v2 v3, triangles 0-1-2 and 1-2-3), texels per corner */
	static FSD2PsxPrim* AddPoly(TArray<FSD2PsxPrim>& Out, UTexture2D* Tex, const FVector2f (&Verts)[4], const FVector2f (&Texels)[4],
		FColor Colour, ESD2PsxBlend Blend, int32 Z, bool bRaw = false);
	/** a flat polygon of three or four corners (triangles 0-1-2 and 1-2-3): one colour, or one for each corner */
	static FSD2PsxPrim* AddShape(TArray<FSD2PsxPrim>& Out, TConstArrayView<FVector2f> Corners, TConstArrayView<FColor> Colours, ESD2PsxBlend Blend, int32 Z);
	static FSD2PsxPrim& AddLine(TArray<FSD2PsxPrim>& Out, TArray<FSD2PsxPoint>&& Points, int32 Z, ESD2PsxBlend Blend = ESD2PsxBlend::Opaque);
	/** a line of text; returns where the next letter would be */
	static int32 AddText(TArray<FSD2PsxPrim>& Out, const USD2FontData* Font, const FString& Text, int32 X, int32 Y, FColor Colour, ESD2PsxBlend Blend, int32 Z,
		float Anchor = 0.5f);

	/** of the pictures and rectangles from First on only what lies in this area stays */
	static void CutOff(TArray<FSD2PsxPrim>& Prims, int32 First, const FBox2f& Area);

protected:

	virtual void NativeOnInitialized() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	/** fill Out with this frame's primitives (any order: they are sorted by Z, then reverse insertion) */
	virtual void BuildPrims(TArray<FSD2PsxPrim>& Out) const {}

	/** the white pixel: for a flat polygon */
	UTexture2D* GetWhite() const { return White; }

	/** black over everything, 0..1: the end of an overridden NativePaint */
	int32 PaintBlack(float HowMuch, const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const;

private:

	/** what the colour of a primitive is to its picture (the materials' parameter Flat) */
	enum class EColour : uint8 { Tints, Is, ComesWithTheCorners };

	UMaterialInstanceDynamic* Mid(UTexture2D* Tex, const FLinearColor& Mod, ESD2PsxBlend Blend, EColour Colour) const;

	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<UMaterialInstanceDynamic>> Mids;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> AlphaMat;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> AddMat;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> TexelMat;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> White;

	FSlateColorBrush Black = FSlateColorBrush(FLinearColor::White);
};

/** Shows what another of these screens shows, in a size of its own: the HUD in the picture that the screens of an arena show. */
UCLASS()
class PRJSD_API USD2PsxCanvasCopy : public USD2PsxCanvasWidget
{
	GENERATED_BODY()

public:

	void Show(const USD2PsxCanvasWidget& Which);

protected:

	virtual void BuildPrims(TArray<FSD2PsxPrim>& Out) const override;

private:

	UPROPERTY(Transient)
	TObjectPtr<const USD2PsxCanvasWidget> Shown;
};
