// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2NameEntry.h"
#include "SD2/Data/SD2NameEntryData.h"
#include "SD2/Wrestler/SD2Locomotion.h"

using namespace SD2Menu;

namespace
{
	constexpr TCHAR Blank = TEXT(' ');

	/** 0x800c3984, 0x800c4490, 0x800c4674: bright, dark and bright again in 32 frames */
	uint32 Blink(const FColor& Colour, int32 Count)
	{
		const int32 n = Count & 0x10 ? Count & 15 : 15 - (Count & 15);
		return Word(FColor(uint8(Colour.R * n / 15), uint8(Colour.G * n / 15), uint8(Colour.B * n / 15)), Semi);
	}
}

int32 FSD2NameEntry::NumLetters() const
{
	return Look->FirstLetters.Len();
}

TCHAR FSD2NameEntry::LetterAt(int32 Index) const
{
	const FString& Letters = bSecondLetters ? Look->SecondLetters : Look->FirstLetters;
	return Letters.IsValidIndex(Index) ? Letters[Index] : Blank;
}

FIntPoint FSD2NameEntry::NamePlace(int32 Index) const
{
	const int32 InLine = Look->LettersInLine > 0 ? Look->LettersInLine : Places.Num();
	return Look->Name.Place + FIntPoint(Index % InLine * Look->NameStep, Index / InLine * Look->LineStep);
}

FIntPoint FSD2NameEntry::PlaceOf(int32 Index) const
{
	const bool bButton = Index >= NumLetters();
	FIntPoint At;
	if (bButton)
	{
		At = Look->ButtonPlace + FIntPoint((Index - NumLetters()) * Look->ButtonStep, 0);
	}
	else
	{
		const int32 InRow = Index % Look->Columns;
		At = Look->Letter.Place + FIntPoint(InRow * Look->LetterStep.X + InRow / Look->ColumnsTogether * Look->Gap, Index / Look->Columns * Look->LetterStep.Y);
	}
	// 0x800c41a0: they begin to move a frame after everything else
	const FIntPoint From = bButton ? Look->ButtonsFrom : Look->LettersFrom;
	const int32 T = FMath::Clamp(Count - 1, 0, Look->MoveFrames);
	if (Phase == EPhase::Opens)
	{
		return From + (At - From) * T / Look->MoveFrames;
	}
	return Phase == EPhase::Closes ? At + (FIntPoint(From.X, Look->LeavesTo) - At) * T / Look->MoveFrames : At;
}

// ---------------------------------------------------------------------------------------------------------------- it begins and ends

void FSD2NameEntry::Begin(const FSD2NameEntryLook& InLook, const FString& InName, int32 MaxLetters, TArray<ESD2MenuSound>& Sounds)
{
	// 0x800c1018, 0x800c1e0c
	Look = &InLook;
	Phase = EPhase::Opens;
	Count = 0;
	bTaken = bSecondLetters = false;
	Column = INDEX_NONE;
	PlacePulse = BallPulse = LetterPulse = 0;
	WordsAt.Reset();
	Cursor = NumLetters() + FMath::Max(0, Look->IndexOf(ESD2NameButton::Decision));
	Places.Reset();
	Places.SetNum(FMath::Max(1, MaxLetters));
	Next = FMath::Min(InName.Len(), Places.Num());
	for (int32 i = 0; i < Next; ++i)
	{
		Places[i].Letter = InName[i];
		Places[i].bWritten = true;
		Places[i].Flight.State = FFlight::EState::Rests;
		Places[i].Flight.Letter = InName[i];
		Places[i].Flight.From = Places[i].Flight.To = NamePlace(i) + Look->Flight.To;
	}
	Sounds.Add(ESD2MenuSound::Whoosh);
}

void FSD2NameEntry::Close()
{
	// 0x800c27f0
	const FSD2NameFlightLook& Flight = Look->Flight;
	const bool bLong = Flight.LongFrom > 0 && Next >= Flight.LongFrom && Look->LettersInLine > 0;
	for (int32 i = 0; i < Next; ++i)
	{
		FFlight& F = Places[i].Flight;
		Leave(F);
		const FIntPoint Spread = bLong ? FIntPoint((i % Look->LettersInLine - Look->LettersInLine / 2) * Flight.LongStep.X, i / Look->LettersInLine * Flight.LongStep.Y) : FIntPoint((i - Next / 2) * Next, 0);
		F.To = bTaken ? FIntPoint(NamePlace(i).X + Spread.X, Flight.SpreadAt + Spread.Y) : FIntPoint(Flight.LeavesTo, F.From.Y);
	}
}

