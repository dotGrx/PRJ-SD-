// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Match/SD2MatchSetup.h"
#include "SD2/Arena/SD2ArenaData.h"
#include "SD2/Core/SD2NamedNumbers.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2RosterData.h"
#include "SD2/Data/SD2SoundData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Save/SD2SaveSubsystem.h"
#include "Engine/GameInstance.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

const TArray<FSD2MatchRecord>& USD2MatchSetupSubsystem::GetRecords(const USD2MatchTypeData& Type)
{
	const USD2SaveSubsystem* Saves = GetGameInstance()->GetSubsystem<USD2SaveSubsystem>();
	const TArray<FSD2MatchRecord>* Results = Saves ? Saves->FindRecords(Type) : nullptr;
	return Results && Results->Num() == Type.Records.Num() ? *Results : Type.Records;
}

void USD2MatchSetupSubsystem::InsertRecord(TArray<FSD2MatchRecord>& Records, const FSD2MatchRecord& New)
{
	constexpr int32 MostWins = 99;                          // (two digits)
	const int32 Wins = FMath::Min(New.Wins, MostWins);
	const int32 Place = Records.IndexOfByPredicate([Wins](const FSD2MatchRecord& R) { return R.Wins <= Wins; });
	if (Place != INDEX_NONE)
	{
		Records.Insert(New, Place);
		Records[Place].Wins = Wins;
		Records.Pop();
	}
}

void USD2MatchSetupSubsystem::KeepRecord()
{
	const USD2MatchTypeData* Type = Rules.Type;
	if (NewRecord >= 0 && Type && Type->HasRecords() && Entrants.Num() > 0 && Entrants[0].IsFilled())
	{
		TArray<FSD2MatchRecord> Results = GetRecords(*Type);
		FSD2MatchRecord New;
		New.Wrestler = Entrants[0].Wrestler;
		New.Wins = NewRecord;
		InsertRecord(Results, New);
		UE_LOG(LogTemp, Log, TEXT("SD2FE record in %s: %s, %d wins -> %s"), *Type->GetName(), *New.Wrestler.GetAssetName(), New.Wins,
			*FString::JoinBy(Results, TEXT(" "), [](const FSD2MatchRecord& R) { return FString::Printf(TEXT("%s %d"), *R.Wrestler.GetAssetName(), R.Wins); }));
		GetGameInstance()->GetSubsystem<USD2SaveSubsystem>()->SaveRecords(*Type, Results);
	}
	NewRecord = -1;
}

FSD2Rankings& USD2MatchSetupSubsystem::EditRankings()
{
	if (!Rankings.Titles)
	{
		Rankings.Load();
	}
	return Rankings;
}

FSD2Teams& USD2MatchSetupSubsystem::EditTeams()
{
	if (Teams.Stables.IsEmpty())
	{
		Teams.Begin();
		Teams.Learn();
	}
	return Teams;
}

const FSD2Teams& USD2MatchSetupSubsystem::TeamsOf(const UObject& From)
{
	const UGameInstance* Game = From.GetWorld() ? From.GetWorld()->GetGameInstance() : nullptr;
	return CastChecked<UGameInstance>(Game)->GetSubsystem<USD2MatchSetupSubsystem>()->EditTeams();
}

void USD2MatchSetupSubsystem::CountForRankings()
{
	// FUN_800c2f70, the same code as the season's (0x800cdfc4), fed with the places of the match set-up
	if (!Rules.Type)
	{
		return;
	}
	FSD2RankedMatch Match;
	for (int32 i = 0; i < Entrants.Num(); ++i)
	{
		const FSD2MatchEntrant& E = Entrants[i];
		const USD2WrestlerData* W = E.Wrestler.LoadSynchronous();
		Match.Men.Add({ W ? W->Number : -1, E.Team >= 0 ? E.Team : i, E.Role == ESD2MatchRole::Wrestler, E.TitleFlags });
	}
	Match.Winner = Outcome.Winner;
	Match.Titles = Rules.TitleMask;
	Match.Result = Outcome.Result;
	Match.bCounts = Rules.Type->bCountsForRankings;
	EditRankings().AfterMatch(Match);
}

