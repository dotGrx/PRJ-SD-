// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/HUD/SD2PauseMenu.h"
#include "SD2/Core/SD2Rng.h"
#include "SD2/Data/SD2FontData.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2HudData.h"
#include "SD2/Data/SD2PauseData.h"
#include "SD2/Input/SD2Pads.h"
#include "SD2/Match/SD2MatchGameMode.h"
#include "SD2/Wrestler/SD2Fighter.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"

namespace
{
	/** what lies in front of what (SD2's ordering table) */
	namespace PauseDepth
	{
		enum : int32
		{
			WindowEdge = 0,
			Front = 2,
			Balls = 3,
			WindowFill = 5,
			Shines = 6,
			Bar = 7,
			Lines = 8,
			Back = 10,
		};
	}

	constexpr int32 AnswersYes = 0, AnswersNo = 1;

	/** something that is so bright, as a colour */
	FColor Lit(const FLinearColor& Tint, float Bright)
	{
		auto Level = [Bright](float Part) { return uint8(FMath::Clamp(FMath::RoundToInt32(Part * Bright), 0, 255)); };
		return FColor(Level(Tint.R), Level(Tint.G), Level(Tint.B));
	}

	void Words(const USD2PauseData& Look, const FSD2PauseText& What, const FIntPoint& From, const FColor& Colour, int32 Depth, TArray<FSD2PsxPrim>& Out)
	{
		USD2PsxCanvasWidget::AddText(Out, Look.Font, What.Text, From.X + What.Corner.X, From.Y + What.Corner.Y, Colour, ESD2PsxBlend::ByTexel, Depth);
	}

	/** the four lines round a square (FUN_8001458C); its corners in the PS1's order: 0 1 over 2 3 */
	void Outline(const FVector2f (&Corners)[4], float Out, const FColor& Colour, ESD2PsxBlend Blend, int32 Depth, TArray<FSD2PsxPrim>& Prims)
	{
		const FVector2f By(Out, Out);
		for (const FIntPoint Ends : { FIntPoint(0, 1), FIntPoint(1, 3), FIntPoint(0, 2), FIntPoint(2, 3) })
		{
			USD2PsxCanvasWidget::AddLine(Prims, { { Corners[Ends.X] + By, Colour }, { Corners[Ends.Y] + By, Colour } }, Depth, Blend);
		}
	}
}

// ---------------------------------------------------------------------------------------------- who has it

/** a player drives him, and he is in the match now */
static bool IsPlayed(const FSD2Fighter& Man)
{
	return (Man.Flags & SD2Flags::Solid) != 0 && (Man.bHuman || Man.bHumanSlot);
}

int32 FSD2PauseMenu::WhoPauses(TConstArrayView<FSD2Fighter*> Men, const FSD2MatchPads& Pads)
{
	auto Asks = [&Pads](int32 Pad) { return (Pads.GetPressed(Pad) & SD2Pad::Start) != 0; };
	for (int32 i = 0; i < Men.Num(); ++i)
	{
		const FSD2Fighter* Man = Men[i];
		if (Man && i == 0 && (!Pads.IsConnected(0) || Asks(0)))
		{
			return 0;                                             // the first pad always can, whoever stands in the first place
		}
		if (Man && IsPlayed(*Man) && (!Pads.IsConnected(Man->PadIndex) || (Asks(Man->PadIndex) && Man->Decided == SD2Defeat::None)))
		{
			return Man->PadIndex;
		}
	}
	return INDEX_NONE;
}

int32 FSD2PauseMenu::FindMissingPad(TConstArrayView<FSD2Fighter*> Men, const FSD2MatchPads& Pads)
{
	for (int32 i = 0; i < Men.Num(); ++i)
	{
		const FSD2Fighter* Man = Men[i];
		if (Man && i == 0 && !Pads.IsConnected(0))
		{
			return 0;
		}
		if (Man && IsPlayed(*Man) && !Pads.IsConnected(Man->PadIndex))
		{
			return Man->PadIndex;
		}
	}
	return INDEX_NONE;
}

