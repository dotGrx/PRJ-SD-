// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// I QUIT tests (included inside the SD2CombatTest commandlet's test class; RE/i_quit_findings.md). Ground truth: the debug
// recomp on the raw disc, EXHIBITION > SPECIAL > I QUIT, COM vs COM The Rock vs The Undertaker (RE/tools/iquit_capture,
// rec_cpu1.jsonl / rec_cpu2.jsonl and the contact sheets in its shots/).

	/** the I QUIT match (rule row 32: C0 + C2): the rule bytes, the microphone (item type 8, slot 0) and its load spot, the
	 *  pick-up, Circle with it at a man down (FUN_80046D3C: 0x3ED at his head, 0x451 at his legs, a face-down man turned
	 *  over first), the roll at the holder's frame 0xA0 / 0xA5 (refused: he lies, the holder keeps the microphone; quit:
	 *  A7 2 -> result 5 GIVE UP!), what does not start it, no falls, and the CPU (fetches the microphone, holds it to him; a
	 *  CPU vs CPU match ends with "I quit") */
	void TestIQuitMatch(bool bLog)
	{
		FMatch M;
		static FSD2MatchRules IQuitRules;
		IQuitRules.Falls = ESD2FallRule::None;
		IQuitRules.bKnockOuts = false;
		IQuitRules.bRopeBreaks = false;
		IQuitRules.bRingOutCount = false;
		IQuitRules.bSubmissions = false;
		IQuitRules.bIQuit = true;
		FSD2Rng Rng;
		FSD2Weapon Mic(0x08);
		FSD2MotionLibrary::Get().EnsureLoaded();
		TArray<FName> Notes[2];
		int32 RollAt = -1;                                           // A's frame when his IQuitRoll fired (inside his Think)
		auto Reset = [&](const FSD2MatchRules* Rules)
		{
			M.Setup(-400, 400);
			M.RefRules = Rules;
			for (FSD2Fighter* F : { &M.A, &M.B })
			{
				F->Rules = Rules;
				F->Everyone = { &M.A, &M.B };
				F->SharedRng = &Rng;
			}
			Notes[0].Reset();
			Notes[1].Reset();
			RollAt = -1;
			M.A.OnNotify = [&](FName N, int32) { Notes[0].Add(N); if (N == TEXT("IQuitRoll")) RollAt = M.A.Runner.Frame; };
			M.B.OnNotify = [&](FName N, int32) { Notes[1].Add(N); };
			Mic = FSD2Weapon(0x08);
			Mic.Rng = &Rng;
			Mic.Slot = 0;
			M.Props.Insert(&Mic, 0);
		};
		auto PutMic = [&](int32 X, int32 Z, bool bRing)
		{
			Mic.Location = bRing ? 0 : 1;
			Mic.Start(0x5DC, Mic.Class);
			Mic.Place(X, Z, 0);
			Mic.GameFrame({});
		};
		// A at (-300, 0) facing -x picks up the microphone at his feet; B lies at (400, 0) (facing 0xC00 face up = A at his
		// head, 0x400 = at his legs; RE/reversal_findings.md, the ground counters' staging)
		auto Ready = [&](int32 BMotion, int32 BFacing, int32 BX = 400) -> bool
		{
			Reset(&IQuitRules);
			Stage(M.B, BX, 0, BFacing, BMotion, BMotion >= 0 ? 2000 : 0);
			Stage(M.A, -300, 0, 3072);
			PutMic(-300, 0, true);
			M.Step();
			M.Press(SD2Pad::R1);
			M.RunUntil([&] { return M.A.Carried() == &Mic && M.A.Runner.Id == 0x5DE; }, 90);
			for (int32 t = 0; t < 4; ++t) M.Step();
			if (BMotion >= 0) M.B.Stun = 2000;
			return M.A.Carried() == &Mic && M.A.Runner.Id == 0x5DE;
		};
		// ---- the rules: the menu's bytes for I QUIT (103, row 32) = the recomp's live block after the VS screen
		{
			const FSD2MatchRuleSetup R = SD2MenuMatch(TEXT("MT_IQuit"));
			Check(SD2SameRules(R.Rules, TEXT("0000000000000F000001000001000100000000000000000000000C")),
				FString::Printf(TEXT("iquit: I QUIT (103, row 32) -> bytes %s (recomp live: 0000000000000F000001000001000100000000000000000000000C)"), *SD2RuleBytes(R.Rules)));
			const FSD2AiMatchSetup Ai = FSD2AiMatchSetup::FromRules(IQuitRules, 2);
			Check(Ai.bIQuit && Ai.Falls == ESD2FallRule::None && !Ai.bCasket, TEXT("iquit: the AI reads C2 (and no falls) from the rules"));
		}

		// ---- the microphone: item type 8, class 1, R 200, one sphere, sounds 0x2B; the load spot pushed out of the apron box
		// (recomp: (-3600, 2520), resting 0x5DC var 1, flags 1)
		{
			Reset(&IQuitRules);
			Stage(M.A, 6000, -6000, 0);
			Stage(M.B, 6000, 6000, 0);
			PutMic(-3289, 2520, false);
			for (int32 t = 0; t < 4; ++t) M.Step();
			Check(Mic.Type == 8 && Mic.Class == 1 && Mic.BaseRadius == 200 && Mic.SphereA == 0 && Mic.HitSound == 0x2B && Mic.LandSound == 0x2B
				&& Mic.X == -3600 && Mic.Z == 2520 && Mic.Runner.Id == 0x5DC && Mic.Runner.Var == 1 && Mic.IsPickable() && Mic.IsMovable(),
				FString::Printf(TEXT("iquit: microphone type %d class %d R %d sounds %x/%x, (-3289, 2520) -> (%d, %d) (recomp -3600, 2520), %x var %d, pickable %d"),
					Mic.Type, Mic.Class, Mic.BaseRadius, Mic.HitSound, Mic.LandSound, Mic.X, Mic.Z, Mic.Runner.Id, Mic.Runner.Var, Mic.IsPickable()));
		}

		// ---- R1 picks it up (0xE1 / 0x5E4 var 1, the recomp's CPUs: 0x5E4 var 1 -> carry 0x5DE..0x5E2 var 1)
		{
			const bool bGot = Ready(0, 3072);
			Check(bGot && M.A.Runner.Var == 1 && Mic.GetState() == ESD2PropState::Carried,
				FString::Printf(TEXT("iquit: R1 picks the microphone up, carry idle 0x5DE var %d: %s"), M.A.Runner.Var, *M.A.DebugString()));
		}

		// ---- Circle with it at his head (face up): 0x3ED on both (A sel 0, B sel 1), his stun goes to 0; the microphone stays in
		// A's hand all through it; a healthy man refuses: nothing at frame 0xA0, he is left lying (0, then gets up), A back in
		// the carry idle 0x5DE with it (recomp clock 1586: 0x3ED, no result, 0x14 / 0x5DE after)
		{
			Ready(0, 3072);
			M.Press(SD2Pad::Circle);
			const bool bStart = M.A.Runner.Id == 0x3ED && M.A.Runner.Sel == 0 && M.A.Runner.Var == 0 && M.B.Runner.Id == 0x3ED && M.B.Runner.Sel == 1
				&& M.B.Stun == 0 && M.A.Carried() == &Mic && Mic.Carrier == &M.A;
			Check(bStart, FString::Printf(TEXT("iquit: Circle with the microphone at his head -> A %x sel %d, B %x sel %d (0x3ED / 0x3ED), his stun %d (0), still carried %d: %s | %s"),
				M.A.Runner.Id, M.A.Runner.Sel, M.B.Runner.Id, M.B.Runner.Sel, M.B.Stun, M.A.Carried() == &Mic, *M.A.DebugString(), *M.B.DebugString()));
			bool bKept = true;
			int32 End = -1;
			for (int32 t = 0; t < 260 && End < 0; ++t)
			{
				M.Step();
				bKept &= M.A.Carried() == &Mic || M.A.Runner.Id != 0x3ED;
				if (M.A.Runner.Id == 0x5DE) End = t;
			}
			const int32 RollFrame = RollAt;
			Check(bKept && RollFrame == 0xA0 && M.B.Decided == 0 && M.Ref.Result == ESD2MatchResult::None && End > 200 && M.A.Carried() == &Mic
				&& Mic.GetState() == ESD2PropState::Carried,
				FString::Printf(TEXT("iquit: refused - the roll at A frame %d (0xA0), B decided %d, result %d; A back to 0x5DE after %d frames (217) still holding it %d"),
					RollFrame, M.B.Decided, (int32)M.Ref.Result, End, M.A.Carried() == &Mic));
			const int32 Up = M.RunUntil([&] { return M.B.Runner.Id == 0x14 || M.B.Runner.Id == 0x16 || M.B.State == ESD2FighterState::Free; }, 120);
			Check(Up >= 0, FString::Printf(TEXT("iquit: the man who refused gets up (stun 0): %s"), *M.B.DebugString()));
		}

		// ---- at his legs: 0x451 (decided at its frame 0xA5)
		{
			Ready(0, 1024);
			M.Press(SD2Pad::Circle);
			Check(M.A.Runner.Id == 0x451 && M.B.Runner.Id == 0x451 && M.B.Runner.Sel == 1,
				FString::Printf(TEXT("iquit: Circle with the microphone at his legs -> %x / %x (0x451): %s"), M.A.Runner.Id, M.B.Runner.Id, *M.A.DebugString()));
			// beaten (every part at 0: four broken parts, the roll FUN_80050858(broken + 2) cannot miss with his stun power 20)
			for (int32 k = 0; k < 4; ++k) M.B.Hp[k] = 0;
			M.B.StunPower = 20;
			for (int32 t = 0; t < 230 && !M.B.Decided; ++t)
			{
				M.Step();
			}
			const int32 DecideFrame = M.B.Decided ? RollAt : -1;
			Check(DecideFrame == 0xA5 && M.B.Decided == 2 && M.B.DecidedBy == M.A.Index && M.Ref.Result == ESD2MatchResult::Submission
				&& M.Ref.Winner == M.A.Index && M.Ref.Loser == M.B.Index,
				FString::Printf(TEXT("iquit: \"I quit\" at A's 0x451 frame %d (0xA5, recomp clock 3652 + 165 = 3817): A7 %d by %d, result %d (5 GIVE UP!) winner %d"),
					DecideFrame, M.B.Decided, M.B.DecidedBy, (int32)M.Ref.Result, M.Ref.Winner));
			M.RunUntil([&] { return M.A.Runner.Id == 0x5DE; }, 120);
			Check(M.A.Runner.Id == 0x5DE && M.A.Carried() == &Mic && (M.B.Runner.Id == 0 || M.B.IsDown()),
				FString::Printf(TEXT("iquit: after it the holder plays 0x451 out to 0x5DE with the microphone, the loser lies (recomp: 0 / 0x5DE then WINNER): %s | %s"),
					*M.A.DebugString(), *M.B.DebugString()));
		}

		// ---- face down at his head: 0x3ED's 5C 0A turns him over first (0x41A), then 0x3ED at its frame 18; the microphone stays
		{
			Ready(1, 1024);
			M.Press(SD2Pad::Circle);                                 // 0x3ED starts in the frame's late step ..
			const bool bAsked = M.A.Runner.Id == 0x3ED;
			M.Step();                                                // .. and its first frame turns him over
			const int32 First = M.A.Runner.Id;
			const int32 Re = M.RunUntil([&] { return M.A.Runner.Id == 0x3ED; }, 40);
			Check(bAsked && First == 0x41A && Re >= 15 && Re <= 20 && M.B.Runner.Id == 0x3ED && M.A.Carried() == &Mic,
				FString::Printf(TEXT("iquit: face down at his head -> %x then 0x3ED %d frames later (18), still carried %d"), First, Re, M.A.Carried() == &Mic));
		}

		// ---- what does not start it: a standing man, a man 2100 away, no microphone (a plain ground grab), the microphone
		// outside an I QUIT match
		{
			Ready(-1, 3072);
			M.Press(SD2Pad::Circle);
			const bool bStand = M.A.Runner.Id != 0x3ED && M.A.Runner.Id != 0x451 && M.A.Carried() == &Mic;
			Ready(0, 3072, 1800);
			M.Press(SD2Pad::Circle);
			const bool bFar = M.A.Runner.Id != 0x3ED && M.A.Runner.Id != 0x451 && M.A.Carried() == &Mic;
			Reset(&IQuitRules);
			Stage(M.B, 400, 0, 3072, 0, 2000);
			Stage(M.A, -300, 0, 3072);
			PutMic(-3000, 2500, false);
			M.Step();
			M.Press(SD2Pad::Circle);
			M.Step();
			const int32 Plain = M.A.Runner.Id;
			static FSD2MatchRules SingleRules;
			Reset(&SingleRules);
			Stage(M.B, 400, 0, 3072, 0, 2000);
			Stage(M.A, -300, 0, 3072);
			PutMic(-300, 0, true);
			M.Step();
			M.Press(SD2Pad::R1);
			M.RunUntil([&] { return M.A.Carried() == &Mic && M.A.Runner.Id == 0x5DE; }, 90);
			M.B.Stun = 2000;
			M.Press(SD2Pad::Circle);
			const bool bNoRule = M.A.Runner.Id != 0x3ED && M.A.Runner.Id != 0x451;
			Check(bStand && bFar && Plain != 0x3ED && Plain != 0x451 && bNoRule,
				FString::Printf(TEXT("iquit: not started at a standing man %d, 2100 away %d, without the microphone (-> %x, a ground grab), outside I QUIT %d"),
					bStand, bFar, Plain, bNoRule));
		}

		// ---- no falls (B4 0): a pin hold is not counted, the pinned man's stun goes; no ring-out count (B7 0)
		{
			Reset(&IQuitRules);
			Stage(M.A, 0, 0, 0);
			Stage(M.B, 400, 0, 0, 0, 300);
			M.A.Partner = &M.B;
			M.A.Flags |= SD2Flags::PinHold;
			FSD2Referee R;
			R.Tick({ &M.A, &M.B }, IQuitRules);
			Check(R.State == 0 && M.B.Stun == 0, FString::Printf(TEXT("iquit: a pin is not counted (referee state %d, his stun %d)"), R.State, M.B.Stun));
			Stage(M.B, 4800, 3000, 0);
			M.A.Flags &= ~SD2Flags::PinHold;
			R.Tick({ &M.A, &M.B }, IQuitRules);
			Check(R.State == 0, TEXT("iquit: no ring-out count"));
		}

		// ---- the CPU with a man down and the microphone on the mat: Act_Pin under C2 -> 0x26 (fetch slot 0), R1, then the
		// I QUIT behaviour (FUN_800580CC) -> override 0x20 -> Circle at him (recomp rec_cpu1 ~1566..1586: 0xE1, 0x5E4 var 1, 0x3ED)
		{
			Reset(&IQuitRules);
			Stage(M.B, 600, 300, 0x800, 0, 400);
			Stage(M.A, -1200, -600, 0xC00);
			PutMic(-500, 900, true);
			FSD2AiShared Sh;
			Sh.Referee = &M.Ref;
			Sh.Setup = FSD2AiMatchSetup::FromRules(IQuitRules, 2);
			Sh.Rng.Index = 34;
			M.A.SharedRng = &Sh.Rng;
			M.B.SharedRng = &Sh.Rng;
			FSD2CpuController CA;
			CA.Init(M.A, nullptr, 2);
			CA.SetShared(&Sh);
			int32 GotT = -1, AskT = -1, AskId = 0;
			uint16 Prev = 0;
			for (int32 t = 0; t < 1200 && AskT < 0; ++t)
			{
				if (M.B.IsDown()) M.B.Stun = FMath::Max(M.B.Stun, 300);
				const uint16 Pad = CA.Tick(0);
				M.Step(Pad, Pad & ~Prev, 0, 0);
				Sh.EndFrame();
				Prev = Pad;
				if (GotT < 0 && M.A.Carried() == &Mic) GotT = t;
				if (M.A.Runner.Id == 0x3ED || M.A.Runner.Id == 0x451) { AskT = t; AskId = M.A.Runner.Id; }
			}
			Check(GotT >= 0 && AskT > GotT, FString::Printf(TEXT("iquit: the CPU fetches the microphone (tick %d) and holds it to the man down (%x at tick %d): %s"),
				GotT, AskId, AskT, *M.A.DebugString()));
		}

		// ---- CPU vs CPU, The Rock vs The Undertaker like the recomp (RE/tools/iquit_capture rec_cpu2: mic pick-ups at clock 77,
		// 836, 1170, 1576, 2949, 3639, swings 0x5E8 / 0x5E7; the Undertaker's 0x3ED at 1591 refused, his 0x451 at 3652 ->
		// "I quit" at 3817)
		{
			M.BFile = TEXT("TheUndertaker");
			Reset(&IQuitRules);
			M.BFile = TEXT("StoneCold");
			PutMic(-3289, 2520, false);
			Stage(M.A, -1200, 0, 0xC00);
			Stage(M.B, 1200, 0, 0x400);
			FSD2AiShared Sh;
			Sh.Referee = &M.Ref;
			Sh.Setup = FSD2AiMatchSetup::FromRules(IQuitRules, 2);
			Sh.Rng.Index = 34;
			M.A.SharedRng = &Sh.Rng;
			M.B.SharedRng = &Sh.Rng;
			Mic.Rng = &Sh.Rng;
			FSD2CpuController CA, CB;
			CA.Init(M.A, nullptr, 2);
			CB.Init(M.B, nullptr, 2);
			CA.SetShared(&Sh);
			CB.SetShared(&Sh);
			int32 Carries = 0, Asks = 0, Swings = 0, Pins = 0, Tick = 0, FirstAsk = -1;
			bool bWasCarry[2] = { false, false }, bWasAsk[2] = { false, false }, bWasSwing[2] = { false, false };
			uint16 PrevA = 0, PrevB = 0;
			int32 LoserMotion = -1, WinnerMotion = -1;
			for (; Tick < 40000 && M.Ref.Result == ESD2MatchResult::None; ++Tick)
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
					const bool bCarry = F[w]->Carried() == &Mic;
					Carries += bCarry && !bWasCarry[w];
					bWasCarry[w] = bCarry;
					const bool bAsk = (F[w]->Runner.Id == 0x3ED || F[w]->Runner.Id == 0x451) && F[w]->Runner.Sel == 0;
					Asks += bAsk && !bWasAsk[w];
					if (bAsk && FirstAsk < 0) FirstAsk = Tick;
					bWasAsk[w] = bAsk;
					const bool bSwing = F[w]->Runner.Id >= 0x5E7 && F[w]->Runner.Id <= 0x5EB;
					Swings += bSwing && !bWasSwing[w];
					bWasSwing[w] = bSwing;
					Pins += (F[w]->Flags & 0xC00) == 0x800;
				}
			}
			if (M.Ref.Loser >= 0)
			{
				LoserMotion = (M.Ref.Loser == M.A.Index ? M.B : M.A).Runner.Id;
				WinnerMotion = (M.Ref.Loser == M.A.Index ? M.B : M.A).Runner.Id;
				LoserMotion = (M.Ref.Loser == M.A.Index ? M.A : M.B).Runner.Id;
			}
			Info(FString::Printf(TEXT("iquit CPU match: %d ticks, result %d winner %d (in %x) loser in %x, mic pick-ups %d, asks %d (first at %d), swings %d, pin-hold frames %d (recomp rec_cpu2: 3817 ticks, 6 pick-ups, 2 asks, 5 swings)"),
				Tick, (int32)M.Ref.Result, M.Ref.Winner, WinnerMotion, LoserMotion, Carries, Asks, FirstAsk, Swings, Pins));
			Check(M.Ref.Result == ESD2MatchResult::Submission && (WinnerMotion == 0x3ED || WinnerMotion == 0x451) && Carries > 0 && Asks > 0,
				FString::Printf(TEXT("iquit: CPU vs CPU - the microphone is fetched (%d pick-ups) and held out (%d times) until he quits (result %d, winner in %x)"),
					Carries, Asks, (int32)M.Ref.Result, WinnerMotion));
		}
		M.Props.Remove(&Mic);
	}
