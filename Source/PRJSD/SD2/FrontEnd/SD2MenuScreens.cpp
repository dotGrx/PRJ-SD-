// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2MenuScreens.h"
#include "SD2/Core/SD2Math.h"
#include "SD2/Data/SD2FontData.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Wrestler/SD2Locomotion.h"

using namespace SD2Menu;

// ================================================================================================================ objects

void FSD2MenuHeaderObj::Update(FSD2MenuWorld& Wd)
{
	// FUN_800aa108
	++Frame;
	FallY += Speed;
	Speed += Wd.GetBackground().LetterGain;
}

void FSD2MenuHeaderObj::Draw(FSD2MenuWorld& Wd)
{
	// FUN_800aa134: the placed letters from the bottom up, then the falling one; it lands when its next step would reach the
	// top of the stack
	const FSD2MenuBackgroundLook& Look = Wd.GetBackground();
	const FSD2MenuTextLook& Text = Own ? *Own : Look.Name;
	auto Write = [&](const FString& S, int32 Y) { return Wd.C->TextUp(Text.Font, S, Text.Place.X, Y, Word(Text.Colour, Semi), Own ? Own->Depth : Look.LetterDepth, Look.NameStretch); };
	const int32 Top = Write(Shown, Text.Place.Y);
	if (Falling != 0)
	{
		Write(FString(1, &Falling), FallY);
		if (Top <= FallY + Speed)
		{
			Shown.AppendChar(Falling);
			++Count;
			Falling = Count < Full.Len() ? Full[Count] : 0;
			FallY = Look.LettersFrom;
			Speed = Look.LetterSpeed;
		}
	}
}

void FSD2MenuHeaderObj::Start(const FSD2MenuBackgroundLook& Look, const FString& S)
{
	Full = S;
	Shown.Reset();
	Count = 0;
	FallY = Look.LettersFrom;
	Speed = Look.LetterSpeed;
	Falling = S.Len() > 0 ? S[0] : 0;
}

void FSD2MenuGhostText::Update(FSD2MenuWorld& Wd)
{
	// FUN_800a92fc
	if (Age < Wd.Look->Menus.Drum.GhostBrightness.Num())
	{
		++Age;
	}
	else
	{
		bAlive = false;
	}
}

void FSD2MenuGhostText::Draw(FSD2MenuWorld& Wd)
{
	// FUN_800a9348: the brightness of its age (table 0x800A0498), as much less as the entry is darker than its picture
	const FSD2DrumLook& Look = Wd.Look->Menus.Drum;
	const int32 Bright = Look.GhostBrightness.IsValidIndex(Age - 1) ? Look.GhostBrightness[Age - 1] : 0;
	if (bAlive && Bright > 0)
	{
		Wd.C->Text(Look.Font, S, X, Y, Grey(FMath::Min(0xFF, Bright * Level / 0x7F), Semi), Look.GhostDepth);
	}
}

// ---------------------------------------------------------------------------------------------------------------- wheel item

void FSD2WheelItem::Select()
{
	// FUN_800ae97c
	SetTarget(Look->Middle);
	if ((Flags & 4) == 0)
	{
		Orb->SetPicture(Look->ChosenBall);
		Glow->bVisible = true;
		FadeSpeed = -Look->LabelFade;
	}
	else
	{
		FadeSpeed = -Look->UnavailableFade;
	}
}

void FSD2WheelItem::Deselect()
{
	// FUN_800ae9f4
	SetTarget(Ring);
	if ((Flags & 4) == 0)
	{
		Orb->SetPicture(Look->Ball);
		Glow->bVisible = false;
		FadeSpeed = Look->LabelFade;
	}
	else
	{
		FadeSpeed = Look->UnavailableFade;
	}
}

void FSD2WheelItem::FlyOut()
{
	// FUN_800aeaa0: the chosen one flies out past its ring slot, the others away from the middle
	const bool bChosen = GoesToTheMiddle();
	const float DX = bChosen ? CurX - float(Ring.X) : float(Look->Middle.X) - CurX;
	const float DY = bChosen ? CurY - float(Ring.Y) : float(Look->Middle.Y) - CurY;
	TgtX = CurX - DX * Look->FlyApart;
	TgtY = CurY - DY * Look->FlyApart;
}

void FSD2WheelItem::PutBall(int32 X, int32 Y)
{
	Glow->Put(X, Y, Look->GlowDepth);
	Orb->Put(X + Look->BallPlace.X, Y + Look->BallPlace.Y, Look->BallDepth);
}

void FSD2WheelItem::Update(FSD2MenuWorld& Wd)
{
	// FUN_800ae2d8
	Frame = (Frame + 1) & 0xFFF;
	float SX = TgtX - CurX, SY = TgtY - CurY;
	const float Dist2 = SX * SX + SY * SY;
	if (Dist2 < 1.0f)
	{
		SX = SY = 0.0f;
	}
	else
	{
		const float Div = Dist2 < Look->NearSquared ? Look->ApproachNear : Look->Approach;
		SX /= Div;
		SY /= Div;
	}
	const int32 IX = int32(CurX + SX);
	const int32 IY = int32(CurY + SY);
	PutBall(IX, IY);
	Label->Put(IX + Look->LabelPlace.X, IY + Look->LabelPlace.Y, Look->LabelDepth);
	if (SX == 0.0f)
	{
		CurX = TgtX;
	}
	if (SY == 0.0f)
	{
		CurY = TgtY;
	}
	CurX += SX;
	CurY += SY;
	// the label fades in and out; a locked one ("???") never shows
	if (FadeSpeed != 0)
	{
		Level += FadeSpeed;
		Label->bVisible = Level >= Look->LeastBrightness && (Flags & 1) == 0;
		if (FadeSpeed > 0)
		{
			const int32 Cap = (Flags & 4) ? Look->UnavailableBrightness : Look->LabelBrightness;
			if (Level > Cap)
			{
				Level = Cap;
				FadeSpeed = 0;
			}
		}
		else if (Level < 0)
		{
			Level = 0;
			FadeSpeed = 0;
		}
		Label->Colour = Grey(Level, Semi);
	}
	if (SX == 0.0f && SY == 0.0f && Delay != 0)
	{
		--Delay;
	}
	if (CurX == float(Look->Middle.X) && CurY == float(Look->Middle.Y))
	{
		// in the middle: the name typed in, centred over a black half-transparent bar
		Typed = FMath::Min(Typed + 1, Name.Len());
		FString S = Name.Left(Typed);
		const FString& Locked = Wd.Look->Menus.Locked;
		if ((Flags & 1) && !Locked.IsEmpty())
		{
			for (TCHAR& Ch : S)
			{
				Ch = Ch == TEXT(' ') ? TEXT(' ') : Locked[Locked.Len() - 1];
			}
		}
		const int32 X = Centred(Look->NameFont, S), Y = IY - Look->NameUp;
		Wd.C->Text(Look->NameFont, S, X, Y, Word((Flags & 4) ? Look->UnavailableNameColour : Look->NameColour), 0);
		Wd.C->Rect(X - Look->NameMargin, Y, WidthOf(Look->NameFont, S) + 2 * Look->NameMargin, Look->NameBarHeight, Semi, 1);
	}
	else if (SX == 0.0f && SY == 0.0f && Delay == 0)
	{
		// on its ring slot: bobbing; SD2 moves the target too, so the orb gets the last frame's bob plus this frame's (the
		// label only the last frame's)
		Bob = (Bob + 1) & 0xFFF;
		int32 Sin = 0, Cos = 0;
		SD2::SinCos(Bob * Look->BobSpeed, Sin, Cos);
		const int32 Up = Sin * Look->Bob >> 12;
		CurY = TgtY = float(Ring.Y + Up);
		PutBall(IX, IY + Up);
	}
	Glow->Colour = Grey(Wd.Look->Glow.GetBrightness(Frame), Semi);
}