// ---------------------------------------------------------------------------------------------- how it goes on

void FSD2PauseMenu::Open(const USD2PauseData& Look, int32 Pad, FSD2Rng& Rng)
{
	*this = FSD2PauseMenu();
	Owner = Pad;
	Bright.SetNum(Look.Lines.Num());
	// (FUN_80014F74: each line draws lots for something that is never shown. The match goes on with the numbers after those)
	constexpr int32 LotsOfALine = 16;
	for (int32 i = 0; i < LotsOfALine * Look.Lines.Num(); ++i)
	{
		Rng.Next();
	}
}

void FSD2PauseMenu::Fade(FMoving& Brightness, bool bUp, int32 Steps)
{
	Brightness.Go(FMath::Clamp(Brightness.Is + (bUp ? 1.0f : -1.0f), 0.0f, float(Steps)));
}

void FSD2PauseMenu::Choose(int32 NewLine)
{
	if (NewLine != Line)
	{
		Line = NewLine;                                           // FUN_80014F48: it starts from the dark
		ChosenFor.Cut(0.0f);
		Bright[Line].Cut(0.0f);
	}
}

const FSD2PauseQuestion& FSD2PauseMenu::QuestionOf(const USD2PauseData& Look, const FSD2PauseLine& Of)
{
	return Of.Does == ESD2PauseDoes::LeavesTheMatch ? Look.Leave : Look.Option;
}

void FSD2PauseMenu::Ask(const USD2PauseData& Look)
{
	const FSD2PauseLine& Asks = Look.Lines[Line];
	FQuestion& Q = Question.Emplace();
	Q.Line = Line;
	Q.Answer = Asks.Does == ESD2PauseDoes::SetsAnOption && USD2GameData::GetOptions().GetSwitch(Asks.Option) ? AnswersYes : AnswersNo;
}

FSD2PauseMenu::EResult FSD2PauseMenu::Step(const USD2PauseData& Look, TConstArrayView<FSD2Fighter*> Men, const FSD2MatchPads& Pads,
	TFunctionRef<void(const FSD2SoundCue&)> Play)
{
	if (LeavesIn > 0)
	{
		return --LeavesIn > 0 ? EResult::Stays : EResult::TheMatchIsLeft;
	}
	if (Steps == Look.HeardFrom)
	{
		Play(Look.Opens);
	}
	if (Steps >= Look.ListensFrom && !Question && Look.Lines.IsValidIndex(Line))
	{
		const uint16 Pressed = Pads.GetPressed(Owner), Again = Pressed | Pads.GetPlayersPressed(Owner);
		const bool bChosen = (Pressed & SD2Pad::Cross) != 0;
		if ((Pressed & SD2Pad::Start) || (bChosen && Look.Lines[Line].Does == ESD2PauseDoes::GoesOn))
		{
			Play(Look.Chosen);
			Owner = FindMissingPad(Men, Pads);
			if (Owner < 0)
			{
				Play(Look.Closes);
				return EResult::TheMatchGoesOn;
			}
		}
		else if (bChosen)
		{
			Play(Look.Chosen);
			Ask(Look);
			Play(Look.Opens);
		}
		else if (Again & (SD2Pad::Up | SD2Pad::Down))
		{
			const int32 Num = Look.Lines.Num();
			Choose((Line + (Again & SD2Pad::Up ? Num - 1 : 1)) % Num);
			Play(Look.AnotherLine);
		}
	}
	bPadIsMissing = !Pads.IsConnected(Owner);
	if (Question && StepQuestion(Look, Pads, Play))
	{
		// nothing moves any more
		ChosenFor.Cut(ChosenFor.Is);
		for (FMoving& B : Bright)
		{
			B.Cut(B.Is);
		}
		LeavesIn = Look.WaitsToLeave;
		return LeavesIn > 0 ? EResult::Stays : EResult::TheMatchIsLeft;
	}
	ChosenFor.Go(ChosenFor.Is + 1.0f);
	for (int32 i = 0; i < Bright.Num(); ++i)
	{
		Fade(Bright[i], i == Line, Look.GreySteps);
	}
	++Steps;
	return EResult::Stays;
}

