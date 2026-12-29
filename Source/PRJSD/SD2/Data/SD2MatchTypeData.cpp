// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Arena/SD2ArenaData.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Match/SD2MatchFeature.h"
#include "SD2/Match/Types/Rumble/SD2RumbleFeature.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Misc/DataValidation.h"

// ---------------------------------------------------------------------------------------------- line-ups

int32 FSD2LineUp::NumFilled() const
{
	int32 N = 0;
	for (const FSD2LineUpSeat& S : Seats)
	{
		N += S.IsFilled() ? 1 : 0;
	}
	return N;
}

bool FSD2LineUp::IsAllComputer() const
{
	return NumFilled() > 0 && !Seats.ContainsByPredicate([](const FSD2LineUpSeat& S) { return S.GetPad() >= 0; });
}

int32 FSD2LineUp::NumPads() const
{
	int32 N = 0;
	for (const FSD2LineUpSeat& S : Seats)
	{
		N = FMath::Max(N, S.GetPad() + 1);
	}
	return N;
}

void USD2LineUpData::MakeLabels(int32 Line, const FSD2LineUpWords& Words, FString& OutLeft, FString& OutRight) const
{
	OutLeft.Reset();
	OutRight.Reset();
	if (!Lines.IsValidIndex(Line))
	{
		return;
	}
	const FSD2LineUp& L = Lines[Line];
	if (bEntries)
	{
		const int32 N = L.NumFilled();
		OutLeft = FString::Format(*(L.IsAllComputer() ? Words.NobodyEnters : N == 1 ? Words.OneEnters : Words.SeveralEnter), { N });
		return;
	}
	// a side is written together ("1P*COM"), its manager in brackets behind it, the referees in brackets behind everybody
	TArray<int32> Teams;
	TArray<FString> Sides;
	TArray<FString> Referees;
	for (int32 i = 0; i < L.Seats.Num(); ++i)
	{
		const FSD2LineUpSeat& S = L.Seats[i];
		if (!S.IsFilled())
		{
			continue;
		}
		const FString Man = S.IsComputer() ? Words.Computer : FString::Format(*Words.Player, { S.GetPad() + 1 });
		if (GetRole(i) == ESD2MatchRole::Referee)
		{
			Referees.Add(Man);
			continue;
		}
		int32 Side = Teams.Find(S.Team);
		if (Side == INDEX_NONE)
		{
			Side = Teams.Add(S.Team);
			Sides.AddDefaulted();
		}
		Sides[Side] += (Sides[Side].IsEmpty() ? FString() : Words.Partner) + (GetRole(i) == ESD2MatchRole::Manager ? TEXT("(") + Man + TEXT(")") : Man);
	}
	if (Referees.Num() > 0 && Sides.Num() > 0)
	{
		Sides.Last() += TEXT("(") + FString::Join(Referees, TEXT("/")) + TEXT(")");
	}
	if (Sides.Num() == 2)
	{
		OutLeft = Sides[0];
		OutRight = Words.Against + TEXT(" ") + Sides[1];
	}
	else
	{
		OutLeft = FString::Join(Sides, *Words.Against);
	}
}

TArray<const FSD2StartSpot*> USD2StartFormation::Assign(TConstArrayView<ESD2MatchRole> Roles, TConstArrayView<int32> Teams) const
{
	TArray<const FSD2StartSpot*> Out;
	TSet<const FSD2StartSpot*> Taken;
	for (int32 i = 0; i < Roles.Num(); ++i)
	{
		const FSD2StartSpot* Spot = Spots.FindByPredicate([&](const FSD2StartSpot& S)
		{
			return S.Role == Roles[i] && (S.Team < 0 || (Teams.IsValidIndex(i) && S.Team == Teams[i])) && !Taken.Contains(&S);
		});
		Taken.Add(Spot);
		Out.Add(Spot);
	}
	return Out;
}

// ---------------------------------------------------------------------------------------------- match types

FSD2MatchRules USD2MatchTypeData::GetRules() const
{
	FSD2MatchRules R = Rules;
	for (const TObjectPtr<USD2MatchFeature>& F : Features)
	{
		if (F)
		{
			F->ApplyRules(R);
		}
	}
	R.Resolve();
	return R;
}

int32 USD2MatchTypeData::GetOnlyArena() const
{
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	const TSoftObjectPtr<USD2ArenaData>& Only = OnlyArena.IsNull() && SD2::HasOriginalFaults() ? FirstArena : OnlyArena;
	return Catalog && !Only.IsNull() ? Catalog->Arenas.IndexOfByKey(Only) : INDEX_NONE;
}

