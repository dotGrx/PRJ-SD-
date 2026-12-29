// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Season/SD2SeasonRules.h"
#include "SD2/Core/SD2Original.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Data/SD2MatchTypeData.h"
#include "SD2/Data/SD2WrestlerData.h"
#include "SD2/Match/SD2Rankings.h"

int32 FSD2SeasonRules::KindFor(const USD2MatchTypeData& Type, int32 Title) const
{
	const FSoftObjectPath Path(&Type);
	for (int32 k = 0; k < Data.Matches.Num() && Title != 0; ++k)
	{
		if (Kinds[k].Title == Title && Data.Matches[k].Match.ToSoftObjectPath() == Path)
		{
			return k;
		}
	}
	return Data.FindMatch(Type);
}

int32 FSD2SeasonRules::LikesMatch(int32 Man, int32 Kind) const
{
	const FMan* M = FindMan(Man);
	const int32 k = Data.Matches.IsValidIndex(Kind) ? Kind : Data.FindMatch(Data.PlainMatch);
	if (!M || !Data.Matches.IsValidIndex(k))
	{
		return 0;
	}
	if (Kinds[k].ForContenderOf != 0)
	{
		return Rankings.RankOf(Kinds[k].ForContenderOf, Man) == 1 ? Data.ContenderLikes : 0;
	}
	// whoever is in no ranking has nothing to win on a card
	if (!IsRanked(Man))
	{
		return 0;
	}
	const FSD2SeasonMatchKind& K = Data.Matches[k];
	int32 Likes = M->Likes.IsValidIndex(k) ? M->Likes[k] : 0;
	auto Add = [this, &K, &Likes](ESD2MatchFans Fan, bool bIsOne)
	{
		if (bIsOne && EnumHasAnyFlags(ESD2MatchFans(K.Fans), Fan))
		{
			Likes += Data.FanLikes.FindRef(Fan);
		}
	};
	const int32 Stable = StableSize(Man);
	Add(ESD2MatchFans::StableOfTwo, Stable == 2);
	Add(ESD2MatchFans::StableOfThree, Stable > 2);
	Add(ESD2MatchFans::HardcoreMen, HardcoreTitles.ContainsByPredicate([this, Man](int32 Title) { return Rankings.RankOf(Title, Man) >= 0; }));
	Add(ESD2MatchFans::ManagedMen, PartnerOf(Man) >= 0);
	Add(ESD2MatchFans::RumbleWinner, State.RumbleWinner == Man);
	Add(ESD2MatchFans::KingOfTheRing, State.KingOfTheRing == Man);
	if (const FSD2SeasonCreated* C = FindCreated(Man))
	{
		Add(ESD2MatchFans::TeamPlayers, C->bTeamPlayer);
		Likes += C->LikesAll * Data.AnswerLikes;
		for (int32 Question : C->LikedMatches)
		{
			Likes += K.Question != 0 && Question == K.Question ? Data.AnswerLikes : 0;
		}
		for (int32 Question : C->OtherMatches)
		{
			Likes -= K.Question != 0 && Question == K.Question ? Data.AnswerLikes : 0;
		}
	}
	return Likes;
}

void FSD2SeasonRules::SetPlayers(FSD2CardMatch& Match) const
{
	// (SD2 gives the pads out in the order of the story's people, not of their places. In its matches of one against two a player would
	// find himself playing somebody else; here a player always plays his own man)
	for (FSD2CardMan& M : Match.Men)
	{
		M.Player = M.IsSomebody() ? State.Players.IndexOfByKey(M.Man) : INDEX_NONE;
	}
	const FSD2SeasonMatchKind* Kind = KindOf(Match);
	if (Kind && Kind->bOnePlayerPerTeam)
	{
		for (FSD2CardMan& M : Match.Men)
		{
			const FSD2CardMan* Partner = Algo::FindByPredicate(Match.Men, [&M](const FSD2CardMan& P) { return &P != &M && P.Side == M.Side && P.Player >= 0; });
			if (M.IsSomebody() && M.Player < 0 && Partner)
			{
				M.Player = Partner->Player;
			}
		}
	}
}

// ---------------------------------------------------------------------------------------------- the card is put together

