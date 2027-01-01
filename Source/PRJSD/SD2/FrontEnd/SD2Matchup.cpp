// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2Matchup.h"
#include "Algo/Count.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Core/SD2Rng.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2RosterData.h"
#include "SD2/Data/SD2TitleData.h"
#include "SD2/Data/SD2TournamentData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Arena/SD2ArenaData.h"
#include "SD2/Wrestler/SD2Locomotion.h"
#include "Engine/GameInstance.h"

using namespace SD2Menu;

namespace
{
	/** PS1 (x, y) packing as y << 16 + x: a negative x borrows from y (the portrait frame lines show it) */
	void Pack(int32 X, int32 Y, int32& OutX, int32& OutY)
	{
		const uint32 P = (uint32(Y) << 16) + uint32(X);
		OutX = int16(P & 0xFFFF);
		OutY = int16(P >> 16);
	}
}

// ================================================================================================================ title select

int32 FSD2TitleSelect::ComputeMask(const FSD2Rankings& Save, const TArray<FSD2MuEntrant>& E, const USD2MatchTypeData& Type)
{
	// FUN_800aebc4: no TITLE SELECT when the match is about no title, or always about the same one
	if (Type.Titles == ESD2TitleStakes::None || Type.Titles == ESD2TitleStakes::Always)
	{
		return -1;
	}
	// (the masks have 1 << number for each title)
	const uint32 Tag = Save.MaskOf([](const USD2TitleData& T) { return T.IsForTeams(); });
	const uint32 Hardcore = Save.MaskOf([](const USD2TitleData& T) { return T.bHardcoreMatchesOnly; });
	const uint32 LightOnly = Save.MaskOf([](const USD2TitleData& T) { return T.Class == ESD2TitleClass::LightHeavyweights; });
	const uint32 WomenOnly = Save.MaskOf([](const USD2TitleData& T) { return T.Class == ESD2TitleClass::Women; });
	if (Type.Titles == ESD2TitleStakes::TagTeam)
	{
		// the tag titles: one pair holds them, the other one is ranked behind it
		auto Rank = [&Save, &E](int32 a, int32 b) { return E.IsValidIndex(a) && E.IsValidIndex(b) ? Save.TagRank(E[a].CharId, E[b].CharId) : -1; };
		const int32 First = Rank(0, 1), Second = Rank(2, 3);
		return (First == 0 && Second > 0) || (Second == 0 && First > 0) ? int32(Tag) : -1;
	}
	// the single titles: local_60 = per wrestler the titles he holds (+ his first table's title), sum of ranks * (i + 1) * 10
	// = 0 -> every wrestler is a champion: those titles; else the champion / no. 1 contender pairs (FUN_800af298)
	const int32 N = FMath::Min(E.Num(), 4);
	uint32 L60[4] = {};
	int32 Sum = 0;
	for (int32 i = 0; i < N; ++i)
	{
		int32 Title = 0;
		const int32 Rank = Save.FirstRank(E[i].CharId, Title);
		if (E[i].IsWrestler())
		{
			L60[i] |= 1u << (Title & 31);
			Sum += Rank * (i + 1) * 10;
		}
	}
	int32 Men = 0, Women = 0, NotLight = 0, k = 0;
	for (int32 i = 0; i < N; ++i)
	{
		if (!E[i].IsWrestler())
		{
			continue;
		}
		Men += Save.IsMan(E[i].CharId) ? 1 : 0;
		Women += Save.IsWomanAmongWomen(E[i].CharId) ? 1 : 0;
		NotLight += Save.IsLight(E[i].CharId) ? 0 : 1;
		for (const FSD2RankingTable& T : Save.Tables)
		{
			if (Save.RankOf(T.Title, E[i].CharId) == 0)
			{
				L60[k] |= 1u << T.Title;
			}
		}
		++k;
	}
	// the triple threats and fatal 4 ways: never "all champions"
	if (Type.Titles == ESD2TitleStakes::SinglesWithContender)
	{
		Sum += 1;
	}
	if (!Type.bHardcoreTitle)
	{
		L60[0] &= ~Hardcore;
		L60[1] &= ~Hardcore;
	}
	if (((L60[0] | L60[1]) & WomenOnly) && Men != 0)
	{
		L60[0] &= ~WomenOnly;
		L60[1] &= ~WomenOnly;
	}
	if (Women != 0)
	{
		L60[0] &= WomenOnly;
		L60[1] &= WomenOnly;
	}
	if (NotLight != 0)
	{
		L60[0] &= ~LightOnly;
		L60[1] &= ~LightOnly;
	}
	if (Sum == 0 && (L60[0] | L60[1]) != 0)
	{
		return int32(L60[0] | L60[1]);
	}
	// FUN_800af298: champion (rank 0) against the no. 1 contender (rank 1) of a title, then every wrestler must be
	// ranked for it (women's: women only, light heavyweight: light heavyweights only)
	uint32 M = 0;
	for (int32 a = 0; a < N; ++a)
	{
		for (int32 b = 0; b < N; ++b)
		{
			if (a == b || !E[a].IsWrestler() || !E[b].IsWrestler() || E[a].Team == E[b].Team)
			{
				continue;
			}
			for (const FSD2RankingTable& T : Save.Tables)
			{
				const int32 u = T.Title;
				const int32 Ra = Save.RankOf(u, E[a].CharId), Rb = Save.RankOf(u, E[b].CharId);
				if (Type.bHardcoreTitle || !((Hardcore >> u) & 1))
				{
					if ((Ra == 0 && Rb == 1) || (Ra == 1 && Rb == 0))
					{
						M |= 1u << u;
					}
				}
				else
				{
					M &= ~Hardcore;
				}
			}
			for (int32 i = 0; i < Save.Tables.Num(); ++i)
			{
				const int32 u = Save.Tables[i].Title;
				if (!((M >> u) & 1))
				{
					continue;
				}
				for (int32 x = 0; x < N; ++x)
				{
					if (!E[x].IsWrestler())
					{
						continue;
					}
					if (Save.RankOf(u, E[x].CharId) < 0)
					{
						M = 0;
						break;
					}
					if (((WomenOnly >> u) & 1) && Save.IsMan(E[x].CharId))
					{
						M &= ~WomenOnly;
						i = Save.Tables.Num();
						break;
					}
					if (((LightOnly >> u) & 1) && !Save.IsLight(E[x].CharId))
					{
						M &= ~LightOnly;
						break;
					}
				}
			}
		}
	}
	return int32(M) > 0 ? int32(M) : -1;
}