void FSD2MenuIris::Draw(FSD2MenuWorld& Wd)
{
	// FUN_800c662c
	const FSD2MenuStarLook& Look = Wd.Look->Menus.Star;
	if (T >= Look.Frames)
	{
		if (bCloses)
		{
			Wd.C->Rect(0, 0, ScreenWidth - 1, 0x1FF, 0, 0);          // it is shut: over everything
		}
		return;
	}
	auto Turned = [](FIntPoint P, int32 Angle)
	{
		// FUN_800c6364
		int32 S = 0, C = 0;
		SD2::SinCos(Angle, S, C);
		return FIntPoint(int16((P.X * C - P.Y * S) >> 12), int16((P.X * S + P.Y * C) >> 12));
	};
	const int32 From = bCloses ? Look.Radius : 0, To = bCloses ? 0 : Look.Radius;
	const FIntPoint Tip(0, From + ((To - From) * T * 0x100 / Look.Frames >> 8));
	const FIntPoint Right = Turned(FIntPoint(0, Look.Length), Look.HalfAngle) + Tip, Left(-Right.X, Right.Y);
	// FUN_800c63f8: each triangle split 3 times (midpoints), black flat triangles
	auto Half = [](FIntPoint A, FIntPoint B) { return FIntPoint(int16((A.X + B.X) >> 1), int16((A.Y + B.Y) >> 1)); };
	TFunction<void(FIntPoint, FIntPoint, FIntPoint, int32)> Split = [&](FIntPoint A, FIntPoint B, FIntPoint C, int32 Times)
	{
		if (Times == 0)
		{
			// GP0 vertices are 11-bit signed (wrap), and the GPU skips a polygon 1024+ wide or 512+ high
			auto Wrap = [](int32 V) { return ((V + 0x400) & 0x7FF) - 0x400; };
			const int32 XY[8] = { Wrap(A.X), Wrap(A.Y), Wrap(B.X), Wrap(B.Y), Wrap(C.X), Wrap(C.Y), Wrap(C.X), Wrap(C.Y) };
			const int32 UV[8] = {};
			const int32 W = FMath::Max3(XY[0], XY[2], XY[4]) - FMath::Min3(XY[0], XY[2], XY[4]);
			const int32 H = FMath::Max3(XY[1], XY[3], XY[5]) - FMath::Min3(XY[1], XY[3], XY[5]);
			if (W < 0x400 && H < 0x200)
			{
				Wd.C->Poly(nullptr, XY, UV, 0, Look.Depth);
			}
			return;
		}
		const FIntPoint AB = Half(A, B), BC = Half(B, C), CA = Half(C, A);
		Split(A, AB, CA, Times - 1);
		Split(AB, B, BC, Times - 1);
		Split(CA, BC, C, Times - 1);
		Split(AB, BC, CA, Times - 1);
	};
	const FIntPoint Centre(ScreenWidth / 2, ScreenHeight / 2);
	for (int32 i = 0; i < Look.Spikes; ++i)
	{
		auto Corner = [&](FIntPoint P) { return Turned(i > 0 ? Turned(P, (i << 12) / Look.Spikes) : P, T * Look.Turn) + Centre; };
		Split(Corner(Tip), Corner(Right), Corner(Left), 3);
	}
}

// ================================================================================================================ context

void FSD2MenuContext::Shoot()
{
	Shot.Start(World, ShotLook ? *ShotLook : (*Art)->Shot);
	Play(ESD2MenuSound::Whoosh);
}

void FSD2MenuContext::Underline(FSD2MenuCanvas& C, int32 Y)
{
	// FUN_800aadd8: the counter steps on every call
	const FSD2ListLook& L = Lists();
	++UnderlineCount;
	C.Rect(L.UnderlinePlace.X, Y + L.UnderlinePlace.Y, L.UnderlineSize.X, L.UnderlineSize.Y, Pulse(L.UnderlineColour, UnderlineCount * L.UnderlinePulse) | Semi, L.UnderlineDepth);
}

void FSD2MenuContext::Underline(FSD2MenuCanvas& C, const FSD2MenuBarLook& Look, int32 Speed, int32 Y)
{
	++UnderlineCount;
	C.Rect(Look.Place.X, Y + Look.Place.Y, Look.Size.X, Look.Size.Y, Pulse(Look.Colour, UnderlineCount * Speed) | (Look.bHalfTransparent ? Semi : 0), Look.Depth);
}

// ================================================================================================================ drum

void FSD2DrumMenu::Begin(FSD2MenuContext& Ctx, const TArray<FSD2FlowItem>& InItems, bool bMainMenu, const FString& BgHeader, int32 InCursor)
{
	// FUN_800ab264 (ctor) + the start of FUN_800ab528
	const FSD2DrumLook& Look = Ctx.Menus().Drum;
	Items = InItems;
	bMain = bMainMenu;
	Dir = Offset = N = Frame = Result = 0;
	NextHeader.Reset();
	HeaderObj.Reset();
	FSD2MenuBackground& Bg = *Ctx.Bg;
	Bg.BringColumns();
	Bg.Header = BgHeader;
	Bg.Prompts = bMain ? ESD2MenuPrompts::OnTheRightNoBack : ESD2MenuPrompts::OnTheRight;
	Up = Ctx.World.Sprite(Look.Up, Word(GetArrowColour(Ctx), Semi));
	Down = Ctx.World.Sprite(Look.Down, Word(GetArrowColour(Ctx), Semi));
	Cursor = Items.IsValidIndex(InCursor) ? InCursor : 0;
	Phase = EPhase::Intro;
	PhaseFrame = 0;
	N = Look.FlyFrames;
	if (!Ctx.bTransitionDone)
	{
		// FUN_800a5cdc: the first menu after EXE/0001 loaded opens behind the turning black star
		Ctx.bTransitionDone = true;
		Iris = Ctx.World.Spawn<FSD2MenuIris>();
		Phase = EPhase::Transition;
	}
}

FColor FSD2DrumMenu::GetArrowColour(const FSD2MenuContext& Ctx) const
{
	return ArrowColour.Get(Ctx.Menus().Drum.ArrowColour);
}