bool FSD2PauseMenu::StepQuestion(const USD2PauseData& Look, const FSD2MatchPads& Pads, TFunctionRef<void(const FSD2SoundCue&)> Play)
{
	FQuestion& Q = *Question;
	for (int32 i : { AnswersYes, AnswersNo })
	{
		Fade(Q.Bright[i], i == Q.Answer, Look.GreySteps);
	}
	Q.bReadable = Q.Window.State == FWindow::EState::IsOpen;
	Q.Window.Step(Look.Window, [&] { Play(Look.Closes); });
	if (Q.Window.State == FWindow::EState::IsOpen)
	{
		const uint16 Pressed = Pads.GetPressed(Owner);
		if (Pressed & SD2Pad::Cross)
		{
			const FSD2PauseLine& Asks = Look.Lines[Q.Line];
			if (Asks.Does == ESD2PauseDoes::LeavesTheMatch)
			{
				Q.bYes = Q.Answer == AnswersYes;
			}
			else if (USD2DataSubsystem* Data = GEngine ? GEngine->GetEngineSubsystem<USD2DataSubsystem>() : nullptr)
			{
				Data->SetOption(Asks.Option, Q.Answer == AnswersYes);
			}
			Play(Look.Chosen);
			Q.Window.State = FWindow::EState::Closes;
		}
		else if (Pressed & (SD2Pad::Up | SD2Pad::Down))
		{
			Play(Look.AnotherAnswer);
			Q.Answer = Q.Answer == AnswersYes ? AnswersNo : AnswersYes;
		}
		else if (Pressed & SD2Pad::Triangle)
		{
			Play(Look.TakenBack);
			Q.Window.State = FWindow::EState::Closes;
		}
		if (!Pads.IsConnected(Owner))
		{
			Q.Window.State = FWindow::EState::Closes;
		}
	}
	if (Q.Window.State != FWindow::EState::IsGone)
	{
		return false;
	}
	Play(Look.Closes);
	const bool bLeave = Q.bYes;
	Question.Reset();
	return bLeave;
}

void FSD2PauseMenu::FWindow::Step(const FSD2PauseWindow& Look, TFunctionRef<void()> StartsToClose)
{
	const float Whole = Look.GrowsIn + Look.OpensIn;
	Glows.Go(Glows.Is + 1.0f);
	if (State == EState::Closes)
	{
		if (Size.Is >= Whole)
		{
			StartsToClose();
		}
		Size.Go(Size.Is - 1.0f);
		State = Size.Is <= Look.GrowsIn - FMath::Max(Look.Rests, 0) ? EState::IsGone : State;
		return;
	}
	Size.Go(FMath::Min(Size.Is + 1.0f, Whole));
	if (State == EState::Opens && Size.Is >= Whole)
	{
		State = EState::IsOpen;
		Glows.Cut(0.0f);
	}
}

FString FSD2PauseMenu::GetDebugState() const
{
	return !IsOpen() ? FString(TEXT("no menu")) : FString::Printf(TEXT("pad %d%s step %d line %d%s"), Owner + 1, bPadIsMissing ? TEXT(" (missing)") : TEXT(""), Steps, Line,
		Question ? *FString::Printf(TEXT(" question size %g answer %d"), Question->Window.Size.Is, Question->Answer) : TEXT(""));
}

// ---------------------------------------------------------------------------------------------- what it looks like

