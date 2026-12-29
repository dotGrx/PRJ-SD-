// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Core/SD2PsxCanvas.h"
#include "SD2PauseMenu.generated.h"

class ASD2MatchGameMode;
class USD2PauseData;
struct FSD2Fighter;
struct FSD2MatchPads;
struct FSD2PauseLine;
struct FSD2PauseQuestion;
struct FSD2PauseText;
struct FSD2PauseWindow;
struct FSD2Rng;
struct FSD2SoundCue;

/**
 *  The pause menu of a match (FUN_80015470, RE/pause_menu_findings.md). What it says and does, how it looks and sounds is DA_SD2_Pause; this
 *  is how it goes on, one step for every game frame the match would have had. It belongs to the pad that has opened it.
 */
struct PRJSD_API FSD2PauseMenu
{
	enum class EResult : uint8
	{
		Stays,
		TheMatchGoesOn,
		TheMatchIsLeft
	};

	/** whose pad opens the menu in this game frame, -1: nobody's. The men by their places, null where one is empty */
	static int32 WhoPauses(TConstArrayView<FSD2Fighter*> Men, const FSD2MatchPads& Pads);
	/** the pad of a player that is not there, -1: they are all there (FUN_80017D50) */
	static int32 FindMissingPad(TConstArrayView<FSD2Fighter*> Men, const FSD2MatchPads& Pads);

	/** Rng: the match's random numbers */
	void Open(const USD2PauseData& Look, int32 Pad, FSD2Rng& Rng);
	void Close() { Owner = INDEX_NONE; }
	bool IsOpen() const { return Owner >= 0; }

	EResult Step(const USD2PauseData& Look, TConstArrayView<FSD2Fighter*> Men, const FSD2MatchPads& Pads, TFunctionRef<void(const FSD2SoundCue&)> Play);

	/** what is seen of it between its last two steps; 1 = as the newest one has left it */
	void Draw(const USD2PauseData& Look, float Alpha, TArray<FSD2PsxPrim>& Out) const;

	/** probes: "line n, question n answer n" */
	FString GetDebugState() const;

private:

	/** a number that changes with every step */
	struct FMoving
	{
		float Was = 0.0f;
		float Is = 0.0f;
		void Go(float To) { Was = Is; Is = To; }
		void Cut(float To) { Was = Is = To; }
		float At(float Alpha) const { return FMath::Lerp(Was, Is, Alpha); }
	};

	/** the window of a question (FUN_80014680) */
	struct FWindow
	{
		enum class EState : uint8 { Opens, IsOpen, Closes, IsGone };
		EState State = EState::Opens;
		/** first its diagonal grows, then it opens to both sides of it; on its way back it is gone where the diagonal would begin to shrink */
		FMoving Size;
		/** how many steps it has been open */
		FMoving Glows;

		void Step(const FSD2PauseWindow& Look, TFunctionRef<void()> StartsToClose);
	};

	struct FQuestion
	{
		int32 Line = 0;
		/** 0 = yes, on; 1 = no, off */
		int32 Answer = 0;
		FMoving Bright[2];
		FWindow Window;
		/** the window was open when this step began: there is something to read, and it glows */
		bool bReadable = false;
		bool bYes = false;
	};

	int32 Owner = INDEX_NONE;
	int32 Steps = 0;
	int32 Line = 0;
	/** how many steps the line has been the chosen one, and how bright the text of each is */
	FMoving ChosenFor;
	TArray<FMoving> Bright;
	TOptional<FQuestion> Question;
	bool bPadIsMissing = false;
	/** the match is to be left: so many steps nothing happens any more before that */
	int32 LeavesIn = 0;

	void Choose(int32 NewLine);
	void Ask(const USD2PauseData& Look);
	/** true: the question whether the match is to be left was answered with yes */
	bool StepQuestion(const USD2PauseData& Look, const FSD2MatchPads& Pads, TFunctionRef<void(const FSD2SoundCue&)> Play);
	static void Fade(FMoving& Brightness, bool bUp, int32 Steps);
	static const FSD2PauseQuestion& QuestionOf(const USD2PauseData& Look, const FSD2PauseLine& Of);

	void DrawLine(const USD2PauseData& Look, int32 Which, float Alpha, TArray<FSD2PsxPrim>& Out) const;
	void DrawQuestion(const USD2PauseData& Look, float Alpha, TArray<FSD2PsxPrim>& Out) const;
};

/** Shows the pause menu over the match and its HUD, and the black when the match is left from there */
UCLASS()
class PRJSD_API USD2PauseWidget : public USD2PsxCanvasWidget
{
	GENERATED_BODY()

public:

	USD2PauseWidget(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(Transient)
	TObjectPtr<ASD2MatchGameMode> Match;

protected:

	virtual void BuildPrims(TArray<FSD2PsxPrim>& Out) const override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
};