void FSD2DrumMenu::Draw(FSD2MenuContext& Ctx, FSD2MenuCanvas& C)
{
	// FUN_800ab9e8
	const FSD2DrumLook& Look = Ctx.Menus().Drum;
	const int32 Count = Items.Num();
	if (Count == 0)
	{
		return;
	}
	const int32 Off = Offset * Look.Step / Look.RollFrames, Slide = 2 * N * Look.FlySpeed;
	// the entry in the middle, then the one before it and the one behind it; one that moves leaves an after-image
	auto Entry = [&](int32 i, int32 Right, int32 Y, bool bMoves)
	{
		const FString S = Ctx.NameOf(Items[i].Flags, Items[i].Name);
		const FColor Colour = (Items[i].Flags & 4) ? Look.UnavailableColour : Look.Colour;
		const int32 X = (Right + ScreenWidth - WidthOf(Look.Font, S)) >> 1;
		C.Text(Look.Font, S, X, Y, Word(Colour), Look.Depth);
		if (bMoves)
		{
			const TSharedPtr<FSD2MenuGhostText> G = Ctx.World.Spawn<FSD2MenuGhostText>();
			G->S = S;
			G->X = X;
			G->Y = Y;
			G->Level = Colour.R;
		}
	};
	Entry(Cursor, Slide, Off + Look.Height, Off != 0 || Slide != 0);
	Entry((Cursor + Count - 1) % Count, 0, Off + Look.Height - Look.Step, Off != 0);
	Entry((Cursor + 1) % Count, 0, Off + Look.Height + Look.Step, Off != 0);
	// arrows: the one of the roll's direction bounces every 4 frames, one nearer; at rest both stand
	const int32 Jump = (Frame & 4) ? Look.ArrowJump : 0;
	auto Put = [](FSD2MenuSprite& S, const FSD2MenuPictureLook& At, int32 Lower, int32 Nearer) { S.Put(At.Place.X, At.Place.Y + Lower, At.Depth - Nearer); };
	if (Dir <= 0)
	{
		Put(*Down, Look.Down, Dir < 0 ? Jump : 0, Dir < 0 ? 1 : 0);
	}
	if (Dir >= 0)
	{
		Put(*Up, Look.Up, Dir > 0 ? -Jump : 0, Dir > 0 ? 1 : 0);
	}
	Up->Colour = Down->Colour = Pulse(GetArrowColour(Ctx), Frame * Look.ArrowPulse) | Semi;
	// the roll, then the cursor moves (Up = the entry above)
	if (Dir != 0)
	{
		Offset += Dir;
		if (Offset != 0)
		{
			if (FMath::Abs(Offset) != Look.RollFrames)
			{
				return;
			}
			Cursor = (Cursor - Dir + Count) % Count;
		}
		Dir = 0;
		Offset = 0;
	}
}

void FSD2DrumMenu::Leave(FSD2MenuContext& Ctx)
{
	// FUN_800ab528, every entry that isn't EXHIBITION: its name stays as a text of its own (FUN_800abf50) and fades out, and the star closes
	const FSD2DrumLook& Look = Ctx.Menus().Drum;
	const TSharedPtr<FSD2MenuText> Name = Ctx.World.Spawn<FSD2MenuText>();
	Name->Font = Look.Leaving.Font;
	Name->Text = Ctx.NameOf(Items[Cursor].Flags, Items[Cursor].Name);
	Name->X = Centred(Name->Font, Name->Text);
	Name->Y = Look.Leaving.Place.Y;
	Name->Z = Look.Leaving.Depth;
	Name->Colour = Word(Look.Leaving.Colour, Semi);
	Ctx.World.Tween(Name, FSD2MenuTween::EWhat::FadeOut, Look.Leaving.Colour.R, 0, Look.LeavingFrames);
	Iris = Ctx.World.Spawn<FSD2MenuIris>();
	Iris->bCloses = true;
	Phase = EPhase::Leaving;
	PhaseFrame = 0;
}

void FSD2DrumMenu::Tick(FSD2MenuContext& Ctx, FSD2MenuCanvas& C)
{
	const FSD2DrumLook& Look = Ctx.Menus().Drum;
	auto DoFrame = [&]()
	{
		// FUN_800ab4d0: (pad read by the caller) objects, the drum, the frame counter
		Ctx.World.Frame();
		Draw(Ctx, C);
		++Frame;
	};
	switch (Phase)
	{
	case EPhase::Transition:
		// FUN_800a5cdc: only the objects (pad, objects, flip), then the transition object goes
		Ctx.World.Frame();
		if (++PhaseFrame >= Ctx.Menus().Star.WaitFrames)
		{
			if (Iris)
			{
				Iris->bAlive = false;
				Iris.Reset();
			}
			Phase = EPhase::Intro;
			PhaseFrame = 0;
		}
		break;
	case EPhase::Intro:
		// the item comes in from the right
		N = Look.FlyFrames - PhaseFrame;
		if (PhaseFrame == Look.SoundFrame)
		{
			Ctx.Play(ESD2MenuSound::Drum);
		}
		DoFrame();
		if (++PhaseFrame >= Look.FlyFrames)
		{
			N = 0;
			Phase = EPhase::Main;
			PhaseFrame = 0;
		}
		break;
	case EPhase::Main:
	{
		DoFrame();
		const uint16 P = Ctx.Pad.EdgeRepeat(), E = Ctx.Pad.Edge();
		if (P & (SD2Pad::Down | SD2Pad::Up))
		{
			if (Dir == 0)
			{
				Ctx.Play(ESD2MenuSound::Move);
			}
			Dir = (P & SD2Pad::Down) ? -1 : 1;
		}
		if (Dir == 0)
		{
			if (E & SD2Pad::Cross)
			{
				const bool bCan = (Items[Cursor].Flags & 4) == 0;
				Ctx.Play(bCan ? ESD2MenuSound::Select : ESD2MenuSound::No);
				Result = bCan ? SD2Pad::Cross : Result;
			}
			if ((E & SD2Pad::Triangle) && !bMain)
			{
				Result = SD2Pad::Triangle;
				Ctx.Play(ESD2MenuSound::Back);
			}
		}
		if (Result == SD2Pad::Cross && Items[Cursor].bOwnScreen)
		{
			Leave(Ctx);
		}
		else if (Result != 0)
		{
			// the header the outro spells: the next drum's name (EXHIBITION), or with Triangle the one before (MAIN MENU)
			NextHeader = Result == SD2Pad::Cross ? Items[Cursor].Header : BackHeader;
			if (!NextHeader.IsEmpty())
			{
				Ctx.Bg->Header.Reset();
			}
			Phase = EPhase::Outro;
			PhaseFrame = 0;
		}
		break;
	}
	case EPhase::Outro:
	{
		// Cross: out to the left, Triangle: to the right; the header object from frame 1; the last frame repeats while a
		// letter is still falling
		if (PhaseFrame == 1 && !NextHeader.IsEmpty())
		{
			HeaderObj = Ctx.World.Spawn<FSD2MenuHeaderObj>();
			HeaderObj->Start((*Ctx.Art)->Background, NextHeader);
		}
		N = Result == SD2Pad::Cross ? -PhaseFrame : PhaseFrame;
		DoFrame();
		if (!(PhaseFrame == Look.FlyFrames - 1 && HeaderObj && HeaderObj->Busy()))
		{
			++PhaseFrame;
		}
		if (PhaseFrame >= Look.FlyFrames)
		{
			if (HeaderObj)
			{
				HeaderObj->bAlive = false;
			}
			Up->bAlive = false;
			Down->bAlive = false;
			Phase = EPhase::Finished;
		}
		break;
	}
	case EPhase::Leaving:
		// (the drum itself draws nothing any more, its arrows stay)
		Ctx.World.Frame();
		if (++PhaseFrame >= Ctx.Menus().Star.WaitFrames)
		{
			Iris.Reset();
			Phase = EPhase::Finished;
		}
		break;
	default:
		break;
	}
}