void FSD2PauseMenu::Draw(const USD2PauseData& Look, float Alpha, TArray<FSD2PsxPrim>& Out) const
{
	if (!IsOpen() || Steps == 0)
	{
		return;                                                   // (not before its first step)
	}
	const FSD2HudBox& Box = Look.Back;
	for (int32 i = 0; i < Look.Backs; ++i)
	{
		USD2PsxCanvasWidget::AddRect(Out, Box.Corner.X, Box.Corner.Y, Box.Size.X, Box.Size.Y, Box.Colour, ESD2PsxBlend::Average, PauseDepth::Back);
	}
	const FVector2f A = FVector2f(Box.Corner) - FVector2f(1.0f, 1.0f), B(Box.Corner + Box.Size);
	Outline({ A, { B.X, A.Y }, { A.X, B.Y }, B }, 0.0f, Look.Edge, ESD2PsxBlend::Average, PauseDepth::Lines, Out);
	Words(Look, bPadIsMissing ? Look.PadIsMissing : Look.Title, FIntPoint::ZeroValue, Look.TitleColour, PauseDepth::Front, Out);
	if (Question)
	{
		DrawQuestion(Look, Alpha, Out);
	}
	for (int32 i = 0; i < FMath::Min(Look.Lines.Num(), Bright.Num()); ++i)
	{
		DrawLine(Look, i, Alpha, Out);
	}
}

void FSD2PauseMenu::DrawLine(const USD2PauseData& Look, int32 Which, float Alpha, TArray<FSD2PsxPrim>& Out) const
{
	const FSD2PauseLine& L = Look.Lines[Which];
	const FIntPoint Size = Look.Ball ? Look.Ball->GetImportedSize() : FIntPoint::ZeroValue;
	const FIntPoint BallAt = L.Corner + Look.BallCorner;
	USD2PsxCanvasWidget::AddSprite(Out, Look.Ball, BallAt.X, BallAt.Y, 0, 0, Size.X, Size.Y, Which == Line ? Look.ChosenBallColour : Look.BallColour,
		ESD2PsxBlend::Additive, PauseDepth::Balls);
	if (Which == Line)
	{
		const float Frames = ChosenFor.At(Alpha), Glow = Look.Glow.At(Frames);
		const FSD2PauseStar& Star = Look.Star;
		const FColor Colours[3] = { Lit(Star.Tint, Glow + Star.Brighter), FColor::Black, FColor::Black };
		auto Edge = [&](int32 Corner)
		{
			const float Turned = float(Corner) / Star.Triangles + Frames * Star.Turns / 4096.0f;
			float Sin, Cos;
			FMath::SinCos(&Sin, &Cos, Turned * UE_TWO_PI);
			return FVector2f(L.Corner + Star.EdgeMiddle) + FVector2f(Sin, Cos) * Star.Radius;
		};
		for (int32 i = 0; i < Star.Triangles; ++i)
		{
			USD2PsxCanvasWidget::AddShape(Out, { FVector2f(L.Corner + Star.Middle), Edge(i), Edge(i + 1) }, Colours, ESD2PsxBlend::Additive, PauseDepth::Front);
		}
		const FIntPoint BarAt = L.Corner + Look.Bar.Corner;
		USD2PsxCanvasWidget::AddRect(Out, BarAt.X, BarAt.Y, Look.Bar.Size.X, Look.Bar.Size.Y, Look.Bar.Colour, ESD2PsxBlend::Opaque, PauseDepth::Bar);
		for (const FSD2PauseShine& S : Look.Shines)
		{
			const FIntPoint At = L.Corner + S.Corner;
			USD2PsxCanvasWidget::AddRect(Out, At.X, At.Y, S.Size.X, S.Size.Y, Lit(S.Tint, Glow), ESD2PsxBlend::Additive, PauseDepth::Shines);
		}
	}
	const float Grey = Look.Grey + Look.GreyStep * Bright[Which].At(Alpha);
	Words(Look, { L.Text, Look.TextCorner }, L.Corner, Lit(FLinearColor::White, Grey), PauseDepth::Lines, Out);
	if (L.Does == ESD2PauseDoes::SetsAnOption)
	{
		Words(Look, USD2GameData::GetOptions().GetSwitch(L.Option) ? Look.On : Look.Off, L.Corner, Lit(Look.ValueTint, Grey), PauseDepth::Lines, Out);
	}
}

