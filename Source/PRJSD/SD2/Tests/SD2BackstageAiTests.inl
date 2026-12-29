// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// Backstage AI navigation tests (included inside the SD2CombatTest commandlet's test class; RE/arena_findings.md 11.6).
// Ground truth: the debug recomp on the raw disc, attract demo (COM vs COM) poked into stages 3 / 7 / 0xF, the wrestlers
// placed in different regions, the game's own FUN_8005383C results read back from its Approach action objects
// (RE/tools/ai_capture/navcap.py + navcheck.py, RE/work/backstage/D/nav_s*).

	/** FUN_80053618 (PathClear) / FUN_8005383C (NavLookup): the region functions FUN_80053934 / FUN_800539FC / FUN_80053A78
	 *  at their borders, the region tables against every (region pair, result) the recomp produced, the ring stages
	 *  unchanged (-1, their own PathClear), and the Approach (5) / RunToTarget (0xA) switches the result drives */
	void TestBackstageAiNav()
	{
		FSD2Fighter Holder;
		const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
		auto Make = [&](FSD2CpuController& C, FSD2AiShared& Sh, int32 Stage, int32 SZ, int32 SX, int32 TZ, int32 TX)
		{
			C.Init(Holder, SD2CpuProfile(22), 2);
			Sh.Setup.Arena = Catalog ? Catalog->FindArena(Stage) : nullptr;
			C.SetShared(&Sh);
			RingPose(C, SX, SZ, 0, TX, TZ, 0, 2, 0, 0);
			FSD2AiPerception& P = C.P;
			P.Loc[0] = P.Loc[3] = 2;                                 // backstage floor (W+0xA5 = 2)
			P.Body[0].Loc = 2;
			P.Out[0] = P.Out[1] = 1;
		};

		// ---- region borders (s16 compares of pos record +6 z / +8 x, slti / sltiu as in the disassembly)
		{
			struct FB { int32 Stage, Z, X, Region; };
			static const FB Borders[] = {
				{ 3, -2800, -1201, 0 }, { 3, -2800, -1200, 1 }, { 3, -2800, 1200, 1 }, { 3, -2800, 1201, 2 }, { 3, 4000, 0, 1 },
				{ 3, -2801, -3001, 4 }, { 3, -2801, -3000, 5 }, { 3, -5499, -1201, 5 }, { 3, -5499, -1200, 3 }, { 3, -4000, 1200, 3 },
				{ 3, -4000, 1201, 8 }, { 3, -4000, 3000, 8 }, { 3, -4000, 3001, 9 },
				{ 4, -5500, -3001, 6 }, { 4, -5500, -3000, 7 }, { 4, -9000, -1201, 7 }, { 4, -9000, -1200, 10 }, { 4, -9000, 3000, 10 },
				{ 4, -9000, 3001, 11 },
				{ 7, -500, -3601, 0 }, { 7, -500, -3600, 1 }, { 7, -500, 499, 1 }, { 7, -500, 500, 2 }, { 7, -500, 4000, 2 },
				{ 7, -500, 4001, 3 }, { 7, -499, 499, 4 }, { 7, 4000, 500, 5 }, { 7, 4001, -9000, 6 },
				{ 15, -2000, 1000, 0 }, { 15, -1999, 1000, 2 }, { 15, -9000, 1001, 1 }, { 15, 9000, -9000, 2 },
				{ 0, 0, 0, -1 }, { 5, 0, 0, -1 }, { 16, 0, 0, -1 } };
			FString Bad;
			for (const FB& B : Borders)
			{
				const USD2ArenaData* Arena = Catalog ? Catalog->FindArena(B.Stage) : nullptr;
				const int32 R = Arena ? Arena->RegionOf(B.X, B.Z) : -2;
				if (R != B.Region)
				{
					Bad += FString::Printf(TEXT(" [stage %d z %d x %d: %d, want %d]"), B.Stage, B.Z, B.X, R, B.Region);
				}
			}
			Check(Bad.IsEmpty(), FString::Printf(TEXT("AI nav: region borders FUN_80053934 / FUN_800539FC / FUN_80053A78%s"), *Bad));
		}

		// ---- the recomp's own results (Approach +0x18) for every region pair it produced
		{
			struct FCase { int32 Stage, SZ, SX, TZ, TX, Table, Stored; };
			static const FCase Cases[] = {
#include "SD2/Tests/SD2BackstageAiNavCases.inl"
			};
			int32 Ok = 0;
			FString Bad;
			for (const FCase& K : Cases)
			{
				FSD2AiShared Sh;
				FSD2CpuController C;
				Make(C, Sh, K.Stage, K.SZ, K.SX, K.TZ, K.TX);
				const int32 N = C.NavLookup();
				const bool bClear = C.PathClear(C.P.Pos[1]);
				// FUN_8005AFDC's +0x18 = the table entry, or (entry -1) the 8-way direction of AI+0xA8, the angle the previous
				// handler measured (W+0x320): only the table path is compared there
				const int32 Stored = N == -1 ? K.Stored : N;
				if (N == K.Table && bClear == (K.Table == -1) && Stored == K.Stored)
				{
					++Ok;
				}
				else
				{
					Bad += FString::Printf(TEXT(" [stage %d (%d, %d) -> (%d, %d): nav %d clear %d stored %d, recomp %d / %d]"), K.Stage, K.SX, K.SZ,
						K.TX, K.TZ, N, bClear, Stored, K.Table, K.Stored);
				}
			}
			Check(Ok == UE_ARRAY_COUNT(Cases) && Ok > 0, FString::Printf(TEXT("AI nav: %d / %d region-pair results like the recomp (stages 3 / 7 / 0xF)%s"),
				Ok, (int32)UE_ARRAY_COUNT(Cases), *Bad));
		}

		// ---- the ring stages and the other backstage stages: no table (-1), PathClear = the ring-stage test
		{
			FString Bad;
			for (int32 Stage : { 0, 1, 2, 5, 6, 8, 18 })
			{
				FSD2AiShared Sh;
				FSD2CpuController C;
				Make(C, Sh, Stage, 0, -3000, -7000, 2000);
				if (C.NavLookup() != -1)
				{
					Bad += FString::Printf(TEXT(" [stage %d nav %d]"), Stage, C.NavLookup());
				}
			}
			FSD2AiShared Sh;
			FSD2CpuController C;
			Make(C, Sh, 0, 0, -4000, 0, 4000);                       // floor, -x side to the +x side: the ring is in the way
			const bool bBlocked = !C.PathClear(C.P.Pos[1]);
			Make(C, Sh, 0, 7000, -4000, 7000, 4000);                 // both beyond z 0xED9 at the aisle end: clear
			const bool bClear = C.PathClear(C.P.Pos[1]);
			Check(Bad.IsEmpty() && bBlocked && bClear, FString::Printf(TEXT("AI nav: no table on the other stages, ring-stage PathClear kept (blocked %d, clear %d)%s"),
				bBlocked, bClear, *Bad));
		}

		// ---- what the result drives: Approach (5, FUN_8005AFDC) -> RunToTarget (0xA) on a run entry (>= 10); RunToTarget
		//      (FUN_8005B4D4) -> Approach on a walk entry (0..9), runs on toward direction - 10 otherwise
		{
			FSD2AiShared Sh;
			FSD2CpuController C;
			Make(C, Sh, 3, -1000, -3000, -4000, -2000);              // region 0 -> region 5: table 10 (run, pad direction 0)
			TUniquePtr<FSD2AiAction> A = FSD2AiActionRegistry::Get().MakeAction(C, 5);
			const int32 R5 = A ? A->Update() : -99;
			const int32 D5 = A ? A->Dir : -99;
			FSD2AiShared Sh2;
			FSD2CpuController C2;
			Make(C2, Sh2, 3, -4000, 0, -1000, -3000);                // region 3 -> region 0: table 4 (walk)
			TUniquePtr<FSD2AiAction> B = FSD2AiActionRegistry::Get().MakeAction(C2, 0xA);
			const int32 RA = B ? B->Update() : -99;
			FSD2AiShared Sh3;
			FSD2CpuController C3;
			Make(C3, Sh3, 3, -1000, -3000, -4000, -2000);            // region 0 -> region 5 again: keeps running
			TUniquePtr<FSD2AiAction> B3 = FSD2AiActionRegistry::Get().MakeAction(C3, 0xA);
			const int32 RA3 = B3 ? B3->Update() : -99;
			Check(R5 == 0xA && D5 == 10 && RA == 5 && RA3 != 5 && RA3 != 0xE,
				FString::Printf(TEXT("AI nav: Approach on a run entry -> 0xA (%x, dir %d), RunToTarget on a walk entry -> 5 (%x), on a run entry runs on (%x)"),
					R5, D5, RA, RA3));
		}
	}
