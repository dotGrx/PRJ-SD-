// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Season/SD2SeasonRules.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2RosterData.h"
#include "SD2/Data/SD2SeasonData.h"
#include "SD2/Data/SD2TitleData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Match/SD2Rankings.h"
#include "SD2/Teams/SD2Teams.h"

int32 FSD2SeasonRules::NumberOf(const TSoftObjectPtr<USD2WrestlerData>& Wrestler)
{
	const USD2WrestlerData* W = Wrestler.LoadSynchronous();
	return W ? W->Number : Nobody;
}

int32 FSD2SeasonRules::NumberOf(const TSoftObjectPtr<USD2TitleData>& Title)
{
	const USD2TitleData* T = Title.LoadSynchronous();
	return T ? T->Number : 0;
}

int32 FSD2SeasonRules::HimselfOf(int32 Man) const
{
	const USD2WrestlerData* W = IndexOf(Man) == INDEX_NONE ? Data.FindPerson(Man) : nullptr;
	const USD2WrestlerData* Himself = W ? W->SecondLookOf.LoadSynchronous() : nullptr;
	return Himself ? Himself->Number : Man;
}

FSD2SeasonRules::FSD2SeasonRules(const USD2SeasonData& InData, FSD2SeasonState& InState, FSD2SeasonCard& InCard, FSD2SeasonScene& InScene,
	FSD2Rankings& InRankings, FSD2Teams& InTeams, FSD2Unlocks& InUnlocks, FSD2Rng& InRng)
	: State(InState), Card(InCard), Scene(InScene), Rankings(InRankings), Teams(InTeams), Unlocks(InUnlocks), Rng(InRng), Data(InData)
{
	// the numbers of the roster in their order: the wrestlers, then the places for created superstars
	const USD2RosterData* Roster = USD2GameData::GetRoster();
	for (int32 i = 0; Roster && i < Roster->GetNumNumbers(); ++i)
	{
		FMan& M = Men.AddDefaulted_GetRef();
		M.Number = Roster->GetNumber(i);
		M.Wrestler = Roster->FindByNumber(M.Number);
		const FSD2RosterEntry* E = Roster->Wrestlers.FindByPredicate([&M](const FSD2RosterEntry& X) { return X.Wrestler == M.Wrestler; });
		M.bUnlocked = E && E->bUnlocked;
	}
	if (Roster && Roster->Numbers.Num() > 1)
	{
		NobodysNumber = Roster->Numbers[0].First + Roster->Numbers[0].Count;
		FirstCreated = Roster->Numbers.Last().First;
		NumCreated = Roster->Numbers.Last().Count;
	}
	Created.SetNum(NumCreated);
	for (const FSD2SeasonWrestler& W : Data.Wrestlers)
	{
		const int32 i = IndexOf(W.Created >= 0 ? FirstCreated + W.Created : NumberOf(W.Wrestler));
		if (Men.IsValidIndex(i))
		{
			Men[i].Class = W.Class;
			Men[i].bNever = W.bNeverWrestles;
			Men[i].Likes.SetNumZeroed(Data.Matches.Num());
			for (const TPair<FName, int32>& L : W.Likes)
			{
				const int32 Kind = Data.FindMatch(L.Key);
				if (Men[i].Likes.IsValidIndex(Kind))
				{
					Men[i].Likes[Kind] = L.Value;
				}
			}
		}
	}
	for (const FSD2SeasonMatchKind& K : Data.Matches)
	{
		Kinds.Add({ NumberOf(K.Title), NumberOf(K.ForContenderOf) });
	}
	if (const USD2TitleLibrary* Titles = USD2GameData::GetTitles())
	{
		for (const USD2TitleData* T : Titles->Titles)
		{
			if (T && T->bHardcoreMatchesOnly)
			{
				HardcoreTitles.Add(T->Number);
			}
		}
	}
	StandIn = NumberOf(Data.StandIn);
}

int32 FSD2SeasonRules::IndexOf(int32 Man) const
{
	return Men.IndexOfByPredicate([Man](const FMan& M) { return M.Number == Man; });
}

// ---------------------------------------------------------------------------------------------- what he is

const FSD2SeasonCreated* FSD2SeasonRules::FindCreated(int32 Man) const
{
	return IsCreated(Man) && Created.IsValidIndex(Man - FirstCreated) && Created[Man - FirstCreated].bExists ? &Created[Man - FirstCreated] : nullptr;
}

bool FSD2SeasonRules::IsUnlocked(int32 Man) const
{
	if (IsCreated(Man))
	{
		return FindCreated(Man) != nullptr;
	}
	const FMan* M = FindMan(Man);
	return M && M->Wrestler && (M->bUnlocked || USD2GameData::IsEverythingUnlocked() || Unlocks.Wrestlers.Contains(Man));
}

