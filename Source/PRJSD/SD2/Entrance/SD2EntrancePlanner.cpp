// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Entrance/SD2EntrancePlanner.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2TitleData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Teams/SD2Teams.h"

FSD2EntrancePlanner::FSD2EntrancePlanner(const FSD2Teams& InTeams)
	: Entrances(USD2GameData::GetEntrances()), Teams(InTeams), Titles(USD2GameData::GetTitles())
{
}

TArray<FSD2EntranceAct> FSD2EntrancePlanner::Plan(TConstArrayView<FSD2EntrancePlace> Places, const FSD2MatchRules& Rules) const
{
	TArray<FSD2EntranceAct> Acts;
	for (const FGroup& Group : GroupThem(Places, Rules))
	{
		FSD2EntranceAct Act;
		if (MakeAct(Group, Places, Rules, Act))
		{
			Acts.Add(MoveTemp(Act));
		}
	}
	return Acts;
}

TArray<FSD2EntrancePlanner::FGroup> FSD2EntrancePlanner::GroupThem(TConstArrayView<FSD2EntrancePlace> Places, const FSD2MatchRules& Rules) const
{
	// FUN_800B005C: team by team, everybody in the order of the places; whoever comes later in the match has no entrance
	TArray<FGroup> Groups;
	for (int32 i = 0; i < Places.Num(); ++i)
	{
		if (Places[i].Wrestler && Places[i].Role != ESD2MatchRole::ComesLater && Places[i].Team >= 0)
		{
			if (Groups.Num() <= Places[i].Team)
			{
				Groups.SetNum(Places[i].Team + 1);
			}
			Groups[Places[i].Team].Add(i);
		}
	}
	// (the last team of each kind counts)
	int32 Single = INDEX_NONE, Pair = INDEX_NONE, Three = INDEX_NONE;
	for (int32 t = 0; t < Groups.Num(); ++t)
	{
		const bool bWrestler = Groups[t].Num() > 0 && Places[Groups[t][0]].Role == ESD2MatchRole::Wrestler;
		Single = Groups[t].Num() == 1 && bWrestler ? t : Single;
		Pair = Groups[t].Num() == 2 && bWrestler ? t : Pair;
		Three = Groups[t].Num() == 3 ? t : Three;
	}
	const int32 Side = Pair != INDEX_NONE ? Pair : Three;
	if (!Rules.bOverTheTop && Single != INDEX_NONE && Side != INDEX_NONE)
	{
		// one man against several: he comes first, whichever team he is. Two who fight as a tag team or are known as a team come
		// out together, any others one by one
		const FGroup Alone = Groups[Single], Others = Groups[Side];
		TArray<FSD2EntranceMember> Men;
		for (int32 i : Others)
		{
			Men.AddDefaulted_GetRef().Wrestler = Places[i].Wrestler;
		}
		Groups = { Alone };
		if (Pair != INDEX_NONE && (Rules.bTag || TeamOf(Men)))
		{
			Groups.Add(Others);
		}
		else
		{
			for (int32 i : Others)
			{
				Groups.Add({ i });
			}
		}
	}
	Groups.RemoveAll([](const FGroup& G) { return G.IsEmpty(); });
	return Groups;
}

const USD2TitleData* FSD2EntrancePlanner::TitleOf(uint8 First, uint8 Second) const
{
	// FUN_800B04D8: the tag titles when the first or the second man has them and no other, else the highest of the first man's
	const USD2TitleData* Highest = nullptr;
	for (const TObjectPtr<USD2TitleData>& T : Titles ? Titles->Titles : TArray<TObjectPtr<USD2TitleData>>())
	{
		if (T && T->IsForTeams() && (First == T->GetBit() || Second == T->GetBit()))
		{
			return T;
		}
		if (T && !T->IsForTeams() && !Highest && (First & T->GetBit()))
		{
			Highest = T;
		}
	}
	return Highest;
}

