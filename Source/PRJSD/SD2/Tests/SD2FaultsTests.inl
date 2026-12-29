// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// What the port does where the original goes wrong (included inside the SD2CombatTest commandlet's test class). The numbers are those of
// RE/original_bugs.md; the groups run without sd2.OriginalFaults.

	/** a match for the rankings: who is on which side, who gets the decision, what is at stake */
	static FSD2RankedMatch RankedMatch(const FSD2Rankings& R, TConstArrayView<int32> First, TConstArrayView<int32> Second, int32 Winner, int32 Titles, bool bEverybodyForHimself = false)
	{
		FSD2RankedMatch M;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			for (const int32 Man : Side == 0 ? First : Second)
			{
				FSD2RankedMatch::FMan& X = M.Men.AddDefaulted_GetRef();
				X.Man = Man;
				X.Side = bEverybodyForHimself ? M.Men.Num() - 1 : Side;
				for (const FSD2RankingTable& T : R.Tables)
				{
					X.Titles |= (Titles >> (T.Title - 1) & 1) != 0 && R.Champion(T.Title) == Man ? 1 << (T.Title - 1) : 0;
				}
			}
		}
		M.Winner = M.Men.IndexOfByPredicate([Winner](const FSD2RankedMatch::FMan& X) { return X.Man == Winner; });
		M.Titles = Titles;
		M.Result = ESD2MatchResult::Pinfall;
		return M;
	}

	/** what is wrong with the rankings; empty = nothing */
	static FString WrongInRankings(FSD2Rankings& R)
	{
		TMap<int32, int32> Homes;
		auto Count = [&Homes](const FSD2RankingTable& T)
		{
			for (const FSD2RankedMan& M : T.Ranked)
			{
				Homes.FindOrAdd(M.Man) += M.bGuest ? 0 : 1;
			}
		};
		for (const FSD2RankingTable& T : R.Tables)
		{
			TSet<int32> Men;
			for (const FSD2RankedMan& M : T.Ranked)
			{
				bool bTwice = false;
				Men.Add(M.Man, &bTwice);
				if (bTwice)
				{
					return FString::Printf(TEXT("man %d is twice in the ranking of title %d"), M.Man, T.Title);
				}
			}
			const FSD2TitleHistory& H = R.HistoryOf(T.Title);
			if (T.Ranked.Num() > 0 && H.Reigns.Num() > 0 && H.Reigns.Last().First != T.Ranked[0].Man)
			{
				return FString::Printf(TEXT("title %d: %d is the first one, %d the champion of its history"), T.Title, T.Ranked[0].Man, H.Reigns.Last().First);
			}
			Count(T);
		}
		Count(R.Unranked);
		for (const TPair<int32, int32>& H : Homes)
		{
			if (H.Value != 1)
			{
				return FString::Printf(TEXT("man %d is at home in %d rankings"), H.Key, H.Value);
			}
		}
		const FSD2TitleHistory& Teams = R.HistoryOf(R.TeamTitle());
		if (R.TagTeams.Num() > R.Titles->Places || (R.TagTeams.Num() > 0 && !(R.TagTeams[0].First == Teams.Reigns.Last().First && R.TagTeams[0].Second == Teams.Reigns.Last().Second)))
		{
			return TEXT("the tag champions are not those of their history");
		}
		return FString();
	}

	static TSet<int32> MenIn(const FSD2Rankings& R)
	{
		TSet<int32> Men;
		auto AddAll = [&Men](const FSD2RankingTable& T) { for (const FSD2RankedMan& M : T.Ranked) { Men.Add(M.Man); } };
		for (const FSD2RankingTable& T : R.Tables)
		{
			AddAll(T);
		}
		AddAll(R.Unranked);
		return Men;
	}

	void TestOurRankings()
	{
		FSD2Rankings New;
		New.Load();
		if (!New.Titles || New.Tables.Num() < 2 || New.TagTeams.Num() < 8)
		{
			Check(false, TEXT("our rankings: their data is there"));
			return;
		}
		const int32 T1 = New.Tables[0].Title, T2 = New.Tables[1].Title;
		const int32 B1 = 1 << (T1 - 1), Team = 1 << (New.TeamTitle() - 1);
		const int32 Champion = New.ManAt(T1, 0), Fourth = New.ManAt(T1, 3), Fifth = New.ManAt(T1, 4);
		{
			FSD2Rankings R = New;                                          // R1: a singles title in a tornado tag match
			R.AfterMatch(RankedMatch(R, { Champion, New.ManAt(T2, 2) }, { New.ManAt(T2, 3), Fourth }, Fourth, B1));
			Check(R.Champion(T1) == Fourth && R.ManAt(T1, 1) == Champion && R.TagTeams == New.TagTeams && WrongInRankings(R).IsEmpty(),
				FString::Printf(TEXT("our rankings: a singles title won in a tornado tag match has a new holder, the tag teams stay (%s)"), *WrongInRankings(R)));
			FSD2Rankings K = New;
			K.AfterMatch(RankedMatch(K, { Champion, New.ManAt(T2, 2) }, { New.ManAt(T2, 3), Fourth }, New.ManAt(T2, 2), B1));
			Check(K.Champion(T1) == Champion && K.HistoryOf(T1).Reigns.Last().Defences == 1, TEXT("our rankings: his partner keeps the title for the champion"));
		}
		{
			FSD2Rankings R = New;                                          // R2: a team nobody has ranked beats the tag champions
			const FSD2RankedTeam Old = New.TagTeams[0];
			const int32 A = Champion, B = New.ManAt(T2, 0);
			R.AfterMatch(RankedMatch(R, { Old.First, Old.Second }, { A, B }, B, Team));
			Check(R.TagRank(A, B) == 0 && R.TagRank(Old.First, Old.Second) == 1 && R.TagTeams.Num() == New.TagTeams.Num() && WrongInRankings(R).IsEmpty(),
				TEXT("our rankings: a team without a rank that wins the tag title is the champion"));
		}
		{
			FSD2Rankings R = New;                                          // R3: he goes past his partner
			const int32 Sixth = New.ManAt(T1, 5), Second = New.ManAt(T1, 1);
			FSD2RankedMatch M = RankedMatch(R, { Sixth, Fifth }, { Second }, Sixth, 0);
			R.AfterMatch(M);
			const FSD2RankingTable* T = R.Find(T1);
			Check(T->Ranked[1].Man == Sixth && T->Ranked[1].Wins == 0 && T->Ranked[5].Man == Fifth && T->Ranked[5].Wins == 1,
				TEXT("our rankings: in a handicap the partner's win is his own, wherever he stands now"));
		}
		{
			FSD2Rankings R = New;                                          // R4: men of different rankings
			const int32 Stranger = New.ManAt(T2, 3);
			R.AfterMatch(RankedMatch(R, { Champion }, { Stranger }, Champion, B1));
			Check(R.Champion(T1) == Champion && R.RankingOf(T2) == New.RankingOf(T2), TEXT("our rankings: a title is defended against a man of another ranking: that ranking stays"));
			R.AfterMatch(RankedMatch(R, { Champion }, { Stranger }, Stranger, B1));
			Check(R.Champion(T1) == Stranger && R.ManAt(T1, 1) == Champion && !R.RankingOf(T2).Contains(Stranger) && WrongInRankings(R).IsEmpty(),
				FString::Printf(TEXT("our rankings: a man of another ranking wins it: he is the first of this one now (%s)"), *WrongInRankings(R)));
		}
		// whatever happens, everybody stays in the rankings, once, and the champions are those of the histories
		FString Wrong;
		int32 NumMatches = 0, NumChanges = 0;
		for (int32 Seed = 0; Seed < 40 && Wrong.IsEmpty(); ++Seed)
		{
			FRandomStream Luck(Seed);
			FSD2Rankings R = New;
			const TSet<int32> Everybody = MenIn(R);
			TArray<int32> All = Everybody.Array();
			All.Sort();
			for (int32 n = 0; n < 250 && Wrong.IsEmpty(); ++n, ++NumMatches)
			{
				TArray<int32> Men;
				const int32 NumFirst = 1 + Luck.RandHelper(2), NumSecond = 1 + Luck.RandHelper(NumFirst == 2 ? 2 : 3);
				const bool bTeams = Luck.RandHelper(6) == 0;
				if (bTeams)
				{
					Men = { R.TagTeams[0].First, R.TagTeams[0].Second };
				}
				while (Men.Num() < (bTeams ? 4 : NumFirst + NumSecond))
				{
					// champions more often than others
					Men.AddUnique(Luck.RandHelper(3) == 0 ? R.Champion(R.Tables[Luck.RandHelper(R.Tables.Num())].Title) : All[Luck.RandHelper(All.Num())]);
				}
				int32 Held = 0;
				for (const FSD2RankingTable& T : R.Tables)
				{
					Held |= Men.Contains(R.Champion(T.Title)) ? 1 << (T.Title - 1) : 0;
				}
				const int32 AtStake = bTeams ? Team : Luck.RandHelper(3) > 0 ? Held & (Luck.RandHelper(2) ? ~0 : 1 << Luck.RandHelper(6)) : 0;
				const int32 Split = bTeams ? 2 : NumFirst;
				const TArray<int32> First(Men.GetData(), Split), Second(Men.GetData() + Split, Men.Num() - Split);
				const bool bAlone = !bTeams && Men.Num() > 2 && Luck.RandHelper(2) == 0;
				const TArray<int32> Before = { R.Champion(T1), R.Champion(T2) };
				R.AfterMatch(RankedMatch(R, First, Second, Men[Luck.RandHelper(Men.Num())], AtStake, bAlone));
				NumChanges += R.Champion(T1) != Before[0] || R.Champion(T2) != Before[1];
				Wrong = WrongInRankings(R);
				const TSet<int32> Now = MenIn(R);
				Wrong = Wrong.IsEmpty() && (Now.Num() != Everybody.Num() || !Now.Includes(Everybody)) ? FString::Printf(TEXT("%s has gone or come"), *FString::JoinBy(Everybody.Difference(Now).Union(Now.Difference(Everybody)), TEXT(" "), [](int32 V) { return FString::FromInt(V); })) : Wrong;
				Wrong += Wrong.IsEmpty() ? FString() : FString::Printf(TEXT(" (season %d, match %d: %s, at stake %x)"), Seed, n, *FString::JoinBy(Men, TEXT(" "), [](int32 V) { return FString::FromInt(V); }), AtStake);
			}
		}
		Check(Wrong.IsEmpty() && NumChanges > 100, FString::Printf(TEXT("our rankings: %d matches by chance, two titles change hands %d times: %s"), NumMatches, NumChanges, Wrong.IsEmpty() ? TEXT("everybody is there once") : *Wrong));
	}
