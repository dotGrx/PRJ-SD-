// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2RulesScreen.h"
#include "SD2/Arena/SD2ArenaData.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/Wrestler/SD2Locomotion.h"
#include "Engine/Texture2D.h"

using namespace SD2Menu;

void FSD2RulesScreen::LoadRows()
{
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	Rows.Reset();
	for (const FSD2RulesRow& Each : Page->Rows)
	{
		if (bLookOnly && (Each.Rule == ESD2RulesRow::Default || Each.Rule == ESD2RulesRow::Decision))
		{
			continue;
		}
		FRow& Row = Rows.AddDefaulted_GetRef();
		Row.Data = &Each;
		Row.Value = Each.Default;
		// ARENAS and MATS: everything the game has, RANDOM behind it
		for (int32 i = 0; Catalog && Each.Rule == ESD2RulesRow::Arena && i < Catalog->Arenas.Num(); ++i)
		{
			Row.Names.Add(Catalog->HasArena(i) ? Catalog->LoadArena(i)->MenuName : FString());
		}
		for (int32 i = 0; Catalog && Each.Rule == ESD2RulesRow::Mat && i < Catalog->Mats.Num(); ++i)
		{
			Row.Names.Add(Catalog->Mats[i].MenuName);
		}
		for (const FSD2RulesValue& V : Each.Values)
		{
			Row.Names.Add(V.Name);
		}
		NameValues(Row);
	}
}

int32 FSD2RulesScreen::FRow::Find(TFunctionRef<bool(int32)> Fits) const
{
	const int32 i = Data->Values.IndexOfByPredicate([&Fits](const FSD2RulesValue& V) { return Fits(V.Number); });
	return i != INDEX_NONE ? i : Value;
}

ESD2RuleOption FSD2RulesScreen::ByType(const FRow& Row) const
{
	if (!R || !R->Type)
	{
		return ESD2RuleOption::PlayersChoice;
	}
	const FSD2RuleOptions& O = R->Type->Options;
	switch (Row.Data->Rule)
	{
	case ESD2RulesRow::KnockOuts: return O.KnockOuts;
	case ESD2RulesRow::Submissions: return O.Submissions;
	case ESD2RulesRow::RopeBreaks: return O.RopeBreaks;
	case ESD2RulesRow::LeavingTheRing: return O.LeavingTheRing;
	case ESD2RulesRow::RingOutCount: return O.RingOutCount;
	case ESD2RulesRow::RunIns: return O.RunIns;
	case ESD2RulesRow::Disqualification: return O.Disqualification;
	case ESD2RulesRow::MatchLength: return O.bFixedLength ? ESD2RuleOption::AlwaysOn : ESD2RuleOption::PlayersChoice;
	default: return ESD2RuleOption::PlayersChoice;
	}
}

bool FSD2RulesScreen::IsFixed(int32 Row) const
{
	return ByType(Rows[Row]) != ESD2RuleOption::PlayersChoice || (Rows[Row].Data->Rule == ESD2RulesRow::Arena && OnlyArena() >= 0);
}

int32 FSD2RulesScreen::OnlyArena() const
{
	return R && R->Type ? R->Type->GetOnlyArena() : INDEX_NONE;
}

int32 FSD2RulesScreen::LengthIndex(const FRow& Row, int32 Minutes) const
{
	const int32 Wanted = Minutes == 0 && R && R->Type ? R->Type->Options.MinutesForNoLimit : Minutes;
	return Row.Find([Wanted](int32 Number) { return Number == Wanted; });
}

