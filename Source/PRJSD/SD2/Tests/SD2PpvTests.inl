	// PRJ SD! - the rules of CREATE A P.P.V. against SmackDown! 2's own code (RE/tools/ppv_ref.py runs EXE/0003 in the interpreter):
	// the card a new one begins with, the audience's ratings, the best P.P.V.s and matches.
	// Part of SD2CombatTestCommandlet.cpp.

	static TArray<TSharedPtr<FJsonValue>> PpvLines(const FString& Part)
	{
		TArray<FString> Lines;
		TArray<TSharedPtr<FJsonValue>> Out;
		FFileHelper::LoadFileToStringArray(Lines, *SD2RecordedFile(FString::Printf(TEXT("work/replay/ppv_%s.txt"), *Part)));
		for (const FString& Line : Lines)
		{
			TSharedPtr<FJsonValue> V;
			if (!Line.IsEmpty() && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Line), V))
			{
				Out.Add(V);
			}
		}
		return Out;
	}

	/** SD2's 0x2E bytes of a match (0x80096150) */
	static FSD2CardMatch PpvMatch(const FSeasonBytes& B, int32 At, const FSeasonCodes& Codes)
	{
		FSD2CardMatch M;
		M.Kind = Codes.Kinds.IndexOfByPredicate([&B, At](const FIntPoint& K) { return K == FIntPoint(B.At(At), 0); });
		M.SetTitles(B.At(At + 1));
		for (int32 p = 0; p < FSD2CardMatch::NumPlaces; ++p)
		{
			M.Men[p].Result = ESD2CardResult(B.At(At + 2 + p));
			M.Men[p].Man = B.Man(At + 6 + p);
			M.Men[p].Side = B.At(At + 0xE + p);
			M.Men[p].Role = ESD2MatchRole(B.At(At + 0x12 + p));
			M.Men[p].Player = B.At(At + 0x1C + p) == 0 ? B.At(At + 0xA + p) : -1;
			M.Men[p].MaxStock = B.At(At + 0x20 + p);
			M.Men[p].StartStock = B.At(At + 0x24 + p);
			M.Men[p].Titles = B.At(At + 0x28 + p);
		}
		return M;
	}

	/** "" when they are the same */
	static FString PpvMatchesApart(const FSD2CardMatch& G, const FSD2CardMatch& W, const FSeasonCodes& Codes)
	{
		auto Text = [&Codes](const FSD2CardMatch& M)
		{
			FString Out = FString::Printf(TEXT("type %d titles %x"), Codes.Kinds.IsValidIndex(M.Kind) ? Codes.Kinds[M.Kind].X : -1, M.GetTitles());
			for (const FSD2CardMan& P : M.Men)
			{
				Out += P.Man < 0 ? FString(TEXT(" -")) : FString::Printf(TEXT(" %d(s%d r%d p%d %d/%d t%d %d)"), P.Man, P.Side, int32(P.Role), P.Player, P.StartStock, P.MaxStock, P.Titles, int32(P.Result));
			}
			return Out;
		};
		const FString A = Text(G), B = Text(W);
		return A == B ? FString() : FString::Printf(TEXT("%s instead of %s"), *A, *B);
	}

	void TestPpvCards(const FString& Part, const FSeasonCodes& Codes)
	{
		const USD2SeasonData* Season = USD2GameData::GetSeason();
		const USD2PpvData* Data = USD2GameData::GetPpv();
		const TArray<TSharedPtr<FJsonValue>> Lines = PpvLines(Part);
		if (!Season || !Data || Lines.IsEmpty())
		{
			Check(false, FString::Printf(TEXT("P.P.V.: %s (RE/tools/ppv_ref.py %s, DA_SD2_Ppv)"), Lines.IsEmpty() ? TEXT("no references") : TEXT("no data"), *Part));
			return;
		}
		FSeasonMemory Season0, Got;
		FSD2SeasonRules Reader(*Season, Season0.State, Season0.Card, Season0.Scene, Season0.Rankings, Season0.Teams, Season0.Unlocks, Season0.Rng);
		FSD2SeasonRules Rules(*Season, Got.State, Got.Card, Got.Scene, Got.Rankings, Got.Teams, Got.Unlocks, Got.Rng);
		TMap<FString, FSeasonBytes> Memory;
		for (const TCHAR* Name : { TEXT("card"), TEXT("rumble"), TEXT("scene") })
		{
			Memory.Add(Name, FSeasonBytes(FString()));
		}
		TArray<TSharedPtr<FJsonValue>> Now;
		for (int32 i = 0; i < 10; ++i)
		{
			Now.Add(MakeShared<FJsonValueNumber>(0));
		}
		int32 NumWrong = 0;
		FString First;
		for (int32 i = 0; i < Lines.Num(); ++i)
		{
			const FJsonObject& O = *Lines[i]->AsObject();
			for (const TCHAR* Name : { TEXT("season"), TEXT("things"), TEXT("rankings"), TEXT("history") })
			{
				FString Hex;
				if (O.TryGetStringField(Name, Hex))
				{
					Memory.Add(Name, FSeasonBytes(Hex));
				}
			}
			Season0.Read(Memory, Now, Codes, Reader);
			Got.Rankings = Season0.Rankings;
			Got.Unlocks = Season0.Unlocks;
			Got.Teams.Begin();
			Rules.LearnTeams();
			const TArray<TSharedPtr<FJsonValue>>& Before = O.GetArrayField(TEXT("before"));
			const TArray<TSharedPtr<FJsonValue>>& After = O.GetArrayField(TEXT("after"));
			Got.Rng.Index = uint8(Before[0]->AsNumber());
			Got.Rng.Lcg = uint32(int64(Before[1]->AsNumber()));
			SD2Ppv::BeginState(Got.State, Season0.State, Rules, *Data);
			Rules.MakeCardWithoutAStory(Data->Weights);
			const FSeasonBytes Card(O.GetStringField(TEXT("card")));
			FString Wrong = Got.Rng.Index == uint8(After[0]->AsNumber()) && Got.Rng.Lcg == uint32(int64(After[1]->AsNumber())) ? FString()
				: FString::Printf(TEXT(" random number %d instead of %d;"), Got.Rng.Index, int32(After[0]->AsNumber()));
			for (int32 m = FSD2SeasonCard::NumMatches - 1; m >= 0; --m)         // (in the order they are drawn)
			{
				FSD2CardMatch Is = Got.Card.Matches[m];
				const FSD2CardMatch Want = PpvMatch(Card, m * 0x2E, Codes);
				Is.Kind = Codes.Kinds.IsValidIndex(Is.Kind) ? Codes.Kinds.IndexOfByKey(FIntPoint(Codes.Kinds[Is.Kind].X, 0)) : Is.Kind;
				const FString Apart = PpvMatchesApart(Is, Want, Codes);
				Wrong += Apart.IsEmpty() ? FString() : FString::Printf(TEXT(" match %d: %s;"), m, *Apart);
			}
			if (!Wrong.IsEmpty())
			{
				++NumWrong;
				First += NumWrong <= 9 ? FString::Printf(TEXT("\n   card %d (from %d):%s"), i, int32(Before[0]->AsNumber()), *Wrong.Left(330)) : FString();
			}
		}
		Check(NumWrong == 0, FString::Printf(TEXT("P.P.V.: %d cards of a new one as SmackDown! 2 draws them, down to the random numbers, %d wrong%s"), Lines.Num(), NumWrong, *First));
	}

	void TestPpvRatings(const FSeasonCodes& Codes)
	{
		const USD2SeasonData* Season = USD2GameData::GetSeason();
		const USD2PpvData* Data = USD2GameData::GetPpv();
		const TArray<TSharedPtr<FJsonValue>> Lines = PpvLines(TEXT("ratings"));
		if (!Season || !Data || Lines.IsEmpty())
		{
			Check(false, TEXT("P.P.V.: no ratings to compare with (RE/tools/ppv_ref.py ratings)"));
			return;
		}
		int32 NumWrong[2] = {}, Num[2] = {}, NumMended = 0, NumNever = 0;
		FString First;
		for (const TSharedPtr<FJsonValue>& Line : Lines)
		{
			const TArray<TSharedPtr<FJsonValue>>& L = Line->AsArray();
			auto N = [&L](int32 i) { return int32(L[i]->AsNumber()); };
			FSD2CardMatch Match;
			Match.Kind = Codes.Kinds.IndexOfByKey(FIntPoint(N(0), 0));
			Match.SetTitles(N(1));
			const TArray<TSharedPtr<FJsonValue>>& Men = L[2]->AsArray();
			FSD2MatchOutcome How;
			How.Minutes = N(4);
			for (int32 p = 0; p < 4; ++p)
			{
				Match.Men[p].Man = Men.IsValidIndex(p) ? int32(Men[p]->AsNumber()) : -1;
				const TArray<TSharedPtr<FJsonValue>>& S = L[5]->AsArray()[p]->AsArray();
				FSD2MatchDeeds& D = How.Deeds.AddDefaulted_GetRef();
				D.HitsTaken = int32(S[0]->AsNumber());
				D.SpecialsUsed = int32(S[1]->AsNumber());
				D.BeatenWithASpecial = int32(S[2]->AsNumber());
				D.PinsLetGo = int32(S[3]->AsNumber());
				D.ThingsPickedUp = int32(S[4]->AsNumber());
			}
			const int32 Skipped = N(3);
			const FSD2SeasonMatchKind* Kind = Season->Matches.IsValidIndex(Match.Kind) ? &Season->Matches[Match.Kind] : nullptr;
			if (!Kind || !Data->Classes.ContainsByPredicate([Kind](const FSD2PpvMatchClass& C) { return C.Matches.Contains(Kind->Match); }))
			{
				++NumNever;                                              // (a type the season has no kind of match for, or a beauty contest: in no P.P.V., either)
				continue;
			}
			auto Rate = [&](bool bOriginal, int32& Place)
			{
				const SD2::FOriginalScope Way(bOriginal);
				FSD2Rng Rng;
				Rng.Index = uint8(N(6));
				const int32 Rating = SD2Ppv::Rate(*Data, *Season, Match, Skipped ? nullptr : &How, Rng);
				Place = Rng.Index;
				return Rating;
			};
			int32 Place = 0, Other = 0;
			const int32 Rating = Rate(true, Place);
			++Num[Skipped];
			if (Rating != N(7) || Place != N(8))
			{
				++NumWrong[Skipped];
				First = First.IsEmpty() ? FString::Printf(TEXT("; type %d titles %x, %d men, %s: %d instead of %d, random number %d instead of %d"), N(0), N(1), Men.Num(),
					Skipped ? TEXT("skipped") : TEXT("held"), Rating, N(7), Place, N(8)) : First;
			}
			NumMended += Rate(false, Other) != Rating;
		}
		Check(NumWrong[0] + NumWrong[1] == 0, FString::Printf(TEXT("P.P.V.: the audience's rating of %d matches that were held and %d that were skipped, %d and %d wrong%s (%d have a type that is in no P.P.V.)"),
			Num[0], Num[1], NumWrong[0], NumWrong[1], *First, NumNever));
		Check(NumMended > 0 && NumMended < Num[0], FString::Printf(TEXT("P.P.V.: whoever wins with a special move gets the points for it, not whoever loses with one (%d ratings are others)"), NumMended));
	}

	void TestPpvBests(const FSeasonCodes& Codes)
	{
		const USD2SeasonData* Season = USD2GameData::GetSeason();
		const USD2PpvData* Data = USD2GameData::GetPpv();
		const TArray<TSharedPtr<FJsonValue>> Lines = PpvLines(TEXT("bests"));
		if (!Season || !Data || Lines.Num() < 2)
		{
			Check(false, TEXT("P.P.V.: no best lists to compare with (RE/tools/ppv_ref.py bests)"));
			return;
		}
		FSD2PpvRecords Got;
		Got.Begin(*Data, *Season);
		int32 NumWrong = 0;
		FString First;
		auto Text = [](const FSeasonBytes& B, int32 At)
		{
			FString Out;
			for (int32 i = At; B.At(i) != 0; ++i)
			{
				Out.AppendChar(TCHAR(B.At(i)));
			}
			return Out;
		};
		for (int32 i = 0; i < Lines.Num(); ++i)
		{
			const FJsonObject& O = *Lines[i]->AsObject();
			if (i > 0)
			{
				const FSeasonBytes B(O.GetStringField(TEXT("card")));
				FSD2PpvState Ppv;
				FSD2SeasonCard Card;
				Ppv.Name = O.GetStringField(TEXT("name"));
				for (int32 m = 0; m < FSD2SeasonCard::NumMatches; ++m)
				{
					Card.Matches[m] = PpvMatch(B, m * 0x2E, Codes);
					Ppv.Ratings[m] = B.At(m * 0x2E + 0x18) | B.At(m * 0x2E + 0x19) << 8;
				}
				Got.Enter(Ppv, Card, *Data, *Season);
			}
			const FSeasonBytes Shows(O.GetStringField(TEXT("shows"))), Matches(O.GetStringField(TEXT("matches")));
			FString Wrong;
			for (int32 n = 0; n < 10; ++n)
			{
				const int32 S = 0x18 * n, M = 0x26 * n;
				if (!Got.Shows.IsValidIndex(n) || Got.Shows[n].Name != Text(Shows, S) || Got.Shows[n].Rating != (Shows.At(S + 0x14) | Shows.At(S + 0x15) << 8))
				{
					Wrong += FString::Printf(TEXT(" show %d;"), n);
				}
				if (!Got.Matches.IsValidIndex(n))
				{
					Wrong += FString::Printf(TEXT(" match %d;"), n);
					continue;
				}
				const FSD2PpvMatchRecord& R = Got.Matches[n];
				const FSD2CardMatch Is = R.Get(*Season);
				bool bSame = R.Show == Text(Matches, M) && R.Rating == (Matches.At(M + 0x14) | Matches.At(M + 0x15) << 8) && Codes.Kinds.IsValidIndex(Is.Kind)
					&& Codes.Kinds[Is.Kind].X == Matches.At(M + 0x16) && R.Number == Matches.At(M + 0x17) && Is.GetTitles() == Matches.At(M + 0x18);
				for (int32 p = 0; p < 4; ++p)
				{
					bSame &= Is.Men[p].Man == Matches.Man(M + 0x1D + p) && (Is.Men[p].Man < 0 || (int32(Is.Men[p].Result) == Matches.At(M + 0x19 + p) && Is.Men[p].Side == Matches.At(M + 0x21 + p)));
				}
				Wrong += bSame ? FString() : FString::Printf(TEXT(" match %d (%s %d, number %d, titles %x);"), n, *R.Show, R.Rating, R.Number, Is.GetTitles());
			}
			if (!Wrong.IsEmpty())
			{
				++NumWrong;
				First = First.IsEmpty() ? FString::Printf(TEXT("; show %d:%s"), i, *Wrong) : First;
			}
		}
		Check(NumWrong == 0, FString::Printf(TEXT("P.P.V.: the ten best P.P.V.s and matches, of a new game and after %d shows, %d wrong%s"), Lines.Num() - 1, NumWrong, *First));
	}

	void TestPpv()
	{
		const FSeasonCodes Codes;
		for (int32 i = 0; i < 4; ++i)
		{
			TestPpvCards(FString::Printf(TEXT("cards%d"), i), Codes);
		}
		TestPpvRatings(Codes);
		TestPpvBests(Codes);
	}