/**
 *  From the main event down: what kind of match it is, then men for it, over and over until everything fits; the longer it takes, the less
 *  matters. The story's own matches come first, then those for titles.
 */
class FSD2SeasonRules::FCardMaker
{
public:

	/** FUN_800bf5c4, FUN_800c277c: who may be on the card. bInStory: of a season, not of a P.P.V. that somebody has created (0x800bcea4), where some
	 *  kinds of match are more or less likely */
	explicit FCardMaker(FSD2SeasonRules& InRules, bool bInStory = true, TConstArrayView<FSD2SeasonKindWeights> InOtherWeights = {})
		: R(InRules), Card(InRules.Card), Data(InRules.Data), Show(*InRules.GetShow()), bStory(bInStory), OtherWeights(InOtherWeights)
	{
		const int32 Year = R.State.Year;
		for (const FMan& M : R.Men)
		{
			FStanding& S = People.AddDefaulted_GetRef();
			S.bMay = !M.bNever && (R.IsCreated(M.Number) ? R.IsThere(M.Number) : R.IsUnlocked(M.Number));
		}
		// one of the names Mick Foley goes by, or none
		bool bFound = false;
		for (const FSD2SeasonSamePerson& F : Data.Foley)
		{
			const int32 i = R.IndexOf(NumberOf(F.Wrestler));
			if (People.IsValidIndex(i))
			{
				People[i].bMay &= USD2GameData::IsEverythingUnlocked() ? R.NumberOf(i) == R.Foley()
					: !bFound && (!bStory || (Year >= F.FromYear && (F.ToYear == 0 || Year <= F.ToYear) && (F.Until.IsNone() || !R.Unlocks.Has(F.Until))));
				bFound |= People[i].bMay;
			}
		}
		for (const int32 Player : R.State.Players)
		{
			if (People.IsValidIndex(R.IndexOf(Player)))
			{
				People[R.IndexOf(Player)].bMay = true;
			}
		}
	}

	/** FUN_800bff48: a match of the story. Who: its people; they come back as those who are really in it */
	void Book(int32 Match, int32 Kind, TArrayView<int32> Who)
	{
		Now = Match;
		Is[Now] = EMatch::Booked;
		SetKind(Kind);
		for (int32& W : Who)
		{
			W = R.HimselfOf(W);
			W = W < 0 || W == EmptyPlace ? R.StandIn : W;
		}
		for (int32 i = 0; i < Who.Num(); ++i)
		{
			for (int32 j = i + 1; j < Who.Num(); ++j)
			{
				if (Who[i] == Who[j] && Who[i] != FSD2CardMan::StillOpen)
				{
					Who[j] = Data.Draws.FirstDouble + R.Rng.Next() % Data.Draws.Doubles;
				}
			}
		}
		if (const FSD2CardPlaces* Places = GetPlaces())
		{
			int32 Next = 0;
			for (int32 p = 0; p < FSD2CardMatch::NumPlaces; ++p)
			{
				const FSD2CardPlaceRule& Rule = Places->Places[p];
				Put(p, Rule.bEmpty ? Nobody : Who[Next++], Rule.Side, Rule.Role);
			}
		}
		if (IsTournament() && GetLayout() == ESD2CardLayout::TwoMen)
		{
			SetKind(Data.FindMatch(Data.TournamentMatch), M().Title);
		}
		// nobody of them is on the card a second time. (Those who are not in the match after all, neither: where a story names nobody,
		// the stand-in is out of the show)
		for (const int32 W : Who)
		{
			const int32 i = R.IndexOf(W);
			if (People.IsValidIndex(i))
			{
				People[i] = { EMark::OnCard, true };
			}
		}
		R.SetPlayers(M());
	}