FString FSD2NameEntry::GetName() const
{
	FString Name;
	for (int32 i = 0; i < Next; ++i)
	{
		Name.AppendChar(Places[i].Letter);
	}
	return Name.TrimEnd();
}

// ---------------------------------------------------------------------------------------------------------------- letters on their way

FIntPoint FSD2NameEntry::WhereIs(const FFlight& Flight, int32 Frames) const
{
	// (SD2 takes half a letter's width off here and once more when it draws it: there it jumps when it turns round)
	const int32 T = FMath::Clamp(Flight.T - 1, 0, Frames);
	return Flight.From + FIntPoint((Flight.To.X - Flight.From.X) * T / Frames, (Flight.To.Y - Flight.From.Y) * T * T / (Frames * Frames));
}

void FSD2NameEntry::Leave(FFlight& Flight) const
{
	// 0x800c36e8
	const FSD2NameFlightLook& L = Look->Flight;
	if (Flight.State == FFlight::EState::Rests || Flight.State == FFlight::EState::None)
	{
		Flight.From = Flight.To;
	}
	else
	{
		const int32 Frames = Flight.State == FFlight::EState::Comes ? L.Frames : L.ShortFrames;
		const int32 ToGo = FMath::DivideAndRoundDown(Frames - (Flight.T - L.RestFrames), L.SidewaysFrames);
		const FIntPoint Now = WhereIs(Flight, Frames);
		Flight.To.X = Now.X + (Flight.To.X < Now.X ? -ToGo : ToGo) * L.Sideways;
		Flight.From = Now;
	}
	Flight.To.Y = L.FallsTo;
	Flight.T = 1;
	Flight.State = FFlight::EState::Leaves;
}

void FSD2NameEntry::Write(TCHAR Letter, FIntPoint From)
{
	// 0x800c34fc
	const FSD2NameFlightLook& L = Look->Flight;
	FPlace& Place = Places[Next];
	FFlight& F = Place.Flight;
	Place.Letter = Letter;
	Place.bWritten = false;
	if (F.State == FFlight::EState::Leaves && F.T < L.TakeOverFrames)
	{
		F.From = WhereIs(F, L.ShortFrames);
		F.State = FFlight::EState::TakesOver;
	}
	else
	{
		F.From = From + L.From - FIntPoint(WidthOf(L.Letter.Font, FString::Chr(Letter)) >> 1, 0);
		F.State = FFlight::EState::Comes;
	}
	F.To = NamePlace(Next) + L.To;
	F.Letter = Letter;
	F.T = 1;
	PlacePulse = 0;
	++Next;
}

void FSD2NameEntry::TakeAway()
{
	if (Next > 0)
	{
		--Next;
		PlacePulse = 0;
		Places[Next].Letter = 0;
		Places[Next].bWritten = false;
		Leave(Places[Next].Flight);
	}
}

void FSD2NameEntry::DrawFlight(FSD2MenuCanvas& C, FFlight& Flight) const
{
	// 0x800c3084
	using EState = FFlight::EState;
	const FSD2NameFlightLook& L = Look->Flight;
	if (Flight.State == EState::None || Flight.State == EState::Rests)
	{
		return;
	}
	const int32 Frames = Flight.State == EState::Comes ? L.Frames : L.ShortFrames;
	if (Flight.T > Frames + L.RestFrames)
	{
		Flight.State = Flight.State == EState::Leaves ? EState::None : EState::Rests;
		Flight.T = 0;
		return;
	}
	const FIntPoint Way = Flight.To - Flight.From;
	const int32 Half = WidthOf(L.Letter.Font, FString::Chr(Flight.Letter)) >> 1;
	for (int32 i = 0; i < L.Images; ++i)
	{
		const int32 T = FMath::Max(0, Flight.T - 1 - i * L.FramesApart);
		if (T > Frames && i > 0)
		{
			continue;
		}
		const FIntPoint At = T > Frames ? Flight.To : Flight.From + FIntPoint(Way.X * T / Frames, Way.Y * T * T / (Frames * Frames) - Half);
		// what leaves gets darker on its way
		const int32 Light = (L.LightSteps - i) * L.Light;
		const int32 Left = Frames - (FMath::Min(T, Frames) >> 1);
		C.Text(L.Letter.Font, FString::Chr(Flight.Letter), At.X, At.Y, Grey(Flight.State == EState::Leaves ? Light * Left * (32 / Frames) / 32 : Light, Semi), L.Letter.Depth);
	}
	++Flight.T;
}