void FSD2TitleSelect::Begin(const FSD2MenuArt& InArt, const FSD2Rankings& InSave, const TArray<FSD2MuEntrant>& E, int32 Mask)
{
	Look = &InArt->TitleSelect;
	Save = &InSave;
	Entrants = E;
	Sounds.Reset();
	bDecided = false;
	TitleMask = 0;
	FMemory::Memzero(EntrantTitles);
	// rows (table 0x800F7250): the titles, a blank, DECISION; TAG TEAM (flag 4) is dark in singles, the others in a tag match
	Rows.Reset();
	if (Save->Titles)
	{
		for (const TObjectPtr<USD2TitleData>& T : Save->Titles->Titles)
		{
			if (T)
			{
				Rows.Add({ T, T->DisplayName });
			}
		}
		Rows.Sort([](const FRow& A, const FRow& B) { return A.Title->Number < B.Title->Number; });
	}
	const USD2TitleData* Teams = nullptr;                    // the tag titles, when they are at stake
	for (const FRow& Row : Rows)
	{
		Teams = Row.Title->IsForTeams() && (Mask & (1 << Row.Title->Number)) ? Row.Title : Teams;
	}
	for (FRow& Row : Rows)
	{
		Row.bUnavailable = Row.Title->IsForTeams() != (Teams != nullptr);
	}
	Rows.Add({ nullptr, TEXT(" ") });
	Rows.Add({ nullptr, Look->DecisionText });
	for (int32 p = 0; p < NumPlayers; ++p)
	{
		PlayerColour[p] = Word(InArt->GetPlayerColour(p));
		bPlayer[p] = false;
		Cursor[p] = 0;
		State[p].Reset();
		State[p].SetNumZeroed(Rows.Num());
		State[p].Last() = 1;                                 // DECISION
	}
	auto Offer = [this](int32 Player, const USD2TitleData* Title)
	{
		const int32 Row = Rows.IndexOfByPredicate([Title](const FRow& R) { return R.Title == Title; });
		if (Row != INDEX_NONE)
		{
			bPlayer[Player] = true;
			State[Player][Row] = 1;
			Cursor[Player] = Row;
		}
	};
	// FUN_800af664: each title at stake is offered to the player of the wrestler who holds it (a COM's to player 1);
	// the cursor starts on the lowest one
	if (Teams)
	{
		// the tag titles: to player 1 when he has the champions, else to the player of the second pair
		const bool bFirstPair = Save->TagRank(Entrants[0].CharId, Entrants[1].CharId) == 0;
		const int32 Other = Entrants.IsValidIndex(2) && Entrants[2].Control == 0 ? Entrants[2].Player : -1;
		Offer(!bFirstPair && (Other == 1 || Other == 2) ? Other : 0, Teams);
	}
	for (int32 i = Save->Tables.Num() - 1; i >= 0; --i)
	{
		const int32 u = Save->Tables[i].Title;
		if (!(Mask & (1 << u)))
		{
			continue;
		}
		const int32 Champ = Save->Champion(u);
		for (const FSD2MuEntrant& En : Entrants)
		{
			if (En.CharId == Champ && En.IsWrestler())
			{
				Offer(En.Control == 1 ? 0 : FMath::Clamp(En.Player, 0, NumPlayers - 1), Save->Titles->Find(u));
				break;
			}
		}
	}
	// objects: the row bullets, the player markers (in the player's colour)
	World.Reset();
	World.Look = &*InArt;
	for (FRow& Row : Rows)
	{
		for (int32 p = 0; p < NumPlayers && Row.Title; ++p)
		{
			Row.Balls[p] = World.Sprite(Look->Balls.IsValidIndex(p) ? Look->Balls[p].Get() : nullptr);
		}
	}
	for (int32 p = 0; p < NumPlayers; ++p)
	{
		Marker[p] = World.Sprite(Look->Cursors.IsValidIndex(p) ? Look->Cursors[p].Get() : nullptr, PlayerColour[p]);
		Marker[p]->bVisible = bPlayer[p];
	}
	Phase = EPhase::Intro;
	PhaseFrame = 0;
	N = 0;
}

bool FSD2TitleSelect::Tick(TConstArrayView<uint16> Held, FSD2MenuBackground& Bg, FSD2MenuCanvas& C)
{
	Sounds.Reset();
	for (int32 p = 0; p < NumPlayers; ++p)
	{
		Pads[p].Read(Held.IsValidIndex(p) ? Held[p] : 0);
	}
	switch (Phase)
	{
	case EPhase::Intro:
		// FUN_800afbe4: the rows close in
		N = Look->Rows.Opening(PhaseFrame);
		if (PhaseFrame == 0)
		{
			// the screen's start (FUN_800af664): the columns back to x 0 / y 0 (FUN_800aa814(bg, 0)), the globe, the
			// prompts on the right (FUN_800aa654)
			Bg.ResetColumns();
			Bg.bGlobe = true;
			Bg.Prompts = ESD2MenuPrompts::OnTheRight;
		}
		Frame(Bg, C);
		if (++PhaseFrame >= Look->InFrames)
		{
			Shot.Stop();
			Phase = EPhase::Main;
			PhaseFrame = 0;
			N = 0;
		}
		return true;
	case EPhase::Main:
		Frame(Bg, C);
		Input();
		return true;
	case EPhase::Outro:
		N = Look->Rows.Closing(PhaseFrame);
		Frame(Bg, C);
		if (++PhaseFrame >= Look->OutFrames)
		{
			Phase = EPhase::Finished;
		}
		return true;
	case EPhase::Finished:
	default:
		return false;
	}
}