FString FSD2DrumMenu::DebugState() const
{
	return FString::Printf(TEXT("drum%s phase %d/%d cursor %d (%s) dir %d off %d n %d result 0x%X"), bMain ? TEXT(" main") : TEXT(""),
		int32(Phase), PhaseFrame, Cursor, Items.IsValidIndex(Cursor) ? *Items[Cursor].Name : TEXT("-"), Dir, Offset, N, Result);
}

// ================================================================================================================ list

void FSD2ListMenu::Begin(FSD2MenuContext& Ctx, const FString& SideHeader, int32 InCursor)
{
	// FUN_800abffc (ctor) + the start of FUN_800ac6f4; Items / Modes / bModes / TypeName / Picture / LabelRef set by the flow. In the season
	// FUN_800b5d70 and the start of FUN_800b614c
	const FSD2ListLook& Look = Ctx.Lists();
	Count = bModes ? Modes.Num() : Items.Num();
	N = Frame = Result = 0;
	Bullets.Reset();
	Sprite.Reset();
	Letters.Reset();
	if (bModes && Picture)
	{
		Sprite = Ctx.World.Sprite(Picture, Look.PicturePlace.X, Look.PicturePlace.Y, Look.PictureDepth);
		Sprite->bVisible = false;
	}
	for (int32 i = 0; i < Count; ++i)
	{
		Bullets.Add(Ctx.World.Sprite(Look.Ball.Picture));
	}
	Ctx.Bg->BringColumns();
	Ctx.Bg->Header = SideHeader;
	Glow = Ctx.World.Sprite(Look.Glow.Picture, Semi);
	Glow->bVisible = false;
	Cursor = (InCursor >= 0 && InCursor < Count) ? InCursor : 0;
	if (Bullets.IsValidIndex(Cursor))
	{
		Bullets[Cursor]->SetPicture(Look.ChosenBall);
	}
	Phase = EPhase::Intro;
	PhaseFrame = 0;
}

void FSD2ListMenu::Frame1(FSD2MenuContext& Ctx, FSD2MenuCanvas& C)
{
	// FUN_800ac694: the header (FUN_800ace04), the rows (FUN_800acf0c), then (pad read by the caller) the objects
	const FSD2ListLook& Look = Ctx.Lists();
	if (!TypeName.IsEmpty())
	{
		const bool bTitle = N == 0 || N > Look.TitleFrame;
		if (bTitle)
		{
			C.Text(Look.Title, TypeName);
		}
		if (Sprite)
		{
			Sprite->bVisible = bTitle;
		}
		if (N == 1)
		{
			Ctx.Shoot();
		}
	}
	// rows
	Glow->Colour = Grey((*Ctx.Art)->Glow.GetBrightness(Frame), Semi);
	const bool bBack = Phase == EPhase::Outro && Result == SD2Pad::Triangle;               // (then no row stays bright)
	const int32 SecondColumn = Look.Left + (bModes && Modes.IsValidIndex(LabelRef) ? WidthOf(Look.Font, Modes[LabelRef].Label1) + Look.ColumnGap : 0);
	for (int32 i = 0; i < Count; ++i)
	{
		const int32 F = Flags(i);
		const uint32 Colour = Word((F & 4) ? Look.UnavailableColour : i == Cursor && !bBack ? Look.ChosenColour : Look.Colour);
		const int32 Y = Look.Rows.GetHeight(i, Count, N);
		C.Text(Look.Font, bModes ? Modes[i].Label1 : Ctx.NameOf(F, Items[i].Name), Look.Left, Y, Colour, Look.Depth);
		if (bModes)
		{
			C.Text(Look.Font, Modes[i].Label2, SecondColumn, Y, Colour, Look.Depth);
		}
		Bullets[i]->Put(Look.Ball.Place.X, Y + Look.Ball.Place.Y, Look.Ball.Depth);
		if (i == Cursor && N == 0)
		{
			Glow->Put(Look.Glow.Place.X, Y + Look.Glow.Place.Y, Look.Glow.Depth);
			Glow->bVisible |= Phase == EPhase::Intro && !Look.bGlowWaits;
			Ctx.Underline(C, Y);
		}
	}
	if (N == 0 && NoteLook && !Note.IsEmpty())
	{
		C.Text(*NoteLook, Note);
	}
	Ctx.World.Frame();
	++Frame;
}

void FSD2ListMenu::Show(bool bVisible)
{
	for (const TSharedPtr<FSD2MenuSprite>& B : Bullets)
	{
		B->bVisible = bVisible;
	}
	Glow->bVisible = bVisible;
}

void FSD2ListMenu::Leave(int32 After)
{
	Show(true);
	Phase = EPhase::Outro;
	PhaseFrame = -After;
}

void FSD2ListMenu::Stay()
{
	Show(true);
	Result = 0;
	Phase = EPhase::Main;
}

void FSD2ListMenu::Go(FSD2MenuContext& Ctx, int32 By)
{
	// the glow leaves after-images on its row and, unless it goes round the end, halfway to the next one
	const FSD2ListLook& Look = Ctx.Lists();
	Bullets[Cursor]->SetPicture(Look.Ball.Picture);
	Cursor += By;
	Ctx.World.Ghost(*Glow, 0);
	if (Cursor < 0 || Cursor >= Count)
	{
		Cursor = Cursor < 0 ? Count - 1 : 0;
	}
	else
	{
		Ctx.World.Ghost(*Glow, By * (Look.Rows.GetStep(Count) / 2));
	}
	Bullets[Cursor]->SetPicture(Look.ChosenBall);
	Ctx.Play(ESD2MenuSound::Move);
}