const FSD2Stable* FSD2EntrancePlanner::TeamOf(TConstArrayView<FSD2EntranceMember> Members) const
{
	TArray<const USD2WrestlerData*> Men;
	for (const FSD2EntranceMember& M : Members)
	{
		Men.Add(M.Wrestler);
	}
	return Teams.Find(Men);
}

bool FSD2EntrancePlanner::MakeAct(const FGroup& Group, TConstArrayView<FSD2EntrancePlace> Places, const FSD2MatchRules& Rules, FSD2EntranceAct& Act) const
{
	// FUN_800B04D8
	if (!Entrances)
	{
		return false;
	}
	const FSD2EntrancePlace& First = Places[Group[0]];
	Act.Team = First.Team;
	for (int32 i : Group)
	{
		FSD2EntranceMember& M = Act.Members.AddDefaulted_GetRef();
		M.Wrestler = Places[i].Wrestler;
		M.Place = i;
		M.Role = Places[i].Role;
	}
	Act.Title = TitleOf(First.Titles, Group.Num() > 1 ? Places[Group[1]].Titles : 0);
	if (Group.Num() == 1 && First.Role == ESD2MatchRole::Wrestler && !(Rules.bOverTheTop && Rules.bTag))
	{
		// somebody on his own brings his manager, who must not be in the match himself (one who only comes later is not there yet)
		const USD2WrestlerData* Manager = Teams.ManagerOf(First.Wrestler);
		if (Manager && !Places.ContainsByPredicate([Manager](const FSD2EntrancePlace& P) { return P.Wrestler == Manager && P.Role != ESD2MatchRole::ComesLater; }))
		{
			FSD2EntranceMember& M = Act.Members.AddDefaulted_GetRef();
			M.Wrestler = Manager;
			M.Role = ESD2MatchRole::Manager;
		}
	}
	const USD2EntranceData* Own = First.Wrestler->Entrance.LoadSynchronous();
	if (Act.Members.Num() == 1 || (Act.Members.Num() == 2 && Act.Members[1].Role == ESD2MatchRole::Manager))
	{
		// his own entrance, or a champion's with his own light and movie
		if (!Own)
		{
			return false;
		}
		Act.LightScript = Own->LightScript;
		Act.Movie = Own->Movie;
		Act.Entrance = !Act.Title ? Own : First.Wrestler->bFemale ? Entrances->WomanChampion : Entrances->Champion;
	}
	else
	{
		if (const FSD2Stable* Stable = TeamOf(Act.Members))
		{
			Act.KnownAs = *Stable;
			Act.Entrance = Stable->Entrance.LoadSynchronous();
			Act.Movie = Stable->Movie.LoadSynchronous();
			if (Act.Members.Num() == 2)
			{
				// they walk in the order of the stable's list (FUN_800B148C)
				auto Turn = [&Act](int32 k) { return Act.KnownAs.Members.IndexOfByPredicate([&](const TSoftObjectPtr<USD2WrestlerData>& W) { return W.Get() == Act.Members[k].Wrestler; }); };
				if (Turn(0) >= Turn(1))
				{
					Act.Members.Swap(0, 1);
				}
			}
		}
		else
		{
			Act.Entrance = Entrances->Strangers;
			Act.Movie = Own ? Own->Movie : nullptr;
		}
		Act.LightScript = Act.Entrance ? Act.Entrance->LightScript : 0;
		if (Act.Title && Act.Title->IsForTeams())
		{
			Act.Entrance = Entrances->TagTeamChampions;
		}
	}
	if (!Act.Entrance || Act.Entrance->Motions.IsEmpty())
	{
		return false;
	}
	// FUN_800B0AC8: which tracks they play; FUN_800B15A8: what they bring
	auto IsWoman = [&Act](int32 k) { return Act.Members[k].Wrestler->bFemale; };
	for (int32 k = 0; k < Act.Members.Num(); ++k)
	{
		FSD2EntranceMember& M = Act.Members[k];
		M.OwnMotion = M.Role != ESD2MatchRole::Manager ? 0 : IsWoman(k) ? Entrances->WomanManagerMotion : Entrances->ManagerMotion;
		M.Track = M.OwnMotion ? 0 : IsWoman(k) && Act.Entrance->WomanTracks.IsValidIndex(k) ? Act.Entrance->WomanTracks[k] : k;
	}
	for (FSD2EntrancePropData P : Act.Entrance->Props)
	{
		if (!Act.Members.IsValidIndex(P.Member) || (P.bTitleBelt && !Act.Title))
		{
			continue;
		}
		if (P.bTitleBelt)
		{
			P.Mesh = Act.Title->Belt;
		}
		if (P.WomanTrack && IsWoman(P.Member))
		{
			P.Track = P.WomanTrack;
		}
		Act.Props.Add(P);
	}
	return true;
}

