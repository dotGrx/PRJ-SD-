// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Season/SD2SeasonRules.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Match/SD2Rankings.h"
#include "SD2/Teams/SD2Teams.h"

void FSD2SeasonRules::Begin()
{
	State.bBegun = true;
	State.Year = 1;
	State.Show = 0;
	State.Month = Data.Calendar.Num() > 0 ? Data.Calendar[0].Month : 1;
	State.Event = 0;
	State.Reason = FSD2SeasonCondition();
	State.Answer = 0;
	State.Story = 0;
	State.KingOfTheRing = NumberOf(Data.FirstKing);
	State.RumbleWinner = NumberOf(Data.FirstRumbleWinner);
	MakePool();
	// (whoever had a role in the season before still has it while the others are dealt)
	DealHero();
	DealRival();
	DealBoss();
	DealContender();
	DealGuests();
}

void FSD2SeasonRules::MakePool()
{
	State.Pool.Reset();
	for (const FSD2SeasonWrestler& W : Data.Wrestlers)
	{
		State.Pool.AddDefaulted_GetRef().Man = W.Created >= 0 ? FirstCreated + W.Created : W.Wrestler.IsNull() ? NobodysNumber : NumberOf(W.Wrestler);
	}
	NameFoley();
}

void FSD2SeasonRules::Enter(TConstArrayView<int32> Players, TConstArrayView<int32> CreatedMen)
{
	State.Created = CreatedMen;
	for (int32 i = 0; i < FSD2SeasonState::MaxPlayers; ++i)
	{
		State.Players[i] = Players.IsValidIndex(i) ? Players[i] : Nobody;
	}
	NameFoley();
}

void FSD2SeasonRules::LeaveMenu()
{
	for (const FSD2SeasonExtra& E : Data.Extras)
	{
		if (E.InYear > 0 && State.Year >= E.InYear)
		{
			Unlocks.Extras.AddUnique(E.Name);
		}
	}
}

// ---------------------------------------------------------------------------------------------- when something happens

bool FSD2SeasonRules::Holds(const FSD2SeasonCondition& C, int32 Random)
{
	if ((C.Story != 0 && C.Story != State.Story) || State.Year < C.FromYear || (Random >= C.Chance && State.Year != C.SureInYear))
	{
		return false;
	}
	const int32 Man = State.Role(C.Role);
	int32 Title = 0;
	switch (C.Kind)
	{
	case ESD2SeasonCondition::Always:				return true;
	case ESD2SeasonCondition::Never:				return false;
	case ESD2SeasonCondition::Answer:				return State.Answer == C.Number;
	case ESD2SeasonCondition::RoleWon:				return WonOrLost(Man) > 0;
	case ESD2SeasonCondition::RoleLost:				return WonOrLost(Man) < 0;
	case ESD2SeasonCondition::RoleNotWon:			return WonOrLost(Man) <= 0;
	case ESD2SeasonCondition::RoleNotLost:			return WonOrLost(Man) >= 0;
	case ESD2SeasonCondition::RoleIsChampion:		return Rankings.FirstRank(Man, Title) == 0;
	case ESD2SeasonCondition::RoleIsFirstContender:	return Rankings.FirstRank(Man, Title) == 1;
	case ESD2SeasonCondition::RoleIsAmongTheFirst:	return Rankings.FirstRank(Man, Title) < C.Number;
	case ESD2SeasonCondition::RoleHasOpponents:
		Rankings.FirstRank(Man, Title);
		return Rankings.NumRanked(Title) > C.Number || State.IsPlayers(Rankings.ManAt(NumberOf(C.Title), 0))
			|| State.IsPlayers(Rankings.ManAt(NumberOf(C.Title), 1));
	case ESD2SeasonCondition::RoleHasPartnerOfOtherSex:
	{
		const int32 Partner = PartnerOf(Man);
		return Partner >= 0 && SexOf(Partner) != SexOf(Man);
	}
	case ESD2SeasonCondition::RoleIsAPlayers:		return State.IsPlayers(Man);
	case ESD2SeasonCondition::RoleIsNoPlayers:		return !State.IsPlayers(Man);
	case ESD2SeasonCondition::Month:				return State.Month == C.Number;
	case ESD2SeasonCondition::Year:					return State.Year == C.Number;
	case ESD2SeasonCondition::Show:					return State.Show == C.Number;
	case ESD2SeasonCondition::PlayersTakePart:		return State.PlayersTakePart();
	case ESD2SeasonCondition::NoPlayersTakePart:	return !State.PlayersTakePart();
	case ESD2SeasonCondition::PlayersAreRanked:
		return State.Players.ContainsByPredicate([this](int32 P) { return P >= 0 && IsRanked(P); });
	case ESD2SeasonCondition::RankingHas:			return Rankings.NumRanked(NumberOf(C.Title)) >= C.Number;
	case ESD2SeasonCondition::ManWon:
	{
		const FSD2CardMatch* Match = Card.Now();
		Load(Card.Match);
		return Match && Card.Winner == At(Match->Men[C.Number].Man);
	}
	case ESD2SeasonCondition::FirstTeamWon:
	case ESD2SeasonCondition::FirstTeamNotWon:
	case ESD2SeasonCondition::FirstTeamWonTitle:
	case ESD2SeasonCondition::FirstTeamNotWonTitle:
	{
		const FSD2CardMatch* Match = Card.Now();
		const FSD2SeasonMatchKind* Kind = Match ? KindOf(*Match) : nullptr;
		const bool bTitle = C.Kind == ESD2SeasonCondition::FirstTeamWonTitle || C.Kind == ESD2SeasonCondition::FirstTeamNotWonTitle;
		if (!Kind || !Kind->bTeams || (bTitle && Match->Title == 0))
		{
			return false;
		}
		Load(Card.Match);
		if (Match->Men[0].Result == ESD2CardResult::Draw && !SD2::HasOriginalFaults())
		{
			return false;                                                  // S6: nobody has won
		}
		const bool bWon = Card.Winner == At(Match->Men[0].Man) || Card.Winner == At(Match->Men[1].Man);
		return bWon == (C.Kind == ESD2SeasonCondition::FirstTeamWon || C.Kind == ESD2SeasonCondition::FirstTeamWonTitle);
	}
	case ESD2SeasonCondition::WrestlerIsLocked:		return !Unlocks.Wrestlers.Contains(NumberOf(C.Wrestler));
	case ESD2SeasonCondition::ExtraIsLocked:		return !Unlocks.Has(C.Extra);
	}
	return false;
}