bool FSD2SeasonRules::IsOpen(FName Needed) const
{
	return Needed.IsNone() || USD2GameData::IsEverythingUnlocked() || Unlocks.Has(Needed);
}

bool FSD2SeasonRules::IsThere(int32 Man) const
{
	return Man >= 0 && Man != EmptyPlace && (Man < FirstCreated || (FindCreated(Man) && State.Created.Contains(Man - FirstCreated)));
}

bool FSD2SeasonRules::NeverWrestles(int32 Man) const
{
	const FMan* M = FindMan(Man);
	return M && M->bNever;
}

int32 FSD2SeasonRules::SexOf(int32 Man) const
{
	if (const FSD2SeasonCreated* C = FindCreated(Man))
	{
		return C->bFemale ? 1 : 0;
	}
	const FMan* M = FindMan(Man);
	const USD2WrestlerData* W = M ? M->Wrestler : Data.FindPerson(Man);
	return !W || !W->bFemale ? 0 : W->bAmongTheMen ? 2 : 1;
}

bool FSD2SeasonRules::IsLight(int32 Man) const
{
	if (const FSD2SeasonCreated* C = FindCreated(Man))
	{
		return C->bLightHeavyweight;
	}
	const FMan* M = FindMan(Man);
	return M && M->Wrestler && M->Wrestler->bLightHeavyweight;
}

int32 FSD2SeasonRules::ClassOf(int32 Man) const
{
	const FMan* M = FindMan(Man);
	return M ? M->Class : 0;
}

/** FUN_800be628: a created superstar likes him, or does not */
bool FSD2SeasonRules::IsFriendOf(int32 Man, int32 CreatedMan) const
{
	const FSD2SeasonCreated* C = FindCreated(CreatedMan);
	return C && (C->bFriendOfAll || C->Friends.Contains(Man));
}

bool FSD2SeasonRules::IsFoeOf(int32 Man, int32 CreatedMan) const
{
	const FSD2SeasonCreated* C = FindCreated(CreatedMan);
	return C && (C->bFoeOfAll || C->Foes.Contains(Man));
}

bool FSD2SeasonRules::IsRanked(int32 Man) const
{
	return Rankings.RankOf(0, Man) < 0;
}

int32 FSD2SeasonRules::PartnerOf(int32 Man) const
{
	if (At(Man) == EmptyPlace)
	{
		return EmptyPlace;                                                 // (SD2 has room for more pairs, and an empty one says that nobody's manager is nobody)
	}
	const FSD2ManagerPair* Pair = Teams.Pairs.FindByPredicate([Man](const FSD2ManagerPair& P) { return NumberOf(P.Wrestler) == Man; });
	return Pair ? NumberOf(Pair->Manager) : Nobody;
}

bool FSD2SeasonRules::IsManager(int32 Man) const
{
	return Man >= 0 && Teams.Pairs.ContainsByPredicate([Man](const FSD2ManagerPair& P) { return NumberOf(P.Manager) == Man; });
}

bool FSD2SeasonRules::AreInOneStable(int32 A, int32 B) const
{
	return Teams.Stables.ContainsByPredicate([A, B](const FSD2Stable& S) { return S.Has(A) && S.Has(B); });
}

int32 FSD2SeasonRules::StableSize(int32 Man) const
{
	int32 Size = 0;
	for (const FSD2Stable& S : Teams.Stables)
	{
		Size = FMath::Max(Size, S.Has(Man) ? S.Members.Num() : 0);
	}
	return Size;
}

void FSD2SeasonRules::LearnTeams()
{
	Teams.Learn([this](const USD2WrestlerData& W) { return IsUnlocked(W.Number); });
}

int32 FSD2SeasonRules::Foley() const
{
	if (USD2GameData::IsEverythingUnlocked())
	{
		// whom a player plays with; else he goes through his names, from the last of the list to the first
		if (const int32* Played = State.Players.FindByPredicate([this](int32 Man) { return Man >= 0 && IsFoley(Man); }))
		{
			return *Played;
		}
		const int32 Now = Data.Foley.FindLastByPredicate([this](const FSD2SeasonSamePerson& F)
			{ return State.Year >= F.FromYear && (F.ToYear == 0 || State.Year <= F.ToYear) && (F.Until.IsNone() || !Unlocks.Has(F.Until)); });
		return Now != INDEX_NONE ? NumberOf(Data.Foley[Now].Wrestler) : Nobody;
	}
	for (const FSD2SeasonSamePerson& F : Data.Foley)
	{
		const int32 Man = NumberOf(F.Wrestler);
		if (&F == &Data.Foley.Last() || (IsUnlocked(Man) && (F.Until.IsNone() || !Unlocks.Has(F.Until))))
		{
			return Man;
		}
	}
	return Nobody;
}

