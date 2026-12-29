// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2CardView.h"
#include "Algo/Count.h"
#include "Algo/NoneOf.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2SeasonData.h"
#include "SD2/Data/SD2TitleData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Season/SD2SeasonRules.h"
#include "SD2/Wrestler/SD2Locomotion.h"

using namespace SD2Menu;

void DrawOnItsSide(FSD2MenuCanvas& C, UTexture2D* Picture, int32 X, int32 Y, FIntPoint Size, const FColor& Colour, int32 Depth)
{
	const FIntPoint Texels = SizeOf(Picture);
	const int32 U = Texels.X - 1, V = Texels.Y - 1;
	const int32 XY[8] = { X, Y, X, Y - Size.X, X + Size.Y, Y, X + Size.Y, Y - Size.X };
	const int32 UV[8] = { 0, 0, U, 0, 0, V, U, V };
	if (Picture)
	{
		C.Poly(Picture, XY, UV, Word(Colour, Semi), Depth);
		C.Prims.Last().Abr = 0;
	}
}

void DrawOnItsSide(FSD2MenuCanvas& C, UTexture2D* Picture, const FSD2SidePictureLook& Look)
{
	DrawOnItsSide(C, Picture, Look.Place.X, Look.Place.Y, Look.Size, Look.Colour, Look.Depth);
}

// ================================================================================================================ a row

const FSD2SeasonMatchKind* FSD2CardRowPainter::KindOf(const FSD2CardRow& Row) const
{
	return Row.Match && Data.Matches.IsValidIndex(Row.Match->Kind) ? &Data.Matches[Row.Match->Kind] : nullptr;
}

const FSD2CardRowLayout* FSD2CardRowPainter::LayoutOf(const FSD2CardRow& Row) const
{
	const FSD2SeasonMatchKind* Kind = KindOf(Row);
	return Kind ? Look.Layouts.Find(Kind->Layout) : nullptr;
}

int32 FSD2CardRowPainter::HeightOf(const FSD2CardRow& Row) const
{
	const FSD2CardRowLayout* Layout = LayoutOf(Row);
	return Layout ? Layout->Height + Look.HigherPerPlayer * FMath::Max(0, Row.InRumble.Num() - 1) : 0;
}

void FSD2CardRowPainter::DrawMan(FSD2MenuCanvas& C, const FSD2CardColours& Colours, int32 Man, const FColor& Colour, int32 Y, int32 Player, ESD2CardResult Result) const
{
	const USD2WrestlerData* W = Man == FSD2CardMan::StillOpen ? nullptr : Data.FindPerson(Man);
	const FString S = W ? W->DisplayName : Look.Unknown;
	const int32 Depth = Look.Name.Depth;
	C.Text(Look.Name.Font, S, Look.Name.Place.X - (WidthOf(Look.Name.Font, S) >> 1), Y, Word(Colour), Depth);
	if (Look.Marks.IsValidIndex(Player))
	{
		C.Sprite(Look.Marks[Player], Look.MarkPlace.X, Y + Look.MarkPlace.Y, Word(Colours.Mark), Depth);
	}
	if (Result == ESD2CardResult::Won || Result == ESD2CardResult::Lost)
	{
		C.Sprite(Result == ESD2CardResult::Won ? Look.Winner : Look.Loser, Look.ResultLeft, Y, Word(Colours.Result), Depth);
	}
}

