// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2FontData.h"
#include "SD2/Data/SD2FrontEndData.h"
#include "SD2/Core/SD2PsxCanvas.h"
#include "UObject/GCObject.h"
#include "SD2MenuCommon.generated.h"

/**
 *  The EXE/0001 (front end) 2D layer shared by the menu screens (RE/matchup_screen_findings.md): the screens' logic emits PS1
 *  primitives per 60 Hz menu frame (FSD2MenuCanvas, ordering-table depth + insertion order like the console), the menu sprite
 *  objects (FUN_800a7b50: position, 8.8 velocity / acceleration, life time, after-image trails), the menu background object
 *  (FUN_800aa268: scrolling side columns, the globe, the X / triangle prompts) and the pad with SD2's auto-repeat.
 *  What the screens look like is data: USD2FrontEndData (DA_SD2_FrontEnd).
 */
namespace SD2Menu
{
	/** flags of a GP0 colour word: raw texture (no modulation), semi-transparent (a picture that glows is added to what is behind it) */
	constexpr uint32 Raw = 0x1000000;
	constexpr uint32 Semi = 0x2000000;
	/** a picture in its own colours, as the sprite objects have it at first, and the same as a modulation */
	constexpr uint32 Plain = Raw | 0x606060;
	constexpr uint32 Full = 0x808080;
	/** the front end's screen */
	constexpr int32 ScreenWidth = 640;
	constexpr int32 ScreenHeight = 480;

	/** a colour word is 0x00BBGGRR and flags */
	inline FColor Ps1(uint32 C) { return FColor(C & 0xFF, (C >> 8) & 0xFF, (C >> 16) & 0xFF); }
	inline uint32 Word(const FColor& C, uint32 Flags = 0) { return uint32(C.R) | uint32(C.G) << 8 | uint32(C.B) << 16 | Flags; }
	inline uint32 Grey(int32 Level, uint32 Flags = 0) { return uint32(Level) * 0x010101 | Flags; }
	/** up to 128 and down again while a counter goes round (0..255) */
	inline int32 Triangle(int32 Count) { Count &= 0xFF; return Count > 0x80 ? 0x100 - Count : Count; }
	/** a colour that comes and goes with such a counter: between half of it and all of it (0x800C8BE0) */
	PRJSD_API uint32 Pulse(const FColor& Base, int32 Count);

	/** the size of a picture as it was imported, whatever is loaded of it */
	PRJSD_API FIntPoint SizeOf(const UTexture2D* Picture);
	inline int32 WidthOf(const USD2FontData* Font, const FString& Text) { return Font ? Font->WidthOf(Text) : 0; }
	/** where a text has to begin to stand in the middle of the screen */
	inline int32 Centred(const USD2FontData* Font, const FString& Text) { return (ScreenWidth - WidthOf(Font, Text)) >> 1; }
}

/** one primitive of a menu frame, in the front end's 640 x 480 screen */
struct FSD2MenuPrim
{
	UTexture2D* Tex = nullptr;      // null = a flat area
	int16 X = 0, Y = 0, W = 0, H = 0;
	int16 U = 0, V = 0, UW = 0, VH = 0;
	uint32 Colour = 0x808080;       // 0x00BBGGRR | SD2Menu::Raw | SD2Menu::Semi
	int32 Z = 0;                    // ordering-table depth (higher = drawn first; same depth: added later = drawn first)
	/** a free 4-point textured polygon (GP0 0x2C..0x2F): corners PX / PY with texels PU / PV (X..VH unused) */
	bool bPoly = false;
	/** a line that is neither level nor upright, from the first corner to the second */
	bool bLine = false;
	float PX[4] = {}, PY[4] = {}, PU[4] = {}, PV[4] = {};
	/** semi-transparency mode of a polygon (its own tpage word): 1 = B + F (the title planes), 0 = B / 2 + F / 2 (the
	 *  vertical text of FUN_800a8cd0, whose tpage carries no ABR bits) */
	uint8 Abr = 1;
	/** a flat rectangle whose colour is added to what is behind it */
	bool bShines = false;
};

