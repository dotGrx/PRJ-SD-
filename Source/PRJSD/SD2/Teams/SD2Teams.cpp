// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Teams/SD2Teams.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2RosterData.h"
#include "SD2/Data/SD2WrestlerData.h"

void FSD2Teams::Begin()
{
	// 0x800c1644 (EXE/0001)
	const USD2TeamLibrary* Library = USD2GameData::GetTeams();
	Stables.Reset();
	Pairs.Reset();
	Known.Reset();
	if (!Library)
	{
		return;
	}
	Stables.SetNum(Library->NumStables);
	Pairs = Library->Pairs;
	Pairs.SetNum(Library->NumPairs);
	int32 n = 0;
	for (const TObjectPtr<USD2TeamData>& T : Library->Teams)
	{
		if (T && !T->bLocked && Stables.IsValidIndex(n))
		{
			Stables[n++] = T->Stable;
			Known.Add(T);
		}
	}
}

void FSD2Teams::GoOnFrom(const FSD2Teams& Saved)
{
	*this = Saved;
	if (const USD2TeamLibrary* Library = USD2GameData::GetTeams())
	{
		Stables.SetNum(Library->NumStables);
		Pairs.SetNum(Library->NumPairs);
	}
}

void FSD2Teams::Learn(TFunctionRef<bool(const USD2WrestlerData&)> IsUnlocked)
{
	const USD2TeamLibrary* Library = USD2GameData::GetTeams();
	for (const TObjectPtr<USD2TeamData>& T : Library ? Library->Teams : TArray<TObjectPtr<USD2TeamData>>())
	{
		const USD2WrestlerData* Last = T && T->bLocked && T->Stable.IsThere() && !Knows(T) ? T->Stable.Members.Last().LoadSynchronous() : nullptr;
		if (Last && IsUnlocked(*Last))
		{
			Known.Add(T);
			if (const int32 Free = FreeStable(); Free != INDEX_NONE)
			{
				Stables[Free] = T->Stable;
			}
		}
	}
}

void FSD2Teams::Learn()
{
	const USD2RosterData* Roster = USD2GameData::GetRoster();
	Learn([Roster](const USD2WrestlerData& W) { return Roster && Roster->CanBePicked(&W); });
}

const FSD2Stable* FSD2Teams::Find(TConstArrayView<const USD2WrestlerData*> Men) const
{
	return Men.Num() == 0 ? nullptr : Stables.FindByPredicate([&](const FSD2Stable& S)
	{
		return !Men.ContainsByPredicate([&S](const USD2WrestlerData* M) { return !S.Has(M); });
	});
}

const USD2WrestlerData* FSD2Teams::ManagerOf(const USD2WrestlerData* Man) const
{
	const FSD2ManagerPair* Pair = Man ? Pairs.FindByPredicate([Man](const FSD2ManagerPair& P) { return P.Wrestler == Man; }) : nullptr;
	return Pair ? Pair->Manager.LoadSynchronous() : nullptr;
}

const USD2WrestlerData* FSD2Teams::ManOf(const USD2WrestlerData* Manager) const
{
	const FSD2ManagerPair* Pair = Manager ? Pairs.FindByPredicate([Manager](const FSD2ManagerPair& P) { return P.Manager == Manager; }) : nullptr;
	return Pair ? Pair->Wrestler.LoadSynchronous() : nullptr;
}