void FSD2TitleSelect::Frame(FSD2MenuBackground& Bg, FSD2MenuCanvas& C)
{
	World.C = &C;
	World.Bg = &Bg;
	// FUN_800b0048: "TITLE SELECT", the header line, the ball at the first intro frame
	C.Text(Look->Title, Look->TitleText);
	C.Line(Look->Line);
	if (N == 1 && Phase == EPhase::Intro)
	{
		Shot.Start(World, World.Look->Shot);
		Sounds.Add(ESD2MenuSound::Whoosh);
	}
	// FUN_800b00d4
	DrawRows(C);
	// FUN_800a62e4
	World.Frame();
}

void FSD2TitleSelect::DrawRows(FSD2MenuCanvas& C)
{
	for (int32 r = 0; r < Rows.Num(); ++r)
	{
		const FRow& Row = Rows[r];
		uint32 Colour = Word(Row.bUnavailable ? Look->UnavailableColour : IsDecision(r) ? Look->OfferedColour : Look->Colour);
		for (int32 p = 0; p < NumPlayers && !Row.bUnavailable; ++p)
		{
			Colour = State[p][r] == 2 ? PlayerColour[p] : State[p][r] == 1 ? Word(Look->OfferedColour) : Colour;
		}
		const int32 W = WidthOf(Look->Font, Row.Name), X = Centred(Look->Font, Row.Name);
		const int32 Y = Look->Rows.GetHeight(r, Rows.Num(), N);
		C.Text(Look->Font, Row.Name, X, Y, Colour, Look->Depth);
		// (players 1 and 3 have the left side, 1 and 2 the upper half)
		auto Put = [X, Y, W](FSD2MenuSprite& S, int32 Player, int32 Left, int32 Right, int32 Up, int32 Depth)
		{
			S.X = (Player & 1) ? X + W + Right : X - Left;
			S.Y = (Player & 2) ? Y + Up : Y - Up;
			S.Z = Depth;
		};
		for (int32 p = 0; p < NumPlayers; ++p)
		{
			if (Row.Balls[p])
			{
				Put(*Row.Balls[p], p, Look->BallLeft, Look->BallRight, Look->BallUp, Look->Depth);
				Row.Balls[p]->bVisible = State[p][r] == 2;
			}
			if (N == 0 && r == Cursor[p])
			{
				Put(*Marker[p], p, Look->CursorLeft, Look->CursorRight, Look->CursorUp, Look->CursorDepth);
			}
		}
	}
}

void FSD2TitleSelect::Go(int32 Player, int32 By)
{
	// to the next row that is offered to him
	int32 Guard = Rows.Num();
	do
	{
		Cursor[Player] = (Cursor[Player] + By + Rows.Num()) % Rows.Num();
	}
	while (State[Player][Cursor[Player]] < 1 && --Guard > 0);
	Sounds.Add(ESD2MenuSound::Move);
}

void FSD2TitleSelect::Input()
{
	// FUN_800afbe4 main loop: every player with a cursor, on his own pad
	uint16 Exit = 0;
	for (int32 p = 0; p < FMath::Min(Entrants.Num(), NumPlayers); ++p)
	{
		if (!bPlayer[p])
		{
			continue;
		}
		const uint16 E = Pads[p].Edge(), Again = E | Pads[p].Repeat;
		if (Again & SD2Pad::Down)
		{
			Go(p, 1);
		}
		if (Again & SD2Pad::Up)
		{
			Go(p, -1);
		}
		if (E & SD2Pad::Cross)
		{
			if (IsDecision(Cursor[p]))
			{
				Exit = SD2Pad::Cross;
				Sounds.Add(ESD2MenuSound::Select);
			}
			else
			{
				uint8& S = State[p][Cursor[p]];
				S = S == 1 ? 2 : 1;
				Sounds.Add(ESD2MenuSound::Toggle);
			}
		}
		if (E & SD2Pad::Triangle)
		{
			Exit = SD2Pad::Triangle;
			Sounds.Add(ESD2MenuSound::Back);
		}
	}
	if (Exit != 0)
	{
		bDecided = Exit == SD2Pad::Cross;
		if (bDecided)
		{
			Decide();
		}
		for (const TSharedPtr<FSD2MenuSprite>& M : Marker)
		{
			M->bVisible = false;
		}
		Phase = EPhase::Outro;
		PhaseFrame = 0;
	}
}

void FSD2TitleSelect::Decide()
{
	// 0x8009611A: bit t - 1 for every chosen title t; setup +7 of each wrestler: the chosen titles he holds
	TitleMask = 0;
	FMemory::Memzero(EntrantTitles);
	for (int32 r = 0; r < Rows.Num(); ++r)
	{
		const USD2TitleData* Title = Rows[r].Title;
		bool bChosen = false;
		for (const TArray<uint8>& S : State)
		{
			bChosen |= S[r] == 2;
		}
		if (!Title || !bChosen)
		{
			continue;
		}
		const uint8 Bit = uint8(1 << (Title->Number - 1));
		TitleMask |= Bit;
		for (int32 i = 0; i < Entrants.Num() && i < NumPlayers; ++i)
		{
			// (of the tag champions only the first one gets the bit: FUN_800afbe4 asks for the first name of the ranked pair)
			if (Title->IsForTeams() ? Save->TagTeams.Num() > 0 && Entrants[i].CharId == Save->TagTeams[0].First : Save->RankOf(Title->Number, Entrants[i].CharId) == 0)
			{
				EntrantTitles[i] |= Bit;
			}
		}
	}
}

FString FSD2TitleSelect::DebugState() const
{
	static const TCHAR* Names[] = { TEXT("Intro"), TEXT("Main"), TEXT("Outro"), TEXT("Finished") };
	return FString::Printf(TEXT("title phase=%s frame=%d n=%d cursor=%d decided=%d mask=0x%02X states=%s"), Names[int32(Phase)],
		PhaseFrame, N, Cursor[0], bDecided ? 1 : 0, TitleMask, *FString::JoinBy(State[0], TEXT(""), [](uint8 S) { return FString::FromInt(S); }));
}