/** The front end's data, loaded with everything in it, and what other assets name (menu labels, portraits, arenas, songs of shows). */
class PRJSD_API FSD2MenuArt : public FGCObject
{
public:
	/** once; false: the game has no front end */
	bool Load();
	bool IsLoaded() const { return Look != nullptr; }
	const USD2FrontEndData& operator*() const { return *Look; }
	const USD2FrontEndData* operator->() const { return Look; }

	/** something that is loaded when it is first asked for, and kept */
	template<class T> T* Load(const TSoftObjectPtr<T>& Asset) const { return Cast<T>(Keep(Asset.ToSoftObjectPath())); }
	/** the season's screens, loaded when they are first asked for, and kept; none: the game has no season */
	const USD2SeasonScreensData* LoadSeason();
	/** the same for those of CREATE A P.P.V. (whose card is the season's) */
	const USD2PpvScreensData* LoadPpv();
	/** the same for those of CREATE A STABLE and CREATE A MANAGER */
	const USD2TeamScreensData* LoadTeams();
	/** it is one of those that are added to what is behind them */
	bool Glows(const UTexture2D* Picture) const;

	virtual void AddReferencedObjects(FReferenceCollector& Collector) override;
	virtual FString GetReferencerName() const override { return TEXT("FSD2MenuArt"); }

private:
	TObjectPtr<const USD2FrontEndData> Look;
	TObjectPtr<const USD2SeasonScreensData> Season;
	TObjectPtr<const USD2PpvScreensData> Ppv;
	TObjectPtr<const USD2TeamScreensData> Teams;
	mutable TMap<FSoftObjectPath, TObjectPtr<UObject>> Kept;

	UObject* Keep(const FSoftObjectPath& Path) const;
};

/** a screen that another program has, too, is drawn there with that program's letters */
struct FSD2MenuLetters
{
	/** font -> the font to take instead (null: all are the screen's own). It belongs to a look the screens keep */
	const TMap<TObjectPtr<USD2FontData>, TObjectPtr<USD2FontData>>* Instead = nullptr;

	const USD2FontData* Of(const USD2FontData* Font) const
	{
		const TObjectPtr<USD2FontData>* Other = Instead ? Instead->Find(const_cast<USD2FontData*>(Font)) : nullptr;
		return Other ? Other->Get() : Font;
	}
};

/** collects one menu frame's primitives in insertion order (the widget sorts them like the ordering table) */
class PRJSD_API FSD2MenuCanvas
{
public:
	TArray<FSD2MenuPrim> Prims;
	/** OPTIONS shows what the screen's upper or lower edge cuts (FUN_800a561c, FUN_800a5e6c); the other menus leave such a picture or line of text out */
	bool bCutsAtTheEdge = false;
	FSD2MenuLetters Letters;
	int32 WidthOf(const USD2FontData* Font, const FString& S) const { return SD2Menu::WidthOf(Letters.Of(Font), S); }
	int32 Centred(const USD2FontData* Font, const FString& S) const { return SD2Menu::Centred(Letters.Of(Font), S); }