// ---------------------------------------------------------------------------------------------- what a scene or a match changes

void FSD2SeasonRules::Run(const FSD2SeasonCommand& C)
{
	if (C.Chance < 256 && Rng.Next() >= C.Chance)
	{
		return;
	}
	const int32 Hero = At(State.Role(ESD2SeasonRole::Hero));
	FSD2CardMatch* Match = Card.Now();
	switch (C.Kind)
	{
	case ESD2SeasonCommand::None:					break;
	case ESD2SeasonCommand::SetRole:				SetRole(C.Role, WhoIs(C.Person));	break;
	case ESD2SeasonCommand::DealRole:				DealRole(C.Role);					break;
	case ESD2SeasonCommand::DealRoleIfHeroWon:
		if (Card.Winner == Hero)
		{
			DealRole(C.Role);
		}
		break;
	case ESD2SeasonCommand::DealRoleIfHeroNotWon:
		if (Card.Winner != Hero)
		{
			DealRole(C.Role);
		}
		break;
	case ESD2SeasonCommand::SetStory:				State.Story = C.Number;				break;
	case ESD2SeasonCommand::BookMatch:				BookMatch(C.Number);				break;
	case ESD2SeasonCommand::UnlockWrestler:			Unlock(NumberOf(C.Wrestler));		break;
	case ESD2SeasonCommand::UnlockExtra:			Unlocks.Extras.AddUnique(C.Extra);	break;
	case ESD2SeasonCommand::UnlockEverything:
		for (const TSoftObjectPtr<USD2WrestlerData>& W : Data.LockedWrestlers)
		{
			Unlocks.Wrestlers.AddUnique(NumberOf(W));
			if (!USD2GameData::IsEverythingUnlocked())
			{
				Rankings.Add(NumberOf(W));
			}
		}
		LearnTeams();
		Unlocks.Extras.Reset();
		for (const FSD2SeasonExtra& E : Data.Extras)
		{
			if (E.bInEverything)
			{
				Unlocks.Extras.Add(E.Name);
			}
		}
		break;
	case ESD2SeasonCommand::JoinMatch:
		if (Match)
		{
			constexpr int32 ThirdPlace = 2;
			FSD2CardMan& Third = Match->Men[ThirdPlace];
			Third.Man = WhoIs(C.Person);
			Third.Role = ESD2MatchRole::ComesLater;
			Third.StartStock = C.Number;
			Third.MaxStock = Data.MaxSpecials;
			SetPlayers(*Match);
		}
		break;
	case ESD2SeasonCommand::GiveSpecial:
		if (Match)
		{
			const int32 Man = WhoIs(C.Person);
			for (const FSD2CardMan& M : Match->Men)
			{
				if (At(M.Man) == Man)
				{
					Match->Men[0].StartStock = C.Number;
				}
			}
		}
		break;
	case ESD2SeasonCommand::Weaken:                                        // S7
		if (Match && !SD2::HasOriginalFaults())
		{
			const int32 Man = WhoIs(C.Person);
			for (FSD2CardMan& M : Match->Men)
			{
				M.Hurt += Man >= 0 && At(M.Man) == Man ? C.Number : 0;
			}
		}
		break;
	case ESD2SeasonCommand::SetWinner:
		Card.Result = ESD2MatchResult::Pinfall;
		Card.WinnersPlace = C.Number;
		break;
	case ESD2SeasonCommand::SwapWinner:				SwapWinner(C.Number);				break;
	case ESD2SeasonCommand::Praise:					MoveInPool(WhoIs(C.Person), C.Number);	break;
	}
}

