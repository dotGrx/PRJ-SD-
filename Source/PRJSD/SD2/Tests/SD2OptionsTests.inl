// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// The OPTIONS (included inside the SD2CombatTest commandlet's test class): every value of every row set on the screens themselves, what a new match
// takes from them, where it is held. Ground truth: RE/work/replay/options.txt, worked out by the game's own functions
// (RE/tools/options_ref.py). What the screens look like is compared with recordings of the real game elsewhere (RE/agent/exactness.md, "The menus").

	/** the options from the 20 bytes SD2 keeps them in (0x80095E7C) */
	static FSD2GameOptions OptionsFromBytes(const FString& Hex)
	{
		const int32 RandomMat = USD2ArenaCatalog::Get()->Mats.Num();              // (one past the last; SD2 counts only the 17 it offers)
		auto Byte = [&Hex](int32 i) { return int32(FParse::HexNumber(*Hex.Mid(2 * i, 2))); };
		static const int32 Lengths[] = { 10, 15, 20, 30, 0 };
		FSD2GameOptions O;
		O.bKnockOuts = Byte(0) != 0;
		O.bSubmissions = Byte(1) != 0;
		O.bRopeBreaks = Byte(2) != 0;
		O.bLeavingTheRing = Byte(3) == 0;
		O.bRingOutCount = Byte(4) != 0;
		O.bEntrances = Byte(5) != 0;
		O.bRunIns = Byte(6) == 0;
		O.Minutes = Lengths[FMath::Clamp(Byte(7), 0, 4)];
		O.ChargeSpeed = Byte(8);
		O.Arena = Byte(9);
		O.Mat = Byte(10) == 17 ? RandomMat : Byte(10);
		O.Difficulty = Byte(11);
		O.bCameraAngles = Byte(12) == 0;
		O.bVibration = Byte(13) == 0;
		O.bPlayersIndicator = Byte(14) == 0;
		O.bMono = Byte(16) != 0;
		O.MatchMusic = Byte(17) == 5 ? 0 : Byte(17) + 1;                 // 0 = a random one
		O.MusicVolume = Byte(18);
		O.EffectsVolume = Byte(19);
		return O;
	}

	static FString Apart(const FSD2GameOptions& A, const FSD2GameOptions& B)
	{
		FString Out;
		for (const FName Name : FSD2GameOptions::GetNames())
		{
			if (A.GetNumber(Name) != B.GetNumber(Name))
			{
				Out += FString::Printf(TEXT(" %s %d (%d)"), *Name.ToString(), A.GetNumber(Name), B.GetNumber(Name));
			}
		}
		return Out;
	}

	/** Somebody walks through the screens of OPTIONS with a pad. */
	struct FOptionsWalk
	{
		using EPhase = FSD2OptionsFlow::EPhase;

		FSD2MenuArt Art;
		FSD2OptionsFlow Flow;
		TArray<ESD2MenuSound> Heard;
		int32 Frames = 0;

		void Frame(uint16 Held = 0)
		{
			FSD2MenuCanvas C;
			Flow.Tick(Held, C);
			Heard.Append(Flow.Sounds);
			++Frames;
		}

		void Press(uint16 Button)
		{
			Frame(Button);
			Frame();
		}

		bool Until(TFunctionRef<bool()> Is, int32 Most = 1000)
		{
			for (int32 i = 0; i < Most && !Is(); ++i)
			{
				Frame();
			}
			return Is();
		}

		bool ToTheMenu() { return Until([this]() { return Flow.Phase == EPhase::Menu; }); }

		/** where the word stands in the column that opens this, and which page of it */
		int32 EntryOf(ESD2OptionsEntry Opens, int32 Page = 0) const
		{
			return Flow.GetEntries().IndexOfByPredicate([=](const FSD2OptionsEntry* E) { return E->Opens == Opens && E->Page == Page; });
		}

		/** from the column into the entry with this number */
		bool Choose(int32 Entry)
		{
			for (int32 i = 0; i < Flow.Menu.Num() && Flow.Menu.Cursor != Entry; ++i)
			{
				Press(SD2Pad::Down);
			}
			const bool bThere = Flow.Menu.Cursor == Entry;
			Press(SD2Pad::Cross);
			return bThere;
		}

		bool OnPage() const { return Flow.Phase == EPhase::Page && Flow.GetPage().Phase == FSD2RulesScreen::EPhase::Main; }

		bool OpenPage(int32 Entry) { return ToTheMenu() && Choose(Entry) && Until([this]() { return OnPage(); }); }

		int32 RowOf(ESD2RulesRow Rule) const
		{
			return Flow.GetPage().Rows.IndexOfByPredicate([Rule](const FSD2RulesScreen::FRow& Row) { return Row.Data->Rule == Rule; });
		}

		int32 RowOf(FName Option) const
		{
			return Flow.GetPage().Rows.IndexOfByPredicate([Option](const FSD2RulesScreen::FRow& Row) { return Row.Data->Option == Option; });
		}

		bool ToRow(int32 Row)
		{
			for (int32 i = 0; i < Flow.GetPage().Rows.Num() && Flow.GetPage().Cursor != Row; ++i)
			{
				Press(SD2Pad::Down);
			}
			return Flow.GetPage().Cursor == Row;
		}

		/** opens the pop-up of a row and looks for a value; false: one can't get there */
		bool Find(int32 Row, int32 Value)
		{
			if (!ToRow(Row))
			{
				return false;
			}
			Press(SD2Pad::Cross);
			for (int32 i = 0; i < 20; ++i)
			{
				Frame();
			}
			const uint16 Next = Flow.GetPage().Rows[Row].IsVenue() ? SD2Pad::Up : SD2Pad::Down;
			for (int32 i = 0; i < 24 && Flow.GetPage().PopupValue != Value; ++i)
			{
				Press(Next);
			}
			return Flow.GetPage().bPopup && Flow.GetPage().PopupValue == Value;
		}

		void Set(int32 Row, int32 Value)
		{
			Find(Row, Value);
			Press(SD2Pad::Cross);
		}

		/** the row that ends the page, and back to the column */
		bool Leave(ESD2RulesRow By)
		{
			const bool bThere = ToRow(RowOf(By));
			Press(SD2Pad::Cross);
			return bThere && Until([this]() { return Flow.Phase != EPhase::Page; });
		}
	};

	/** every value of every row, chosen on the screens and kept with DECISION */
	static void WalkPages(FOptionsWalk& Walk, USD2DataSubsystem& Data, const TArray<TSharedPtr<FJsonObject>>& Values, const FSD2GameOptions& New)
	{
		const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
		TGuardValue<FSD2Unlocks> Won(Data.Unlocks, Data.Unlocks);
		Data.Unlocks.Extras.AddUnique(Catalog ? Catalog->UnlockedBy : FName());                     // (all of the arenas are looked at)
		const TArray<FString> Pages = { TEXT("RULES 1"), TEXT("RULES 2"), TEXT("OPTIONS") };
		const int32 Entries[] = { Walk.EntryOf(ESD2OptionsEntry::Rules, 0), Walk.EntryOf(ESD2OptionsEntry::Rules, 1), Walk.EntryOf(ESD2OptionsEntry::Settings) };
		int32 NumRight = 0, NumWrong = 0, NumNotOffered = 0;
		FString First;
		auto Miss = [&](const FString& What) { First += ++NumWrong <= 8 ? TEXT("\n    ") + What : FString(); };
		for (const TSharedPtr<FJsonObject>& V : Values)
		{
			const FString Page = V->GetStringField(TEXT("page"));
			const int32 Entry = Entries[Pages.IndexOfByKey(Page)];
			int32 Row = V->GetIntegerField(TEXT("row"));
			int32 Value = V->GetIntegerField(TEXT("value"));
			const FString Name = FString::Printf(TEXT("%s, row %d, value %d"), *Page, Row, Value);
			const FSD2GameOptions Want = OptionsFromBytes(V->GetStringField(TEXT("options")));
			Data.SetOptions(New);
			if (!Walk.OpenPage(Entry))
			{
				Miss(Name + TEXT(": the page doesn't open: ") + Walk.Flow.DebugState());
				break;
			}
			const int32 Ours = Walk.RowOf(ESD2RulesRow::Disqualification);                      // (SD2 has no such row)
			Row += Ours >= 0 && Row >= Ours ? 1 : 0;
			const ESD2RulesRow Rule = Walk.Flow.Page.Rows[Row].Data->Rule;
			const bool bNoWay = Rule == ESD2RulesRow::Arena && Catalog && Catalog->HasArena(Value) && !Catalog->IsOffered(Value);
			Value = Rule == ESD2RulesRow::Mat ? Want.Mat : Value;
			if (!Walk.Find(Row, Value))
			{
				// (the areas behind a door are passed over)
				NumNotOffered += bNoWay;
				if (!bNoWay)
				{
					Miss(Name + TEXT(": it can't be reached: ") + Walk.Flow.DebugState());
				}
				Walk.Press(SD2Pad::Triangle);
				Walk.Leave(ESD2RulesRow::Decision);
				continue;
			}
			Walk.Press(SD2Pad::Cross);
			const bool bAtOnce = Walk.Flow.Page.Rows[Row].Data->bAtOnce;
			const FSD2GameOptions Before = Data.GetOptions();
			if (!(Before == (bAtOnce ? Want : New)))
			{
				Miss(Name + TEXT(", before DECISION:") + Apart(Before, bAtOnce ? Want : New));
			}
			Walk.Leave(ESD2RulesRow::Decision);
			if (Data.GetOptions() == Want)
			{
				++NumRight;
			}
			else
			{
				Miss(Name + TEXT(":") + Apart(Data.GetOptions(), Want));
			}
		}
		Check(NumWrong == 0 && NumNotOffered == 2 && NumRight + NumNotOffered == Values.Num(),
			FString::Printf(TEXT("OPTIONS: %d values, all of its three pages, are kept as SD2 keeps them (%d areas behind a door are not offered), %d wrong %s"),
				NumRight, NumNotOffered, NumWrong, *First));
	}

	/** DEFAULT, leaving without DECISION, EXIT */
	static void WalkTheRest(FOptionsWalk& Walk, USD2DataSubsystem& Data, const FSD2GameOptions& New)
	{
		const FSD2GameOptions Other = OptionsFromBytes(TEXT("0000000100000104020101020101000001020001"));
		// ---- DEFAULT, page by page
		Data.SetOptions(Other);
		const int32 Settings = Walk.EntryOf(ESD2OptionsEntry::Settings);
		for (const int32 Entry : { Walk.EntryOf(ESD2OptionsEntry::Rules, 0), Walk.EntryOf(ESD2OptionsEntry::Rules, 1), Settings })
		{
			Walk.OpenPage(Entry);
			Walk.ToRow(Walk.RowOf(ESD2RulesRow::Default));
			Walk.Press(SD2Pad::Cross);
			Walk.Leave(ESD2RulesRow::Decision);
		}
		Check(Data.GetOptions() == New, TEXT("OPTIONS: DEFAULT and DECISION on its three pages give a new game's options:") + Apart(Data.GetOptions(), New));
		// ---- Triangle: nothing is kept, and what counted at once is taken back
		Walk.OpenPage(Settings);
		const FName Volume = GET_MEMBER_NAME_CHECKED(FSD2GameOptions, MusicVolume);
		Walk.Set(Walk.RowOf(Volume), 0);
		Walk.Set(0, 2);
		const FSD2GameOptions Meanwhile = Data.GetOptions();
		Walk.Press(SD2Pad::Triangle);
		Walk.ToTheMenu();
		Check(Meanwhile.MusicVolume == 0 && Meanwhile.Difficulty == New.Difficulty && Data.GetOptions() == New,
			TEXT("OPTIONS: BGM VOLUME is heard at once, DIFFICULTY waits for DECISION; Triangle takes both back:") + Apart(Data.GetOptions(), New));
		// ---- EXIT: nothing is asked, whether something has changed or not
		Walk.OpenPage(Settings);
		Walk.Set(0, 2);
		Walk.Leave(ESD2RulesRow::Decision);
		Walk.ToTheMenu();
		Walk.Choose(Walk.Flow.Menu.Num() - 1);
		Check(Walk.Until([&]() { return Walk.Flow.IsFinished(); }) && Data.GetOptions().Difficulty == 2 && Data.GetChanges().Num() == 1,
			TEXT("OPTIONS: EXIT leads to the main menu, what was changed holds: ") + Walk.Flow.DebugState());
		Data.SetOptions(New);
		Walk.Flow.Begin(Walk.Art);
	}

	/** VIDEO, the port's own page: every value of every row is in use after DECISION, and the question behind another window */
	static void WalkVideo(FOptionsWalk& Walk, USD2DataSubsystem& Data)
	{
		using EPhase = FSD2OptionsFlow::EPhase;
		USD2VideoSettings* Settings = USD2VideoSettings::Get();
		Check(Settings != nullptr, TEXT("VIDEO: the project's user settings are the port's (GameUserSettingsClassName in DefaultEngine.ini)"));
		if (!Settings)
		{
			return;
		}
		const FSD2GameOptions Game = Data.GetOptions();
		const FName Mode = GET_MEMBER_NAME_CHECKED(FSD2VideoOptions, WindowMode), Shadows = GET_MEMBER_NAME_CHECKED(FSD2VideoOptions, Shadows);
		auto Page = [&Walk]() -> const FSD2VideoPage& { return Walk.Flow.Video; };
		auto Open = [&Walk]()
		{
			Walk.Flow.Begin(Walk.Art);
			return Walk.OpenPage(Walk.EntryOf(ESD2OptionsEntry::Video));
		};
		// ---- in the editor's Play mode the window is the editor's: its rows are passed over
		{
			const FSD2VideoOptions Editors = Settings->GetOptions();
			const bool bOpen = Open();
			const bool bPassed = !Walk.ToRow(Walk.RowOf(Mode)) && !Walk.ToRow(Walk.RowOf(ESD2RulesRow::WindowSize)) && Walk.ToRow(Walk.RowOf(Shadows));
			Walk.Set(Walk.RowOf(Shadows), 1);
			Walk.Leave(ESD2RulesRow::Decision);
			const int32 InPlay = Settings->GetOptions().Shadows;
			Settings->EndOfPlay();
			const FSD2VideoOptions After = Settings->GetOptions();
			Check(bOpen && bPassed && InPlay == 1 && After.ToString() == Editors.ToString(),
				FString::Printf(TEXT("VIDEO: in Play mode the window's rows are passed over, SHADOWS (%d) holds until it ends: %s (%s)"), InPlay, *After.ToString(), *Editors.ToString()));
		}
		// ---- from here on as in a game with a window of its own
#if WITH_EDITOR
		TGuardValue<bool> NoEditor(GIsEditor, false);
#endif
		const FSD2VideoOptions Before = Settings->GetOptions();
		const FSD2VideoLook& Look = *Page().GetVideoLook();
		// an answer: 0 yes, 1 no, 2 none
		auto Decide = [&](int32 Answer, int32& Frames)
		{
			Walk.ToRow(Walk.RowOf(ESD2RulesRow::Decision));
			Walk.Press(SD2Pad::Cross);
			const bool bAsks = Walk.Until([&]() { return Page().GetQuestion().IsWaiting(); }, 40);
			Frames = 0;
			if (bAsks && Answer < 2)
			{
				if (Answer == 0)
				{
					Walk.Press(SD2Pad::Left);
				}
				Walk.Press(SD2Pad::Cross);
			}
			for (; Page().GetQuestion().IsOpen() && Frames < 3000; ++Frames)
			{
				Walk.Frame();
			}
			return bAsks;
		};
		int32 Frames = 0, NumValues = 0;
		FString Wrong;
		// ---- every value of every row
		for (int32 Row = 0; Open() && Row < Page().Rows.Num(); ++Row)
		{
			const FSD2RulesRow& R = *Page().Rows[Row].Data;
			for (int32 Value = 0; R.Rule == ESD2RulesRow::Option && Value < R.Values.Num(); ++Value)
			{
				Open();
				const bool bFound = Walk.Find(Row, Value);
				Walk.Press(SD2Pad::Cross);
				Decide(0, Frames);
				const int32 InUse = Settings->GetOptions().GetNumber(R.Option);
				++NumValues;
				Wrong += bFound && InUse == R.Values[Value].Number ? FString() : FString::Printf(TEXT(" %s %d (%d)"), *R.Option.ToString(), InUse, R.Values[Value].Number);
			}
		}
		Check(NumValues > 30 && Wrong.IsEmpty(), FString::Printf(TEXT("VIDEO: %d values, all of its rows, are in use after DECISION%s"), NumValues, *Wrong));
		// ---- QUALITY sets the rows below it, and says when they are a mixture of one's own
		Wrong.Reset();
		const int32 Quality = Walk.RowOf(ESD2RulesRow::Preset);
		for (int32 Value = 0; Open() && Value < Page().Rows[Quality].Data->Values.Num(); ++Value)
		{
			Walk.Set(Quality, Value);
			const FSD2VideoPreset& Preset = Look.Presets[Value];
			for (const TPair<FName, int32>& Each : Preset.Options)
			{
				Wrong += Page().GetVideo().GetNumber(Each.Key) == Each.Value ? FString() : TEXT(" ") + Each.Key.ToString();
			}
			const int32 Row = Walk.RowOf(Shadows), Own = Page().Rows[Row].Value;
			Walk.Set(Row, Own == 0 ? 1 : 0);
			Wrong += Page().Rows[Quality].Value == INDEX_NONE && Page().NameOf(Quality) == Look.NoPreset ? FString() : TEXT(" ") + Page().NameOf(Quality);
			Walk.Set(Row, Own);
			Wrong += Page().Rows[Quality].Value == Value ? FString() : TEXT(" not again ") + Page().NameOf(Quality);
			Walk.Press(SD2Pad::Triangle);
			Walk.ToTheMenu();
		}
		Check(Wrong.IsEmpty(), FString::Printf(TEXT("VIDEO: the %d kinds of QUALITY set the rows below, another mixture is %s%s"), Look.Presets.Num(), *Look.NoPreset, *Wrong));
		// ---- the sizes, and the question behind another window
		FSD2VideoOptions Start = Before;
		Start.WindowMode = EWindowMode::WindowedFullscreen;
		Start.Size = Settings->GetDesktop();
		Settings->SetOptions(Start);
		auto Window = [Settings]() { const FSD2VideoOptions Now = Settings->GetOptions(); return FString::Printf(TEXT("%dx%d %d"), Now.Size.X, Now.Size.Y, Now.WindowMode); };
		const FString First = Window();
		Open();
		Walk.Set(Walk.RowOf(Mode), 2);
		const FSD2VideoOptions Wanted = Page().GetVideo();
		const FIntPoint Desktop = Settings->GetDesktop();
		Check(Wanted.WindowMode == EWindowMode::Windowed && Wanted.Size.X > 0
			&& (Desktop.X == 0 || (Wanted.Size.X < Desktop.X && Wanted.Size.Y < Desktop.Y)),                    // (0: this run has no display)
			FString::Printf(TEXT("VIDEO: a window is smaller than the desktop (%s, %dx%d)"), *Wanted.ToString(), Desktop.X, Desktop.Y));
		const bool bNo = Decide(1, Frames);
		Check(bNo && Window() == First && Walk.OnPage() && Page().GetVideo().HasSameWindow(Start),
			TEXT("VIDEO: another window, it asks; No: the old one is back and the page stays: ") + Window());
		Walk.Set(Walk.RowOf(Mode), 2);
		const bool bNone = Decide(2, Frames);
		Check(bNone && Window() == First && Walk.OnPage() && FMath::Abs(Frames - Look.SecondsToAnswer * 60) < 40,
			FString::Printf(TEXT("VIDEO: no answer: the old one is back by itself after %d frames: %s"), Frames, *Window()));
		Walk.Set(Walk.RowOf(Mode), 2);
		const bool bYes = Decide(0, Frames);
		Walk.ToTheMenu();
		Check(bYes && Settings->GetOptions().HasSameWindow(Wanted) && Walk.Flow.Phase == EPhase::Menu, TEXT("VIDEO: Yes: the new one stays, and the page is left: ") + Window());
		// ---- Triangle: nothing is used
		const FString Kept = Settings->GetOptions().ToString();
		Open();
		Walk.Set(Walk.RowOf(Shadows), Settings->GetOptions().Shadows == 0 ? 1 : 0);
		Walk.Press(SD2Pad::Triangle);
		Walk.ToTheMenu();
		Check(Settings->GetOptions().ToString() == Kept, TEXT("VIDEO: Triangle leaves everything as it was: ") + Settings->GetOptions().ToString());
		// ---- DEFAULT: a new game's, at the desktop's size
		Open();
		Walk.ToRow(Walk.RowOf(ESD2RulesRow::Default));
		Walk.Press(SD2Pad::Cross);
		Decide(0, Frames);
		Check(Settings->GetOptions().ToString() == [&]() { FSD2VideoOptions New; New.Size = Desktop; return New.ToString(); }(),
			TEXT("VIDEO: DEFAULT gives a new game's picture: ") + Settings->GetOptions().ToString());
		// ---- the other options know nothing of it
		Walk.ToTheMenu();
		Walk.Choose(Walk.Flow.Menu.Num() - 1);
		Check(Walk.Until([&]() { return Walk.Flow.IsFinished(); }) && Data.GetOptions() == Game, TEXT("VIDEO: the game's other options are the same: ") + Walk.Flow.DebugState());
		Settings->SetOptions(Before);
	}

	/** what a new match takes from the options: every kind of match, also as a match of a tournament */
	static void CompareMatches(USD2DataSubsystem& Data, const TArray<TSharedPtr<FJsonObject>>& Cases, const TMap<FIntPoint, const USD2MatchTypeData*>& Types)
	{
		int32 NumWrong = 0, NumCups = 0;
		FString First;
		for (const TSharedPtr<FJsonObject>& Case : Cases)
		{
			auto Number = [&Case](const TCHAR* Field) { return Case->GetIntegerField(Field); };
			const USD2MatchTypeData* Type = Types.FindRef(FIntPoint(Number(TEXT("kind")), Number(TEXT("sub"))));
			const FSD2GameOptions O = OptionsFromBytes(Case->GetStringField(TEXT("options")));
			Data.SetOptions(O);
			FSD2MatchRuleSetup S;
			if (Number(TEXT("cup")) != 0)
			{
				FSD2Tournament Cup;
				Cup.Kinds = { Type };
				S = Cup.MakeRules();
				++NumCups;
			}
			else
			{
				S = FSD2MatchRuleSetup::For(Type);
			}
			// (as the match takes them: at its start it clears one of the ROYAL RUMBLE's, FUN_80013a60)
			TArray<uint8> Block;
			Block.SetNumZeroed(FSD2MatchRules::BlockSize);
			HexToBytes(Case->GetStringField(TEXT("rules")), Block.GetData());
			FSD2MatchRules Taken = FSD2MatchRules::FromBlock(Block);
			Taken.Resolve();
			const FString Rules = SD2RuleBytes(Taken);
			FString Why;
			auto Same = [&Why](const TCHAR* What, int32 Have, int32 Want)
			{
				Why += Have == Want ? FString() : FString::Printf(TEXT(" %s %d (%d)"), What, Have, Want);
			};
			if (!SD2SameRules(S.Rules, Rules))
			{
				Why += TEXT(" rules ") + SD2RuleBytes(S.Rules) + TEXT(" (") + Rules + TEXT(")");
			}
			Same(TEXT("entrances"), S.bEntrances, Number(TEXT("entrances")));
			Same(TEXT("run-ins"), S.bRunIns, Number(TEXT("run_ins")) == 0);
			Same(TEXT("charge"), S.ChargeSpeed, Number(TEXT("charge")));
			Same(TEXT("arena"), S.Arena, Number(TEXT("arena")));
			Same(TEXT("mat"), S.Mat, Number(TEXT("mat")) == 17 ? O.Mat : Number(TEXT("mat")));
			if (O.MatchMusic > 0 || S.MusicTrack < 1 || S.MusicTrack > 5)
			{
				Same(TEXT("music"), S.MusicTrack, Number(TEXT("music")));
			}
			if (!Why.IsEmpty() && ++NumWrong <= 8)
			{
				First += FString::Printf(TEXT("\n    %s%s, %s:%s"), *GetNameSafe(Type), Number(TEXT("cup")) ? TEXT(" (tournament)") : TEXT(""),
					*Case->GetStringField(TEXT("options")), *Why);
			}
		}
		Check(NumWrong == 0 && Cases.Num() > 0,
			FString::Printf(TEXT("OPTIONS: %d new matches (%d of a tournament) of %d kinds have the rules, arena, mat and music SD2 gives them, %d wrong %s"),
				Cases.Num(), NumCups, Types.Num(), NumWrong, *First));
	}

	/** where a match is held in the end */
	static void CompareArenas(const TArray<TSharedPtr<FJsonObject>>& Cases, const TMap<FIntPoint, const USD2MatchTypeData*>& Types)
	{
		USD2ArenaCatalog* Catalog = const_cast<USD2ArenaCatalog*>(USD2ArenaCatalog::Get());
		USD2MatchSetupSubsystem* Setup = NewObject<USD2MatchSetupSubsystem>(NewObject<UGameInstance>(GEngine));
		FSD2Unlocks& Won = GEngine->GetEngineSubsystem<USD2DataSubsystem>()->Unlocks;
		const FSD2Unlocks Before = Won;
		int32 NumWrong = 0, NumRandom = 0;
		FString First;
		TMap<FString, TMap<int32, int32>> Drawn;                              // (all kinds of match draw one of these)
		for (const TSharedPtr<FJsonObject>& Case : Cases)
		{
			auto Number = [&Case](const TCHAR* Field) { return Case->GetIntegerField(Field); };
			const USD2MatchTypeData* Type = Types.FindRef(FIntPoint(Number(TEXT("kind")), Number(TEXT("sub"))));
			const int32 Arena = Number(TEXT("arena"));
			TMap<int32, int32> Want;
			int32 All = 0;
			for (const TSharedPtr<FJsonValue>& V : Case->GetArrayField(TEXT("held")))
			{
				All += Want.Add(int32(V->AsArray()[0]->AsNumber()), int32(V->AsArray()[1]->AsNumber()));
			}
			Won.Extras = Number(TEXT("unlocked")) != 0 ? TArray<FName>{ Catalog->UnlockedBy } : TArray<FName>();
			Setup->Rules = FSD2MatchRuleSetup::For(Type);
			Setup->Rules.Arena = Arena;
			auto Hold = [&]()
			{
				int32 Stage = 0, Mat = 0;
				Setup->ResetVenue();
				Setup->ResolveVenue(Stage, Mat);
				return Stage;
			};
			FString Why;
			if (Arena < Catalog->Arenas.Num() || Want.Num() == 1)
			{
				const int32 Stage = Hold();
				Why = Want.Contains(Stage) ? FString() : FString::Printf(TEXT("%d"), Stage);
			}
			else
			{
				++NumRandom;
				const int32 Draws = 6000;
				TMap<int32, int32>& Have = Drawn.FindOrAdd(FString::Printf(TEXT("%d %d"), int32(Type->Arenas), Number(TEXT("unlocked"))));
				for (int32 i = Have.IsEmpty() ? 0 : Draws; i < Draws; ++i)
				{
					++Have.FindOrAdd(Hold());
				}
				for (const TPair<int32, int32>& H : Have)
				{
					const double Often = double(H.Value) / Draws, Should = double(Want.FindRef(H.Key)) / All;
					Why += FMath::Abs(Often - Should) < 0.035 && Should > 0.0 ? FString() : FString::Printf(TEXT(" %d: %.3f (%.3f)"), H.Key, Often, Should);
				}
				Why += Have.Num() == Want.Num() ? FString() : FString::Printf(TEXT(" %d of %d arenas"), Have.Num(), Want.Num());
			}
			if (!Why.IsEmpty() && ++NumWrong <= 8)
			{
				First += FString::Printf(TEXT("\n    %s, arena %d, unlocked %d: %s"), *GetNameSafe(Type), Arena, Number(TEXT("unlocked")), *Why);
			}
		}
		Won = Before;
		Check(NumWrong == 0 && NumRandom > 0,
			FString::Printf(TEXT("ARENAS: %d matches are held where SD2 holds them (%d of them drawn: any arena SD2 can draw, as often), %d wrong %s"),
				Cases.Num(), NumRandom, NumWrong, *First));
	}

	/** nothing is heard past the options: every sound of the project belongs to one of the groups they make louder or softer */
	static void CheckSoundGroups()
	{
		const USD2SoundMixData* Mix = USD2GameData::GetSoundMix();
		Check(Mix && Mix->Groups.Num() > 0, TEXT("OPTIONS: there is a sound mix (DA_SD2_SoundMix)"));
		if (!Mix)
		{
			return;
		}
		TSet<const USoundClass*> Classes;
		for (const FSD2SoundGroup& G : Mix->Groups)
		{
			Classes.Add(G.Class);
			// (the voices of the stories have no softer levels: they are silent or as loud as can be)
			const bool bAlwaysLoud = G.Levels.Num() == 4 && G.Levels[1] == G.Levels[3] && G.Levels[2] == G.Levels[3];
			Check(G.Levels.Num() == 4 && G.Levels[0] == 0.0f && G.Levels[1] > 0.0f && (bAlwaysLoud || (G.Levels[1] < G.Levels[2] && G.Levels[2] < G.Levels[3])),
				FString::Printf(TEXT("OPTIONS: %s has the levels SILENT, MIN, NORMAL and MAX"), *GetNameSafe(G.Class)));
		}
		TArray<FAssetData> Found;
		FARFilter Filter;
		Filter.PackagePaths.Add(TEXT("/Game/SD2"));
		Filter.ClassPaths.Add(USoundBase::StaticClass()->GetClassPathName());
		Filter.bRecursivePaths = Filter.bRecursiveClasses = true;
		IAssetRegistry::GetChecked().ScanPathsSynchronous({ TEXT("/Game/SD2") });
		IAssetRegistry::GetChecked().GetAssets(Filter, Found);
		int32 NumWithout = 0;
		FString First;
		for (const FAssetData& A : Found)
		{
			const USoundBase* Sound = Cast<USoundBase>(A.GetAsset());
			if ((!Sound || !Classes.Contains(Sound->GetSoundClass())) && ++NumWithout <= 8)
			{
				First += TEXT(" ") + A.AssetName.ToString();
			}
		}
		Check(Found.Num() > 0 && NumWithout == 0,
			FString::Printf(TEXT("OPTIONS: all %d sounds belong to a group of BGM VOLUME or SE VOLUME, %d don't%s"), Found.Num(), NumWithout, *First));
	}

	void TestOptions()
	{
		USD2DataSubsystem* Data = GEngine ? GEngine->GetEngineSubsystem<USD2DataSubsystem>() : nullptr;
		TArray<FString> Lines;
		if (!Data || !USD2ArenaCatalog::Get() || !FFileHelper::LoadFileToStringArray(Lines, *SD2RecordedFile(TEXT("work/replay/options.txt"))))
		{
			Info(TEXT("options: no RE/work/replay/options.txt (RE/tools/options_ref.py writes it)"));
			return;
		}
		FSD2GameOptions New;
		TArray<TSharedPtr<FJsonObject>> Values, Matches, Arenas;
		for (const FString& Line : Lines)
		{
			TSharedPtr<FJsonObject> Case;
			if (Line.IsEmpty() || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Line), Case) || !Case)
			{
				continue;
			}
			if (Case->HasField(TEXT("new")))
			{
				New = OptionsFromBytes(Case->GetStringField(TEXT("new")));
			}
			else
			{
				(Case->HasField(TEXT("page")) ? Values : Case->HasField(TEXT("start")) ? Arenas : Matches).Add(Case);
			}
		}
		const FSD2GameOptions Before = Data->GetOptions();
		Check(USD2GameData::Get()->Options == New, TEXT("OPTIONS: a new game begins with SD2's:") + Apart(USD2GameData::Get()->Options, New));
		TMap<FIntPoint, const USD2MatchTypeData*> Types;
		for (const USD2MatchTypeData* Type : USD2MatchTypeData::FindAll())
		{
			Types.Add(FIntPoint(Type->Number, Type->Variation), Type);
		}
		CompareMatches(*Data, Matches, Types);
		Data->SetOptions(New);
		CompareArenas(Arenas, Types);
		CheckSoundGroups();

		TUniquePtr<FOptionsWalk> Walk = MakeUnique<FOptionsWalk>();
		if (Walk->Art.Load())
		{
			Walk->Flow.Begin(Walk->Art);
			WalkPages(*Walk, *Data, Values, New);
			WalkTheRest(*Walk, *Data, New);
			WalkVideo(*Walk, *Data);
			Info(FString::Printf(TEXT("options: %d frames of the screens"), Walk->Frames));
		}
		else
		{
			Check(false, TEXT("the game has a front end (DA_SD2_FrontEnd)"));
		}
		Data->SetOptions(Before);
	}