void FSD2ListMenu::Tick(FSD2MenuContext& Ctx, FSD2MenuCanvas& C)
{
	const FSD2ListLook& Look = Ctx.Lists();
	switch (Phase)
	{
	case EPhase::Intro:
		// the rows close in, the ball shoots through the heading at N 1; without a header the drum's sound
		N = Look.Rows.Opening(PhaseFrame);
		if (TypeName.IsEmpty() && PhaseFrame == Ctx.Menus().Drum.SoundFrame)
		{
			Ctx.Play(ESD2MenuSound::Drum);
		}
		if (PhaseFrame == 1 && !FallingName.IsEmpty() && !Letters)
		{
			Letters = Ctx.World.Spawn<FSD2MenuHeaderObj>();
			Letters->Start((*Ctx.Art)->Background, FallingName);
		}
		Frame1(Ctx, C);
		if (Letters && PhaseFrame == Look.Rows.Frames - 1)
		{
			if (Letters->Busy())
			{
				break;
			}
			Letters->bAlive = false;
			Letters.Reset();
			Ctx.Bg->Header = FallingName;
		}
		if (++PhaseFrame >= Look.InFrames)
		{
			N = 0;
			Ctx.Shot.Stop();
			Glow->bVisible = true;
			Phase = EPhase::Main;
			PhaseFrame = 0;
		}
		break;
	case EPhase::Main:
	{
		Frame1(Ctx, C);
		const uint16 P = Ctx.Pad.EdgeRepeat(), E = Ctx.Pad.Edge();
		if (P & SD2Pad::Down)
		{
			Go(Ctx, 1);
		}
		if (P & SD2Pad::Up)
		{
			Go(Ctx, -1);
		}
		if (E & SD2Pad::Cross)
		{
			const bool bCan = (Flags(Cursor) & 4) == 0;
			Ctx.Play(bCan ? ESD2MenuSound::Select : ESD2MenuSound::No);
			Result = bCan ? SD2Pad::Cross : Result;
		}
		else if (E & SD2Pad::Triangle)
		{
			Ctx.Play(bNoWayBack ? ESD2MenuSound::No : ESD2MenuSound::Back);
			Result = bNoWayBack ? Result : SD2Pad::Triangle;
		}
		if (Result == SD2Pad::Cross && (Flags(Cursor) & 8))
		{
			Show(false);
			Phase = EPhase::Asks;
		}
		else if (Result != 0)
		{
			if (Result == SD2Pad::Cross && bModes)
			{
				// on to the character select: the columns slide out, the header goes
				Ctx.Bg->Columns = FSD2MenuBackground::EColumns::SlideOut;
				Ctx.Bg->Header.Reset();
			}
			Phase = EPhase::Outro;
			PhaseFrame = 0;
		}
		break;
	}
	case EPhase::Outro:
		// the rows drift apart
		N = Look.Rows.Closing(PhaseFrame - Look.OutDelay);
		Glow->bVisible = PhaseFrame < 0;
		Frame1(Ctx, C);
		if (++PhaseFrame >= Look.OutFrames)
		{
			for (TSharedPtr<FSD2MenuSprite>& B : Bullets) B->bAlive = false;
			Glow->bAlive = false;
			if (Sprite) Sprite->bAlive = false;
			Phase = EPhase::Finished;
		}
		break;
	default:
		break;
	}
}

FString FSD2ListMenu::DebugState() const
{
	FString Name = bModes ? (Modes.IsValidIndex(Cursor) ? Modes[Cursor].Label1 + TEXT("|") + Modes[Cursor].Label2 : FString())
		: (Items.IsValidIndex(Cursor) ? Items[Cursor].Name : FString());
	return FString::Printf(TEXT("%s phase %d/%d cursor %d (%s) n %d result 0x%X"), bModes ? TEXT("player list") : TEXT("list"), int32(Phase),
		PhaseFrame, Cursor, *Name, N, Result);
}

// ================================================================================================================ wheel

void FSD2SpecialWheel::Begin(FSD2MenuContext& Ctx, const TArray<FSD2FlowItem>& InItems, int32 InCursor)
{
	// FUN_800ad9b0 (ctor) + the start of FUN_800adc18
	const FSD2WheelLook& Look = Ctx.Menus().Wheel;
	Items = InItems;
	Objs.Reset();
	Result = 0;
	for (const FSD2FlowItem& Item : Items)
	{
		TSharedPtr<FSD2WheelItem> W = Ctx.World.Spawn<FSD2WheelItem>();
		W->Look = &Look;
		W->Flags = Item.Flags;
		W->Name = Item.Name;
		W->Ring = Item.Place;
		W->CurX = float(Look.Middle.X);
		W->CurY = float(Look.Middle.Y);
		W->TgtX = float(W->Ring.X);
		W->TgtY = float(W->Ring.Y);
		W->Delay = (Ctx.Rand() & 0xF) * Look.BobDelay / 0xF;
		W->Glow = Ctx.World.Sprite(Look.Glow, Semi);
		W->Glow->bVisible = false;
		W->Orb = Ctx.World.Sprite(Look.Ball, (W->Flags & 4) ? Word(Look.UnavailableColour, Semi) : Plain);
		W->Label = Ctx.World.Sprite(Item.Label, Semi);
		W->FadeSpeed = Look.LabelFade;
		Objs.Add(W);
	}
	Cursor = 0;
	if (Objs.Num())
	{
		Objs[0]->Select();
	}
	Ctx.Bg->Columns = FSD2MenuBackground::EColumns::SlideOut;
	Ctx.Bg->Header.Reset();
	if (Objs.IsValidIndex(InCursor))
	{
		Go(InCursor);
	}
	Ctx.Play(ESD2MenuSound::Whoosh);
	Phase = EPhase::Intro;
	PhaseFrame = 0;
}

void FSD2SpecialWheel::Go(int32 To)
{
	Objs[Cursor]->Deselect();
	Cursor = (To + Objs.Num()) % Objs.Num();
	Objs[Cursor]->Select();
}

void FSD2SpecialWheel::Tick(FSD2MenuContext& Ctx, FSD2MenuCanvas& C)
{
	const FSD2WheelLook& Look = Ctx.Menus().Wheel;
	auto DoFrame = [&]()
	{
		// FUN_800adfe8: (pad read by the caller) objects, then the title
		Ctx.World.Frame();
		C.Text(Look.Title, Title);
	};
	switch (Phase)
	{
	case EPhase::Intro:
		DoFrame();
		if (++PhaseFrame >= Look.InFrames)
		{
			Phase = EPhase::Main;
			PhaseFrame = 0;
		}
		break;
	case EPhase::Main:
	{
		DoFrame();
		const uint16 P = Ctx.Pad.EdgeRepeat(), E = Ctx.Pad.Edge();
		if (Objs.Num() == 0)
		{
			break;
		}
		if (P & SD2Pad::Up)
		{
			Go(Cursor + 1);
			Ctx.Play(ESD2MenuSound::Wheel);
		}
		if (P & SD2Pad::Down)
		{
			Go(Cursor - 1);
			Ctx.Play(ESD2MenuSound::Wheel);
		}
		if (Objs[Cursor]->AtTarget())
		{
			if (E & SD2Pad::Cross)
			{
				const bool bCan = (Items[Cursor].Flags & 4) == 0;
				Ctx.Play(bCan ? ESD2MenuSound::Select : ESD2MenuSound::No);
				Result = bCan ? SD2Pad::Cross : Result;
			}
			if (E & SD2Pad::Triangle)
			{
				Result = SD2Pad::Triangle;
				Ctx.Play(ESD2MenuSound::Back);
			}
		}
		if (Result != 0)
		{
			for (TSharedPtr<FSD2WheelItem>& W : Objs)
			{
				W->FlyOut();
			}
			Phase = EPhase::Outro;
			PhaseFrame = 0;
		}
		break;
	}
	case EPhase::Outro:
		DoFrame();
		if (++PhaseFrame >= Look.OutFrames)
		{
			for (TSharedPtr<FSD2WheelItem>& W : Objs)
			{
				W->Glow->bAlive = W->Orb->bAlive = W->Label->bAlive = false;
				W->bAlive = false;
			}
			Phase = EPhase::Finished;
		}
		break;
	default:
		break;
	}
}