void FSD2SeasonRules::Unlock(int32 Man)
{
	Unlocks.Wrestlers.AddUnique(Man);
	if (USD2GameData::IsEverythingUnlocked())
	{
		return;                                                            // (he has been there all the time)
	}
	LearnTeams();
	// the hero and his rival step back if he is the same man under another name
	for (const FSD2SeasonSamePerson& F : Data.Foley)
	{
		if (NumberOf(F.Wrestler) == Man)
		{
			for (const ESD2SeasonRole Role : { ESD2SeasonRole::Hero, ESD2SeasonRole::Rival })
			{
				const int32 InRole = State.Role(Role);
				if (F.Replaces.ContainsByPredicate([InRole](const TSoftObjectPtr<USD2WrestlerData>& W) { return NumberOf(W) == InRole; }))
				{
					DealRole(Role);
				}
			}
		}
	}
	Rankings.Add(Man);
}

// ---------------------------------------------------------------------------------------------- the scenes

const FSD2SeasonSceneRow* FSD2SeasonRules::GetScene() const
{
	const UDataTable* Scenes = Data.Scenes.LoadSynchronous();
	return Scenes && !Scene.Scene.IsNone() ? Scenes->FindRow<FSD2SeasonSceneRow>(Scene.Scene, TEXT("season"), false) : nullptr;
}

const FSD2StagingRow* FSD2SeasonRules::GetStaging() const
{
	const FSD2SeasonSceneRow* Row = GetScene();
	const UDataTable* Stagings = Row ? Data.Stagings.LoadSynchronous() : nullptr;
	return Stagings ? Stagings->FindRow<FSD2StagingRow>(Row->Staging, TEXT("season"), false) : nullptr;
}

bool FSD2SeasonRules::IsTwice(TConstArrayView<int32> Who, int32 Place)
{
	for (int32 i = 0; i < Who.Num(); ++i)
	{
		if (i != Place && Who[i] >= 0 && Who[i] != EmptyPlace && Who[i] == Who[Place])
		{
			return true;
		}
	}
	return false;
}

bool FSD2SeasonRules::FillFromEvent(const FSD2SeasonEventScene& Row, TArrayView<int32> Sent)
{
	for (int32& S : Sent)
	{
		S = Nobody;
	}
	for (int32 i = 0; i < Sent.Num(); ++i)
	{
		const bool bSends = Row.People.IsValidIndex(i) && Row.People[i].Kind != ESD2SeasonPerson::Nobody;
		int32 Tries = 0;
		do
		{
			Sent[i] = bSends ? WhoIs(Row.People[i]) : Nobody;
			if (Sent[i] == NoSuchPerson)
			{
				return false;
			}
			Scene.People[i] = bSends ? Sent[i] : StandIn;
			// (the last try is in vain, whoever it brings)
			if (++Tries > Data.Draws.PersonTries)
			{
				return false;
			}
		}
		while (IsTwice(Sent, i));
	}
	return true;
}