void FSD2CardRowPainter::Draw(FSD2MenuCanvas& C, const FSD2CardRow& Row, int32 Y, const FSD2CardColours& Colours) const
{
	const FSD2SeasonMatchKind* Kind = KindOf(Row);
	const FSD2CardRowLayout* Layout = LayoutOf(Row);
	if (!Kind || !Layout)
	{
		return;
	}
	const FSD2CardMatch& Match = *Row.Match;
	const uint32 Text = Word(Colours.Text);
	const int32 NamesY = Y + Look.Name.Place.Y;
	C.Text(Look.Number.Font, Look.Numbers[Row.Number], Look.Number.Place.X, Y + Look.Number.Place.Y, Word(Colours.Head), Look.Number.Depth);
	C.Text(Look.Kind.Font, Kind->CardName, Look.Kind.Place.X, Y + Look.Kind.Place.Y, Word(Colours.Head), Look.Kind.Depth);
	if (Kind->Layout == ESD2CardLayout::Rumble)
	{
		C.Text(Look.Name.Font, Look.RumbleText, Look.Name.Place.X - (WidthOf(Look.Name.Font, Look.RumbleText) >> 1), NamesY, Text, Look.Name.Depth);
		TArray<FIntPoint> Men = Row.bShowsPlayers ? Row.InRumble : TArray<FIntPoint>{ FIntPoint(INDEX_NONE, Match.Men[0].Man) };
		for (int32 i = 0; i < FMath::Min(Men.Num(), Layout->Places.Names.Num()); ++i)
		{
			DrawMan(C, Colours, Men[i].Y, Colours.Text, NamesY + Layout->Places.Names[i], Men[i].X, Row.bShowsPlayers ? ESD2CardResult::None : Match.Men[0].Result);
		}
	}
	else
	{
		const FSD2CardRowPlaces& Places = Layout->Get(Match.Men[0].Side == Match.Men[1].Side);
		const bool bNobody = Algo::NoneOf(Match.Men, [](const FSD2CardMan& M) { return M.Man >= 0; });
		for (int32 p = 0; p < FMath::Min(Places.Names.Num(), FSD2CardMatch::NumPlaces); ++p)
		{
			const FSD2CardMan& M = Match.Men[p];
			if (bNobody)
			{
				C.Text(Look.Name.Font, Look.Nobody, Look.Name.Place.X - (WidthOf(Look.Name.Font, Look.Nobody) >> 1), NamesY + Places.Names[p], Text, Look.Name.Depth);
			}
			else if (M.Man >= 0 && M.Man != FSD2SeasonRules::EmptyPlace)
			{
				const FColor& Colour = M.Role == ESD2MatchRole::Manager ? Colours.Manager : M.Role == ESD2MatchRole::Referee ? Colours.Referee : Colours.Text;
				DrawMan(C, Colours, M.Man, Colour, NamesY + Places.Names[p], Row.bShowsPlayers ? M.Player : INDEX_NONE, Row.bShowsResult ? M.Result : ESD2CardResult::None);
			}
		}
		if (Places.Versus > 0)
		{
			C.Sprite(Look.Versus.Picture, Look.Versus.Place.X, Y + Places.Versus, Word(Colours.Versus, Semi), Look.Versus.Depth);
			if (Match.Men[0].Result == ESD2CardResult::Draw)
			{
				C.Sprite(Look.Draw, Look.DrawPlace.X, Y + Places.Versus + Look.DrawPlace.Y, Word(Colours.Belt), Look.Versus.Depth);
			}
		}
	}
	const USD2TitleLibrary* Titles = USD2GameData::GetTitles();
	int32 BeltX = Look.BeltPlace.X, Left = Match.GetTitles();
	for (int32 Title = 1; Titles && Left != 0; ++Title, Left >>= 1)
	{
		if (const USD2TitleData* T = Left & 1 ? Titles->Find(Title) : nullptr)
		{
			C.Sprite(Art.Load(T->SmallPicture), BeltX, Y + Look.BeltPlace.Y, Word(Colours.Belt), Look.Number.Depth);
			BeltX += Look.BeltStep;
		}
	}
}

// ================================================================================================================ the card

void FSD2CardView::Begin(const FSD2MenuArt& InArt, const FSD2SeasonCardLook& InLook, const FSD2SeasonRules& InRules, const FSD2CardRowsLook* OwnRows)
{
	Art = &InArt;
	Look = &InLook;
	Rules = &InRules;
	Middle = InLook.Middle;
	Speed = InLook.List.Speed;
	Rows = OwnRows ? OwnRows : &InLook.Rows;
	Bright = Rows->Bright;
	Dark = Rows->Dark;
	LineColour = Look->Lines.Colour;
	ArrowColour = Look->List.ArrowColour;
	BeginStrip();
	UpJump = DownJump = Look->List.ArrowJump.Num();
}

void FSD2CardView::BeginStrip()
{
	Strip.Begin(Look->Strip);
}

const FSD2SeasonCard& FSD2CardView::Card() const
{
	return Rules->Card;
}

FSD2CardRowPainter FSD2CardView::Painter() const
{
	return FSD2CardRowPainter(*Art, *Rows, Rules->Data);
}

int32 FSD2CardView::MatchOf(int32 InRow)
{
	return FSD2SeasonCard::NumMatches - 1 - InRow;                         // (and the other way round)
}

TArray<FIntPoint> FSD2CardView::PlayersInRumble(const FSD2CardMatch& Match) const
{
	TArray<FIntPoint> Out;
	const TArray<int32>& Players = Rules->State.Players;
	for (int32 i = 0; i < Players.Num(); ++i)
	{
		const int32 Man = Players[i];
		if (Man >= 0 && (Card().Rumble.Contains(Man) || Algo::CountIf(Match.Men, [Man](const FSD2CardMan& M) { return M.Man == Man; }) > 0))
		{
			Out.Add(FIntPoint(i, Man));
		}
	}
	return Out;
}