FSD2EntrancePlate FSD2EntranceAct::GetPlate() const
{
	// FUN_800B3200
	FSD2EntrancePlate Plate;
	if (Members.IsEmpty())
	{
		return Plate;
	}
	auto NameOf = [this](int32 k)
	{
		// the names are in capitals, but for the 'c' of a McMAHON
		FString Name = Members[k].Wrestler->DisplayName;
		for (int32 i = 0; i < Name.Len(); ++i)
		{
			if (!(i > 0 && i + 1 < Name.Len() && Name[i] == TEXT('c') && Name[i - 1] == TEXT('M') && Name[i + 1] == TEXT('M')))
			{
				Name[i] = FChar::ToUpper(Name[i]);
			}
		}
		return Name;
	};
	Plate.Title = Title ? Title->ChampionName : FString();
	const USD2EntranceLibrary* Words = USD2GameData::GetEntrances();
	if (Members.Num() > 1 && KnownAs.IsThere())
	{
		Plate.First = KnownAs.FirstLine.TrimStartAndEnd();
		Plate.Second = KnownAs.SecondLine.TrimStartAndEnd();
		Plate.Offset = KnownAs.GetPlateOffset(Words ? Words->NamePlate.NameFont : nullptr);
		return Plate;
	}
	Plate.First = NameOf(0);
	if (Members.Num() > 1)
	{
		Plate.Second = NameOf(1);
		Plate.bSmallSecond = Members[1].Role == ESD2MatchRole::Manager;
		Plate.SecondPrefix = !Words ? FString() : Plate.bSmallSecond ? Words->NamePlate.ManagerPrefix : Words->NamePlate.PartnerPrefix;
	}
	return Plate;
}

FString FSD2EntranceAct::Describe() const
{
	FString Who = FString::JoinBy(Members, TEXT(" + "), [](const FSD2EntranceMember& M)
	{
		const FString Motion = M.OwnMotion ? FString::Printf(TEXT(" %x"), M.OwnMotion) : FString::Printf(TEXT(" track %d"), M.Track);
		return GetNameSafe(M.Wrestler) + (M.Role == ESD2MatchRole::Manager ? TEXT(" (manager)") : M.Role == ESD2MatchRole::Referee ? TEXT(" (referee)") : TEXT("")) + Motion;
	});
	return FString::Printf(TEXT("team %d: %s; %s %s, light %d, movie %d%s%s%s"), Team, *Who, *GetNameSafe(Entrance),
		*FString::JoinBy(Entrance ? Entrance->Motions : TArray<int32>(), TEXT(" "), [](int32 Id) { return FString::Printf(TEXT("%x"), Id); }),
		LightScript, Movie ? Movie->Number : -1, KnownAs.IsThere() ? *(TEXT(", as ") + KnownAs.Describe()) : TEXT(""), Title ? *(TEXT(", ") + Title->GetName()) : TEXT(""),
		Props.Num() ? *FString::Printf(TEXT(", %d props"), Props.Num()) : TEXT(""));
}