bool FSD2SeasonRules::FillFromStaging(const FSD2StagingRow& Row, TArrayView<int32> Sent)
{
	for (int32 i = 0; i < Sent.Num(); ++i)
	{
		if (Sent[i] == Nobody && Row.People.IsValidIndex(i) && Row.People[i].Kind != ESD2SeasonPerson::Nobody)
		{
			int32 Tries = 0;
			do
			{
				const int32 Man = WhoIs(Row.People[i], i);
				if (Man == NoSuchPerson)
				{
					return false;
				}
				Sent[i] = Man;
				if (++Tries > Data.Draws.PersonTries)
				{
					return false;
				}
			}
			while (IsTwice(Sent, i));
			Scene.People[i] = Sent[i];
		}
	}
	return true;
}

bool FSD2SeasonRules::Fits(const FSD2SceneFit& Fit, int32 Man) const
{
	if (Man < 0 || Man == EmptyPlace)
	{
		return true;
	}
	switch (Fit.Kind)
	{
	case ESD2SceneFit::Anybody:		return true;
	case ESD2SceneFit::Man:			return SexOf(Man) == 0;
	case ESD2SceneFit::Woman:		return SexOf(Man) != 0;
	case ESD2SceneFit::Himself:		return NumberOf(Fit.Wrestler) == Man || NumberOf(Fit.Wrestler) == HimselfOf(Man);
	}
	return false;
}

bool FSD2SeasonRules::FindScene(ESD2SeasonMoment Moment, int32 Match)
{
	DealMissingRoles();
	const USD2SeasonEventData* Event = GetEvent();
	const FSD2ShowKind* Show = GetShow();
	const FSD2SeasonEventScene* Found = nullptr;
	for (int32 i = 0; Event && i < Event->Scenes.Num() && !Found; ++i)
	{
		const FSD2SeasonEventScene& S = Event->Scenes[i];
		Found = S.IsAt(Moment, Match) && Holds(S.Condition, Rng.Next()) ? &S : nullptr;
	}
	const UDataTable* Sets = Data.SceneSets.LoadSynchronous();
	const UDataTable* Scenes = Data.Scenes.LoadSynchronous();
	const UDataTable* Stagings = Data.Stagings.LoadSynchronous();
	const FSD2SeasonSceneSetRow* Set = Found && Sets ? Sets->FindRow<FSD2SeasonSceneSetRow>(Found->Scenes, TEXT("season"), false) : nullptr;
	if (!Set || Set->Scenes.Num() == 0 || !Scenes || !Stagings || !Show)
	{
		return false;
	}

	// what every try has drawn, from the first one on
	TArray<FName, TInlineAllocator<24>> Drawn;
	Drawn.SetNum(Data.Draws.SceneTries + 1);
	for (int32 Try = 1; Try <= Data.Draws.SceneTries; ++Try)
	{
		int32 Sent[FSD2SeasonScene::NumPeople];
		if (!FillFromEvent(*Found, Sent))
		{
			continue;
		}
		// not what an earlier try had. (SD2 forgets to look at the one right before)
		FName Name;
		for (int32 i = 0; i < Data.Draws.OtherSceneTries && Name.IsNone(); ++i)
		{
			const FName One = OneOf(Set->Scenes);
			Name = MakeArrayView(Drawn.GetData(), Try - 1).Contains(One) ? FName() : One;
		}
		Drawn[Try] = Name;
		// (SD2's sets name some scenes that do not exist)
		const FSD2SeasonSceneRow* Row = Name.IsNone() ? nullptr : Scenes->FindRow<FSD2SeasonSceneRow>(Name, TEXT("season"), false);
		const FSD2StagingRow* Staging = Row ? Stagings->FindRow<FSD2StagingRow>(Row->Staging, TEXT("season"), false) : nullptr;
		if (!Staging || (Row->Shows == ESD2SceneShows::Weekly && !Show->IsWeekly()) || (Row->Shows == ESD2SceneShows::PayPerView && Show->IsWeekly())
			|| ((Row->Shows == ESD2SceneShows::Raw || Row->Shows == ESD2SceneShows::SmackDown) && Row->Shows != Show->Kind))
		{
			continue;
		}
		Scene.bSecondCamera = (Rng.Next() & 1) != 0;
		if (!FillFromStaging(*Staging, Sent))
		{
			continue;
		}
		bool bFits = true;
		for (int32 i = 0; i < FSD2SeasonScene::NumPeople; ++i)
		{
			bFits &= Sent[i] != Nobody || !(Row->Needs >> i & 1) || SD2::HasOriginalFaults();       // S5
			bFits &= !Staging->Fits.IsValidIndex(i) || Fits(Staging->Fits[i], Scene.People[i]);
		}
		if (bFits)
		{
			Scene.Scene = Name;
			return true;
		}
	}
	return false;
}