	void Reset() { Prims.Reset(); }
	/** FUN_800a80d4: a picture of its own at Y, H high, is on the screen (its bottom 5..479); OPTIONS (EXE/0010 FUN_800a561c): y <= 480, bottom >= 0 */
	bool Shows(int32 Y, int32 H) const
	{
		return bCutsAtTheEdge ? Y <= SD2Menu::ScreenHeight && Y + H >= 0 : uint32(Y + H - 5) < uint32(SD2Menu::ScreenHeight - 5);
	}
	/** a picture at its full size (GP0 0x64..0x67) */
	void Sprite(UTexture2D* Picture, int32 X, int32 Y, uint32 Colour, int32 Z);
	void Sprite(const FSD2MenuPictureLook& Look, uint32 Colour) { Sprite(Look.Picture, Look.Place.X, Look.Place.Y, Colour, Look.Depth); }
	/** a scaled textured quad (FUN_800d1674): the whole picture onto W x H */
	void Quad(UTexture2D* Picture, int32 X, int32 Y, int32 W, int32 H, uint32 Colour, int32 Z);
	/** FUN_800d8404: a flat rectangle (Semi in the colour = 50 % average) */
	void Rect(int32 X, int32 Y, int32 W, int32 H, uint32 Colour, int32 Z);
	/** the same, so far from its place */
	void Rect(const FSD2MenuBarLook& Look, FIntPoint By = FIntPoint::ZeroValue)
	{
		Rect(Look.Place.X + By.X, Look.Place.Y + By.Y, Look.Size.X, Look.Size.Y, SD2Menu::Word(Look.Colour, Look.bHalfTransparent ? SD2Menu::Semi : 0), Look.Depth);
	}
	/** a rectangle that is added to what is behind it */
	void Shine(int32 X, int32 Y, int32 W, int32 H, const FColor& Colour, int32 Z);
	/** FUN_800d8358: a 1-pixel line (only horizontal / vertical ones are used here), both ends included */
	void Line(int32 X0, int32 Y0, int32 X1, int32 Y1, uint32 Colour, int32 Z);
	/** across the whole screen, half transparent */
	void Line(const FSD2MenuLineLook& Look) { Rect(0, Look.Height, SD2Menu::ScreenWidth, Look.Thickness, SD2Menu::Word(Look.Colour, SD2Menu::Semi), Look.Depth); }
	/** FUN_800a88ec: one sprite per glyph, pen += glyph width */
	void Text(const USD2FontData* Font, const FString& S, int32 X, int32 Y, uint32 Colour, int32 Z);
	void Text(const FSD2MenuTextLook& Look, const FString& S) { TextAt(Look, S, Look.Place.X); }
	/** the same somewhere else on its line */
	void TextAt(const FSD2MenuTextLook& Look, const FString& S, int32 X)
	{
		Text(Look.Font, S, X, Look.Place.Y, SD2Menu::Word(Look.Colour, Look.bGlows ? SD2Menu::Semi : 0), Look.Depth);
	}
	/** FUN_800c13f4(slot, x, y, len, depth): a 2-pixel line from the colour table 0x800A2CD8 (len <= 0: vertical) */
	void Bar(int32 X, int32 Y, int32 Len, uint32 Colour, int32 Z);
	/** a GP0 4-point polygon (corners v0 v1 v2 v3, texels per corner); without a picture it is flat */
	void Poly(UTexture2D* Picture, const int32 (&XY)[8], const int32 (&UV)[8], uint32 Colour, int32 Z);
	/** FUN_800a8cd0: text read bottom to top (each glyph a quad turned 90 degrees left, h + Stretch wide), from (X, Y)
	 *  upwards; returns the y above the last glyph */
	int32 TextUp(const USD2FontData* Font, const FString& S, int32 X, int32 Y, uint32 Colour, int32 Z, int32 Stretch);
	/** a drawing area: cuts everything added since First to this rectangle (no flat polygons; a picture's left and right edges have to be upright) */
	void Clip(int32 First, int32 X, int32 Y, int32 W, int32 H);
	void Clip(int32 First, const FSD2MenuWindowLook& Window)
	{
		Clip(First, Window.Corner.X, Window.Corner.Y, Window.End.X - Window.Corner.X + 1, Window.End.Y - Window.Corner.Y + 1);
	}
};

/**
 *  The front end's message box (FUN_800c40f4 .. FUN_800c4e40) and the one that asks (FUN_800c4e7c .. FUN_800c5364): a title,
 *  a picture and some lines in a double frame that opens out of its middle, waits for Cross and closes into its middle. The
 *  screen behind it waits meanwhile.
 */
class PRJSD_API FSD2MenuBox
{
public:
	/** false: there is nothing in the message */
	bool Open(const FSD2MenuBoxLook& InLook, const FSD2MenuMessage& InMessage, TArray<ESD2MenuSound>& Sounds);
	/** more of its frames are to come */
	bool IsOpen() const { return Phase != EPhase::Closed; }
	/** once it is closed: which answer was chosen (0 = the first one, or a message was read) */
	int32 GetAnswer() const { return Answer; }
	/** it is open and waits for a button */
	bool IsWaiting() const { return Phase == EPhase::Waiting; }
	/** one menu frame with the new presses of the pad that answers */
	void Tick(uint16 Edge, TArray<ESD2MenuSound>& Sounds);
	/** it closes by itself, nothing is heard */
	void Close();
	/** the frame of the last Tick. bBeforeItMoves: the window is drawn before its frame goes on (0x800d29dc), so nothing of it is ever outside */
	void Draw(FSD2MenuCanvas& C, bool bBeforeItMoves = false) const;
	FString DebugState() const;

private:
	enum class EPhase : uint8 { Closed, Opening, Waiting, Closing };

