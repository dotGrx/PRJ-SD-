// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/HUD/SD2Hud.h"
#include "SD2/Data/SD2EntranceData.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2HudData.h"
#include "SD2/Entrance/SD2EntranceShow.h"
#include "SD2/HUD/SD2HudPainter.h"
#include "SD2/Match/SD2MatchGameMode.h"
#include "SD2/Match/Types/Rumble/SD2RumbleFeature.h"
#include "SD2/Wrestler/SD2Wrestler.h"
#include "Rendering/DrawElements.h"

USD2HudWidget::USD2HudWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	ScreenSize = FVector2D(USD2HudData::Width, USD2HudData::Height);
	bOverTheGame = true;
}

void USD2HudWidget::GameFrame()
{
	++Frame;
	CountAge += CountAge >= 0 ? 1 : 0;
	FlyBy += FlyBy > 0 ? 1 : 0;
	if (!Match)
	{
		return;
	}
	const TArray<TObjectPtr<ASD2Wrestler>>& Men = Match->GetWrestlers();
	Finishers.SetNum(Men.Num());
	for (int32 i = 0; i < Men.Num(); ++i)
	{
		const int32 Done = Men[i] ? Men[i]->Fighter.Deeds.SpecialsUsed : 0;
		FlyBy = Done > Finishers[i] ? 1 : FlyBy;                      // (FUN_80041958)
		Finishers[i] = Done;
	}
}

void USD2HudWidget::HoldStill(bool bStill)
{
	Still = bStill && Match ? MakeShared<const FSD2HudState>(Read()) : TSharedPtr<const FSD2HudState>();
}

void USD2HudWidget::OnRefereeEvent(FName Event, int32 Value)
{
	if (Event == TEXT("Count") || Event == TEXT("RingOutCount"))
	{
		Count = Value;
		CountAge = 0;
		bCountsRingOut = Event == TEXT("RingOutCount");
	}
}

FSD2HudState USD2HudWidget::Read() const
{
	FSD2HudState Now;
	const FSD2MatchEnding& End = Match->Ending;
	const USD2RumbleFeature* Feature = Match->FindFeature<USD2RumbleFeature>();
	const FSD2Rumble* Rumble = Feature ? &Feature->GetRumble() : nullptr;
	Now.Rules = Match->Rules;
	Now.Frame = Frame;
	Now.Clock = Match->Referee.Clock;
	Now.ShownClock = Match->Referee.ShownClock;
	// (FUN_80019144 is not called any more behind the frame of the decision; the clock and the count go with the referee, before the
	// winners are shown: LAB_8001A3A4)
	Now.bPlates = End.WasMatchOn();
	Now.bClock = End.IsMatchOn() || End.IsMessage();
	for (int32 i = 0; i < UE_ARRAY_COUNT(Match->Continuous.Falls); ++i)
	{
		FSD2HudState::FMan& Man = Now.Men.AddDefaulted_GetRef();
		if (const ASD2Wrestler* W = Match->WrestlerInSlot(i))
		{
			const FSD2Fighter& F = W->Fighter;
			Man.bHere = (F.Flags & SD2Flags::Solid) != 0;
			Man.Role = F.MatchRole;
			Man.Name = W->DisplayName;
			Man.Meter = F.SpecialMeter;
			Man.Specials = F.SpecialStock;
			Man.bReady = F.bSpecialReady;
			Man.bHuman = F.bHuman;
			Man.Pad = F.PadIndex;
			Man.bComesIn = F.EntryTimer != 0;
			Man.Falls = Match->Continuous.Falls[i];
		}
	}
	Now.Count = Count;
	Now.CountAge = CountAge;
	Now.bCountsRingOut = bCountsRingOut;
	Now.FlyBy = FlyBy;
	Now.bLoading = End.IsMatchOn() && (Match->Continuous.IsLoadingShown() || (Rumble && Rumble->IsLoadingShown()));
	if (Now.Rules.bSlobber && End.Winners.Num() > 0)
	{
		Now.Beaten = Match->Continuous.Falls[0];
	}
	else
	{
		Now.Pictures.Append(End.IsMatchOn() ? Match->Continuous.GetPictures() : End.GetPictures());
	}
	if (Rumble)
	{
		Now.Entrants = Rumble->GetShownEntrant();
		Now.Countdown = End.IsMatchOn() ? Rumble->GetShownCount() : -1;
		const USD2PadSubsystem* Players = USD2PadSubsystem::Get(this);
		for (int32 Pad = 0; Players && Pad < SD2::NumPads; ++Pad)
		{
			Now.Cursors[Pad] = Players->IsConnected(Pad) ? Rumble->Cursors[Pad] : -1;
		}
	}
	return Now;
}

void USD2HudWidget::BuildPrims(TArray<FSD2PsxPrim>& Out) const
{
	if (!Match)
	{
		return;
	}
	if (!Match->IsInEntrance())
	{
		if (const USD2HudData* Look = USD2GameData::GetHud())
		{
			FSD2HudPainter(*Look, Out).Match(Still ? *Still : Read());
		}
		return;
	}
	const USD2EntranceShow& Show = *Match->EntranceShow;
	if (const USD2EntranceLibrary* Library = USD2GameData::GetEntrances())
	{
		Show.GetPlate().Draw(Library->NamePlate, Show.GetPlateTicks(), Out);
	}
	if (const int32 Grey = Show.GetTileGrey(); Grey >= 0)
	{
		// (event 26: for one tick half of a grey lies over everything)
		if (FSD2PsxPrim* Flash = AddRect(Out, 0, 0, ScreenSize.X, ScreenSize.Y, FColor(Grey, Grey, Grey), ESD2PsxBlend::Average, 0))
		{
			Flash->Anchor = 0.0f;
			Flash->Widen = 1.0f;
		}
	}
}

int32 USD2HudWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	// the fade after an entrance, and while the next entrance or the arena is not ready to be shown (over the pause menu it is the menu's)
	return PaintBlack(Match && !Match->GetPauseMenu().IsOpen() ? Match->GetScreenFade() : 0.0f, AllottedGeometry, OutDrawElements, LayerId);
}