// ================================================================================================================ VS screen

/** the portrait object (priority 6, drawn before its quad sprite): FUN_800b73c4 update, FUN_800b75d8 draw */
class FSD2VsScreen::FPortraitObj : public FSD2MenuObject
{
public:
	FSD2VsScreen* Owner = nullptr;
	int32 Index = 0;
	FPortraitObj() { Prio = 6; }
	virtual void Update(FSD2MenuWorld& Wd) override { Owner->UpdatePortrait(Owner->Portraits[Index]); }
	virtual void Draw(FSD2MenuWorld& Wd) override { Owner->DrawPortrait(Owner->Portraits[Index], *Wd.C); }
};

/** the picture of a man on the VS screen */
static UTexture2D* SD2PortraitOf(const FSD2MenuArt& Art, const FSD2MuEntrant& E)
{
	const USD2RosterData* Roster = USD2GameData::GetRoster();
	const USD2WrestlerData* Who = Roster ? Roster->FindByNumber(E.CharId) : nullptr;
	return !E.Portrait.IsNull() ? Art.Load(E.Portrait) : Who ? Art.Load(Who->Portrait) : nullptr;
}

void FSD2VsScreen::Begin(const FSD2MenuArt& InArt, const TArray<FSD2MuEntrant>& E, uint8 TitleMask, const FSD2MatchRuleSetup& InRules, FSD2MenuBackground& Bg)
{
	Art = &InArt;
	Look = &InArt->Versus;
	Entrants = E;
	RuleSetup = InRules;
	Sounds.Reset();
	Result = EResult::None;
	RulesKind = 0;
	bPortraitsHidden = false;
	bToTheEnd = false;
	Skipped = FSD2SkippedMatch();
	Portraits.Reset();
	World.Reset();
	World.Look = &*InArt;
	Bg.Prompts = bPromptsOnlyWithTheMenu ? ESD2MenuPrompts::None : ESD2MenuPrompts::Below;   // main flow FUN_800aa734(bg, 0) before the screen
	Bg.bGlobe = true;
	HoldFrames = InArt->Pauses.VersusPictures;
	PhaseFrame = InArt->Pauses.VersusEmpty;                 // Idle counts down
	Phase = PhaseFrame > 0 ? EPhase::Idle : EPhase::Hold;
	// the match type's entry of the match table 0x800A20AC: its two names
	Title = InRules.Type ? InRules.Type->Title : FString();
	Subtitle = InRules.Type ? InRules.Type->Subtitle : FString();
	// the title on the line (FUN_800b8c80): one title -> its name, more -> "DOUBLE TITLE"..
	TitleLine.Reset();
	const int32 NumTitles = FMath::CountBits(TitleMask);
	TitleLineColour = NumTitles > 1 ? Look->SeveralTitlesColour : Look->OnTheLine.Colour;
	if (NumTitles == 1)
	{
		const USD2TitleLibrary* Titles = USD2GameData::GetTitles();
		const USD2TitleData* T = Titles ? Titles->Find(FMath::FloorLog2(TitleMask) + 1) : nullptr;
		TitleLine = T ? T->DisplayName : FString();
	}
	else if (Look->SeveralTitles.IsValidIndex(NumTitles - 2))
	{
		TitleLine = Look->SeveralTitles[NumTitles - 2];
	}
}

void FSD2VsScreen::BeginSkipped(const FSD2MenuArt& InArt, const TArray<FSD2MuEntrant>& E, const FSD2SkippedMatch& Match, const FSD2MatchRuleSetup& InRules, FSD2MenuBackground& Bg)
{
	Begin(InArt, E, Match.TitleMask, InRules, Bg);
	HoldFrames = InArt->Pauses.SkippedPictures;
	Skipped = Match;
	ToGo = E.Num() + Match.Followers.Num() - 1;
	Bg.Prompts = ESD2MenuPrompts::None;                     // main flow FUN_800aa734(bg, 999): there is nothing to press (yet)
}

void FSD2VsScreen::Build()
{
	// the menu (FUN_800b9a04), the portraits (FUN_800b6e78), VS
	if (!IsSkipped())
	{
		TArray<UTexture2D*> Words = { Look->MatchLabel };
		for (int32 i = 0; i < FMath::Min(Look->RulesLabels.Num(), (*Art)->Rules.Pages.Num()); ++i)
		{
			Words.Add(Look->RulesLabels[i]);
		}
		Menu.Build(World, (*Art)->BallMenu, Words, Look->MenuPlace, FIntPoint(Look->MenuStep, 0), Look->MenuDepth);
		Menu.SetVisible(false);
	}
	static const FSD2VsArrangement Nothing;
	const FSD2VsArrangement* Known = Look->Arrangements.Find(RuleSetup.Type ? RuleSetup.Type->VsLayout : ESD2VsLayout::TwoMen);
	const FSD2VsArrangement& Arrangement = Known ? *Known : Nothing;
	const bool bTeamFirst = Entrants.Num() > 1 && Entrants[0].Team == Entrants[1].Team && Arrangement.PlacesOfATeam.Num() > 0;
	const TArray<FSD2VsPlace>& Places = bTeamFirst ? Arrangement.PlacesOfATeam : Arrangement.Places;
	Portraits.SetNum(Places.Num());
	for (int32 s = 0; s < Places.Num(); ++s)
	{
		const FSD2VsPlace& Place = Places[s];
		FPortrait& P = Portraits[s];
		P.Slot = s;
		P.Place = &Place;
		if (!Place.IsUsed())
		{
			continue;
		}
		P.Outside = Look->SlideFrames * Look->SlideSpeed;
		P.Name = Entrants.IsValidIndex(s) ? Entrants[s].Name : FString();
		TSharedPtr<FPortraitObj> Obj = World.Spawn<FPortraitObj>();
		Obj->Owner = this;
		Obj->Index = s;
		P.Quad = World.Sprite(Entrants.IsValidIndex(s) ? SD2PortraitOf(*Art, Entrants[s]) : nullptr);
		P.Quad->bScaled = true;
		P.Quad->W = Place.Size.X;
		P.Quad->H = Place.Size.Y;
		if (Place.Sign)
		{
			// +0x4C: the referee's shirt left of his portrait, the manager's sign left of his name
			P.Sign = World.Sprite(Place.Sign);
			P.SignX = Place.SignPlace.X - (Place.bSignBeforeName ? WidthOf(Letters.Of(Look->NameFont), P.Name) : 0);
		}
		if (IsSkipped() && Place.bGauge)
		{
			// +0x50: his gauge
			P.Gauge = World.Sprite(Look->Gauge, Place.Gauge.X, Place.Gauge.Y, Look->GaugeDepth + s * 2);
			P.Gauge->bMirrored = Place.IsGaugeOnTheLeft();
			P.Gauge->bVisible = false;
		}
	}
	VsSprite = World.Sprite(Arrangement.Versus, Word(Look->VersusColour, Semi));
	if (IsSkipped())
	{
		WinnerSprite = World.Sprite(Look->Winner, 0, 0, 0, 0);
		WinnerSprite->bScaled = true;
		WinnerSprite->bVisible = false;
	}
}