	/** FUN_800c3434: all the others */
	void Fill()
	{
		Anybody = EAnybody::No;
		const int32 Plain = Data.FindMatch(Data.PlainMatch);
		const bool bTournament = Show.Special == ESD2ShowSpecial::KingOfTheRing;
		if (bTournament)
		{
			// FUN_800c2bc8: the story's matches do not count here
			for (int32 i = 0; i < NumTournament; ++i)
			{
				Now = i;
				Is[i] = EMatch::Done;
				SetKind(Plain);
				Put(0, Nobody);
				Put(1, Nobody, 1);
			}
		}
		// FUN_800c2f64: what kind of match it is; if a title is at stake its men are clear
		for (Now = FSD2SeasonCard::NumMatches - 1; Now >= 0; --Now)
		{
			for (int32 Tries = 0; Is[Now] == EMatch::Open && Tries < MostTries; ++Tries)
			{
				DrawKind();
				if (M().Title == 0)
				{
					break;
				}
				LetGo();
				if (PutTitleMatch())
				{
					Is[Now] = EMatch::Done;
					Keep();
				}
			}
		}
		for (Now = FSD2SeasonCard::NumMatches - 1; Now >= 0; --Now)
		{
			Anybody = EAnybody::No;
			if (Is[Now] == EMatch::Open)
			{
				PutMatch(Plain);
				Keep();
			}
		}
		Now = 0;
		if (bTournament)
		{
			PutTournament();
		}
		if (Show.Special == ESD2ShowSpecial::RoyalRumble)
		{
			PutRumble();
		}
		if (bTournament)
		{
			// FUN_800c2cd0
			for (int32 i = 0; i < NumTournament; ++i)
			{
				Now = i;
				SetKind(Data.FindMatch(Data.TournamentMatch));
				if (i >= FirstRound)
				{
					Put(0, FSD2CardMan::StillOpen);
					Put(1, FSD2CardMan::StillOpen, 1);
					Put(2, Nobody);
					Put(3, Nobody);
				}
				// (whom a story has booked for the places 2 and 3 of a first round match stays there: he does not wrestle, but scenes can name him)
			}
		}
		for (int32 i = 0; i < FSD2SeasonCard::NumMatches; ++i)
		{
			if (Is[i] != EMatch::Booked)
			{
				R.SetPlayers(Card.Matches[i]);
			}
		}
	}

private:

	/** what somebody does while the card is put together */
	enum class EMark : uint8
	{
		Free,
		/** he is in the match that is being put together */
		Taken,
		OnCard
	};
	struct FStanding
	{
		EMark Mark = EMark::Free;
		bool bMay = false;
	};
	enum class EMatch : uint8 { Open, Done, Booked };
	/** who can be in a match: at first the places in the pool matter */
	enum class EAnybody : uint8
	{
		No,
		/** his opponents can stand anywhere */
		Opponents,
		/** everybody can be on every place of the card */
		Everybody
	};

	/** a tournament of eight: the first round, everything */
	static constexpr int32 FirstRound = 4;
	static constexpr int32 NumTournament = 7;
	/** nothing goes on for ever (in SD2 it would) */
	static constexpr int32 MostTries = 5000;

	FSD2SeasonRules& R;
	FSD2SeasonCard& Card;
	const USD2SeasonData& Data;
	const FSD2ShowKind& Show;
	const bool bStory;
	const TConstArrayView<FSD2SeasonKindWeights> OtherWeights;
	/** by the places of the men's numbers */
	TArray<FStanding> People;
	EMatch Is[FSD2SeasonCard::NumMatches] = {};
	/** the match that is being put together */
	int32 Now = 0;
	EAnybody Anybody = EAnybody::No;

	FSD2CardMatch& M() { return Card.Matches[Now]; }
	int32 ManAt(int32 Place) { return M().Men[Place].Man; }
	bool IsTournament() const { return Show.Special == ESD2ShowSpecial::KingOfTheRing && Now < NumTournament; }
	bool IsFree(int32 i) const { return People.IsValidIndex(i) && People[i].bMay && People[i].Mark == EMark::Free; }
	ESD2CardLayout GetLayout() { const FSD2SeasonMatchKind* K = R.KindOf(M()); return K ? K->Layout : ESD2CardLayout::None; }
	const FSD2CardPlaces* GetPlaces()
	{
		const FSD2CardPlaces* P = Data.Layouts.Find(GetLayout());
		return P && P->Places.Num() == FSD2CardMatch::NumPlaces ? P : nullptr;
	}

	void SetKind(int32 Kind) { SetKind(Kind, R.Kinds.IsValidIndex(Kind) ? R.Kinds[Kind].Title : 0); }
	void SetKind(int32 Kind, int32 Title)
	{
		M().Kind = Kind;
		M().Title = Title;
		M().Men[0].Titles = Title > 0 ? 1 << (Title - 1) : 0;
	}

