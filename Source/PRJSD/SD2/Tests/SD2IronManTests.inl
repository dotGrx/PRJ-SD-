// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// IRON MAN and SLOBBER KNOCKER tests (included inside the SD2CombatTest commandlet's test class;
// RE/ironman_slobberknocker_findings.md). Ground truth: the debug recomp on the raw disc, EXHIBITION > SPECIAL > IRON MAN >
// SINGLE > COM vs COM (The Rock vs The Undertaker) and SLOBBER KNOCKER (The Rock), RE/tools/ironman_capture (rec_iron1,
// rec_slob1, watch_slobelim.json, the GP0 dumps and the contact sheets in its shots/).

	/** IRON MAN (BF + CB) and SLOBBER KNOCKER (CB + CC): the menus' rule bytes, a fall scoring while the match goes on (the
	 *  60-frame fall message and its calls, the decision bells), count-out / double count-out / CA holder falls, TIME-UP by
	 *  the most falls or a draw; CC: the beaten opponent out (A6 4, no result), his walk to the ropes and roll-out, NOW
	 *  LOADING, the next opponent's run-in from the aisle, the picker, the quarter hp; CPU vs CPU matches of both */
	void TestIronManSlobber(bool bLog)
	{
		const USD2MatchTypeData* SlobType = USD2MatchTypeData::FindByName(TEXT("MT_SlobberKnocker"));
		const USD2SlobberFeature* Slobber = SlobType ? SlobType->FindFeature<USD2SlobberFeature>() : nullptr;
		if (!Slobber)
		{
			Check(false, TEXT("slobber: the match type with its feature"));
			return;
		}

		// ---- the menu's bytes = the recomp's live blocks (0x800808B4 in the match)
		{
			const FSD2MatchRules Iron = SD2MenuMatch(TEXT("MT_IronMan")).Rules;
			const FSD2MatchRules IronRef = SD2MenuMatch(TEXT("MT_IronMan_SpecialReferee")).Rules;
			const FSD2MatchRules Slob = SD2MenuMatch(TEXT("MT_SlobberKnocker")).Rules;
			Check(SD2SameRules(Iron, TEXT("0101010100010F0000010001000000000000000000000001000000")),
				FString::Printf(TEXT("ironman: IRON MAN SINGLE (104, row 37) -> bytes %s (recomp live: 0101010100010F0000010001000000000000000000000001000000: BF, CB)"), *SD2RuleBytes(Iron)));
			Check(SD2SameRules(IronRef, TEXT("0100010100000F0000010001000000000000000000000001000000")),
				FString::Printf(TEXT("ironman: IRON MAN SPECIAL REFEREE (104 / 1, row 38) -> bytes %s (recomp live: 0100010100000F0000010001000000000000000000000001000000)"), *SD2RuleBytes(IronRef)));
			Check(SD2SameRules(Slob, TEXT("0101010100010A0001000000000000000000000000000001010000")),
				FString::Printf(TEXT("ironman: SLOBBER KNOCKER (108, row 39) -> bytes %s (recomp live: 0101010100010A0001000000000000000000000000000001010000: BC, CB, CC, 10 min)"), *SD2RuleBytes(Slob)));
		}

		static FSD2MatchRules IronRules;
		IronRules.Falls = ESD2FallRule::InTheRing;
		IronRules.bFallsScore = true;
		IronRules.bContinuous = true;
		static FSD2MatchRules SlobRules;
		SlobRules.Falls = ESD2FallRule::InTheRing;
		SlobRules.bNoExits = true;
		SlobRules.bContinuous = true;
		SlobRules.bSlobber = true;
		TArray<int32> Snd;
		auto Count = [&](int32 Id) { int32 N = 0; for (int32 S : Snd) N += S == Id; return N; };

		// ---- IRON MAN: a pinfall scores for the winner, the message plays over the running match, nothing is reset
		{
			FMatch M;
			M.Setup(-400, 400);
			FSD2ContinuousMatch Cm;
			Cm.OnSound = [&](int32 Id, int32) { Snd.Add(Id); };
			M.Ref.Continuous = &Cm;
			M.RefRules = &IronRules;
			M.A.Rules = M.B.Rules = &IronRules;
			M.B.Decide(3, 0);
			M.Step();
			Check(M.Ref.Result == ESD2MatchResult::Pinfall && M.Ref.Winner == 0, FString::Printf(TEXT("ironman: B pinned -> the referee's result 1 for A (result %d winner %d)"), (int32)M.Ref.Result, M.Ref.Winner));
			const int32 AX = M.A.Loco.X, BX = M.B.Loco.X;
			FSD2DecisionBell Bell;
			Bell.Ring();
			const bool bScored = Cm.ScoreFall(M.Ref, { &M.A, &M.B }, IronRules);
			Check(bScored && Cm.Falls[0] == 1 && Cm.Falls[1] == 0 && M.Ref.Result == ESD2MatchResult::None && M.B.Decided == 0 && Cm.Msg == 0 && Cm.Kind == ESD2MatchResult::Pinfall
				&& M.A.Loco.X == AX && M.B.Loco.X == BX,
				FString::Printf(TEXT("ironman: the fall scores (falls %d / %d), the result and A7 go back to 0, the message starts (kind %d), nobody moves"), Cm.Falls[0], Cm.Falls[1], (int32)Cm.Kind));
			Snd.Reset();
			int32 Shown = 0, Call = -1, Bell0 = -1;
			for (int32 f = 0; f < 70; ++f)
			{
				Bell.Tick([&](const FSD2TimedSound& S) { Snd.Add(S.Sound); });
				const int32 N = Snd.Num();
				Cm.TickMessage();
				Shown += Cm.GetPictures().Num() > 0;
				if (Snd.Num() > N && Snd.Last() == 0x80) Call = f;
				if (Snd.Num() > N && Snd.Last() == 0x2F && Bell0 < 0) Bell0 = f;
			}
			Check(Shown == 60 && Cm.Msg == -1 && Bell0 == 0 && Call == 29 && Count(0x80) == 1 && Count(0x19) == 3,
				FString::Printf(TEXT("ironman: FUN_800182A8 - 0x2F at its frame 0 (%d), FALL shown 60 frames (%d), the call 0x80 at a0 30 = its 30th tick (%d), the decision's 3 bells (%d)"),
					Bell0, Shown, Call, Count(0x19)));
			// a KO: 0x82 at the message's frame 1, 0x31 at 30; a submission: 0x83 at 10, 0x2F at 30
			for (const int32 How : { 1, 2 })
			{
				M.A.Decide(How, 1);
				M.Step();
				Cm.ScoreFall(M.Ref, { &M.A, &M.B }, IronRules);
				Snd.Reset();
				for (int32 f = 0; f < 70; ++f) Cm.TickMessage();
				const bool bOk = How == 1 ? (Cm.Kind == ESD2MatchResult::KnockOut && Count(0x82) == 1 && Count(0x31) == 1) : (Cm.Kind == ESD2MatchResult::Submission && Count(0x83) == 1 && Count(0x2F) == 2);
				Check(bOk && Cm.Falls[1] == How, FString::Printf(TEXT("ironman: A7 %d -> kind %d with its calls, B's falls %d"), How, (int32)Cm.Kind, Cm.Falls[1]));
			}
			// count-out: result 3 scores for the man in the ring; a double count-out (7) scores nothing
			M.Ref.Result = ESD2MatchResult::RingOut;
			M.Ref.Winner = 0;
			Cm.ScoreFall(M.Ref, { &M.A, &M.B }, IronRules);
			const int32 F0 = Cm.Falls[0];
			M.Ref.Result = ESD2MatchResult::DoubleCountOut;
			M.Ref.Winner = 1;
			Cm.ScoreFall(M.Ref, { &M.A, &M.B }, IronRules);
			Check(F0 == 2 && Cm.Falls[0] == 2 && Cm.Falls[1] == 2 && Cm.Kind == ESD2MatchResult::DoubleCountOut, FString::Printf(TEXT("ironman: ring-out scores (%d), a double count-out does not (%d / %d)"), F0, Cm.Falls[0], Cm.Falls[1]));
			// TIME-UP: FUN_800196C8 - the most falls wins, a tie is a draw (-1)
			Check(Cm.FallsLeader() == -1, TEXT("ironman: 2 - 2 at TIME-UP is a draw"));
			++Cm.Falls[1];
			Check(Cm.FallsLeader() == 1, TEXT("ironman: 2 - 3 at TIME-UP: slot 1 wins"));
			Check(!Cm.ScoreFall(M.Ref, { &M.A, &M.B }, IronRules) || M.Ref.Result == ESD2MatchResult::None, TEXT("ironman: nothing to score without a result"));
			M.Ref.Result = ESD2MatchResult::TimeUp;
			Check(!Cm.ScoreFall(M.Ref, { &M.A, &M.B }, IronRules) && M.Ref.Result == ESD2MatchResult::TimeUp, TEXT("ironman: TIME-UP is not a fall (the caller ends the match)"));
			// CA (TIME LIMIT TITLE): the winner of a fall is the only holder
			FSD2MatchRules Title = IronRules;
			Title.bFallsScore = false;
			Title.bTitleHolder = true;
			M.Ref.Result = ESD2MatchResult::Pinfall;
			M.Ref.Winner = 1;
			Cm.ScoreFall(M.Ref, { &M.A, &M.B }, Title);
			Check(Cm.Falls[0] == 0 && Cm.Falls[1] == 1 && Cm.FallsLeader() == 1, TEXT("ironman: CA - a fall makes its winner the holder (0x800963B4 = 1 for him, 0 for the rest)"));
		}

		// ---- SLOBBER KNOCKER: the beaten opponent is out (FUN_8004F1B0 under CC), walks to his ropes and rolls out
		{
			FMatch M;
			M.Setup(-400, 400);
			FSD2ContinuousMatch Cm;
			Cm.OnSound = [&](int32 Id, int32) { Snd.Add(Id); };
			M.Ref.Continuous = &Cm;
			M.RefRules = &SlobRules;
			for (FSD2Fighter* F : { &M.A, &M.B })
			{
				F->Rules = &SlobRules;
				F->Everyone = { &M.A, &M.B };
			}
			M.A.TargetSlot = 1;
			M.B.TargetSlot = 0;
			// the recomp (rec_slob1 frame 10390..10496): KO'd lying near (-157, -751), up with 0x14, 0x46 to z -2406, 0x75 (z -2280)
			Stage(M.B, -157, -900, 0, 0, 0, 0);
			M.Step();
			M.B.Decide(1, 0);
			Snd.Reset();
			M.Step();
			Check(M.Ref.Result == ESD2MatchResult::None && M.B.MatchRole == 4 && M.B.Stun == 0 && Cm.Falls[0] == 1 && Cm.Msg == 0 && Cm.Kind == ESD2MatchResult::KnockOut
				&& M.A.Opponent == nullptr && M.B.Opponent == &M.A,
				FString::Printf(TEXT("slobber: the opponent's KO is no result (%d): A6 4, stun 0, wins %d, message kind %d, the player has no target (%d), he targets the player (%d)"),
					(int32)M.Ref.Result, Cm.Falls[0], (int32)Cm.Kind, M.A.Opponent != nullptr, M.B.Opponent == &M.A));
			TArray<int32> Seq;
			int32 RollZ = 0, WalkZ = 0, RollFacing = -1, ZAtRollF7 = 0, OutTick = -1, DecidedAtRoll = -1;
			for (int32 t = 0; t < 400 && OutTick < 0; ++t)
			{
				M.Step();
				if (Seq.Num() == 0 || Seq.Last() != M.B.Runner.Id) Seq.Add(M.B.Runner.Id);
				if (M.B.Runner.Id == 0x46) WalkZ = M.B.Loco.Z;
				if (M.B.Runner.Id == 0x75 && RollFacing < 0)
				{
					RollZ = M.B.Loco.Z;
					RollFacing = M.B.Loco.Facing;
					DecidedAtRoll = M.B.Decided;
				}
				if (M.B.Runner.Id == 0x75 && M.B.Runner.Frame == 7) ZAtRollF7 = M.B.Loco.Z;
				if (M.B.Location == 1) OutTick = t;
				if (bLog) Info(FString::Printf(TEXT("t=%3d B: %s"), t, *M.B.DebugString()));
			}
			const int32 I14 = Seq.Find(0x14), I46 = Seq.Find(0x46), I75 = Seq.Find(0x75);
			Check(I14 != INDEX_NONE && I46 > I14 && I75 > I46 && Seq.Find(0xE0) == INDEX_NONE,
				FString::Printf(TEXT("slobber: he gets up (0x14, no roll), walks (0x46) and rolls out (0x75): %s"), *FString::JoinBy(Seq, TEXT(" "), [](int32 V) { return FString::Printf(TEXT("%x"), V); })));
			Check(OutTick > 0 && RollFacing == 0 && DecidedAtRoll == 0 && WalkZ <= -2350 && WalkZ >= -2700 && FMath::Abs(ZAtRollF7 + 2280) <= 40,
				FString::Printf(TEXT("slobber: to side A4 0 (-z), facing 0 (%d), walked to z %d (recomp -2406 at the last sample), the roll with A7 cleared (%d), its frame 7 at z %d (recomp -2280), out (A5 1) after %d ticks"),
					RollFacing, WalkZ, DecidedAtRoll, ZAtRollF7, OutTick));
			// NOW LOADING: (A5 1, A6 4) -> 3; 2 and 1 drawn; the next opponent loads on the 4th frame
			bool bLoad[4];
			int32 Stages[4];
			for (int32 k = 0; k < 4; ++k)
			{
				bLoad[k] = Cm.TickLoading(&M.B);
				Stages[k] = Cm.Loading;
			}
			Check(!bLoad[0] && Stages[0] == 3 && !bLoad[1] && Stages[1] == 2 && !bLoad[2] && Stages[2] == 1 && bLoad[3] && Stages[3] == 0,
				FString::Printf(TEXT("slobber: the countdown 3 / 2 / 1 / load (%d %d %d %d, load %d %d %d %d)"), Stages[0], Stages[1], Stages[2], Stages[3], bLoad[0], bLoad[1], bLoad[2], bLoad[3]));
			// the message is cut by the countdown
			Cm.Msg = 5;
			Cm.Loading = 2;
			Cm.TickMessage();
			Check(Cm.Msg == -1, TEXT("slobber: NOW LOADING cuts the fall message"));
			Cm.Loading = 0;
			// the player's decision ends the match (the next opponent is in by then: with one man left nothing is decided)
			M.B.MatchRole = 0;
			M.A.Decide(3, 1);
			M.Step();
			Check(M.Ref.Result == ESD2MatchResult::Pinfall && M.Ref.Loser == 0, TEXT("slobber: the player's own decision is the result"));
		}

		// ---- the next opponent (FUN_80019734): from the aisle (0, 0x2904) on the floor, 0x36 then the run, the pad ignored for
		// 0x46 frames, slides in at the apron (0x74). Recomp (watch_slobelim.json): tick 10 z 9380, 32 z 5700, 44 z 3940; 0x74 z 3460
		{
			FMatch M;
			M.Setup(-1200, 1200);
			for (FSD2Fighter* F : { &M.A, &M.B })
			{
				F->Rules = &SlobRules;
				F->Everyone = { &M.A, &M.B };
			}
			M.RefRules = &SlobRules;
			Slobber->SetUp(M.B);
			Check(M.B.Hp[0] == 30 && M.B.HpMax[3] == 30, FString::Printf(TEXT("slobber: the opponent's hp is a quarter (%d, recomp 30)"), M.B.Hp[0]));
			Slobber->Arrival.BringIn(M.B, FSD2AisleEnd(), Slobber->StartSpecials, Slobber->MaxSpecials, FSD2Fighter(M.B));
			Check(M.B.Runner.Id == 0x36 && M.B.Location == 1 && M.B.Loco.Z == 0x2904 && M.B.EntryTimer == 0x46 && M.B.Loco.RunLock == 0x37
				&& (M.B.BaseFlags & 0x401005) == 0x401005,
				FString::Printf(TEXT("slobber: the entrant at z 0x2904 on the floor in 0x36, timer 0x46, lock 0x37 (%s)"), *M.B.DebugString()));
			int32 Z10 = 0, Z32 = 0, Z44 = 0, EnterTick = -1, EnterZ = 0, InTick = -1, Strikes = 0, TimerZeroTick = -1;
			uint32 FlagsAtZero = 0;
			for (int32 t = 1; t <= 120; ++t)
			{
				const uint16 Pad = (t & 1) ? (SD2Pad::Cross | SD2Pad::Square) : 0;      // pressed while the timer runs: ignored
				M.Step(0, 0, Pad, Pad);
				if (t == 10) Z10 = M.B.Loco.Z;
				if (t == 32) Z32 = M.B.Loco.Z;
				if (t == 44) Z44 = M.B.Loco.Z;
				if (M.B.Runner.Id == 0x74 && EnterTick < 0) { EnterTick = t; EnterZ = M.B.Loco.Z; }
				if (EnterTick > 0 && M.B.Location == 0 && InTick < 0) InTick = t;
				if (M.B.EntryTimer == 0 && TimerZeroTick < 0) { TimerZeroTick = t; FlagsAtZero = M.B.BaseFlags; }
				if (M.B.EntryTimer > 0 && ((uint32)(M.B.Runner.Id - 3000) < 1000 || M.B.Runner.Id == 0xDE)) ++Strikes;
				if (bLog) Info(FString::Printf(TEXT("t=%3d B: %s timer %d lock %d"), t, *M.B.DebugString(), M.B.EntryTimer, M.B.Loco.RunLock));
			}
			Check(FMath::Abs(Z10 - 9380) <= 160 && FMath::Abs(Z32 - 5700) <= 160 && FMath::Abs(Z44 - 3940) <= 160,
				FString::Printf(TEXT("slobber: the run-in at 160 a frame - z %d / %d / %d at ticks 10 / 32 / 44 (recomp 9380 / 5700 / 3940)"), Z10, Z32, Z44));
			Check(EnterTick > 0 && FMath::Abs(EnterZ - 3460) <= 200 && InTick > 0,
				FString::Printf(TEXT("slobber: he slides in at the apron (0x74 at tick %d, z %d; recomp z 3460) and is in the ring at tick %d"), EnterTick, EnterZ, InTick));
			Check(TimerZeroTick == 0x46 && (FlagsAtZero & 0x401004) == 0 && Strikes == 0,
				FString::Printf(TEXT("slobber: the pad is ignored for 0x46 frames (%d strikes / blocks), then 0x401004 leaves B0 (tick %d, B0 %08x)"), Strikes, TimerZeroTick, FlagsAtZero));
		}

		// ---- FUN_800165BC: never the two cut wrestlers (7 / 0x22) or the player, each once until all are sent, then everybody
		// can come again
		{
			FSD2Rng Rng;
			Rng.Index = 0x5A;
			TArray<int32> All;
			for (int32 c = 0; c < 0x44; ++c)
			{
				if (c != 7 && c != 0x22) All.Add(c);
			}
			TSet<int32> Sent;
			TSet<int32> Seen;
			bool bBad = false, bRepeat = false;
			for (int32 k = 0; k < 65; ++k)
			{
				const int32 Id = FSD2ContinuousMatch::PickOpponent(Rng, Sent, 0, All);
				bBad |= Id < 0 || Id >= 0x44 || Id == 7 || Id == 0x22 || Id == 0;
				bRepeat |= Seen.Contains(Id);
				Seen.Add(Id);
			}
			Check(!bBad && !bRepeat && Seen.Num() == 65, FString::Printf(TEXT("slobber: 65 picks, every character but 0 / 7 / 0x22 once (%d distinct, bad %d)"), Seen.Num(), bBad));
			const int32 Next = FSD2ContinuousMatch::PickOpponent(Rng, Sent, 0, All);
			Check(Next > 0 && Next < 0x44 && Next != 7 && Next != 0x22, FString::Printf(TEXT("slobber: all sent -> everybody can come again (%d)"), Next));
			// a smaller roster: only its wrestlers come
			TSet<int32> Sent2;
			const TArray<int32> Few = { 0, 1, 2, 3, 10, 12, 28 };
			TArray<int32> Picks;
			for (int32 k = 0; k < 12; ++k)
			{
				Picks.Add(FSD2ContinuousMatch::PickOpponent(Rng, Sent2, 0, Few));
			}
			bool bOnlyFew = true;
			for (int32 P : Picks) bOnlyFew &= Few.Contains(P) && P != 0;
			TSet<int32> First6;
			for (int32 k = 0; k < 6; ++k) First6.Add(Picks[k]);
			Check(bOnlyFew && First6.Num() == 6, FString::Printf(TEXT("slobber: a roster of seven, the player excluded, 6 different before a repeat: %s"),
				*FString::JoinBy(Picks, TEXT(" "), [](int32 V) { return FString::FromInt(V); })));
			// FUN_800196C8 on all zeros: a draw
			FSD2ContinuousMatch Z;
			Check(Z.FallsLeader() == -1, TEXT("ironman: 0 - 0 is a draw"));
		}

		// ---- CPU vs CPU IRON MAN, 10 minutes (The Rock vs The Undertaker; recomp rec_iron1: 4 - 4 after 18287 ticks of 15 minutes)
		{
			FMatch M;
			M.BFile = TEXT("TheUndertaker");
			M.Setup(-1200, 1200);
			M.BFile = TEXT("StoneCold");
			FSD2ContinuousMatch Cm;
			M.Ref.Continuous = &Cm;
			M.RefRules = &IronRules;
			M.A.Rules = M.B.Rules = &IronRules;
			FSD2AiShared Sh;
			Sh.Referee = &M.Ref;
			Sh.Setup = FSD2AiMatchSetup::FromRules(IronRules, 2);
			Sh.Rng.Index = 34;
			M.A.SharedRng = M.B.SharedRng = &Sh.Rng;
			FSD2CpuController CA, CB;
			CA.Init(M.A, nullptr, 2);
			CB.Init(M.B, nullptr, 2);
			CA.SetShared(&Sh);
			CB.SetShared(&Sh);
			uint16 PrevA = 0, PrevB = 0;
			int32 Clock = 0, Falls = 0, StuckAfterFall = 0, LastFall = -1;
			const int32 Limit = 10 * 1800;
			for (; Clock < Limit; ++Clock)
			{
				const uint16 PadA = CA.Tick(0);
				const uint16 PadB = CB.Tick(0);
				M.Step(PadA, PadA & ~PrevA, PadB, PadB & ~PrevB);
				Sh.EndFrame();
				PrevA = PadA;
				PrevB = PadB;
				Cm.TickMessage();
				if (M.Ref.Result != ESD2MatchResult::None)
				{
					Cm.ScoreFall(M.Ref, { &M.A, &M.B }, IronRules);
					++Falls;
					LastFall = Clock;
				}
				// nobody may be left lying for good after a fall (A7 cleared: both get up again)
				if (LastFall >= 0 && Clock - LastFall == 900 && (M.A.Decided || M.B.Decided))
				{
					++StuckAfterFall;
				}
			}
			Info(FString::Printf(TEXT("ironman CPU match: 10 minutes, %d falls: %d - %d, TIME-UP -> %d"), Falls, Cm.Falls[0], Cm.Falls[1], Cm.FallsLeader()));
			Check(Falls >= 1 && Cm.Falls[0] + Cm.Falls[1] == Falls && StuckAfterFall == 0,
				FString::Printf(TEXT("ironman: CPU vs CPU - falls are scored and the match goes on (%d falls, %d - %d)"), Falls, Cm.Falls[0], Cm.Falls[1]));
		}

		// ---- CPU vs CPU SLOBBER KNOCKER: the player's CPU beats opponents, each walks out and the next runs in. Several matches
		// from different starts of the random table (the player's CPU may well lose to the first man)
		int32 AllWins = 0, AllLoads = 0, AllRunIns = 0;
		FString Matches;
		bool bRules = true;
		for (int32 Seed = 77; Seed < 77 + 16; ++Seed)
		{
			FMatch M;
			M.Setup(-1200, 1200);
			FSD2ContinuousMatch Cm;
			M.Ref.Continuous = &Cm;
			M.RefRules = &SlobRules;
			FSD2AiShared Sh;
			Sh.Referee = &M.Ref;
			Sh.Setup = FSD2AiMatchSetup::FromRules(SlobRules, Slobber->Difficulty);
			Sh.Rng.Index = Seed;
			FSD2CpuController CA;
			TUniquePtr<FSD2CpuController> CB = MakeUnique<FSD2CpuController>();
			auto Wire = [&](FSD2Fighter& F, int32 Slot)
			{
				F.Rules = &SlobRules;
				F.Everyone = { &M.A, &M.B };
				F.TargetSlot = 1 - Slot;
				F.SharedRng = &Sh.Rng;
				F.Referee = &M.Ref;
				Slobber->SetUp(F);
			};
			Wire(M.A, 0);
			Wire(M.B, 1);
			CA.Init(M.A, nullptr, 1);
			CB->Init(M.B, nullptr, 1);
			CA.SetShared(&Sh);
			CB->SetShared(&Sh);
			const TCHAR* Files[3] = { TEXT("TheUndertaker"), TEXT("TripleH"), TEXT("KurtAngle") };
			int32 Loads = 0, Eliminations = 0, WalkOuts = 0, RunIns = 0, Clock = 0;
			bool bWasOut = false;
			uint16 PrevA = 0, PrevB = 0;
			for (; Clock < 10 * 1800 && M.Ref.Result == ESD2MatchResult::None; ++Clock)
			{
				const uint16 PadA = CA.Tick(0);
				const uint16 PadB = CB->Tick(0);
				M.Step(PadA, PadA & ~PrevA, PadB, PadB & ~PrevB);
				Sh.EndFrame();
				PrevA = PadA;
				PrevB = PadB;
				const bool bOut = M.B.MatchRole == 4;
				Eliminations += bOut && !bWasOut;
				WalkOuts += bOut && M.B.Runner.Id == 0x75 && M.B.Runner.Frame == 1;
				bWasOut = bOut;
				if (Cm.TickLoading(&M.B))
				{
					// FUN_80019734 (the game mode's ReplaceOpponent): a new character in slot 1, running in from the aisle
					const FSD2Fighter Before = M.B;
					M.B = FSD2Fighter();
					M.B.Index = 1;
					SD2LoadWrestler(M.B, Files[Loads % 3]);
					M.B.Opponent = &M.A;
					M.B.Ring = &M.Ring;
					M.B.Props = &M.Props;
					M.B.Init(0, 0x2904, 0);
					Wire(M.B, 1);
					Slobber->Arrival.BringIn(M.B, FSD2AisleEnd(), Slobber->StartSpecials, Slobber->MaxSpecials, Before);
					M.A.ResolveTarget();
					M.B.ResolveTarget();
					CB = MakeUnique<FSD2CpuController>();
					CB->Init(M.B, nullptr, 1);
					CB->SetShared(&Sh);
					PrevB = 0;
					++Loads;
				}
				RunIns += M.B.Runner.Id == 0x74 && M.B.Runner.Frame == 1 && M.B.EntryTimer > 0;
				Cm.TickMessage();
			}
			// every fall of the opponent sends him out once; the next one is loaded unless the match ended meanwhile
			bRules &= Eliminations == Cm.Falls[0] && Loads >= Eliminations - 1 && Loads <= Eliminations && RunIns <= Loads
				&& (M.Ref.Result != ESD2MatchResult::None || Clock == 10 * 1800) && WalkOuts >= Loads;
			AllWins += Cm.Falls[0];
			AllLoads += Loads;
			AllRunIns += RunIns;
			Matches += FString::Printf(TEXT(" [%d: %d ticks, wins %d, out %d, rolled out %d, loads %d, run-ins %d, result %d]"), Seed, Clock,
				Cm.Falls[0], Eliminations, WalkOuts, Loads, RunIns, (int32)M.Ref.Result);
		}
		Check(bRules && AllWins >= 2 && AllLoads >= 1 && AllRunIns >= 1,
			FString::Printf(TEXT("slobber: CPU vs CPU - beaten opponents walk out and the next runs in (16 matches: %d wins, %d loads, %d run-ins):%s"),
				AllWins, AllLoads, AllRunIns, *Matches));
	}
