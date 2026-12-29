// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// Backstage exit tests (included inside the SD2CombatTest commandlet's test class; RE/arena_findings.md 11.5, SD2Backstage.h).
// Ground truth: the debug recomp on the raw disc, attract demo poked into every stage with C0 (RE/tools/exit_capture/
// cap_exit.py triggers: the trigger objects FUN_800341D0 built, read back; RE/work/backstage/C/triggers_*.json), and a stage
// change (cap_exit.py change: RE/work/backstage/C/change_s0).

	/** FUN_800341D0 (every stage's triggers and arrival spots, the LOBBY's home-arena exit, the 1ST BASEMENT / LOCKER ROOM
	 *  conditions), FUN_80031C64 / FUN_80031E10 (who counts, arming after 60 / 150 frames, the push, the pin cancel, the
	 *  arrows every 25 frames) */
	void TestBackstageExits()
	{
		const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
		if (!Catalog)
		{
			Check(false, TEXT("exits: there is no arena catalog"));
			return;
		}
		const FSD2ExitRules& Rules = Catalog->ExitRules;

		// ---- the ramp of the two arenas that have one lies above the floor (its foot 100): there everybody is shown on top of it, at the
		// exit and when he comes down from the end of the aisle
		{
			TArray<FString> Up;
			for (int32 s = 0; s < Catalog->Arenas.Num(); ++s)
			{
				const FSD2Arena Area = Catalog->LoadArena(s)->MakeArena(FSD2MatchRules());
				for (const FIntPoint P : { FIntPoint(0, 0), FIntPoint(-1000, 6900), FIntPoint(-1000, 7100), FIntPoint(1000, 8500), FIntPoint(1600, 8000), FIntPoint(0, 10500) })
				{
					if (const int32 H = FMath::RoundToInt(Area.ShownAbove(P.X, P.Y)))
					{
						Up.Add(FString::Printf(TEXT("%d (%d, %d) %d"), s, P.X, P.Y, H));
					}
				}
			}
			const FString All = FString::Join(Up, TEXT(", "));
			Check(All == TEXT("0 (-1000, 7100) 100, 0 (1000, 8500) 100, 0 (0, 10500) 497, 1 (-1000, 7100) 100, 1 (1000, 8500) 100, 1 (0, 10500) 497"),
				FString::Printf(TEXT("exits: shown on top of the ramp: %s"), *All));
		}

		// ---- the triggers of every stage as the recomp built them (x, z, side, dest, arrival x, z), home arena 0 unless noted
		{
			struct FT { int32 Stage, Home, X, Z, Side, Dest, AX, AZ; };
			static const FT Expect[] = {
				{ 0, 0, 0, 8500, 2, 3, 0, -4300 },
				{ 1, 1, 0, 8500, 2, 4, 0, -4300 },
				{ 2, 2, -6500, 6500, 2, 5, 0, 4300 }, { 2, 2, 6500, 6500, 2, 5, 0, 4300 },
				{ 3, 0, 0, 3700, 2, 5, 0, 4300 }, { 3, 0, 0, -5500, 0, 0, 0, 7300 },
				{ 4, 1, 0, 3700, 2, 5, 0, 4300 }, { 4, 1, 0, -5500, 0, 1, 0, 7300 },
				{ 5, 0, 0, 5500, 2, 3, 0, 2500 }, { 5, 0, 0, -5500, 0, 9, 0, 3800 }, { 5, 0, -5500, 2100, 1, 6, 4300, 1000 },
				{ 5, 0, -5500, -4500, 1, 7, -7000, -2500 }, { 5, 0, 8500, -1500, 3, 8, -2500, 0 },
				{ 5, 1, 0, 5500, 2, 4, 0, 2500 },
				{ 5, 2, 0, 5500, 2, 2, 0, 5300 },
				{ 6, 0, -3800, 2000, 2, 11, 0, -2800 }, { 6, 0, -800, 2000, 2, 12, 0, -2300 }, { 6, 0, 2300, 2000, 2, 13, 0, -2300 },
				{ 6, 0, 5800, 1000, 3, 5, -4000, 2100 },
				{ 7, 0, -8500, -2500, 1, 5, -4000, -4500 }, { 7, 0, -2500, 4000, 2, 15, 3500, -4100 },
				{ 8, 0, -4000, 0, 1, 5, 7000, -1500 },
				{ 9, 0, 0, 5000, 2, 5, 0, -4300 }, { 9, 0, -8000, 4000, 1, 15, -2000, 3300 }, { 9, 0, 6500, -500, 3, 10, -2700, 3200 },
				{ 10, 0, -4200, 3200, 1, 9, 5000, -500 },
				{ 11, 0, 0, -4000, 0, 6, -3800, 800 },
				{ 12, 0, 0, -3500, 0, 6, -800, 800 },
				{ 13, 0, 0, -3500, 0, 6, 2300, 800 },
				{ 14, 0, -3200, -1700, 1, 13, 3500, -1700 },
				{ 15, 0, 3500, -5300, 0, 7, -2500, 2800 }, { 15, 0, -2000, 4500, 2, 9, -6500, 4000 },
				{ 16, 0, 3000, 2500, 2, 18, 2000, -1800 },
				{ 17, 0, 0, -3800, 0, 7, 3100, 7300 },
				{ 18, 0, -3200, 1500, 1, 7, 6700, -2500 }, { 18, 0, 2000, -3000, 0, 16, 3000, 1300 } };
			FString Bad;
			int32 Seen[19][3] = {};
			for (const FT& E : Expect)
			{
				const TArray<FSD2ExitTrigger> T = SD2Backstage::BuildTriggers(*Catalog, E.Stage, E.Home, false, false);
				const int32 k = Seen[E.Stage][E.Home]++;
				const FSD2ExitTrigger* G = T.IsValidIndex(k) ? &T[k] : nullptr;
				if (!G || G->X != E.X || G->Z != E.Z || G->Side != E.Side || G->Dest != E.Dest || G->Arrive.X != E.AX || G->Arrive.Z != E.AZ || G->Arrive.Y != 0)
				{
					Bad += FString::Printf(TEXT(" [stage %d home %d #%d: %s]"), E.Stage, E.Home, k,
						G ? *FString::Printf(TEXT("(%d, %d) side %d -> %d arrive (%d, %d)"), G->X, G->Z, G->Side, G->Dest, G->Arrive.X, G->Arrive.Z) : TEXT("missing"));
				}
			}
			for (int32 s = 0; s < 19; ++s)
			{
				for (int32 h = 0; h < 3; ++h)
				{
					if (Seen[s][h] && !(s == 5 && h > 0) && SD2Backstage::BuildTriggers(*Catalog, s, h, false, false).Num() != Seen[s][h])
					{
						Bad += FString::Printf(TEXT(" [stage %d home %d: %d triggers]"), s, h, SD2Backstage::BuildTriggers(*Catalog, s, h, false, false).Num());
					}
				}
			}
			Check(Bad.IsEmpty(), FString::Printf(TEXT("exits: every stage's triggers / arrivals like the recomp (fresh save, no wall broken)%s"), *Bad));

			// the conditions: 1ST BASEMENT with the unlock bit (+ RESTAURANT 2 first) and its wall broken (+ BOILER ROOM last),
			// LOCKER ROOM's SHOWER ROOM exit after its wall breaks
			const TArray<FSD2ExitTrigger> B7 = SD2Backstage::BuildTriggers(*Catalog, 7, 0, true, true);
			const TArray<FSD2ExitTrigger> B13 = SD2Backstage::BuildTriggers(*Catalog, 13, 0, false, true);
			const TArray<FSD2ExitTrigger> B7b = SD2Backstage::BuildTriggers(*Catalog, 7, 0, false, true);
			Check(B7.Num() == 4 && B7[0].Dest == 18 && B7[0].Arrive == FIntVector(-1700, 0, 1500) && B7[3].Dest == 17 && B7[3].Arrive == FIntVector(0, 0, -2600)
				&& B7b.Num() == 3 && B7b[0].Dest == 5 && B7b[2].Dest == 17
				&& B13.Num() == 2 && B13[1].Dest == 14 && B13[1].Arrive == FIntVector(-1700, 0, -1700),
				FString::Printf(TEXT("exits: unlock bit / broken walls add the 1ST BASEMENT's RESTAURANT 2 / BOILER ROOM and the LOCKER ROOM's SHOWER ROOM exits (%d, %d, %d)"),
					B7.Num(), B7b.Num(), B13.Num()));
		}

		// ---- the trigger: counting, arming, the push, the pin cancel, the arrows
		{
			FMatch M;
			M.Setup(-1200, 1200);
			FSD2ExitTrigger T;
			T.X = 0; T.Z = 8500; T.Side = 2; T.Dest = 3; T.Arrive = FIntVector(0, 0, -4300);
			auto Put = [&](FSD2Fighter& F, int32 X, int32 Z, int32 Loc)
			{
				Stage(F, X, Z, 0x800);
				F.Location = (uint8)Loc;
				F.StickDir = -1;
				F.WallId = 0;
			};
			const TArray<const FSD2Fighter*> Slots = { &M.A, &M.B, nullptr, nullptr };
			// both there (A5 1): armed at the 61st frame; red arrows (kind 1) at frames 0, 25, 50
			Put(M.A, -300, 8000, 1);
			Put(M.B, 300, 7100, 1);
			int32 Armed = -1, Fired = -1;
			TArray<int32> Arrows;
			for (int32 f = 0; f < 200 && Fired < 0; ++f)
			{
				if (f == 100)
				{
					M.A.StickDir = 4;                                    // Up = +z: toward side 2
					M.A.WallId = 1;                             // walking into the stay-inside line z 8500
				}
				const FSD2ExitArrowLook* A = nullptr;
				const bool bFire = T.Tick(Slots, false, Rules, A);
				if (A) Arrows.Add(f * 10 + (A == &Rules.Closed ? 1 : 0));
				if (T.bArmed && Armed < 0) Armed = f;
				if (bFire) Fired = f;
			}
			Check(Armed == 60 && Fired == 100 && Arrows.Num() == 5 && Arrows[0] == 1 && Arrows[1] == 251 && Arrows[2] == 501 && Arrows[3] == 610
				&& Arrows[4] == 860,
				FString::Printf(TEXT("exit trigger: two men there arm it at frame 60 (port %d), the push toward the exit fires it (frame 100: %d), arrows %s"),
					Armed, Fired, *FString::JoinBy(Arrows, TEXT(","), [](int32 V) { return FString::FromInt(V); })));

			// one man there: 150 frames; A5 0 (in the ring) and men outside +-1500 do not count; stick d 5 counts for side 2,
			// d 1 never; the wall result is needed; a pin count disarms
			FSD2ExitTrigger T2;
			T2.X = 0; T2.Z = 8500; T2.Side = 2; T2.Dest = 3;
			Put(M.A, 0, 7300, 2);
			Put(M.B, 0, 6900, 1);                                      // 1600 away: not there
			int32 Armed2 = -1;
			for (int32 f = 0; f < 200 && Armed2 < 0; ++f)
			{
				const FSD2ExitArrowLook* A = nullptr;
				T2.Tick(Slots, false, Rules, A);
				if (T2.bArmed) Armed2 = f;
			}
			Put(M.B, 0, 8000, 0);
			const int32 RIn = T2.Scan(Slots, Rules.Reach);
			M.A.StickDir = 5; M.A.WallId = 1;
			const int32 R5 = T2.Scan(Slots, Rules.Reach);
			M.A.StickDir = 4; M.A.WallId = 0;
			const int32 RNoWall = T2.Scan(Slots, Rules.Reach);
			FSD2ExitTrigger T1 = T2; T1.Side = 0;
			M.A.StickDir = 1; M.A.WallId = 1;
			const int32 RD1 = T1.Scan(Slots, Rules.Reach);
			M.A.StickDir = 0;
			const int32 RD0 = T1.Scan(Slots, Rules.Reach);
			const FSD2ExitArrowLook* A = nullptr;
			const bool bPinFire = T2.Tick(Slots, true, Rules, A);
			Check(Armed2 == 150 && RIn == 1 && R5 == 0x11 && RNoWall == 1 && RD1 == 1 && RD0 == 0x11 && !bPinFire && !T2.bArmed,
				FString::Printf(TEXT("exit trigger: one man arms it at frame 150 (%d); A5 0 / 1600 away not counted (%x); stick 5 + wall (%x), no wall (%x), d 1 (%x) / d 0 (%x) on side 0; a pin count disarms (%d)"),
					Armed2, RIn, R5, RNoWall, RD1, RD0, T2.bArmed ? 1 : 0));

			// a whipped man crashing into it (0x298 frame 1) facing the side +-0x2FF
			Put(M.A, 0, 8200, 2);
			M.A.PlayMotion(0x298);
			M.A.Runner.Frame = 1;
			M.A.Loco.Facing = 0x800 + 0x2FF;
			const int32 RC = T.Scan(Slots, Rules.Reach);
			M.A.Loco.Facing = 0x800 + 0x300;
			const int32 RC2 = T.Scan(Slots, Rules.Reach);
			Check((RC & 0x10) && !(RC2 & 0x10), FString::Printf(TEXT("exit trigger: 0x298 frame 1 facing the exit +-0x2FF pushes (%x), 0x300 off does not (%x)"), RC, RC2));
		}
	}