	/** whoever was taken is free again; or he is on the card now */
	void LetGo() { ChangeMarks(EMark::Taken, EMark::Free); }
	void Keep() { ChangeMarks(EMark::Taken, EMark::OnCard); }
	void ChangeMarks(EMark From, EMark To)
	{
		for (FStanding& S : People)
		{
			S.Mark = S.Mark == From ? To : S.Mark;
		}
	}
	void Take(int32 Place, int32 i)
	{
		People[i].Mark = EMark::Taken;
		M().Men[Place].Man = R.NumberOf(i);
	}

	/** FUN_800c2ab0 */
	void Put(int32 Place, int32 Man, int32 Side = 0, ESD2MatchRole Role = ESD2MatchRole::Wrestler)
	{
		FSD2CardMan& X = M().Men[Place];
		X.Man = Man;
		X.Side = Side;
		X.Role = Role;
	}
	/** FUN_800c2a0c: ...if he is free */
	bool TryPut(int32 Place, int32 Man, int32 Side = 0)
	{
		const int32 i = R.IndexOf(Man);
		if (Man >= 0 && !IsFree(i))
		{
			return false;
		}
		Put(Place, Man, Side);
		if (Man >= 0)
		{
			People[i].Mark = EMark::Taken;
		}
		return true;
	}
	/** FUN_800c296c: his manager */
	bool PartnerInto(int32 Of, int32 Place)
	{
		const int32 Partner = R.PartnerOf(ManAt(Of));
		return Partner >= 0 && TryPut(Place, Partner);
	}

	/** he wants to be in the match */
	bool Agrees(int32 i)
	{
		const int32 Likes = R.LikesMatch(R.NumberOf(i), M().Kind);
		return 100 - R.Rng.Next() % 100 < Likes;
	}

	/** FUN_800c2304: somebody for this place of the card, below 0 = there is nobody */
	int32 DrawMan()
	{
		const FSD2CardPlaceKind& Place = Show.Places[Now];
		TArray<int32, TInlineAllocator<80>> Can;
		for (int32 i = 0; i < FMath::Min(Data.Draws.PoolPlaces, R.State.Pool.Num()); ++i)
		{
			const int32 Man = R.IndexOf(R.State.Pool[i].Man);
			if (IsFree(Man) && R.LikesMatch(R.State.Pool[i].Man, M().Kind) > 0)
			{
				Can.Add(Man);
			}
		}
		if (Can.Num() == 0)
		{
			return INDEX_NONE;
		}
		int32 From = Place.From, To = Place.To;
		if (Anybody == EAnybody::Everybody)
		{
			From = To = 0;
		}
		else if (Place.bOneOfTheBestTwo)
		{
			const int32 One = R.Rng.Next() & 1;
			return Can.IsValidIndex(One) ? Can[One] : Can.IsValidIndex(1 - One) ? Can[1 - One] : INDEX_NONE;
		}
		From += From < 0 ? Can.Num() : 0;
		To = To <= 0 ? Can.Num() : FMath::Min(To, Can.Num());
		if (From < 0 || From >= To)
		{
			return INDEX_NONE;
		}
		// a player's man at once. (SD2 does not know the created ones here)
		for (int32 i = From; i < To; ++i)
		{
			const int32 Man = R.NumberOf(Can[i]);
			if (R.State.IsPlayers(Man) && !R.IsCreated(Man))
			{
				return Can[i];
			}
		}
		constexpr int32 Shuffles = 10;
		for (int32 i = 0; i < Shuffles; ++i)
		{
			const int32 One = From + R.Rng.Next() % (To - From);
			const int32 Other = From + R.Rng.Next() % (To - From);
			Can.Swap(One, Other);
		}
		return Can[From + R.Rng.Rand() % (To - From)];
	}

	/** FUN_800c07fc */
	bool FirstMan(int32 Place)
	{
		for (int32 Tries = 0; Tries < Data.Draws.FirstManTries; ++Tries)
		{
			const int32 i = DrawMan();
			if (i < 0)
			{
				return false;
			}
			if (Agrees(i))
			{
				Take(Place, i);
				return true;
			}
		}
		return false;
	}

