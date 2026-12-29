// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Story/SD2SceneBox.h"
#include "SD2/Data/SD2FontData.h"
#include "SD2/Data/SD2StoryData.h"
#include "SD2/Wrestler/SD2Locomotion.h"

int32 SD2SceneText::WidthOf(const FString& Text, const USD2FontData& Font)
{
	int32 Width = 0;
	for (int32 At = 0; At < Text.Len();)
	{
		if (Text[At] == NameBegins || Text[At] == NameEnds)
		{
			++At;
		}
		else if (const FSD2FontLetter* L = Font.Next(Text, At))
		{
			Width += Font.StepOf(*L);
		}
	}
	return Width;
}

TArray<FString> SD2SceneText::Wrap(const FString& Text, const USD2FontData& Font, int32 LongestLine, bool bFlows)
{
	// a word that ends its line for good is not measured: it may stick out, as in SD2
	TArray<FString> Lines;
	const int32 End = Text.Len();
	auto Breaks = [&](TCHAR C) { return bFlows && (C == TEXT(' ') || C == TEXT(',') || C == TEXT('-')); };
	int32 Start = 0, Last = 0;
	for (int32 At = 0;;)
	{
		while (At < End && Text[At] != TEXT('\n') && !Breaks(Text[At]))
		{
			++At;
		}
		if (At < End && Text[At] == TEXT('\n'))
		{
			Lines.Add(Text.Mid(Start, At - Start));
		}
		else if (bFlows && Last > Start && WidthOf(Text.Mid(Start, At - Start), Font) > LongestLine)
		{
			At = Last;
			Lines.Add(Text.Mid(Start, At + 1 - Start));
		}
		else if (At >= End)
		{
			Lines.Add(Text.Mid(Start));
			return Lines;
		}
		else
		{
			Last = At++;
			continue;
		}
		Start = ++At;
	}
}

TArray<FString> FSD2SceneBox::Wrapped() const
{
	return Look->Font ? SD2SceneText::Wrap(Text, *Look->Font, Look->LongestLine, !bAsks) : TArray<FString>{ Text };
}

void FSD2SceneBox::Set(const FString& InText, bool bInAsks)
{
	if (InText.IsEmpty())
	{
		return;
	}
	Text = InText;
	bAsks = bInAsks;
	State = EState::Shut;
	Scroll = Wait = Clock = 0;
	if (bAsks)
	{
		Phase = EPhase::Last;
		State = EState::Opens;                                       // at once
		return;
	}
	Phase = EPhase::Rests;
	NumLines = Wrapped().Num();
	Wait = NumLines > Look->LinesInTheBox ? Look->PageRest : Look->FirstLineStands + (NumLines - 1) * Look->LineStands;
	Delay = Look->Delay;
}

void FSD2SceneBox::Close()
{
	if (State == EState::Open)
	{
		State = EState::Closes;
		Clock = 0;
	}
}

void FSD2SceneBox::Tick(uint16 Pressed, TFunctionRef<void(int32 Sound)> OnSound)
{
	if (Delay > 0)
	{
		if (--Delay > 0)
		{
			return;
		}
		State = EState::Opens;
	}
	if (State != EState::Open)
	{
		return;
	}
	if (bAsks)
	{
		// (there are two answers or three)
		if (Pressed & SD2Pad::Up)
		{
			Chosen = FMath::Max(Chosen - 1, 0);
			OnSound(QuestionLook->MoveSound);
		}
		if (Pressed & SD2Pad::Down)
		{
			Chosen = FMath::Min(Chosen + 1, FMath::Clamp(NumLines, 2, 3) - 1);
			OnSound(QuestionLook->MoveSound);
		}
		else if (Pressed & SD2Pad::Cross)
		{
			OnSound(QuestionLook->AnswerSound);
			Close();
			Answer = Chosen;
			return;
		}
	}
	if (--Wait < 0)
	{
		if (!bAsks && Phase == EPhase::Last)
		{
			Close();
		}
		else if (!bAsks && Phase == EPhase::Rests)
		{
			Phase = EPhase::Rolls;
		}
		Wait = 0;
	}
	if (Phase != EPhase::Rolls)
	{
		return;
	}
	if (NumLines <= Look->LinesInTheBox)
	{
		Phase = EPhase::Last;
		Wait = Look->ThenStands - Look->ShortStandsLess * (Look->LinesInTheBox + 1 - NumLines);
		return;
	}
	if ((Look->LinesInTheBox - NumLines) * Look->LineHeight < Scroll)
	{
		Scroll -= Look->RollsBy;
	}
	else
	{
		Phase = EPhase::Last;
		Wait = Look->LastRest;
	}
	if (Scroll % (Look->LinesInTheBox * Look->LineHeight) == 0 && Phase == EPhase::Rolls)
	{
		Phase = EPhase::Rests;                                       // a page has gone by
		Wait = Look->PageRest;
	}
}

void FSD2SceneBox::Grow()
{
	Shown = FIntPoint(-1, -1);
	Lines.Reset();
	if (State == EState::Shut)
	{
		return;
	}
	const FIntPoint Full = Look->HalfSize;
	const FIntPoint Grown(FMath::Min(Full.X, Clock), FMath::Min(Full.Y, Clock / 2));
	Shown = State == EState::Open ? Full : State == EState::Opens ? Grown : Full - Grown;
	if (State != EState::Opens)
	{
		Lines = Wrapped();
		NumLines = Lines.Num();
	}
	if (State == EState::Open)
	{
		return;
	}
	if (Grown == Full)
	{
		State = State == EState::Opens ? EState::Open : EState::Shut;
		Clock = 0;
	}
	else
	{
		Clock += Look->GrowsBy;
	}
}