bool FSD2VsScreen::HitGauges()
{
	// one number for everybody; whoever wins always has a last bit left
	const FSD2SkippedMatchRules& R = *Skipped.Rules;
	const int32 Number = Skipped.Rng->Next() % FMath::Max(1, R.NumbersDrawn);
	int32 Empty = 0;
	for (FPortrait& P : Portraits)
	{
		if (P.Gauge && P.Left > 0 && R.PlaceNumbers.IsValidIndex(P.Slot) && R.PlaceNumbers[P.Slot] == Number)
		{
			P.Left = FMath::Max(0, P.Left - R.GaugeHit);
			if (P.Left == 0 && Entrants[P.Slot].Team == Entrants[Skipped.Winner].Team)
			{
				P.Left = R.GaugeHit;
			}
		}
		Empty += P.Gauge && P.Left == 0 ? 1 : 0;
	}
	return Empty >= Skipped.MustLose;
}

bool FSD2VsScreen::HitRumble()
{
	const FSD2SkippedMatchRules& R = *Skipped.Rules;
	const FSD2SkippedRumbleRules& Rumble = *Skipped.Rumble;
	auto IsIn = [](const FPortrait& P) { return P.Gauge && P.Left > 0 && P.Outside <= 0; };
	// (it takes two; SD2 would wait for the second one without going on)
	if (Algo::CountIf(Portraits, IsIn) < 2)
	{
		return false;
	}
	const int32 Hit = ToGo <= Rumble.LastMen ? Rumble.LastGaugeHit : Rumble.GaugeHit;
	const int32 Number = Skipped.Rng->Next() % FMath::Max(1, R.NumbersDrawn);
	for (FPortrait& P : Portraits)
	{
		if (!IsIn(P) || !R.PlaceNumbers.IsValidIndex(P.Slot) || R.PlaceNumbers[P.Slot] != Number)
		{
			continue;
		}
		P.Left -= Hit;
		if (P.Left <= 0 && Entrants[P.Slot].CharId == Skipped.Winner)
		{
			P.Left = Hit;
		}
		if (P.Left > 0)
		{
			continue;
		}
		// he is out: the others come round, the next man takes his place
		for (FPortrait& Other : Portraits)
		{
			if (Other.Gauge && Other.Left > 0)
			{
				Other.Left = FMath::Min(Other.Left + Hit * Rumble.HitsBack, R.Gauge);
			}
		}
		const int32 Next = Entrants.Num() + Skipped.Followers.Num() - 1 - ToGo;
		if (Skipped.Followers.IsValidIndex(Next))
		{
			Entrants[P.Slot] = Skipped.Followers[Next];
			P.Name = Entrants[P.Slot].Name;
			P.bNew = true;
			P.Outside = Look->SlideFrames * Look->SlideSpeed;
			P.Left = R.Gauge;
		}
		else
		{
			P.Left = 0;
		}
		--ToGo;
	}
	return ToGo <= 0;
}

bool FSD2VsScreen::CanEndGauges() const
{
	return IsSkipped() && Look->bCrossEndsGauges && !SD2::HasOriginalFaults();
}

bool FSD2VsScreen::RunGaugesDown()
{
	// who wins is known, and the same numbers are drawn: it ends as it could have ended by itself
	for (FPortrait& P : Portraits)
	{
		P.Left = P.Gauge && P.Left < 0 ? Skipped.Rules->Gauge : P.Left;
	}
	// (the numbers begin again after so many, and in between everybody is hit. If they didn't hit anybody it would go on frame by frame)
	const int32 Most = (Entrants.Num() + Skipped.Followers.Num()) * Skipped.Rules->Gauge * UE_ARRAY_COUNT(FSD2Rng::Table);
	for (int32 i = 0; i < Most; ++i)
	{
		for (FPortrait& P : Portraits)
		{
			P.Outside = 0;
		}
		if (Skipped.Rumble ? HitRumble() : HitGauges())
		{
			return true;
		}
	}
	return false;
}

void FSD2VsScreen::ShowWinner()
{
	// the losers' partners go dark too (a referee does not), WINNER over the first man of the winner's team in place of his gauge
	for (const FPortrait& Loser : Portraits)
	{
		for (int32 s = 0; s < FMath::Min(Entrants.Num(), Portraits.Num()) && Loser.bLost; ++s)
		{
			Portraits[s].bLost |= Entrants[s].Team == Entrants[Loser.Slot].Team && Entrants[s].Role != ESD2MatchRole::Referee;
		}
	}
	for (FPortrait& P : Portraits)
	{
		if (P.Gauge && Entrants[P.Slot].Team == Entrants[Skipped.Winner].Team)
		{
			P.Left = -1;
			WinnerSprite->X = P.Place->Gauge.X + Look->WinnerPlace.X;
			WinnerSprite->Y = P.Place->Gauge.Y + Look->WinnerPlace.Y;
			WinnerSprite->W = SizeOf(Look->Winner).X * Look->WinnerStretch;
			WinnerSprite->bVisible = true;
			break;
		}
	}
}