FString FSD2SpecialWheel::DebugState() const
{
	const FSD2WheelItem* W = Objs.IsValidIndex(Cursor) ? Objs[Cursor].Get() : nullptr;
	return FString::Printf(TEXT("special phase %d/%d cursor %d (%s) at (%.1f, %.1f) result 0x%X"), int32(Phase), PhaseFrame, Cursor,
		Items.IsValidIndex(Cursor) ? *Items[Cursor].Name : TEXT("-"), W ? W->CurX : 0.f, W ? W->CurY : 0.f, Result);
}

// ================================================================================================================ records

void FSD2RecordsScreen::Begin(FSD2MenuContext& Ctx, const FString& SideHeader)
{
	// FUN_800ad32c: the rank table (its row count), the font object; the background: a slide in progress is reset to slide in
	// (FUN_800aa814(bg, 1), +0x1C = 2), the right-hand prompts (FUN_800aa654(bg, 0)), the drum's name up the left side
	N = Frame = Result = 0;
	Names.Reset();
	for (const FSD2MatchRecord& R : Records)
	{
		const USD2WrestlerData* Man = R.Wrestler.LoadSynchronous();
		Names.Add(Man ? Man->DisplayName : FString());
	}
	Ctx.Bg->BringColumns();
	Ctx.Bg->Prompts = ESD2MenuPrompts::OnTheRight;
	Ctx.Bg->Header = SideHeader;
	Phase = EPhase::Intro;
	PhaseFrame = 0;
}

void FSD2RecordsScreen::Frame1(FSD2MenuContext& Ctx, FSD2MenuCanvas& C)
{
	// FUN_800ad474: the header (FUN_800ad6c4), the rows (FUN_800ad794), the pad (read by the caller), the objects
	const FSD2ListLook& List = Ctx.Lists();
	const FSD2RecordsLook& Look = Ctx.Menus().Records;
	if (N == 0 || N > List.TitleFrame)
	{
		C.Text(List.Title, TypeName);
	}
	if (N == 1)
	{
		Ctx.Shoot();
	}
	// FUN_800ad794: the place steps only when the result differs from the row above (ties share a place)
	const int32 Count = Look.Places.Num();
	int32 Place = -1, Before = -1;
	for (int32 i = 0; i < Count; ++i)
	{
		const int32 Wins = Records.IsValidIndex(i) ? Records[i].Wins : 0;
		Place += Wins != Before ? 1 : 0;
		Before = Wins;
		const int32 Y = List.Rows.GetHeight(i, Count, N);
		auto Write = [&](const FString& S, int32 X) { C.Text(Look.Font, S, X, Y, Word(Look.Colour), Look.Depth); };
		Write(Look.Places.IsValidIndex(Place) ? Look.Places[Place] : FString(), Look.PlaceLeft);
		Write(FString::Printf(TEXT("%2d:"), Wins), Look.ResultLeft);
		Write(Names.IsValidIndex(i) ? Names[i] : FString(), Look.NameLeft);
	}
	Ctx.World.Frame();
	++Frame;
}

void FSD2RecordsScreen::Tick(FSD2MenuContext& Ctx, FSD2MenuCanvas& C)
{
	const FSD2MenuRowsLook& Rows = Ctx.Lists().Rows;
	const FSD2RecordsLook& Look = Ctx.Menus().Records;
	switch (Phase)
	{
	case EPhase::Intro:
		// FUN_800ad4d4: the rows close in (the ball at N 1); then FUN_800aad98 (the ball goes)
		N = Rows.Opening(PhaseFrame);
		Frame1(Ctx, C);
		if (++PhaseFrame >= Look.InFrames)
		{
			N = 0;
			Ctx.Shot.Stop();
			Phase = EPhase::Main;
			PhaseFrame = 0;
		}
		break;
	case EPhase::Main:
	{
		Frame1(Ctx, C);
		const uint16 E = Ctx.Pad.Edge();
		if (E & SD2Pad::Cross)
		{
			Ctx.Play(ESD2MenuSound::Select);
			Result = SD2Pad::Cross;
		}
		if (E & SD2Pad::Triangle)
		{
			Ctx.Play(ESD2MenuSound::Back);
			Result = SD2Pad::Triangle;
		}
		if (Result == SD2Pad::Cross)
		{
			// on to the select: the columns slide out (+0x1C = -2), the side header goes (FUN_800aa5e0(bg, 0))
			Ctx.Bg->Columns = FSD2MenuBackground::EColumns::SlideOut;
			Ctx.Bg->Header.Reset();
		}
		if (Result != 0)
		{
			Phase = EPhase::Outro;
			PhaseFrame = 0;
		}
		break;
	}
	case EPhase::Outro:
		N = Rows.Closing(PhaseFrame);
		Frame1(Ctx, C);
		if (++PhaseFrame >= Look.OutFrames)
		{
			Phase = EPhase::Finished;
		}
		break;
	default:
		break;
	}
}

FString FSD2RecordsScreen::DebugState() const
{
	return FString::Printf(TEXT("records phase %d/%d n %d result 0x%X rows %s"), int32(Phase), PhaseFrame, N, Result,
		*FString::JoinBy(Records, TEXT(" "), [](const FSD2MatchRecord& R) { return FString::Printf(TEXT("%s %d"), *R.Wrestler.GetAssetName(), R.Wins); }));
}

// ================================================================================================================ flow

void FSD2MenuFlow::Init(const FSD2MenuArt& Art, FSD2MenuBackground& Bg)
{
	Ctx.Art = &Art;
	Ctx.Bg = &Bg;
	Ctx.World.Look = &*Art;
	Ctx.World.Bg = &Bg;
}

FSD2MenuFlow::EScreen FSD2MenuFlow::ScreenOf(const USD2MatchMenu& Menu)
{
	return Menu.Style == ESD2MenuStyle::Drum ? EScreen::Drum : Menu.Style == ESD2MenuStyle::Wheel ? EScreen::Wheel : EScreen::List;
}

int32 FSD2MenuFlow::LoadingFrames(EScreen From, EScreen To) const
{
	const FSD2MenuPauses& Pauses = (*Ctx.Art)->Pauses;
	switch (To)
	{
	case EScreen::Drum: return From == EScreen::Drum ? Pauses.Drum : 0;
	case EScreen::Wheel: return Pauses.Wheel;
	case EScreen::CharSelect:                                // (the game mode holds the picture)
	case EScreen::Own: return 0;
	default: return From == EScreen::Wheel ? Pauses.WheelLeft : 0;
	}
}

int32 FSD2MenuFlow::FlagsOf(const USD2MatchMenu& Menu, const FSD2MatchMenuEntry& Entry) const
{
	if (!USD2GameData::IsUnlocked(Entry.UnlockedBy))
	{
		return 5;
	}
	return (Entry.LeadsSomewhere() && LeadsToAMatch(Entry)) || Ctx.bAllAvailable ? 0 : 4;
}

bool FSD2MenuFlow::LeadsToAMatch(const FSD2MatchMenuEntry& Entry) const
{
	if (!CanBeMade || (!Entry.Match && !Entry.Menu))
	{
		return true;
	}
	return Entry.Match ? CanBeMade(*Entry.Match) : Entry.Menu->Entries.ContainsByPredicate([this](const FSD2MatchMenuEntry& E) { return LeadsToAMatch(E); });
}

