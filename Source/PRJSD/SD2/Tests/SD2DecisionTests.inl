// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// The computer players' behaviour trees against the game's own evaluator (included inside the SD2CombatTest commandlet's test class).
// Ground truth: RE/work/replay/decisions.txt (RE/tools/decision_ref.py runs FUN_8005543C in situations of every sort).

	/** In every situation the trees come to what the game's code came to: the same action with the same buttons, after as many random numbers,
	 *  and the same reversals are used up. */
	void TestDecisions()
	{
		TArray<FString> Lines;
		if (!FFileHelper::LoadFileToStringArray(Lines, *SD2RecordedFile(TEXT("work/replay/decisions.txt"))) || Lines.Num() < 2)
		{
			Info(TEXT("decisions: no RE/work/replay/decisions.txt (RE/tools/decision_ref.py writes it)"));
			return;
		}
		TArray<FString> Names;
		Lines[0].Mid(2).ParseIntoArrayWS(Names);
		TMap<FString, int32> Column;
		for (int32 i = 0; i < Names.Num(); ++i)
		{
			Column.Add(Names[i], i);
		}
		TArray<int64> V;
		auto Is = [&](const TCHAR* Name) -> int64 { return V[Column.FindChecked(Name)]; };
		const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
		TArray<const USD2ArenaData*> Arenas;
		for (int32 i = 0; Catalog && i < Catalog->Arenas.Num(); ++i)
		{
			Arenas.Add(Catalog->FindArena(i));
		}
		int32 Done = 0, Chosen = 0, Wrong = 0;
		TSet<int32> Different;
		FString FirstWrong;
		const double Start = FPlatformTime::Seconds();
		for (int32 L = 1; L < Lines.Num(); ++L)
		{
			V.Reset();
			for (const TCHAR* At = *Lines[L]; *At; )
			{
				TCHAR* End = nullptr;
				V.Add(FCString::Strtoi64(At, &End, 10));
				At = *End ? End + 1 : End;
			}
			if (V.Num() != Names.Num())
			{
				continue;
			}
			FSD2AiShared Sh;
			const int32 Stage = (int32)Is(TEXT("stage"));
			Sh.Setup.Arena = Arenas.IsValidIndex(Stage) ? Arenas[Stage] : nullptr;
			Sh.Setup.bOverTheTop = Is(TEXT("r_b8")) != 0;
			Sh.Setup.bCage = Is(TEXT("r_bb")) != 0;
			Sh.Setup.bNoExits = Is(TEXT("r_bc")) != 0;
			Sh.Setup.bTables = Is(TEXT("r_c6")) != 0;
			Sh.Setup.bLadder = Is(TEXT("r_c7")) != 0;
			Sh.Setup.bCasket = Is(TEXT("r_c8")) != 0;
			Sh.Setup.bCell = Is(TEXT("r_c9")) != 0;
			Sh.Rng.Lcg = (uint32)Is(TEXT("lcg"));
			FSD2CpuController C;
			C.InitDetached(SD2CpuProfile((int32)Is(TEXT("profile"))), (int32)Is(TEXT("difficulty")));
			C.SetShared(&Sh);
			FSD2AiPerception& P = C.P;
			P.Situation = (uint16)Is(TEXT("situation"));
			P.Dist = (int32)Is(TEXT("distance"));
			P.FacingTarget = (uint8)Is(TEXT("faces"));
			P.TargetFacing = (uint8)Is(TEXT("faced"));
			P.B0 = (uint8)Is(TEXT("b0"));
			P.B1 = (uint8)Is(TEXT("b1"));
			P.DamageLevel = (uint8)Is(TEXT("damage"));
			P.Side[0] = (uint8)Is(TEXT("side"));
			C.RevLatchGrab = (uint8)Is(TEXT("latch_grab"));
			C.RevLatchStrike = (uint8)Is(TEXT("latch_strike"));
			P.St[0] = (uint32)Is(TEXT("me_state"));
			P.St[1] = (uint32)Is(TEXT("you_state"));
			P.Loc[0] = (uint8)Is(TEXT("me_place"));
			P.Loc[1] = (uint8)Is(TEXT("you_place"));
			P.Out[0] = (uint8)Is(TEXT("me_out"));
			P.Out[1] = (uint8)Is(TEXT("you_out"));
			P.Pos[0] = { (int32)Is(TEXT("me_facing")), (int16)Is(TEXT("me_z")), (int16)Is(TEXT("me_x")) };
			P.Pos[1] = { (int32)Is(TEXT("you_facing")), (int16)Is(TEXT("you_z")), (int16)Is(TEXT("you_x")) };
			P.Body[0].Motion = (int32)Is(TEXT("me_motion"));
			P.Body[0].Frame = (int32)Is(TEXT("me_frame"));
			P.Body[0].Flags = (uint32)Is(TEXT("me_flags"));
			P.Body[0].Rev = (int32)(uint32)Is(TEXT("me_reverse"));
			P.Body[1].Motion = (int32)Is(TEXT("you_motion"));
			P.Body[1].Frame = (int32)Is(TEXT("you_frame"));
			P.Body[1].Flags = (uint32)Is(TEXT("you_flags"));

			const int32 Action = C.EvaluateForTest();
			const int32 Buttons = Action ? C.Param : 0;
			const bool bSame = Action == (int32)Is(TEXT("action")) && Buttons == (int32)Is(TEXT("param")) && Sh.Rng.Lcg == (uint32)Is(TEXT("lcg_after"))
				&& C.RevLatchGrab == (uint8)Is(TEXT("latch_grab_after")) && C.RevLatchStrike == (uint8)Is(TEXT("latch_strike_after"));
			++Done;
			Chosen += Action != 0;
			Different.Add(Action << 8 | Buttons);
			if (!bSame && ++Wrong <= 5)
			{
				FirstWrong += FString::Printf(TEXT("\n  line %d (situation %x, places %d/%d): %x with %x, random %08x, latches %d %d - the game: %x with %x, %08x, %d %d"), L + 1, P.Situation, P.Loc[0], P.Loc[1],
					Action, Buttons, Sh.Rng.Lcg, C.RevLatchGrab, C.RevLatchStrike, (int32)Is(TEXT("action")), (int32)Is(TEXT("param")), (uint32)Is(TEXT("lcg_after")), (int32)Is(TEXT("latch_grab_after")),
					(int32)Is(TEXT("latch_strike_after")));
			}
		}
		Info(FString::Printf(TEXT("decisions: %d situations, %d times something is chosen, %d different things; %.0f microseconds each"), Done, Chosen, Different.Num(),
			(FPlatformTime::Seconds() - Start) * 1e6 / FMath::Max(1, Done)));
		Check(Done == Lines.Num() - 1 && Done > 1000 && Wrong == 0, FString::Printf(TEXT("decisions: the trees choose what the game's own code chooses, after as many random numbers (%d of %d not)%s"),
			Wrong, Done, *FirstWrong));
	}