bool FSD2RulesScreen::CanBeChosen(int32 V) const
{
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	const USD2MatchTypeData* Type = R ? R->Type : nullptr;               // (none: the options hold for every kind of match)
	if (!Catalog)
	{
		return true;
	}
	const FSD2RulesRow& Row = *Rows[Cursor].Data;
	switch (Row.Rule)
	{
	case ESD2RulesRow::MatchLength:
		// a match that needs an end has no NO LIMIT
		return !Type || Type->Options.MinutesForNoLimit == 0 || !Row.Values.IsValidIndex(V) || Row.Values[V].Number > 0;
	case ESD2RulesRow::Arena:
		// (V = the number of arenas: RANDOM)
		return V >= Catalog->Arenas.Num() || (Catalog->IsOffered(V) && (!Type || Type->Arenas == ESD2ArenaChoice::All || Catalog->HasRing(V)));
	case ESD2RulesRow::Mat:
		return V >= Catalog->Mats.Num() || Catalog->IsMatOffered(V);
	default:
		return true;
	}
}

int32 FSD2RulesScreen::NextValue(int32 V, int32 Step) const
{
	const int32 Num = Rows[Cursor].Names.Num();
	for (int32 n = 0; n < Num; ++n)
	{
		V = (V + Step + Num) % Num;
		if (CanBeChosen(V))
		{
			break;
		}
	}
	return V;
}

UTexture2D* FSD2RulesScreen::PreviewPicture() const
{
	// (FUN_800bf610 loads it with the button; the row's text follows a frame later)
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	const int32 V = PopupValue;
	if (!Catalog)
	{
		return nullptr;
	}
	if (Rows[Cursor].Data->Rule == ESD2RulesRow::Arena)
	{
		return Art->Load(V >= Catalog->Arenas.Num() ? Catalog->RandomArenaPicture : Catalog->HasArena(V) ? Catalog->LoadArena(V)->MenuPicture : nullptr);
	}
	return Art->Load(V >= Catalog->Mats.Num() ? Catalog->RandomMatPicture : Catalog->Mats.IsValidIndex(V) ? Catalog->Mats[V].MenuPicture : nullptr);
}

void FSD2RulesScreen::Start(const FSD2MenuArt& InArt, const FSD2RulesLook& InLook, const FSD2RulesPage& InPage)
{
	Art = &InArt;
	Look = &InLook;
	Page = &InPage;
	Sounds.Reset();
	bSaved = false;
	Chosen = nullptr;
	bOptionsChanged = false;
	bPopup = false;
	Grow = 0;
	Cursor = 0;
	Frame9C = 0;
	N = 0;
	LoadRows();
}

void FSD2RulesScreen::Begin(const FSD2MenuArt& InArt, const FSD2RulesLook& InLook, const FSD2RulesPage& InPage, const FSD2GameOptions& InOptions, int32 FirstRow)
{
	// FUN_800a8678, FUN_800a9ef4, FUN_800b2ab0, FUN_800b111c
	R = nullptr;
	Options = OptionsBefore = InOptions;
	Start(InArt, InLook, InPage);
	for (FRow& Row : Rows)
	{
		const int32 Now = Options.GetNumber(Row.Data->Option);
		const bool bSwitch = FSD2GameOptions::GetSwitches().Contains(Row.Data->Option);
		Row.Value = Row.IsVenue() ? Now : Row.Find([Now, bSwitch](int32 Number) { return bSwitch ? (Number != 0) == (Now != 0) : Number == Now; });
	}
	Cursor = FMath::Clamp(FirstRow, 0, Rows.Num() - 1);
	Show();
}

