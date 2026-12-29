// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// KING OF THE RING (included inside the SD2CombatTest commandlet's test class). Ground truth: six draws, ten skipped matches and nineteen
// pictures of the real game (RE/tools/kotr_capture/{draws,results,screens}.json) and its first match (kotr_first_match of the replay test).

	/** what the pictures in the recorded display lists are called here (RE/work/replay/menu_pictures.txt, made by RE/tools/ue_front_end.py) */
	struct FMenuPictureNames
	{
		TMap<FString, FString> Names;                                        // "CSEN/a6" -> "cs_A6_start_label"
		TSet<FString> Glowing;                                               // every texel can glow

		/** of a screen: "select" (the character select) or "menus" (all the others) */
		bool Load(const TCHAR* Screen)
		{
			TArray<FString> Lines;
			FFileHelper::LoadFileToStringArray(Lines, *SD2RecordedFile(TEXT("work/replay/menu_pictures.txt")));
			for (const FString& Line : Lines)
			{
				TArray<FString> Words;
				Line.ParseIntoArrayWS(Words);
				if (Words.Num() == 4 && Words[0] == Screen)
				{
					Names.Add(Words[1], Words[2]);
					if (Words[3] == TEXT("1"))
					{
						Glowing.Add(Words[2]);
					}
				}
			}
			return Names.Num() > 0;
		}

		FString Of(const FString& Recorded) const { return Names.FindRef(Recorded, Recorded); }

		static FString Of(const UTexture2D* Texture)
		{
			FString Name = Texture ? Texture->GetName() : TEXT("box");
			Name.RemoveFromStart(TEXT("T_SD2_FE_"));
			return Name;
		}
	};

	/** a frame of the menus as lines, one for each primitive, in the order they are drawn: recorded ones and the port's compare */
	struct FMenuPicture
	{
		static void Sprite(TArray<FString>& Out, const FString& Name, int32 X, int32 Y, int32 W, int32 H, uint32 Colour, int32 Semi)
		{
			// (a PS1 sprite is 256 lines high at most, the lower half of a longer one is drawn first)
			for (int32 At = (H - 1) / 256 * 256; At >= 0; At -= 256)
			{
				Out.Add(FString::Printf(TEXT("%s at %d,%d %dx%d %06x %d"), *Name, X, Y + At, W, FMath::Min(H - At, 256), Colour & 0xFFFFFF, Semi));
			}
		}

		static FString Quad(const int32 (&XY)[8], uint32 Colour, bool bRaw)
		{
			return FString::Printf(TEXT("quad %d,%d %d,%d %d,%d %d,%d %06x %s"), XY[0], XY[1], XY[2], XY[3], XY[4], XY[5], XY[6], XY[7], Colour & 0xFFFFFF,
				bRaw ? TEXT("raw") : TEXT("lit"));
		}

		/** a level or upright line is a flat box, for the port and here */
		static void Line(TArray<FString>& Out, FIntPoint A, FIntPoint B, uint32 Colour)
		{
			if (A.X > B.X)
			{
				Swap(A, B);
			}
			if (A.X != B.X && A.Y != B.Y)
			{
				Out.Add(FString::Printf(TEXT("line %d,%d %d,%d %06x"), A.X, A.Y, B.X, B.Y, Colour & 0xFFFFFF));
				return;
			}
			Sprite(Out, TEXT("box"), A.X, FMath::Min(A.Y, B.Y), B.X - A.X + 1, FMath::Abs(A.Y - B.Y) + 1, Colour, -1);
		}

		static TArray<FString> Of(const FSD2MenuCanvas& C)
		{
			// the ordering table: from the back to the front, at one depth the last one first
			TArray<int32> Order;
			for (int32 i = C.Prims.Num() - 1; i >= 0; --i)
			{
				Order.Add(i);
			}
			Order.StableSort([&C](int32 A, int32 B) { return C.Prims[A].Z > C.Prims[B].Z; });
			TArray<FString> Out;
			for (const int32 i : Order)
			{
				const FSD2MenuPrim& P = C.Prims[i];
				const bool bSemi = (P.Colour & SD2Menu::Semi) != 0, bRaw = (P.Colour & SD2Menu::Raw) != 0;
				if (P.bLine)
				{
					Line(Out, FIntPoint(P.PX[0], P.PY[0]), FIntPoint(P.PX[1], P.PY[1]), P.Colour);
				}
				else if (P.bPoly)
				{
					Out.Add(Quad({ int32(P.PX[0]), int32(P.PY[0]), int32(P.PX[1]), int32(P.PY[1]), int32(P.PX[2]), int32(P.PY[2]), int32(P.PX[3]), int32(P.PY[3]) }, P.Colour, bRaw));
				}
				else if (!P.Tex)
				{
					Sprite(Out, TEXT("box"), P.X, P.Y, P.W, P.H, P.Colour, bSemi ? 0 : -1);
				}
				else if (P.W != P.UW || P.H != P.VH)
				{
					const int32 X1 = P.X + P.W, Y1 = P.Y + P.H;
					Out.Add(Quad({ P.X, P.Y, X1, P.Y, P.X, Y1, X1, Y1 }, P.Colour, bRaw));
				}
				else
				{
					Sprite(Out, FMenuPictureNames::Of(P.Tex), P.X, P.Y, P.W, P.H, P.Colour, bSemi ? 1 : -1);
				}
			}
			return Out;
		}

		/** (scr.py: ['s', bank/type, x, y, w, h, colour, semi], ['t' = a letter, the same], ['r', x, y, w, h, colour, semi], ['l', x0, y0, x1, y1,
		 *  colour], ['p', op, [corner, its texel, ..], colour]). Blank: how wide a space of the second title's font is */
		static TArray<FString> Of(const FMenuPictureNames& Names, int32 Blank, const TArray<TSharedPtr<FJsonValue>>& Recorded)
		{
			TArray<FString> Out;
			for (const TSharedPtr<FJsonValue>& V : Recorded)
			{
				const TArray<TSharedPtr<FJsonValue>>& P = V->AsArray();
				const FString Kind = P[0]->AsString();
				auto I = [&P](int32 n) { return int32(P[n]->AsNumber()); };
				if (Kind == TEXT("p"))
				{
					int32 XY[8];
					for (int32 k = 0; k < 8; ++k)
					{
						XY[k] = int32(P[2]->AsArray()[k / 2 * 2]->AsArray()[k % 2]->AsNumber());
					}
					Out.Add(Quad(XY, I(3), (I(1) & 1) != 0));
				}
				else if (Kind == TEXT("r"))
				{
					Sprite(Out, TEXT("box"), I(1), I(2), I(3), I(4), I(5), I(6));
				}
				else if (Kind == TEXT("l"))
				{
					Line(Out, FIntPoint(I(1), I(2)), FIntPoint(I(3), I(4)), I(5));
				}
				else
				{
					const FString Name = Names.Of(P[1]->AsString());
					if (Name == TEXT("font_3") && I(2) == 315 && I(4) == Blank)
					{
						continue;                                          // the second line of the title of a plain match: one blank
					}
					Sprite(Out, Name, I(2), I(3), I(4), I(5), I(6), I(7));
				}
			}
			return Out;
		}
	};

	static TSharedPtr<FJsonValue> ReadKotr(const TCHAR* Name)
	{
		FString Text;
		TSharedPtr<FJsonValue> Root;
		const FString Path = SD2RecordedFile(FString::Printf(TEXT("tools/kotr_capture/%s.json"), Name));
		if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root))
		{
			Info(FString::Printf(TEXT("tournament: no %s"), *Path));
		}
		return Root;
	}

	static TArray<int32> KotrNumbers(const FJsonObject& O, const TCHAR* Field)
	{
		TArray<int32> Out;
		for (const TSharedPtr<FJsonValue>& V : O.GetArrayField(Field))
		{
			Out.Add(int32(V->AsNumber()));
		}
		return Out;
	}

	static const USD2MatchTypeData* KotrType(bool bSpecial)
	{
		return USD2MatchTypeData::FindByName(bSpecial ? TEXT("KingOfTheRing_Special") : TEXT("KingOfTheRing"));
	}

	/** a tournament of the real game: the men and pads of its block, its kinds of match, and the matches that are over */
	static FSD2Tournament KotrOf(const FJsonObject& Block, int32 NumOver)
	{
		FSD2Tournament T;
		T.Type = KotrType(int32(Block.GetNumberField(TEXT("mode"))) == 1);
		const TArray<int32> Chars = KotrNumbers(Block, TEXT("chars")), Pads = KotrNumbers(Block, TEXT("pads")), Types = KotrNumbers(Block, TEXT("types"));
		const TArray<int32> Winners = KotrNumbers(Block, TEXT("winners"));
		for (int32 k = 0; k < Chars.Num(); ++k)
		{
			FSD2TournamentMan& M = T.Men.AddDefaulted_GetRef();
			M.Wrestler = USD2GameData::GetRoster()->FindByNumber(Chars[k]);
			M.Pad = Pads[k] < 4 ? Pads[k] : -1;
			if (k < Chars.Num() - 1)
			{
				T.Kinds.Add(USD2MatchTypeData::FindByName(FString::FromInt(Types[k]), 0));
			}
		}
		for (int32 m = 0; m < NumOver; ++m)
		{
			const int32 Place = T.GetPair().X == Winners[m] ? 0 : 1;
			T.Book(Place, 1 - Place);
		}
		return T;
	}

	static void TestTournament()
	{
		auto Join = [](const TArray<int32>& A) { return FString::JoinBy(A, TEXT(" "), [](int32 V) { return FString::FromInt(V); }); };
		const TSharedPtr<FJsonValue> Draws = ReadKotr(TEXT("draws")), Results = ReadKotr(TEXT("results")), Screens = ReadKotr(TEXT("screens"));
		if (!Draws || !Results || !Screens)
		{
			return;
		}
		const USD2RosterData* Roster = USD2GameData::GetRoster();
		FSD2Rankings Rankings;
		Rankings.Load();
		// (two of the draws have places for more players than there were men chosen: somebody who is never drawn stands in for them)
		const USD2WrestlerData* Nobody = USD2GameData::GetTitles()->Unranked[0].LoadSynchronous();

		// ---- the draw: the real game's random numbers must bring the same men to the same places, by the same number of draws
		int32 NumSame = 0;
		for (const TSharedPtr<FJsonValue>& V : Draws->AsArray())
		{
			const TSharedPtr<FJsonObject> O = V->AsObject(), Block = O->GetObjectField(TEXT("bracket"));
			const bool bSpecial = int32(O->GetNumberField(TEXT("sub"))) == 1;
			TArray<FSD2MatchEntrant> Places;
			for (const TSharedPtr<FJsonValue>& S : O->GetArrayField(TEXT("setup")))
			{
				const TArray<TSharedPtr<FJsonValue>>& Slot = S->AsArray();         // COM, pad, character
				FSD2MatchEntrant& E = Places.AddDefaulted_GetRef();
				E.PadSlot = Slot[0]->AsNumber() == 0 && Slot[1]->AsNumber() < 4 ? int32(Slot[1]->AsNumber()) : -1;
				const USD2WrestlerData* W = Roster->FindByNumber(int32(Slot[2]->AsNumber()));
				E.Wrestler = const_cast<USD2WrestlerData*>(W ? W : Nobody);
			}
			FSD2Rng Rng;
			Rng.Index = uint8(O->GetNumberField(TEXT("index")));
			FSD2Tournament T;
			T.Draw(*KotrType(bSpecial), Places, Rng, [&](const USD2WrestlerData& W)
			{
				// (a new game: the wrestlers that have to be unlocked are not there yet)
				const FSD2RosterEntry* E = Roster->Wrestlers.FindByPredicate([&W](const FSD2RosterEntry& X) { return X.Wrestler == &W; });
				return E && E->bUnlocked && !E->bHidden && Rankings.IsRanked(W.Number);
			});
			TArray<int32> Chars, Pads, Types, WantTypes = KotrNumbers(*Block, TEXT("types"));
			for (const FSD2TournamentMan& M : T.Men)
			{
				Chars.Add(M.Wrestler == Nobody ? 255 : M.Wrestler ? M.Wrestler->Number : -1);
				Pads.Add(M.Pad < 0 ? 4 : M.Pad);
			}
			for (const USD2MatchTypeData* K : T.Kinds)
			{
				Types.Add(K ? K->Number : -1);
			}
			WantTypes.SetNum(Types.Num());
			const int32 NumDraws = int32(O->GetNumberField(TEXT("game_draws")));
			const bool bSame = Chars == KotrNumbers(*Block, TEXT("chars")) && Pads == KotrNumbers(*Block, TEXT("pads")) && Types == WantTypes && Rng.TableDraws == NumDraws;
			NumSame += bSame;
			if (!bSame)
			{
				Info(FString::Printf(TEXT("tournament: drawn %s | %s | %s in %d, the game: %s | %s | %s in %d"), *Join(Chars), *Join(Pads), *Join(Types), Rng.TableDraws,
					*Join(KotrNumbers(*Block, TEXT("chars"))), *Join(KotrNumbers(*Block, TEXT("pads"))), *Join(WantTypes), NumDraws));
			}
		}
		Check(NumSame == Draws->AsArray().Num() && NumSame > 0, FString::Printf(TEXT("KING OF THE RING: %d of %d draws as the real game's"), NumSame, Draws->AsArray().Num()));

		// ---- skipped matches: the points of the two men, who wins, who is next
		NumSame = 0;
		for (const TSharedPtr<FJsonValue>& V : Results->AsArray())
		{
			const TSharedPtr<FJsonObject> O = V->AsObject(), Before = O->GetObjectField(TEXT("before")), After = O->GetObjectField(TEXT("after"));
			const int32 NumOver = int32(Before->GetNumberField(TEXT("match")));
			FSD2Tournament T = KotrOf(*Before, NumOver);
			const FIntPoint Pair = T.GetPair();
			int32 Drawn[2], Want[2], Got[2], Rank[2];
			for (int32 i = 0; i < 2; ++i)
			{
				const TSharedPtr<FJsonObject> R = O->GetArrayField(TEXT("ratings"))[i]->AsObject();
				Drawn[i] = int32(R->GetNumberField(TEXT("rnd")));
				Want[i] = int32(R->GetNumberField(TEXT("total")));
				Rank[i] = int32(R->GetNumberField(TEXT("place")));
			}
			// (the rankings had moved by then: every match of the real game changes them)
			FSD2Rankings Then = Rankings;
			for (const int32 i : { Rank[0] < Rank[1] ? 0 : 1, Rank[0] < Rank[1] ? 1 : 0 })
			{
				const int32 Char = T.Men[i == 0 ? Pair.X : Pair.Y].Wrestler->Number;
				if (FSD2RankingTable* List = Then.Tables.FindByPredicate([Char](const FSD2RankingTable& L) { return L.PlaceOf(Char) != INDEX_NONE; }))
				{
					const FSD2RankedMan Man = List->Ranked[List->PlaceOf(Char)];
					List->Ranked.Remove(Man);
					List->Ranked.Insert(Man, FMath::Min(Rank[i], List->Ranked.Num()));
				}
			}
			FSD2Rng Rng;
			for (int32 i = 0; i < 256; ++i)
			{
				Rng.Index = FSD2Rng::Table[i] == Drawn[0] && FSD2Rng::Table[(i + 1) & 255] == Drawn[1] ? uint8(i) : Rng.Index;
			}
			FSD2Rng Again = Rng;
			Got[0] = T.GetPoints(Pair.X, Then, Again);
			Got[1] = T.GetPoints(Pair.Y, Then, Again);
			const int32 Place = T.DecideByPoints(Then, Rng);
			T.Book(Place, 1 - Place);
			int32 Out = 0;
			for (int32 k = 0; k < T.Men.Num(); ++k)
			{
				Out |= int32(T.Men[k].bOut) << k;
			}
			TArray<int32> Winners = KotrNumbers(*After, TEXT("winners"));
			Winners.SetNum(NumOver + 1);
			const FIntPoint Next = T.GetPair();
			const TArray<int32> NextPair = KotrNumbers(*After, TEXT("pair"));
			const bool bSame = Pair == FIntPoint(KotrNumbers(*Before, TEXT("pair"))[0], KotrNumbers(*Before, TEXT("pair"))[1]) && Got[0] == Want[0] && Got[1] == Want[1]
				&& Place == int32(O->GetNumberField(TEXT("winner"))) && T.Winners == Winners && Out == int32(After->GetNumberField(TEXT("out")))
				&& (After->GetNumberField(TEXT("match")) < 0 ? T.IsOver() : Next == FIntPoint(NextPair[0], NextPair[1]));
			NumSame += bSame;
			if (!bSame)
			{
				Info(FString::Printf(TEXT("tournament: %d - %d points, the game %d - %d; %s"), Got[0], Got[1], Want[0], Want[1], *T.Describe()));
			}
		}
		Check(NumSame == Results->AsArray().Num() && NumSame > 0, FString::Printf(TEXT("KING OF THE RING: %d of %d skipped matches end as the real game's"), NumSame, Results->AsArray().Num()));

		// ---- a match of it: the set-up of the recorded first match (Faarooq against Bull Buchanan)
		const FJsonObject& First = *Results->AsArray()[0]->AsObject()->GetObjectField(TEXT("before"));
		{
			const FSD2Tournament T = KotrOf(First, 0);
			const FSD2MatchRuleSetup R = T.MakeRules();
			TArray<uint8> Block = R.Rules.ToBlock();
			Block[9] = 1;                                                    // (0x800808BD, which nothing reads)
			const TArray<uint8> Want = { 1, 1, 1, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
			const TArray<FSD2MatchEntrant> E = T.MakeEntrants();
			const FString Men = FString::JoinBy(E, TEXT(" "), [](const FSD2MatchEntrant& X)
			{
				return FString::Printf(TEXT("%d/%d/%d/%d/%d"), X.Wrestler ? X.Wrestler->Number : -1, X.PadSlot, X.Team, X.StartStock, X.MaxStock);
			});
			Check(Block == Want && R.bRunIns && Men.StartsWith(TEXT("23/-1/0/0/2 55/-1/1/0/2")) && !Men.Contains(TEXT(" 0/")) && T.IsRunning() && !T.IsPlayersMatch(),
				FString::Printf(TEXT("KING OF THE RING: its first match is set up as the real game's (%s; %s)"), *Men, *R.Describe()));
			int32 NumPlayers = 0;
			for (int32 Over = 0; Over < 7; ++Over)
			{
				NumPlayers += KotrOf(*Results->AsArray()[2]->AsObject()->GetObjectField(TEXT("after")), Over).IsPlayersMatch();
			}
			Check(NumPlayers == 3, FString::Printf(TEXT("KING OF THE RING: the player's man has %d of the matches (3: he wins it)"), NumPlayers));
		}

		// ---- the pictures
		FSD2MenuArt Art;
		FMenuPictureNames Names;
		if (!Art.Load() || !Names.Load(TEXT("menus")))
		{
			Check(false, TEXT("the game has a front end (DA_SD2_FrontEnd), and its pictures' names are known (python RE/tools/ue_front_end.py)"));
			return;
		}
		const int32 Blank = SD2Menu::WidthOf(Art->Versus.Subtitle.Font, TEXT(" "));
		FSD2MenuBackground Bg;
		FSD2BracketScreen Tree;
		FSD2VsScreen Vs;
		int32 NumPictures = 0, NumRight = 0;
		auto Compare = [&](const TCHAR* Show, int32 Frame, const FSD2MenuCanvas& C)
		{
			const TArray<TSharedPtr<FJsonValue>>* Recorded = nullptr;
			if (!Screens->AsObject()->GetObjectField(Show)->TryGetArrayField(FString::FromInt(Frame), Recorded))
			{
				return;
			}
			const TArray<FString> Want = FMenuPicture::Of(Names, Blank, *Recorded), Got = FMenuPicture::Of(C);
			int32 NumWrong = 0;
			for (int32 i = 0; i < FMath::Max(Want.Num(), Got.Num()); ++i)
			{
				const FString W = Want.IsValidIndex(i) ? Want[i] : TEXT("nothing"), G = Got.IsValidIndex(i) ? Got[i] : TEXT("nothing");
				if (W != G && ++NumWrong <= 6)
				{
					Info(FString::Printf(TEXT("tournament: %s %d, %d: %s, the game %s"), Show, Frame, i, *G, *W));
				}
			}
			++NumPictures;
			NumRight += NumWrong == 0;
			if (NumWrong > 0)
			{
				Info(FString::Printf(TEXT("tournament: %s %d: %d wrong of %d (%d here)"), Show, Frame, NumWrong, Want.Num(), Got.Num()));
			}
		};
		/** the background so that the next picture has the globe this bright and the column this far up */
		auto Background = [&](int32 Bright, int32 Top)
		{
			Bg.Frame = Bright - 1;
			Bg.Scroll = Top + 1;
		};
		auto TreeFrame = [&](uint16 Held, const TCHAR* Show = TEXT(""), int32 Frame = -1)
		{
			FSD2MenuCanvas C;
			const bool bDrew = Tree.Tick(Held, Bg, C);
			if (Frame >= 0)
			{
				Compare(Show, Frame, C);
			}
			return bDrew;
		};
		auto BeginTree = [&](const FSD2Tournament& T, FIntPoint News, bool bNew, int32 Frames)
		{
			Bg = FSD2MenuBackground();
			Bg.PromptLevel = 0x50;
			Tree.Begin(Art, T, News, bNew, Bg);
			for (int32 i = 0; i < Frames; ++i)
			{
				TreeFrame(0);
			}
		};
		const FIntPoint NoNews(-1, -1);
		const FSD2Tournament New = KotrOf(First, 0);

		// a new tree, standing
		BeginTree(New, NoNews, true, 68);
		Background(17, -365);
		TreeFrame(0, TEXT("bracket_still"), 0);

		// SKIP: the tree leaves, the VS screen with its gauges, the tree comes back and the winner moves on. 31 is the frame of the press
		TreeFrame(SD2Pad::Right);
		TreeFrame(0);
		Background(94, -186);
		TreeFrame(SD2Pad::Cross);
		const TCHAR* Skip = TEXT("skip_a_match");
		int32 Frame = 32;
		for (; Tree.Phase != FSD2BracketScreen::EPhase::Finished && Frame < 200; ++Frame)
		{
			TreeFrame(0, Skip, Frame);
		}
		Check(Tree.Result == FSD2BracketScreen::EResult::Skip && Frame == 64 && Bg.bRightColumn, FString::Printf(TEXT("KING OF THE RING: SKIP leaves the tree in 32 frames (%d)"), Frame - 32));
		const FSD2SkippedMatchRules& SkippedRules = New.GetData()->Skipped;
		// a start of the random numbers with which the gauges run down as recorded: one hit each by frame 240, the left one empty in frame 574
		FSD2Rng Rng;
		uint8 Counter = 0;
		auto Fits = [&](uint8 Index, uint8 Count)
		{
			int32 Left[2] = { SkippedRules.Gauge, SkippedRules.Gauge };
			for (int32 f = 161; f <= 574; ++f)
			{
				const int32 Number = FSD2Rng::Table[Index++] % SkippedRules.NumbersDrawn;
				for (int32 i = 0; i < 2; ++i)
				{
					Left[i] -= Number == SkippedRules.PlaceNumbers[i] ? SkippedRules.GaugeHit : 0;
				}
				Left[1] = FMath::Max(Left[1], SkippedRules.GaugeHit);
				if ((Left[0] <= 0) != (f == 574) || (f == 240 && (Left[0] != 121 || Left[1] != 121)))
				{
					return false;
				}
				Index += ++Count;
			}
			return Left[1] == SkippedRules.GaugeHit;
		};
		int32 NumFits = 0;
		for (int32 n = 0; n < 0x10000; ++n)
		{
			if (Fits(uint8(n), uint8(n >> 8)) && NumFits++ == 0)
			{
				Rng.Index = uint8(n);
				Counter = uint8(n >> 8);
			}
		}
		TArray<FSD2MuEntrant> Men;
		for (const FSD2MatchEntrant& E : New.MakeEntrants())
		{
			FSD2MuEntrant& M = Men.AddDefaulted_GetRef();
			M.CharId = E.Wrestler ? E.Wrestler->Number : -1;
			M.Name = E.Wrestler ? E.Wrestler->DisplayName : FString();
			M.Control = 1;
			M.Team = E.Team;
		}
		FSD2SkippedMatch Match;
		Match.Rules = &SkippedRules;
		Match.Rng = &Rng;
		Match.Winner = 1;
		Vs.BeginSkipped(Art, Men, Match, New.MakeRules(), Bg);
		for (; Vs.Phase != FSD2VsScreen::EPhase::Finished && Frame < 1000; ++Frame)
		{
			FSD2MenuCanvas C;
			Vs.Tick(0, Bg, C);
			Compare(Skip, Frame, C);
			if (Frame >= 161)
			{
				Rng.Index += ++Counter;
			}
		}
		Check(NumFits > 0 && Vs.Result == FSD2VsScreen::EResult::Skipped && Frame == 621,
			FString::Printf(TEXT("KING OF THE RING: a skipped match is shown for as long as the real game's (to frame %d, 621; %d starts of the random numbers)"), Frame, NumFits));
		FSD2Tournament Second = New;
		const FIntPoint News = Second.Book(1, 0);
		Second.bSkipped = true;
		Tree.Begin(Art, Second, News, false, Bg);
		TArray<ESD2MenuSound> Heard;
		for (Frame += 3; Frame <= 984; ++Frame)
		{
			TreeFrame(0, Skip, Frame);
			Heard.Append(Tree.Sounds);
		}
		Check(Heard == TArray<ESD2MenuSound>({ ESD2MenuSound::Whoosh, ESD2MenuSound::Whoosh }), FString::Printf(TEXT("KING OF THE RING: the tree comes in with two whooshes (%s)"),
			*FString::JoinBy(Heard, TEXT(" "), [](ESD2MenuSound S) { return UEnum::GetValueAsString(S); })));

		// the player's man is next: SKIP asks first
		FSD2Tournament Fourth = KotrOf(*Results->AsArray()[2]->AsObject()->GetObjectField(TEXT("after")), 3);
		Fourth.bSkipped = true;
		BeginTree(Fourth, NoNews, false, 74);
		TreeFrame(SD2Pad::Cross);
		for (int32 i = 0; i < 20; ++i)
		{
			TreeFrame(0);
		}
		Background(85, -433);
		for (Frame = 20; Frame <= 221; ++Frame)
		{
			TreeFrame(0, TEXT("skip_question_human"), Frame);
		}
		auto Press = [&](uint16 Button) { TreeFrame(Button); return TreeFrame(0); };
		Press(SD2Pad::Cross);                                                 // No
		for (int32 i = 0; i < 40; ++i)
		{
			TreeFrame(0);
		}
		const bool bNo = Tree.Phase == FSD2BracketScreen::EPhase::Main && Tree.Result == FSD2BracketScreen::EResult::None;
		Press(SD2Pad::Cross);
		for (int32 i = 0; i < 20; ++i)
		{
			TreeFrame(0);
		}
		Press(SD2Pad::Left);
		Press(SD2Pad::Cross);                                                 // Yes
		for (int32 i = 0; i < 80; ++i)
		{
			TreeFrame(0);
		}
		Check(bNo && Tree.Phase == FSD2BracketScreen::EPhase::Finished && Tree.Result == FSD2BracketScreen::EResult::Skip,
			FString::Printf(TEXT("KING OF THE RING: No stays, Yes skips the player's match (%s)"), *Tree.DebugState()));

		// it is over
		const FSD2Tournament Over = KotrOf(*Results->AsArray()[2]->AsObject()->GetObjectField(TEXT("after")), 7);
		BeginTree(Over, NoNews, false, 69);
		Background(114, -337);
		TreeFrame(0, TEXT("finished"), 419);
		Check(NumPictures == 19 && NumRight == NumPictures, FString::Printf(TEXT("KING OF THE RING: %d of %d pictures as the real game draws them (19)"), NumRight, NumPictures));

		// ---- the buttons
		auto Leave = [&](std::initializer_list<uint16> Buttons)
		{
			for (const uint16 B : Buttons)
			{
				Press(B);
			}
			for (int32 i = 0; i < 40; ++i)
			{
				TreeFrame(0);
			}
			return Tree.Phase == FSD2BracketScreen::EPhase::Finished ? Tree.Result : FSD2BracketScreen::EResult::None;
		};
		using EResult = FSD2BracketScreen::EResult;
		const EResult Left = Leave({ SD2Pad::Cross });
		BeginTree(New, NoNews, true, 62);
		const EResult Back = Leave({ SD2Pad::Triangle });
		BeginTree(New, NoNews, true, 62);
		const EResult Play = Leave({ SD2Pad::Cross });
		BeginTree(Second, NoNews, false, 62);
		const EResult Exit = Leave({ SD2Pad::Triangle, SD2Pad::Cross });      // the first one only goes to EXIT
		BeginTree(Second, NoNews, false, 62);
		const EResult Round = Leave({ SD2Pad::Right, SD2Pad::Right, SD2Pad::Cross });      // from SKIP over EXIT to MATCH
		Check(Left == EResult::Exit && Back == EResult::Back && Play == EResult::Match && Exit == EResult::Exit && Round == EResult::Match,
			FString::Printf(TEXT("KING OF THE RING: the buttons of its tree (%d %d %d %d %d)"), int32(Left), int32(Back), int32(Play), int32(Exit), int32(Round)));

		// ---- the rules of its matches can only be looked at
		const FString Before = New.MakeRules().Rules.Describe();
		FString After;
		int32 Rows[2] = {};
		for (int32 Kind = 0; Kind < 2; ++Kind)
		{
			Vs.Begin(Art, Men, 0, New.MakeRules(), Bg);
			Vs.Rules.bLookOnly = true;
			auto VsFrame = [&](uint16 Held) { FSD2MenuCanvas C; Vs.Tick(Held, Bg, C); };
			auto Until = [&](FSD2VsScreen::EPhase Phase)
			{
				int32 n = 0;
				for (; n < 300 && !(Vs.Phase == Phase && (Phase != FSD2VsScreen::EPhase::Rules || Vs.Rules.Phase == FSD2RulesScreen::EPhase::Main)); ++n)
				{
					VsFrame(0);
				}
				return n;
			};
			Until(FSD2VsScreen::EPhase::Main);
			for (int32 i = 0; i <= Kind; ++i)
			{
				VsFrame(SD2Pad::Right);
				VsFrame(0);
			}
			VsFrame(SD2Pad::Cross);
			Until(FSD2VsScreen::EPhase::Rules);
			Rows[Kind] = Algo::CountIf(Vs.Rules.Rows, [](const FSD2RulesScreen::FRow& Row) { return Row.Data->Rule != ESD2RulesRow::Disqualification; });    // (that one is ours)
			for (const uint16 B : { SD2Pad::Down, SD2Pad::Right, SD2Pad::Left, SD2Pad::Start, SD2Pad::Square, SD2Pad::Cross })
			{
				VsFrame(B);
				VsFrame(0);
			}
			const bool bLeft = Vs.Rules.Phase != FSD2RulesScreen::EPhase::Main;       // (only Cross and Triangle do anything)
			Until(FSD2VsScreen::EPhase::Main);
			After += (bLeft ? TEXT("") : TEXT("still there ")) + Vs.RuleSetup.Rules.Describe();
		}
		Check(Rows[0] == 6 && Rows[1] == 5 && After == Before + Before, FString::Printf(TEXT("KING OF THE RING: RULES 1 and 2 show %d and %d rows (6, 5) and change nothing"), Rows[0], Rows[1]));
	}