void FSD2PauseMenu::DrawQuestion(const USD2PauseData& Look, float Alpha, TArray<FSD2PsxPrim>& Out) const
{
	const FQuestion& Q = *Question;
	const FSD2PauseLine& Asks = Look.Lines[Q.Line];
	const FSD2PauseQuestion& Its = QuestionOf(Look, Asks);
	if (Q.bReadable)
	{
		for (int32 i : { AnswersYes, AnswersNo })
		{
			const FColor Grey = Lit(FLinearColor::White, Look.Grey + Look.GreyStep * Q.Bright[i].At(Alpha));
			Words(Look, i == AnswersYes ? Its.Yes : Its.No, Asks.Corner, Grey, PauseDepth::Front, Out);
		}
		Words(Look, Its.Question, Asks.Corner, Look.QuestionColour, PauseDepth::Front, Out);
	}

	// FUN_80014680: the corners up right and down left first come out of the middle, then stay; the other two come out of the diagonal between them
	const FSD2PauseWindow& W = Look.Window;
	const float Size = Q.Window.Size.At(Alpha);
	const bool bCloses = Q.Window.State == FWindow::EState::Closes && !Q.bReadable;
	if (bCloses && Size < W.GrowsIn)
	{
		return;
	}
	const FIntPoint A = Asks.Corner + Its.Corner, B = A + Its.Size;
	FVector2f Corners[4] = { FVector2f(A), FVector2f(B.X, A.Y), FVector2f(A.X, B.Y), FVector2f(B) };
	if (Size <= W.GrowsIn && !bCloses)
	{
		const FVector2f Middle((A.X + B.X) / 2, (A.Y + B.Y) / 2);
		for (int32 i = 0; i < 4; ++i)
		{
			Corners[i] = i == 1 || i == 2 ? FMath::Lerp(Middle, Corners[i], Size / W.GrowsIn) : Middle;
		}
	}
	else
	{
		const FIntPoint S = Its.Size;
		const FVector2f Along(S.X * S.X / FMath::Max(S.X + S.Y, 1), S.Y * S.Y / FMath::Max(S.X + S.Y, 1));
		const float Open = (Size - W.GrowsIn) / W.OpensIn;
		Corners[0] = FMath::Lerp(FVector2f(B) - Along, Corners[0], Open);
		Corners[3] = FMath::Lerp(FVector2f(A) + Along, Corners[3], Open);
	}
	for (int32 i = 0; i < W.Fills; ++i)
	{
		USD2PsxCanvasWidget::AddShape(Out, Corners, { W.Fill }, ESD2PsxBlend::Average, PauseDepth::WindowFill);
	}
	Outline(Corners, 0.0f, W.Edge, Size >= W.GrowsIn + W.OpensIn ? ESD2PsxBlend::Opaque : ESD2PsxBlend::Average, PauseDepth::WindowEdge, Out);
	if (Q.bReadable)
	{
		const FColor Glow = Lit(W.EdgeGlow, Look.Glow.At(Q.Window.Glows.At(Alpha)));
		Outline(Corners, -1.0f, Glow, ESD2PsxBlend::Additive, PauseDepth::WindowEdge, Out);
		Outline(Corners, 1.0f, Glow, ESD2PsxBlend::Additive, PauseDepth::WindowEdge, Out);
	}
}

// ---------------------------------------------------------------------------------------------- on the screen

USD2PauseWidget::USD2PauseWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	ScreenSize = FVector2D(USD2HudData::Width, USD2HudData::Height);
	bOverTheGame = true;
}

void USD2PauseWidget::BuildPrims(TArray<FSD2PsxPrim>& Out) const
{
	const USD2PauseData* Look = USD2GameData::GetPause();
	if (Match && Look)
	{
		Match->GetPauseMenu().Draw(*Look, Match->GetPauseAlpha(), Out);
	}
}

int32 USD2PauseWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	return PaintBlack(Match ? Match->GetScreenFade() : 0.0f, AllottedGeometry, OutDrawElements, LayerId);
}