void FSD2RulesScreen::Begin(const FSD2MenuArt& InArt, int32 InKind, FSD2MatchRuleSetup& Rules)
{
	Kind = InKind;
	R = &Rules;
	Start(InArt, InArt->Rules, InArt->Rules.Pages[Kind - 1]);
	// the values of this match (FUN_800bd754 / FUN_800befa4); the cursor starts on the first row that can be changed
	const FSD2MatchRules& M = Rules.Rules;
	for (FRow& Row : Rows)
	{
		auto Is = [&Row](bool bOn) { Row.Value = Row.Find([bOn](int32 Number) { return (Number != 0) == bOn; }); };
		switch (Row.Data->Rule)
		{
		case ESD2RulesRow::KnockOuts: Is(M.bKnockOuts); break;               // KO             0x80096369
		case ESD2RulesRow::Submissions: Is(M.bSubmissions); break;           // GIVE UP        0x8009636D
		case ESD2RulesRow::RopeBreaks: Is(M.bRopeBreaks); break;             // ROPE BREAK     0x8009636A
		case ESD2RulesRow::LeavingTheRing: Is(!M.bNoExits); break;           // RING OUT       0x80096370
		case ESD2RulesRow::RingOutCount: Is(M.bRingOutCount); break;         // RING OUT COUNT 0x8009636B
		case ESD2RulesRow::Entrances: Is(Rules.bEntrances); break;           // ENTRANCES      0x80096366
		case ESD2RulesRow::RunIns: Is(Rules.bRunIns); break;                 // INTERFERENCE   0x8010D9A4
		case ESD2RulesRow::Disqualification: Is(M.bDisqualification); break;
		case ESD2RulesRow::MatchLength: Row.Value = LengthIndex(Row, M.Minutes); break;      // MATCH LENGTH 0x8009636E
		case ESD2RulesRow::ChargeSpeed: Row.Value = Row.Find([&Rules](int32 Number) { return Number == Rules.ChargeSpeed; }); break;
		case ESD2RulesRow::Arena: Row.Value = OnlyArena() >= 0 ? OnlyArena() : Rules.Arena; break;
		case ESD2RulesRow::Mat: Row.Value = Rules.Mat; break;
		default: break;
		}
	}
	while (!bLookOnly && Cursor < Rows.Num() - 1 && IsFixed(Cursor))
	{
		++Cursor;
	}
	Cursor = bLookOnly ? INDEX_NONE : Cursor;
	Show();
}

void FSD2RulesScreen::Show()
{
	// objects in creation order: the row bullets, the cursor's glow, [RULES 2: the value arrows], the underline
	World.Reset();
	World.Look = &**Art;
	for (FRow& Row : Rows)
	{
		Row.Ball = World.Sprite(Look->Ball.Picture);
	}
	Glow = World.Sprite(Look->Glow.Picture);
	ArrowUp.Reset();
	ArrowDown.Reset();
	if (Rows.ContainsByPredicate([](const FRow& Row) { return Row.IsVenue(); }))
	{
		ArrowUp = World.Sprite(Look->Up);
		ArrowDown = World.Sprite(Look->Down);
		ArrowUp->bVisible = ArrowDown->bVisible = false;
	}
	ArrowBounce[0] = ArrowBounce[1] = 0;
	bUnderline = false;
	UnderlineCount = Look->UnderlineStart;
	ArrowCount = 0;                                 // calibrated: count 72 on the first main frame
	Light(true);
	Phase = EPhase::Intro;
	PhaseFrame = 0;
}

void FSD2RulesScreen::Light(bool bOn)
{
	if (Rows.IsValidIndex(Cursor))
	{
		Rows[Cursor].Ball->SetPicture(bOn ? Look->ChosenBall : Look->Ball.Picture);
	}
}

void FSD2RulesScreen::Defaults()
{
	// DEFAULT: the table values (PTR_DAT_800f81a4 / PTR_s_INTERFERENCE_800f81e4), the type's fixed rules
	for (FRow& Row : Rows)
	{
		Row.Value = Row.Data->Default;
		const ESD2RuleOption O = ByType(Row);
		if (Row.Data->Rule == ESD2RulesRow::Arena && OnlyArena() >= 0)
		{
			Row.Value = OnlyArena();
		}
		else if (O != ESD2RuleOption::PlayersChoice)
		{
			Row.Value = Row.Data->Rule == ESD2RulesRow::MatchLength ? LengthIndex(Row, R->Type->Rules.Minutes)
				: Row.Find([O](int32 Number) { return (Number != 0) == (O == ESD2RuleOption::AlwaysOn); });
		}
		if (Row.Data->bAtOnce)
		{
			Keep(Row);
		}
	}
}