bool FSD2SeasonRules::GivesWayToFoley(int32 Man) const
{
	const int32 Now = Foley();
	if (USD2GameData::IsEverythingUnlocked())
	{
		return Man != Now && IsFoley(Man);
	}
	// (as long as he goes by the last of his names, the others are locked; SD2 does not look at them again)
	return Man != Now && Data.Foley.Num() > 0 && Now != NumberOf(Data.Foley.Last().Wrestler) && IsFoley(Man);
}

bool FSD2SeasonRules::IsFoley(int32 Man) const
{
	return Data.Foley.ContainsByPredicate([Man](const FSD2SeasonSamePerson& F) { return NumberOf(F.Wrestler) == Man; });
}

void FSD2SeasonRules::NameFoley()
{
	const int32 Now = Foley();
	if (!USD2GameData::IsEverythingUnlocked() || Now == Nobody)
	{
		return;
	}
	Rankings.Add(Now);
	FSD2SeasonStanding* Best = State.Pool.FindByPredicate([this](const FSD2SeasonStanding& S) { return IsFoley(S.Man); });
	FSD2SeasonStanding* Own = State.Pool.FindByPredicate([Now](const FSD2SeasonStanding& S) { return S.Man == Now; });
	if (Best && Own)
	{
		Swap(Best->Man, Own->Man);                                         // (his place and what he has won stay his)
	}
	for (int32& Man : State.Roles)
	{
		Man = Man >= 0 && IsFoley(Man) ? Now : Man;
	}
}

TArray<int32> FSD2SeasonRules::MenToChoose() const
{
	TArray<int32> Out;
	const USD2RosterData* Roster = USD2GameData::GetRoster();
	for (int32 i = 0; Roster && i < Roster->Wrestlers.Num(); ++i)
	{
		const FSD2RosterEntry& R = Roster->Wrestlers[i];
		const int32 Man = R.Wrestler ? R.Wrestler->Number : Nobody;
		const bool bAway = !USD2GameData::IsEverythingUnlocked() && IsFoley(Man) && (State.Year < Data.FoleyPlaysFromYear || GivesWayToFoley(Man));
		if (!R.bHidden && IsUnlocked(Man) && !bAway)
		{
			Out.Add(Man);
		}
	}
	return Out;
}

// ---------------------------------------------------------------------------------------------- the pool

int32 FSD2SeasonRules::PlaceInPool(int32 Man) const
{
	const int32 Place = State.Pool.IndexOfByPredicate([Man](const FSD2SeasonStanding& S) { return S.Man == Man; });
	// whoever is at the very end stands far away from everybody
	return Place != INDEX_NONE && Place < Data.Draws.PoolPlaces ? Place : Man * 10 + 300;
}

void FSD2SeasonRules::MoveInPool(int32 Man, int32 Wins)
{
	const int32 Place = State.Pool.IndexOfByPredicate([Man](const FSD2SeasonStanding& S) { return S.Man == Man; });
	// SD2 lets only the first of the created superstars move
	if (Place == INDEX_NONE || Man > FirstCreated || !Data.Classes.IsValidIndex(ClassOf(Man)))
	{
		return;
	}
	const FSD2SeasonClass& Class = Data.Classes[ClassOf(Man)];
	int32 Won = State.Pool[Place].Wins + FMath::Max(Wins, 0);
	int32 Lost = State.Pool[Place].Losses + FMath::Max(-Wins, 0);
	// two chances to go up or down; the second one starts from the same place again
	for (int32 i = 0; i < 2; ++i)
	{
		if (Won >= Class.WinsToRise)
		{
			Won -= Class.WinsToRise;
			if (Place > 0)
			{
				State.Pool.Swap(Place, Place - 1);
			}
		}
		else if (Lost >= Class.LossesToFall)
		{
			Lost -= Class.LossesToFall;
			if (Place < Data.Draws.PoolPlaces)
			{
				State.Pool.Swap(Place, Place + 1);
			}
		}
	}
	// SD2 writes them back the other way round: next time his wins count as losses
	constexpr int32 Most = 3;
	FSD2SeasonStanding* S = State.Pool.FindByPredicate([Man](const FSD2SeasonStanding& X) { return X.Man == Man; });
	S->Losses = Won > Most ? Won - Most - 1 : Won;
	S->Wins = Lost > Most ? Lost - Most - 1 : Lost;
}

// ---------------------------------------------------------------------------------------------- who is with him, who is against him