	/** (both belong to the front end's data or a tournament's, which the screens keep) */
	const FSD2MenuBoxLook* Look = nullptr;
	const FSD2MenuMessage* Message = nullptr;
	EPhase Phase = EPhase::Closed;
	int32 T = 0;
	int32 Answer = 0;
	FIntRect Whole = FIntRect(0, 0, 0, 0);   // the box
	FIntRect Frame = FIntRect(0, 0, 0, 0);   // how far its frame has opened
	FIntRect Area = FIntRect(0, 0, 0, 0);    // what can be seen: the frame of the picture before

	/** the frame after T of so many pictures */
	void Show(int32 Of);
	bool IsThrough(int32 Of) const { return T >= FMath::Max(Of + 1, Look->WindowFrames); }
};

/** the pad (FUN_800cd804): pressed = new presses | auto-repeat (a step 18 frames after the press, then every 4) */
struct FSD2MenuPad
{
	uint16 Held = 0, Prev = 0, Pressed = 0, Repeat = 0;
	uint8 Count[16] = {};

	void Read(uint16 NewHeld);
	/** DAT_8010dad4 & ~DAT_8010dadc (edges only) */
	uint16 Edge() const { return Held & ~Prev; }
	/** edges | repeat */
	uint16 EdgeRepeat() const { return Pressed; }
	/** prime: buttons held now are not new presses next frame */
	void Prime(uint16 NowHeld) { Held = Prev = NowHeld; Pressed = Repeat = 0; FMemory::Memzero(Count); }
};

class FSD2MenuWorld;

/**
 *  An EXE/0001 object: registered in the update list by priority (FUN_800a7314: 0..7, lower first) and in the draw list
 *  in creation order (FUN_800a7270). Every frame FUN_800a62e4 -> FUN_800a6ba4 updates all objects (priority by
 *  priority, each list in creation order; objects created meanwhile are updated in the same pass when their list
 *  is still to come), then draws all of them in creation order.
 */
class PRJSD_API FSD2MenuObject
{
public:
	virtual ~FSD2MenuObject() {}
	int32 Prio = 7;
	bool bAlive = true;
	virtual void Update(FSD2MenuWorld& Wd) {}
	virtual void Draw(FSD2MenuWorld& Wd) {}
};

/** an object with a place on the screen (FUN_800c927c): FSD2MenuTween can move it and fade it, whatever it is */
class PRJSD_API FSD2MenuPlaced : public FSD2MenuObject
{
public:
	int32 X = 0, Y = 0, Z = 0;
	uint32 Colour = SD2Menu::Full;
	bool bVisible = true;
};

/** a line of text (FUN_800c930c, draw FUN_800c94c4) */
class PRJSD_API FSD2MenuText : public FSD2MenuPlaced
{
public:
	const USD2FontData* Font = nullptr;
	FString Text;
	virtual void Draw(FSD2MenuWorld& Wd) override;
};

/** a flat rectangle (FUN_800c9530, draw FUN_800c97a4) */
class PRJSD_API FSD2MenuBar : public FSD2MenuPlaced
{
public:
	int32 W = 0, H = 0;
	virtual void Draw(FSD2MenuWorld& Wd) override;
};

/** a menu sprite object (FUN_800a7b50 / FUN_800a7d84; update FUN_800a7f80, draw FUN_800a80d4): it stands outside the screen, in its
 *  own colours, until it is put somewhere */
class PRJSD_API FSD2MenuSprite : public FSD2MenuPlaced
{
public:
	UTexture2D* Picture = nullptr;
	int32 W = 0, H = 0;              // +0x20 / +0x24 (sprite size, or the quad size when bScaled)
	int32 VX = 0, VY = 0;            // +0x28 / +0x2C (8.8 px per frame)
	int32 AX = 0, AY = 0;            // +0x34 / +0x38
	bool bScaled = false;            // +0x44
	bool bMirrored = false;          // +0x4C bit 0x4000: left and right swapped (FUN_800d1320)
	int32 Counter = 0;               // +0x54
	int32 Life = 0;                  // +0x58 (0 = forever)
	bool bTrails = true;             // FUN_800a805c: after-images every 2nd frame while accelerating