void FSD2RulesScreen::Keep(const FRow& Row)
{
	if (!R && Row.Data->HasValues())
	{
		const int32 Number = Row.IsVenue() ? Row.Value : Row.Data->Values.IsValidIndex(Row.Value) ? Row.Data->Values[Row.Value].Number : 0;
		bOptionsChanged |= Options.GetNumber(Row.Data->Option) != Number;
		Options.SetNumber(Row.Data->Option, Number);
	}
}

void FSD2RulesScreen::Changed(const FRow& Row)
{
	if (Row.Data->bAtOnce)
	{
		Keep(Row);
	}
}

bool FSD2RulesScreen::Save()
{
	if (!R)
	{
		// FUN_800a9df4, FUN_800ac290, FUN_800b3ffc: 0x80095E7C ..
		for (const FRow& Row : Rows)
		{
			Keep(Row);
		}
		return true;
	}
	// FUN_800beea4 (this match: 0x80096369 / 6D / 6A / 70 / 6B / 66), FUN_800c130c: 0x8010D9A4, 0x8009636E (minutes), 0x80096367,
	// 0x80096344, 0x80096346
	FSD2MatchRules& M = R->Rules;
	for (const FRow& Row : Rows)
	{
		const int32 Number = Row.Data->Values.IsValidIndex(Row.Value) ? Row.Data->Values[Row.Value].Number : 0;
		switch (Row.Data->Rule)
		{
		case ESD2RulesRow::KnockOuts: M.bKnockOuts = Number != 0; break;
		case ESD2RulesRow::Submissions: M.bSubmissions = Number != 0; break;
		case ESD2RulesRow::RopeBreaks: M.bRopeBreaks = Number != 0; break;
		case ESD2RulesRow::LeavingTheRing: M.bNoExits = Number == 0; break;
		case ESD2RulesRow::RingOutCount: M.bRingOutCount = Number != 0; break;
		case ESD2RulesRow::Entrances: R->bEntrances = Number != 0; break;
		case ESD2RulesRow::RunIns: R->bRunIns = Number != 0; break;
		case ESD2RulesRow::Disqualification: M.bDisqualification = Number != 0; break;
		case ESD2RulesRow::MatchLength: M.Minutes = Number; break;
		case ESD2RulesRow::ChargeSpeed: R->ChargeSpeed = Number; break;
		case ESD2RulesRow::Arena: R->Arena = Row.Value; break;
		case ESD2RulesRow::Mat: R->Mat = Row.Value; break;
		default: break;
		}
	}
	return true;
}

bool FSD2RulesScreen::Tick(uint16 Held, FSD2MenuBackground& Bg, FSD2MenuCanvas& C)
{
	Sounds.Reset();
	bOptionsChanged = false;
	switch (Phase)
	{
	case EPhase::Intro:
		// FUN_800bdc30
		N = PhaseFrame + 1;
		Pad.Read(Held);
		Frame(Bg, C);
		if (++PhaseFrame >= Look->Rows.Frames)
		{
			Bg.Prompts = ESD2MenuPrompts::Below;             // FUN_800aa734(bg, 0) + FUN_800aabcc(bg, 0)
			Bg.FadePromptsIn();
			N = 0;
			Phase = EPhase::Main;
			PhaseFrame = 0;
		}
		return true;
	case EPhase::Main:
		Pad.Read(Held);
		Frame(Bg, C);
		Input(Bg);
		return true;
	case EPhase::Outro:
		// (+0x7C = 0, -1 ..: one step short)
		N = -PhaseFrame;
		Pad.Read(Held);
		Frame(Bg, C);
		if (++PhaseFrame >= Look->Rows.Frames)
		{
			if (!bSaved && !(Options == OptionsBefore))
			{
				Options = OptionsBefore;                     // left without DECISION: what counted at once doesn't any more
				bOptionsChanged = true;
			}
			Phase = EPhase::Finished;
		}
		return true;
	default:
		return false;
	}
}