int32 FSD2SeasonRules::PointsOf(const FSD2PersonPoints& P, int32 Man, int32 He, bool bInverse, bool bAnywhere) const
{
	int32 Points = P.Everybody;
	Points += Rankings.AreInOneTable(Man, He) ? P.SameRanking : 0;
	Points += (SexOf(Man) != SexOf(He)) ? P.OtherSex : 0;
	Points += (IsLight(Man) != IsLight(He)) ? P.OtherWeightClass : 0;
	Points += (P.bHisOwnFriends ? IsFriendOf(He, Man) : IsFriendOf(Man, He)) ? P.CreatedFriend : 0;
	Points += (P.bHisOwnFriends ? IsFoeOf(He, Man) : IsFoeOf(Man, He)) ? P.CreatedFoe : 0;
	Points += !IsRanked(He) ? P.Unranked : 0;
	const bool bStable = Man != He && AreInOneStable(Man, He);
	const bool bPartner = PartnerOf(Man) == He;
	Points += bStable ? P.SameStable : 0;
	Points += bPartner ? P.Partner : 0;
	if ((bStable && P.bNotHisStable) || (bPartner && P.bNotHisPartner))
	{
		Points = 0;
	}
	if (bInverse)
	{
		Points = 100 - Points;
	}
	if (P.bOnlyNearHim && !bAnywhere)
	{
		const int32 Class = ClassOf(Man);
		const int32 Above = Data.Classes.IsValidIndex(Class) ? Data.Classes[Class].Above : FSD2SeasonClass().Above;
		const int32 Below = Data.Classes.IsValidIndex(Class) ? Data.Classes[Class].Below : FSD2SeasonClass().Below;
		const int32 Apart = PlaceInPool(He) - PlaceInPool(Man);
		if (Apart <= -Above || Apart >= Below)
		{
			Points = 0;
		}
	}
	return (P.bOnlyRanked && !IsRanked(He)) || Man == He ? 0 : Points;
}

int32 FSD2SeasonRules::DrawByPoints(TConstArrayView<int32> Points)
{
	TArray<int32, TInlineAllocator<160>> Can;
	for (int32 i = 0; i < Points.Num(); ++i)
	{
		if (Points[i] > 0)
		{
			Can.Add(i);
		}
	}
	if (Can.Num() <= 1)
	{
		return Can.Num() == 1 ? Can[0] : Nobody;
	}
	if (Can.Num() < Data.Draws.FewEnough)
	{
		return Can[Rng.Next() % Can.Num()];
	}
	for (int32 i = 0; i < Data.Draws.Tries; ++i)
	{
		const int32 One = (Rng.Rand() + 50) % Points.Num();
		if (100 - Rng.Next() % 100 < Points[One])
		{
			return One;
		}
	}
	return Nobody;
}

int32 FSD2SeasonRules::DrawHelper(TConstArrayView<int32> Points)
{
	TArray<int32, TInlineAllocator<160>> Can;
	for (int32 i = 0; i < Points.Num(); ++i)
	{
		if (Points[i] > 0)
		{
			Can.Add(i);
		}
	}
	if (Can.Num() <= 1)
	{
		return Can.Num() == 1 ? Can[0] : Nobody;
	}
	if (Can.Num() < Data.Draws.FewHelpersEnough)
	{
		return Can[Rng.Next() % Can.Num()];
	}
	for (int32 i = 0; i < Data.Draws.Tries; ++i)
	{
		const int32 One = Rng.Rand() % Points.Num();
		const int32 Luck = Rng.Next();
		if ((Luck + Rng.Rand()) % 100 < Points[One])
		{
			return One;
		}
	}
	return Nobody;
}

int32 FSD2SeasonRules::PickHelper(int32 Man, TConstArrayView<int32> Busy)
{
	if (Man < 0 || Man == EmptyPlace)
	{
		return Nobody;
	}
	TArray<int32, TInlineAllocator<160>> Points;
	for (const FMan& M : Men)
	{
		const bool bCan = !M.bNever && IsUnlocked(M.Number) && !GivesWayToFoley(M.Number) && !Busy.Contains(M.Number);
		Points.Add(bCan ? PointsOf(Data.Friend, Man, M.Number, false, true) : 0);
	}
	if (!Points.ContainsByPredicate([](int32 P) { return P > 0; }))
	{
		return NoSuchPerson;
	}
	return NumberOf(DrawHelper(Points));
}

int32 FSD2SeasonRules::PickRival(int32 Man)
{
	TArray<int32, TInlineAllocator<160>> Points;
	for (const FMan& M : Men)
	{
		const bool bCan = Man >= 0 && Man != EmptyPlace && !M.bNever && IsUnlocked(M.Number) && !GivesWayToFoley(M.Number);
		Points.Add(bCan ? PointsOf(Data.Enemy, Man, M.Number, false, false) : 0);
	}
	if (!Points.ContainsByPredicate([](int32 P) { return P > 0; }))
	{
		return NoSuchPerson;
	}
	return NumberOf(DrawByPoints(Points));
}