// ---------------------------------------------------------------------------------------------------------------- what is drawn

void FSD2NameEntry::DrawPlace(FSD2MenuCanvas& C, FPlace& Place, int32 Index)
{
	// 0x800c3984
	const FIntPoint At = NamePlace(Index);
	if (Place.bWritten)
	{
		C.Text(Look->Name.Font, FString::Chr(Place.Letter), At.X, At.Y, Word(Look->Name.Colour, Look->Name.bGlows ? Semi : 0), Look->Name.Depth);
		return;
	}
	if (Place.Letter)
	{
		Place.bWritten = Place.Flight.State == FFlight::EState::Rests;
		return;
	}
	const FSD2MenuBarLook& Empty = Look->Empty;
	const uint32 Colour = Index == Next ? Blink(Look->NextColour, PlacePulse++) : Word(Empty.Colour, Semi);
	C.Rect(At.X + Empty.Place.X, At.Y + Empty.Place.Y, Empty.Size.X, Empty.Size.Y, Colour, Empty.Depth);
}

void FSD2NameEntry::DrawParts(FSD2MenuCanvas& C, const TArray<FSD2NameCursorPart>& Parts, FIntPoint At, int32 Pulse) const
{
	for (const FSD2NameCursorPart& Part : Parts)
	{
		const FSD2MenuPictureLook& P = Part.Picture;
		if (!C.Shows(At.Y + P.Place.Y, SizeOf(P.Picture).Y))
		{
			continue;
		}
		const uint32 Colour = Part.bPulses && Pulse > 0 ? Blink(Look->PulseColour, Pulse - 1) : Word(Part.Colour, Part.bGlows ? Semi : 0);
		C.Sprite(P.Picture, At.X + P.Place.X, At.Y + P.Place.Y, Colour, P.Depth);
	}
}