FString FSD2MenuFlow::SideHeader() const
{
	const int32 Last = Path.FindLastByPredicate([](const FStep& S) { return S.Screen == EScreen::Drum; });
	return Part.Menu ? Part.Name : Last != INDEX_NONE ? Path[Last].Menu->Title : FString();
}

void FSD2MenuFlow::BeginMainMenu(int32 Cursor)
{
	Path.Reset();
	Cursors.Reset();
	Part = FPart();
	Screen = EScreen::None;
	HoldFrames = 0;
	const USD2GameData* Game = USD2GameData::Get();
	if (Game && Game->MainMenu)
	{
		Path.Add({ ScreenOf(*Game->MainMenu), Game->MainMenu, nullptr });
		Cursors.Add(Game->MainMenu.Get(), Cursor);
		Begin();
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("SD2: DA_SD2_Game has no main menu"));
	}
}

void FSD2MenuFlow::BeginPart(const FPart& InPart)
{
	// EXE/0001 with 0x800960FF = 1
	check(InPart.Menu);
	Path.Reset();
	Cursors.Reset();
	Part = InPart;
	HoldFrames = 0;
	Path.Add({ ScreenOf(*Part.Menu), Part.Menu, nullptr });
	Begin();
}

void FSD2MenuFlow::ClosePart()
{
	// the end of the main loop (0x800a51d0): the background and the name along the side stay behind the star
	Iris = Ctx.World.Spawn<FSD2MenuIris>();
	Iris->bCloses = true;
	IrisFrames = 0;
	Screen = EScreen::Closes;
}

void FSD2MenuFlow::Open(const FStep& Step)
{
	HoldFrames = LoadingFrames(Screen, Step.Screen);
	Path.Add(Step);
	Begin();
}

void FSD2MenuFlow::Back()
{
	if (Path.Num() == 1 && Part.Menu)
	{
		ClosePart();
		return;
	}
	if (Path.Num() > 1)
	{
		Path.Pop();
	}
	if (Path.Num() > 0)
	{
		HoldFrames = LoadingFrames(Screen, Path.Last().Screen);
		Begin();
	}
}

void FSD2MenuFlow::Choose(const FSD2MatchMenuEntry& Entry)
{
	if (Entry.Menu)
	{
		Open({ ScreenOf(*Entry.Menu), Entry.Menu, nullptr });
	}
	else if (Entry.Match)
	{
		Open({ Entry.Match->HasRecords() ? EScreen::Records : EScreen::Players, nullptr, Entry.Match });
	}
	else if (Entry.Screen != ESD2MenuScreen::None)
	{
		Open({ EScreen::Own, nullptr, nullptr, Entry.Screen });
	}
	else
	{
		Begin();
	}
}

void FSD2MenuFlow::ChooseLine(int32 Line)
{
	// FUN_800ac6f4 / FUN_800ad4d4 left with Cross: the setup slots come from the line's seats (FSD2FrontEnd), the labels go to
	// the character select's header; the records screen has none
	Choice.Line = Line;
	Choice.Label1.Reset();
	Choice.Label2.Reset();
	if (Screen != EScreen::Records && Choice.Match && Choice.Match->LineUp)
	{
		Choice.Match->LineUp->MakeLabels(Line, Ctx.Menus().Words, Choice.Label1, Choice.Label2);
	}
}

TArray<FSD2MenuFlow::FStep> FSD2MenuFlow::FindWay(const USD2MatchTypeData* Match)
{
	const USD2GameData* Game = USD2GameData::Get();
	TArray<FStep> Way;
	TSet<const USD2MatchMenu*> Seen;
	TFunction<bool(const USD2MatchMenu*)> Find = [&](const USD2MatchMenu* Menu)
	{
		bool bKnown = false;
		if (Menu)
		{
			Seen.Add(Menu, &bKnown);
		}
		if (!Menu || bKnown)
		{
			return false;
		}
		Way.Add({ ScreenOf(*Menu), Menu, nullptr });
		for (const FSD2MatchMenuEntry& E : Menu->Entries)
		{
			if ((E.Match && E.Match == Match) || Find(E.Menu))
			{
				return true;
			}
		}
		Way.Pop();
		return false;
	};
	if (Match && Game)
	{
		Find(Game->MainMenu);
	}
	return Way;
}

bool FSD2MenuFlow::GoToSelect(const USD2MatchTypeData* Match, int32 Line)
{
	TArray<FStep> Way = FindWay(Match);
	if (Way.IsEmpty())
	{
		return false;
	}
	Way.Add({ Match->HasRecords() ? EScreen::Records : EScreen::Players, nullptr, Match });
	Part = FPart();
	Path = Way;
	Begin();
	ChooseLine(Line);
	Open({ EScreen::CharSelect, nullptr, Match });
	return true;
}

bool FSD2MenuFlow::GoToDrumOf(const USD2MatchTypeData* Match)
{
	TArray<FStep> Way = FindWay(Match);
	const int32 Last = Way.FindLastByPredicate([](const FStep& S) { return S.Screen == EScreen::Drum; });
	if (Last == INDEX_NONE)
	{
		return false;
	}
	Way.SetNum(Last + 1);
	Part = FPart();
	Path = Way;
	Cursors.Remove(nullptr);
	Begin();
	return true;
}

void FSD2MenuFlow::Begin()
{
	const FStep Step = Path.Last();
	Screen = Step.Screen;
	const USD2MatchMenu* Menu = Step.Menu;
	const UObject* Key = Menu;
	const int32* Kept = Cursors.Find(Key);
	const int32 Cursor = Kept ? *Kept : -1;
	// the header of the lists: the last list's own name, without one the match's
	auto Header = [this]()
	{
		const int32 i = Path.FindLastByPredicate([](const FStep& S) { return S.Screen == EScreen::List; });
		return i != INDEX_NONE ? Path[i].Menu->Title : Path.Last().Match ? Path.Last().Match->Title : FString();
	};
	switch (Screen)
	{
	case EScreen::Drum:
	case EScreen::Wheel:
	{
		TArray<FSD2FlowItem> Items;
		for (const FSD2MatchMenuEntry& E : Menu->Entries)
		{
			FSD2FlowItem& I = Items.AddDefaulted_GetRef();
			I.Flags = FlagsOf(*Menu, E);
			I.Name = E.Name;
			I.Header = E.Menu && E.Menu->Style == ESD2MenuStyle::Drum ? E.Menu->Title : FString();
			I.bOwnScreen = E.Screen != ESD2MenuScreen::None;
			I.Label = Ctx.Art->Load(E.Label);
			I.Place = E.Place;
		}
		if (Screen == EScreen::Wheel)
		{
			Wheel.Title = Menu->Title;
			Wheel.Begin(Ctx, Items, Cursor);
			break;
		}
		const bool bFirst = Path.Num() == 1 && !Part.Menu;
		Drum.BackHeader = Path.Num() > 1 && Path.Last(1).Menu ? Path.Last(1).Menu->Title : FString();
		Drum.ArrowColour = Part.Menu ? TOptional<FColor>(Part.ArrowColour) : TOptional<FColor>();
		if (bFirst)
		{
			Ctx.Bg->Prompts = ESD2MenuPrompts::OnTheRight;       // main loop state 7: FUN_800aa654(bg, 0)
		}
		Drum.Begin(Ctx, Items, bFirst, SideHeader(), Cursor);
		break;
	}
	case EScreen::List:
		List.Modes.Reset();
		List.Items.Reset();
		for (const FSD2MatchMenuEntry& E : Menu->Entries)
		{
			List.Items.Add({ FlagsOf(*Menu, E), E.Name });
		}
		List.bModes = false;
		List.TypeName = Header();
		List.Picture = nullptr;
		List.Begin(Ctx, SideHeader(), Cursor);
		break;
	case EScreen::Players:
	{
		Choice = FChoice();
		Choice.Match = Step.Match;
		Choice.Header = Header();
		List.Modes.Reset();
		List.Items.Reset();
		const USD2LineUpData* LineUp = Step.Match->LineUp;
		for (int32 i = 0; LineUp && i < LineUp->Lines.Num(); ++i)
		{
			FSD2ModeItem& M = List.Modes.AddDefaulted_GetRef();
			LineUp->MakeLabels(i, Ctx.Menus().Words, M.Label1, M.Label2);
			const bool bPadMissing = LineUp->Lines[i].Seats.ContainsByPredicate([this](const FSD2LineUpSeat& S) { return S.GetPad() >= 0 && !(ConnectedPads & (1 << S.GetPad())); });
			M.Flags = bPadMissing ? 4 : 0;
		}
		List.bModes = true;
		List.TypeName = Choice.Header;
		List.Picture = Ctx.Art->Load(Step.Match->Picture);
		List.LabelRef = LineUp ? LineUp->LabelColumnLine : 0;
		List.Begin(Ctx, SideHeader(), Cursor);
		break;
	}
	case EScreen::Records:
	{
		// SLOBBER KNOCKER: the records screen (FUN_800ad32c / FUN_800ad4d4) on the save's table (0x80093863)
		Choice = FChoice();
		Choice.Match = Step.Match;
		Choice.Header = Header();
		Records.Records = RecordsOf ? RecordsOf(*Step.Match) : Step.Match->Records;
		Records.TypeName = Choice.Header;
		Records.Begin(Ctx, SideHeader());
		break;
	}
	default:
		break;
	}
}