int32 FSD2SeasonRules::HelperOf(int32 Man)
{
	for (int32 i = 0; i < Data.Draws.PersonTries; ++i)
	{
		const int32 He = PickHelper(Man);
		if (IsThere(He))
		{
			return He;
		}
		if (He == NoSuchPerson)
		{
			return Nobody;                                                 // (nobody has any points: the next try would not find him either)
		}
	}
	PickHelper(Man);                                                       // (SD2 tries once more and forgets what it has found)
	return Nobody;
}

int32 FSD2SeasonRules::RivalOf(int32 Man)
{
	for (int32 i = 0; i < Data.Draws.PersonTries; ++i)
	{
		const int32 He = PickRival(Man);
		if (IsThere(He))
		{
			return He;
		}
		if (He == NoSuchPerson)
		{
			return Nobody;
		}
	}
	PickRival(Man);
	return Nobody;
}

// ---------------------------------------------------------------------------------------------- the roles

bool FSD2SeasonRules::CanBe(ESD2SeasonRole Role, int32 Man) const
{
	if (Man < 0 || Man == EmptyPlace)
	{
		return false;
	}
	if (Role < ESD2SeasonRole::Star)
	{
		for (int32 r = 0; r < int32(ESD2SeasonRole::Star); ++r)
		{
			if (r != int32(Role) && State.Roles[r] == Man)
			{
				return false;
			}
		}
		return true;
	}
	if (IndexOf(Man) == INDEX_NONE || !IsUnlocked(Man) || NeverWrestles(Man))
	{
		return false;
	}
	for (int32 r = 0; r < FSD2SeasonState::NumRoles; ++r)
	{
		if (r != int32(Role) && State.Roles[r] == Man)
		{
			return false;
		}
	}
	return true;
}

void FSD2SeasonRules::DealRole(ESD2SeasonRole Role)
{
	switch (Role)
	{
	case ESD2SeasonRole::Hero:			DealHero();			break;
	case ESD2SeasonRole::Rival:			DealRival();		break;
	case ESD2SeasonRole::Boss:			DealBoss();			break;
	case ESD2SeasonRole::Contender:		DealContender();	break;
	case ESD2SeasonRole::Star:			DealStar();			break;
	case ESD2SeasonRole::Lady:			DealLady();			break;
	case ESD2SeasonRole::Other:			DealOther();		break;
	case ESD2SeasonRole::OthersRival:	DealOthersRival();	break;
	}
}

void FSD2SeasonRules::DealGuests()
{
	for (int32 r = int32(ESD2SeasonRole::Star); r < FSD2SeasonState::NumRoles; ++r)
	{
		State.Roles[r] = Nobody;
	}
	DealStar();
	DealLady();
	DealOther();
	DealOthersRival();
}

void FSD2SeasonRules::DealMissingRoles()
{
	for (const ESD2SeasonRole Role : { ESD2SeasonRole::Hero, ESD2SeasonRole::Rival })
	{
		if (State.Role(Role) < 0)
		{
			DealRole(Role);
		}
	}
}

/** one of the best who are ranked */
void FSD2SeasonRules::DealHero()
{
	TArray<int32, TInlineAllocator<16>> Can;
	for (const FSD2SeasonStanding& S : State.Pool)
	{
		if (Can.Num() < Data.Draws.Heroes && S.Man != State.Role(ESD2SeasonRole::Rival) && S.Man != State.Role(ESD2SeasonRole::Boss)
			&& S.Man != State.Role(ESD2SeasonRole::Contender) && !NeverWrestles(S.Man) && IsUnlocked(S.Man) && IsThere(S.Man) && IsRanked(S.Man))
		{
			Can.Add(S.Man);
		}
	}
	const int32 Luck = Rng.Next();
	const int32 One = (Luck + Rng.Rand()) % Data.Draws.Heroes;
	State.Role(ESD2SeasonRole::Hero) = Can.IsValidIndex(One) ? Can[One] : Nobody;
}

void FSD2SeasonRules::DealRival()
{
	int32 Man = PickRival(State.Role(ESD2SeasonRole::Hero));
	if (!IsThere(Man))
	{
		do
		{
			Man = Rng.Next() % Data.Draws.Spares;
		}
		while (!IsUnlocked(Man) || !CanBe(ESD2SeasonRole::Rival, Man));
	}
	State.Role(ESD2SeasonRole::Rival) = Man;
}