void FSD2NameEntry::Draw(FSD2MenuCanvas& C)
{
	const FSD2NameEntryLook& L = *Look;
	const bool bCloses = Phase == EPhase::Closes;
	const int32 Moved = FMath::Min(Count, L.MoveFrames);
	auto Along = [&L, Moved](int32 From, int32 To) { return From + (((To - From) * Moved * 0x100 / L.MoveFrames) >> 8); };

	// 0x800c5250, 0x800c5110
	C.TextAt(L.Heading, L.Text, bCloses ? Along(L.Heading.Place.X, L.HeadingFrom) : Phase == EPhase::Opens ? Along(L.HeadingFrom, L.Heading.Place.X) : L.Heading.Place.X);
	for (const FSD2MenuBarLook& Line : L.Lines)
	{
		const int32 Left = Line.Place.X, Right = Left + Line.Size.X;
		const int32 X0 = bCloses ? Along(Left, Right) : Left, X1 = Phase == EPhase::Opens ? Along(Left, Right) : Right;
		if (X0 < X1)
		{
			C.Rect(X0, Line.Place.Y, X1 - X0 + 1, Line.Size.Y, Word(Line.Colour), Line.Depth);
		}
	}
	const int32 Light = bCloses ? FMath::Max(0, L.Light - Count * L.LightOut) : FMath::Min(L.Light, FMath::Max(0, Count - 1) * L.LightIn);
	for (const FSD2MenuPictureLook& Prompt : L.Prompts)
	{
		if (Phase != EPhase::Opens)
		{
			C.Sprite(Prompt, Grey(Light, Light > 0 || !bCloses ? Semi : 0));
		}
	}
	for (FPlace& Place : Places)
	{
		DrawFlight(C, Place.Flight);
	}
	if (!bCloses)
	{
		C.Sprite(L.NameWord, Grey(128));
		for (int32 i = 0; i < Places.Num(); ++i)
		{
			DrawPlace(C, Places[i], i);
		}
	}
	if (Phase == EPhase::Opens && Count == 0)
	{
		return;
	}
	for (int32 i = 0; i < NumLetters(); ++i)
	{
		const FIntPoint At = PlaceOf(i);
		if (i == Cursor)
		{
			DrawParts(C, L.ChosenLetter, At, LetterPulse++);
		}
		const FString Letter = FString::Chr(LetterAt(i));
		const FSD2NameWideLetter* Wide = L.WideLetters.FindByPredicate([&Letter](const FSD2NameWideLetter& W) { return W.Letter.Equals(Letter, ESearchCase::CaseSensitive); });
		C.Text(L.Letter.Font, Letter, At.X - (WidthOf(L.Letter.Font, Letter) >> 1) - (Wide ? Wide->Left : 0), At.Y, Word(L.Letter.Colour, L.Letter.bGlows ? Semi : 0), L.Letter.Depth);
	}
	const bool bHasWords = WordsAt.Num() == L.Buttons.Num();
	WordsAt.SetNum(L.Buttons.Num());
	for (int32 i = 0; i < L.Buttons.Num(); ++i)
	{
		const FSD2MenuPictureLook& ItsWord = L.Buttons[i].Word;
		if (bHasWords && C.Shows(WordsAt[i].Y, SizeOf(ItsWord.Picture).Y))
		{
			C.Sprite(ItsWord.Picture, WordsAt[i].X, WordsAt[i].Y, Word(L.WordColour, Semi), ItsWord.Depth);
		}
		const FIntPoint At = PlaceOf(NumLetters() + i);
		WordsAt[i] = At + ItsWord.Place;
		const bool bChosen = i == GetButton();
		DrawParts(C, bChosen ? L.ChosenBall : L.Ball, At, BallPulse);
		BallPulse += bChosen ? 1 : 0;
	}
}

// ---------------------------------------------------------------------------------------------------------------- the buttons

void FSD2NameEntry::Move(FIntPoint By)
{
	// 0x800c3b9c
	const int32 Letters = NumLetters(), Columns = Look->Columns, Buttons = Look->Buttons.Num();
	if (By.Y != 0)
	{
		if (Cursor >= Letters)
		{
			const int32 To = Column != INDEX_NONE ? Column : Look->Buttons.IsValidIndex(GetButton()) ? Look->Buttons[GetButton()].HomeColumn : 0;
			Cursor = By.Y < 0 ? Letters - Columns + To : To;
		}
		else if (Cursor + By.Y * Columns >= 0 && Cursor + By.Y * Columns < Letters)
		{
			Cursor += By.Y * Columns;
		}
		else
		{
			Column = Cursor % Columns;
			const int32 Button = Look->Buttons.FindLastByPredicate([this](const FSD2NameButtonLook& B) { return B.FirstColumn != INDEX_NONE && B.FirstColumn <= Column; });
			Cursor = Letters + FMath::Max(0, Button);
		}
	}
	else if (Cursor >= Letters)
	{
		Column = INDEX_NONE;
		Cursor = Letters + (GetButton() + By.X + Buttons) % Buttons;
	}
	else
	{
		const int32 InRow = Cursor % Columns;
		Cursor += (InRow + By.X + Columns) % Columns - InRow;
	}
}

