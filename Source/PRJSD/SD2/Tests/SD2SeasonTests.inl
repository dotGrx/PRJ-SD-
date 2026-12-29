// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// The SEASON (included inside the SD2CombatTest commandlet's test class). Ground truth: RE/work/replay/season_*.txt, worked out by the game's own
// functions from the memory of a new game (RE/tools/season_ref.py): what they are given, and the memory afterwards.

	/** the memory of the season's program, as the references write it down */
	struct FSeasonBytes
	{
		TArray<uint8> Bytes;

		explicit FSeasonBytes(const FString& Hex)
		{
			Bytes.SetNumUninitialized(Hex.Len() / 2);
			Bytes.SetNum(HexToBytes(Hex, Bytes.GetData()));
		}
		int32 At(int32 i) const { return Bytes.IsValidIndex(i) ? Bytes[i] : 0; }
		/** a man; nobody = 0xFF */
		int32 Man(int32 i) const { return At(i) == 0xFF ? -1 : At(i); }
	};

	static TArray<TSharedPtr<FJsonObject>> SeasonLines(const TCHAR* Part)
	{
		TArray<FString> Lines;
		TArray<TSharedPtr<FJsonObject>> Out;
		FFileHelper::LoadFileToStringArray(Lines, *SD2RecordedFile(FString::Printf(TEXT("work/replay/season_%s.txt"), Part)));
		for (const FString& Line : Lines)
		{
			TSharedPtr<FJsonObject> O;
			if (!Line.IsEmpty() && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Line), O))
			{
				Out.Add(O);
			}
		}
		return Out;
	}

	/** 0x80093D48: seven counts, the men of the seven rankings with their flags, twenty teams. 0x80093C0C: the champions of the seven titles */
	static FSD2Rankings RankingsFromBytes(const FSeasonBytes& B, const FSeasonBytes& H)
	{
		FSD2Rankings R;
		R.Load();
		int32 At = 8;
		for (int32 c = 0; c < 7; ++c)
		{
			FSD2RankingTable& T = c == 6 ? R.Unranked : R.Tables[c];
			T.Ranked.Reset();
			for (int32 i = 0; i < B.At(c); ++i, At += 2)
			{
				FSD2RankedMan& M = T.Ranked.AddDefaulted_GetRef();
				M.Man = B.Man(At);
				M.bGuest = (B.At(At + 1) & 3) != 0;
				M.Wins = (B.At(At + 1) >> 2) & 7;
			}
		}
		R.TagTeams.Reset();
		for (int32 i = 0; i < 20; ++i)
		{
			FSD2RankedTeam& T = R.TagTeams.AddDefaulted_GetRef();
			T.First = B.Man(0xB2 + 3 * i);
			T.Second = B.Man(0xB3 + 3 * i);
			T.Wins = B.At(0xB4 + 3 * i);
		}
		for (int32 t = 0; t < 7; ++t)
		{
			// one man: 10 men, 10 defences, how many. Teams: 10 men, 10 partners, 10 defences, today's champions, how many
			FSD2TitleHistory& T = R.HistoryOf(t + 1);
			const int32 From = 0x18 * t;
			T.Count = H.At(From + (t == 6 ? 32 : 20));
			T.Reigns.Reset();
			for (int32 i = 0; i < FMath::Min(T.Count, 10); ++i)
			{
				FSD2TitleReign& Reign = T.Reigns.AddDefaulted_GetRef();
				Reign.First = H.Man(From + i);
				Reign.Second = t == 6 ? H.Man(From + 10 + i) : -1;
				Reign.Defences = H.At(From + (t == 6 ? 20 : 10) + i);
			}
			for (int32 i = T.Reigns.Num() - 1; i > 0; --i)
			{
				// (when a team without a rank wins the title, SD2 reads in front of its list of teams, FUN_800ce1d4: The Rock and The Rock would be the
				// champions, and what the real ones defend counts for them)
				if (T.Reigns[i].First == T.Reigns[i].Second)
				{
					T.Reigns[i - 1].Defences += T.Reigns[i].Defences;
					T.Reigns.RemoveAt(i);
					--T.Count;
				}
			}
		}
		return R;
	}

	static FString Describe(const FSD2RankingTable& T)
	{
		return FString::JoinBy(T.Ranked, TEXT(" "), [](const FSD2RankedMan& M) { return FString::Printf(TEXT("%d%s/%d"), M.Man, M.bGuest ? TEXT("g") : TEXT(""), M.Wins); });
	}

	/** what is not as it should be */
	static FString Apart(const FSD2Rankings& Got, const FSD2Rankings& Want)
	{
		FString Out;
		for (int32 c = 0; c < 7; ++c)
		{
			const FSD2RankingTable& G = c == 6 ? Got.Unranked : Got.Tables[c];
			const FSD2RankingTable& W = c == 6 ? Want.Unranked : Want.Tables[c];
			if (!(G == W))
			{
				Out += FString::Printf(TEXT("\n      ranking %d: %s\n         instead of %s"), c, *Describe(G), *Describe(W));
			}
		}
		auto Teams = [](const FSD2Rankings& R) { return FString::JoinBy(R.TagTeams, TEXT(" "), [](const FSD2RankedTeam& T) { return FString::Printf(TEXT("%d+%d/%d"), T.First, T.Second, T.Wins); }); };
		if (Got.TagTeams != Want.TagTeams)
		{
			Out += FString::Printf(TEXT("\n      teams %s\n         instead of %s"), *Teams(Got), *Teams(Want));
		}
		for (const FSD2TitleHistory& W : Want.Histories)
		{
			const FSD2TitleHistory* G = Got.Histories.FindByPredicate([&W](const FSD2TitleHistory& H) { return H.Title == W.Title; });
			auto Reigns = [](const FSD2TitleHistory& H) { return FString::Printf(TEXT("%d: "), H.Count) + FString::JoinBy(H.Reigns, TEXT(" "), [](const FSD2TitleReign& R) { return FString::Printf(TEXT("%d+%d/%d"), R.First, R.Second, R.Defences); }); };
			if (!G || !(*G == W))
			{
				Out += FString::Printf(TEXT("\n      history of title %d %s\n         instead of %s"), W.Title, G ? *Reigns(*G) : TEXT("-"), *Reigns(W));
			}
		}
		return Out;
	}

	static FSD2Rankings RankingsOf(const FJsonObject& O)
	{
		return RankingsFromBytes(FSeasonBytes(O.GetStringField(TEXT("rankings"))), FSeasonBytes(O.GetStringField(TEXT("history"))));
	}

	/** every match and every newcomer changes the rankings and the titles' histories as in SD2 */
	void TestRankings()
	{
		const TArray<TSharedPtr<FJsonObject>> Lines = SeasonLines(TEXT("rankings"));
		if (Lines.Num() < 2)
		{
			Info(TEXT("season: no RE/work/replay/season_rankings.txt (RE/tools/season_ref.py writes it)"));
			return;
		}
		// the kinds of match SD2's rankings know, by its number of the type (one row of the rules after the other)
		auto Counts = [](int32 Row) { return Row != 7 && Row != 39 && Row != 42; };
		FSD2Rankings R;
		R.Load();
		FString First = Apart(R, RankingsOf(*Lines[0]));
		Check(First.IsEmpty(), TEXT("season: the rankings and the champions of a new game are SD2's") + First);
		int32 NumMatches = 0, NumTitles = 0, NumWrong = 0, NumMen = 0, NumOutside = 0;
		First.Reset();
		// (the same for a match out of the menus: it is counted when the front end is there again)
		USD2MatchSetupSubsystem* Setup = NewObject<USD2MatchSetupSubsystem>(NewObject<UGameInstance>(GEngine));
		const TArray<const USD2MatchTypeData*> Types = USD2MatchTypeData::FindAll();
		FString Outside;
		for (int32 i = 1; i < Lines.Num(); ++i)
		{
			const FJsonObject& O = *Lines[i];
			FString What;
			if (O.HasField(TEXT("add")))
			{
				const int32 Man = O.GetIntegerField(TEXT("add"));
				R.Add(Man);
				What = FString::Printf(TEXT("%d comes into the game"), Man);
				++NumMen;
			}
			else
			{
				FSD2RankedMatch M;
				M.Titles = O.GetIntegerField(TEXT("titles"));
				M.Winner = O.GetIntegerField(TEXT("winner"));
				M.Result = ESD2MatchResult(O.GetIntegerField(TEXT("result")));
				M.bCounts = Counts(O.GetIntegerField(TEXT("type")));
				for (const TSharedPtr<FJsonValue>& V : O.GetArrayField(TEXT("men")))
				{
					const TArray<TSharedPtr<FJsonValue>>& A = V->AsArray();
					FSD2RankedMatch::FMan& Man = M.Men.AddDefaulted_GetRef();
					Man.Man = int32(A[0]->AsNumber());
					Man.Side = int32(A[1]->AsNumber());
					Man.bWrestles = A[2]->AsNumber() == 0;
					Man.Titles = int32(A[3]->AsNumber());
					What += FString::Printf(TEXT(" %d(%d%s%s)"), Man.Man, Man.Side, Man.bWrestles ? TEXT("") : TEXT(" watches"), Man.Titles ? *FString::Printf(TEXT(" titles %x"), Man.Titles) : TEXT(""));
				}
				What = FString::Printf(TEXT("type %d, titles %x, place %d wins by %d:"), O.GetIntegerField(TEXT("type")), M.Titles, M.Winner, int32(M.Result)) + What;
				Setup->EditRankings() = R;
				Setup->Entrants.Reset();
				for (const FSD2RankedMatch::FMan& Man : M.Men)
				{
					FSD2MatchEntrant& E = Setup->Entrants.AddDefaulted_GetRef();
					E.Wrestler = const_cast<USD2WrestlerData*>(USD2GameData::GetSeason()->FindPerson(Man.Man));
					E.Team = Man.Side;
					E.Role = Man.bWrestles ? ESD2MatchRole::Wrestler : ESD2MatchRole::Manager;
					E.TitleFlags = Man.Titles;
				}
				const USD2MatchTypeData* const* Type = Types.FindByPredicate([&M](const USD2MatchTypeData* T) { return T->bCountsForRankings == M.bCounts; });
				Setup->Rules.Type = Type ? *Type : nullptr;
				Setup->Rules.TitleMask = M.Titles;
				Setup->Outcome.Result = M.Result;
				Setup->Outcome.Winner = M.Winner;
				Setup->CountForRankings();
				R.AfterMatch(M);
				const FString Other = Apart(Setup->GetRankings(), R);
				Outside += Other.IsEmpty() || ++NumOutside > 2 ? FString() : FString::Printf(TEXT("\n    line %d, %s%s"), i + 1, *What, *Other);
				++NumMatches;
				NumTitles += M.Titles != 0;
			}
			const FSD2Rankings Want = RankingsOf(O);
			const FString Wrong = Apart(R, Want);
			if (!Wrong.IsEmpty())
			{
				First += ++NumWrong <= 4 ? FString::Printf(TEXT("\n    line %d, %s%s"), i + 1, *What, *Wrong) : FString();
				R = Want;                                           // (the next one starts right again)
			}
		}
		Check(NumWrong == 0, FString::Printf(TEXT("season: rankings, teams and histories after %d matches (%d of them for titles) and %d newcomers are SD2's, %d wrong%s"),
			NumMatches, NumTitles, NumMen, NumWrong, *First));
		Check(NumOutside == 0, TEXT("season: the same matches out of the menus change them in the same way") + Outside);
	}

	/** what a season wins is there for every match: wrestlers, kinds of match, arenas, the film */
	void TestUnlocks()
	{
		FSD2Unlocks& Won = GEngine->GetEngineSubsystem<USD2DataSubsystem>()->Unlocks;
		const FSD2Unlocks Before = Won;
		const USD2RosterData* Roster = USD2GameData::GetRoster();
		const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
		const USD2SeasonData* Data = USD2GameData::GetSeason();
		if (!Roster || !Catalog || !Data)
		{
			return;
		}
		TArray<const USD2MatchMenu*> Menus;
		TArray<FAssetData> Found;
		FAssetRegistryModule::GetRegistry().GetAssetsByClass(USD2MatchMenu::StaticClass()->GetClassPathName(), Found);
		Algo::Transform(Found, Menus, [](const FAssetData& A) { return CastChecked<USD2MatchMenu>(A.GetAsset()); });
		USD2FrontEndData* Look = USD2GameData::Get()->FrontEnd.LoadSynchronous();
		if (!Look)
		{
			return;
		}
		auto Offered = [&]()
		{
			int32 Men = 0, Kinds = 0, Rooms = 0;
			for (const FSD2RosterEntry& E : Roster->Wrestlers)
			{
				Men += Roster->CanBePicked(E) ? 1 : 0;
			}
			for (const USD2MatchMenu* Menu : Menus)
			{
				Kinds += Menu->Entries.FilterByPredicate([&](const FSD2MatchMenuEntry& E) { return !E.UnlockedBy.IsNone() && USD2GameData::IsUnlocked(E.UnlockedBy); }).Num();
			}
			for (int32 i = 0; i < Catalog->Arenas.Num(); ++i)
			{
				Rooms += Catalog->IsOffered(i) ? 1 : 0;
			}
			return FString::Printf(TEXT("%d wrestlers, %d matches, %d arenas, %d words in OPTIONS"), Men, Kinds, Rooms, Look->Options.GetEntries().Num());
		};
		Won = FSD2Unlocks();
		const FString AtFirst = Offered();
		const bool bShut = !Catalog->IsUnlocked();
		FString Ours;
		{
			const SD2::FOriginalScope Port(false);
			Ours = Offered();
		}
		Algo::Transform(Data->LockedWrestlers, Won.Wrestlers, [](const TSoftObjectPtr<USD2WrestlerData>& W) { return W.LoadSynchronous()->Number; });
		Algo::Transform(Data->Extras, Won.Extras, [](const FSD2SeasonExtra& E) { return E.Name; });
		const FString InTheEnd = Offered();
		Check(AtFirst != InTheEnd && bShut && Catalog->IsUnlocked() && Ours == InTheEnd,
			FString::Printf(TEXT("season: with SD2's locks a new game offers %s, a season that has won everything %s; the port offers that from the start"), *AtFirst, *InTheEnd));
		Won = Before;
	}

	// ------------------------------------------------------------------------------------------ whole seasons

	/** SD2's codes as the port's structs, and what its bits are called here (RE/tools/ue_season.py) */
	struct FSeasonCodes
	{
		TArray<FSD2SeasonPerson> People;
		TArray<FSD2SeasonCondition> Conditions;
		TArray<TArray<FSD2SeasonCommand>> Scripts;
		/** kinds of match as the card has them: the type, the bits of the titles at stake */
		TArray<FIntPoint> Kinds;
		/** the bits of 0x80093886; the places of the bits from 0x80092000 on */
		TMap<int32, FName> Unlocks;
		TMap<int32, FName> Things;

		FSeasonCodes()
		{
			FString Text;
			TSharedPtr<FJsonObject> O;
			if (!FFileHelper::LoadFileToString(Text, *SD2RecordedFile(TEXT("work/replay/season_codes.json")))
				|| !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), O))
			{
				return;
			}
			auto Read = [](const TSharedPtr<FJsonValue>& V, auto& Out)
			{
				FJsonObjectConverter::JsonObjectToUStruct(V->AsObject().ToSharedRef(), &Out);
			};
			for (int32 c = 0; c < 256; ++c)
			{
				const FString Key = FString::FromInt(c);
				Read(O->GetObjectField(TEXT("people"))->GetField<EJson::Object>(Key), People.AddDefaulted_GetRef());
				Read(O->GetObjectField(TEXT("conditions"))->GetField<EJson::Object>(Key), Conditions.AddDefaulted_GetRef());
				TArray<FSD2SeasonCommand>& Script = Scripts.AddDefaulted_GetRef();
				for (const TSharedPtr<FJsonValue>& V : O->GetObjectField(TEXT("scripts"))->GetArrayField(Key))
				{
					Read(V, Script.AddDefaulted_GetRef());
				}
			}
			const TSharedPtr<FJsonObject> K = O->GetObjectField(TEXT("kinds"));
			for (int32 i = 0; i < K->Values.Num(); ++i)
			{
				const TArray<TSharedPtr<FJsonValue>>& A = K->GetArrayField(FString::FromInt(i));
				Kinds.Emplace(int32(A[0]->AsNumber()), int32(A[1]->AsNumber()));
			}
			for (const TPair<const TCHAR*, TMap<int32, FName>*>& Names : { MakeTuple(TEXT("unlocks"), &Unlocks), MakeTuple(TEXT("things"), &Things) })
			{
				for (const auto& P : O->GetObjectField(Names.Key)->Values)
				{
					Names.Value->Add(FCString::Atoi(*FString(P.Key)), FName(P.Value->AsString()));
				}
			}
		}
	};

	/** a season at some moment, as the port has it */
	struct FSeasonMemory
	{
		FSD2SeasonState State;
		FSD2SeasonCard Card;
		FSD2SeasonScene Scene;
		FSD2Rankings Rankings;
		FSD2Teams Teams;
		FSD2Unlocks Unlocks;
		FSD2Rng Rng;

		/** what is saved goes through a save game, everything it is made of is thrown away meanwhile */
		bool SaveAndLoad()
		{
			USD2GameSave* Save = NewObject<USD2GameSave>();
			Save->State = State;
			Save->Rankings = Rankings;
			Save->Unlocks = Unlocks;
			TArray<uint8> File;
			const bool bWritten = UGameplayStatics::SaveGameToMemory(Save, File);
			const USD2GameSave* Loaded = Cast<USD2GameSave>(UGameplayStatics::LoadGameFromMemory(File));
			State = FSD2SeasonState();
			Rankings = FSD2Rankings();
			Unlocks = FSD2Unlocks();
			if (Loaded)
			{
				State = Loaded->State;
				Rankings.GoOnFrom(Loaded->Rankings);
				Unlocks = Loaded->Unlocks;
			}
			return bWritten && Loaded;
		}

		/** SD2's memory: the parts of it by their names, and the numbers that stand elsewhere (season_ref.py, REGIONS and Chain.put) */
		void Read(const TMap<FString, FSeasonBytes>& Memory, const TArray<TSharedPtr<FJsonValue>>& Now, const FSeasonCodes& Codes, const FSD2SeasonRules& Rules)
		{
			const FSeasonBytes& S = Memory[TEXT("season")];
			State.Event = S.At(0x4E) | S.At(0x4F) << 8;
			State.Reason = Codes.Conditions[S.At(0x50)];
			State.Show = S.At(0x51);
			State.Year = S.At(0x52);
			State.Month = S.At(0x53);
			State.Created.Reset();
			State.Players.SetNum(FSD2SeasonState::MaxPlayers);
			State.Roles.SetNum(FSD2SeasonState::NumRoles);
			for (int32 i = 0; i < 4; ++i)
			{
				State.Players[i] = S.Man(0x56 + i);
				State.Roles[i] = S.Man(0x5B + i);
				State.Roles[4 + i] = S.Man(0x62 + i);
			}
			State.Story = S.At(0x60);
			State.KingOfTheRing = S.Man(0x68);
			State.RumbleWinner = S.Man(0x69);
			State.Pool.Reset();
			Unlocks = FSD2Unlocks();
			for (int32 i = 0; i < Rules.NumMen(); ++i)
			{
				if (i < 16)
				{
					const int32 Bit = 1 << i;
					const int32 Bits = S.At(0x54) | S.At(0x55) << 8;
					if (Bits & Bit)
					{
						State.Created.Add(i);
					}
				}
				FSD2SeasonStanding& P = State.Pool.AddDefaulted_GetRef();
				P.Man = S.At(i);
				const int32 Index = Rules.IndexOf(P.Man);
				const int32 Streak = Index == INDEX_NONE ? 0 : S.At(0x70 + Index / 2) >> (Index & 1 ? 0 : 4) & 15;
				P.Wins = Streak & 3;
				P.Losses = Streak >> 2;
				const int32 Man = Rules.NumberOf(i);
				const FSD2RosterEntry* E = USD2GameData::GetRoster()->Wrestlers.FindByPredicate([Man](const FSD2RosterEntry& X)
					{ return X.Wrestler && X.Wrestler->Number == Man; });
				if (E && !E->bUnlocked && S.At(0xAC + Man / 8) >> (Man & 7) & 1)
				{
					Unlocks.Wrestlers.Add(Man);
				}
			}
			const int32 Bits = S.At(0xBA) | S.At(0xBB) << 8;
			for (const TPair<int32, FName>& P : Codes.Unlocks)
			{
				if ((Bits & P.Key) == P.Key)
				{
					Unlocks.Extras.Add(P.Value);
				}
			}
			const FSeasonBytes& T = Memory[TEXT("things")];
			for (const TPair<int32, FName>& P : Codes.Things)
			{
				if (T.At(P.Key / 8) >> (P.Key & 7) & 1)
				{
					Unlocks.Extras.Add(P.Value);
				}
			}
			Rankings = RankingsFromBytes(Memory[TEXT("rankings")], Memory[TEXT("history")]);

			const FSeasonBytes& C = Memory[TEXT("card")];
			for (int32 m = 0; m < FSD2SeasonCard::NumMatches; ++m)
			{
				const int32 Row = 0x2E * m;
				FSD2CardMatch& Match = Card.Matches[m];
				Match.Kind = Codes.Kinds.IndexOfByKey(FIntPoint(C.At(Row), C.At(Row + 1)));
				Match.Title = C.At(Row + 1) == 0 ? 0 : FMath::FloorLog2(C.At(Row + 1)) + 1;
				Match.Result = ESD2MatchResult(C.At(Row + 0x2C));
				for (int32 p = 0; p < FSD2CardMatch::NumPlaces; ++p)
				{
					FSD2CardMan& M = Match.Men[p];
					M.Man = C.Man(Row + 6 + p);
					M.Side = C.At(Row + 0xE + p);
					M.Role = ESD2MatchRole(C.At(Row + 0x12 + p));
					M.Player = C.At(Row + 0x1C + p) == 0 ? C.At(Row + 0xA + p) : -1;
					M.Result = ESD2CardResult(C.At(Row + 2 + p));
					M.MaxStock = C.At(Row + 0x20 + p);
					M.StartStock = C.At(Row + 0x24 + p);
					M.Titles = C.At(Row + 0x28 + p);
				}
			}
			Card.Rumble.Reset();
			for (int32 i = 0; i < FSD2SeasonCard::RumbleMen; ++i)
			{
				Card.Rumble.Add(Memory[TEXT("rumble")].Man(i));
			}
			auto N = [&Now](int32 i) { return int32(int64(Now[i]->AsNumber())); };
			Card.Match = N(0);
			Card.bSceneShown = N(1) != 0;
			Card.Result = ESD2MatchResult(N(2));
			Card.WinnersPlace = N(3);
			Card.LosersPlace = N(4);
			Card.Winner = N(5);
			Card.Loser = N(6);
			Card.Booking = N(7);
			Rng.Index = uint8(N(8));
			Rng.Lcg = uint32(int64(Now[9]->AsNumber()));

			const FSeasonBytes& X = Memory[TEXT("scene")];
			for (int32 i = 0; i < FSD2SeasonScene::NumPeople; ++i)
			{
				Scene.People[i] = X.Man(2 + i);
			}
			Scene.bSecondCamera = X.At(0x18) != 0;
			State.Answer = X.At(0x19) & 15;
		}
	};

	/** what is not as it should be. bCard: a show is on */
	static FString Apart(const FSeasonMemory& Got, const FSeasonMemory& Want, const FSeasonCodes& Codes, bool bCard = true)
	{
		FString Out;
		auto Diff = [&Out](const FString& What, int32 G, int32 W)
		{
			Out += G == W ? FString() : FString::Printf(TEXT(" %s %d instead of %d;"), *What, G, W);
		};
		// a byte: nobody is 0xFF
		auto Man = [&Diff](const FString& What, int32 G, int32 W) { Diff(What, G & 0xFF, W & 0xFF); };
		const FSD2SeasonState& G = Got.State;
		const FSD2SeasonState& W = Want.State;
		Diff(TEXT("event"), G.Event, W.Event);
		if (!FSD2SeasonCondition::StaticStruct()->CompareScriptStruct(&G.Reason, &W.Reason, PPF_None))
		{
			Out += FString::Printf(TEXT(" reason %s %d instead of %s %d;"), *UEnum::GetValueAsString(G.Reason.Kind), G.Reason.Number,
				*UEnum::GetValueAsString(W.Reason.Kind), W.Reason.Number);
		}
		Diff(TEXT("show"), G.Show, W.Show);
		Diff(TEXT("year"), G.Year, W.Year);
		Diff(TEXT("month"), G.Month, W.Month);
		Diff(TEXT("story"), G.Story, W.Story);
		Diff(TEXT("answer"), G.Answer, W.Answer);
		Man(TEXT("king"), G.KingOfTheRing, W.KingOfTheRing);
		Man(TEXT("rumble's winner"), G.RumbleWinner, W.RumbleWinner);
		Diff(TEXT("created men"), G.Created.Num(), W.Created.Num());
		for (int32 i = 0; i < FSD2SeasonState::NumRoles; ++i)
		{
			Man(TEXT("role ") + UEnum::GetValueAsString(ESD2SeasonRole(i)).RightChop(16), G.Roles[i], W.Roles[i]);
			if (i < FSD2SeasonState::MaxPlayers)
			{
				Man(FString::Printf(TEXT("player %d"), i), G.Players[i], W.Players[i]);
			}
		}
		for (int32 i = 0, n = 0; i < W.Pool.Num() && n < 4; ++i)
		{
			if (!G.Pool.IsValidIndex(i) || !(G.Pool[i] == W.Pool[i]))
			{
				const FSD2SeasonStanding P = G.Pool.IsValidIndex(i) ? G.Pool[i] : FSD2SeasonStanding();
				Out += FString::Printf(TEXT(" pool %d: %d (%d %d) instead of %d (%d %d);"), i, P.Man, P.Wins, P.Losses, W.Pool[i].Man, W.Pool[i].Wins, W.Pool[i].Losses);
				++n;
			}
		}
		for (int32 m = 0; m < FSD2SeasonCard::NumMatches && bCard; ++m)
		{
			const FSD2CardMatch& A = Got.Card.Matches[m];
			const FSD2CardMatch& B = Want.Card.Matches[m];
			const FString At = FString::Printf(TEXT("match %d "), m);
			const FIntPoint Kind = Codes.Kinds.IsValidIndex(A.Kind) ? Codes.Kinds[A.Kind] : FIntPoint(-1, -1);
			const FIntPoint KindB = Codes.Kinds.IsValidIndex(B.Kind) ? Codes.Kinds[B.Kind] : FIntPoint(-1, -1);
			Diff(At + TEXT("type"), Kind.X, KindB.X);
			Diff(At + TEXT("titles"), Kind.Y, KindB.Y);
			Diff(At + TEXT("title"), A.Title, B.Title);
			Diff(At + TEXT("result"), int32(A.Result), int32(B.Result));
			for (int32 p = 0; p < FSD2CardMatch::NumPlaces; ++p)
			{
				const FSD2CardMan& X = A.Men[p];
				const FSD2CardMan& Y = B.Men[p];
				const FString Place = At + FString::Printf(TEXT("man %d "), p);
				Man(Place, X.Man, Y.Man);
				if (Y.Man < 0)
				{
					continue;                                                // (what an empty place says)
				}
				Diff(Place + TEXT("side"), X.Side, Y.Side);
				Diff(Place + TEXT("role"), int32(X.Role), int32(Y.Role));
				// (a story's match of one on two: SD2 gives out the pads in the order of the men, so that the empty place gets the player's.
				// The port gives it to the player's man)
				int32 Order = 0;
				for (int32 q = 0; q < p; ++q)
				{
					Order += B.Men[q].Man >= 0;
				}
				if (Order == p || X.Player != B.Men[Order].Player)
				{
					Diff(Place + TEXT("player"), X.Player, Y.Player);
				}
				Diff(Place + TEXT("result"), int32(X.Result), int32(Y.Result));
				Diff(Place + TEXT("start stock"), X.StartStock, Y.StartStock);
				Diff(Place + TEXT("max stock"), X.MaxStock, Y.MaxStock);
				Diff(Place + TEXT("titles"), X.Titles, Y.Titles);
			}
		}
		const FSD2SeasonCard& A = Got.Card;
		const FSD2SeasonCard& B = Want.Card;
		if (bCard)
		{
			Diff(TEXT("the match"), A.Match, B.Match);
			Diff(TEXT("scene shown"), A.bSceneShown, B.bSceneShown);
			Diff(TEXT("result"), int32(A.Result), int32(B.Result));
			Diff(TEXT("winner's place"), A.WinnersPlace, B.WinnersPlace);
			Diff(TEXT("loser's place"), A.LosersPlace, B.LosersPlace);
			Diff(TEXT("winner"), A.Winner, B.Winner);
			Diff(TEXT("loser"), A.Loser, B.Loser);
			Diff(TEXT("booking"), A.Booking, B.Booking);
		}
		constexpr int32 RoyalRumble = 7;
		const int32 Last = B.Matches[FSD2SeasonCard::NumMatches - 1].Kind;
		for (int32 i = 0; bCard && i < FSD2SeasonCard::RumbleMen && Codes.Kinds.IsValidIndex(Last) && Codes.Kinds[Last].X == RoyalRumble; ++i)
		{
			Man(FString::Printf(TEXT("rumble %d"), i), A.Rumble.IsValidIndex(i) ? A.Rumble[i] : -1, B.Rumble[i]);
		}
		for (int32 i = 0; i < FSD2SeasonScene::NumPeople; ++i)
		{
			// (event 42 sends a code instead of a man: he comes out as created superstar 1, whom there is not. The port sends whom it means)
			constexpr int32 OfCode = 201;
			if (Want.Scene.People[i] != OfCode)
			{
				Man(FString::Printf(TEXT("person %d"), i), Got.Scene.People[i], Want.Scene.People[i]);
			}
		}
		Diff(TEXT("camera"), Got.Scene.bSecondCamera, Want.Scene.bSecondCamera);
		Diff(TEXT("random index"), Got.Rng.Index, Want.Rng.Index);
		Diff(TEXT("random seed"), int32(Got.Rng.Lcg), int32(Want.Rng.Lcg));
		for (const int32 M : TSet<int32>(Got.Unlocks.Wrestlers).SymmetricDifference(TSet<int32>(Want.Unlocks.Wrestlers)))
		{
			Out += FString::Printf(TEXT(" %d is %s;"), M, Want.Unlocks.Wrestlers.Contains(M) ? TEXT("locked") : TEXT("unlocked"));
		}
		for (const FName& M : TSet<FName>(Got.Unlocks.Extras).SymmetricDifference(TSet<FName>(Want.Unlocks.Extras)))
		{
			Out += FString::Printf(TEXT(" %s is %s;"), *M.ToString(), Want.Unlocks.Has(M) ? TEXT("locked") : TEXT("unlocked"));
		}
		return Out + Apart(Got.Rankings, Want.Rankings);
	}

	/** when a scene comes, by SD2's number: 3 n + 1 before match n, 3 n + 3 after it, 25 at the end of the show, 26 after that */
	static bool MomentOf(int32 When, ESD2SeasonMoment& Moment, int32& Match)
	{
		constexpr int32 End = 25;
		Match = When >= End ? 0 : (When - 1) / 3;
		Moment = When > End ? ESD2SeasonMoment::AfterShow : When == End ? ESD2SeasonMoment::EndOfShow
			: When % 3 == 1 ? ESD2SeasonMoment::BeforeMatch : ESD2SeasonMoment::AfterMatch;
		return When > 0;
	}

	static FSD2RankedMatch FightOf(const FJsonObject& O)
	{
		FSD2RankedMatch M;
		M.Titles = O.GetIntegerField(TEXT("titles"));
		M.Winner = O.GetIntegerField(TEXT("winner"));
		M.Result = ESD2MatchResult(O.GetIntegerField(TEXT("result")));
		M.bCounts = true;
		for (const TSharedPtr<FJsonValue>& V : O.GetArrayField(TEXT("men")))
		{
			const TArray<TSharedPtr<FJsonValue>>& A = V->AsArray();
			M.Men.Add({ int32(A[0]->AsNumber()), int32(A[1]->AsNumber()), A[2]->AsNumber() == 0, int32(A[3]->AsNumber()) });
		}
		return M;
	}

	/** every step of whole seasons, one after the other, from what SD2 had before it: the same comes out, down to the random numbers */
	void TestSeasonSteps(const FString& Part, const FSeasonCodes& Codes)
	{
		const USD2SeasonData* Data = USD2GameData::GetSeason();
		const TArray<TSharedPtr<FJsonObject>> Lines = SeasonLines(*Part);
		if (!Data || Lines.Num() < 2 || Codes.Kinds.Num() == 0)
		{
			Info(FString::Printf(TEXT("season: no RE/work/replay/season_%s.txt (RE/tools/season_ref.py writes it)"), *Part));
			return;
		}
		FSeasonMemory Got, Want;
		FSD2SeasonRules Rules(*Data, Got.State, Got.Card, Got.Scene, Got.Rankings, Got.Teams, Got.Unlocks, Got.Rng);
		Rules.RandomTracks = 5;                                              // (OPTIONS, BGM: RANDOM, as in a new game)
		Rules.bRunIns = USD2GameData::Get()->Options.bRunIns;
		TMap<FString, FSeasonBytes> Memory;
		TMap<FString, FIntPoint> Counts;                                     // how many of a kind of step there are, how many are wrong
		FString First;
		int32 NumWrong = 0;
		for (int32 i = 0; i < Lines.Num(); ++i)
		{
			const FJsonObject& O = *Lines[i];
			for (const TCHAR* Name : { TEXT("season"), TEXT("things"), TEXT("rankings"), TEXT("history"), TEXT("card"), TEXT("rumble"), TEXT("scene") })
			{
				FString Hex;
				if (O.TryGetStringField(Name, Hex))
				{
					Memory.Add(Name, FSeasonBytes(Hex));
				}
			}
			const FString Do = O.GetStringField(TEXT("do"));
			Want.Scene.Scene = Got.Scene.Scene;
			Got.Teams.Begin();
			Rules.LearnTeams();
			Want.Read(Memory, O.GetArrayField(TEXT("now")), Codes, Rules);
			auto Number = [&O](const TCHAR* Name) { int32 V = 0; O.TryGetNumberField(Name, V); return V; };
			const int32 Ret = Number(TEXT("ret"));
			const int32 Code = Number(TEXT("code"));
			FString Wrong, What = Do;
			auto Answers = [&Wrong](int32 G, int32 W) { Wrong += G == W ? FString() : FString::Printf(TEXT(" answers %d instead of %d;"), G, W); };
			bool bStep = true;
			if (Do == TEXT("NewSeason"))		{ Rules.Begin(); }
			else if (Do == TEXT("StartShow"))	{ What += FString::Printf(TEXT(" (event %d)"), Want.State.Event); Rules.StartShow(); }
			else if (Do == TEXT("NextShow"))	{ What += FString::Printf(TEXT(" (event %d)"), Got.State.Event); Rules.NextShow(); }
			else if (Do == TEXT("AfterShow"))	{ Rules.AfterShow(); }
			else if (Do == TEXT("SetUp"))		{ Rules.SetUp(); }
			else if (Do == TEXT("Decide"))		{ What += FString::Printf(TEXT(" (match %d, kind %d)"), Got.Card.Match, Got.Card.Now()->Kind); Rules.Decide(); }
			else if (Do == TEXT("PutResult"))	{ Rules.PutResult(); }
			else if (Do == TEXT("AfterMatch"))	{ Rules.AfterMatch(Number(TEXT("n"))); }
			else if (Do == TEXT("Load"))		{ Rules.Load(Number(TEXT("n"))); }
			else if (Do == TEXT("RunScene"))
			{
				What += TEXT(" ") + Got.Scene.Scene.ToString();
				Rules.RunScene();
				Want.Scene.Scene = NAME_None;
			}
			else if (Do == TEXT("Fight"))		{ Rules.Rankings.AfterMatch(FightOf(O)); }
			else if (Do == TEXT("Gauges"))		{ Rules.DrawHelpers(); }
			else if (Do == TEXT("Room"))
			{
				Rules.DrawHelpers();
				const int32 Type = Number(TEXT("type"));
				if (Type >= 0x12 && Type <= 0x18)
				{
					Answers(Rules.DrawRoom(), Number(TEXT("room")));
				}
			}
			else if (Do == TEXT("FindScene"))
			{
				ESD2SeasonMoment Moment;
				int32 Match = 0;
				What += FString::Printf(TEXT(" %d (event %d)"), Number(TEXT("when")), Got.State.Event);
				if (MomentOf(Number(TEXT("when")), Moment, Match))
				{
					Answers(Rules.FindScene(Moment, Match), Ret);
				}
				else
				{
					Rules.DealMissingRoles();
				}
				if (Ret == 1)
				{
					TArray<FName> Same;
					for (const TSharedPtr<FJsonValue>& V : O.GetArrayField(TEXT("row")))
					{
						Same.Add(*FString::Printf(TEXT("Scene_%d"), int32(V->AsNumber())));
					}
					Wrong += Same.Contains(Got.Scene.Scene) ? FString() : FString::Printf(TEXT(" %s instead of %s;"), *Got.Scene.Scene.ToString(), *Same[0].ToString());
					Want.Scene.Scene = Same[0];
				}
			}
			else if (Do == TEXT("WhoIs"))
			{
				What += FString::Printf(TEXT(" %02x at %d (event %d)"), Code, Number(TEXT("place")), Got.State.Event);
				Answers(Rules.WhoIs(Codes.People[Code], Number(TEXT("place"))), Ret);
			}
			else if (Do == TEXT("Condition"))
			{
				What += FString::Printf(TEXT(" %02x with %d"), Code, Number(TEXT("random")));
				Answers(Rules.Holds(Codes.Conditions[Code], Number(TEXT("random"))), Ret != 0);
			}
			else if (Do == TEXT("Script"))
			{
				What += FString::Printf(TEXT(" %02x"), Code);
				for (const FSD2SeasonCommand& C : Codes.Scripts[Code])
				{
					Rules.Run(C);
				}
			}
			else
			{
				bStep = false;                                               // (something from outside: a match, a player's choice)
			}
			if (!bStep)
			{
				Got = Want;
				continue;
			}
			Wrong += Apart(Got, Want, Codes);
			FIntPoint& Count = Counts.FindOrAdd(Do);
			++Count.X;
			if (!Wrong.IsEmpty())
			{
				++NumWrong;
				constexpr int32 Most = 12;
				First += ++Count.Y <= Most ? FString::Printf(TEXT("\n    line %d, %s:%s"), i + 1, *What, *Wrong.Left(1200)) : FString();
				Got = Want;                                                  // (the next one starts right again)
			}
		}
		FString Steps;
		for (const TPair<FString, FIntPoint>& P : Counts)
		{
			Steps += FString::Printf(TEXT(" %s %d%s"), *P.Key, P.Value.X, P.Value.Y ? *FString::Printf(TEXT(" (%d wrong)"), P.Value.Y) : TEXT(""));
		}
		Check(NumWrong == 0, FString::Printf(TEXT("season: every step of %s comes out as in SD2:%s%s"), *Part, *Steps, *First));
	}

	/** the same seasons in one go: the port finds its own way from screen to screen (FSD2SeasonShow), only what a player does and how a match
	 *  ends comes from the recording. Whenever somebody has to do something everything is as in SD2 */
	/** how a match, or a fight out of a scene, is set up: SD2's four slots, its rules and where it is (season_ref.py, held) */
	static FString ApartSetUp(const USD2MatchSetupSubsystem& Got, const FJsonObject& Want, const USD2SeasonData& Data)
	{
		const FSeasonBytes Slots(Want.GetStringField(TEXT("slots"))), RuleBytes(Want.GetStringField(TEXT("rules"))), Where(Want.GetStringField(TEXT("where")));
		FString Text;
		auto Is = [&Text](const TCHAR* What, int32 Have, int32 Should)
		{
			Text += Have == Should ? FString() : FString::Printf(TEXT(" %s %d instead of %d;"), What, Have, Should);
		};
		for (int32 i = 0; i < 4; ++i)
		{
			const int32 At = 12 * i, Man = Slots.At(At + 4);
			const FSD2MatchEntrant E = Got.Entrants.IsValidIndex(i) ? Got.Entrants[i] : FSD2MatchEntrant();
			const USD2WrestlerData* W = E.Wrestler.LoadSynchronous();
			const FString Place = FString::Printf(TEXT("man %d:"), i);
			Is(*(Place + TEXT(" is")), W ? W->Number : 0xFF, Data.FindPerson(Man) ? Man : 0xFF);
			if (W)
			{
				Is(*(Place + TEXT(" pad")), E.PadSlot, Slots.At(At) ? -1 : Slots.At(At + 3));
				Is(*(Place + TEXT(" part")), int32(E.Role), Slots.At(At + 1));
				Is(*(Place + TEXT(" side")), E.Team, Slots.At(At + 2));
				Is(*(Place + TEXT(" most specials")), E.MaxStock, Slots.At(At + 5));
				Is(*(Place + TEXT(" specials")), E.StartStock, Slots.At(At + 6));
				Is(*(Place + TEXT(" titles")), E.TitleFlags, Slots.At(At + 11));
			}
		}
		FSD2MatchRules Should = FSD2MatchRules::FromBlock(RuleBytes.Bytes);
		Should.Resolve();                                                // (as the match does at its start)
		Text += SD2SameRules(Got.Rules.Rules, SD2RuleBytes(Should)) ? FString() : FString::Printf(TEXT(" rules %s instead of %s;"), *Got.Rules.Rules.Describe(), *Should.Describe());
		Is(TEXT("arena"), Got.Rules.Arena, Where.At(0));
		Is(TEXT("home arena"), Got.Rules.HomeArena, Where.At(1));
		Is(TEXT("mat"), Got.Rules.Mat, Where.At(2));
		Is(TEXT("music"), Got.Rules.MusicTrack, Where.At(3));
		Is(TEXT("entrances"), Got.Rules.bEntrances ? 1 : 0, Where.At(0x22));
		Is(TEXT("charge speed"), Got.Rules.ChargeSpeed, Where.At(0x23));
		if (Want.GetIntegerField(TEXT("type")) != 0x6F)
		{
			// (a fight on the spot leaves the titles of the match that comes standing there. Nobody reads them)
			Is(TEXT("titles"), Got.Rules.TitleMask, Want.GetIntegerField(TEXT("titles")));
		}
		if (Got.Rumble.IsFor(Got.Rules.Type))
		{
			for (int32 i = 0; i < 26; ++i)
			{
				const USD2WrestlerData* W = Got.Rumble.Order.IsValidIndex(4 + i) ? Got.Rumble.Order[4 + i].Get() : nullptr;
				Is(TEXT("somebody who comes in"), W ? W->Number : -1, Where.At(4 + i));
			}
			for (int32 Pad = 0; Pad < 4; ++Pad)
			{
				const USD2WrestlerData* W = Got.Rumble.PlayersMen.IsValidIndex(Pad) ? Got.Rumble.PlayersMen[Pad].Get() : nullptr;
				Is(TEXT("a player's man"), W ? W->Number : 0xFF, Where.At(0x1E + Pad));
			}
		}
		return Text;
	}

	void TestSeasonWay(const FString& Part, const FSeasonCodes& Codes)
	{
		const USD2SeasonData* Data = USD2GameData::GetSeason();
		const TArray<TSharedPtr<FJsonObject>> Lines = SeasonLines(*Part);
		if (!Data || Lines.Num() < 2 || Codes.Kinds.Num() == 0)
		{
			return;
		}
		FSeasonMemory Got, Want;
		FSD2SeasonRules Rules(*Data, Got.State, Got.Card, Got.Scene, Got.Rankings, Got.Teams, Got.Unlocks, Got.Rng);
		Rules.RandomTracks = 5;
		Rules.bRunIns = USD2GameData::Get()->Options.bRunIns;
		FSD2SeasonShow Show(Rules);
		USD2MatchSetupSubsystem* Setup = NewObject<USD2MatchSetupSubsystem>(NewObject<UGameInstance>(GEngine));
		int32 NumSetUps = 0, NumHelpers = 0;
		TMap<FString, FSeasonBytes> Memory;
		TSet<FName> Rows;
		FString Wrong;
		int32 NumShows = 0, NumMatches = 0, NumScenes = 0, NumFights = 0, NumTimes = 0;
		bool bAsking = false, bOnceMore = false, bApart = false, bSaves = true;
		for (int32 i = 0; i < Lines.Num() && Wrong.IsEmpty(); ++i)
		{
			const FJsonObject& O = *Lines[i];
			const FString Do = O.GetStringField(TEXT("do"));
			auto Is = [&Do](const TCHAR* What) { return Do == What; };
			if (Got.Teams.Stables.IsEmpty() || Is(TEXT("New")))
			{
				Got.Teams.Begin();
				Rules.LearnTeams();
			}
			// (the reference has looked at codes in between, and has put everything back)
			bAsking = (bAsking || Is(TEXT("Ask"))) && !Is(TEXT("Asked"));
			const ESD2ShowStep Step = Show.GetStep();
			// (the match is set up when somebody has chosen MATCH or SKIP, and once more after the scene before it)
			const bool bChoice = Is(TEXT("SetUp")) && !bOnceMore;
			bOnceMore = bOnceMore && !Is(TEXT("SetUp"));
			const bool bOutside = !bAsking && (bChoice || Is(TEXT("New")) || Is(TEXT("Set")) || Is(TEXT("NewSeason")) || Is(TEXT("StartShow")) || Is(TEXT("Scene"))
				|| Is(TEXT("Back")) || Is(TEXT("Room")) || Is(TEXT("Match")) || Is(TEXT("AfterShow")));
			// a beauty contest nobody could be found for a scene of: SD2 begins a match that is none, the port lets somebody win
			const FSD2CardMatch* Now = Want.Card.Now();
			const FSD2SeasonMatchKind* Kind = Now ? Rules.KindOf(*Now) : nullptr;
			bApart |= !bAsking && (Is(TEXT("Back")) || Is(TEXT("Room"))) && Kind && !Kind->IsMatch();
			if (bOutside && i > 0 && !bApart)
			{
				// up to here
				Want.Card.bSceneShown &= !Is(TEXT("Match"));                 // (the bell)
				const bool bEnd = Step == ESD2ShowStep::None || (Step == ESD2ShowStep::Scene && Show.GetMoment() >= ESD2SeasonMoment::EndOfShow);
				Wrong = Apart(Got, Want, Codes, !bEnd);
				const ESD2ShowStep Next = Is(TEXT("Scene")) ? ESD2ShowStep::Scene : Is(TEXT("Back")) || Is(TEXT("Room")) ? ESD2ShowStep::Versus
					: Is(TEXT("Match")) ? ESD2ShowStep::Match : bChoice || Is(TEXT("AfterShow")) ? ESD2ShowStep::Card : ESD2ShowStep::None;
				Wrong += Step == Next ? FString() : FString::Printf(TEXT(" the step is %d instead of %d;"), int32(Step), int32(Next));
				Wrong += Next != ESD2ShowStep::Scene || Rows.Contains(Got.Scene.Scene) ? FString() : FString::Printf(TEXT(" shows %s;"), *Got.Scene.Scene.ToString());
				++NumTimes;
			}
			if (!Wrong.IsEmpty())
			{
				Wrong = FString::Printf(TEXT("\n    line %d, before %s (event %d, match %d):%s"), i + 1, *Do, Got.State.Event, Got.Card.Match, *Wrong.Left(1500));
				break;
			}
			for (const TCHAR* Name : { TEXT("season"), TEXT("things"), TEXT("rankings"), TEXT("history"), TEXT("card"), TEXT("rumble"), TEXT("scene") })
			{
				FString Hex;
				if (O.TryGetStringField(Name, Hex))
				{
					Memory.Add(Name, FSeasonBytes(Hex));
				}
			}
			Want.Read(Memory, O.GetArrayField(TEXT("now")), Codes, Rules);
			const TArray<TSharedPtr<FJsonValue>>* Row = nullptr;
			if (Is(TEXT("FindScene")) && O.TryGetArrayField(TEXT("row"), Row))
			{
				Rows.Reset();
				for (const TSharedPtr<FJsonValue>& V : *Row)
				{
					Rows.Add(*FString::Printf(TEXT("Scene_%d"), int32(V->AsNumber())));
				}
			}
			if (bApart && Is(TEXT("Next")))
			{
				Got = Want;
				bApart = false;
			}
			if (!bOutside || bApart)
			{
				continue;
			}
			if (Is(TEXT("New")) || Is(TEXT("Set")))
			{
				Got = Want;
			}
			else if (Is(TEXT("NewSeason")))
			{
				Rules.Begin();
			}
			else if (Is(TEXT("StartShow")))
			{
				// (saved and loaded in between: the season goes on from that)
				bSaves &= Got.SaveAndLoad();
				Show.Begin();
				++NumShows;
			}
			else if (bChoice)
			{
				Show.Choose(Lines[i + 1]->GetStringField(TEXT("do")) == TEXT("Decide"));
				++NumMatches;
			}
			else if (Is(TEXT("Scene")))
			{
				bOnceMore = Show.GetMoment() == ESD2SeasonMoment::BeforeMatch;
				Show.SceneIsOver(Want.State.Answer);
				++NumScenes;
				if (Show.GetStep() == ESD2ShowStep::Fight)
				{
					Show.SetUp(*Setup);
					Wrong = ApartSetUp(*Setup, O, *Data);
					++NumSetUps;
					Show.FightIsOver(Want.Card.Result, Want.Card.WinnersPlace, Want.Card.LosersPlace);
					++NumFights;
				}
			}
			else if (Is(TEXT("Back")))
			{
				Show.VersusIsOver(true);
			}
			else if (Is(TEXT("Room")))
			{
				Show.VersusIsOver();
				Show.SetUp(*Setup);
				Wrong = ApartSetUp(*Setup, O, *Data);
				++NumSetUps;
				NumHelpers += Setup->Entrants.FilterByPredicate([](const FSD2MatchEntrant& E) { return E.Role == ESD2MatchRole::ComesLater; }).Num();
			}
			else if (Is(TEXT("Match")))
			{
				Got.Rng = Want.Rng;                                          // (the match has drawn its own numbers)
				Show.MatchIsOver(Want.Card.Result, Want.Card.WinnersPlace, Want.Card.LosersPlace);
			}
			else if (Is(TEXT("AfterShow")))
			{
				Show.Leave();
			}
			if (!Wrong.IsEmpty())
			{
				Wrong = FString::Printf(TEXT("\n    line %d, %s (event %d, match %d) is set up wrong:%s"), i + 1, *Do, Got.State.Event, Got.Card.Match, *Wrong.Left(1500));
			}
			// (nobody does anything while the gauges of a skipped match fill: the recording says nothing of that screen)
			while (Show.GetStep() == ESD2ShowStep::Versus && Show.IsSkipped())
			{
				Show.BeginGauges();
				Show.VersusIsOver();
			}
		}
		Check(Wrong.IsEmpty(), FString::Printf(TEXT("season: the way through the %d shows of %s (%d matches, %d scenes, %d fights) is SD2's, %d times looked at%s"),
			NumShows, *Part, NumMatches, NumScenes, NumFights, NumTimes, *Wrong));
		Check(bSaves, FString::Printf(TEXT("season: %s is the same behind saving and loading before every show"), *Part));
		Info(FString::Printf(TEXT("season: %s: %d matches and fights are set up as SD2 does it, %d men run in"), *Part, NumSetUps, NumHelpers));
	}

	/** what STATUS, BELT RECORDS and RANKINGS stand on (their pictures: RE/tools/menu_capture/compare_season.py) */
	void TestSeasonPages()
	{
		// RE-ENTER: EXE/0005 0x800b3464
		FSD2Rankings R;
		R.Load();
		const FSD2Rankings Before = R;
		const int32 From = R.Tables[0].Title, To = R.Tables[1].Title;
		const FSD2RankedMan Man = R.Tables[0].Ranked[2];
		R.Tables[0].Ranked[2].Wins = 3;
		R.ReEnter(From, 2, To);
		const TArray<FSD2RankedMan>& Left = R.Tables[0].Ranked, & Joined = R.Tables[1].Ranked;
		TArray<FSD2RankedMan> Rest = Before.Tables[0].Ranked;
		Rest.RemoveAt(2);
		Check(Left == Rest, TEXT("season: whoever re-enters leaves his ranking, and all behind him move up"));
		Check(Joined.Num() == Before.Tables[1].Ranked.Num() + 1 && Joined.Last().Man == Man.Man && Joined.Last().Wins == 3 && Joined.Last().bGuest == Man.bGuest,
			TEXT("season: he is the last one of the other ranking and keeps his wins"));
		R.ReEnter(From, 1, 0);
		Check(R.Unranked.Ranked.Last().Man == Before.Tables[0].Ranked[1].Man, TEXT("season: he can go to those who have no ranking"));
		while (!R.IsFull(To))
		{
			R.Find(To)->Ranked.Add(FSD2RankedMan());
		}
		const FSD2Rankings Full = R;
		R.ReEnter(From, 0, To);
		R.ReEnter(From, 99, 0);
		R.ReEnter(From, 0, From);
		Check(R.Tables == Full.Tables && R.Unranked == Full.Unranked && Joined.Num() == USD2GameData::GetTitles()->Places, TEXT("season: nobody gets into a ranking that is full"));

		const USD2SeasonData* Data = USD2GameData::GetSeason();
		FSD2SeasonState State;
		FSD2SeasonCard Card;
		FSD2SeasonScene Scene;
		FSD2Teams Teams;
		Teams.Begin();
		FSD2Unlocks Unlocks;
		FSD2Rng Rng;
		FSD2SeasonRules Rules(*Data, State, Card, Scene, R, Teams, Unlocks, Rng);
		constexpr int32 TripleH = 3, Stephanie = 0x33;
		Check(Rules.PartnerOf(TripleH) == Stephanie && Rules.PartnerOf(Stephanie) < 0 && Rules.IsManager(Stephanie) && !Rules.IsManager(TripleH), TEXT("season: it is known who is whose manager"));

		FSD2MenuArt Art;
		const USD2SeasonScreensData* Screens = Art.Load() ? Art.LoadSeason() : nullptr;
		const TArray<FString> Ends = Screens ? Screens->Rankings.NumberEnds : TArray<FString>();
		FString Said;
		for (const int32 Number : { 1, 2, 3, 4, 10, 11, 12, 13, 20, 21, 22, 23, 111 })
		{
			Said += SD2Menu::Ordinal(Number, Ends) + TEXT(" ");
		}
		Check(Said == TEXT("1ST 2ND 3RD 4TH 10TH 11TH 12TH 13TH 20TH 21ST 22ND 23RD 111TH "), TEXT("season: the places are said right: ") + Said);
	}

	void TestSeason()
	{
		TestRankings();
		TestUnlocks();
		TestSeasonPages();
		const FSeasonCodes Codes;
		for (int32 i = 0; i < 8; ++i)
		{
			const FString Part = FString::Printf(TEXT("seasons%d"), i);
			TestSeasonSteps(Part, Codes);
			TestSeasonWay(Part, Codes);
		}
	}
