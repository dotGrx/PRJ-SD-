// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// The SEASON as the port plays it (included inside the SD2CombatTest commandlet's test class): everything is unlocked, and SD2's mistakes are not there
// (RE/original_bugs.md). Whole seasons are played with random choices; what must hold in every one of their shows is looked at.

	/** a season of its own, without a game around it */
	struct FOurSeason
	{
		FSD2SeasonState State;
		FSD2SeasonCard Card;
		FSD2SeasonScene Scene;
		FSD2Rankings Rankings;
		FSD2Teams Teams;
		FSD2Unlocks Unlocks;
		FSD2Rng Rng;
		FSD2SeasonRules Rules;
		FSD2SeasonShow Show;
		FRandomStream Luck;

		FOurSeason(const USD2SeasonData& Data, int32 Seed, TConstArrayView<int32> Players)
			: Rules(Data, State, Card, Scene, Rankings, Teams, Unlocks, Rng), Show(Rules), Luck(Seed)
		{
			Rng.Index = uint8(Seed);
			Rankings.Load();
			Teams.Begin();
			Rules.LearnTeams();
			Rules.RandomTracks = 5;
			Rules.bRunIns = true;
			Rules.Enter(Players, {});
			Rules.Begin();
		}

		/** a match that is held: somebody wins, now and then nobody */
		void Hold(TFunctionRef<void(ESD2MatchResult, int32, int32)> IsOver)
		{
			const FSD2CardMatch* Match = Card.Now();
			TArray<int32> There;
			for (int32 p = 0; Match && p < FSD2CardMatch::NumPlaces; ++p)
			{
				if (Match->Men[p].Man >= 0 && Match->Men[p].Role == ESD2MatchRole::Wrestler)
				{
					There.Add(p);
				}
			}
			const int32 Winner = There.IsEmpty() ? 0 : There[Luck.RandHelper(There.Num())];
			const int32 Loser = Winner == 0 ? 1 : 0;
			const int32 How = Luck.RandHelper(12);
			IsOver(How == 0 ? ESD2MatchResult::DoubleCountOut : How == 2 ? ESD2MatchResult::Disqualification : How == 1 ? ESD2MatchResult::RingOut : ESD2MatchResult::Pinfall, Winner, Loser);
		}

		/** the next show from its card to the end. Look: after every step */
		void PlayShow(TFunctionRef<void()> Look)
		{
			Show.Begin();
			for (int32 i = 0; i < 200 && Show.GetStep() != ESD2ShowStep::None; ++i)
			{
				Look();
				switch (Show.GetStep())
				{
				case ESD2ShowStep::Card: Show.IsAtTheEnd() ? Show.Leave() : Show.Choose(Luck.RandHelper(3) > 0); break;
				case ESD2ShowStep::Scene: Show.SceneIsOver(1 + Luck.RandHelper(3)); break;
				case ESD2ShowStep::Fight: Show.FightIsOver(ESD2MatchResult::Pinfall, Luck.RandHelper(2), 1); break;
				case ESD2ShowStep::Match: Hold([this](ESD2MatchResult R, int32 W, int32 L) { Show.MatchIsOver(R, W, L); }); break;
				case ESD2ShowStep::Versus:
					if (Show.IsSkipped())
					{
						Show.BeginGauges();
					}
					Show.VersusIsOver();
					break;
				default: break;
				}
			}
		}
	};

	static int32 NumberOfWrestler(const TCHAR* Asset)
	{
		const USD2WrestlerData* W = SD2FindWrestler(Asset);
		return W ? W->Number : INDEX_NONE;
	}

	void TestOurSeason()
	{
		const USD2SeasonData* Data = USD2GameData::GetSeason();
		const USD2RosterData* Roster = USD2GameData::GetRoster();
		if (!Data || !Roster || !USD2GameData::GetTitles())
		{
			Check(false, TEXT("our season: its data is there"));
			return;
		}
		const int32 Mankind = NumberOfWrestler(TEXT("CH_Mankind")), Cactus = NumberOfWrestler(TEXT("CH_CactusJack")), Foley = NumberOfWrestler(TEXT("CH_MickFoley"));
		const int32 StoneCold = NumberOfWrestler(TEXT("CH_StoneCold")), Rock = NumberOfWrestler(TEXT("CH_TheRock"));
		const int32 NumOffered = Roster->Wrestlers.FilterByPredicate([](const FSD2RosterEntry& E) { return E.Wrestler && !E.bHidden; }).Num();
		{
			FOurSeason S(*Data, 1, { Rock });
			Check(S.Rules.MenToChoose().Num() == NumOffered && S.Rules.MenToChoose().Contains(StoneCold), FString::Printf(TEXT("our season: all %d wrestlers can be chosen"), NumOffered));
			Check(S.Rankings.IsRanked(StoneCold) && S.Rules.Foley() == Mankind, TEXT("our season: Stone Cold is in the rankings from the start, Mick Foley is Mankind"));
		}
		{
			FOurSeason S(*Data, 2, { Cactus });
			FOurSeason Other(*Data, 2, { Rock });
			int32 Title = 0, OthersTitle = 0;
			const int32 Rank = S.Rankings.FirstRank(Cactus, Title), OthersRank = Other.Rankings.FirstRank(Mankind, OthersTitle);
			Check(S.Rules.Foley() == Cactus && Rank == OthersRank && Title == OthersTitle && !S.Rankings.IsRanked(Mankind),
				FString::Printf(TEXT("our season: a player is Cactus Jack: he has Mankind's place in the rankings (%d of %d, without him %d of %d)"), Rank, Title, OthersRank, OthersTitle));
		}
		TSet<int32> Seen;
		TSet<FString> Kinds;
		TMap<int32, TSet<int32>> Names;
		int32 NumHurt = 0, NumEndings = 0;
		constexpr int32 WhoHasWon = 92, NumAsked = 10;                     // (its last scene is for a hero who has won, or for one who has lost, and for the woman at his side)
		for (int32 Seed = 0; Seed < NumAsked; ++Seed)
		{
			FOurSeason S(*Data, Seed + 1, { Rock });
			S.State.Event = WhoHasWon;
			S.State.Reason = FSD2SeasonCondition();
			for (const int32 Man : S.Rules.MenToChoose())
			{
				const int32 Partner = S.Rules.PartnerOf(Man);
				S.State.Role(ESD2SeasonRole::Hero) = Partner >= 0 && S.Rankings.IsMan(Man) && !S.Rankings.IsMan(Partner) ? Man : S.State.Role(ESD2SeasonRole::Hero);
			}
			S.PlayShow([&]()
			{
				NumEndings += S.Show.GetStep() == ESD2ShowStep::Scene && S.Card.Match >= FSD2SeasonCard::NumMatches ? 1 : 0;
			});
		}
		int32 NumShows = 0, NumMatches = 0, NumTwice = 0, NumBoth = 0, NumStories = 0, NumTold = 0, NumFilms = 0, NumRooms = 0;
		const TArray<TArray<int32>> Parties = { { Rock }, { StoneCold }, { Cactus }, { Mankind, StoneCold, Foley == INDEX_NONE ? Rock : NumberOfWrestler(TEXT("CH_BillyGunn")) }, {}, { Foley } };
		for (int32 Seed = 0; Seed < Parties.Num() * 2; ++Seed)
		{
			const TArray<int32>& Players = Parties[Seed % Parties.Num()];
			FOurSeason S(*Data, 17 * Seed + 3, Players);
			for (int32 n = 0; n < 4 * Data->NumShows(); ++n, ++NumShows)
			{
				int32 LastMatch = INDEX_NONE;
				S.PlayShow([&]()
				{
					if (S.Show.GetStep() == ESD2ShowStep::Scene && S.Rules.GetScene())
					{
						NumTold += S.Rules.GetScene()->bTellsOfUnlocks ? 1 : 0;
					}
					if (S.Show.GetStep() != ESD2ShowStep::Card || S.Show.IsAtTheEnd() || S.Card.Match == LastMatch)
					{
						return;
					}
					LastMatch = S.Card.Match;
					++NumMatches;
					for (const FSD2CardMatch& M : S.Card.Matches)
					{
						for (const FSD2CardMan& Man : M.Men)
						{
							NumHurt += Man.Hurt > 0;
						}
					}
					int32 NumFoleys = 0;
					if (S.Card.Match == 0)
					{
						for (const FSD2CardMatch& M : S.Card.Matches)
						{
							const FSD2SeasonMatchKind* Kind = S.Rules.KindOf(M);
							Kinds.Add(Kind ? Kind->Match.GetAssetName() : FString());
							for (const FSD2CardMan& Man : M.Men)
							{
								if (Man.Man >= 0)
								{
									Seen.Add(Man.Man);
									NumFoleys += Man.Man == Mankind || Man.Man == Cactus || Man.Man == Foley ? 1 : 0;
									if (Man.Man == Mankind || Man.Man == Cactus || Man.Man == Foley)
									{
										Names.FindOrAdd(FMath::Min(S.State.Year, 3)).Add(Man.Man);
									}
								}
							}
						}
						NumBoth += NumFoleys > 1 ? 1 : 0;
						if (NumFoleys > 1)
						{
							Info(FString::Printf(TEXT("our season: Foley %d times in season %d, show %d, event %d: %s"), NumFoleys, Seed, n, S.State.Event,
								*FString::JoinBy(S.Card.Matches, TEXT(" | "), [](const FSD2CardMatch& M) { return FString::JoinBy(M.Men, TEXT(" "), [](const FSD2CardMan& X) { return FString::FromInt(X.Man); }); })));
						}
					}
				});
				if (S.Show.GetStep() != ESD2ShowStep::None)
				{
					Check(false, FString::Printf(TEXT("our season: show %d of season %d comes to an end (event %d, match %d, step %d)"), n, Seed, S.State.Event, S.Card.Match, int32(S.Show.GetStep())));
					return;
				}
				NumFilms += S.Show.DoCreditsFollow() ? 1 : 0;
				S.Show.CreditsAreShown();
				NumTwice += S.State.Pool.FilterByPredicate([&](const FSD2SeasonStanding& A) { return S.State.Pool.FilterByPredicate([&](const FSD2SeasonStanding& B) { return A.Man == B.Man; }).Num() > 1; }).Num();
			}
			NumStories += S.Unlocks.Wrestlers.Num();
			NumRooms += S.Unlocks.Has(TEXT("BackstageRooms")) ? 1 : 0;
		}
		Check(NumTwice == 0 && NumBoth == 0, FString::Printf(TEXT("our season: %d shows and %d matches: nobody is in the pool twice (%d), Mick Foley only under one name (%d)"),
			NumShows, NumMatches, NumTwice, NumBoth));
		Info(FString::Printf(TEXT("our season: %d scenes at the end of event 92, %d matches with somebody who is hurt already"), NumEndings, NumHurt));
		Check(NumEndings > NumAsked / 2 && NumHurt > 0, TEXT("our season: the end of a show knows who has won, and an attack before the match tells in it"));
		Check(NumTold == 0 && NumStories > 0, FString::Printf(TEXT("our season: %d of the stories that brought somebody have been told, and nobody says that something was unlocked (%d)"), NumStories, NumTold));
		Check(Seen.Contains(StoneCold) && Kinds.Contains(TEXT("MT_TLC")), TEXT("our season: Stone Cold and the TLC match are on the cards"));
		Info(FString::Printf(TEXT("our season: %d men on the cards, %d kinds of match, the credits %d times, rooms %d"), Seen.Num(), Kinds.Num(), NumFilms, NumRooms));
		for (const TPair<int32, TSet<int32>>& Y : Names)
		{
			Info(FString::Printf(TEXT("our season: year %d: Foley is %s"), Y.Key, *FString::JoinBy(Y.Value, TEXT(" "), [](int32 V) { return FString::FromInt(V); })));
		}
		TArray<FString> Sorted = Kinds.Array();
		Sorted.Sort();
		Info(TEXT("our season: ") + FString::Join(Sorted, TEXT(" ")));
	}