void FSD2RulesScreen::UpdateUnderlineAndArrows()
{
	// the colour objects run every frame (draw entries)
	UnderlineCount = (UnderlineCount + Look->UnderlinePulse) & 0xFF;
	ArrowCount = (ArrowCount + Look->ArrowPulse) & 0xFF;
	if (ArrowUp && ArrowDown)
	{
		auto Jump = [this](int32& At)
		{
			const int32 By = Look->ArrowJump.IsValidIndex(At) ? Look->ArrowJump[At] : 0;
			At = At > 0 && At + 1 < Look->ArrowJump.Num() ? At + 1 : 0;
			return By;
		};
		ArrowUp->Y = Look->Up.Place.Y - Jump(ArrowBounce[0]);
		ArrowDown->Y = Look->Down.Place.Y + Jump(ArrowBounce[1]);
		ArrowUp->Colour = ArrowDown->Colour = Semi | Pulse(Look->ArrowColour, ArrowCount);
	}
}

void FSD2RulesScreen::Frame(FSD2MenuBackground& Bg, FSD2MenuCanvas& C)
{
	World.C = &C;
	World.Bg = &Bg;
	// FUN_800bdbd0: pad (read by Tick), objects, header, rows (bRowsFirst: a page that is an object itself, the first that is drawn: FUN_800b1478)
	UpdateUnderlineAndArrows();
	World.Update();
	if (Page->bRowsFirst)
	{
		DrawTitleAndRows(C);
	}
	World.Draw();
	// the underline (an object drawn after the bullets and the glow)
	if (bUnderline)
	{
		C.Rect(Look->UnderlinePlace.X, UnderlineY, Page->UnderlineLength, 2, Pulse(Look->LineColour, UnderlineCount), Look->UnderlineDepth);
	}
	if (!Page->bRowsFirst)
	{
		DrawTitleAndRows(C);
	}
	++Frame9C;
}

void FSD2RulesScreen::DrawTitleAndRows(FSD2MenuCanvas& C)
{
	// FUN_800be98c / FUN_800c0a70: the header, the ball (FUN_800c14cc; without a sound); RULES 2 hides the arrows
	if (N == 0 || N > Look->TitleFrame)
	{
		C.Text(Look->Title, Page->Title);
	}
	if (N == 1 && Phase == EPhase::Intro)
	{
		Shot.Start(World, Look->Shot);
	}
	if (ArrowUp)
	{
		ArrowUp->bVisible = ArrowDown->bVisible = false;
	}
	DrawRows(C);
}