void FSD2VsScreen::UpdatePortrait(FPortrait& P)
{
	const FSD2VsPlace& Place = *P.Place;
	if (P.Outside > 0)
	{
		P.Outside -= Look->SlideSpeed;
	}
	const FIntPoint Away = Place.From * P.Outside;
	P.Quad->bVisible = !bPortraitsHidden;
	P.Quad->Put(Place.Corner.X + Away.X, Place.Corner.Y + Away.Y, Place.Depth);
	if (P.Sign)
	{
		// FUN_800b73d4: it slides with the portrait, hidden with it
		P.Sign->bVisible = !bPortraitsHidden;
		P.Sign->Put(P.SignX + Away.X, Place.SignPlace.Y + Away.Y, Place.Depth);
	}
	if (P.Gauge)
	{
		P.Gauge->bVisible = P.Outside < 1 && P.Left >= 0;
		P.bLost |= P.Left == 0;
	}
	if (P.bLost)
	{
		P.Quad->Colour = Word(Look->LostColour);
	}
}

void FSD2VsScreen::DrawPortrait(const FPortrait& P, FSD2MenuCanvas& C) const
{
	// FUN_800b75d8: frame lines, the name (right-aligned left of the middle, else from its place on), its backing
	if (bPortraitsHidden)
	{
		return;
	}
	const FSD2VsPlace& Place = *P.Place;
	const int32 X = P.Quad->X, Y = P.Quad->Y, W = P.Quad->W, H = P.Quad->H;
	int32 x0, y0, x1, y1, bx0, by0, bx1, by1;
	Pack(X - 1, Y - 1, x0, y0);
	Pack(X + W, Y - 1, x1, y1);
	Pack(X - 1, Y + H, bx0, by0);
	Pack(X + W, Y + H, bx1, by1);
	const uint32 Edge = Word(Look->FrameColour);
	C.Line(x0, y0, x1, y1, Edge, Place.Depth);
	C.Line(bx0, by0, bx1, by1, Edge, Place.Depth);
	C.Line(x0, y0, bx0, by0, Edge, Place.Depth);
	C.Line(x1, y1, bx1, by1, Edge, Place.Depth);
	const FIntPoint Away = Place.From * P.Outside;
	const int32 Width = C.WidthOf(Look->NameFont, P.Name), Middle = ScreenWidth / 2;
	const int32 NameX = Away.X + (Place.Name.X == Middle ? C.Centred(Look->NameFont, P.Name) : Place.Name.X < Middle ? Place.Name.X - Width : Place.Name.X);
	const int32 NameY = Away.Y + Place.Name.Y;
	C.Text(Look->NameFont, P.Name, NameX, NameY, Word(Look->NameColour), Away.X == 0 ? Look->NameDepth : Place.Depth);
	C.Rect(NameX - Look->NameMargin.X, NameY - Look->NameMargin.Y, Width + 2 * Look->NameMargin.X, Look->NameBarHeight, Semi, Look->NameBarDepth);
	if (P.Gauge && P.Left >= 0)
	{
		// the empty part of his gauge: it runs down from the side of the screen (there it is a bit wider and higher)
		const bool bLeft = Place.IsGaugeOnTheLeft();
		const FIntPoint Inside = Place.Gauge + Look->GaugeInside;
		C.Rect(Inside.X + (bLeft ? 0 : P.Left), Inside.Y, Skipped.Rules->Gauge - P.Left + (bLeft ? Look->GaugeInside.X : 0), Look->GaugeHeight + (bLeft ? 1 : 0), 0,
			Look->GaugeDepth + P.Slot * 2 - 1);
	}
}