void USD2MatchSetupSubsystem::ForgetLastMatch()
{
	NewRecord = -1;
	Outcome = FSD2MatchOutcome();
	ResetVenue();
}

// ---------------------------------------------------------------------------------------------- the next match

FSD2MatchRuleSetup FSD2MatchRuleSetup::For(const USD2MatchTypeData* Type)
{
	FSD2MatchRuleSetup S;
	if (!Type)
	{
		return S;
	}
	S.Type = Type;
	// FUN_800b0644: the type's own rules; FUN_800bd43c: the OPTIONS for what it leaves to the players
	const FSD2GameOptions& O = USD2GameData::GetOptions();
	const FSD2RuleOptions& Can = Type->Options;
	auto Choose = [](ESD2RuleOption Option, bool& Rule, bool bWanted)
	{
		if (Option == ESD2RuleOption::PlayersChoice)
		{
			Rule = bWanted;
		}
	};
	S.Rules = Type->GetRules();
	Choose(Can.KnockOuts, S.Rules.bKnockOuts, O.bKnockOuts);
	Choose(Can.Submissions, S.Rules.bSubmissions, O.bSubmissions);
	Choose(Can.RopeBreaks, S.Rules.bRopeBreaks, O.bRopeBreaks);
	Choose(Can.LeavingTheRing, S.Rules.bNoExits, !O.bLeavingTheRing);
	Choose(Can.RingOutCount, S.Rules.bRingOutCount, O.bRingOutCount);
	S.bRunIns = Can.RunIns == ESD2RuleOption::AlwaysOn;
	Choose(Can.RunIns, S.bRunIns, O.bRunIns);
	S.Rules.bDisqualification = Can.Disqualification == ESD2RuleOption::AlwaysOn;
	Choose(Can.Disqualification, S.Rules.bDisqualification, O.bDisqualification);
	if (!Can.bFixedLength)
	{
		S.Rules.Minutes = O.Minutes;
	}
	if (S.Rules.Minutes == 0)
	{
		S.Rules.Minutes = Can.MinutesForNoLimit;
	}
	S.bEntrances = O.bEntrances;
	S.ChargeSpeed = O.ChargeSpeed;
	S.Arena = O.Arena;
	S.Mat = O.Mat;
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	if (const int32 Only = Type->GetOnlyArena(); Only >= 0)
	{
		S.Arena = Only;
	}
	else if (Catalog && !Type->FirstArena.IsNull())
	{
		S.Arena = FMath::Max(0, Catalog->Arenas.IndexOfByKey(Type->FirstArena));
	}
	else if (Catalog && Catalog->HasArena(S.Arena) && !Type->AllowsStage(S.Arena))
	{
		S.Arena = 0;
	}
	// FUN_800bd3c8: the match's track, a random one drawn now
	const USD2SoundBank* Sounds = USD2GameData::GetSounds();
	const int32 NumTracks = Sounds ? Sounds->MatchMusic.Num() : 0;
	S.MusicTrack = O.MatchMusic > 0 ? O.MatchMusic : NumTracks > 0 ? FMath::RandRange(1, NumTracks) : 0;
	return S;
}

void FSD2MatchRuleSetup::AskForAWinner()
{
	Rules.Minutes = Type ? Type->Options.MinutesForNoLimit : 0;
	Rules.bRingOutCount = false;
}

FString FSD2MatchRuleSetup::Describe() const
{
	static const TCHAR* Charge[3] = { TEXT("NORMAL"), TEXT("FAST"), TEXT("FASTEST") };
	return FString::Printf(TEXT("%s: %s entrances %d runins %d charge %s arena %d mat %d music %d titles 0x%02X bytes %s"), *GetNameSafe(Type),
		*Rules.Describe(), bEntrances ? 1 : 0, bRunIns ? 1 : 0, Charge[FMath::Clamp(ChargeSpeed, 0, 2)], Arena, Mat, MusicTrack, TitleMask,
		*FString::JoinBy(Rules.ToBlock(), TEXT(""), [](uint8 V) { return FString::Printf(TEXT("%02X"), V); }));
}

