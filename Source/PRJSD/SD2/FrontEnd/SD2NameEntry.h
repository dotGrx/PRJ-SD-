// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/FrontEnd/SD2MenuCommon.h"

struct FSD2NameCursorPart;
struct FSD2NameEntryLook;

/**
 *  ENTER A NAME (nemain.cpp, 0x800c1018 .. 0x800c5250; RE/ppv_findings.md): letters fly from the board into the name and out of it. It is part of a screen,
 *  which goes on with its background and shows what it wants besides.
 */
class PRJSD_API FSD2NameEntry
{
public:
	/** it asks for a name of at most so many letters; this one is there already */
	void Begin(const FSD2NameEntryLook& InLook, const FString& InName, int32 MaxLetters, TArray<ESD2MenuSound>& Sounds);
	/** one menu frame: what there is, and then what the buttons do */
	void Tick(const FSD2MenuPad& Pad, FSD2MenuCanvas& C, TArray<ESD2MenuSound>& Sounds);
	bool IsOver() const { return Phase == EPhase::Over; }
	/** DECISION; else the old name stays */
	bool IsTaken() const { return bTaken; }
	/** without the blanks behind it */
	FString GetName() const;
	FString DebugState() const;

private:
	enum class EPhase : uint8
	{
		Opens, Waits,
		/** its last frame before it closes */
		Decided,
		Closes, Over
	};

	/** a letter on its way to a place of the name, or away from it */
	struct FFlight
	{
		enum class EState : uint8
		{
			None, Comes, Rests, Leaves,
			/** another one was just leaving */
			TakesOver
		};
		EState State = EState::None;
		TCHAR Letter = 0;
		int32 T = 0;
		FIntPoint From = FIntPoint::ZeroValue, To = FIntPoint::ZeroValue;
	};
	struct FPlace
	{
		TCHAR Letter = 0;
		/** it is written there, no longer on its way */
		bool bWritten = false;
		FFlight Flight;
	};

	/** (it belongs to the look of the screen, which that keeps) */
	const FSD2NameEntryLook* Look = nullptr;
	EPhase Phase = EPhase::Over;
	/** frames since this phase began */
	int32 Count = 0;
	bool bTaken = false;
	bool bSecondLetters = false;
	/** the letters row after row, then the buttons */
	int32 Cursor = 0;
	/** the column one has come from to the buttons */
	int32 Column = INDEX_NONE;
	TArray<FPlace> Places;
	/** the place that is written next */
	int32 Next = 0;
	/** what pulses: the next place, the ball, the frame of a letter */
	int32 PlacePulse = 0, BallPulse = 0, LetterPulse = 0;
	/** their words are where they were in the frame before */
	TArray<FIntPoint> WordsAt;

	int32 NumLetters() const;
	int32 GetButton() const { return Cursor - NumLetters(); }
	TCHAR LetterAt(int32 Index) const;
	/** where a letter of the board (its middle) or a button is now */
	FIntPoint PlaceOf(int32 Index) const;
	FIntPoint NamePlace(int32 Index) const;

	void Draw(FSD2MenuCanvas& C);
	void DrawParts(FSD2MenuCanvas& C, const TArray<FSD2NameCursorPart>& Parts, FIntPoint At, int32 Pulse) const;
	void DrawPlace(FSD2MenuCanvas& C, FPlace& Place, int32 Index);
	void DrawFlight(FSD2MenuCanvas& C, FFlight& Flight) const;

	void Input(const FSD2MenuPad& Pad, TArray<ESD2MenuSound>& Sounds);
	void Press(bool bFresh, TArray<ESD2MenuSound>& Sounds);
	void Write(TCHAR Letter, FIntPoint From);
	void TakeAway();
	void Close();
	void Move(FIntPoint By);
	/** where it is when it turns round, and where it goes from there */
	FIntPoint WhereIs(const FFlight& Flight, int32 Frames) const;
	void Leave(FFlight& Flight) const;
};