void FSD2SeasonRules::RunScene()
{
	if (const FSD2SeasonSceneRow* Row = GetScene())
	{
		for (const FSD2SeasonCommand& C : Row->After)
		{
			Run(C);
		}
	}
	Scene.Scene = NAME_None;
}

// ---------------------------------------------------------------------------------------------- from show to show

void FSD2SeasonRules::SetEvent(const TSoftObjectPtr<USD2SeasonEventData>& Event, const FSD2SeasonCondition& Reason)
{
	const USD2SeasonEventData* E = Event.LoadSynchronous();
	State.Event = E ? E->Number : 0;
	State.Reason = Reason;
}

void FSD2SeasonRules::NextShow()
{
	const USD2SeasonEventData* Before = GetEvent();
	State.Show = (State.Show + 1) % FMath::Max(Data.NumShows(), 1);
	int32 Month = 0, Week = 0;
	if (Data.FindWeek(State.Show, Month, Week) && Week == 0)
	{
		State.Month = Data.Calendar[Month].Month;
		State.Year = Month == 0 ? FMath::Min(State.Year + 1, Data.LastYear) : State.Year;
	}
	NameFoley();
	auto IsOn = [this](const FSD2SeasonDate& D) { return D.Show == State.Show && (D.Year == 0 || D.Year == State.Year) && D.Events.Num() > 0; };

	if (!Before || Before->bEndsStory)
	{
		// something new begins
		if (const TSoftObjectPtr<USD2SeasonEventData>* OfMonth = Data.MonthStarts.Find(State.Month))
		{
			SetEvent(*OfMonth, FSD2SeasonCondition());
			return;
		}
		while (Data.Starts.Num() > 0)
		{
			const FSD2SeasonLink& Start = OneOf(Data.Starts);
			if (Holds(Start.Condition, Rng.Next()))
			{
				SetEvent(Start.Event, Start.Condition);
				return;
			}
		}
		return;
	}
	for (const FSD2SeasonDate& D : Data.FixedEvents)
	{
		if (IsOn(D) && Holds(D.Condition, 0))
		{
			SetEvent(D.Events[0], D.Condition);
			return;
		}
	}
	const int32 Luck = Rng.Next();
	for (const FSD2SeasonDate& D : Data.MysteryEvents)
	{
		if (IsOn(D) && Holds(D.Condition, Luck))
		{
			SetEvent(OneOf(D.Events), D.Condition);
			return;
		}
	}
	const FSD2SeasonDate* Last = nullptr;
	for (const FSD2SeasonDate& D : Data.ShowEvents)
	{
		if (IsOn(D) && Holds(D.Condition, Rng.Next()))
		{
			Last = &D;
		}
	}
	if (Last)
	{
		SetEvent(Last->Events[0], Last->Condition);
		return;
	}
	for (const FSD2SeasonLink& Link : Before->Next)
	{
		if (Holds(Link.Condition, Rng.Next()))
		{
			SetEvent(Link.Event, Link.Condition);
			return;
		}
	}
}

void FSD2SeasonRules::StartShow()
{
	// created superstars who are not there any more
	State.Created.RemoveAll([this](int32 n) { return !FindCreated(FirstCreated + n); });
	for (int32& Player : State.Players)
	{
		if (IsCreated(Player) && !FindCreated(Player))
		{
			Player = Nobody;
		}
	}
	// what the event was chosen for may be over
	int32 Month = 0, Week = 0;
	if (!Holds(State.Reason, 1) && Data.FindWeek(State.Show, Month, Week) && Data.Substitutes.IsValidIndex(Week))
	{
		SetEvent(Data.Substitutes[Week], State.Reason);
	}
	DealGuests();
	MakeCard();
}