	/** FUN_800c096c: somebody against the man at a place; bInverse: whom he would hardly fight */
	bool FoeFor(int32 Of, int32 Place, bool bInverse = false, bool bTeam = false)
	{
		TArray<int32, TInlineAllocator<160>> Points;
		for (int32 i = 0; i < People.Num(); ++i)
		{
			Points.Add(IsFree(i) ? R.PointsOf(bTeam ? Data.TeamOpponent : Data.Opponent, ManAt(Of), R.NumberOf(i), bInverse, Anybody != EAnybody::No) : 0);
		}
		if (!Points.ContainsByPredicate([](int32 P) { return P > 0; }))
		{
			return false;
		}
		// (SD2 wanted something with the season's players here; what is left takes a random number for each who could be it)
		int32 Player = bStory ? R.Rng.Next() : 0;
		for (int32 i = 0; i < FSD2SeasonState::MaxPlayers && bStory; ++i)
		{
			const int32 Man = R.IndexOf(R.State.Players[Player % FSD2SeasonState::MaxPlayers]);
			if (Points.IsValidIndex(Man) && Points[Man] > 0)
			{
				R.Rng.Next();
			}
			Player = Player % FSD2SeasonState::MaxPlayers + 1;
		}
		return TakeByPoints(Place, Points);
	}

	/** FUN_800c0edc: somebody who fights at his side */
	bool FriendFor(int32 Of, int32 Place)
	{
		TArray<int32, TInlineAllocator<160>> Points;
		for (int32 i = 0; i < People.Num(); ++i)
		{
			Points.Add(IsFree(i) ? R.PointsOf(Data.TeamMate, ManAt(Of), R.NumberOf(i), false, true) : 0);
		}
		return TakeByPoints(Place, Points);
	}

	bool TakeByPoints(int32 Place, TConstArrayView<int32> Points)
	{
		const int32 i = R.DrawByPoints(Points);
		if (i >= 0)
		{
			Take(Place, i);
		}
		return i >= 0;
	}

	/** FUN_800c3d7c: a team against the man at a place */
	bool PairFor(int32 Of, int32 First, int32 Second)
	{
		if (!FoeFor(Of, First, false, true))
		{
			return false;
		}
		if (FriendFor(First, Second))
		{
			return true;
		}
		LetGoOf(First);
		int32 Rounds = 0;
		for (bool bFoe = true; bFoe && Rounds < Data.Draws.TeamTries; ++Rounds)
		{
			bFoe = FoeFor(Of, First, false, true);
			if (bFoe)
			{
				if (FriendFor(First, Second))
				{
					return true;
				}
				LetGoOf(First);
			}
		}
		// (whoever an earlier try has left there will do)
		return Rounds < Data.Draws.TeamTriesAllowed && ManAt(First) >= 0 && ManAt(Second) >= 0;
	}
	void LetGoOf(int32 Place)
	{
		if (People.IsValidIndex(R.IndexOf(ManAt(Place))))
		{
			People[R.IndexOf(ManAt(Place))].Mark = EMark::Free;
		}
	}

