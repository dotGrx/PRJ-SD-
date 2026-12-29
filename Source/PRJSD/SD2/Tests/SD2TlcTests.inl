// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// TLC items and the CPU vs CPU LADDER / TLC matches (included inside the SD2CombatTest commandlet's test class;
// RE/ladder_tlc_findings.md, ground truth RE/dumps/ladder).

	/** TLC's tables (0x0C) and chair (0x0B) */
	void TestTlcItems(bool bLog)
	{
		FMatch M;
		M.BFile = TEXT("TheUndertaker");
		static FSD2MatchRules TlcRules;
		TlcRules.bTlc = true;
		TlcRules.Falls = ESD2FallRule::InTheRing;
		FSD2Rng Rng;
		FSD2AnnounceTable Table(0x0C);
		FSD2Weapon Chair(0x0B);
		auto Reset = [&](int32 Seed = 0)
		{
			M.Setup(-1200, 1200, 3072, 1024, Seed);
			M.RefRules = &TlcRules;
			for (FSD2Fighter* F : { &M.A, &M.B })
			{
				F->Rules = &TlcRules;
				F->Everyone = { &M.A, &M.B };
				F->SharedRng = &Rng;
			}
			Rng.Index = (uint8)(40 + Seed * 7);
			Table = FSD2AnnounceTable(0x0C);
			Chair = FSD2Weapon(0x0B);
			Table.Slot = 0;
			Chair.Slot = 1;
			Table.Rng = &Rng;
			Chair.Rng = &Rng;
			M.Props.Insert(&Table, 0);
			M.Props.Insert(&Chair, 1);
		};
		auto Put = [](FSD2Prop& P, int32 X, int32 Z, int32 F) { PutThing(P, X, Z, F); };
		auto Far = [&](FSD2Fighter& F) { Stage(F, 6000, -6000, 0); };

		// ---- the table: R1 picks it up (0xE1 -> 0x5E4 v5 -> 0x5DE v5, held upright), R1 drops it (0x5EC -> 0x5DC)
		// (recomp exp_table_a)
		{
			Reset();
			Far(M.B);
			Put(Chair, 6000, 6000, 0);
			Put(Table, 0, 1000, 0);
			Stage(M.A, 0, 0, 0x800);
			M.Step();
			M.Press(SD2Pad::R1);
			const int32 Got = M.RunUntil([&] { return M.A.Runner.Id == 0x5DE; }, 60);
			Check(Got >= 0 && M.A.Carried() == &Table && M.A.Runner.Var == 5 && Table.Carrier == &M.A,
				FString::Printf(TEXT("tlc: R1 at the table -> carried 0x5DE var %d after %d frames"), M.A.Runner.Var, Got));
			M.Press(SD2Pad::R1);
			const int32 Down = M.RunUntil([&] { return Table.Runner.Id == 0x5DC; }, 60);
			Check(Down >= 0 && !Table.Carrier && Table.IsPickable() && M.A.Carried() == nullptr,
				FString::Printf(TEXT("tlc: R1 carrying the table drops it (no set-up for tables): resting after %d frames"), Down));
		}

		// ---- a run into the resting table: 0x629 -> 0x628 standing on it (recomp exp_tablerun_a: y -2200 in the ring)
		{
			Reset();
			Far(M.B);
			Put(Chair, 6000, 6000, 0);
			Put(Table, 0, 1300, 0);
			Stage(M.A, 0, -1200, 0x800);
			M.Step();
			M.Press(SD2Pad::Triangle, SD2Pad::Up);
			const int32 On = M.RunUntil([&] { return M.A.Runner.Id == 0x628; }, 120);
			Check(On >= 0 && M.A.AnchorY == -2200 && Table.bOccupied && Table.Occupant == &M.A,
				FString::Printf(TEXT("tlc: run into the table -> 0x629 -> 0x628 after %d frames, anchor y %d (recomp -2200): %s"), On, M.A.AnchorY, *M.A.DebugString()));
		}

		// ---- knocked onto it: 0x623 -> 0x622 lying on it; a grapple at him there: 0x62C var 5 (it breaks: record 1, still
		// solid) or var 95 (it holds) on a COIN outside the TABLE match
		{
			int32 Breaks = 0, Holds = 0, OnIt = 0;
			for (int32 Seed = 0; Seed < 8; ++Seed)
			{
				Reset(Seed);
				Put(Chair, 6000, 6000, 0);
				Put(Table, 0, 1600, 0);
				Stage(M.A, 2500, 2500, 0);
				Stage(M.B, 0, 200, 0x800, 0x172);                    // a back-hit reaction with the table ahead of him
				M.Step();
				const int32 Lie = M.RunUntil([&] { return M.B.Runner.Id == 0x622; }, 60);
				OnIt += Lie >= 0;
				if (Lie < 0)
				{
					if (bLog) Info(FString::Printf(TEXT("  table seed %d: not on it: %s"), Seed, *M.B.DebugString()));
					continue;
				}
				M.B.Stun = 300;
				Stage(M.A, 0, 300, 0x800);
				M.Step();
				M.Press(SD2Pad::Circle);
				const int32 Spot = M.RunUntil([&] { return M.A.Runner.Id == 0x62C; }, 30);
				if (Spot < 0)
				{
					if (bLog) Info(FString::Printf(TEXT("  table seed %d: no spot: A %s B %s"), Seed, *M.A.DebugString(), *M.B.DebugString()));
					continue;
				}
				const int32 V = M.A.Runner.Var;
				M.RunUntil([&] { return M.A.Runner.Id != 0x62C; }, 800);
				for (int32 t = 0; t < 4; ++t) M.Step();
				if (V == 5) Breaks += Table.Record == 1 && Collides(Table);
				if (V == 95) Holds += Table.Record == 0;
				if (bLog) Info(FString::Printf(TEXT("  table seed %d: 0x62C var %d -> record %d collides %d"), Seed, V, Table.Record, Collides(Table) ? 1 : 0));
			}
			Check(OnIt >= 6 && Breaks > 0 && Holds > 0,
				FString::Printf(TEXT("tlc: knocked onto the table %d / 8; the table spot 0x62C breaks it %d times (record 1, still solid), holds %d times (var 95)"), OnIt, Breaks, Holds));
		}

		// ---- the chair: picked up, swung (0x5E8 var 3) into him (an item hit)
		{
			Reset();
			Put(Table, 6000, 6000, 0);
			Put(Chair, 0, 700, 0);
			Stage(M.A, 0, 0, 0x800);
			Stage(M.B, 0, 1300, 0);
			M.Step();
			M.Press(SD2Pad::R1);
			M.RunUntil([&] { return M.A.Runner.Id == 0x5DE; }, 60);
			const int32 Var = M.A.Runner.Var;
			M.A.Loco.Facing = 0x800;
			M.Press(SD2Pad::Cross);
			const int32 Hits0 = M.A.HitsLanded;
			M.RunUntil([&] { return M.A.HitsLanded > Hits0; }, 40);
			Check(M.A.Carried() == &Chair && Var == 3 && M.A.HitsLanded > Hits0,
				FString::Printf(TEXT("tlc: the chair carried (var %d, class 3) and swung into him: hits %d"), Var, M.A.HitsLanded - Hits0));
		}
	}

	/** CPU vs CPU LADDER / TLC matches (The Rock vs The Undertaker, difficulty 2) */
	void TestLadderCpuMatches(bool bLog)
	{
		static const TCHAR* Names[3] = { TEXT("LADDER"), TEXT("TLC TITLE"), TEXT("TLC SINGLE") };
		for (int32 Mode = 0; Mode < 3; ++Mode)
		{
			// 0 LADDER (C7), 1 TLC TITLE (C7 + CD), 2 TLC SINGLE (CD: falls in the ring, KO)
			FMatch M;
			M.BFile = TEXT("TheUndertaker");
			FSD2MatchRules R;
			R.bLadder = Mode != 2;
			R.bTlc = Mode != 0;
			R.Falls = Mode == 2 ? ESD2FallRule::InTheRing : ESD2FallRule::None;
			R.bKnockOuts = Mode == 2;
			R.bRopeBreaks = false;
			R.bRingOutCount = false;
			R.bSubmissions = false;
			M.Setup(-1200, 1200);
			M.RefRules = &R;
			FSD2AiShared Sh;
			Sh.Referee = &M.Ref;
			Sh.Setup = FSD2AiMatchSetup::FromRules(R, 2);
			Sh.Rng.Index = 34;
			for (FSD2Fighter* F : { &M.A, &M.B })
			{
				F->Rules = &R;
				F->Everyone = { &M.A, &M.B };
				F->SharedRng = &Sh.Rng;
			}
			// the title over the ring (FUN_80034454), the items as FUN_80017278 / FUN_800172A4 make them (slots 0..3), the stage's props
			FSD2Prize Prize;
			if (R.bLadder)
			{
				Prize.Rng = &Sh.Rng;
				Prize.Init();
				Prize.HitThisFrame = [&M] { return M.A.bPadShakes || M.B.bPadShakes; };
				M.Title = &Prize;                                    // (its decision is seen by the next frame's referee)
			}
			FSD2Ladder Ladder;
			FSD2AnnounceTable T1(0x0C), T2(0x0C);
			FSD2Weapon Chair(0x0B);
			TArray<FSD2Prop*> Items;
			if (R.bLadder)
			{
				int32 SA, CA, SB, CB;
				SD2::SinCos((Sh.Rng.Next() & 0xFF) << 4, SA, CA);
				SD2::SinCos((Sh.Rng.Next() & 0xFF) << 4, SB, CB);
				Ladder.Place(SA, CB, 0);
				Items.Add(&Ladder);
			}
			if (R.bTlc)
			{
				FSD2Prop* Slots[4] = { &Ladder, &T1, &T2, &Chair };
				for (int32 S = R.bLadder ? 1 : 0; S < 4; ++S)
				{
					const int32 X = Sh.Rng.Coin() ? 3500 : -3500;
					const int32 Z = Sh.Rng.Coin() ? 1000 : -1000;
					Slots[S]->Make(Slots[S]->Type, FVector(X, 0, Z), 0);
					Slots[S]->Location = 1;
					Items.Add(Slots[S]);
				}
			}
			for (int32 i = 0; i < Items.Num(); ++i)
			{
				Items[i]->Slot = i;
				Items[i]->Rng = &Sh.Rng;
				Items[i]->Entered = 0;                               // (they were there before the men)
			}
			M.Props.Insert(Items, 0);
			FSD2CpuController CA, CB;
			CA.Init(M.A, nullptr, 2);
			CB.Init(M.B, nullptr, 2);
			CA.SetShared(&Sh);
			CB.SetShared(&Sh);
			TMap<int32, int32> Ev;
			uint16 PrevA = 0, PrevB = 0;
			int32 LastM[2] = { -1, -1 }, LastI = -1, LastAct[2] = { 0, 0 }, LastOvr[2] = { 0, 0 };
			int32 Tick = 0, FirstClimb = -1, FirstSetUp = -1;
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
					if (Id != LastM[w] && InSet(Id, { 0x5E4, 0x648, 0x641, 0x642, 0x643, 0x645, 0x65F, 0x662, 0x294, 0x622, 0x628, 0x62C, 0x62E, 0x62F, 0x626, 0x5E8 }))
					{
						++Ev.FindOrAdd(Id);
						if (Id == 0x641 && FirstClimb < 0) FirstClimb = Tick;
						if (Id == 0x648 && FirstSetUp < 0) FirstSetUp = Tick;
						if (bLog) Info(FString::Printf(TEXT("  %s tick %5d W%d %x/%d at (%d, %d) | ladder %x rec %d at (%d, %d)"), Names[Mode], Tick, w, Id, F[w]->Runner.Var,
							F[w]->Loco.X, F[w]->Loco.Z, Ladder.Runner.Id, Ladder.Record, Ladder.X, Ladder.Z));
					}
					LastM[w] = Id;
					const FSD2CpuController* C = w == 0 ? &CA : &CB;
					const int32 Act = C->GetActionId(), Ovr = C->GetOverrideId();
					if (Act != LastAct[w] && Act) ++Ev.FindOrAdd(0x20000 | Act);
					if (Ovr != LastOvr[w] && Ovr) ++Ev.FindOrAdd(0x30000 | Ovr);
					LastAct[w] = Act;
					LastOvr[w] = Ovr;
					if (bLog && Mode == 0 && F[w]->Carried() == &Ladder && Tick % 15 == 0 && Tick < 3000)
					{
						Info(FString::Printf(TEXT("  carry W%d tick %d: %x/%d f%d loc %d at (%d, %d) fac %x | act %x ovr %x pad %04x"), w, Tick, F[w]->Runner.Id, F[w]->Runner.Var,
							F[w]->Runner.Frame, F[w]->Location, F[w]->Loco.X, F[w]->Loco.Z, F[w]->Loco.Facing, Act, Ovr, C->GetPad()));
					}
				}
				if (Ladder.Runner.Id != LastI && (Ladder.Runner.Id == 0x647 || Ladder.Runner.Id == 0x5DD))
				{
					++Ev.FindOrAdd(0x10000 | Ladder.Runner.Id);
				}
				LastI = Ladder.Runner.Id;
			}
			FString Hist;
			Ev.KeySort([](int32 L, int32 Rr) { return L < Rr; });
			for (const auto& KV : Ev) Hist += FString::Printf(TEXT("%x:%d "), KV.Key, KV.Value);
			Info(FString::Printf(TEXT("ladder CPU %s: %d ticks, result %d winner %d, first set-up %d, first climb %d | %s"), Names[Mode], Tick, (int32)M.Ref.Result,
				M.Ref.Winner, FirstSetUp, FirstClimb, *Hist));
			if (Mode == 0)
			{
				Check(M.Ref.Result == ESD2MatchResult::Prize && Ev.FindRef(0x648) > 0 && Ev.FindRef(0x641) > 0 && Ev.FindRef(0x642) > 0,
					FString::Printf(TEXT("ladder: CPU vs CPU LADDER ends with the prize grabbed (result %d after %d ticks; recomp 6110 / 8126 with set-ups, climbs, grabs)"), (int32)M.Ref.Result, Tick));
			}
			else if (Mode == 1)
			{
				Check(M.Ref.Result == ESD2MatchResult::Prize && Ev.FindRef(0x648) > 0 && Ev.FindRef(0x5E4) > 2,
					FString::Printf(TEXT("ladder: CPU vs CPU TLC TITLE ends with the prize (result %d after %d ticks; recomp 16414, tables / chair carried and swung)"), (int32)M.Ref.Result, Tick));
			}
			else
			{
				// (no C7: no ladder actions / no prize; a CPU that drops the carried ladder with R1 still sets it up - FUN_80041E10's
				// R1 makes 0x648 for type 0x35 whatever the rules - so a set-up by chance is not a failure; the C7 climbs are)
				Check(M.Ref.Result != ESD2MatchResult::None && M.Ref.Result != ESD2MatchResult::Prize && Ev.FindRef(0x20000 | 0x3A) == 0,
					FString::Printf(TEXT("ladder: CPU vs CPU TLC SINGLE ends by a fall / KO (result %d after %d ticks; recomp KO at 7536), no C7 ladder action (0x3A x%d; set-ups by R1 %d)"),
						(int32)M.Ref.Result, Tick, Ev.FindRef(0x20000 | 0x3A), Ev.FindRef(0x648)));
			}
		}
	}