void FSD2MenuFlow::Tick(uint16 Held, FSD2MenuCanvas& C)
{
	Ctx.World.C = &C;
	Ctx.Pad.Read(Held);
	const USD2MatchMenu* Menu = Path.Num() > 0 ? Path.Last().Menu : nullptr;
	// a menu is left: its cursor is kept with Cross and forgotten with Triangle
	auto LeaveMenu = [this, Menu](int32 Result, int32 Cursor)
	{
		const UObject* Key = Menu;
		if (Result == SD2Pad::Triangle)
		{
			Cursors.Remove(Key);
			Back();
			return;
		}
		Cursors.Add(Key, Cursor);
		if (Path.Num() == 1 && !Part.Menu && OnMainMenuChoice)
		{
			OnMainMenuChoice(Cursor);
		}
		if (Menu && Menu->Entries.IsValidIndex(Cursor))
		{
			const FSD2MatchMenuEntry Entry = Menu->Entries[Cursor];
			Choose(Entry);
		}
		else
		{
			ChooseLine(Cursor);
			Open({ EScreen::CharSelect, nullptr, Choice.Match });
		}
	};
	switch (Screen)
	{
	case EScreen::Drum:
		Drum.Tick(Ctx, C);
		if (Drum.Phase == FSD2DrumMenu::EPhase::Finished)
		{
			LeaveMenu(Drum.Result, Drum.Cursor);
		}
		break;
	case EScreen::Wheel:
		Wheel.Tick(Ctx, C);
		if (Wheel.Phase == FSD2SpecialWheel::EPhase::Finished)
		{
			LeaveMenu(Wheel.Result, Wheel.Cursor);
		}
		break;
	case EScreen::List:
	case EScreen::Players:
		List.Tick(Ctx, C);
		if (List.Phase == FSD2ListMenu::EPhase::Finished)
		{
			LeaveMenu(List.Result, List.Cursor);
		}
		break;
	case EScreen::Records:
		Records.Tick(Ctx, C);
		if (Records.Phase == FSD2RecordsScreen::EPhase::Finished)
		{
			if (Records.Result == SD2Pad::Triangle)
			{
				Back();
			}
			else
			{
				ChooseLine(0);                                    // FUN_800ad4d4 with Cross: one wrestler, the one-panel select (0xE)
				Open({ EScreen::CharSelect, nullptr, Choice.Match });
			}
		}
		break;
	case EScreen::Closes:
		Ctx.World.Frame();
		if (++IrisFrames >= Ctx.Menus().Star.WaitFrames)
		{
			Iris.Reset();
			Screen = EScreen::Closed;
		}
		break;
	default:
		Ctx.World.Frame();
		break;
	}
}

FString FSD2MenuFlow::StageName() const
{
	switch (Screen)
	{
	case EScreen::Drum: return Path.Num() == 1 && !Part.Menu ? TEXT("mainmenu") : TEXT("exhibition");
	case EScreen::Wheel: return TEXT("special");
	case EScreen::List: return TEXT("manager");
	case EScreen::Players: return TEXT("players");
	case EScreen::CharSelect: return TEXT("charselect");
	case EScreen::Records: return TEXT("records");
	case EScreen::Own: return StaticEnum<ESD2MenuScreen>()->GetNameStringByValue(int64(Path.Last().Own)).ToLower();
	case EScreen::Closes:
	case EScreen::Closed: return TEXT("closes");
	default: return TEXT("none");
	}
}

FString FSD2MenuFlow::DebugState() const
{
	FString S = FString::Printf(TEXT("%s (%s"), *StageName(), *FString::JoinBy(Path, TEXT(" > "), [](const FStep& P)
	{
		return P.Menu ? P.Menu->GetName() : P.Match ? P.Match->GetName() : StaticEnum<ESD2MenuScreen>()->GetNameStringByValue(int64(P.Own));
	}));
	if (Choice.Match)
	{
		S += FString::Printf(TEXT(", %s line %d \"%s%s\""), *Choice.Header, Choice.Line, *Choice.Label1, *Choice.Label2);
	}
	S += TEXT(") | ");
	switch (Screen)
	{
	case EScreen::Drum: return S + Drum.DebugState();
	case EScreen::Wheel: return S + Wheel.DebugState();
	case EScreen::List:
	case EScreen::Players: return S + List.DebugState();
	case EScreen::Records: return S + Records.DebugState();
	default: return S;
	}
}

// ================================================================================================================ widget

USD2MenuFlowWidget::USD2MenuFlowWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void USD2MenuFlowWidget::Init()
{
	if (!bInit && LoadArt())
	{
		Flow.Init(Art, Bg);
		bInit = true;
	}
}

void USD2MenuFlowWidget::GameFrame(uint16 Pad)
{
	Init();
	if (!bInit)
	{
		return;
	}
	if (Flow.HoldFrames > 0)
	{
		--Flow.HoldFrames;                   // loading: nothing drawn, the picture stays
		return;
	}
	Frame.Reset();
	Flow.Ctx.Sounds.Reset();
	Flow.Tick(Pad, Frame);
	for (const ESD2MenuSound Id : Flow.Ctx.Sounds)
	{
		PlayMenuSound(Id);
	}
}