	/** FUN_800bf93c */
	void DrawKind()
	{
		const int32 Column = Show.Places[Now].Weights;
		const USD2SeasonEventData* Event = bStory ? R.GetEvent() : nullptr;
		const int32 TeamTitle = R.Rankings.TeamTitle();
		TArray<int32, TInlineAllocator<160>> Weights, OfKind;
		for (int32 k = 0; k < Data.Matches.Num(); ++k)
		{
			const FSD2SeasonMatchKind& K = Data.Matches[k];
			if (K.Weights.IsEmpty())
			{
				continue;                                                  // (never on a card that is drawn)
			}
			OfKind.Add(k);
			const int32 Title = R.Kinds[k].Title;
			const FSD2SeasonKindWeights* OtherWeight = OtherWeights.FindByPredicate([&K](const FSD2SeasonKindWeights& W) { return W.Kind == K.Name; });
			const TArray<int32>& Mine = OtherWeight ? OtherWeight->Weights : K.Weights;
			bool bCan = Mine.IsValidIndex(Column) && Mine[Column] > 0 && R.IsOpen(K.Needs);
			if (bCan && !K.Family.IsNone() && !SD2::HasOriginalFaults())      // S8
			{
				int32 Have = 0;
				for (const FSD2CardMatch& Match : Card.Matches)
				{
					const FSD2SeasonMatchKind* Other = R.KindOf(Match);
					Have += Other && Other->Family == K.Family;
				}
				bCan = Have < Data.Draws.MostOfOneFamily;
			}
			for (int32 i = 0; i < FSD2SeasonCard::NumMatches && bCan; ++i)
			{
				const FSD2SeasonMatchKind* Other = R.KindOf(Card.Matches[i]);
				bCan = Other != &K || K.bAnyNumber;
				bCan &= !Other || K.NotWith.IsNull() || Other->Match != K.NotWith;
				bCan &= Title == 0 || Card.Matches[i].Title != Title;
			}
			if (bCan && Title != 0)
			{
				bCan = Title == TeamTitle || R.Rankings.ManAt(Title, 1) >= 0;
				bCan &= !Event || !Event->TitlesNotAtStake.Contains(K.Title);
			}
			Weights.Add(bCan ? Mine[Column] : 0);
		}
		const int32 Kind = R.DrawByPoints(Weights);
		SetKind(Kind >= 0 ? OfKind[Kind] : Data.FindMatch(Data.PlainMatch));
		for (int32 p = 0; p < FSD2CardMatch::NumPlaces; ++p)
		{
			Put(p, Nobody);
		}
	}

	/** the champion against his first contender, and whoever else belongs to such a match */
	bool PutTitleMatch()
	{
		const int32 Title = M().Title;
		if (Title == R.Rankings.TeamTitle())
		{
			const FSD2RankedTeam Champions = R.Rankings.TagTeams.Num() > 0 ? R.Rankings.TagTeams[0] : FSD2RankedTeam();
			if (!TryPut(0, Champions.First) || !TryPut(1, Champions.Second) || !PairFor(0, 2, 3) || R.Rankings.TagRank(ManAt(2), ManAt(3)) < 0)
			{
				return false;
			}
			Put(2, ManAt(2), 1);
			Put(3, ManAt(3), 1);
		}
		else
		{
			const int32 Contender = R.Rankings.ManAt(Title, 1);
			if (!TryPut(0, R.Rankings.ManAt(Title, 0)) || Contender < 0 || !TryPut(1, Contender, 1))
			{
				return false;
			}
		}
		switch (GetLayout())
		{
		case ESD2CardLayout::WithManagers:
			Put(2, ManAt(1), 1);
			if (!PartnerInto(0, 1) || !PartnerInto(2, 3))
			{
				return false;
			}
			Put(1, ManAt(1), 0, ESD2MatchRole::Manager);
			Put(3, ManAt(3), 1, ESD2MatchRole::Manager);
			return true;
		case ESD2CardLayout::TwoReferees:
			if (!FoeFor(0, 2, true) || !FoeFor(1, 3, true))
			{
				return false;
			}
			Put(2, ManAt(2), 0, ESD2MatchRole::Referee);
			Put(3, ManAt(3), 1, ESD2MatchRole::Referee);
			return true;
		case ESD2CardLayout::OneReferee:
			if (!FirstMan(2))
			{
				return false;
			}
			Put(2, ManAt(2), 2, ESD2MatchRole::Referee);
			return true;
		default:
			return true;
		}
	}