void FSD2SeasonRules::DealBoss()
{
	for (int32 i = 0; ; ++i)
	{
		int32 Man;
		do
		{
			Man = NumberOf(OneOf(Data.Bosses));
		}
		while (!IsUnlocked(Man));
		// at first one who is in no ranking
		if (CanBe(ESD2SeasonRole::Boss, Man) && !NeverWrestles(Man) && (i >= Data.Draws.PersonTries || !IsRanked(Man)))
		{
			State.Role(ESD2SeasonRole::Boss) = Man;
			return;
		}
	}
}

/** somebody of the hero's own ranking */
void FSD2SeasonRules::DealContender()
{
	const int32 Hero = State.Role(ESD2SeasonRole::Hero);
	for (int32 i = 0; i < Data.Draws.ContenderTries; ++i)
	{
		const int32 Man = PickRival(Hero);
		if (CanBe(ESD2SeasonRole::Contender, Man) && Rankings.AreInOneTable(Hero, Man))
		{
			State.Role(ESD2SeasonRole::Contender) = Man;
			return;
		}
	}
	PickRival(Hero);
	int32 Man;
	do
	{
		Man = Rng.Next() % Data.Draws.Spares;
	}
	while (!IsUnlocked(Man) || !CanBe(ESD2SeasonRole::Contender, Man));
	State.Role(ESD2SeasonRole::Contender) = Man;
}

void FSD2SeasonRules::DealStar()
{
	int32 Man = NumberOf(OneOf(Data.Stars));
	// (Mick Foley is no guest while he wrestles under another of his names)
	if (!IsUnlocked(Man) || (USD2GameData::IsEverythingUnlocked() && GivesWayToFoley(Man)))
	{
		Man = NumberOf(OneOf(Data.StarsInstead));
	}
	State.Role(ESD2SeasonRole::Star) = Man;
}

void FSD2SeasonRules::DealLady()
{
	int32 Man = Nobody;
	for (int32 i = 0; i <= Data.Draws.GuestTries && !CanBe(ESD2SeasonRole::Lady, Man); ++i)
	{
		const int32 One = Rng.Next() % (Data.Ladies.Num() + NumCreated);
		const int32 Woman = FirstCreated + One - Data.Ladies.Num();
		Man = One < Data.Ladies.Num() ? NumberOf(Data.Ladies[One]) : IsThere(Woman) && IsFemale(Woman) ? Woman : Nobody;
	}
	State.Role(ESD2SeasonRole::Lady) = CanBe(ESD2SeasonRole::Lady, Man) ? Man : Nobody;
}

void FSD2SeasonRules::DealOther()
{
	TArray<int32, TInlineAllocator<32>> Can;
	for (const FSD2SeasonStanding& S : State.Pool)
	{
		if (Can.Num() < Data.Draws.Others && IsUnlocked(S.Man) && IsThere(S.Man) && CanBe(ESD2SeasonRole::Other, S.Man) && IsRanked(S.Man))
		{
			Can.Add(S.Man);
		}
	}
	if (Can.Num() > 1)
	{
		const int32 Luck = Rng.Next();
		State.Role(ESD2SeasonRole::Other) = Can[(Luck + Rng.Rand()) % Can.Num()];
	}
}

void FSD2SeasonRules::DealOthersRival()
{
	int32 Man = Nobody;
	for (int32 i = 0; i <= Data.Draws.GuestTries && !CanBe(ESD2SeasonRole::OthersRival, Man); ++i)
	{
		Man = PickRival(State.Role(ESD2SeasonRole::Other));
		if (!IsThere(Man))
		{
			Man = Nobody;
			if (i > Data.Draws.RivalTries)
			{
				const int32 Anybody = NumberOf(Rng.Next() % NumMen());
				Man = IsThere(Anybody) && IsRanked(Anybody) ? Anybody : Nobody;
			}
		}
	}
	State.Role(ESD2SeasonRole::OthersRival) = CanBe(ESD2SeasonRole::OthersRival, Man) ? Man : Nobody;
}