	FSD2MenuSprite() { X = Y = 800; Z = 0x7F5; Colour = SD2Menu::Plain; }
	void SetPicture(UTexture2D* InPicture) { Picture = InPicture; const FIntPoint S = SD2Menu::SizeOf(Picture); W = S.X; H = S.Y; }
	/** to a place, where it stays */
	void Put(int32 InX, int32 InY, int32 InZ) { X = InX; Y = InY; Z = InZ; VX = VY = AX = AY = 0; }
	/** FUN_800c9950: centre the sprite on (CX, CY) */
	void Centre(int32 CX, int32 CY) { X = CX - (W >> 1); Y = CY - (H >> 1); }
	virtual void Update(FSD2MenuWorld& Wd) override;
	virtual void Draw(FSD2MenuWorld& Wd) override;
	void DrawSprite(FSD2MenuCanvas& C) const;
};

/** an after-image (FUN_800a8298 / FUN_800a8428): a copy of a sprite that loses Fade of its brightness a frame */
class PRJSD_API FSD2MenuTrail : public FSD2MenuObject
{
public:
	FSD2MenuSprite S;
	int32 Age = 0;
	int32 Fade = 1;
	/** only what is in here is seen of it */
	TOptional<FSD2MenuWindowLook> Window;

	FSD2MenuTrail() { Prio = 7; }
	virtual void Update(FSD2MenuWorld& Wd) override;
	virtual void Draw(FSD2MenuWorld& Wd) override;
};

/** FUN_800c9998 / FUN_800c9a1c: takes something of an object from From to To in Frames frames (priority 6), then dies */
class PRJSD_API FSD2MenuTween : public FSD2MenuObject
{
public:
	enum class EWhat : uint8
	{
		X, Y,
		/** how bright it is (FUN_800c9e88) */
		Grey,
		/** the same with the half-transparent bit, and at the end it is gone (FUN_800c9f38) */
		FadeOut,
	};
	TWeakPtr<FSD2MenuPlaced> Target;
	EWhat What = EWhat::X;
	int32 From = 0, To = 0, Frames = 30, T = 0;
	/** what comes next: runs with its last step */
	TFunction<void(FSD2MenuWorld&)> Then;

	FSD2MenuTween() { Prio = 6; }
	virtual void Update(FSD2MenuWorld& Wd) override;
};

/** the ball that shoots through a screen's heading and its glow (FUN_800aac88) */
struct FSD2MenuShot
{
	TSharedPtr<FSD2MenuSprite> Glow, Ball;

	void Start(FSD2MenuWorld& Wd, const FSD2MenuShotLook& Look);
	/** FUN_800aad98: they go, their after-images fade on */
	void Stop();
};

/** the screen's objects (the EXE/0001 object lists) and the frame being drawn */
class PRJSD_API FSD2MenuWorld
{
public:
	const USD2FrontEndData* Look = nullptr;
	/** how the background looks where it is not that of the menus */
	const FSD2MenuBackgroundLook* OwnBackground = nullptr;
	FSD2MenuCanvas* C = nullptr;
	/** the menu background object: created when EXE/0001 starts, so the first priority-6 object and the first drawn */
	struct FSD2MenuBackground* Bg = nullptr;
	TArray<TSharedPtr<FSD2MenuObject>> Objects;       // creation order