bool USD2MatchTypeData::AllowsStage(int32 Stage) const
{
	const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
	if (!Catalog || !Catalog->HasArena(Stage))
	{
		return false;
	}
	if (const int32 Only = GetOnlyArena(); Only >= 0)
	{
		return Stage == Only;
	}
	return Arenas == ESD2ArenaChoice::All || Catalog->HasRing(Stage);
}

TArray<const USD2MatchTypeData*> USD2MatchTypeData::FindAll()
{
	TArray<FAssetData> Found;
	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
#if WITH_EDITOR
	Registry.SearchAllAssets(true);                                  // (a commandlet asks before the registry has looked around)
#endif
	Registry.GetAssetsByClass(StaticClass()->GetClassPathName(), Found);
	TArray<const USD2MatchTypeData*> Out;
	for (const FAssetData& A : Found)
	{
		if (const USD2MatchTypeData* T = Cast<USD2MatchTypeData>(A.GetAsset()))
		{
			Out.Add(T);
		}
	}
	Out.Sort([](const USD2MatchTypeData& A, const USD2MatchTypeData& B)
	{
		return A.Number != B.Number ? A.Number < B.Number : A.Variation != B.Variation ? A.Variation < B.Variation : A.GetName() < B.GetName();
	});
	return Out;
}

const USD2MatchTypeData* USD2MatchTypeData::FindByName(const FString& Word, int32 Variation)
{
	auto Plain = [](FString S)
	{
		S.RemoveFromStart(TEXT("MT_"), ESearchCase::IgnoreCase);
		return S.Replace(TEXT("_"), TEXT("")).Replace(TEXT(" "), TEXT("")).ToLower();
	};
	const TArray<const USD2MatchTypeData*> All = FindAll();
	const FString Key = Plain(Word);
	const USD2MatchTypeData* const* Hit = nullptr;
	if (Word.IsNumeric())
	{
		const int32 Number = FCString::Atoi(*Word);
		Hit = All.FindByPredicate([Number](const USD2MatchTypeData* T) { return T->Number == Number; });
	}
	if (!Hit)
	{
		Hit = All.FindByPredicate([&](const USD2MatchTypeData* T) { return Plain(T->GetName()) == Key; });
	}
	if (!Hit)
	{
		Hit = All.FindByPredicate([&](const USD2MatchTypeData* T) { return Plain(T->Title) == Key; });
	}
	if (Hit && Variation >= 0 && (*Hit)->Variation != Variation)
	{
		const int32 Number = (*Hit)->Number;
		Hit = All.FindByPredicate([&](const USD2MatchTypeData* T) { return T->Number == Number && T->Variation == Variation; });
	}
	return Hit ? *Hit : nullptr;
}

#if WITH_EDITOR
EDataValidationResult USD2MatchTypeData::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	auto Fail = [&](const FString& Why)
	{
		Context.AddError(FText::FromString(Why));
		Result = EDataValidationResult::Invalid;
	};
	if (!LineUp || LineUp->Lines.Num() == 0)
	{
		Fail(TEXT("nobody can take part: it needs a line-up"));
	}
	if (!StartFormation)
	{
		Fail(TEXT("nobody knows where to stand: it needs a start formation"));
	}
	else if (LineUp && !LineUp->bEntries)
	{
		for (int32 n = 0; n < LineUp->Lines.Num(); ++n)
		{
			TArray<ESD2MatchRole> Roles;
			TArray<int32> Teams;
			for (int32 i = 0; i < LineUp->Lines[n].Seats.Num(); ++i)
			{
				if (LineUp->Lines[n].Seats[i].IsFilled())
				{
					Roles.Add(LineUp->GetRole(i));
					Teams.Add(LineUp->Lines[n].Seats[i].Team);
				}
			}
			if (StartFormation->Assign(Roles, Teams).Contains(nullptr))
			{
				Fail(FString::Printf(TEXT("line %d of the line-up has a man without a start spot"), n + 1));
			}
		}
	}
	if (Features.Contains(nullptr))
	{
		Fail(TEXT("an empty entry among the features"));
	}
	if (SelectStep == ESD2SelectStep::EntryNumber && !FindFeature<USD2RumbleFeature>())
	{
		Fail(TEXT("the select screen asks for an entry number, but there is no rumble"));
	}
	if (Titles == ESD2TitleStakes::Always && TitleOnTheLine <= 0)
	{
		Fail(TEXT("a title is always on the line, but not which one"));
	}
	return Result == EDataValidationResult::NotValidated ? EDataValidationResult::Valid : Result;
}
#endif

// ---------------------------------------------------------------------------------------------- menus

bool FSD2MatchMenuEntry::LeadsSomewhere() const
{
	if (Match)
	{
		return Match->bPlayable;
	}
	return Screen != ESD2MenuScreen::None || (Menu && Menu->Entries.ContainsByPredicate([](const FSD2MatchMenuEntry& E) { return E.LeadsSomewhere(); }));
}
