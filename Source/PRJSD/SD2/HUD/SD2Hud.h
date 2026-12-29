// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Core/SD2PsxCanvas.h"
#include "SD2Hud.generated.h"

class ASD2MatchGameMode;
struct FSD2HudState;

/**
 *  What is drawn over a match (RE/hud_moveset_findings.md section 1): the plates of the wrestlers, the clock, the referee's count,
 *  SMACKDOWN!, what is said at the end, and the name plate of an entrance. What it looks like is DA_SD2_Hud, FSD2HudPainter draws it;
 *  this reads what there is to say off the match, once for every picture. What runs by itself counts the game frames (GameFrame).
 */
UCLASS()
class PRJSD_API USD2HudWidget : public USD2PsxCanvasWidget
{
	GENERATED_BODY()

public:

	USD2HudWidget(const FObjectInitializer& ObjectInitializer);

	/** the match this HUD shows */
	UPROPERTY(Transient)
	TObjectPtr<ASD2MatchGameMode> Match;

	/** one 30 Hz game frame */
	void GameFrame();

	/** referee events (Count n, RingOutCount n, ...) */
	void OnRefereeEvent(FName Event, int32 Value);

	/** what there is to show now */
	FSD2HudState Read() const;

	/** the match is paused: what is shown now stays, whatever becomes of the match */
	void HoldStill(bool bStill);

protected:

	virtual void BuildPrims(TArray<FSD2PsxPrim>& Out) const override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:

	/** 0x8008BD7C: the game frames there has been a HUD */
	int32 Frame = 0;

	/** the referee's newest number, and how many game frames ago he said it; -1: it is gone (FUN_8004EAF8) */
	int32 Count = 0;
	int32 CountAge = -1;
	bool bCountsRingOut = false;

	/** 0x8008C0BC: game frames since somebody did his finisher, 0: nobody has yet */
	int32 FlyBy = 0;
	/** how many finishers each of them has done (FSD2MatchDeeds::SpecialsUsed) */
	TArray<int32> Finishers;

	/** what was to be seen when the match was paused */
	TSharedPtr<const FSD2HudState> Still;
};