FSD2CardRow FSD2CardView::Describe(int32 InRow) const
{
	// before the match one sees whose men they are, afterwards how it went. (In a tournament both, as soon as it is known)
	FSD2CardRow Row_;
	Row_.Number = MatchOf(InRow);
	Row_.Match = &Card().Matches[Row_.Number];
	const FSD2SeasonMatchKind* Kind = Rules->KindOf(*Row_.Match);
	Row_.bShowsPlayers = Card().Match <= Row_.Number;
	Row_.bShowsResult = !Row_.bShowsPlayers || (Kind && Kind->Name == Rules->Data.TournamentMatch);
	if (Kind && Kind->Layout == ESD2CardLayout::Rumble)
	{
		Row_.InRumble = PlayersInRumble(*Row_.Match);
	}
	return Row_;
}

void FSD2CardView::DrawRow(FSD2MenuCanvas& C, int32 InRow, int32 Y) const
{
	Painter().Draw(C, Describe(InRow), Y, Bright);
}

void FSD2CardView::Stand(int32 InRow)
{
	FSD2RowList::Stand(InRow);
	LastRow = InRow;
}

int32 FSD2CardView::GetNum() const
{
	return FSD2SeasonCard::NumMatches;
}

bool FSD2CardView::ListInput(const FSD2MenuPad& Pad, TArray<ESD2MenuSound>& Sounds)
{
	// 0x800d06a0
	Press(Pad, Sounds);
	return Moving == 0 && (Pad.Edge() & (SD2Pad::Triangle | SD2Pad::Cross)) != 0;
}

bool FSD2CardView::IsBright(int32 InRow) const
{
	return Mode == EMode::Rolls || (Moving != 0 ? Mode == EMode::List : InRow == Row && Mode != EMode::GoesOn);
}

void FSD2CardView::DrawRows(FSD2MenuCanvas& C) const
{
	const FSD2CardRowPainter P = Painter();
	int32 Y = Top;
	for (int32 r = 0; r < FSD2SeasonCard::NumMatches; ++r)
	{
		const FSD2CardRow Row_ = Describe(r);
		P.Draw(C, Row_, Y, IsBright(r) ? Bright : Dark);
		Y += P.HeightOf(Row_);
	}
}

void FSD2CardView::DrawLines(FSD2MenuCanvas& C)
{
	// 0x800d2368; they light up anew whenever the rows have moved (0x800d6368)
	const FSD2CardLinesLook& L = Look->Lines;
	if (Moving != 0 || Mode == EMode::GoesOn || Mode == EMode::Rolls)
	{
		LinesLit = 0;
		return;
	}
	DrawCardLines(C, L, LineColour, TopOf(Row), HeightOf(Row), ++LinesLit, L.ShrinkSpeed * Shrunk);
}

void DrawCardLines(FSD2MenuCanvas& C, const FSD2CardLinesLook& L, const FColor& LineColour, int32 Y, int32 RowHeight, int32 Lit, int32 Less)
{
	const int32 Level = FMath::Min(L.BrightnessTo, L.BrightnessFrom + int32(L.BrightnessGain * Lit));
	const uint32 Colour = Word(FColor(LineColour.R * Level >> 7, LineColour.G * Level >> 7, LineColour.B * Level >> 7));
	if (Less < L.Width)
	{
		C.Rect(L.Left + Less, Y, L.Width - Less, L.Thickness, Colour, L.Depth);
		C.Rect(L.Left, Y + RowHeight + L.BelowRow, L.Width - Less, L.Thickness, Colour, L.Depth);
	}
}

void FSD2CardView::DrawArrows(FSD2MenuCanvas& C)
{
	const FSD2CardListLook& L = Look->List;
	ArrowCount += L.ArrowSpeed;
	if (Mode != EMode::List)
	{
		return;
	}
	if (Row != LastRow)
	{
		(Row > LastRow ? DownJump : UpJump) = 0;
		LastRow = Row;
	}
	auto Jump = [&L](int32& Frame) { return L.ArrowJump.IsValidIndex(Frame) ? L.ArrowJump[Frame++] : 0; };
	const int32 Up = Jump(UpJump), Down = Jump(DownJump);
	const uint32 Colour = Pulse(ArrowColour, ArrowCount) | Semi;
	if (Row > 0 || Moving != 0)
	{
		C.Sprite(L.ArrowUp.Picture, L.ArrowUp.Place.X, L.ArrowUp.Place.Y - Up, Colour, L.ArrowUp.Depth);
	}
	if (Row < FSD2SeasonCard::NumMatches - 1 || Moving != 0)
	{
		C.Sprite(L.ArrowDown.Picture, L.ArrowDown.Place.X, L.ArrowDown.Place.Y + Down, Colour, L.ArrowDown.Depth);
	}
}

void FSD2CardView::Draw(FSD2MenuCanvas& C, const TFunction<void(int32)>& DrawStripAt, TArray<ESD2MenuSound>& Sounds)
{
	DrawArrows(C);
	Move(Sounds);
	DrawRows(C);
	DrawLines(C);
	if (DrawStripAt)
	{
		Strip.Move(Look->Strip, DrawStripAt);
	}
}
