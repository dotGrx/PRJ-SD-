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

	/** The gauges of a match that is skipped: Cross goes straight to WINNER, and it ends as if somebody had waited. Every kind of match that comes up in two seasons. */
	void TestSkippedMatches()
	{
		const USD2SeasonData* Data = USD2GameData::GetSeason();
		FSD2MenuArt Art;
		const USD2SeasonScreensData* Look = Art.Load() ? Art.LoadSeason() : nullptr;
		if (!Data || !Look)
		{
			Check(false, TEXT("our season: the screens of a skipped match are there"));
			return;
		}
		struct FSeen
		{
			int32 Frames = 0;
			FString AtTheEnd;
			bool bOver = false;
		};
		constexpr int32 Most = 20000, OfEachKind = 3;
		const FString Gauges = TEXT("phase=Gauges"), Winner = TEXT("phase=Winner"), Left = TEXT(", gauges ");
		auto GaugesOf = [&Left](const FString& State) { return State.Mid(State.Find(Left) + Left.Len()); };
		int32 NumScreens = 0, NumAlike = 0, NumRumbles = 0, NumQuick = 0, NumHeld = 0, NumOriginal = 0, NumPrompts = 0, NumNoScreen = 0, FramesWaited = 0, FramesWithCross = 0;
		TMap<FString, int32> Kinds;
		for (int32 Seed = 0; Seed < 2; ++Seed)
		{
			FOurSeason S(*Data, 40 + Seed, {});
			for (int32 n = 0; n < Data->NumShows(); ++n)
			{
				S.PlayShow([&]()
				{
					if (S.Show.GetStep() != ESD2ShowStep::Versus || !S.Show.IsSkipped())
					{
						return;
					}
					const FSD2SeasonMatchKind* Kind = S.Rules.KindOf(*S.Card.Now());
					if (++Kinds.FindOrAdd(Kind->Match.GetAssetName()) > OfEachKind)
					{
						return;
					}
					const FSD2Rng Before = S.Rng;
					// Press: which buttons are held in this frame
					auto Watch = [&](TFunctionRef<uint16(const FString&, int32)> Press)
					{
						FSeen Seen;
						S.Rng = Before;
						FSD2CardVersus Vs;
						FSD2MenuBackground Bg;
						TArray<ESD2MenuSound> Sounds;
						if (!Vs.Begin(Art, Look->Versus, Look->Bracket.Tournament, S.Rules, S.Show, FSD2MenuPad(), Bg))
						{
							return Seen;
						}
						Seen.AtTheEnd = Vs.DebugState();
						for (; !Vs.IsOver() && Seen.Frames < Most; ++Seen.Frames)
						{
							FSD2MenuCanvas C;
							const FString Was = Vs.DebugState();
							Vs.Tick(Press(Was, Seen.Frames), S.Show, Bg, C, Sounds);
							Seen.AtTheEnd = Vs.DebugState();
							NumPrompts += Was.Contains(Gauges) && Bg.Prompts == ESD2MenuPrompts::BelowNoBack ? 1 : 0;
						}
						Seen.bOver = Vs.IsOver() && !Vs.GoesBack();
						return Seen;
					};
					const FSeen Waited = Watch([](const FString&, int32) { return uint16(0); });
					if (Waited.Frames == 0)
					{
						++NumNoScreen;
						S.Rng = Before;
						return;
					}
					// pressed when the gauges are there, let go, pressed again
					int32 Pressed = -10, First = -1, Second = -1;
					const FSeen Cross = Watch([&](const FString& State, int32 Frame)
					{
						const bool bFirst = First < 0 && State.Contains(Gauges), bSecond = First >= 0 && Second < 0 && Frame > First + 4 && State.Contains(Winner);
						First = bFirst ? Frame : First;
						Second = bSecond ? Frame : Second;
						Pressed = bFirst || bSecond ? Frame : Pressed;
						return uint16(Frame < Pressed + 3 ? SD2Pad::Cross : 0);
					});
					// pressed while the men come in, and never let go
					int32 HeldToWinner = -1;
					const FSeen Held = Watch([&](const FString& State, int32 Frame)
					{
						HeldToWinner = HeldToWinner < 0 && State.Contains(Winner) ? Frame : HeldToWinner;
						return uint16(Frame >= 20 ? SD2Pad::Cross : 0);
					});
					FSeen Original;
					{
						const SD2::FOriginalScope Way(true);
						Original = Watch([&](const FString& State, int32 Frame) { return uint16(State.Contains(Gauges) && (Frame & 1) ? SD2Pad::Cross : 0); });
					}
					S.Rng = Before;
					const bool bRumble = Kind->Layout == ESD2CardLayout::Rumble;
					// (of thirty men the last four are there; with one of them left it is over, whoever the others are)
					const FString End = GaugesOf(Cross.AtTheEnd);
					TArray<FString> Each;
					End.ParseIntoArray(Each, TEXT(" "));
					const bool bOneLeft = Each.FilterByPredicate([](const FString& E) { return FCString::Atoi(*E) > 0; }).Num() == 1;
					const bool bAlike = Waited.bOver && Cross.bOver && (bRumble ? bOneLeft : Cross.AtTheEnd.Contains(Left) && End == GaugesOf(Waited.AtTheEnd));
					const bool bQuick = First > 0 && Second == First + 5 && Cross.Frames == Second + 1;
					const int32 Lights = Art->Versus.WinnerStays + (bRumble ? 0 : Art->Versus.WinnerFrames);
					const bool bHeld = Held.bOver && HeldToWinner > 0 && Held.Frames == HeldToWinner + Lights && HeldToWinner <= First + 1;
					const bool bOriginal = Original.bOver && Original.Frames == Waited.Frames;
					if (!bAlike || !bQuick || !bHeld || !bOriginal)
					{
						Info(FString::Printf(TEXT("skipped: %s: alike %d quick %d held %d original %d | waited %d: %s | Cross in %d and %d, %d: %s | held to %d, %d | original %d"), *Kind->Match.GetAssetName(),
							bAlike, bQuick, bHeld, bOriginal, Waited.Frames, *Waited.AtTheEnd, First, Second, Cross.Frames, *Cross.AtTheEnd, HeldToWinner, Held.Frames, Original.Frames));
					}
					++NumScreens;
					NumAlike += bAlike;
					NumQuick += bQuick;
					NumHeld += bHeld;
					NumOriginal += bOriginal;
					NumRumbles += bRumble;
					FramesWaited += Waited.Frames;
					FramesWithCross += Cross.Frames;
				});
				S.Show.CreditsAreShown();
			}
		}
		Check(Kinds.Num() > 20 && NumScreens > Kinds.Num() && NumRumbles > 0 && NumAlike == NumScreens, FString::Printf(TEXT("skipped: %d of %d matches (%d kinds, %d Royal Rumbles) end with Cross as they do for somebody who waits"),
			NumAlike, NumScreens, Kinds.Num(), NumRumbles));
		Check(NumQuick == NumScreens, FString::Printf(TEXT("skipped: %d of %d: Cross goes to WINNER in the next frame, and once more Cross ends it"), NumQuick, NumScreens));
		Check(NumHeld == NumScreens, FString::Printf(TEXT("skipped: %d of %d: a button that is held since before counts once, WINNER stays for its time"), NumHeld, NumScreens));
		Check(NumOriginal == NumScreens, FString::Printf(TEXT("skipped: %d of %d: with SD2's own ways Cross shortens no gauges"), NumOriginal, NumScreens));
		Check(NumPrompts > 0, FString::Printf(TEXT("skipped: the prompt for Cross is there with the gauges (%d frames)"), NumPrompts));
		TArray<FString> Sorted;
		Kinds.GetKeys(Sorted);
		Sorted.Sort();
		Info(FString::Printf(TEXT("skipped: %.1f s for somebody who waits, %.1f s with Cross; %d without a screen; %s"), FramesWaited / 60.0 / FMath::Max(1, NumScreens),
			FramesWithCross / 60.0 / FMath::Max(1, NumScreens), NumNoScreen, *FString::Join(Sorted, TEXT(" "))));
	}