void FSD2SeasonRules::SetRole(ESD2SeasonRole Role, int32 Man)
{
	constexpr int32 FirstGuest = int32(ESD2SeasonRole::Star);
	if (Man < 0 || Man == EmptyPlace)
	{
		return;
	}
	State.Role(Role) = Man;
	if (Role < ESD2SeasonRole::Star)
	{
		for (int32 r = 0; r < FirstGuest; ++r)
		{
			State.Roles[r] = HimselfOf(State.Roles[r]);
			if (State.Roles[r] == Man && r != int32(Role))
			{
				DealRole(ESD2SeasonRole(r));
			}
		}
		if (State.Role(ESD2SeasonRole::Hero) == State.Role(ESD2SeasonRole::Rival))
		{
			DealRival();
		}
		if (State.Role(ESD2SeasonRole::Hero) == State.Role(ESD2SeasonRole::Boss))
		{
			DealBoss();
		}
	}
	else
	{
		for (int32 r = 0; r < FirstGuest; ++r)
		{
			if (State.Roles[r] == Man)
			{
				DealRole(ESD2SeasonRole(r));
			}
		}
	}
	// if one of the guests is the same man, SD2 deals the role before his again (and none at all for the first of them)
	for (int32 Twice = 0; Twice < (Role < ESD2SeasonRole::Star ? 1 : 2); ++Twice)
	{
		for (int32 r = FirstGuest; r < FSD2SeasonState::NumRoles; ++r)
		{
			if (State.Roles[r] == Man && r != int32(Role) && r > FirstGuest)
			{
				DealRole(ESD2SeasonRole(r - 1));
			}
		}
	}
}

// ---------------------------------------------------------------------------------------------- who is meant