void FSD2RulesScreen::DrawRows(FSD2MenuCanvas& C)
{
	// FUN_800be510 / FUN_800c0470
	Glow->Colour = Grey(World.Look->Glow.GetBrightness(Frame9C), Semi);
	Glow->bVisible = N == 0;
	bUnderline = false;
	for (int32 r = 0; r < Rows.Num(); ++r)
	{
		const FRow& Row = Rows[r];
		const int32 Y = Look->Rows.GetHeight(r, Rows.Num(), N);
		const bool bBright = r == Cursor || bLookOnly;
		const FColor NameColour = bLookOnly ? LookOnlyColour.Get(Look->Name.Colour) : bBright ? Look->Name.Colour : Look->OtherNameColour;
		C.Text(Look->Name.Font, Row.Data->Name, Look->Name.Place.X, Y + Look->Name.Place.Y, Word(NameColour), Look->Name.Depth);
		if (const FString S = GetValueName(Row); !S.IsEmpty())
		{
			C.Text(Look->ValueFont, S, Page->ValueRight - C.WidthOf(Look->ValueFont, S), Y, Word(bBright ? Look->ValueColour : Look->OtherValueColour), Page->ValueDepth);
		}
		Row.Ball->X = Look->Ball.Place.X;
		Row.Ball->Y = Y + Look->Ball.Place.Y;
		Row.Ball->Z = Look->Ball.Depth;
		if (r != Cursor || N != 0)
		{
			continue;
		}
		Glow->Put(Look->Glow.Place.X, Y + Look->Glow.Place.Y, Look->Glow.Depth);
		const int32 LineX = Look->UnderlinePlace.X, LineY = Y + Look->UnderlinePlace.Y;
		if (!bPopup)
		{
			UnderlineY = LineY;
			bUnderline = true;
			continue;
		}
		Grow = FMath::Min(Grow + 1, Look->PopupFrames);
		auto Line = [&](int32 To) { C.Bar(LineX, LineY + 1, To - LineX, Word(Look->LineColour), Look->UnderlineDepth); };
		if (Row.IsVenue())
		{
			// the line goes to the frame of the picture: from above to its right edge and down to it, else to its left edge
			const FIntPoint Corner = Look->FrameCorner;
			const bool bAbove = LineY + 1 < Corner.Y;
			Line(bAbove ? Corner.X + Look->FrameSize.X : Corner.X - 1);
			if (bAbove)
			{
				C.Bar(Corner.X + Look->FrameSize.X, LineY + 2, LineY + 3 - Corner.Y, Word(Look->LineColour), Look->UnderlineDepth);
			}
			DrawPreview(C);
		}
		else
		{
			Line(LineX + Page->PopupUnderlineLength);
			DrawPopup(C, Row, LineY);
		}
	}
}

void FSD2RulesScreen::DrawPopup(FSD2MenuCanvas& C, const FRow& Row, int32 LineY)
{
	// FUN_800bea08 (RULES 1) / FUN_800c0b14 (RULES 2): a box (2-pixel bars and 1-pixel lines) growing from the row's side, then the
	// values on a 50 % black backing
	const int32 Shown = GetShown(Row), All = Shown * Look->PopupStep, H = All + Look->PopupMargin;
	const int32 W = C.WidthOf(Look->ValueFont, Row.Data->PopupAsWideAs) + Row.Data->PopupExtraWidth;
	const ESD2PopupSide Side = Row.Data->Popup;
	const int32 X = Page->PopupLeft, Top = LineY - (Side == ESD2PopupSide::Below ? Look->PopupMargin : Side == ESD2PopupSide::Beside ? H / 2 : All);
	const bool bOpen = Grow >= Look->PopupFrames;
	const int32 h = bOpen ? H : (H / Look->PopupParts) * Grow, w = bOpen ? W : (W / Look->PopupParts) * Grow;
	const int32 Right = X + W, Bottom = Top + H, Depth = Look->PopupDepth;
	const uint32 Line = Word(Look->LineColour);
	C.Bar(X, Top, -h, Line, Depth);
	C.Line(Right, Bottom, Right, Bottom - h, Line, Depth);
	C.Line(Right + 1, Bottom, Right + 1, Bottom - h, Line, Depth);
	C.Line(Right, Top, Right - w, Top, Line, Depth);
	C.Line(Right, Top + 1, Right - w, Top + 1, Line, Depth);
	C.Bar(X, Bottom, w, Line, Depth);
	if (bOpen)
	{
		// (more than it shows: it goes on where the arrows are)
		auto Arrow = [&](const FSD2MenuPictureLook& Of, bool bMore, int32 AtY)
		{
			if (bMore)
			{
				C.Sprite(Of.Picture, Right - SizeOf(Of.Picture).X - Look->PopupMargin / 2, AtY, Semi | Pulse(Look->ArrowColour, ArrowCount), Page->PopupTextDepth);
			}
		};
		Arrow(Look->Up, PopupTop > 0, Top + Look->PopupMargin / 2);
		Arrow(Look->Down, PopupTop + Shown < Row.Names.Num(), Bottom - Look->PopupMargin / 2 - SizeOf(Look->Down.Picture).Y);
		for (int32 k = 0; k < Shown; ++k)
		{
			const FString& S = Row.Names[PopupTop + k];
			C.Text(Look->ValueFont, S, X + (W >> 1) - (C.WidthOf(Look->ValueFont, S) >> 1), Top + k * Look->PopupStep + Look->PopupMargin,
				Word(PopupTop + k == PopupValue ? Look->PopupColour : Look->OtherPopupColour), Page->PopupTextDepth);
		}
		C.Rect(X, Top, W, H, Semi, Page->PopupBackDepth);
	}
}