void FSD2NameEntry::Press(bool bFresh, TArray<ESD2MenuSound>& Sounds)
{
	const bool bFull = Next >= Places.Num();
	if (Cursor < NumLetters())
	{
		if (!bFull || bFresh)
		{
			Sounds.Add(bFull ? ESD2MenuSound::No : ESD2MenuSound::Toggle);
		}
		if (!bFull)
		{
			Write(LetterAt(Cursor), PlaceOf(Cursor));
		}
		return;
	}
	if (!bFresh || !Look->Buttons.IsValidIndex(GetButton()))
	{
		return;
	}
	switch (Look->Buttons[GetButton()].Does)
	{
	case ESD2NameButton::Space:
		Sounds.Add(bFull ? ESD2MenuSound::No : ESD2MenuSound::Toggle);
		if (!bFull)
		{
			Write(Blank, FIntPoint::ZeroValue);
		}
		break;
	case ESD2NameButton::BackSpace:
		Sounds.Add(Next > 0 ? ESD2MenuSound::Toggle : ESD2MenuSound::No);
		TakeAway();
		break;
	case ESD2NameButton::Letters:
	case ESD2NameButton::Signs:
		bSecondLetters = Look->Buttons[GetButton()].Does == ESD2NameButton::Signs;
		Sounds.Add(ESD2MenuSound::Toggle);
		break;
	case ESD2NameButton::Decision:
		if (GetName().IsEmpty())
		{
			Sounds.Add(ESD2MenuSound::No);
			break;
		}
		[[fallthrough]];
	case ESD2NameButton::Exit:
		bTaken = Look->Buttons[GetButton()].Does == ESD2NameButton::Decision;
		Sounds.Add(bTaken ? ESD2MenuSound::Select : ESD2MenuSound::Back);
		Phase = EPhase::Decided;
		break;
	}
}

void FSD2NameEntry::Input(const FSD2MenuPad& Pad, TArray<ESD2MenuSound>& Sounds)
{
	// 0x800c2154. A letter that is held is written again and again
	const uint16 Fresh = Pad.Edge(), Pressed = Fresh | Pad.EdgeRepeat();
	if ((Pressed & SD2Pad::Cross) && !(Pad.Held & SD2Pad::Triangle))
	{
		Press((Fresh & SD2Pad::Cross) != 0, Sounds);
	}
	else if ((Pressed & SD2Pad::Triangle) && !(Pad.Held & SD2Pad::Cross))
	{
		if (Next > 0 || (Fresh & SD2Pad::Triangle))
		{
			Sounds.Add(Next > 0 ? ESD2MenuSound::Back : ESD2MenuSound::No);
		}
		TakeAway();
	}
	// up and down with left or right: one after the other
	const bool bOdd = (Count & 1) != 0, bUp = (Pressed & SD2Pad::Up) != 0, bDown = (Pressed & SD2Pad::Down) != 0;
	const FIntPoint By = bOdd && bUp ? FIntPoint(0, -1) : bOdd && bDown ? FIntPoint(0, 1) : Pressed & SD2Pad::Right ? FIntPoint(1, 0) : bUp ? FIntPoint(0, -1) : bDown ? FIntPoint(0, 1)
		: Pressed & SD2Pad::Left ? FIntPoint(-1, 0) : FIntPoint::ZeroValue;
	const int32 Decision = NumLetters() + FMath::Max(0, Look->IndexOf(ESD2NameButton::Decision));
	if (By != FIntPoint::ZeroValue)
	{
		Move(By);
		Sounds.Add(ESD2MenuSound::Move);
	}
	else if ((Pressed & SD2Pad::Start) && Cursor != Decision)
	{
		Cursor = Decision;
		Sounds.Add(ESD2MenuSound::Move);
	}
}

void FSD2NameEntry::Tick(const FSD2MenuPad& Pad, FSD2MenuCanvas& C, TArray<ESD2MenuSound>& Sounds)
{
	// 0x800c1cac
	if (Phase == EPhase::Over)
	{
		return;
	}
	if (Phase == EPhase::Waits)
	{
		Input(Pad, Sounds);
	}
	Draw(C);
	switch (Phase)
	{
	case EPhase::Opens:
		if (Count + 1 >= Look->OpenFrames)
		{
			Phase = EPhase::Waits;
			Count = 0;
			return;
		}
		break;
	case EPhase::Decided:
		Close();
		Phase = EPhase::Closes;
		Count = 0;
		return;
	case EPhase::Closes:
		Phase = Count >= Look->OpenFrames ? EPhase::Over : Phase;
		break;
	default:
		break;
	}
	++Count;
}

FString FSD2NameEntry::DebugState() const
{
	static const TCHAR* Names[] = { TEXT("Opens"), TEXT("Waits"), TEXT("Decided"), TEXT("Closes"), TEXT("Over") };
	return FString::Printf(TEXT("name %s/%d '%s' cursor %d%s"), Names[int32(Phase)], Count, *GetName(), Cursor, bTaken ? TEXT(" taken") : TEXT(""));
}
