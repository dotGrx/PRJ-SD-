// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"

class USD2FontData;
struct FSD2SceneQuestionLook;
struct FSD2SceneTextLook;

/** How a name is marked in the finished text of a scene: it stands in a colour of its own. Neither of them has a width. */
namespace SD2SceneText
{
	constexpr TCHAR NameBegins = 2;
	constexpr TCHAR NameEnds = 0x10;

	/** the lines of a text: they end at a line's end and, if the text is one that flows, behind the last blank, comma or hyphen that still fits.
	 *  800cca8c */
	PRJSD_API TArray<FString> Wrap(const FString& Text, const USD2FontData& Font, int32 LongestLine, bool bFlows);
	PRJSD_API int32 WidthOf(const FString& Text, const USD2FontData& Font);
}

/**
 *  The box with the text of a scene's part: it opens, stands or rolls, and shuts by itself; with a question in it it waits for the answer
 *  (800ccecc .. 800cd054, RE/event_scene_findings.md 8). A tick is Tick, then Grow. No drawing: USD2SceneWidget shows it.
 */
struct PRJSD_API FSD2SceneBox
{
	enum class EState : uint8 { Shut, Opens, Open, Closes };
	/** a text rolls, rests, or rests for the last time */
	enum class EPhase : uint8 { Rolls, Rests, Last };

	FSD2SceneBox(const FSD2SceneTextLook& InLook, const FSD2SceneQuestionLook& InQuestion) : Look(&InLook), QuestionLook(&InQuestion) {}

	/** the text of the part that begins; none: the box stays as it is */
	void Set(const FString& InText, bool bInAsks);

	/** Pressed: the buttons of whoever is asked, as they are pressed or repeat. OnSound: a number of the sound bank */
	void Tick(uint16 Pressed, TFunctionRef<void(int32 Sound)> OnSound);

	/** one step on its way open or shut; what is seen in this tick is in Shown */
	void Grow();

	EState State = EState::Shut;
	EPhase Phase = EPhase::Rolls;
	bool bAsks = false;
	/** ticks: how long it has been growing, how long it still rests, how long it still waits before it opens */
	int32 Clock = 0;
	int32 Wait = 0;
	int32 Delay = 0;
	/** how far the text has rolled (0 or less) */
	int32 Scroll = 0;
	int32 NumLines = 10;
	/** the answer the bar is on, and the one that was given (INDEX_NONE: none yet) */
	int32 Chosen = 0;
	int32 Answer = INDEX_NONE;

	FString Text;
	/** what this tick shows: half the box's size, negative = nothing; its lines, none while it opens */
	FIntPoint Shown = FIntPoint(-1, -1);
	TArray<FString> Lines;

private:

	void Close();
	TArray<FString> Wrapped() const;

	const FSD2SceneTextLook* Look;
	const FSD2SceneQuestionLook* QuestionLook;
};