	template<class T> TSharedPtr<T> Spawn() { TSharedPtr<T> P = MakeShared<T>(); Objects.Add(P); return P; }
	/** a picture that is put somewhere later */
	TSharedPtr<FSD2MenuSprite> Sprite(UTexture2D* Picture, uint32 Colour = SD2Menu::Plain);
	TSharedPtr<FSD2MenuSprite> Sprite(UTexture2D* Picture, int32 X, int32 Y, int32 Z, uint32 Colour = SD2Menu::Plain);
	TSharedPtr<FSD2MenuSprite> Sprite(const FSD2MenuPictureLook& Where, uint32 Colour = SD2Menu::Plain) { return Sprite(Where.Picture, Where.Place.X, Where.Place.Y, Where.Depth, Colour); }
	TSharedPtr<FSD2MenuTween> Tween(const TSharedPtr<FSD2MenuPlaced>& Target, FSD2MenuTween::EWhat What, int32 From, int32 To, int32 Frames);
	/** FUN_800a8298: an after-image of S */
	TSharedPtr<FSD2MenuTrail> Trail(const FSD2MenuSprite& S);
	/** FUN_800aac08: an after-image moved by DY that fades faster, updated once right away */
	void Ghost(const FSD2MenuSprite& S, int32 DY);
	const FSD2MenuBackgroundLook& GetBackground() const { return OwnBackground ? *OwnBackground : Look->Background; }
	/** FUN_800a6ba4: every object is updated, by priority; dead ones are dropped */
	void Update();
	/** and drawn in creation order */
	void Draw();
	void Frame() { Update(); Draw(); }
	void Reset() { Objects.Reset(); }
};

/**
 *  A row of balls with a word on each (FUN_800b9a04 .. FUN_800bab14): the chosen one is big and glows. The VS screen's MATCH,
 *  RULES 1 and RULES 2, a tournament's MATCH, SKIP and EXIT; or a column with the words beside the balls: OPTIONS (EXE/0010,
 *  FUN_800ac568 .. FUN_800ad0e0).
 */
class PRJSD_API FSD2BallMenu
{
public:
	int32 Cursor = 0;

	/** the balls and these words, Step apart from Place on */
	void Build(FSD2MenuWorld& Wd, const FSD2BallMenuLook& InLook, TConstArrayView<UTexture2D*> Words, FIntPoint InPlace, FIntPoint InStep, int32 InDepth);
	int32 Num() const { return Labels.Num(); }
	void SetVisible(bool bVisible);
	/** what is special about an item: the cursor passes over it, or its ball stands for a place nobody has taken. It has a colour of its own then */
	enum class EMark : uint8 { None, Nowhere, Empty };
	void Mark(int32 Item, EMark Mark, const FColor& Colour = FColor());
	bool IsNowhere(int32 Item) const { return Marks.IsValidIndex(Item) && Marks[Item].Mark == EMark::Nowhere; }
	/** FUN_800ba5ec: everything on its place for the cursor */
	void Layout();
	/** FUN_800b9c8c / FUN_800b9d38: to the next one or the one before, round the ends (EXE/0009 0x800ac9a8, 0x800aca54: past those that lead nowhere) */
	void Go(int32 By, TArray<ESD2MenuSound>& Sounds);
	/** FUN_800ba980: they come in from the right; a column from below (FUN_800acf40) */
	void FlyIn(FSD2MenuWorld& Wd, int32 Frames, TArray<ESD2MenuSound>& Sounds);
	/** FUN_800bab14: they leave to the right; a column downwards (FUN_800ad0e0) */
	void FlyOut(int32 Frames, TArray<ESD2MenuSound>& Sounds);
	/** FUN_800b9c00: every frame, the glow */
	void Pulse();
	/** 0x800c8a80: something beside it has the buttons. The other balls and their words go dark, and the glow goes out */
	void Darken(const FColor& Ball, const FColor& Label);
	void Brighten();

private:
	const FSD2BallMenuLook* Look = nullptr;
	/** a ball that is not chosen, and the ring round it */
	TArray<TSharedPtr<FSD2MenuSprite>> Balls, Rings;
	TArray<TSharedPtr<FSD2MenuSprite>> Labels;
	TSharedPtr<FSD2MenuSprite> Glow, Chosen;
	FIntPoint Place = FIntPoint::ZeroValue;
	FIntPoint Step = FIntPoint::ZeroValue;
	int32 Depth = 0;
	uint8 GlowCount = 0;
	bool bGlows = true;
	/** the colours of those that are not chosen */
	uint32 OtherBall = SD2Menu::Full, OtherWord = SD2Menu::Full;
	struct FMark
	{
		EMark Mark = EMark::None;
		uint32 Colour = 0;
	};
	/** (none: every item is an ordinary one) */
	TArray<FMark> Marks;

	/** the sprites of an item */
	TArray<TSharedPtr<FSD2MenuSprite>> Of(int32 Item) const;
};