const FSD2LineUp* USD2MatchSetupSubsystem::FindLine(const USD2MatchTypeData& Type, int32 NumMen, int32 RefereePad)
{
	const USD2LineUpData* L = Type.LineUp;
	if (!L)
	{
		return nullptr;
	}
	auto Fits = [&](const FSD2LineUp& Line, bool bThatMany)
	{
		const int32 Seat = L->Roles.IndexOfByKey(ESD2MatchRole::Referee);
		return Line.NumPads() == 1 && (!bThatMany || Line.NumFilled() == NumMen)
			&& (RefereePad < 0 || (Line.Seats.IsValidIndex(Seat) && Line.Seats[Seat].GetPad() == RefereePad));
	};
	const FSD2LineUp* Found = L->Lines.FindByPredicate([&](const FSD2LineUp& Line) { return Fits(Line, true); });
	Found = Found ? Found : L->Lines.FindByPredicate([&](const FSD2LineUp& Line) { return Fits(Line, false); });
	return Found ? Found : L->Lines.Num() > 0 ? &L->Lines[0] : nullptr;
}

TArray<FSD2MatchEntrant> USD2MatchSetupSubsystem::MakeEntrants(const USD2MatchTypeData& Type, const FSD2LineUp& Line, const TArray<const USD2WrestlerData*>& Men)
{
	TArray<FSD2MatchEntrant> Out;
	const USD2RosterData* Roster = USD2GameData::GetRoster();
	TArray<const USD2WrestlerData*> Used = Men;
	int32 n = 0;
	for (int32 i = 0; i < Line.Seats.Num(); ++i)
	{
		const FSD2LineUpSeat& Seat = Line.Seats[i];
		FSD2MatchEntrant& E = Out.AddDefaulted_GetRef();
		E.Team = Seat.Team;
		E.Role = Type.LineUp ? Type.LineUp->GetRole(i) : ESD2MatchRole::Wrestler;
		E.PadSlot = Seat.GetPad();
		if (!Seat.IsFilled() && !(Type.LineUp && Type.LineUp->bEntries && Men.IsValidIndex(n)))
		{
			continue;
		}
		const USD2WrestlerData* Who = Men.IsValidIndex(n) ? Men[n] : nullptr;
		++n;
		if (!Who && Roster)
		{
			const TObjectPtr<USD2WrestlerData>* Free = Roster->FirstPicks.FindByPredicate([&](const TObjectPtr<USD2WrestlerData>& W) { return W && !Used.Contains(W.Get()); });
			Who = Free ? Free->Get() : nullptr;
			Used.Add(Who);
		}
		E.Wrestler = const_cast<USD2WrestlerData*>(Who);
	}
	return Out;
}

void USD2MatchSetupSubsystem::CompleteSetup()
{
	if (!Rules.Type)
	{
		Rules = FSD2MatchRuleSetup::For(USD2GameData::GetDefaultMatch());
	}
	if (Entrants.Num() == 0 && Rules.Type)
	{
		if (const FSD2LineUp* Line = FindLine(*Rules.Type, 0))
		{
			Entrants = MakeEntrants(*Rules.Type, *Line, {});
		}
	}
	if (Entrants.Num() == 0)
	{
		UE_LOG(LogTemp, Error, TEXT("SD2: there is no match to hold: DA_SD2_Game has no default match with a line-up"));
	}
}

