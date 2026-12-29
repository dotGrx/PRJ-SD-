// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// The steel CAGE tests (included inside the SD2CombatTest commandlet's test class; RE/cage_findings.md). Ground truth:
// RE/dumps/cage (the debug recomp on the raw disc, kit RE/tools/cage_capture): exp_*.json staged 1P experiments, as game ticks
// in ticks_*.json (ticks.py), rec_cpu*.jsonl COM vs COM matches through the real menus, exp_kick_*.json (the wall shake).

	/** ticks_<tag>.json: the recomp's per-tick rows (mot, fr, spd, anchor ax / az / ay, root ec / ee (current y / z), f2 / f4
	 *  (target), A5, vy (W+0x19E), st (W+0x1A0), press) */
	struct FCageTick
	{
		int32 Mot = 0, Fr = 0, Spd = 0, AX = 0, AZ = 0, AY = 0, EC = 0, EE = 0, F2 = 0, F4 = 0, A5 = 0, VY = 0, St = 0, Fac = 0;
		bool bPress = false;
	};

	TArray<FCageTick> LoadCageTicks(const TCHAR* Tag)
	{
		TArray<FCageTick> Out;
		FString Text;
		TArray<TSharedPtr<FJsonValue>> Rows;
		const FString Path = SD2RecordedFile(FString::Printf(TEXT("dumps/cage/ticks_%s.json"), Tag));
		if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Rows))
		{
			Check(false, FString::Printf(TEXT("cage: ground truth %s loads"), *Path));
			return Out;
		}
		for (const TSharedPtr<FJsonValue>& V : Rows)
		{
			const TSharedPtr<FJsonObject> O = V->AsObject();
			FCageTick T;
			T.Mot = O->GetIntegerField(TEXT("mot"));
			T.Fr = O->GetIntegerField(TEXT("fr"));
			T.Spd = O->GetIntegerField(TEXT("spd"));
			T.AX = O->GetIntegerField(TEXT("ax"));
			T.AZ = O->GetIntegerField(TEXT("az"));
			T.AY = O->GetIntegerField(TEXT("ay"));
			T.EC = O->GetIntegerField(TEXT("ec"));
			T.EE = O->GetIntegerField(TEXT("ee"));
			T.F2 = O->GetIntegerField(TEXT("f2"));
			T.F4 = O->GetIntegerField(TEXT("f4"));
			T.A5 = O->GetIntegerField(TEXT("A5"));
			T.VY = O->GetIntegerField(TEXT("vy"));
			T.St = O->GetIntegerField(TEXT("st"));
			T.Fac = O->GetIntegerField(TEXT("fac"));
			T.bPress = O->GetIntegerField(TEXT("press")) != 0;
			Out.Add(T);
		}
		return Out;
	}

	/** the steel CAGE match (type 101, rule row 30: no falls / KO / count-out / GIVE UP, BB 1, BC 1; RE/cage_findings.md):
	 *  the menu's bytes, R1 at the ropes grabbing the cage (0x611), the climb 0x60F (one frame a tick; the mash: a face
	 *  button / a turning stick in the last 30 ticks adds 1..3 frames), the wall's wave under the climber, over the top 0x613
	 *  -> 0x61A -> 0x619 and the escape (result 4) with the winner outside (0x8C5), R1 jumping down (0x616 -> 0x617), a fresh
	 *  shake knocking him off (0x614 -> 0x615, from the top too), Cross on top diving, hits and grabs on the climber, the
	 *  kick at the wall that shakes it, the walker's turn to the climber's wall, and the CPU (climbs, pulls down, escapes) */
	void TestCageMatch(bool bLog)
	{
		FMatch M;
		static FSD2MatchRules CageRules;
		CageRules.Falls = ESD2FallRule::None;
		CageRules.bKnockOuts = false;
		CageRules.bRopeBreaks = false;
		CageRules.bRingOutCount = false;
		CageRules.bSubmissions = false;
		CageRules.bCage = true;
		CageRules.bNoExits = true;
		FSD2Cell Cage;
		FSD2Rng Rng;
		auto Reset = [&](int32 Seed = 0)
		{
			M.Setup(-1200, 1200, 3072, 1024, Seed);
			M.RefRules = &CageRules;
			Rng = FSD2Rng();
			for (FSD2Fighter* F : { &M.A, &M.B })
			{
				F->Rules = &CageRules;
				F->Everyone = { &M.A, &M.B };
				F->CageWalls = &Cage;
				F->SharedRng = &Rng;
				F->ApplyRuleMovesetPatches();
				SD2SwapCageMoves(*F, TEXT("MT_Cage"));
			}
			Cage.Reset();
			M.Cage = &Cage;
			M.Props = { &M.TableL, &M.TableR };                       // FUN_80033854: no ring steps under BB
		};
		auto StepC = [&](uint16 PadA = 0, uint16 PressA = 0, uint16 PadB = 0, uint16 PressB = 0)
		{
			M.Step(PadA, PressA, PadB, PressB);
		};
		auto Near = [](int32 A, int32 B, int32 Tol) { return FMath::Abs(A - B) <= Tol; };
		// W+0xEC / +0xEE: the root step's start, which becomes the target once the step is done (the port keeps its start)
		auto EffStart = [](const FSD2MotionPose& P) { return P.RootK >= P.RootN ? P.RootTarget : P.RootStart; };
		auto Hidden = [&](FSD2Fighter& F, int32 X = 0, int32 Z = 2300)
		{
			// out of the way (the recomp's experiments hid the CPU: W+0xAC bit 0 off, so he was nobody's target; the port's
			// opponent stays the target: put him where turning to him changes nothing)
			Stage(F, X, Z, 0x800);
			F.BaseFlags &= ~SD2Flags::Solid;
			F.Flags &= ~SD2Flags::Solid;
		};
		FSD2MotionLibrary::Get().EnsureLoaded();

		// ---- the rules: the menu's bytes for type 101 (row 30) = the recomp's live block after the VS screen and in the match
		{
			const FSD2MatchRuleSetup R = SD2MenuMatch(TEXT("MT_Cage"));
			Check(SD2SameRules(R.Rules, TEXT("0000000000000F0101010000000000000000000000000000000008")),
				FString::Printf(TEXT("cage: CAGE (type 101, row 30) -> bytes %s (recomp live: 00 00 00 00 00 00 0F 01 01 01 00 .. 00 08)"), *SD2RuleBytes(R.Rules)));
			Check(R.Rules.Falls == ESD2FallRule::None && !R.Rules.bKnockOuts && !R.Rules.bRingOutCount && !R.Rules.bSubmissions && R.Rules.bCage && R.Rules.bNoExits && !R.Rules.bCell,
				TEXT("cage: no falls (B4) / KO (B5) / count-out (B7) / GIVE UP (B9), BB (cage) and BC (no exits), no C9"));
			const FSD2AiMatchSetup Ai = FSD2AiMatchSetup::FromRules(CageRules, 2);
			Check(Ai.bCage && Ai.bNoExits && !Ai.bCell && Ai.Falls == ESD2FallRule::None, TEXT("cage: the AI reads BB / BC, no C9, B4 0"));
		}

		// ---- the whole climb with no mash and the escape: exp_climb_none (R1 + Down at (0, -2300) facing 0x800; the wall had
		// shaken before: its wave -63 puts the climber at -2343): 0x611 (snap to the rope line), 0x60F one frame a tick for 340
		// ticks, A5 1 at its frame 331, 0x613, its 4F over the top to (-4, -3277, -4678) facing 0x800, 0x61A, 0x619 and at its
		// frame 11 the result 4 for him; the winner screen's 0x8C5 at (-4, -4000, 0)
		{
			const TArray<FCageTick> Gt = LoadCageTicks(TEXT("climb_none"));
			Reset();
			Cage.WallWave[0] = -63;
			Stage(M.A, 0, -2300, 0x800);
			Stage(M.B, 0, 2000, 0x800);
			M.B.BaseFlags &= ~SD2Flags::Solid;                         // (the recomp's CPU was hidden until the top)
			M.B.Flags &= ~SD2Flags::Solid;
			StepC();
			StepC(SD2Pad::R1 | SD2Pad::Down, SD2Pad::R1);
			const bool bStart = M.A.Runner.Id == 0x611;
			TMap<int32, FCageTick> Port;                               // (mot << 16 | frame) -> the port's tick
			int32 FirstA5 = -1, DecidedAt = -1, Ticks = 0;
			for (; Ticks < 800 && M.Ref.Result == ESD2MatchResult::None; ++Ticks)
			{
				if (M.A.Runner.Id == 0x61A && !(M.B.BaseFlags & SD2Flags::Solid))
				{
					M.B.BaseFlags |= SD2Flags::Solid;                      // shown on top, as the experiment did
					M.B.Flags |= SD2Flags::Solid;
				}
				FCageTick T;
				T.Mot = M.A.Runner.Id; T.Fr = M.A.Runner.Frame; T.AX = M.A.Loco.X; T.AZ = M.A.Loco.Z; T.AY = M.A.AnchorY;
				// (W+0xEC / +0xEE are the root step's start, +0xF2 / +0xF4 its target: RootStart / RootTarget here)
				T.EC = EffStart(M.A.Runner.Pose).Y; T.EE = EffStart(M.A.Runner.Pose).Z; T.F2 = M.A.Runner.Pose.RootTarget.Y; T.F4 = M.A.Runner.Pose.RootTarget.Z;
				T.A5 = M.A.Location; T.Fac = M.A.Loco.Facing;
				Port.FindOrAdd(T.Mot << 16 | T.Fr) = T;
				if (FirstA5 < 0 && T.Mot == 0x60F && T.A5 == 1) FirstA5 = T.Fr;
				if (bLog) Info(FString::Printf(TEXT("cage climb t%d: %x f%d anchor (%d, %d, %d) root (%d, %d) A5 %d fac %03x"), Ticks, T.Mot, T.Fr, T.AX, T.AZ, T.AY, T.EC, T.EE, T.A5, T.Fac));
				StepC();
				if (M.B.Decided && DecidedAt < 0) DecidedAt = M.A.Runner.Frame;
			}
			// compare every recomp tick of the climb motions with the port's tick of the same motion frame
			int32 Compared = 0, AnchorBad = 0, RootBad = 0, A5Bad = 0;
			FString FirstBad;
			for (const FCageTick& G : Gt)
			{
				if (G.Mot == 0x8C5 || (G.Mot == 0x611 && G.Fr < 7))
				{
					continue;                                              // (the winner screen below; 0x611's first keys blend from the walk)
				}
				const FCageTick* P = Port.Find(G.Mot << 16 | G.Fr);
				if (!P)
				{
					continue;
				}
				++Compared;
				const bool bA = Near(P->AX, G.AX, 1) && Near(P->AZ, G.AZ, 1) && Near(P->AY, G.AY, 1);
				const bool bR = Near(P->EC, G.EC, 6) && Near(P->EE, G.EE, 6) && Near(P->F2, G.F2, 6) && Near(P->F4, G.F4, 6);
				const bool bL = P->A5 == G.A5;
				AnchorBad += !bA; RootBad += !bR; A5Bad += !bL;
				if ((!bA || !bR || !bL) && FirstBad.IsEmpty())
				{
					FirstBad = FString::Printf(TEXT("%x f%d: port anchor (%d, %d, %d) root (%d, %d -> %d, %d) A5 %d, recomp (%d, %d, %d) (%d, %d -> %d, %d) A5 %d"), G.Mot, G.Fr,
						P->AX, P->AZ, P->AY, P->EC, P->EE, P->F2, P->F4, P->A5, G.AX, G.AZ, G.AY, G.EC, G.EE, G.F2, G.F4, G.A5);
				}
			}
			const FCageTick* Top = Port.Find(0x61A << 16 | 1);
			// (A5: the port's location test reads this tick's body, SD2's the collision position of the last pass: one tick early
			// at a change)
			Check(bStart && Compared > 400 && AnchorBad == 0 && A5Bad <= 2 && RootBad <= Compared / 50,
				FString::Printf(TEXT("cage: the climb tick for tick like the recomp (%d ticks compared: anchor off %d, root off %d, A5 off %d%s%s)"),
					Compared, AnchorBad, RootBad, A5Bad, FirstBad.IsEmpty() ? TEXT("") : TEXT("; first: "), *FirstBad));
			Check(Near(FirstA5, 324, 1) && Top && Top->AX == -4 && Top->AZ == -3277 && Top->AY == -4678 && Top->Fac == 0x800,
				FString::Printf(TEXT("cage: A5 1 at 0x60F frame %d (331), over the top at (%d, %d, %d) facing %03x (recomp: A5 1 at 324; (-4, -3277, -4678) 800)"),
					FirstA5, Top ? Top->AX : 0, Top ? Top->AZ : 0, Top ? Top->AY : 0, Top ? Top->Fac : 0));
			Check(M.Ref.Result == ESD2MatchResult::Special && M.Ref.Winner == M.A.Index && M.B.Decided == 4 && DecidedAt == 12 && M.A.Runner.Id == 0x619,
				FString::Printf(TEXT("cage: the escape - the handler seeing 0x619 frame 11 decides him (A7 4 on the other man), stepped to frame %d (result %d, winner %d) (recomp: result 4 as 0x619 shows frame 12)"),
					DecidedAt, (int32)M.Ref.Result, M.Ref.Winner));
			// the winner screen (FUN_800186A0, result 4): A5 1, 0x8C5 from where he is: its 54 03 -> (-4, -4000, 0) facing 0x800
			M.A.bMatchOver = true;
			M.A.StartCellWinPose(0x8C5);
			StepC();
			Check(M.A.Runner.Id == 0x8C5 && M.A.Location == 1 && M.A.AnchorY == 0 && M.A.Loco.X == -4 && M.A.Loco.Z == -4000 && M.A.Loco.Facing == 0x800,
				FString::Printf(TEXT("cage: the winner outside, 0x8C5: %s (recomp anchor (-4, -4000, 0) facing 800)"), *M.A.DebugString()));
			// no wave yet (a wall that never shook): the climber's anchor is the rope line itself
			Reset();
			Stage(M.A, 0, -2300, 0x800);
			Hidden(M.B);
			StepC();
			StepC(SD2Pad::R1 | SD2Pad::Down, SD2Pad::R1);
			M.RunUntil([&] { return M.A.Runner.Id == 0x60F && M.A.Runner.Frame > 5; }, 60);
			Check(M.A.Loco.Z == -2280 && M.A.Loco.X == 0, FString::Printf(TEXT("cage: on a wall that never shook he climbs on the rope line (anchor z %d, -2280)"), M.A.Loco.Z));
		}

		// ---- the mash rule against the real game: every recorded climb state (RE/dumps/cage/mash_rows.json from mashrows.py:
		// exp_climb_mash3jump's Cross presses with the stick idle, the CPU climbers' stick in rec_cpu1 / rec_cpu2) - W+0x1F8 from
		// the history W+0x378.. as the handler left it and its newest entry before a face button's edit. (A recorder snapshot
		// can fall between FUN_8004117C's clear of W+0x1F8 and the handler: such rows read 0)
		{
			FString Text;
			TArray<TSharedPtr<FJsonValue>> Rows;
			const bool bLoad = FFileHelper::LoadFileToString(Text, *SD2RecordedFile(TEXT("dumps/cage/mash_rows.json")))
				&& FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Rows);
			int32 N = 0, Exact = 0, BadNonZero = 0;
			int32 BySpd[4] = { 0, 0, 0, 0 };
			FString First;
			for (const TSharedPtr<FJsonValue>& V : Rows)
			{
				const TSharedPtr<FJsonObject> O = V->AsObject();
				const TArray<TSharedPtr<FJsonValue>>& H = O->GetArrayField(TEXT("hist"));
				int8 Hist[32] = {};
				for (int32 k = 0; k < 30 && k < H.Num(); ++k) Hist[k] = (int8)H[k]->AsNumber();
				const int32 Want = O->GetIntegerField(TEXT("spd"));
				const int32 Got = FSD2Fighter::CageMashSteps(Hist, (int8)O->GetIntegerField(TEXT("old")));
				++N;
				++BySpd[FMath::Clamp(Want, 0, 3)];
				Exact += Got == Want;
				if (Got != Want && Want != 0)
				{
					++BadNonZero;
				}
				if (Got != Want && First.IsEmpty())
				{
					First = FString::Printf(TEXT("%s: rule %d, recorded %d"), *O->GetStringField(TEXT("src")), Got, Want);
				}
			}
			Check(bLoad && N > 300 && BadNonZero == 0 && Exact * 100 >= N * 98,
				FString::Printf(TEXT("cage: the mash rule on %d recorded climb states (speeds 0/1/2/3: %d/%d/%d/%d): %d exact, %d off with a nonzero speed%s%s"),
					N, BySpd[0], BySpd[1], BySpd[2], BySpd[3], Exact, BadNonZero, First.IsEmpty() ? TEXT("") : TEXT("; first off: "), *First));
		}

		// ---- R1 jumps down: exp_climb_mash3jump (R1 at the climb's frame 206 with the mash at speed 1 that tick: 0x616 stepped
		// twice, the fall and 0x617). The port climbs to frame 206 and gets the history of three presses before the R1 tick
		{
			const TArray<FCageTick> Gt = LoadCageTicks(TEXT("climb_mash3jump"));
			Reset();
			Stage(M.A, 0, -2300, 0x800);
			Hidden(M.B);
			StepC();
			StepC(SD2Pad::R1 | SD2Pad::Down, SD2Pad::R1);
			M.RunUntil([&] { return M.A.Runner.Id == 0x60F && M.A.Runner.Frame >= 206; }, 400);
			static const int8 Three[29] = { 0, -1, -1, 0, -1, -1, 0, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
			for (int32 k = 0; k < 29; ++k) M.A.StickHist[k] = Three[k];   // (shifted to entries 1..29 by the R1 tick: 6 changes)
			const int32 JumpFrame = M.A.Runner.Frame;
			StepC(SD2Pad::R1, SD2Pad::R1);
			Check(M.A.Runner.Id == 0x616 && M.A.Runner.Frame == 2 && M.A.ExtraSteps == 1 && JumpFrame == 206,
				FString::Printf(TEXT("cage: R1 at the climb's frame %d -> 0x616 stepped twice (frame %d, speed %d, root %d -> %d n %d k %d) (recomp: 0x616 frame 2 after 0x60F 206, root -2369 -> -2382)"),
					JumpFrame, M.A.Runner.Frame, M.A.ExtraSteps, M.A.Runner.Pose.RootStart.Y, M.A.Runner.Pose.RootTarget.Y, M.A.Runner.Pose.RootN, M.A.Runner.Pose.RootK));
			// R1 -> 0x616 (stepped twice on its first tick: the mash's speed 1), the fall: vy 100 + 22 a tick, the root's step back
			// toward the ring 60 - 2 a tick (down to 20), landing on the anchor's height -> 0x617 -> 0 (lying)
			int32 J = 0;
			while (J < Gt.Num() && Gt[J].Mot != 0x616) ++J;
			int32 Bad = 0, N = 0;
			FString Bad1;
			for (int32 k = J; k < Gt.Num() && Gt[k].Mot == 0x616; ++k)
			{
				const FCageTick& G = Gt[k];
				++N;
				const bool bOk = M.A.Runner.Id == 0x616 && M.A.TumbleVY == G.VY && M.A.CageStepZ == G.St && Near(EffStart(M.A.Runner.Pose).Y, G.EC, 6)
					&& Near(M.A.Runner.Pose.RootTarget.Y, G.F2, 6) && Near(EffStart(M.A.Runner.Pose).Z, G.EE, 6) && Near(M.A.Runner.Pose.RootTarget.Z, G.F4, 6)
					&& M.A.Loco.Z == G.AZ;
				Bad += !bOk;
				if (!bOk && Bad1.IsEmpty())
				{
					Bad1 = FString::Printf(TEXT("tick %d: port %x f%d vy %d st %d root (%d, %d -> %d, %d) z %d, recomp f%d vy %d st %d root (%d, %d -> %d, %d) z %d"), N, M.A.Runner.Id,
						M.A.Runner.Frame, M.A.TumbleVY, M.A.CageStepZ, EffStart(M.A.Runner.Pose).Y, EffStart(M.A.Runner.Pose).Z, M.A.Runner.Pose.RootTarget.Y,
						M.A.Runner.Pose.RootTarget.Z, M.A.Loco.Z, G.Fr, G.VY, G.St, G.EC, G.EE, G.F2, G.F4, G.AZ);
				}
				StepC();
			}
			const FCageTick* Land = Gt.FindByPredicate([](const FCageTick& T) { return T.Mot == 0x617; });
			Check(Land && Bad == 0 && M.A.Runner.Id == 0x617 && M.A.Loco.Z == Land->AZ && Near(M.A.Loco.X, Land->AX - Gt[J].AX, 2),
				FString::Printf(TEXT("cage: R1 jumps down - 0x616 for %d ticks like the recomp (off %d%s%s), lands 0x617 at (%d, %d) (recomp (%d, %d) from its climb at x %d, the port's at 0)"), N, Bad,
					Bad1.IsEmpty() ? TEXT("") : TEXT(": "), *Bad1, M.A.Loco.X, M.A.Loco.Z, Land ? Land->AX : 0, Land ? Land->AZ : 0, Gt.IsValidIndex(J) ? Gt[J].AX : 0));
			M.RunUntil([&] { return M.A.Runner.Id != 0x617; }, 60);
			Check(M.A.Runner.Id == 0 || M.A.Runner.Id == 0x14, FString::Printf(TEXT("cage: after 0x617 he lies (0 -> 0x14): %s"), *M.A.DebugString()));
			// R1 at frame 300 or later: no jump
			Reset();
			Stage(M.A, 0, -2300, 0x800);
			Hidden(M.B);
			StepC();
			StepC(SD2Pad::R1 | SD2Pad::Down, SD2Pad::R1);
			M.RunUntil([&] { return M.A.Runner.Id == 0x60F && M.A.Runner.Frame >= 300; }, 400);
			StepC(SD2Pad::R1, SD2Pad::R1);
			Check(M.A.Runner.Id == 0x60F, TEXT("cage: R1 from the climb's frame 300 on does not jump down"));
		}

		// ---- the mash, the rule: Cross every tick, every 2nd, every 3rd and every 6th tick, the stick turning (cf. the AI's
		// period 5 - difficulty): changes in the 30-tick history >= 26 -> 3, >= 16 -> 2, >= 6 -> 1
		{
			struct FMash { int32 Every; bool bStick; int32 Want; };
			for (const FMash& C : { FMash{ 1, false, 3 }, FMash{ 2, false, 3 }, FMash{ 3, false, 2 }, FMash{ 6, false, 1 }, FMash{ 4, true, 1 }, FMash{ 3, true, 2 } })
			{
				Reset();
				Stage(M.A, 0, -2300, 0x800);
				Hidden(M.B);
				StepC();
				StepC(SD2Pad::R1 | SD2Pad::Down, SD2Pad::R1);
				M.RunUntil([&] { return M.A.Runner.Id == 0x60F; }, 40);
				int32 Spd = -1;
				for (int32 t = 0; t < 40 && M.A.Runner.Id == 0x60F; ++t)
				{
					const bool bOn = (t % C.Every) == 0;
					if (C.bStick)
					{
						StepC(bOn ? SD2Pad::Down : 0, 0);                    // (the AI's HoldDir on its period, AI 0x4C stage 1)
					}
					else
					{
						StepC(bOn ? SD2Pad::Cross : 0, bOn ? SD2Pad::Cross : 0);
					}
					Spd = M.A.ExtraSteps;
				}
				Check(Spd == C.Want, FString::Printf(TEXT("cage: mash %s every %d ticks -> %d extra steps a tick (%d)"), C.bStick ? TEXT("the stick") : TEXT("Cross"), C.Every, Spd, C.Want));
			}
		}

		// ---- a fresh shake knocks him off: exp_climb_shakefall (the wall's timer poked to 60 every tick from the climb's frame
		// 100: one COIN a fresh shake, 0x614 at the wave of timer 59 (anchor z -2274), the fall 7 ticks, 0x615 at z -2004)
		{
			const TArray<FCageTick> Gt = LoadCageTicks(TEXT("climb_shakefall"));
			Reset();
			Stage(M.A, 0, -2300, 0x800);
			Hidden(M.B);
			StepC();
			StepC(SD2Pad::R1 | SD2Pad::Down, SD2Pad::R1);
			int32 Pokes = 0;
			// (the poke lands between the wrestlers and the cage pass, as a kick at the wall would: the climber's handler sees timer 59 and the
			// wave of 59 (+6) next tick)
			M.AfterMen = [&]
			{
				if (M.A.Runner.Id == 0x60F && M.A.Runner.Frame >= 100)
				{
					Cage.WallShake[0] = 60;
					++Pokes;
				}
			};
			for (int32 t = 0; t < 600 && M.A.Runner.Id != 0x614; ++t)
			{
				M.Step();
			}
			M.AfterMen = nullptr;
			int32 G = 0;
			while (G < Gt.Num() && Gt[G].Mot != 0x614) ++G;
			int32 Bad = 0, N = 0;
			FString Bad1;
			for (int32 k = G; k < Gt.Num() && Gt[k].Mot == 0x614; ++k)
			{
				++N;
				const FCageTick& R = Gt[k];
				const bool bOk = M.A.Runner.Id == 0x614 && M.A.Loco.Z == R.AZ && M.A.TumbleVY == R.VY && M.A.CageStepZ == R.St
					&& Near(EffStart(M.A.Runner.Pose).Y, R.EC, 6) && Near(M.A.Runner.Pose.RootTarget.Y, R.F2, 6) && Near(EffStart(M.A.Runner.Pose).Z, R.EE, 6)
					&& Near(M.A.Runner.Pose.RootTarget.Z, R.F4, 6);
				Bad += !bOk;
				if (!bOk && Bad1.IsEmpty())
				{
					Bad1 = FString::Printf(TEXT("tick %d: port %x vy %d st %d root (%d, %d -> %d, %d) z %d, recomp vy %d st %d root (%d, %d -> %d, %d) z %d"), N, M.A.Runner.Id,
						M.A.TumbleVY, M.A.CageStepZ, EffStart(M.A.Runner.Pose).Y, EffStart(M.A.Runner.Pose).Z, M.A.Runner.Pose.RootTarget.Y, M.A.Runner.Pose.RootTarget.Z,
						M.A.Loco.Z, R.VY, R.St, R.EC, R.EE, R.F2, R.F4, R.AZ);
				}
				StepC();
			}
			const FCageTick* Land = Gt.FindByPredicate([](const FCageTick& T) { return T.Mot == 0x615; });
			Check(Pokes > 0 && Bad == 0 && M.A.Runner.Id == 0x615 && Land && M.A.Loco.Z == Land->AZ,
				FString::Printf(TEXT("cage: shaken off - 0x614 after %d pokes, %d fall ticks like the recomp (off %d%s%s), 0x615 at z %d (recomp %d)"), Pokes, N, Bad,
					Bad1.IsEmpty() ? TEXT("") : TEXT(": "), *Bad1, M.A.Loco.Z, Land ? Land->AZ : 0));
			M.RunUntil([&] { return M.A.Runner.Id != 0x615; }, 60);
			Check(M.A.Runner.Id == 0 || M.A.Runner.Id == 0x14, FString::Printf(TEXT("cage: after 0x615 he lies: %s"), *M.A.DebugString()));
			// a shake that is no longer fresh (timer 58 and below) never does it
			Reset();
			Stage(M.A, 0, -2300, 0x800);
			Hidden(M.B);
			StepC();
			StepC(SD2Pad::R1 | SD2Pad::Down, SD2Pad::R1);
			bool bFell = false;
			for (int32 t = 0; t < 200; ++t)
			{
				if (M.A.Runner.Id == 0x60F) Cage.WallShake[0] = 58;
				StepC();
				bFell |= M.A.Runner.Id == 0x614;
			}
			Check(!bFell, TEXT("cage: a shake past its first ticks (timer <= 58) does not knock the climber off"));
		}

		// ---- shaken off the top: exp_climb_topshake (poked at 0x61A's first tick): A5 0, the anchor on the mat where he is, the
		// pelvis kept, no rope pass: 0x614 falls 15 ticks while the ring clamp takes the anchor back inside (z -2467 at 0x615)
		{
			const TArray<FCageTick> Gt = LoadCageTicks(TEXT("climb_topshake"));
			Reset();
			Cage.WallWave[0] = -63;
			Stage(M.A, 0, -2300, 0x800);
			Hidden(M.B);
			StepC();
			StepC(SD2Pad::R1 | SD2Pad::Down, SD2Pad::R1);
			M.RunUntil([&] { return M.A.Runner.Id == 0x61A; }, 500);
			for (int32 t = 0; t < 30 && M.A.Runner.Id == 0x61A; ++t)
			{
				Cage.WallShake[0] = 60;
				StepC();
			}
			int32 G = 0;
			while (G < Gt.Num() && Gt[G].Mot != 0x614) ++G;
			const FCageTick& S = Gt.IsValidIndex(G) ? Gt[G] : FCageTick();
			// (SD2's ring clamp takes the anchor back inside from the second tick (z -2569: the body on the 2530 line); the port's
			// clamp acts on the tick itself: the landing is compared within 50)
			const bool bStart = M.A.Runner.Id == 0x614 && M.A.Location == 0 && M.A.AnchorY == -1200 && M.A.Loco.X == S.AX
				&& Near(M.A.Runner.Pose.RootTarget.Y, S.F2, 8) && !(M.A.Flags & SD2Flags::RopePass);
			const FString Start = M.A.DebugString();
			const int32 RootStart = M.A.Runner.Pose.RootTarget.Y;
			int32 N = 0;
			while (M.A.Runner.Id == 0x614 && N < 40) { StepC(); ++N; }
			const FCageTick* Land = Gt.FindByPredicate([](const FCageTick& T) { return T.Mot == 0x615; });
			int32 GN = 0;
			for (int32 k = G; k < Gt.Num() && Gt[k].Mot == 0x614; ++k) ++GN;
			Check(bStart && N == GN && Land && M.A.Runner.Id == 0x615 && Near(M.A.Loco.Z, Land->AZ, 50),
				FString::Printf(TEXT("cage: shaken off the top - start %s root %d (recomp (%d, %d, -1200) root %d, A5 0, no 0x80), %d fall ticks (%d), 0x615 at z %d (recomp %d)"),
					*Start, RootStart, S.AX, S.AZ, S.F2, N, GN, M.A.Loco.Z, Land ? Land->AZ : 0));
		}

		// ---- Cross on top: exp_climb_topcross (the CPU shown in the ring at (0, -766)): the top-rope dive MS[48] (0xDE2 for The
		// Rock) with B0 | 8 for its start: no rope / turnbuckle tracks, facing him
		{
			Reset();
			Cage.WallWave[0] = -63;
			Stage(M.A, 0, -2300, 0x800);
			Hidden(M.B);
			StepC();
			StepC(SD2Pad::R1 | SD2Pad::Down, SD2Pad::R1);
			M.RunUntil([&] { return M.A.Runner.Id == 0x613; }, 500);
			Stage(M.B, 0, -766, 0);
			M.B.BaseFlags |= SD2Flags::Solid;
			M.B.Flags |= SD2Flags::Solid;
			M.RunUntil([&] { return M.A.Runner.Id == 0x61A && M.A.Runner.Frame >= 3; }, 60);
			StepC(SD2Pad::Cross, SD2Pad::Cross);
			const bool bDive = M.A.Runner.Id == M.A.Moveset[48] && (M.A.Flags & SD2Flags::FromAHeight) && M.A.RopeTracks.Num() == 0 && !(M.A.BaseFlags & SD2Flags::FromAHeight);
			const FString At = M.A.DebugString();
			M.RunUntil([&] { return M.A.Runner.Var == 111; }, 40);
			Check(bDive && M.A.Moveset[48] == 0xDE2 && Near(M.A.Loco.Facing & 0xFFF, 0x805, 0x20),
				FString::Printf(TEXT("cage: Cross on top dives - %s, then %s (recomp 0xDE2 facing 805, flags 04021009: & 8)"), *At, *M.A.DebugString()));
		}

		// ---- hit on the climber: knocked off (0x614 reaction, rebased under the body), then 0x615 and down; grabbed: shoved off
		// as he hangs (FUN_80045CF0: 0x294 with damage)
		{
			Reset();
			Stage(M.A, 0, -2300, 0x800);
			Stage(M.B, 0, -1500, 0);                                  // (behind him, facing the wall)
			StepC();
			StepC(SD2Pad::R1 | SD2Pad::Down, SD2Pad::R1);
			M.RunUntil([&] { return M.A.Runner.Id == 0x60F && M.A.Runner.Frame > 10; }, 60);
			int32 Hit = -1;
			for (int32 t = 0; t < 120 && Hit < 0; ++t)
			{
				StepC(0, 0, t % 8 == 0 ? SD2Pad::Cross : 0, t % 8 == 0 ? SD2Pad::Cross : 0);
				if (M.A.Runner.Id == 0x614) Hit = t;
			}
			const FString AtHit = M.A.DebugString();
			M.RunUntil([&] { return M.A.Runner.Id == 0x615; }, 60);
			Check(Hit >= 0 && M.A.Runner.Id == 0x615 && M.A.Loco.Z < -2280, FString::Printf(TEXT("cage: kicked off the cage - 0x614 (%s), 0x615 (%s)"), *AtHit, *M.A.DebugString()));
			Reset();
			Stage(M.A, 0, -2300, 0x800);
			Stage(M.B, 0, -1300, 0);
			StepC();
			StepC(SD2Pad::R1 | SD2Pad::Down, SD2Pad::R1);
			M.RunUntil([&] { return M.A.Runner.Id == 0x60F && M.A.Runner.Frame > 4; }, 60);
			const int32 Hp0 = M.A.Hp[0] + M.A.Hp[1] + M.A.Hp[2] + M.A.Hp[3];
			bool bShoved = false;
			for (int32 t = 0; t < 60 && !bShoved; ++t)
			{
				StepC(0, 0, t % 12 == 0 ? SD2Pad::Circle : 0, t % 12 == 0 ? SD2Pad::Circle : 0);
				bShoved = M.A.Runner.Id == 0x294;
			}
			const int32 Hp1 = M.A.Hp[0] + M.A.Hp[1] + M.A.Hp[2] + M.A.Hp[3];
			Check(bShoved && Hp1 < Hp0 && M.B.PairedWith() == nullptr, FString::Printf(TEXT("cage: grabbed on the cage he is shoved off (0x294, damage %d): %s"), Hp0 - Hp1, *M.A.DebugString()));
		}

		// ---- the kick at the wall shakes it: exp_kick_cross (The Rock at (2450, 0) facing 0xC00, Cross: 0xBD5, its attack box
		// reaches x 3007 at frame 10 and 3352 at frame 11 -> the +x wall's timer 60 (seen as 59 after that frame's step)
		{
			Reset();
			Stage(M.A, 2450, 0, 0xC00);
			Hidden(M.B, 6000, 0);
			StepC();
			StepC(SD2Pad::Cross, SD2Pad::Cross);
			int32 ShookAt = -1;
			FString Boxes;
			for (int32 t = 0; t < 40 && ShookAt < 0; ++t)
			{
				StepC();
				if (M.A.IsAttacking())
				{
					TArray<FSD2Sphere> Atk;
					M.A.BuildAttackSpheresMask(Atk, M.A.AttackMask);
					double MaxX = -1e9;
					for (const FSD2Sphere& S : Atk) MaxX = FMath::Max(MaxX, S.Center.X + S.Radius);
					Boxes += FString::Printf(TEXT(" f%d:%.0f"), M.A.Runner.Frame, MaxX);
				}
				if (Cage.WallShake[3] > 0) ShookAt = M.A.Runner.Frame;
			}
			Check(M.A.Runner.Id == 0xBD5 && ShookAt >= 10 && ShookAt <= 12,
				FString::Printf(TEXT("cage: the kick at the wall shakes it - 0xBD5, wall 3 at its frame %d (recomp 11; attack box max x per frame:%s; recomp f10 3007, f11 3352)"), ShookAt, *Boxes));
		}

		// ---- no fight on top: SD2 has no motion or reaction for it - from 0x613 on the climber is out of reach (his body above
		// y -4800): the other man's strikes below land on nobody (a strike at the wall can only shake it)
		{
			Reset();
			Cage.WallWave[0] = -63;
			Stage(M.A, 0, -2300, 0x800);
			Hidden(M.B);
			StepC();
			StepC(SD2Pad::R1 | SD2Pad::Down, SD2Pad::R1);
			M.RunUntil([&] { return M.A.Runner.Id == 0x613; }, 500);
			Stage(M.B, 0, -2000, 0);
			M.B.BaseFlags |= SD2Flags::Solid;
			M.B.Flags |= SD2Flags::Solid;
			const int32 Hits0 = M.A.Deeds.HitsTaken;
			int32 Strikes = 0;
			for (int32 t = 0; t < 60 && (M.A.Runner.Id == 0x613 || M.A.Runner.Id == 0x61A); ++t)
			{
				const bool bPress = t % 10 == 0;
				Strikes += bPress;
				StepC(0, 0, bPress ? SD2Pad::Cross : 0, bPress ? SD2Pad::Cross : 0);
				Cage.WallShake[0] = 0;                                   // (only the reach is looked at here)
			}
			Check(M.A.Deeds.HitsTaken == Hits0 && (M.A.Runner.Id == 0x619 || M.A.Runner.Id == 0x61A || M.A.Runner.Id == 0x613),
				FString::Printf(TEXT("cage: on top of the cage he is out of reach (%d strikes from below, hits taken %d): %s"), Strikes, M.A.Deeds.HitsTaken - Hits0, *M.A.DebugString()));
		}

		// ---- the other man turns to the climber's wall (FUN_8004117C: his target in 0x60E..0x61A -> to his A4 at 0x100)
		{
			Reset();
			Stage(M.A, 0, -2300, 0x800);
			Stage(M.B, 0, 1500, 0x400);
			StepC();
			StepC(SD2Pad::R1 | SD2Pad::Down, SD2Pad::R1);
			M.RunUntil([&] { return M.A.Runner.Id == 0x60F; }, 40);
			for (int32 t = 0; t < 20; ++t) StepC(0, 0, SD2Pad::Left, 0);
			Check(M.B.Loco.Facing == 0, FString::Printf(TEXT("cage: walking while he climbs side 0 he turns to that wall (facing %03x, 000)"), M.B.Loco.Facing));
		}

		// ---- CPU vs CPU, The Rock vs The Undertaker, difficulty 1 (the recomp's option), 15 minutes: climbs (R1 at the ropes,
		// AI 0x4C with its stick mash every 4 ticks: speed 1), the other man's override 0x4D (to the wall, kicks: shakes and hits
		// knock the climber off), until one gets over the top: result 4 (recomp rec_cpu1: 26 climbs, 8+ knocked off, the
		// Undertaker escapes at clock 9019; 0x60F samples at speed 1: 87 of 89)
		{
			M.BFile = TEXT("TheUndertaker");
			Reset();
			M.BFile = TEXT("StoneCold");
			Stage(M.A, -1200, 0, 0xC00);
			Stage(M.B, 1200, 0, 0x400);
			FSD2AiShared Sh;
			Sh.Referee = &M.Ref;
			Sh.Setup = FSD2AiMatchSetup::FromRules(CageRules, 2);
			Sh.Rng.Index = 34;
			M.A.SharedRng = &Sh.Rng;
			M.B.SharedRng = &Sh.Rng;
			FSD2CpuController CA, CB;
			CA.Init(M.A, nullptr, 1);
			CB.Init(M.B, nullptr, 1);
			CA.SetShared(&Sh);
			CB.SetShared(&Sh);
			int32 Climbs = 0, Falls = 0, Shoves = 0, Tops = 0, Jumps = 0, Shakes = 0, Pulls = 0, ClimbTicks = 0;
			int32 Speed[4] = { 0, 0, 0, 0 };
			int32 Prev[2] = { -1, -1 };
			int32 PrevShake[4] = { 0, 0, 0, 0 };
			uint16 PrevA = 0, PrevB = 0;
			TMap<int32, int32> Starts;
			uint8 LastId[2] = { 0, 0 }, LastOvr[2] = { 0, 0 };
			int32 Tick = 0;
			for (; Tick < 27000 && M.Ref.Result == ESD2MatchResult::None; ++Tick)
			{
				const uint16 PadA = CA.Tick(0);
				const uint16 PadB = CB.Tick(0);
				StepC(PadA, PadA & ~PrevA, PadB, PadB & ~PrevB);
				Sh.EndFrame();
				PrevA = PadA;
				PrevB = PadB;
				FSD2Fighter* F[2] = { &M.A, &M.B };
				FSD2CpuController* Cs[2] = { &CA, &CB };
				for (int32 w = 0; w < 2; ++w)
				{
					const uint8 Id = Cs[w]->GetActionId();
					if (Id && Id != LastId[w]) ++Starts.FindOrAdd(Id);
					LastId[w] = Id;
					const uint8 Ov = Cs[w]->GetOverrideId();
					if (Ov == 0x4D && LastOvr[w] != 0x4D) ++Pulls;
					LastOvr[w] = Ov;
					const int32 Mo = F[w]->Runner.Id;
					if (Mo != Prev[w])
					{
						if (Mo == 0x611) ++Climbs;
						if (Mo == 0x614) ++Falls;
						if (Mo == 0x294 && (uint32)(Prev[w] - 0x60E) < 0xD) ++Shoves;
						if (Mo == 0x61A) ++Tops;
						if (Mo == 0x616) ++Jumps;
					}
					if (Mo == 0x60F)
					{
						++ClimbTicks;
						++Speed[FMath::Clamp(F[w]->ExtraSteps, 0, 3)];
					}
					Prev[w] = Mo;
				}
				for (int32 i = 0; i < 4; ++i)
				{
					Shakes += Cage.WallShake[i] == 59 && PrevShake[i] != 59;
					PrevShake[i] = Cage.WallShake[i];
				}
			}
			FString Hist;
			Starts.KeySort([](int32 L, int32 R) { return L < R; });
			for (const auto& KV : Starts) Hist += FString::Printf(TEXT("%x:%d "), KV.Key, KV.Value);
			Info(FString::Printf(TEXT("cage CPU match actions: %s"), *Hist));
			Info(FString::Printf(TEXT("cage CPU match: %d ticks, result %d (winner %d), climbs %d, knocked off %d (shoved %d), over the top %d, jumps %d, wall shakes %d, pull-down overrides %d, climb ticks %d at speed 0/1/2/3 %d/%d/%d/%d"),
				Tick, (int32)M.Ref.Result, M.Ref.Winner, Climbs, Falls, Shoves, Tops, Jumps, Shakes, Pulls, ClimbTicks, Speed[0], Speed[1], Speed[2], Speed[3]));
			Info(TEXT("cage CPU match recomp rec_cpu1: 26 climbs, knocked off mostly by shakes (the puller's kicks at the wall) and kicks, the escape (result 4) at clock 9019; 0x60F speed 1 in 87 of 89 samples"));
			Check(Climbs >= 5 && Falls >= 2 && Pulls > 0 && Shakes > 0 && M.Ref.Result == ESD2MatchResult::Special && Speed[1] > Speed[0] + Speed[2] + Speed[3],
				FString::Printf(TEXT("cage: CPU vs CPU - climbs %d, knocked off %d, pull-down overrides %d, shakes %d, escape (result %d), mash speed 1 mostly (%d of %d)"),
					Climbs, Falls, Pulls, Shakes, (int32)M.Ref.Result, Speed[1], ClimbTicks));
		}
	}