/** which prompts are shown: below or on the right, with or without the way back */
enum class ESD2MenuPrompts : uint8 { None, Below, BelowNoBack, OnTheRight, OnTheRightNoBack };

/**
 *  The menu background object (FUN_800aa268; update FUN_800aa8f8 + FUN_800aaae4): the two side columns (sliding in, then
 *  scrolling up a pixel a frame, getting darker and brighter in 256 frames), the globe (the other way round; hidden on the
 *  character select), the prompts, and the screen's name up the left side.
 */
struct PRJSD_API FSD2MenuBackground
{
	int32 Frame = 0;                 // +0x0C
	int32 Slide = 0;                 // +0x18: the columns are so far outside (0 .. minus their width)
	/** +0x1C: what they do about it */
	enum class EColumns : uint8 { Scroll, SlideIn, SlideOut };
	EColumns Columns = EColumns::Scroll;
	int32 Scroll = 0;                // the columns' y (0 .. -511)
	int32 Rest = 0;                  // so long they still wait before they go up
	bool bGlobe = true;
	bool bRightColumn = true;        // FUN_800aa8bc: a tournament's tree needs its place
	/** +0x3C: the screen's name drawn up the left side (FUN_800aaae4); cleared when the columns have slid out */
	FString Header;
	ESD2MenuPrompts Prompts = ESD2MenuPrompts::Below;
	int32 PromptLevel = 255;         // +0x20: how bright they are, but never brighter than their look says
	bool bPromptsGo = false;         // +0x24: they fade out
	/** debug: pin the columns' brightness and texture y (pixel comparisons) */
	int32 FreezeTint = -1, FreezeTop = 0;

	/** as it is when the front end starts (FUN_800aa268): the columns come in from the sides, the prompts light up */
	void Start(const FSD2MenuBackgroundLook& Look);
	/** where they were left outside they come in, else they stay */
	void BringColumns() { Columns = Slide != 0 ? EColumns::SlideIn : Columns; }
	/** it goes on as another screen left it */
	void GoOnFrom(const FSD2MenuBackground& Last) { Frame = Last.Frame; Scroll = Last.Scroll; Slide = Last.Slide; Columns = EColumns::Scroll; }
	/** the columns where they belong, at the start of their pictures */
	void ResetColumns() { Slide = Scroll = 0; Columns = EColumns::Scroll; }
	/** FUN_800aabcc: they come up from dark, or fade out */
	void FadePromptsIn() { bPromptsGo = false; PromptLevel = 0; }
	void FadePromptsOut() { bPromptsGo = true; PromptLevel = 255; }
	/** FUN_800aa8f8, and what FUN_800aaae4 does after it: the columns scroll up a pixel a frame once they are in */
	void Update(const FSD2MenuBackgroundLook& Look);
	/** its sprites: globe, prompts, columns */
	void Draw(const FSD2MenuBackgroundLook& Look, FSD2MenuCanvas& C) const;
};

/** Base widget of the menu screens: draws the current FSD2MenuCanvas on the PS1 canvas and plays the screens' sounds. */
UCLASS(Abstract)
class PRJSD_API USD2MenuScreenWidget : public USD2PsxCanvasWidget
{
	GENERATED_BODY()

public:

	USD2MenuScreenWidget(const FObjectInitializer& ObjectInitializer);

	/** the front end's data (loaded once); false: there is none */
	bool LoadArt() { return Art.Load(); }
	const FSD2MenuArt& GetArt() const { return Art; }

	void PlayMenuSound(ESD2MenuSound Id);
	/** what it has played since somebody emptied this (tests / probes) */
	TArray<ESD2MenuSound> Heard;

	/** nothing is on the screen until its next frame */
	void Blank() { Frame = FSD2MenuCanvas(); }

	/** the primitives of the last frame (tests / probes) as JSON lines */
	virtual FString DumpPrims() const { return Describe(Frame); }

protected:

	static FString Describe(const FSD2MenuCanvas& C);

	virtual void BuildPrims(TArray<FSD2PsxPrim>& Out) const override { AddFrame(Out, Frame); }
	void AddFrame(TArray<FSD2PsxPrim>& Out, const FSD2MenuCanvas& C) const;

	FSD2MenuArt Art;
	FSD2MenuCanvas Frame;
};