void FSD2RulesScreen::DrawPreview(FSD2MenuCanvas& C)
{
	// FUN_800c1078: the frame grows, then the picture of the arena or the mat and the value arrows
	const FIntPoint A = Look->FrameCorner, B = A + Look->FrameSize;
	const bool bOpen = Grow >= Look->PopupFrames;
	const int32 Down = bOpen ? Look->FrameSize.Y + 2 : Grow * Look->FrameSpeed, Across = bOpen ? Look->FrameSize.X - 1 : Grow * Look->FrameSpeed;
	const uint32 Line = Word(Look->LineColour);
	const int32 Depth = Look->PopupDepth;
	C.Bar(A.X, A.Y, 3 - Down, Line, Depth);
	C.Line(B.X - 1, B.Y, B.X - 1, B.Y + 5 - Down, Line, Depth);
	C.Line(B.X, B.Y, B.X, B.Y + 2 - Down, Line, Depth);
	C.Line(B.X - 1, A.Y, B.X - 1 - Across, A.Y, Line, Depth);
	C.Line(B.X - 1, A.Y + 1, B.X - 1 - Across, A.Y + 1, Line, Depth);
	C.Bar(A.X, B.Y, Across, Line, Depth);
	if (bOpen)
	{
		C.Quad(PreviewPicture(), Look->PicturePlace.X, Look->PicturePlace.Y, Look->PictureSize.X, Look->PictureSize.Y, Raw | Full, Look->PictureDepth);
		ArrowUp->bVisible = ArrowDown->bVisible = true;
	}
}

bool FSD2RulesScreen::Navigate(uint16 P)
{
	// FUN_800be05c / FUN_800bff80 (this match: rows fixed by the match type are passed over). The glow leaves after-images on
	// its row and, unless something is passed over, halfway to the next one
	const int32 Last = Rows.Num() - 1;
	const int32 By = (P & SD2Pad::Down) ? 1 : -1;
	if ((P & SD2Pad::Start) && Cursor != Last && Page->bStartForTheLastRow)
	{
		Light(false);
		Cursor = Last;
	}
	else if (P & (SD2Pad::Down | SD2Pad::Up))
	{
		Light(false);
		World.Ghost(*Glow, 0);
		Cursor += By;
		bool bNext = Cursor >= 0 && Cursor <= Last;
		if (Cursor > Last)
		{
			Cursor = 0;
		}
		while (Cursor >= 0 && Cursor <= Last && IsFixed(Cursor))
		{
			bNext = false;
			Cursor += By;
		}
		Cursor = Cursor < 0 ? Last : Cursor > Last ? 0 : Cursor;
		if (bNext)
		{
			World.Ghost(*Glow, By * (Look->Rows.GetStep(Rows.Num()) / 2));
		}
	}
	else
	{
		return false;
	}
	Light(true);
	Sounds.Add(ESD2MenuSound::Move);
	return true;
}