int32 FSD2SeasonRules::WhoIs(const FSD2SeasonPerson& P, int32 Place)
{
	auto OrNoSuch = [](int32 Man) { return Man < 0 ? NoSuchPerson : Man; };
	auto OfOtherSex = [this](int32 Man)
	{
		const int32 Partner = PartnerOf(Man);
		return Partner >= 0 && SexOf(Partner) != SexOf(Man) ? Partner : NoSuchPerson;
	};
	const FSD2CardMatch* Match = Card.Now();
	const int32 Of = Scene.People[FMath::Clamp(P.Number, 0, FSD2SeasonScene::NumPeople - 1)];
	const int32 InRole = State.Role(P.Role);
	const int32 Title = NumberOf(P.Title);
	switch (P.Kind)
	{
	case ESD2SeasonPerson::Nobody:					return Nobody;
	case ESD2SeasonPerson::Wrestler:				return OrNoSuch(NumberOf(P.Wrestler));
	case ESD2SeasonPerson::Created:					return FirstCreated + P.Number;
	case ESD2SeasonPerson::Cast:					return At(Scene.People[Place]);
	case ESD2SeasonPerson::OfScene:					return At(Of);
	case ESD2SeasonPerson::OfScenePartner:			return OrNoSuch(PartnerOf(Of));
	case ESD2SeasonPerson::OfSceneHelper:			return OrNoSuch(HelperOf(Of));
	case ESD2SeasonPerson::OfSceneRival:			return OrNoSuch(RivalOf(Of));
	case ESD2SeasonPerson::OfScenePartnerOfOtherSex: return OfOtherSex(Of);
	case ESD2SeasonPerson::OfSceneRivalNobodyPlays:
		for (int32 i = 0; i < Data.Draws.FreeRivalTries; ++i)
		{
			const int32 Draws = Rng.TableDraws;
			const int32 Rival = RivalOf(Of);
			if (Rival >= 0 && !State.IsPlayers(Rival))
			{
				return Rival;
			}
			if (Rng.TableDraws == Draws)
			{
				break;                                                     // (there is only one, or none: SD2 goes on asking, and can take minutes)
			}
		}
		return NoSuchPerson;
	case ESD2SeasonPerson::Role:					return At(InRole);
	case ESD2SeasonPerson::RolePartner:				return OrNoSuch(PartnerOf(InRole));
	case ESD2SeasonPerson::RoleHelper:				return OrNoSuch(HelperOf(InRole));
	case ESD2SeasonPerson::RoleRival:				return OrNoSuch(RivalOf(InRole));
	case ESD2SeasonPerson::RolePartnerOfOtherSex:	return OfOtherSex(InRole);
	case ESD2SeasonPerson::OfMatch:					return Match ? At(Match->Men[P.Number].Man) : EmptyPlace;
	case ESD2SeasonPerson::Winner:					Load(Card.Match); return Card.Winner;
	case ESD2SeasonPerson::Loser:					Load(Card.Match); return Card.Loser;
	case ESD2SeasonPerson::WinnerOfMatch:			Load(P.Number); return Card.Winner;
	case ESD2SeasonPerson::LoserOfMatch:			Load(P.Number); return Card.Loser;
	case ESD2SeasonPerson::WinnerOfEventMatch:
	case ESD2SeasonPerson::LoserOfEventMatch:
	{
		const USD2SeasonEventData* Event = GetEvent();
		if (!Event || !Event->Matches.IsValidIndex(P.Number) || Event->Matches[P.Number].Match < 0)
		{
			return NoSuchPerson;
		}
		Load(Event->Matches[P.Number].Match);
		return P.Kind == ESD2SeasonPerson::WinnerOfEventMatch ? Card.Winner : Card.Loser;
	}
	case ESD2SeasonPerson::HelperOfBooked:			return OrNoSuch(HelperOf(Card.Matches[Card.Booking].Men[P.Number].Man));
	case ESD2SeasonPerson::RivalOfBooked:			return OrNoSuch(RivalOf(Card.Matches[Card.Booking].Men[P.Number].Man));
	case ESD2SeasonPerson::Champion:				return OrNoSuch(Rankings.ManAt(Title, 0));
	case ESD2SeasonPerson::FirstContender:			return OrNoSuch(Rankings.ManAt(Title, 1));
	case ESD2SeasonPerson::TagChampion:
		return Rankings.TagTeams.Num() == 0 ? NoSuchPerson : OrNoSuch(P.Number == 0 ? Rankings.TagTeams[0].First : Rankings.TagTeams[0].Second);
	case ESD2SeasonPerson::AnyChampion:
		return OrNoSuch(Rankings.ManAt(Rng.Next() % (Rankings.Tables.Num() - 1) + 1, 0));
	case ESD2SeasonPerson::ChampionOverHim:
	case ESD2SeasonPerson::ContenderBehindHim:
	{
		// (of somebody who is not ranked: the first ones of those who are not)
		int32 His = 0;
		Rankings.FirstRank(Scene.People[0], His);
		const int32 Man = Rankings.ManAt(His, P.Kind == ESD2SeasonPerson::ChampionOverHim ? 0 : 1);
		return Man == Scene.People[0] ? NoSuchPerson : OrNoSuch(Man);
	}
	case ESD2SeasonPerson::ChampionOrBoss:
		return (Rng.Next() & 1) != 0 ? OrNoSuch(Rankings.ManAt(Title, 0)) : NumberOf(OneOf(Data.Bosses));
	case ESD2SeasonPerson::AnyPlayers:
	case ESD2SeasonPerson::AnyRankedPlayers:
	{
		const bool bRanked = P.Kind == ESD2SeasonPerson::AnyRankedPlayers;
		const int32 First = Rng.Next() % FSD2SeasonState::MaxPlayers + 1;
		for (int32 i = 0; i < FSD2SeasonState::MaxPlayers; ++i)
		{
			const int32 Man = State.Players[(First + i) % FSD2SeasonState::MaxPlayers];
			if (Man >= 0 && (!bRanked || IsRanked(Man)))
			{
				return Man;
			}
		}
		return bRanked ? Nobody : NoSuchPerson;
	}
	case ESD2SeasonPerson::AnyGuestPlayers:
	{
		constexpr int32 FirstGuest = int32(ESD2SeasonRole::Star);
		constexpr int32 NumGuests = FSD2SeasonState::NumRoles - FirstGuest;
		const int32 First = Rng.Next() % NumGuests + 1;
		for (int32 i = 0; i < NumGuests; ++i)
		{
			const int32 Man = State.Roles[FirstGuest + (First + i) % NumGuests];
			if (State.IsPlayers(Man) && IsRanked(Man))
			{
				return Man;
			}
		}
		return Nobody;
	}
	case ESD2SeasonPerson::AnyRanked:
	{
		TArray<int32, TInlineAllocator<80>> Can;
		for (int32 i = 0; i < FMath::Min(Data.Draws.RankedPlaces, State.Pool.Num()); ++i)
		{
			const int32 Man = State.Pool[i].Man;
			if (!NeverWrestles(Man) && IsUnlocked(Man) && IsRanked(Man))
			{
				Can.Add(Man);
			}
		}
		return Can.Num() < Data.Draws.LastRanked ? Nobody : Can[Can.Num() - Data.Draws.LastRanked + Rng.Next() % Data.Draws.LastRanked];
	}
	case ESD2SeasonPerson::AnyBoss:					return NumberOf(OneOf(Data.Bosses));
	case ESD2SeasonPerson::AnyStar:					return NumberOf(OneOf(Data.Stars));
	case ESD2SeasonPerson::AnyWoman:
		while (Data.Women.Num() > 0)
		{
			const int32 One = Rng.Next() % (Data.Women.Num() + NumCreated);
			const int32 Woman = FirstCreated + One - Data.Women.Num();
			if (One < Data.Women.Num())
			{
				return NumberOf(Data.Women[One]);
			}
			if (IsFemale(Woman) && State.Created.Contains(Woman - FirstCreated))
			{
				return Woman;
			}
		}
		return NoSuchPerson;
	case ESD2SeasonPerson::KingOfTheRing:			return At(State.KingOfTheRing);
	case ESD2SeasonPerson::RumbleWinner:			return At(State.RumbleWinner);
	case ESD2SeasonPerson::Foley:					return Foley();
	}
	return NoSuchPerson;
}