void USD2MatchSetupSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const TCHAR* Cmd = FCommandLine::Get();
	FParse::Value(Cmd, TEXT("SD2Arena="), ArenaOverride);
	FParse::Value(Cmd, TEXT("SD2Mat="), MatOverride);

	// a probe's match: its type, then its men on the places of the type's line-up
	FString Word, Names;
	const bool bType = FParse::Value(Cmd, TEXT("SD2MatchType="), Word);
	const bool bMen = FParse::Value(Cmd, TEXT("SD2Wrestlers="), Names, false);
	int32 RefereePad = -1, Variation = -1;
	FParse::Value(Cmd, TEXT("SD2MatchSub="), Variation);
	FParse::Value(Cmd, TEXT("SD2RefereePad="), RefereePad);
	if (bType || bMen)
	{
		ChooseMatch(Word, Variation, Names, RefereePad);
	}
	// ... and switches of its rules, -SD2Rules=bDisqualification,bRopeBreaks=0
	TArray<FString> Switches;
	if (FParse::Value(Cmd, TEXT("SD2Rules="), Names, false))
	{
		Names.ParseIntoArray(Switches, TEXT(","));
	}
	for (const FString& Switch : Switches)
	{
		FString Name = Switch, Number = TEXT("1");
		Switch.Split(TEXT("="), &Name, &Number);
		FSD2NamedNumbers::Set(FSD2MatchRules::StaticStruct(), &Rules.Rules, FName(*Name), FCString::Atoi(*Number));
	}
}

bool USD2MatchSetupSubsystem::ChooseMatch(const FString& TypeName, int32 Variation, const FString& Names, int32 RefereePad)
{
	const USD2MatchTypeData* Type = TypeName.IsEmpty() ? USD2GameData::GetDefaultMatch() : USD2MatchTypeData::FindByName(TypeName, Variation);
	if (!Type)
	{
		UE_LOG(LogTemp, Error, TEXT("SD2: there is no match type \"%s\" (variation %d)"), *TypeName, Variation);
		return false;
	}
	TArray<const USD2WrestlerData*> Men;
	TArray<FString> Rows;
	Names.ParseIntoArray(Rows, TEXT(","));
	const USD2RosterData* Roster = USD2GameData::GetRoster();
	for (const FString& Row : Rows)
	{
		Men.Add(Roster ? Roster->FindByName(Row.TrimStartAndEnd()) : nullptr);
		if (!Men.Last())
		{
			UE_LOG(LogTemp, Error, TEXT("SD2: there is no wrestler \"%s\" in the roster"), *Row);
		}
	}
	Rules = FSD2MatchRuleSetup::For(Type);
	if (const FSD2LineUp* Line = FindLine(*Type, Men.Num(), RefereePad))
	{
		Entrants = MakeEntrants(*Type, *Line, Men);
		const int32 Places = Type->LineUp->bEntries ? Line->Seats.Num() : Line->NumFilled();
		if (Men.Num() > Places)
		{
			UE_LOG(LogTemp, Warning, TEXT("SD2: %d names, %s has %d places"), Men.Num(), *Type->GetName(), Places);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("SD2: match %s"), *Rules.Describe());
	return true;
}

void USD2MatchSetupSubsystem::ResolveVenue(int32& OutStage, int32& OutMat) const
{
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	if (ResolvedStage < 0 && Catalog)
	{
		// FUN_800BD15C: RANDOM = one of the arenas the match can be held in, KITCHEN / RESTAURANT 2 only when they are unlocked;
		// an arena the match can't be held in -> the first one. In EXHIBITION the mat is never tied to the arena: MATS =
		// RING/00nn as is (NORMAL 1 = blank mat + SMACK!DOWN apron in every arena; RE/arena_findings.md 10.7)
		const USD2MatchTypeData* Type = Rules.Type;
		int32 Stage = ArenaOverride >= 0 ? ArenaOverride : Rules.Arena;
		int32 Mat = MatOverride >= 0 ? MatOverride : Rules.Mat;
		if (ArenaOverride < 0 && Type && Type->GetOnlyArena() >= 0)
		{
			Stage = Type->GetOnlyArena();
		}
		else if (Stage >= Catalog->Arenas.Num())
		{
			Stage = Catalog->PickRandom(!Type || Type->Arenas == ESD2ArenaChoice::WithRing);
		}
		else if (ArenaOverride < 0 && Type && !Type->AllowsStage(Stage))
		{
			Stage = 0;
		}
		if (Mat >= Catalog->Mats.Num())
		{
			Mat = Catalog->PickRandomMat();
		}
		ResolvedStage = FMath::Max(0, Stage);
		ResolvedMat = FMath::Max(0, Mat);
	}
	OutStage = FMath::Max(0, ResolvedStage);
	OutMat = FMath::Max(0, ResolvedMat);
}