bool FSD2VsScreen::Tick(uint16 Held, FSD2MenuBackground& Bg, FSD2MenuCanvas& C)
{
	Sounds.Reset();
	C.Letters = Letters;
	if (Phase != EPhase::Rules)
	{
		// FUN_800b8c80 reads the pad behind a picture, right before anything is done with it: what is pressed shows in the next one
		Pad.Read(Held);
	}
	if (CanEndGauges() && Phase != EPhase::Winner && Phase != EPhase::Finished && !bToTheEnd && (Pad.Edge() & SD2Pad::Cross))
	{
		// (also while the men are still coming in: then there are no gauges to be seen. A button that is held does not count again)
		bToTheEnd = true;
		Sounds.Add(ESD2MenuSound::Select);
	}
	switch (Phase)
	{
	case EPhase::Idle:
	{
		// the constructor's frames: the background only
		World.C = &C;
		World.Bg = &Bg;
		World.Frame();
		if (--PhaseFrame <= 0)
		{
			Build();
			Phase = HoldFrames > 0 ? EPhase::Hold : EPhase::Intro;
			PhaseFrame = 0;
		}
		return true;
	}
	case EPhase::Hold:
		if (--HoldFrames <= 0)
		{
			PhaseFrame = 0;
			Phase = EPhase::Intro;
			if (RulesKind != 0)
			{
				// back from the RULES screen: portraits and VS again, the bubbles come in
				bPortraitsHidden = false;
				VsSprite->bVisible = true;
				Menu.FlyIn(World, Look->MenuFlyFrames, OfTheMenu());
				Phase = EPhase::MenuIn;
			}
		}
		return false;
	case EPhase::Intro:
		// FUN_800b7db4: the menu hidden
		Frame(Bg, C);
		if (++PhaseFrame >= Look->InFrames)
		{
			PhaseFrame = 0;
			Phase = IsSkipped() ? EPhase::Gauges : EPhase::MenuIn;
			if (!IsSkipped())
			{
				Menu.SetVisible(true);
				Menu.FlyIn(World, Look->MenuFlyFrames, OfTheMenu());
			}
			else if (CanEndGauges())
			{
				Bg.Prompts = ESD2MenuPrompts::BelowNoBack;
				Bg.FadePromptsIn();
			}
		}
		return true;
	case EPhase::MenuIn:
	{
		Frame(Bg, C);
		++PhaseFrame;
		// FUN_800aa734 + FUN_800aabcc: the prompts come back a frame before a menu that comes back is there
		const bool bBack = RulesKind != 0;
		if (bBack && PhaseFrame == Look->BackFrames - 1)
		{
			Bg.Prompts = ESD2MenuPrompts::Below;
			Bg.FadePromptsIn();
		}
		if (PhaseFrame >= (bBack ? Look->BackFrames : Look->MenuFrames))
		{
			Bg.Prompts = ESD2MenuPrompts::Below;
			if (bPromptsOnlyWithTheMenu && !bBack)
			{
				Bg.FadePromptsIn();
			}
			RulesKind = 0;
			Phase = EPhase::Main;
			PhaseFrame = 0;
		}
		return true;
	}
	case EPhase::Main:
	{
		const uint16 P = Pad.Pressed;
		bool bLeave = false;
		if (P & SD2Pad::Triangle)
		{
			Sounds.Add(ESD2MenuSound::Back);
			Result = EResult::Back;
			bLeave = true;
		}
		if (P & SD2Pad::Left)
		{
			Menu.Go(-1, Sounds);
		}
		if (P & SD2Pad::Right)
		{
			Menu.Go(1, Sounds);
		}
		if (P & SD2Pad::Cross)
		{
			Sounds.Add(ESD2MenuSound::Select);
			if (Menu.Cursor != ItemMatch)
			{
				// FUN_800b81dc: bubbles out, portraits and VS hidden
				Menu.FlyOut(Look->MenuFlyFrames, OfTheMenu());
				bPortraitsHidden = true;
				VsSprite->bVisible = false;
				RulesKind = Menu.Cursor;
				Phase = EPhase::Out;
				if (bPromptsOnlyWithTheMenu)
				{
					Bg.FadePromptsOut();
				}
				Frame(Bg, C);
				PhaseFrame = 1;
				return true;
			}
			Result = EResult::Match;
			bLeave = true;
		}
		Frame(Bg, C);
		if (bLeave)
		{
			Phase = EPhase::Out;
			PhaseFrame = 0;
			Menu.FlyOut(Look->MenuFlyFrames, OfTheMenu());
			if (bPromptsOnlyWithTheMenu)
			{
				Bg.FadePromptsOut();
			}
		}
		return true;
	}
	case EPhase::Out:
		Frame(Bg, C);
		if (++PhaseFrame >= Look->OutFrames)
		{
			Phase = EPhase::Finished;
			if (RulesKind != 0)
			{
				// FUN_800b81dc: the RULES screen (its constructor loads)
				Rules.Begin(*Art, RulesKind, RuleSetup);
				Rules.Pad = Pad;                             // one pad for the whole front end
				Phase = EPhase::Rules;
				HoldFrames = World.Look->Pauses.Rules;
			}
		}
		return true;
	case EPhase::Rules:
	{
		if (HoldFrames > 0)
		{
			Rules.Pad.Read(Held);
			--HoldFrames;
			return false;
		}
		const bool bDrew = Rules.Tick(Held, Bg, C);
		Sounds.Append(Rules.Sounds);
		if (Rules.Phase == FSD2RulesScreen::EPhase::Finished)
		{
			// the portraits are loaded again, then the bubbles come back
			Pad = Rules.Pad;
			Phase = EPhase::Hold;
			HoldFrames = World.Look->Pauses.RulesLeft;
		}
		return bDrew;
	}
	case EPhase::Gauges:
	{
		// FUN_800b8824: the gauges appear one after the other, a frame each; then a number is drawn every frame until one is empty
		TArray<FPortrait*> Men;
		for (FPortrait& P : Portraits)
		{
			if (P.Quad)
			{
				Men.Add(&P);
			}
		}
		bool bOver = false;
		if (bToTheEnd)
		{
			bToTheEnd = false;
			PhaseFrame = FMath::Max(PhaseFrame, Men.Num());
			bOver = RunGaugesDown();
		}
		else if (PhaseFrame < Men.Num())
		{
			Men[PhaseFrame]->Left = Men[PhaseFrame]->Gauge ? Skipped.Rules->Gauge : -1;
		}
		else
		{
			bOver = Skipped.Rumble ? HitRumble() : HitGauges();
		}
		for (FPortrait* P : Men)
		{
			if (P->bNew)
			{
				P->Quad->Picture = SD2PortraitOf(*Art, Entrants[P->Slot]);
				P->bNew = false;
			}
		}
		++PhaseFrame;
		Frame(Bg, C);
		if (bOver)
		{
			Phase = EPhase::Winner;
			PhaseFrame = 0;
			if (Skipped.Rumble)
			{
				PhaseFrame = Look->WinnerFrames;             // (without the sign: who is left has won)
			}
			else
			{
				ShowWinner();
			}
		}
		return true;
	}
	case EPhase::Winner:
	{
		// WINNER lights up and stays for a while, or until Cross
		const int32 LightUp = Look->WinnerFrames;
		const bool bCross = CanEndGauges() ? (Pad.Edge() & SD2Pad::Cross) != 0
			: PhaseFrame >= LightUp && PhaseFrame < LightUp + Skipped.CrossFrames && (Pad.Pressed & SD2Pad::Cross);
		if (bCross)
		{
			if (CanEndGauges())
			{
				Sounds.Add(ESD2MenuSound::Select);
			}
			Result = EResult::Skipped;
			Phase = EPhase::Finished;
			return false;
		}
		if (PhaseFrame < LightUp)
		{
			WinnerSprite->Colour = Grey(PhaseFrame * 128 / LightUp);
		}
		++PhaseFrame;
		Frame(Bg, C);
		if (PhaseFrame >= LightUp + Look->WinnerStays)
		{
			Result = EResult::Skipped;
			Phase = EPhase::Finished;
		}
		return true;
	}
	case EPhase::Finished:
	default:
		return false;
	}
}

