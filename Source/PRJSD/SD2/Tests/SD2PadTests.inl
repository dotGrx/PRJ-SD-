// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// The pads of up to four players (included inside the SD2CombatTest commandlet's test class). Ground truth: FUN_800B0644 / FUN_800B05A0 (whose
// pad is whose), FUN_80025A44 / FUN_80025A2C (the pads of a match), FUN_80054028 / FUN_80053268 (what the computer presses), FUN_800AC50C (the
// player list), FUN_800AFBE4 (TITLE SELECT).

	static void TestPads()
	{
		// ---- whose pad is whose
		struct FPlaces { TArray<int32> Pads; const TCHAR* Then; };
		const FPlaces Places[] =
		{
			{ { -1, -1, -1, -1 }, TEXT("0 1 2 3") }, { { 0, -1, -1, -1 }, TEXT("0 1 2 3") }, { { -1, 0, -1, -1 }, TEXT("1 0 2 3") },
			{ { -1, 0, -1, 1 }, TEXT("2 0 3 1") }, { { 0, 0, -1, -1 }, TEXT("0 0 1 2") }, { { 0, 1, 2, 3 }, TEXT("0 1 2 3") },
		};
		for (const FPlaces& Case : Places)
		{
			TArray<int32> Pads = Case.Pads;
			SD2::HandOutPads(Pads);
			const FString Got = FString::JoinBy(Pads, TEXT(" "), [](int32 P) { return FString::FromInt(P); });
			Check(Got == Case.Then, FString::Printf(TEXT("the computer's men get the first pads nobody has: %s (should be %s)"), *Got, Case.Then));
		}

		// ---- the pads of a match
		USD2PadSubsystem* Players = NewObject<USD2PadSubsystem>(NewObject<UGameInstance>(GEngine));
		FSD2MatchPads M;
		TArray<FString> Seen;
		auto Frame = [&](std::initializer_list<uint16> Held)
		{
			for (const uint16 H : Held)
			{
				Players->Feed(0, H);
			}
			M.Poll(Players);
			Seen.Add(FString::Printf(TEXT("%x/%x"), M.GetHeld(0), M.GetPressed(0)));
		};
		Frame({ 0 });
		Frame({ SD2Pad::Cross });
		Frame({ SD2Pad::Cross });
		Frame({ SD2Pad::Cross | SD2Pad::Square, SD2Pad::Cross });    // Square tapped between two game frames
		Frame({ SD2Pad::Cross });
		Frame({ 0, SD2Pad::Cross });                                  // Cross let go and pressed again between two game frames
		Frame({ 0 });
		Frame({ SD2Pad::Circle });
		Players->Feed(0, 0);
		Players->Feed(0, SD2Pad::Start);
		Players->Forget();                                            // pressed while NOW LOADING was up: held, not pressed
		Frame({ SD2Pad::Start });
		const FString Got = FString::Join(Seen, TEXT(" "));
		Check(Got == TEXT("0/0 40/40 40/0 c0/80 40/0 40/40 0/0 20/20 800/800"), FString::Printf(TEXT("what a player holds and presses, game frame by game frame: %s"), *Got));
		M.Press(2, SD2Pad::Triangle);
		const uint16 First = M.GetPressed(2);
		M.Poll(Players);
		const bool bGone = M.GetHeld(2) == 0;
		M.Press(2, SD2Pad::Triangle | SD2Pad::Up);
		Check(First == SD2Pad::Triangle && bGone && M.GetPressed(2) == SD2Pad::Up && M.GetHeld(2) == (SD2Pad::Triangle | SD2Pad::Up),
			TEXT("the computer presses the pad of its man; what it goes on holding is not a new press"));
		Check(M.GetHeld(-1) == 0 && M.GetPressed(4) == 0, TEXT("a man without a pad holds nothing"));

		// ---- who presses a man's pad
		FMatch* Match = new FMatch();
		if (Match->Setup(-900, 900))
		{
			static const FSD2MatchRules Rules = FSD2MatchRules::Default();
			FSD2AiShared Sh;
			Sh.Referee = &Match->Ref;
			Sh.Setup = FSD2AiMatchSetup::FromRules(Rules, 2);
			FSD2Fighter& Man = Match->A;
			FSD2Fighter& Cpu = Match->B;
			Man.bHuman = Man.bHumanSlot = true;
			Man.PadIndex = 0;
			Cpu.PadIndex = 1;
			FSD2CpuController CA, CB;
			CA.Init(Man, nullptr, 2);
			CB.Init(Cpu, nullptr, 2);
			CA.SetShared(&Sh);
			CB.SetShared(&Sh);
			const uint16 Everything = 0xF9FF;
			bool bLeftAlone = true, bPassesOn = true;
			int32 Written = 0;
			for (int32 t = 0; t < 40; ++t)
			{
				bLeftAlone &= CA.Tick(Everything) == Everything && !CA.HasWrittenPad();
				const uint16 His = CB.Tick(Everything);
				Written += CB.HasWrittenPad() ? 1 : 0;
				bPassesOn &= (His & 0x900) == 0x900 && (t >= 10 || His == 0x900);
				Sh.EndFrame();
			}
			Check(bLeftAlone, TEXT("a man a player drives: his CPU leaves the pad alone"));
			Check(Written == 40 && bPassesOn, FString::Printf(TEXT("the computer's man: his pad is written every frame (%d of 40), Start and Select go through, nothing else, and in the first 10 frames he stands"), Written));
		}
		delete Match;

		// ---- VIBRATION: who feels a hit, and what the motors do then (FUN_80049878, FUN_800499F4)
		FMatch* Hit = new FMatch();
		if (Hit->Setup(-450, 450))
		{
			FString Felt;
			Hit->A.OnShakePad = [&Felt](ESD2PadShake How) { Felt += FString::Printf(TEXT("A%d "), (int32)How); };
			Hit->B.OnShakePad = [&Felt](ESD2PadShake How) { Felt += FString::Printf(TEXT("B%d "), (int32)How); };
			Hit->Press(SD2Pad::Cross);
			Hit->RunUntil([&] { return Hit->A.HitsLanded > 0; }, 40);
			Check(Felt == TEXT("A0 B1 ") && Hit->A.bPadShakes, FString::Printf(TEXT("a strike lands: the pad of him who hits shakes, then his who is hit: %s"), *Felt));
			Hit->Step();
			Check(!Hit->A.bPadShakes && !Hit->B.bPadShakes, TEXT("nobody's pad begins to shake in the frame after"));
			Felt.Reset();
			Hit->Setup(-450, 450);
			Hit->A.OnShakePad = [&Felt](ESD2PadShake How) { Felt += FString::Printf(TEXT("A%d "), (int32)How); };
			Hit->B.OnShakePad = [&Felt](ESD2PadShake How) { Felt += FString::Printf(TEXT("B%d "), (int32)How); };
			for (int32 t = 0; t < 40 && Hit->A.HitsLanded == 0 && Felt.IsEmpty(); ++t)
			{
				Hit->Step(t == 0 ? SD2Pad::Cross : 0, t == 0 ? SD2Pad::Cross : 0, SD2Pad::Square, t == 0 ? SD2Pad::Square : 0);
			}
			Check(Felt == TEXT("A0 B1 ") && Hit->A.HitsLanded == 0, FString::Printf(TEXT("the same when he guards himself: %s"), *Felt));
		}
		delete Hit;
		auto Motors = [](const USD2InputData* Data, ESD2PadShake How)
		{
			FString Out;
			UForceFeedbackEffect* Effect = Data ? Data->Shakes.FindRef(How) : nullptr;
			if (!Effect)
			{
				return Out;
			}
			// (in the middle of every frame of the match)
			FActiveForceFeedbackEffect Playing(Effect, FForceFeedbackParameters(), PLATFORMUSERID_NONE);
			Playing.PlayTime = -0.5f / 30.0f;
			for (int32 t = 0; t < 20; ++t)
			{
				FForceFeedbackValues V;
				if (!Playing.Update(1.0f / 30.0f, V))
				{
					break;
				}
				Out += FString::Printf(TEXT("%d/%d "), FMath::RoundToInt(FMath::Max(V.LeftLarge, V.RightLarge) * 255), FMath::RoundToInt(FMath::Max(V.LeftSmall, V.RightSmall) * 255));
			}
			return Out;
		};
		const FString Small = Motors(USD2GameData::GetInput(), ESD2PadShake::Hits), Large = Motors(USD2GameData::GetInput(), ESD2PadShake::IsHit);
		Check(Small == TEXT("0/255 0/0 0/255 0/0 0/255 0/0 0/255 0/0 0/255 0/0 0/255 "), FString::Printf(TEXT("he who hits: the small motor, 11 frames, every other one: %s"), *Small));
		Check(Large == TEXT("250/0 0/0 250/0 0/0 250/0 0/0 250/0 0/0 250/0 0/0 250/0 "), FString::Printf(TEXT("he who is hit: the large motor at 250 of 255: %s"), *Large));
		Check(FSD2GameOptions().bVibration && USD2GameData::Get()->Options.bVibration, TEXT("VIBRATION is ON until somebody turns it off"));

		// ---- the asset: every button, and the stick in its eight directions
		const USD2InputData* Input = USD2GameData::GetInput();
		Check(Input && Input->Mapping && Input->Stick && Input->Buttons.Num() == 14, TEXT("DA_SD2_Input has the keys, the stick and the 14 buttons"));
		if (Input)
		{
			FString Around;
			for (int32 i = 0; i < 16; ++i)
			{
				const double A = UE_DOUBLE_TWO_PI * i / 16.0 + 0.01;
				Around += FString::Printf(TEXT("%x "), Input->StickButtons(FVector2D(FMath::Cos(A), FMath::Sin(A)) * 0.9) >> 12);
			}
			Check(Around == TEXT("2 3 3 1 1 9 9 8 8 c c 4 4 6 6 2 ") && Input->StickButtons(FVector2D(0.3, 0.3)) == 0,
				FString::Printf(TEXT("the stick stands for the direction buttons in eight sectors: %s"), *Around));
		}

		// ---- the player list: what needs a pad that is not plugged in is dark
		FSD2MenuArt Art;
		FSD2MenuBackground Bg;
		FSD2MenuFlow Flow;
		if (!Art.Load())
		{
			Check(false, TEXT("the game has a front end (DA_SD2_FrontEnd)"));
			return;
		}
		Flow.Init(Art, Bg);
		auto Dark = [&](const TCHAR* Type, int32 Connected)
		{
			Flow.ConnectedPads = Connected;
			FString Out;
			if (Flow.GoToSelect(USD2MatchTypeData::FindByName(Type, -1)))
			{
				for (const FSD2ModeItem& L : Flow.List.Modes)
				{
					Out += (L.Flags & 4) ? TEXT("-") : TEXT("x");
				}
			}
			return Out;
		};
		const FString One = Dark(TEXT("SingleWithManager"), 1), Two = Dark(TEXT("SingleWithManager"), 3), Gap = Dark(TEXT("SingleWithManager"), 5), All = Dark(TEXT("SingleWithManager"), 15);
		Check(One == TEXT("xx-----x") && Two == TEXT("xxxxx--x") && Gap == TEXT("xx-----x") && All == TEXT("xxxxxxxx"),
			FString::Printf(TEXT("the player list of SINGLE WITH MANAGER: one pad %s, two %s, pads 1 and 3 %s, four %s"), *One, *Two, *Gap, *All));

		// ---- TITLE SELECT: the player whose man is the champion chooses
		FSD2Rankings Save;
		Save.Load();
		for (int32 Champion = 0; Champion < 2; ++Champion)
		{
			TArray<FSD2MuEntrant> Men;
			Men.SetNum(4);
			const TArray<int32> Ranked = Save.RankingOf(1);
			for (int32 i = 0; i < 2 && Ranked.Num() > 1; ++i)
			{
				Men[i].CharId = Ranked[i == Champion ? 0 : 1];
				Men[i].Player = Men[i].Team = i;
			}
			Men[2].Control = Men[3].Control = 1;
			FSD2TitleSelect T;
			T.Begin(Art, Save, Men, 1 << 1);
			auto Press = [&](int32 Player, uint16 Buttons)
			{
				uint16 Held[4] = {};
				for (const uint16 B : { Buttons, uint16(0) })
				{
					FSD2MenuCanvas C;
					Held[Player] = B;
					T.Tick(Held, Bg, C);
				}
			};
			while (T.Phase != FSD2TitleSelect::EPhase::Main)
			{
				Press(0, 0);
			}
			Press(1 - Champion, SD2Pad::Cross);                      // the other one has nothing to say
			const bool bNothing = T.State[Champion][0] == 1 && !T.bPlayer[1 - Champion] && T.bPlayer[Champion];
			Press(Champion, SD2Pad::Cross);
			const bool bChosen = T.State[Champion][0] == 2;
			Press(Champion, SD2Pad::Down);
			Press(Champion, SD2Pad::Cross);
			Check(bNothing && bChosen && T.bDecided && T.TitleMask == 1 && T.EntrantTitles[Champion] == 1 && T.EntrantTitles[1 - Champion] == 0,
				FString::Printf(TEXT("TITLE SELECT, player %d has the champion: he puts the title on the line, the other one can't (%s)"), Champion + 1, *T.DebugState()));
		}
	}
