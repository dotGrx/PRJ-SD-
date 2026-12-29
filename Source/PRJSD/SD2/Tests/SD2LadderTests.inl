// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// LADDER / TLC tests (included inside the SD2CombatTest commandlet's test class; RE/ladder_tlc_findings.md). Ground truth:
// RE/dumps/ladder (the debug recomp on the raw disc: exp_*.json staged experiments, rec_*.jsonl CPU vs CPU matches).

	/** knocked off the ladder: FUN_8004AA4C plays 0x294 var 1 when FUN_8003F818 says the pelvis leans (its -z axis at least
	 *  0x100 down), the fall (FUN_80045C34 + the 0x294 update: the first fall step on the next frame, the root interpolation
	 *  reset every frame, every root key scaling the offset by the body scale) and the landing 0x29B of that variant (var 1
	 *  ends face down: 1 -> 0x15, var 0 face up: 0 -> 0x14). Ground truth RE/dumps/ladder/exp_fall_<a..f>.json (the recomp,
	 *  The Rock on the ladder top, the ladder's id poked off 0x5DD at his 0x640 / 0x642 frame; e / f with the ladder moved away
	 *  at once: the fall with no body push) */
	void TestLadderKnockOffFall(bool bLog)
	{
		FMatch M;
		M.BFile = TEXT("TheUndertaker");
		static FSD2MatchRules LadderRules;
		LadderRules.Falls = ESD2FallRule::None;
		LadderRules.bKnockOuts = false;
		LadderRules.bRopeBreaks = false;
		LadderRules.bRingOutCount = false;
		LadderRules.bSubmissions = false;
		LadderRules.bLadder = true;
		FSD2Rng Rng;
		FSD2Ladder Ladder;
		FSD2MotionLibrary::Get().EnsureLoaded();
		struct FCase
		{
			const TCHAR* Tag;
			int32 LX, LZ, Motion, Frame;
			bool bAway;
			int32 Var, LandTick, LandX, LandZ, LandFacing, Tol;   // the recomp's
			TArray<int32> PelvisY;                                 // the recomp's pelvis height per tick (e / f)
		};
		const TArray<int32> PelE = { -3758, -3760, -3750, -3706, -3640, -3552, -3442, -3310, -3156, -2980, -2782, -2562, -2320, -2056, -1770, -1462 };
		const TArray<int32> PelF = { -4313, -4322, -4308, -4267, -4215, -4127, -4017, -3885, -3731, -3555, -3357, -3137, -2895, -2631, -2345, -2037, -1707, -1355 };
		// (a / b: the port's ladder still stands the frame he falls, the recomp's had taken the poked id already, so its
		// body push starts earlier here: the end spot is not compared; c / d: the push long after the poke)
		const FCase Cases[] = {
			{ TEXT("a"), -1126, 949, 0x640, 20, false, 1, 16, -370, 1242, 1552, -1, {} },
			{ TEXT("b"), -1349, 657, 0x642, 85, false, 1, 16, -546, 858, 1552, -1, {} },
			{ TEXT("c"), -1654, 683, 0x642, 17, false, 0, 18, -1343, 1586, 1654, 25, {} },
			{ TEXT("d"), -1768, 518, 0x642, 57, false, 0, 18, -1613, 1569, 1654, 25, {} },
			{ TEXT("e"), -1884, 366, 0x640, 18, true, 1, 16, -1430, 638, 1552, 2, PelE },
			{ TEXT("f"), -1983, 336, 0x642, 18, true, 0, 18, -1786, 1074, 1654, 2, PelF } };
		for (const FCase& C : Cases)
		{
			M.Setup(-1200, 1200, 3072, 1024, 0);
			M.RefRules = &LadderRules;
			for (FSD2Fighter* F : { &M.A, &M.B })
			{
				F->Rules = &LadderRules;
				F->Everyone = { &M.A, &M.B };
				F->SharedRng = &Rng;
			}
			Ladder = FSD2Ladder();
			Ladder.Rng = &Rng;
			M.Props.Insert(&Ladder, 0);
			PutThing(Ladder, C.LX, C.LZ, 0xE06, 0x5DD);
			Stage(M.B, 6000, -6000, 0);
			Stage(M.A, C.LX, C.LZ, 0x606);
			M.A.SlotProp = &Ladder;
			M.A.PlayMotion(0x640);
			M.A.State = ESD2FighterState::Action;
			M.A.Loco.X = C.LX; M.A.Loco.Z = C.LZ; M.A.AnchorY = -3600;
			for (int32 t = 0; t < 3; ++t) M.Step();
			if (C.Motion == 0x642)
			{
				M.Step(SD2Pad::Circle, SD2Pad::Circle);
			}
			M.RunUntil([&] { return M.A.Runner.Id == C.Motion && M.A.Runner.Frame >= C.Frame; }, 200);
			const int32 Lean = -M.A.BoneR[0].M[5];                      // FUN_8003F818's y
			const FIntVector Start(FMath::RoundToInt(M.A.BoneT[0].X), 0, FMath::RoundToInt(M.A.BoneT[0].Z));
			Ladder.Runner.Id = 0x5DC;                                    // (the recomp's poke)
			if (C.bAway) Ladder.Place(2400, -2400, 0xE06);
			int32 Var = -1, Land = -1, LandX = 0, LandZ = 0, LandFacing = 0, Tick = 0, After = -1, GetUp = -1;
			bool bDrift = true, bPelvis = C.PelvisY.Num() > 0;
			FString PelvisGot;
			for (int32 t = 0; t < 80 && GetUp < 0; ++t)
			{
				M.Step();
				if (t == 2) Ladder.Runner.Id = 0x5DD;
				const FSD2MotionRunner& R = M.A.Runner;
				if (R.Id == 0x294)
				{
					if (Var < 0) Var = R.Var;
					// FUN_80045C34 with no attacker: +z 49 a frame from the next frame on (frame 1: still at the start spot)
					if (C.bAway) bDrift &= M.A.Loco.X == Start.X && M.A.Loco.Z == Start.Z + 49 * Tick;
					if (Tick < C.PelvisY.Num())
					{
						bPelvis &= FMath::Abs(FMath::RoundToInt(M.A.BoneT[0].Y) - C.PelvisY[Tick]) <= 1;
						PelvisGot += FString::Printf(TEXT(" %.0f"), M.A.BoneT[0].Y);
					}
					++Tick;
				}
				else if (R.Id == 0x29B && Land < 0)
				{
					Land = Tick;
					LandX = M.A.Loco.X; LandZ = M.A.Loco.Z; LandFacing = M.A.Loco.Facing;
					Check(R.Var == C.Var, FString::Printf(TEXT("ladder fall %s: lands in 0x29B var %d (recomp %d)"), C.Tag, R.Var, C.Var));
				}
				else if (Land >= 0 && R.Id != 0x29B && After < 0)
				{
					After = R.Id;
				}
				if (After >= 0 && (R.Id == 0x14 || R.Id == 0x15))
				{
					GetUp = R.Id;
				}
				if (bLog) Info(FString::Printf(TEXT("  fall %s t%2d: %s vy %d pelvis y %.0f"), C.Tag, t, *M.A.DebugString(), M.A.TumbleVY, M.A.BoneT[0].Y));
			}
			Check(Var == C.Var, FString::Printf(TEXT("ladder fall %s: knocked off in %x frame %d with the pelvis' lean %d (FUN_8003F818 %s 0x100) -> 0x294 var %d (recomp %d)"),
				C.Tag, C.Motion, C.Frame, Lean, Lean >= 0x100 ? TEXT(">=") : TEXT("<"), Var, C.Var));
			Check(Land == C.LandTick && FMath::Abs(LandFacing - C.LandFacing) <= 4 && (C.Tol < 0 || (FMath::Abs(LandX - C.LandX) <= C.Tol && FMath::Abs(LandZ - C.LandZ) <= C.Tol)),
				FString::Printf(TEXT("ladder fall %s: lands after %d frames (recomp %d) at (%d, %d) facing %d (recomp (%d, %d) %d%s)"), C.Tag, Land, C.LandTick, LandX, LandZ, LandFacing,
					C.LandX, C.LandZ, C.LandFacing, C.Tol < 0 ? TEXT(", spot not compared: the poke's push") : TEXT("")));
			Check(After == (C.Var == 1 ? 1 : 0) && GetUp == (C.Var == 1 ? 0x15 : 0x14),
				FString::Printf(TEXT("ladder fall %s: 0x29B var %d -> %x -> get-up %x (recomp %s)"), C.Tag, C.Var, After, GetUp, C.Var == 1 ? TEXT("1 -> 0x15, face down") : TEXT("0 -> 0x14, face up")));
			if (C.bAway)
			{
				Check(bDrift && bPelvis, FString::Printf(TEXT("ladder fall %s: no push - the anchor +z 49 a frame from (%d, %d), the pelvis height per frame%s (recomp exp_fall_%s exact)"),
					C.Tag, Start.X, Start.Z, *PelvisGot, C.Tag));
			}
		}
	}

	void TestLadderMatch(bool bLog)
	{
		FMatch M;
		M.BFile = TEXT("TheUndertaker");                     // The Rock vs The Undertaker, as the captures
		static FSD2MatchRules LadderRules;
		LadderRules.Falls = ESD2FallRule::None;
		LadderRules.bKnockOuts = false;
		LadderRules.bRopeBreaks = false;
		LadderRules.bRingOutCount = false;
		LadderRules.bSubmissions = false;
		LadderRules.bLadder = true;
		FSD2Rng Rng;
		FSD2Ladder Ladder;
		FSD2Prize Prize;
		auto Near = [](int32 A, int32 B, int32 Tol) { return FMath::Abs(A - B) <= Tol; };
		auto Reset = [&](int32 Seed = 0)
		{
			M.Setup(-1200, 1200, 3072, 1024, Seed);
			M.RefRules = &LadderRules;
			for (FSD2Fighter* F : { &M.A, &M.B })
			{
				F->Rules = &LadderRules;
				F->Everyone = { &M.A, &M.B };
				F->SharedRng = &Rng;
			}
			Rng.Index = (uint8)(17 + Seed * 31);
			Ladder = FSD2Ladder();
			Ladder.Rng = &Rng;
			M.Props.Insert(&Ladder, 0);
		};
		// the ladder lying (0x5DC) or standing (0x5DD) at (x, z) facing f, on the ground of that place
		auto PutLadder = [&](int32 X, int32 Z, int32 F, bool bStanding)
		{
			PutThing(Ladder, X, Z, F, bStanding ? 0x5DD : 0x5DC);
		};
		auto Far = [&](FSD2Fighter& F) { Stage(F, 6000, -6000, 0); };
		FSD2MotionLibrary::Get().EnsureLoaded();

		// ---- the rules: the menu's bytes for LADDER (105 row 33), TLC SINGLE (109 / 0, row 40), TLC TITLE (109 / 1, row 41)
		{
			const FSD2MatchRules L = SD2MenuMatch(TEXT("MT_Ladder")).Rules;
			const FSD2MatchRules S = SD2MenuMatch(TEXT("MT_TLC")).Rules;
			const FSD2MatchRules T = SD2MenuMatch(TEXT("MT_TLC_Title")).Rules;
			Check(SD2SameRules(L, TEXT("0000000000000F0000010000000000000000000100000000000000")),
				FString::Printf(TEXT("ladder: LADDER (105, row 33) -> bytes %s (recomp live: 00 00 00 00 00 00 0F 00 00 01 .. C7 01 ..)"), *SD2RuleBytes(L)));
			Check(SD2SameRules(S, TEXT("0101000000000F0000010000000000000000000000000000000100")),
				FString::Printf(TEXT("ladder: TLC SINGLE (109 / 0, row 40) -> bytes %s (recomp live: 01 01 00 .. 0F 00 00 01 .. CD 01)"), *SD2RuleBytes(S)));
			Check(SD2SameRules(T, TEXT("0000000000000F0000010000000000000000000100000000000100")),
				FString::Printf(TEXT("ladder: TLC TITLE (109 / 1, row 41) -> bytes %s (recomp live: 00 .. 0F 00 00 01 .. C7 01 .. CD 01)"), *SD2RuleBytes(T)));
			const FSD2AiMatchSetup Ai = FSD2AiMatchSetup::FromRules(LadderRules, 2);
			Check(Ai.bLadder && Ai.Falls == ESD2FallRule::None, TEXT("ladder: the AI reads C7 (and no falls) from the rules"));
		}

		// ---- the load spot (FUN_800172A4, C7): the lying ladder pushed out of the apron box; recomp LADDER: x -3600 (z 401 / 82)
		{
			Reset();
			Far(M.A);
			Stage(M.B, 6000, 6000, 0);
			PutLadder(-3289, 401, 0, false);
			for (int32 t = 0; t < 4; ++t) M.Step();
			Check(Ladder.X == -3600 && Ladder.Z == 401 && Ladder.Runner.Id == 0x5DC && Ladder.Record == 0 && Ladder.IsPickable(),
				FString::Printf(TEXT("ladder: a load spot (-3289, 401) -> pushed out to (%d, %d) (recomp -3600, 401: its spheres run along its length, z), pickable %d"),
					Ladder.X, Ladder.Z, Ladder.IsPickable() ? 1 : 0));
		}

		// ---- pick it up (R1: 0xE1 -> 0x5E4 v6 -> 0x5DE v6), set it up (R1: 0x648): it stands 1632 ahead, facing him
		// (recomp exp_setup: carrier (-78, -1253) facing 0x9AB -> the ladder (805, 120) facing 0x1AB, 0x5DD, record 1)
		{
			Reset();
			Far(M.B);
			PutLadder(654, 1352, 0, false);
			Stage(M.A, 0, 400, 0x800);
			M.Step();
			M.Press(SD2Pad::R1);
			const int32 Got = M.RunUntil([&] { return M.A.Runner.Id == 0x5DE; }, 60);
			Check(Got >= 0 && M.A.Carried() == &Ladder && M.A.Runner.Var == 6 && Ladder.Carrier == &M.A,
				FString::Printf(TEXT("ladder: R1 at it -> carried (0x5DE var %d) after %d frames: %s"), M.A.Runner.Var, Got, *M.A.DebugString()));
			// carry it to the capture's spot and facing, then R1
			M.A.Loco.X = -78; M.A.Loco.Z = -1253;
			M.A.Loco.Facing = 0x9AB;   // (R1 is read before the carry walk's turn to him)
			M.Press(SD2Pad::R1);
			Check(M.A.Runner.Id == 0x648 && M.A.Runner.Var == 6, FString::Printf(TEXT("ladder: R1 carrying it -> %x var %d (0x648 var 6)"), M.A.Runner.Id, M.A.Runner.Var));
			const int32 Up = M.RunUntil([&] { return Ladder.Runner.Id == 0x5DD; }, 40);
			Check(Up >= 14 && Up <= 18 && Near(Ladder.X, 805, 3) && Near(Ladder.Z, 120, 3) && Ladder.Facing == 0x1AB && Ladder.Record == 1 && !Ladder.Carrier
				&& M.A.Carried() == nullptr,
				FString::Printf(TEXT("ladder: 0x648 stands it after %d frames (its track's f16) at (%d, %d) facing %x record %d (recomp (805, 120) 0x1AB, record 1)"),
					Up, Ladder.X, Ladder.Z, Ladder.Facing, Ladder.Record));
			M.RunUntil([&] { return M.A.Runner.Id != 0x648; }, 40);
			M.Step();
			Check(!M.A.IsLinked() && Ladder.IsStanding() && Ladder.IsPickable(), FString::Printf(TEXT("ladder: after 0x648 he lets go (idle %x), it stands, pickable"), M.A.Runner.Id));
		}

		// ---- climb: a run into the standing ladder -> 0x641 (his anchor and facing its own, the nearer side) -> 0x640 2400 up
		// (recomp exp_climb0: ladder (805, 120) facing 0x1AB; the run from z -1617 facing 0x800 -> 0x641, anchor (805, 120)
		// facing 0x9AB, then 0x640 at y -3600)
		{
			Reset();
			Far(M.B);
			PutLadder(805, 120, 0x1AB, true);
			Stage(M.A, 805, -2300, 0x800);
			M.Step();
			M.Press(SD2Pad::Triangle, SD2Pad::Up);
			int32 ContactZ = 0;
			const int32 Climb = M.RunUntil([&] { ContactZ = FMath::RoundToInt(M.A.RootWorld().Z); return M.A.Runner.Id == 0x641; }, 90);
			Check(Climb >= 0 && M.A.Loco.X == 805 && M.A.Loco.Z == 120 && M.A.Loco.Facing == 0x9AB && M.A.Runner.Var == 6 && M.A.IsLinkedTo(&Ladder),
				FString::Printf(TEXT("ladder: run into it -> 0x641 after %d frames, root z %d at contact (recomp ~-846 +-160: 4.5 ticks of 160 after its last run sample at -1566), anchor (%d, %d) facing %x (recomp (805, 120) 0x9AB)"),
					Climb, ContactZ, M.A.Loco.X, M.A.Loco.Z, M.A.Loco.Facing));
			const int32 Top = M.RunUntil([&] { return M.A.Runner.Id == 0x640; }, 40);
			Check(Top >= 15 && Top <= 19 && M.A.AnchorY == -3600 && M.A.Location == 0,
				FString::Printf(TEXT("ladder: 0x641 -> 0x640 after %d frames (18), anchor y %d (recomp -3600), no mashing"), Top, M.A.AnchorY));
			for (int32 t = 0; t < 40; ++t) M.Step();
			Check(M.A.Runner.Id == 0x640 && M.A.AnchorY == -3600, FString::Printf(TEXT("ladder: he stays on top (%x)"), M.A.Runner.Id));

			// R1 on top: 0x645 down, 1772 back (recomp exp_top_down: from (68, -15) facing 0xA78 -> idle at (-1393, -1017))
			M.A.Loco.X = 68; M.A.Loco.Z = -15; M.A.Loco.Facing = 0xA78;
			Ladder.Place(68, -15, 0xA78);
			M.Step();
			M.Press(SD2Pad::R1);
			const int32 Down = M.RunUntil([&] { return M.A.Runner.Id != 0x645 && M.A.Runner.Id != 0x640; }, 40);
			Check(Down >= 0 && Near(M.A.Loco.X, -1392, 3) && Near(M.A.Loco.Z, -1018, 3) && M.A.AnchorY == SD2::MatY && Ladder.IsStanding(),
				FString::Printf(TEXT("ladder: R1 on top -> 0x645 -> %x at (%d, %d, %d) (recomp (-1393, -1017, -1200)); the ladder stands"),
					M.A.Runner.Id, M.A.Loco.X, M.A.Loco.Z, M.A.AnchorY));
		}

		// ---- on top: Circle + stick -> 0x643 (leap off, its variants 110..112) lying ~1670 out (recomp exp_top_jump: facing 0,
		// at v111 the anchor (72, -1687))
		{
			Reset();
			Far(M.B);
			PutLadder(68, -15, 0xA78, true);
			Stage(M.A, 68, -15, 0xA78);
			M.A.SlotProp = &Ladder;
			M.A.PlayMotion(0x640);
			M.A.State = ESD2FighterState::Action;
			M.A.Loco.X = 68; M.A.Loco.Z = -15; M.A.AnchorY = -3600;
			for (int32 t = 0; t < 4; ++t) M.Step();
			M.Step(SD2Pad::Circle | SD2Pad::Down, SD2Pad::Circle);   // (the recomp's Circle + Down: facing 0)
			const bool b643 = M.A.Runner.Id == 0x643;
			const int32 Fl = M.RunUntil([&] { return M.A.Runner.Id == 0x643 && M.A.Runner.Var == 111; }, 40);
			Check(b643 && Fl >= 0 && Near(M.A.Loco.X, 72, 40) && Near(M.A.Loco.Z, -1687, 60),
				FString::Printf(TEXT("ladder: Circle + Down on top -> 0x643, flight after %d frames at (%d, %d) (recomp (72, -1687))"), Fl, M.A.Loco.X, M.A.Loco.Z));
			const int32 Lie = M.RunUntil([&] { return M.A.Runner.Id != 0x643; }, 60);     // (0, or with stun one of the mat sells 0x1C2..0x1C5)
			Check(Lie >= 10 && Lie <= 16 && M.A.IsFaceUp() && !M.A.IsLinked(), FString::Printf(TEXT("ladder: 0x643 -> lying (%x) after %d frames (recomp: 13 after the landing)"), M.A.Runner.Id, Lie));
		}

		// ---- the prize: at rest it hangs at (0, -6200, 0); the pendulum matches the recomp's frames (prize_pendulum_ladder.json:
		// (h, v, vh, vv, timer) = (94, 4095, -289, 17, 47) -> (-187, 4092) (-457, 4070) (-705, 4035) (-927, 3989) (-1122, 3939))
		{
			Prize = FSD2Prize();
			Prize.Rng = &Rng;
			Prize.Init();
			Prize.H = 94; Prize.V = 4095; Prize.VH = -289; Prize.VV = 17; Prize.Timer = 47;
			const int32 Want[5][2] = { { -187, 4092 }, { -457, 4070 }, { -705, 4035 }, { -927, 3989 }, { -1122, 3939 } };
			bool bOk = true;
			FString Got;
			for (int32 k = 0; k < 5; ++k)
			{
				Prize.GameFrame({});
				Got += FString::Printf(TEXT("(%d, %d) "), Prize.H, Prize.V);
				bOk &= Near(Prize.H, Want[k][0], 2) && Near(Prize.V, Want[k][1], 2);
			}
			Check(bOk, FString::Printf(TEXT("ladder: the prize's pendulum %s(recomp (-187, 4092) (-457, 4070) (-705, 4035) (-927, 3989) (-1122, 3939))"), *Got));
			FSD2Prize Rest;
			Rest.Init();
			Rest.H = 0; Rest.V = 4096; Rest.VH = 0; Rest.VV = -100; Rest.Timer = 1000;
			Rest.GameFrame({});
			Check(FVector::Dist(Rest.ModelT, FVector(0, -6200, 0)) < 5.0, FString::Printf(TEXT("ladder: the prize at rest hangs at %s (0, -6200, 0)"), *Rest.ModelT.ToString()));
		}

		// ---- the grab: on top of the ladder under the prize, Circle -> 0x642; at its frames 0x1D..0x26 the hand within 400 ->
		// FUN_8003EF34(his target, 6, him): result 6, the belt in his hand
		{
			Reset();
			PutLadder(0, 0, 0, true);
			Stage(M.B, 2000, 2000, 0);
			Stage(M.A, 0, 0, 0);
			M.A.SlotProp = &Ladder;
			M.A.PlayMotion(0x640);
			M.A.State = ESD2FighterState::Action;
			M.A.Loco.X = 0; M.A.Loco.Z = 0; M.A.AnchorY = -3600;
			Prize = FSD2Prize();
			Prize.Rng = &Rng;
			Prize.Init();
			Prize.H = 0; Prize.V = 4096; Prize.Timer = 10000;
			M.Title = &Prize;
			for (int32 t = 0; t < 4; ++t) M.Step();
			M.Step(SD2Pad::Circle, SD2Pad::Circle);
			const bool b642 = M.A.Runner.Id == 0x642;
			double Closest = 1e9;
			const int32 Grab = M.RunUntil([&]
			{
				if (FSD2Prize::InGrabWindow(M.A)) Closest = FMath::Min(Closest, FVector::Dist(FSD2Prize::HandPoint(M.A), Prize.Centre));
				return Prize.bGrabbed;
			}, 100);
			M.Step();
			Check(b642 && Grab >= 0 && Prize.Grabber == &M.A && M.Ref.Result == ESD2MatchResult::Prize && M.Ref.Winner == M.A.Index && M.B.Decided == 6,
				FString::Printf(TEXT("ladder: Circle on top -> 0x642, the belt grabbed after %d frames (hand %.0f from it): result %d winner %d (want 6 / %d)"),
					Grab, Closest, (int32)M.Ref.Result, M.Ref.Winner, M.A.Index));
			M.Title = nullptr;
		}

		// ---- knocked off: the CPU's reach (0xDC) at the foot of the ladder with him on top: unless a COIN keeps it steady it
		// falls (1 in 4, 0x647 var 6) or rocks (0x647 var 0) and he falls (0x294) (recomp exp_shove_a: 0xDC f6..8 -> the ladder
		// 0x647 v6, the Rock 0x294 v1)
		{
			int32 Falls = 0, Wobbles = 0, Steady = 0, Off = 0;
			for (int32 Seed = 0; Seed < 24; ++Seed)
			{
				Reset(Seed);
				PutLadder(-29, 470, 0, true);
				Stage(M.A, -29, 470, 0);
				M.A.SlotProp = &Ladder;
				M.A.PlayMotion(0x640);
				M.A.State = ESD2FighterState::Action;
				M.A.Loco.X = -29; M.A.Loco.Z = 470; M.A.AnchorY = -3600;
				Stage(M.B, -45, -865, 0x800);
				for (int32 t = 0; t < 3; ++t) M.Step();
				const int32 T0 = Ladder.TouchCount;
				M.Step(0, 0, SD2Pad::Circle, SD2Pad::Circle);
				M.RunUntil([&] { return M.B.Runner.Id != 0xDC || Ladder.Runner.Id != 0x5DD; }, 20);
				const bool bTouched = Ladder.TouchCount > T0;
				Falls += Ladder.Runner.Id == 0x647 && Ladder.Runner.Var == 6;
				Wobbles += Ladder.Runner.Id == 0x647 && Ladder.Runner.Var == 0;
				Steady += bTouched && Ladder.Runner.Id == 0x5DD;
				M.RunUntil([&] { return M.A.Runner.Id == 0x294; }, 6);
				Off += M.A.Runner.Id == 0x294;
				if (bLog) Info(FString::Printf(TEXT("  shove seed %d: touched %d ladder %x/%d A %s"), Seed, bTouched ? 1 : 0, Ladder.Runner.Id, Ladder.Runner.Var, *M.A.DebugString()));
			}
			Check(Falls + Wobbles >= 6 && Steady >= 3 && Off == Falls + Wobbles,
				FString::Printf(TEXT("ladder: a reach at its foot with a man on top (24 seeds): falls %d, wobbles %d, steady %d, man knocked off %d"), Falls, Wobbles, Steady, Off));
		}

		// ---- the fall: 0x647 var 6 (its own track: record 0 at f15, 52 (-72, -2365) then 0x5DC) and the wobble (25 frames,
		// standing again)
		{
			Reset();
			Far(M.A);
			Far(M.B);
			PutLadder(0, 0, 0, true);
			Ladder.OnTouched(M.B, { &M.A, &M.B });                    // (a non-running touch: the bump roll)
			int32 Guard = 0;
			while (Ladder.Runner.Id != 0x647 && Guard++ < 32)
			{
				PutLadder(0, 0, 0, true);
				Ladder.OnTouched(M.B, { &M.A, &M.B });
			}
			const int32 V = Ladder.Runner.Var;
			const int32 Done = M.RunUntil([&] { return Ladder.Runner.Id != 0x647; }, 60);
			if (V == 6)
			{
				Check(Done >= 18 && Done <= 21 && Ladder.Runner.Id == 0x5DC && Ladder.Record == 0 && Near(FMath::RoundToInt(FVector2D(Ladder.X, Ladder.Z).Size()), 2366, 40),
					FString::Printf(TEXT("ladder: 0x647 var 6 falls in %d frames (20), lying (record %d) at (%d, %d) ~2365 from its foot"), Done, Ladder.Record, Ladder.X, Ladder.Z));
			}
			else
			{
				Check(Done >= 24 && Done <= 26 && Ladder.Runner.Id == 0x5DD && Ladder.Record == 1,
					FString::Printf(TEXT("ladder: 0x647 var 0 wobbles %d frames (25) and stands again (%x)"), Done, Ladder.Runner.Id));
			}
		}

		// ---- whipped into it: 3 in 4 it falls on him (0x65F -> 0x65E under it; hits 0x660 / 0x661; the stun out 0x662 ->
		// 0x15, the ladder resting), else it falls (0x647) and he 0x12D (recomp ladder_cpu2: 0x65F -> 0x65E -> 0x662)
		{
			int32 OnHim = 0, Over = 0, Out = 0;
			for (int32 Seed = 0; Seed < 12; ++Seed)
			{
				Reset(Seed);
				Far(M.A);
				PutLadder(224, 1400, 0, true);
				Stage(M.B, 224, -800, 0x800);
				M.Step();
				M.B.PlayMotion(0x32);
				M.B.bWhipped = true;                                    // sent running by a whip (+0x1FB)
				const int32 Hit = M.RunUntil([&] { return M.B.Runner.Id == 0x65F || M.B.Runner.Id == 0x12D; }, 60);
				if (M.B.Runner.Id == 0x65F)
				{
					++OnHim;
					const int32 Lie = M.RunUntil([&] { return M.B.Runner.Id == 0x65E; }, 100);
					const bool bUnder = Lie >= 0 && Ladder.Carrier == &M.B && Ladder.Runner.Id == 0x65E && M.B.Stun > 0;
					// a hit on him there
					M.A.Opponent = &M.B;
					Stage(M.A, M.B.Loco.X + 600, M.B.Loco.Z, 0xC00);
					int32 RV = 0, RS = 0;
					const int32 R = M.A.SelectReactionForTest(M.B, M.B.BodyCentre(), 1, RV, RS);
					const int32 Up = M.RunUntil([&] { return M.B.Runner.Id == 0x15; }, 600);
					M.Step();
					Out += bUnder && (R == 0x660 || R == 0x661) && Up >= 0 && Ladder.Runner.Id == 0x5DC && !Ladder.Carrier;
					if (bLog) Info(FString::Printf(TEXT("  whip seed %d: 0x65F at %d, under %d, hit -> %x, up %d, ladder %x at (%d, %d)"), Seed, Hit, bUnder ? 1 : 0, R, Up, Ladder.Runner.Id, Ladder.X, Ladder.Z));
				}
				else if (M.B.Runner.Id == 0x12D)
				{
					Over += Ladder.Runner.Id == 0x647;
				}
			}
			Check(OnHim > Over && Over > 0 && OnHim + Over == 12 && Out == OnHim,
				FString::Printf(TEXT("ladder: whipped into it (12 seeds, 3 in 4 fall on him): on him %d, falls over %d, under it -> hit -> climbs out %d"), OnHim, Over, Out));
		}

		// ---- running into it lying: 0x35
		{
			Reset();
			Far(M.B);
			PutLadder(0, 1500, 0x400, false);
			Stage(M.A, 0, -800, 0x800);
			M.Step();
			M.Press(SD2Pad::Triangle, SD2Pad::Up);
			const int32 T = M.RunUntil([&] { return M.A.Runner.Id == 0x35; }, 60);
			Check(T >= 0, FString::Printf(TEXT("ladder: a run into the lying ladder -> 0x35 (%x after %d)"), M.A.Runner.Id, T));
		}

		TestLadderKnockOffFall(bLog);
	}