	/** a match without a title: its men come from the pool */
	void PutMatch(int32 Plain)
	{
		for (int32 Tries = 0; Tries < MostTries; ++Tries)
		{
			if (Tries == Data.TriesInClass)
			{
				Anybody = EAnybody::Opponents;
			}
			if (Tries == Data.TriesOfKind)
			{
				SetKind(Plain);
			}
			if (Tries == Data.TriesOnPlace)
			{
				Anybody = EAnybody::Everybody;
			}
			LetGo();
			if (FirstMan(0) && PutOthers())
			{
				if (const FSD2CardPlaces* Places = GetPlaces())
				{
					for (int32 p = 0; p < FSD2CardMatch::NumPlaces; ++p)
					{
						const FSD2CardPlaceRule& Rule = Places->Places[p];
						Put(p, Rule.bEmpty ? Nobody : ManAt(p), Rule.Side, Rule.Role);
					}
				}
				return;
			}
		}
	}
	bool PutOthers()
	{
		// the first man is not the one alone
		auto MoveFirst = [this](int32 Place)
		{
			M().Men[Place].Man = ManAt(0);
			M().Men[0].Man = Nobody;
			return true;
		};
		switch (GetLayout())
		{
		case ESD2CardLayout::TwoMen:		return FoeFor(0, 1);
		case ESD2CardLayout::WithManagers:	return FoeFor(0, 2) && PartnerInto(0, 1) && PartnerInto(2, 3);
		case ESD2CardLayout::TwoReferees:	return FoeFor(0, 1) && FoeFor(0, 2, true) && FoeFor(1, 3, true);
		case ESD2CardLayout::OneReferee:	return FoeFor(0, 1) && FirstMan(2);
		case ESD2CardLayout::TwoTeams:		return FriendFor(0, 1) && PairFor(0, 2, 3);
		case ESD2CardLayout::OneOnTwo:		return MoveFirst(2) && FriendFor(2, 3) && FoeFor(2, 0);
		case ESD2CardLayout::OneOnThree:	return MoveFirst(1) && FriendFor(1, 2) && FriendFor(2, 3) && FoeFor(1, 0);
		case ESD2CardLayout::ThreeMen:		return FoeFor(0, 1) && FoeFor(1, 2);
		case ESD2CardLayout::FourMen:		return FoeFor(0, 1) && FoeFor(1, 2) && FoeFor(2, 3);
		default:							return true;
		}
	}

	/** FUN_800c2c78, FUN_800c1918: the eight men of the King of the Ring */
	void PutTournament()
	{
		for (int32 n = 0; n < FirstRound * 2; ++n)
		{
			for (int32 Tries = 0; Tries < MostTries; ++Tries)
			{
				// (SD2 still looks at the match of the man before)
				const int32 i = DrawMan();
				if (i >= 0)
				{
					Anybody = Tries > Data.Draws.TournamentTries ? EAnybody::Everybody : Anybody;
					if (Agrees(i))
					{
						Now = n / 2;
						TryPut(n % 2, R.NumberOf(i), n % 2);
						break;
					}
				}
			}
		}
	}

	/** FUN_800c166c: the thirty men of the Royal Rumble, the last one first. They can have been in another match before */
	void PutRumble()
	{
		Now = FSD2SeasonCard::NumMatches - 1;
		for (FStanding& S : People)
		{
			S.Mark = EMark::Free;
		}
		Card.Rumble.Init(Nobody, FSD2SeasonCard::RumbleMen);
		for (int32 n = FSD2SeasonCard::RumbleMen - 1; n >= 0; --n)
		{
			for (int32 Tries = 0; Tries < MostTries && Card.Rumble[n] == Nobody; ++Tries)
			{
				const int32 i = DrawMan();
				if (i < 0)
				{
					Anybody = Tries > Data.Draws.RumbleTries ? EAnybody::Everybody : Anybody;
				}
				else if (Agrees(i))
				{
					Card.Rumble[n] = R.NumberOf(i);
					People[i].Mark = EMark::Taken;
				}
			}
		}
		for (int32 p = 0; p < FSD2CardMatch::NumPlaces; ++p)
		{
			bool bFound = false;
			for (int32 Tries = 0; Tries < MostTries && !bFound; ++Tries)
			{
				bFound = FirstMan(p);
				Anybody = Tries > Data.Draws.RumbleTries ? EAnybody::Everybody : Anybody;
			}
			Put(p, ManAt(p), p);
		}
	}
};

// ---------------------------------------------------------------------------------------------- the event's matches

bool FSD2SeasonRules::AllDifferent(TConstArrayView<int32> Who)
{
	for (int32 i = 0; i < Who.Num(); ++i)
	{
		for (int32 j = i + 1; j < Who.Num(); ++j)
		{
			if (Who[i] != Nobody && Who[i] == Who[j])
			{
				return false;
			}
		}
	}
	return true;
}