void FSD2VsScreen::Frame(FSD2MenuBackground& Bg, FSD2MenuCanvas& C)
{
	World.C = &C;
	World.Bg = &Bg;
	// FUN_800b8c80: the menu's glow pulse (FUN_800b9c00), the objects, the texts, the bottom line
	if (!IsSkipped())
	{
		Menu.Pulse();
	}
	World.Frame();
	C.TextAt(Look->Title, Title, C.Centred(Look->Title.Font, Title));
	C.TextAt(Look->Subtitle, Subtitle, C.Centred(Look->Subtitle.Font, Subtitle));
	const FSD2MenuTextLook& OnTheLine = Look->OnTheLine;
	C.Text(OnTheLine.Font, TitleLine, C.Centred(OnTheLine.Font, TitleLine), OnTheLine.Place.Y, Word(TitleLineColour), OnTheLine.Depth);
	C.Line(Look->Line);
}

FString FSD2VsScreen::DebugState() const
{
	static const TCHAR* Names[] = { TEXT("Idle"), TEXT("Hold"), TEXT("Intro"), TEXT("MenuIn"), TEXT("Main"), TEXT("Out"), TEXT("Rules"),
		TEXT("Gauges"), TEXT("Winner"), TEXT("Finished") };
	FString S = FString::Printf(TEXT("vs phase=%s frame=%d cursor=%d result=%d rules=%d | %s"), Names[int32(Phase)], PhaseFrame, Menu.Cursor,
		int32(Result), RulesKind, *RuleSetup.Describe());
	if (IsSkipped())
	{
		S += FString::Printf(TEXT(" | skipped, winner %d, gauges %s"), Skipped.Winner,
			*FString::JoinBy(Portraits, TEXT(" "), [](const FPortrait& P) { return FString::FromInt(P.Left); }));
	}
	if (Phase == EPhase::Rules)
	{
		S += TEXT(" | ") + Rules.DebugState();
	}
	return S;
}

// ================================================================================================================ widget

USD2MatchupWidget::USD2MatchupWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

USD2MatchSetupSubsystem* USD2MatchupWidget::GetSetup() const
{
	return GetGameInstance() ? GetGameInstance()->GetSubsystem<USD2MatchSetupSubsystem>() : nullptr;
}

void USD2MatchupWidget::LoadPortraits(const TArray<FSD2MuEntrant>& E) const
{
	for (const FSD2MuEntrant& Each : E)
	{
		SD2PortraitOf(Art, Each);
	}
}

FSD2MenuPad USD2MatchupWidget::GetPad() const
{
	return Screen == EScreen::Vs ? Vs.Pad : Screen == EScreen::Bracket ? Bracket.Pad : TitleSelect.Pads[0];
}

void USD2MatchupWidget::BeginTitleSelect(const TArray<FSD2MuEntrant>& E, int32 Mask)
{
	if (!LoadArt() || !GetSetup())
	{
		return;
	}
	const FSD2MenuPad Pad = GetPad();
	TitleSelect.Begin(Art, GetSetup()->GetRankings(), E, Mask);
	TitleSelect.Pads[0] = Pad;
	Screen = EScreen::TitleSelect;
}

void USD2MatchupWidget::BeginVs(const TArray<FSD2MuEntrant>& E, uint8 TitleMask, const FSD2MatchRuleSetup& Rules, bool bLookOnly)
{
	if (!LoadArt())
	{
		return;
	}
	const FSD2MenuPad Pad = GetPad();
	LoadPortraits(E);
	Vs.Begin(Art, E, TitleMask, Rules, Bg);
	Vs.Pad = Pad;
	Vs.Rules.bLookOnly = bLookOnly;
	Screen = EScreen::Vs;
}

void USD2MatchupWidget::BeginSkipped(const TArray<FSD2MuEntrant>& E, const FSD2SkippedMatch& Match, const FSD2MatchRuleSetup& Rules)
{
	if (!LoadArt())
	{
		return;
	}
	const FSD2MenuPad Pad = GetPad();
	LoadPortraits(E);
	Vs.BeginSkipped(Art, E, Match, Rules, Bg);
	Vs.Pad = Pad;
	Screen = EScreen::Vs;
}

void USD2MatchupWidget::BeginBracket(const FSD2Tournament& Tournament, FIntPoint News, bool bNew)
{
	if (!LoadArt())
	{
		return;
	}
	const FSD2MenuPad Pad = GetPad();
	Bracket.Begin(Art, Tournament, News, bNew, Bg);
	Bracket.Pad = Pad;
	Screen = EScreen::Bracket;
}

void USD2MatchupWidget::GameFrame(TConstArrayView<uint16> Pads)
{
	if (!Art.IsLoaded())
	{
		return;
	}
	FSD2MenuCanvas C;
	bool bDrew = false;
	if (Screen == EScreen::TitleSelect)
	{
		bDrew = TitleSelect.Tick(Pads, Bg, C);
		PlaySounds(TitleSelect.Sounds);
	}
	else if (Screen == EScreen::Vs)
	{
		bDrew = Vs.Tick(Pads[0], Bg, C);
		PlaySounds(Vs.Sounds);
	}
	else if (Screen == EScreen::Bracket)
	{
		bDrew = Bracket.Tick(Pads[0], Bg, C);
		PlaySounds(Bracket.Sounds);
	}
	if (bDrew)
	{
		Frame = MoveTemp(C);              // a frame without drawing keeps the previous picture, like the console
	}
}

void USD2MatchupWidget::PlaySounds(const TArray<ESD2MenuSound>& S)
{
	for (const ESD2MenuSound Id : S)
	{
		PlayMenuSound(Id);
	}
}

FString USD2MatchupWidget::DebugState() const
{
	if (Screen == EScreen::TitleSelect)
	{
		return TitleSelect.DebugState();
	}
	if (Screen == EScreen::Vs)
	{
		return Vs.DebugState();
	}
	if (Screen == EScreen::Bracket)
	{
		return Bracket.DebugState();
	}
	return TEXT("no matchup screen");
}