void FSD2RulesScreen::Input(FSD2MenuBackground& Bg)
{
	const uint16 E = Pad.Edge(), P = Pad.Pressed;
	bool bExit = false;
	if (bLookOnly)
	{
		if (E & (SD2Pad::Cross | SD2Pad::Triangle))
		{
			Sounds.Add((E & SD2Pad::Cross) ? ESD2MenuSound::Select : ESD2MenuSound::Back);
			bExit = true;
		}
	}
	else if (!bPopup)
	{
		if (Navigate(P) && Page->bOneButtonAtATime)
		{
			return;
		}
		if (E & SD2Pad::Cross)
		{
			Sounds.Add(ESD2MenuSound::Select);
			const ESD2RulesRow Rule = Rows[Cursor].Data->Rule;
			if (Rows[Cursor].Data->LeadsOut())
			{
				Chosen = Rows[Cursor].Data;
				bExit = true;
			}
			else if (Rule == ESD2RulesRow::Default)
			{
				Defaults();
			}
			else if (Rule == ESD2RulesRow::Decision)
			{
				bExit = bSaved = Save();
			}
			else
			{
				bPopup = true;
				Grow = 1;
				Before = Rows[Cursor].Value;
				PopupValue = FMath::Max(Before, 0);
				PopupTop = FMath::Clamp(PopupValue - GetShown(Rows[Cursor]) / 2, 0, Rows[Cursor].Names.Num() - GetShown(Rows[Cursor]));
			}
		}
		else if (E & SD2Pad::Triangle)
		{
			Sounds.Add(ESD2MenuSound::Back);
			Chosen = Rows.Last().Data->LeadsOut() ? Rows.Last().Data : nullptr;
			bExit = true;
		}
	}
	else if (Grow >= Look->PopupFrames)
	{
		// ARENAS / MATS: the value changes live, Up = next, Down = previous; a pop-up is a list from above to below
		int32& Value = Rows[Cursor].Value;
		const bool bLive = Rows[Cursor].IsVenue();
		Value = bLive ? PopupValue : Value;
		const uint16 Next = bLive ? SD2Pad::Up : SD2Pad::Down, Previous = bLive ? SD2Pad::Down : SD2Pad::Up;
		if (P & Next)
		{
			PopupValue = NextValue(PopupValue, 1);
			ArrowBounce[0] = bLive ? 1 : 0;
			Sounds.Add(ESD2MenuSound::Move);
		}
		if ((P & Previous) && !(bLive && (P & Next)))
		{
			PopupValue = NextValue(PopupValue, -1);
			ArrowBounce[1] = bLive ? 1 : 0;
			Sounds.Add(ESD2MenuSound::Move);
		}
		PopupTop = FMath::Clamp(PopupTop, PopupValue - GetShown(Rows[Cursor]) + 1, PopupValue);
		const bool bMoved = bLive && (P & (Next | Previous));
		if (!bMoved && (E & (SD2Pad::Cross | SD2Pad::Triangle)))
		{
			const bool bTake = (E & SD2Pad::Cross) != 0;
			Value = bTake ? PopupValue : Before;
			bPopup = false;
			if (bTake)
			{
				Changed(Rows[Cursor]);
			}
			Sounds.Add(bTake ? ESD2MenuSound::Select : ESD2MenuSound::Back);
		}
	}
	if (bExit)
	{
		Leave(Bg);
	}
}

void FSD2RulesScreen::Leave(FSD2MenuBackground& Bg)
{
	// the underline off, the prompts fade out, the rows slide down
	bUnderline = false;
	Bg.FadePromptsOut();
	Phase = EPhase::Outro;
	PhaseFrame = 0;
}

FString FSD2RulesScreen::DebugState() const
{
	static const TCHAR* Names[] = { TEXT("Intro"), TEXT("Main"), TEXT("Outro"), TEXT("Finished") };
	return FString::Printf(TEXT("%s phase=%s n=%d cursor=%d popup=%d pv=%d grow=%d saved=%d values=%s"),
		R ? *FString::Printf(TEXT("rules%d"), Kind) : Page ? *Page->Title : TEXT("-"), Names[int32(Phase)],
		N, Cursor, bPopup ? 1 : 0, PopupValue, Grow, bSaved ? 1 : 0, *FString::JoinBy(Rows, TEXT(","), [](const FRow& Row) { return FString::FromInt(Row.Value); }));
}