bool FSD2SeasonRules::FillMatch(const FSD2SeasonEventMatch& Match, TArrayView<int32> Who, FSD2CardMatch* Draft)
{
	int32 Tries = 0;
	for (int32 i = 0; i < Who.Num(); ++i)
	{
		Who[i] = Nobody;
		if (Match.People.IsValidIndex(i) && Match.People[i].Kind != ESD2SeasonPerson::Nobody)
		{
			Who[i] = WhoIs(Match.People[i]);
			for (Tries = 0; Tries < Data.Draws.MatchTries && (Who[i] < 0 || !AllDifferent(Who)); ++Tries)
			{
				Who[i] = WhoIs(Match.People[i]);
			}
		}
		if (Draft)
		{
			Draft->Men[i].Man = Who[i];
		}
	}
	return Tries < Data.Draws.MatchTriesAllowed && Who[0] >= 0;
}

void FSD2SeasonRules::ClearCard()
{
	Card.Clear();
	for (FSD2CardMatch& Match : Card.Matches)
	{
		for (FSD2CardMan& M : Match.Men)
		{
			M.StartStock = Data.StartSpecials;
			M.MaxStock = Data.MaxSpecials;
		}
	}
}

void FSD2SeasonRules::MakeCardWithoutAStory(TConstArrayView<FSD2SeasonKindWeights> OtherWeights)
{
	const FSD2ShowKind* Show = GetShow();
	ClearCard();
	if (Show && Show->Places.Num() >= FSD2SeasonCard::NumMatches)
	{
		FCardMaker(*this, false, OtherWeights).Fill();
	}
}

void FSD2SeasonRules::MakeCard()
{
	const USD2SeasonEventData* Event = GetEvent();
	const FSD2ShowKind* Show = GetShow();
	ClearCard();
	if (!Event || !Show || Show->Places.Num() < FSD2SeasonCard::NumMatches)
	{
		return;
	}
	FCardMaker Maker(*this);
	int32 Who[FSD2CardMatch::NumPlaces] = { Nobody, Nobody, Nobody, Nobody };
	// everybody is looked for twice; a story can ask for friends of whom the first time has brought
	for (const bool bBook : { false, true })
	{
		for (int32 n = 0; n < FMath::Min<int32>(Event->Matches.Num(), FSD2SeasonCard::NumMatches); ++n)
		{
			const FSD2SeasonEventMatch& Match = Event->Matches[n];
			if (Match.Match < 0 || Match.bLater || Match.Kinds.Num() == 0)
			{
				continue;
			}
			// (the notes about match n of the event are made on the n-th page of the card)
			FSD2CardMatch& Draft = Card.Matches[n];
			Card.Booking = n;
			const int32 Kind = Data.FindMatch(OneOf(Match.Kinds));
			if (bBook)
			{
				if (FillMatch(Match, Who, &Draft))
				{
					Maker.Book(Match.Match, Kind, Who);
				}
				continue;
			}
			for (int32 i = 0; i < FSD2CardMatch::NumPlaces; ++i)
			{
				if (Match.People.IsValidIndex(i) && Match.People[i].Kind != ESD2SeasonPerson::Nobody)
				{
					Who[i] = Draft.Men[i].Man = WhoIs(Match.People[i]);
				}
			}
		}
	}
	Maker.Fill();
}

void FSD2SeasonRules::BookMatch(int32 EventMatch)
{
	const USD2SeasonEventData* Event = GetEvent();
	if (!Event || !GetShow() || !Event->Matches.IsValidIndex(EventMatch) || Event->Matches[EventMatch].Match < 0
		|| Event->Matches[EventMatch].Kinds.Num() == 0)
	{
		return;
	}
	const FSD2SeasonEventMatch& Match = Event->Matches[EventMatch];
	const int32 Kind = Data.FindMatch(OneOf(Match.Kinds));
	int32 Who[FSD2CardMatch::NumPlaces] = { Nobody, Nobody, Nobody, Nobody };
	for (int32 i = 0; i < FSD2CardMatch::NumPlaces; ++i)
	{
		if (Match.People.IsValidIndex(i) && Match.People[i].Kind != ESD2SeasonPerson::Nobody)
		{
			Who[i] = WhoIs(Match.People[i]);
		}
	}
	FillMatch(Match, Who, nullptr);
	FCardMaker(*this).Book(Match.Match, Kind, Who);
}
