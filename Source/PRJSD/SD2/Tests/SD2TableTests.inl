// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// The TABLE match (rule C6, rows 35 / 36; included inside the SD2CombatTest commandlet's test class). RE/table_match_findings.md,
// ground truth RE/dumps/table (the debug recomp on the raw disc: EXHIBITION > SPECIAL > TABLE > SINGLE, COM vs COM).

	/** the TABLE match: the rule bytes, the two tables' set-up, the wins (a table spot breaking a wooden table, a dive through
	 *  any table), the spots that do not win (the table holds; through an announce table by a grapple), and CPU vs CPU */
	void TestTableMatch(bool bLog)
	{
		FMatch M;
		M.BFile = TEXT("TheUndertaker");                  // The Rock vs The Undertaker (the recomp's)
		static FSD2MatchRules TableRules;
		TableRules.Falls = ESD2FallRule::None;                                     // row 35: B4 0, B5 0, B6 0, B7 0, B9 0, C6 1
		TableRules.bKnockOuts = false;
		TableRules.bRopeBreaks = false;
		TableRules.bRingOutCount = false;
		TableRules.bSubmissions = false;
		TableRules.bTables = true;
		FSD2Rng Rng;
		FSD2AnnounceTable T0(0x0C), T1(0x0C);
		FSD2MotionLibrary::Get().EnsureLoaded();
		// the match's items as FUN_80017278 makes them (slots 0 / 1, before the stage's steps and announce table halves)
		auto Reset = [&](int32 Seed = 0)
		{
			M.Setup(-1200, 1200, 3072, 1024, Seed);
			M.RefRules = &TableRules;
			for (FSD2Fighter* F : { &M.A, &M.B })
			{
				F->Rules = &TableRules;
				F->Everyone = { &M.A, &M.B };
				F->SharedRng = &Rng;
			}
			Rng.Index = (uint8)(16 + Seed * 7);
			T0 = FSD2AnnounceTable(0x0C);
			T1 = FSD2AnnounceTable(0x0C);
			T0.Rng = &Rng;
			T1.Rng = &Rng;
			T0.Slot = 0;
			T1.Slot = 1;
			M.Props.Insert(&T0, 0);
			M.Props.Insert(&T1, 1);
		};
		auto Put = [](FSD2Prop& P, int32 X, int32 Z, int32 F) { PutThing(P, X, Z, F); };
		// B knocked onto the table at (0, 1600) by a back-hit reaction (0x172 with the table ahead of him) -> 0x623 -> 0x622
		auto OntoTable = [&](FSD2Prop& T, int32 TX, int32 TZ) -> bool
		{
			Put(T, TX, TZ, 0);
			Stage(M.A, TX + 2500, TZ + 900, 0);
			Stage(M.B, TX, TZ - 1400, 0x800, 0x172);
			M.Step();
			return M.RunUntil([&] { return M.B.Runner.Id == 0x622; }, 60) >= 0;
		};
		// A grabs him there (Circle, no stick): 0x62C with the table's variant; run the spot through (or until a result)
		auto Spot = [&](FSD2Prop& T, int32 TX, int32 TZ, int32& OutVar, int32& OutDecideFrame, int32 Side = -1) -> bool
		{
			M.B.Stun = 300;
			Stage(M.A, TX, TZ + Side * 1300, Side < 0 ? 0x800 : 0);
			M.Step();
			M.Press(SD2Pad::Circle);
			if (M.RunUntil([&] { return M.A.Runner.Id == 0x62C; }, 30) < 0)
			{
				return false;
			}
			OutVar = M.A.Runner.Var;
			OutDecideFrame = -1;
			for (int32 t = 0; t < 800 && M.A.Runner.Id == 0x62C; ++t)
			{
				const int32 Played = M.A.Runner.Frame;
				M.Step();
				if (OutDecideFrame < 0 && M.B.Decided)
				{
					OutDecideFrame = Played;                      // the frame whose events this step ran
				}
			}
			for (int32 t = 0; t < 4; ++t) M.Step();
			return true;
		};

		// ---- the rules: the menu's bytes for TABLE > SINGLE (107 / 0, row 35) = the recomp's live block
		{
			const FSD2MatchRules S = SD2MenuMatch(TEXT("MT_Table")).Rules;
			Check(SD2SameRules(S, TEXT("0000000000000F0000010000000000000000010000000000000000")),
				FString::Printf(TEXT("table: TABLE > SINGLE (107 / 0, row 35) -> bytes %s (recomp live: 00 00 00 00 00 00 0F 00 00 01 00 .. C6 01 ..)"), *SD2RuleBytes(S)));
			const FSD2MatchRules T = SD2MenuMatch(TEXT("MT_Table_TornadoTag")).Rules;
			Check(T.bTables && T.bFirstFallWins && T.Falls == ESD2FallRule::None, FString::Printf(TEXT("table: TORNADO TAG (107 / 1, row 36): %s"), *T.Describe()));
			const FSD2AiMatchSetup Ai = FSD2AiMatchSetup::FromRules(TableRules, 2);
			Check(Ai.bTables && Ai.Falls == ESD2FallRule::None, TEXT("table: the AI reads C6 (and no falls) from the rules"));
		}

		// ---- the set-up (FUN_80017278 with C6): two wooden tables, four RAND() draws; with the recomp's table index (16) they
		// land at (-3289, 2520) / (4076, -4035) and the first is pushed out of the apron box by the bell: (-4200, 2520)
		{
			Reset();
			Stage(M.A, -6000, -6000, 0);
			Stage(M.B, 6000, 6000, 0);
			Rng.Index = 16;
			const FIntPoint P0 = USD2ItemsFeature::RandomSpot(Rng);
			const FIntPoint P1 = USD2ItemsFeature::RandomSpot(Rng);
			T0.Place(P0.X, P0.Y, 0);
			T1.Place(P1.X, P1.Y, 0);
			const bool bResting = T0.Runner.Id == 0x5DC && T0.Runner.Var == 5 && T0.Record == 0 && T0.Class == 5 && T0.IsPickable();
			for (int32 t = 0; t < 8; ++t) M.Step();
			Check(P0 == FIntPoint(-3289, 2520) && P1 == FIntPoint(4076, -4035) && bResting && T0.X == -4200 && T0.Z == 2520 && T1.X == 4076 && T1.Z == -4035
				&& T0.Record == 0 && T1.Record == 0 && T0.IsPickable() && T1.IsPickable(),
				FString::Printf(TEXT("table: the two tables at (%d, %d) / (%d, %d) -> (%d, %d) / (%d, %d) (recomp (-3289, 2520) / (4076, -4035) -> (-4200, 2520) / (4076, -4035)), resting %d"),
					P0.X, P0.Y, P1.X, P1.Y, T0.X, T0.Z, T1.X, T1.Z, bResting ? 1 : 0));
		}

		// ---- under C6 a table spot on a wooden table with a sound victim (no broken part) always holds (var 95): no decision
		{
			int32 Spots = 0, Holds = 0, Decided = 0;
			for (int32 Seed = 0; Seed < 6; ++Seed)
			{
				Reset(Seed);
				Put(T1, 6000, 6000, 0);
				if (!OntoTable(T0, 0, 1600))
				{
					if (bLog) Info(FString::Printf(TEXT("  table seed %d: not on it: %s"), Seed, *M.B.DebugString()));
					continue;
				}
				int32 Var = 0, DecideFrame = -1;
				if (!Spot(T0, 0, 1600, Var, DecideFrame)) continue;
				++Spots;
				Holds += Var == 95 && T0.Record == 0;
				Decided += M.B.Decided != 0 || M.Ref.Result != ESD2MatchResult::None;
				if (Seed == 0)
				{
					// he stands on it (0x628, the table still in the spot's id); R1 hops him down (0x101): FUN_8002E8FC rests the
					// table again (0x5DC var 95 - 0x5A = 5, pickable) once nobody is linked to it (recomp: 0x62C v95 -> 0x5DC v5)
					const bool bStands = M.B.Runner.Id == 0x628 && T0.bOccupied && T0.Runner.Id == 0x62C && T0.Runner.Var == 95;
					M.Step(0, 0, SD2Pad::R1, SD2Pad::R1);
					const int32 Off = M.RunUntil([&] { return T0.Runner.Id == 0x5DC; }, 60);
					Check(bStands && Off >= 0 && T0.Runner.Var == 5 && !T0.bOccupied && T0.IsPickable(),
						FString::Printf(TEXT("table: after the hold he stands on it (%d), hops down: the table rests again after %d frames (0x%X var %d, pickable %d)"),
							bStands ? 1 : 0, Off, T0.Runner.Id, T0.Runner.Var, T0.IsPickable() ? 1 : 0));
				}
				if (bLog) Info(FString::Printf(TEXT("  table seed %d: 0x62C var %d record %d, B %s"), Seed, Var, T0.Record, *M.B.DebugString()));
			}
			Check(Spots >= 4 && Holds == Spots && Decided == 0,
				FString::Printf(TEXT("table: a sound victim: %d spots, the table held %d times (var 95: he ends on it, 0x628), decided %d (none)"), Spots, Holds, Decided));
		}

		// ---- with a broken part: the spot breaks the table on a COIN (var 5 -> record 1) and decides him at its `56` (f88):
		// A7 1, result 2, the attacker wins; the COIN's other side holds (var 95) and decides nothing
		{
			int32 Wins = 0, Holds = 0, Bad = 0, Frame = -1;
			for (int32 Seed = 0; Seed < 10; ++Seed)
			{
				Reset(Seed);
				Put(T1, 6000, 6000, 0);
				M.B.Hp[1] = 0;                                    // a broken part (FUN_80050B70 > 0)
				if (!OntoTable(T0, 0, 1600)) continue;
				int32 Var = 0, DecideFrame = -1;
				if (!Spot(T0, 0, 1600, Var, DecideFrame)) continue;
				for (int32 t = 0; t < 3; ++t) M.Step();
				const bool bWin = M.B.Decided == 1 && M.Ref.Result == ESD2MatchResult::KnockOut && M.Ref.Winner == M.A.Index && T0.Record == 1;
				if (Var == 5 && bWin) { ++Wins; Frame = DecideFrame; }
				else if (Var == 95 && !M.B.Decided && M.Ref.Result == ESD2MatchResult::None && T0.Record == 0) ++Holds;
				else ++Bad;
				if (bLog) Info(FString::Printf(TEXT("  table seed %d: 0x62C var %d record %d decided %d at f%d result %d winner %d"), Seed, Var, T0.Record,
					M.B.Decided, DecideFrame, (int32)M.Ref.Result, M.Ref.Winner));
			}
			Check(Wins > 0 && Holds > 0 && Bad == 0 && Frame == 88,
				FString::Printf(TEXT("table: through the table (0x62C var 5, the table broken) wins %d times, decided at its frame %d (88: the `56`); the table held %d times (no decision); other %d"),
					Wins, Frame, Holds, Bad));
		}

		// ---- through an announce table (0x0D) by a table spot: it always breaks (var 5) but FUN_80049198 only counts a wooden
		// table: no decision (a break that does not win)
		{
			Reset();
			Put(T0, 6000, 6000, 0);
			Put(T1, -6000, 6000, 0);
			M.B.Hp[1] = 0;
			FSD2AnnounceTable& AT = M.TableL;                      // the stage's left half at (-1500, -7000)
			Stage(M.A, 1500, -3500, 0);
			Stage(M.B, -1500, -5600, 0, 0x172);
			M.Step();
			const bool bOn = M.RunUntil([&] { return M.B.Runner.Id == 0x622; }, 60) >= 0;
			int32 Var = 0, DecideFrame = -1;
			const bool bSpot = bOn && Spot(AT, -1500, -7000, Var, DecideFrame, 1);
			for (int32 t = 0; t < 3; ++t) M.Step();
			Check(bOn && bSpot && Var == 5 && AT.Record == 1 && !M.B.Decided && M.Ref.Result == ESD2MatchResult::None,
				FString::Printf(TEXT("table: 0x62C through an announce table (var %d, record %d): no decision (%d, result %d)"), Var, AT.Record, M.B.Decided, (int32)M.Ref.Result));
		}

		// ---- a dive onto the man lying on a table (FUN_8004BF50: 0x626 for an attacker with 0x20000 from another team) puts
		// him through it and decides him (FUN_8004CA5C, any table); a plain strike there is 0x625 (the table holds): nothing
		for (int32 Kind = 0; Kind < 3; ++Kind)
		{
			// 0 a strike on the wooden table, 1 a dive on the wooden table, 2 a dive on the announce table
			Reset();
			Put(T1, 6000, 6000, 0);
			FSD2Prop& T = Kind == 2 ? static_cast<FSD2Prop&>(M.TableL) : static_cast<FSD2Prop&>(T0);
			bool bOn = false;
			if (Kind == 2)
			{
				Put(T0, 6000, -6000, 0);
				Stage(M.A, 1500, -3500, 0);
				Stage(M.B, -1500, -5600, 0, 0x172);
				M.Step();
				bOn = M.RunUntil([&] { return M.B.Runner.Id == 0x622; }, 60) >= 0;
			}
			else
			{
				bOn = OntoTable(T0, 0, 1600);
			}
			if (Kind != 0)
			{
				M.A.Flags |= SD2Flags::Unreversible;              // a dive (0xDAC..: 0x21020)
			}
			M.A.DebugStrikeHit(M.B, M.B.BodyCentre(), 2);
			const int32 Reaction = M.B.Runner.Id;
			for (int32 t = 0; t < 40; ++t) M.Step();
			const bool bThrough = Kind != 0;
			Check(bOn && Reaction == (bThrough ? 0x626 : 0x625) && (M.B.Decided == (bThrough ? 1 : 0))
				&& (bThrough ? M.Ref.Result == ESD2MatchResult::KnockOut && M.Ref.Winner == M.A.Index && T.Record == 1 : M.Ref.Result == ESD2MatchResult::None && T.Record == 0),
				FString::Printf(TEXT("table: %s on the man lying on %s -> %x, record %d, decided %d, result %d"),
					Kind == 0 ? TEXT("a strike") : TEXT("a dive"), Kind == 2 ? TEXT("an announce table") : TEXT("a wooden table"),
					Reaction, T.Record, M.B.Decided, (int32)M.Ref.Result));
		}

		// ---- outside the TABLE match a dive through a table decides nothing (no C6)
		{
			static FSD2MatchRules Plain;
			Plain.Falls = ESD2FallRule::InTheRing;
			Reset();
			for (FSD2Fighter* F : { &M.A, &M.B }) F->Rules = &Plain;
			M.RefRules = &Plain;
			Put(T1, 6000, 6000, 0);
			const bool bOn = OntoTable(T0, 0, 1600);
			M.A.Flags |= SD2Flags::Unreversible;
			M.A.DebugStrikeHit(M.B, M.B.BodyCentre(), 2);
			const int32 Reaction = M.B.Runner.Id;
			for (int32 t = 0; t < 40; ++t) M.Step();
			Check(bOn && Reaction == 0x626 && T0.Record == 1 && !M.B.Decided,
				FString::Printf(TEXT("table: without C6 a dive through the table (%x, record %d) decides nothing (%d)"), Reaction, T0.Record, M.B.Decided));
		}
	}

	/** CPU vs CPU TABLE matches (The Rock vs The Undertaker, difficulty 2): set up as FUN_80017278 does, they end with a man
	 *  put through a table (result 2) - recomp: RE/dumps/table/rec_cvc*.jsonl */
	void TestTableCpuMatches(bool bLog)
	{
		int32 Ended = 0, ByTable = 0, Other = 0;
		FString Lines;
		const int32 Runs = 4;
		for (int32 Run = 0; Run < Runs; ++Run)
		{
			FMatch M;
			M.BFile = TEXT("TheUndertaker");
			FSD2MatchRules R;
			R.Falls = ESD2FallRule::None;
			R.bKnockOuts = false;
			R.bRopeBreaks = false;
			R.bRingOutCount = false;
			R.bSubmissions = false;
			R.bTables = true;
			M.Setup(-1200, 1200);
			M.RefRules = &R;
			FSD2AiShared Sh;
			Sh.Referee = &M.Ref;
			Sh.Setup = FSD2AiMatchSetup::FromRules(R, 2);
			Sh.Rng.Index = (uint8)(16 + 61 * Run);
			for (FSD2Fighter* F : { &M.A, &M.B })
			{
				F->Rules = &R;
				F->Everyone = { &M.A, &M.B };
				F->SharedRng = &Sh.Rng;
			}
			FSD2AnnounceTable T0(0x0C), T1(0x0C);
			FSD2AnnounceTable* Items[2] = { &T0, &T1 };
			for (int32 i = 0; i < 2; ++i)
			{
				const FIntPoint P = USD2ItemsFeature::RandomSpot(Sh.Rng);
				Items[i]->Slot = i;
				Items[i]->Rng = &Sh.Rng;
				Items[i]->Place(P.X, P.Y, 0);
			}
			M.Props.Insert(&T0, 0);
			M.Props.Insert(&T1, 1);
			FSD2CpuController CA, CB;
			CA.Init(M.A, nullptr, 2);
			CB.Init(M.B, nullptr, 2);
			CA.SetShared(&Sh);
			CB.SetShared(&Sh);
			TMap<int32, int32> Ev;
			uint16 PrevA = 0, PrevB = 0;
			int32 LastM[2] = { -1, -1 };
			int32 Tick = 0, Through = -1, ThroughVar = -1;
			const int32 Limit = 27000;                               // the OPTIONS' 15 minutes
			for (; Tick < Limit && M.Ref.Result == ESD2MatchResult::None; ++Tick)
			{
				const uint16 PadA = CA.Tick(0);
				const uint16 PadB = CB.Tick(0);
				M.Step(PadA, PadA & ~PrevA, PadB, PadB & ~PrevB);
				Sh.EndFrame();
				PrevA = PadA;
				PrevB = PadB;
				FSD2Fighter* F[2] = { &M.A, &M.B };
				for (int32 w = 0; w < 2; ++w)
				{
					const int32 Id = F[w]->Runner.Id;
					if (Id != LastM[w] && InSet(Id, { 0x5E4, 0x5E8, 0x622, 0x623, 0x625, 0x626, 0x627, 0x628, 0x629, 0x62C, 0x62E, 0x62F, 0x101 }))
					{
						++Ev.FindOrAdd(Id | (F[w]->Runner.Var >= 90 && Id >= 0x62C ? 0x10000 : 0));
						if (Id == 0x626 || ((Id == 0x62C || Id == 0x62E || Id == 0x62F) && F[w]->Runner.Var < 90 && F[w]->Runner.Sel == 1))
						{
							Through = Tick;
							ThroughVar = Id;
						}
						if (bLog) Info(FString::Printf(TEXT("  TABLE %d tick %5d W%d %x/%d sel %d at (%d, %d) | tables rec %d %d"), Run, Tick, w, Id, F[w]->Runner.Var,
							F[w]->Runner.Sel, F[w]->Loco.X, F[w]->Loco.Z, T0.Record, T1.Record));
					}
					LastM[w] = Id;
				}
				for (int32 w = 0; w < 2 && bLog; ++w)
				{
					FSD2Fighter& X = *F[w];
					if ((X.Runner.Id == 0x62C || X.Runner.Id == 0x62E || X.Runner.Id == 0x62F) && X.Runner.Sel == 0 && X.Runner.Var < 90 && X.Runner.Frame >= 86 && X.Runner.Frame <= 92)
					{
						FSD2Fighter& V = w == 0 ? M.B : M.A;
						Info(FString::Printf(TEXT("  TABLE %d tick %5d spot W%d f%d: V %x/%d sel %d decided %d flags %08x slot %s | rec %d %d"), Run, Tick, w, X.Runner.Frame,
							V.Runner.Id, V.Runner.Var, V.Runner.Sel, V.Decided, V.Flags, X.SlotProp ? *FString::Printf(TEXT("%x"), X.SlotProp->Type) : TEXT("-"), T0.Record, T1.Record));
					}
				}
				if (bLog && Tick % 750 == 0)
				{
					Info(FString::Printf(TEXT("  TABLE %d tick %5d A %x/%d (%d, %d) loc %d act %x | B %x/%d (%d, %d) loc %d act %x | T0 %x (%d, %d) loc %d occ %d carrier %d | T1 %x (%d, %d) loc %d occ %d carrier %d"),
						Run, Tick, M.A.Runner.Id, M.A.Runner.Var, M.A.Loco.X, M.A.Loco.Z, M.A.Location, CA.GetActionId(), M.B.Runner.Id, M.B.Runner.Var, M.B.Loco.X, M.B.Loco.Z,
						M.B.Location, CB.GetActionId(), T0.Runner.Id, T0.X, T0.Z, T0.Location, T0.bOccupied ? 1 : 0, T0.Carrier ? 1 : 0, T1.Runner.Id, T1.X, T1.Z, T1.Location,
						T1.bOccupied ? 1 : 0, T1.Carrier ? 1 : 0));
				}
			}
			FString Hist;
			Ev.KeySort([](int32 L, int32 Rr) { return L < Rr; });
			for (const auto& KV : Ev) Hist += FString::Printf(TEXT("%x:%d "), KV.Key, KV.Value);
			Info(FString::Printf(TEXT("table CPU run %d: %d ticks, result %d winner %d, through a table at %d (%x) | hp A %d %d %d %d B %d %d %d %d | %s"), Run, Tick,
				(int32)M.Ref.Result, M.Ref.Winner, Through, ThroughVar, M.A.Hp[0], M.A.Hp[1], M.A.Hp[2], M.A.Hp[3], M.B.Hp[0], M.B.Hp[1], M.B.Hp[2], M.B.Hp[3], *Hist));
			Ended += M.Ref.Result == ESD2MatchResult::KnockOut;
			Other += M.Ref.Result != ESD2MatchResult::KnockOut && M.Ref.Result != ESD2MatchResult::None;
			ByTable += M.Ref.Result == ESD2MatchResult::KnockOut && Through >= 0 && (T0.Record == 1 || T1.Record == 1 || ThroughVar == 0x626);
			Lines += FString::Printf(TEXT("%d:%d "), Run, Tick);
		}
		// (a run may reach the OPTIONS' 15 minutes: TIME UP, a draw, as in SD2 - the recomp's ended at clock 10412)
		Check(Ended >= Runs / 2 && ByTable == Ended && Other == 0,
			FString::Printf(TEXT("table: CPU vs CPU TABLE matches end only with a man through a table (result 2): %d / %d ended, %d by a table, %d other results (ticks %s)"),
				Ended, Runs, ByTable, Other, *Lines));
	}
