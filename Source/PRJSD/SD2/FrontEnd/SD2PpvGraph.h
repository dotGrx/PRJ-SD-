// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/FrontEnd/SD2MenuCommon.h"
#include "SD2/FrontEnd/SD2SeasonPages.h"

class FSD2CardView;
class USD2PpvSubsystem;
struct FSD2CardLinesLook;
struct FSD2PpvGraphLook;
struct FSD2PpvGraphNumber;

/**
 *  What the audience thought of a P.P.V. that is over (cppvgraph, 0x800c5d04 .. 0x800c6788): a line grows from match to match while the numbers count, then one can
 *  look at each of them. The matches are the rows of the card.
 */
class PRJSD_API FSD2PpvGraph
{
public:
	void Begin(const FSD2PpvGraphLook& InLook, const FSD2CardLinesLook& InLines, const FSD2CardView& InView, const USD2PpvSubsystem& InPpv);
	/** the line begins to grow */
	void Grow() { Phase = EPhase::Grows; }
	/** one menu frame */
	void Tick(const FSD2MenuPad& Pad, FSD2MenuCanvas& C, TArray<ESD2MenuSound>& Sounds);
	/** all matches are there: the buttons count */
	bool IsWhole() const { return Phase == EPhase::Whole; }
	/** (in the second frame of that) */
	bool HasJustBecomeWhole() const { return IsWhole() && PhaseFrame == 1; }
	/** nobody looks at another match any more */
	void Leave() { bLeaves = true; }
	FString DebugState() const;

private:
	enum class EPhase : uint8 { Waits, Grows, Stands, Whole };
	EPhase Phase = EPhase::Waits;
	int32 PhaseFrame = 0;
	/** since it is there: what glows goes by it */
	int32 Count = 0;
	/** the match the line has got to, then the one that is looked at */
	int32 Match = 0;
	/** the one its numbers and what glows are about: a frame behind when the buttons go through them */
	int32 Shown = 0;
	bool bLeaves = false;
	/** what has been counted for this match, in hundredths of what the ratings are in */
	int32 RatingCount = 0, AverageCount = 0;
	/** for how many frames the lines round the row have been there; there are none as long as the line grows */
	int32 LinesLit = INDEX_NONE;
	/** it is among the best ones; which of its matches are */
	bool bIsRecord = false;
	TArray<int32> Records;
	FSD2MenuArrows Arrows;

	/** (all of them belong to the screen that has it) */
	const FSD2PpvGraphLook* Look = nullptr;
	const FSD2CardLinesLook* Lines = nullptr;
	const FSD2CardView* View = nullptr;
	const USD2PpvSubsystem* Ppv = nullptr;

	int32 RatingOf(int32 InMatch) const;
	/** of so many of its matches, a whole number */
	int32 AverageOf(int32 NumMatches) const;
	int32 HeightOf(int32 Rating) const;
	void DrawNumber(FSD2MenuCanvas& C, const FSD2PpvGraphNumber& Number, int32 Value) const;
	void DrawLine(FSD2MenuCanvas& C) const;
	void DrawGraph(FSD2MenuCanvas& C);
	void DrawMatch(FSD2MenuCanvas& C);
	void GoOn();
	void Input(const FSD2MenuPad& Pad, TArray<ESD2MenuSound>& Sounds);
};
