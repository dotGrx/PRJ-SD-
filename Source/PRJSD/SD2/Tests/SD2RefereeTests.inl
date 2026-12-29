// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// SPECIAL REFEREE tests (included inside the SD2CombatTest commandlet's anonymous namespace; RE/special_referee_findings.md).
// Ground truth: RE/dumps/special_ref (the debug recomp on the raw disc): exp_e1 / e2 / e3 / e4 staged experiments (the player as
// the referee / attacking him), cap/demo_1.jsonl (ONE REFEREE) and cap/demo_2.jsonl (TWO REFEREES) tick-exact CPU matches.

	/** three (or four) wrestlers stepping like a match (FSD2ObjectPass), slot order; slot 2 (and 3) the special referee */
	struct FRefMatch
	{
		FSD2Fighter W[4];
		int32 N = 3;
		FSD2RingSim Ring;
		FSD2Referee Ref;
		FSD2ObjectPass Pass;
		FSD2MatchRules Rules;
		TArray<int32> Sounds;
		TArray<FSD2Prop*> Props;
		FString Files[4] = { TEXT("TheRock"), TEXT("StoneCold"), TEXT("TripleH"), TEXT("KurtAngle") };

		TArray<FSD2Fighter*> All()
		{
			TArray<FSD2Fighter*> R;
			for (int32 i = 0; i < N; ++i) R.Add(&W[i]);
			return R;
		}

		/** row 28 (ONE REFEREE) / 29 (TWO): falls in the ring, no KO, rope breaks, ring-out count 10, no GIVE UP */
		bool Setup(int32 InN = 3)
		{
			N = InN;
			Rules = FSD2MatchRules();
			Rules.Falls = ESD2FallRule::InTheRing;
			Rules.bKnockOuts = false;
			Rules.bRopeBreaks = true;
			Rules.bRingOutCount = true;
			Rules.bSubmissions = false;
			Ring = FSD2RingSim();
			Ref.Reset();
			Ref.OnSound = [this](int32 Id, int32) { Sounds.Add(Id); };
			Pass = FSD2ObjectPass();
			Sounds.Reset();
			static const int32 Spots[4][3] = { { -1200, 0, 3072 }, { 1200, 0, 1024 }, { 0, 1200, 0 }, { 0, -1200, 2048 } };   // 0x800809F4
			static const int32 TeamsOne[4] = { 0, 1, 2, 2 };
			static const int32 TeamsTwo[4] = { 0, 1, 0, 1 };
			for (int32 i = 0; i < N; ++i)
			{
				W[i] = FSD2Fighter();
				W[i].Index = i;
				if (!SD2LoadWrestler(W[i], Files[i]))
				{
					return false;
				}
				W[i].OnSound = [this](int32 Id, int32) { Sounds.Add(Id); };
				W[i].Ring = &Ring;
				W[i].Rules = &Rules;
				W[i].Props = &Props;
				W[i].Referee = &Ref;
				W[i].Team = N == 4 ? TeamsTwo[i] : TeamsOne[i];
				W[i].ControlType = i >= 2 ? ESD2MatchRole::Referee : ESD2MatchRole::Wrestler;
				W[i].MatchRole = i >= 2 ? 1 : 0;
				W[i].Init(Spots[i][0], Spots[i][1], Spots[i][2]);
			}
			const TArray<FSD2Fighter*> Everyone = All();
			for (int32 i = 0; i < N; ++i)
			{
				W[i].Everyone = Everyone;
				W[i].TargetFirstEnemy();                                  // FUN_80015FA0
			}
			return true;
		}

		void Step(const uint16* Held = nullptr, const uint16* Pressed = nullptr)
		{
			Pass.SetFighters(All());
			Pass.Think([&](FSD2Fighter& X)
			{
				const int32 i = (int32)(&X - W);
				X.Think(Held ? Held[i] : 0, Pressed ? Pressed[i] : 0);
			});
			Ref.Tick(All(), Rules);
			Pass.Finish([&] { Ring.Tick(); });
		}

		/** one wrestler presses Buttons this tick (held + pressed) */
		void Press(int32 Who, uint16 Buttons, uint16 Hold = 0)
		{
			uint16 H[4] = {}, P[4] = {};
			H[Who] = Buttons | Hold;
			P[Who] = Buttons;
			Step(H, P);
		}

		int32 RunUntil(TFunctionRef<bool()> Done, int32 Limit)
		{
			for (int32 t = 0; t < Limit; ++t)
			{
				if (Done()) return t;
				Step();
			}
			return -1;
		}
	};

	/** the referee's manual counts (FUN_80047850 L2 -> 0xBE / 0xBF, FUN_80041E10's 0xBE / 0xBF branches, FUN_8004F724 /
	 *  FUN_8004FA80 with R+0x28 set), his gestures, R2 targets with three men, hits on a counting referee (FUN_8004EF00), the
	 *  rules a referee lives under (never pinned / counted out / a winner) */
	void TestSpecialRefereeCounts()
	{
		const FSD2MotionLibrary& Lib = FSD2MotionLibrary::Get();
		Check(Lib.Exists(0xBE, 0, 0) && Lib.Exists(0xBE, 1, 0) && Lib.Exists(0xBE, 2, 0) && Lib.Exists(0xBE, 3, 0) && Lib.Exists(0xBF, 0, 0)
			&& Lib.Exists(0xC1, 0, 0) && Lib.Exists(0xC2, 0, 0) && Lib.Exists(0xC5, 0, 0),
			TEXT("special referee: the CH0 referee motions 0xBE var 0..3, 0xBF, the gestures 0xC1..0xC5 exist"));
		FRefMatch M;
		if (!M.Setup())
		{
			Check(false, TEXT("special referee: fighters"));
			return;
		}
		FSD2Fighter& A = M.W[0];
		FSD2Fighter& B = M.W[1];
		FSD2Fighter& R = M.W[2];
		Check(A.Opponent == &B && B.Opponent == &A && R.Opponent == &A && R.TargetSlot == 0,
			TEXT("special referee: at the load the wrestlers target each other, the referee (team 2) slot 0 (FUN_80015FA0)"));

		// ---- an armed pin: no count by itself (R+0x28), no kick-out roll; only the referee's slaps count it
		auto StartPin = [&]()
		{
			M.Setup();
			Stage(A, -700, 0, 3072);                                      // (as TestPinsAndTurnOver: clear of the ropes)
			Stage(B, 700, 0, 1024);
			Stage(M.W[2], 0, 1500, 0x800);                                // the referee beside them
			A.DebugStartPaired(B, 0x15B1);                                // running-grapple pin, var 1 holds the pin
			M.RunUntil([&] { return A.Runner.Var == 1 && (A.Flags & 0xC00) == 0x800; }, 150);
			A.bPinArmed = true;
			B.Stun = 2000;                                                // he does not kick out on his own here
		};
		StartPin();
		M.RunUntil([&] { return false; }, 140);
		Check(M.Ref.bSpecial && M.Ref.State == 1 && M.Ref.Count == 0 && M.Ref.Result == ESD2MatchResult::None,
			FString::Printf(TEXT("special referee: a pin is held (state %d) but nothing counts it by itself (count %d after 140 ticks; a one-on-one "
				"would be at 3)"), M.Ref.State, M.Ref.Count));

		// ---- one L2: 0xBE var 0 (8 ticks) -> var 1, count 1 at its frame 4 (recomp exp_e1_pinA: digit at v1 f5), no more L2 ->
		// var 2 at frame 52, which ends the count every tick (FUN_8004EF00)
		StartPin();
		M.Press(2, SD2Pad::L2);
		const bool bBE = R.Runner.Id == 0xBE && R.RefCounting == 1;
		int32 OneAt = -1, V2At = -1;
		for (int32 t = 1; t < 120 && V2At < 0; ++t)
		{
			M.Step();
			if (OneAt < 0 && M.Ref.Count == 1) OneAt = t;
			if (R.Runner.Id == 0xBE && R.Runner.Var == 2) V2At = t;
		}
		M.Step();                                                         // (var 2's handler: the next tick)
		Check(bBE && OneAt >= 11 && OneAt <= 13 && V2At >= 59 && V2At <= 61 && M.Ref.Count == 0 && M.Ref.State == 1 && R.RefCounting == 0,
			FString::Printf(TEXT("special referee: L2 in a pin -> 0xBE (counting %d), count 1 after %d ticks (recomp 12: v0 8 ticks + v1 f4), var 2 "
				"after %d ticks resets it (count %d, W+0x57C %d), the pin goes on"), bBE, OneAt, V2At, M.Ref.Count, R.RefCounting));

		// ---- L2 every 2 ticks (recomp exp_e2_pin0: every 4 video frames): 1, 2, then at 2 a press from frame 16 = var 3, count 3
		// -> pinfall for the pinner (the decision: result 1, B0 = A)
		StartPin();
		int32 Counts[4] = { -1, -1, -1, -1 };
		bool bVar3 = false;
		int32 T = 0;
		for (; T < 200 && M.Ref.Result == ESD2MatchResult::None; ++T)
		{
			if ((T & 1) == 0) M.Press(2, SD2Pad::L2); else M.Step();
			for (int32 c = 1; c <= 3; ++c)
			{
				if (Counts[c] < 0 && (M.Ref.Count == c || (c == 3 && B.Decided == 3))) Counts[c] = T;
			}
			bVar3 |= R.Runner.Id == 0xBE && R.Runner.Var == 3;
		}
		Check(M.Ref.Result == ESD2MatchResult::Pinfall && M.Ref.Winner == 0 && M.Ref.Loser == 1 && bVar3 && Counts[1] > 0 && Counts[2] > Counts[1] && Counts[3] > Counts[2]
			&& T >= 38 && T <= 50,
			FString::Printf(TEXT("special referee: slaps 1 / 2 / 3 at ticks %d / %d / %d (the 3 in var 3: %d) -> result %d winner %d loser %d after %d ticks "
				"(recomp exp_e2_pin0: ~44)"), Counts[1], Counts[2], Counts[3], bVar3, (int32)M.Ref.Result, M.Ref.Winner, M.Ref.Loser, T));

		// ---- a second 0xBE is refused while one runs (FUN_8003F948): no gesture either
		StartPin();
		M.Press(2, SD2Pad::L2);
		M.Step();
		const int32 Starts = R.MotionStarts;
		M.Press(2, SD2Pad::L2);
		Check(R.Runner.Id == 0xBE && R.MotionStarts == Starts, TEXT("special referee: L2 while his own 0xBE runs does nothing"));

		// ---- gestures with no count running: 0xC1 (no stick), 0xC2 + (dir >> 1), +gain(6) on the meter
		M.Setup();
		const int32 Meter0 = R.SpecialMeter;
		M.Press(2, SD2Pad::L2);
		const bool bC1 = R.Runner.Id == 0xC1;
		const int32 Meter1 = R.SpecialMeter;
		M.RunUntil([&] { return R.State == ESD2FighterState::Free; }, 120);
		M.Press(2, SD2Pad::L2 | SD2Pad::Left, SD2Pad::Left);
		const bool bC3 = R.Runner.Id == 0xC3;
		Check(bC1 && bC3 && Meter1 > Meter0, FString::Printf(TEXT("special referee: L2 with nothing to count = gestures 0xC1 / Left 0xC3 (%d %d), meter %d -> %d"),
			bC1, bC3, Meter0, Meter1));

		// ---- count-out: one 0xBF per press, +1 at its frame 4 (recomp exp_e4); the wrestler outside, the count goes no further by
		// itself; a hit on the counting referee (B's strike) ends the count (exp_e3: R+0x1C 2 -> 0, W+0x57C 0)
		M.Setup();
		Stage(A, -4000, 0, 1024);
		A.AnchorY = 0;
		A.Location = 1;
		M.RunUntil([&] { return M.Ref.State == 4; }, 10);
		int32 Calls = 0;
		for (int32 k = 0; k < 2; ++k)
		{
			M.Press(2, SD2Pad::L2);
			Calls += R.Runner.Id == 0xBF ? 1 : 0;
			M.RunUntil([&] { return R.State == ESD2FighterState::Free; }, 60);
		}
		M.RunUntil([&] { return false; }, 200);
		const int32 CountBefore = M.Ref.Count;
		const bool bCounting = R.RefCounting == 1;
		Stage(B, 0, 400, 0);                                             // B right behind the referee, facing him
		Stage(R, 0, 1000, 0);
		for (int32 i = 0; i < 2; ++i) M.Step();
		M.Press(1, SD2Pad::Cross);
		M.RunUntil([&] { return B.HitsLanded > 0; }, 40);
		Check(M.Ref.State == 4 && Calls == 2 && CountBefore == 2 && bCounting && B.HitsLanded > 0 && M.Ref.Count == 0 && R.RefCounting == 0,
			FString::Printf(TEXT("special referee: count-out by hand (0xBF x%d -> count %d, nothing more on its own, counting %d); hit while counting "
				"(B's strikes landed %d on %s) -> count %d, W+0x57C %d"), Calls, CountBefore, bCounting, B.HitsLanded, *R.DebugString(), M.Ref.Count, R.RefCounting));

		// ---- ten calls: RING-OUT, the man still in the ring wins (never the referee)
		M.Setup();
		Stage(A, -4000, 0, 1024);
		A.AnchorY = 0;
		A.Location = 1;
		M.RunUntil([&] { return M.Ref.State == 4; }, 10);
		int32 Ten = -1;
		for (int32 t = 0; t < 600 && M.Ref.Result == ESD2MatchResult::None; ++t)
		{
			if (R.State == ESD2FighterState::Free) M.Press(2, SD2Pad::L2); else M.Step();
			A.Location = 1;                                              // (he stays out)
			Ten = t;
		}
		Check(M.Ref.Result == ESD2MatchResult::RingOut && M.Ref.Winner == 1 && M.Ref.Loser == 0,
			FString::Printf(TEXT("special referee: 10 calls -> RING-OUT, winner %d loser %d (after %d ticks)"), M.Ref.Winner, M.Ref.Loser, Ten));

		// ---- the referee is never a legal man: outside he is not counted, lying he can't be pinned (an invalid cover: stun 0)
		M.Setup();
		Stage(R, 0, -4000, 0);
		R.AnchorY = 0;
		R.Location = 1;
		M.RunUntil([&] { return false; }, 20);
		const bool bNoCount = M.Ref.State == 0;
		R.Location = 0;
		Stage(R, 0, 1200, 0, 0, 300);                                      // the referee lying face up
		R.State = ESD2FighterState::Down;
		A.Flags |= SD2Flags::PinHold;                                      // a pin hold on him
		A.Partner = &R;
		M.Ref.Tick(M.All(), M.Rules);
		Check(bNoCount && M.Ref.State == 0 && R.Stun == 0,
			FString::Printf(TEXT("special referee: outside he is not counted out (state %d), a cover on him is not a pin (state %d, his stun %d -> 0)"),
				bNoCount ? 0 : 4, M.Ref.State, R.Stun));
		A.Flags &= ~SD2Flags::PinHold;
		A.Partner = &A;

		// ---- R2 with three men: the next valid slot each tap (recomp exp_e3_r2: 1 -> 2 (the referee) -> 1 -> 2)
		M.Setup();
		TArray<int32> Seq = { A.TargetSlot };
		for (int32 k = 0; k < 3; ++k)
		{
			M.Press(0, SD2Pad::R2);
			Seq.Add(A.TargetSlot);
			M.Step();
		}
		Check(Seq == TArray<int32>({ 1, 2, 1, 2 }) && A.Opponent == &R,
			FString::Printf(TEXT("special referee: R2 cycles the targets %s (recomp 1 2 1 2)"), *FString::JoinBy(Seq, TEXT(" "), [](int32 S) { return FString::FromInt(S); })));
	}

	// ---- the CPU referee against the recomp's CPU matches -----------------------------------------------------------

	struct FRefRecW
	{
		bool bValid = false;
		uint32 Addr = 0;
		int32 Slot = 0, Mot = -1, Var = 0, Frame = 0, Loc = 0, A6 = 0, Ctl = 0, Team = 0, S57C = 0, F90 = -1, Stun = 0, Facing = 0, X = 0, Z = 0;
		uint32 St = 0, Flags = 0;
		bool bF1F2 = false;
		uint32 Target = 0;
		bool bAi = false;
		TArray<uint8> Hex;
		uint32 AiTarget = 0, AiOther = 0, AiPartner = 0, AiFav = 0;
		FString OvrVt;
		FString OvrObj;
		TArray<uint8> OvrHex;
		FString ActObj;
		int32 RngBefore = -1;
		uint8 U8(int32 O) const { return Hex.IsValidIndex(O) ? Hex[O] : 0; }
		uint16 U16(int32 O) const { return (uint16)(U8(O) | U8(O + 1) << 8); }
		int16 S16(int32 O) const { return (int16)U16(O); }
		uint32 U32(int32 O) const { return (uint32)U16(O) | (uint32)U16(O + 2) << 16; }
	};

	struct FRefRecTick
	{
		int32 Bd90 = 0;
		uint32 Lcg = 0;
		int32 LcgStores = 0;
		int32 Difficulty = 2;
		int32 RState = 0, RCount = 0;
		FRefRecW W[4];
	};

	TArray<uint8> RefHexBytes(const FString& H)
	{
		TArray<uint8> Out;
		for (int32 i = 0; i + 1 < H.Len(); i += 2)
		{
			Out.Add(H[i] == TEXT('.') ? 0 : (uint8)(FParse::HexDigit(H[i]) << 4 | FParse::HexDigit(H[i + 1])));
		}
		return Out;
	}

	bool LoadRefDemo(int32 N, TArray<FRefRecTick>& Out)
	{
		TArray<FString> Lines;
		if (!FFileHelper::LoadFileToStringArray(Lines, *SD2RecordedFile(FString::Printf(TEXT("dumps/special_ref/cap/demo_%d.jsonl"), N))))
		{
			return false;
		}
		auto HexOf = [](const TSharedPtr<FJsonObject>& O, const TCHAR* K) -> uint32
		{
			FString S;
			return O->TryGetStringField(K, S) ? (uint32)FCString::Strtoui64(*S, nullptr, 16) : 0;
		};
		for (const FString& L : Lines)
		{
			TSharedPtr<FJsonObject> Rj;
			if (L.IsEmpty() || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(L), Rj) || !Rj.IsValid())
			{
				continue;
			}
			FRefRecTick& T = Out.AddDefaulted_GetRef();
			const TSharedPtr<FJsonObject> G = Rj->GetObjectField(TEXT("g"));
			T.Bd90 = (int32)G->GetNumberField(TEXT("bd90"));
			T.Lcg = HexOf(G, TEXT("lcg"));
			T.Difficulty = (int32)G->GetNumberField(TEXT("difficulty"));
			const TSharedPtr<FJsonObject>* Ro = nullptr;
			if (Rj->TryGetObjectField(TEXT("R"), Ro) && Ro && Ro->IsValid())
			{
				T.RState = (int32)(*Ro)->GetNumberField(TEXT("state"));
				T.RCount = (int32)(*Ro)->GetNumberField(TEXT("count"));
			}
			const TSharedPtr<FJsonObject> Ev = Rj->GetObjectField(TEXT("ev"));
			T.LcgStores = (int32)Ev->GetNumberField(TEXT("lcg"));
			const TArray<TSharedPtr<FJsonValue>>& Ws = Rj->GetArrayField(TEXT("W"));
			for (int32 k = 0; k < 4 && k < Ws.Num(); ++k)
			{
				const TSharedPtr<FJsonObject> Wj = Ws[k]->AsObject();
				if (!Wj.IsValid())
				{
					continue;
				}
				FRefRecW& O = T.W[k];
				O.bValid = true;
				O.Addr = HexOf(Wj, TEXT("w"));
				double D = 0;
				O.Slot = Wj->TryGetNumberField(TEXT("slot"), D) ? (int32)D : k;
				O.Mot = Wj->TryGetNumberField(TEXT("mot"), D) ? (int32)D : -1;
				O.Var = Wj->TryGetNumberField(TEXT("var"), D) ? (int32)D : 0;
				O.Frame = Wj->TryGetNumberField(TEXT("frame"), D) ? (int32)D : 0;
				O.Loc = Wj->TryGetNumberField(TEXT("loc"), D) ? (int32)D : 0;
				O.A6 = Wj->TryGetNumberField(TEXT("a6"), D) ? (int32)D : 0;
				O.Ctl = Wj->TryGetNumberField(TEXT("ctl"), D) ? (int32)D : 0;
				O.Team = Wj->TryGetNumberField(TEXT("team"), D) ? (int32)D : k;
				O.S57C = Wj->TryGetNumberField(TEXT("s57c"), D) ? (int32)D : 0;
				O.Stun = Wj->TryGetNumberField(TEXT("stun"), D) ? (int32)D : 0;
				O.Facing = Wj->TryGetNumberField(TEXT("facing"), D) ? (int32)D : 0;
				O.X = Wj->TryGetNumberField(TEXT("x"), D) ? (int32)D : 0;
				O.Z = Wj->TryGetNumberField(TEXT("z"), D) ? (int32)D : 0;
				O.bF1F2 = Wj->TryGetNumberField(TEXT("f1f2"), D) && D != 0;
				O.F90 = (int32)HexOf(Wj, TEXT("f90"));
				O.St = HexOf(Wj, TEXT("st"));
				O.Flags = HexOf(Wj, TEXT("flags"));
				O.Target = HexOf(Wj, TEXT("target"));
				const TSharedPtr<FJsonObject>* Ai = nullptr;
				if (Wj->TryGetObjectField(TEXT("ai"), Ai) && Ai && Ai->IsValid())
				{
					FString H;
					if ((*Ai)->TryGetStringField(TEXT("hex"), H) && H.Len() >= 0xD8 * 2)
					{
						O.bAi = true;
						O.Hex = RefHexBytes(H);
						O.AiTarget = HexOf(*Ai, TEXT("target"));
						O.AiOther = HexOf(*Ai, TEXT("other"));
						O.AiPartner = HexOf(*Ai, TEXT("partner"));
						O.AiFav = HexOf(*Ai, TEXT("fav"));
					}
				}
				const TSharedPtr<FJsonObject>* Ov = nullptr;
				if (Wj->TryGetObjectField(TEXT("ovr"), Ov) && Ov && Ov->IsValid())
				{
					(*Ov)->TryGetStringField(TEXT("vt"), O.OvrVt);
					(*Ov)->TryGetStringField(TEXT("obj"), O.OvrObj);
					FString H;
					if ((*Ov)->TryGetStringField(TEXT("hex"), H))
					{
						O.OvrHex = RefHexBytes(H);
					}
				}
				const TSharedPtr<FJsonObject>* Ac = nullptr;
				if (Wj->TryGetObjectField(TEXT("act"), Ac) && Ac && Ac->IsValid())
				{
					(*Ac)->TryGetStringField(TEXT("obj"), O.ActObj);
				}
				const FString Phase = FString::Printf(TEXT("AI%d"), k);
				const TArray<TSharedPtr<FJsonValue>>* Rng = nullptr;
				if (Ev->TryGetArrayField(TEXT("rng"), Rng))
				{
					for (const TSharedPtr<FJsonValue>& E : *Rng)
					{
						const TArray<TSharedPtr<FJsonValue>>& A = E->AsArray();
						if (A.Num() >= 3 && A[2]->AsString() == Phase && O.RngBefore < 0)
						{
							O.RngBefore = ((int32)A[1]->AsNumber() - 1) & 0xFF;
						}
					}
				}
			}
		}
		return Out.Num() > 0;
	}

	/** replay of the referee's CPU (the watchers FUN_80056D34 + the overrides 0x30..0x36 + the rest of AI_Tick) on the
	 *  recorded perception: each tick the controller is set from the previous tick's record (override / action ids, +0xC4,
	 *  +0x34, the override object's bytes) and the wrestlers' state the AI read, then run; the end of the tick must be the
	 *  game's: +0xBA / +0xBB, +0xC4, +0x34, the override object's counter and the pad word (+0xB6) */
	void TestAiReferee()
	{
		Check(SD2CpuProfile(124) && SD2CpuProfile(130), TEXT("AI referee: COM/0124 (Triple H 24 + 100) and COM/0130 (Kurt Angle 30 + 100) loaded"));
		for (int32 Demo = 1; Demo <= 2; ++Demo)
		{
			TArray<FRefRecTick> T;
			if (!LoadRefDemo(Demo, T))
			{
				Check(false, FString::Printf(TEXT("AI referee: special_ref/cap/demo_%d.jsonl readable"), Demo));
				continue;
			}
			const int32 NW = Demo == 1 ? 3 : 4;
			TArray<int32> Refs = Demo == 1 ? TArray<int32>({ 2 }) : TArray<int32>({ 2, 3 });
			const int32 Profiles[4] = { 21, 23, 124, 130 };              // (only the referees' are used: Triple H / Kurt Angle + 100)
			FSD2AiShared Sh;
			FSD2Referee Rf;
			Sh.Referee = &Rf;
			Sh.Setup = FSD2AiMatchSetup();
			Sh.Setup.Falls = ESD2FallRule::InTheRing;                    // row 28 / 29: 01 00 01 01 ..
			Sh.Setup.bRopeBreaks = true;
			Sh.Setup.bRingOutCount = true;
			FSD2Fighter Pup[4];
			TArray<FSD2Fighter*> Everyone;
			for (int32 i = 0; i < NW; ++i)
			{
				Pup[i].Index = i;
				Everyone.Add(&Pup[i]);
			}
			for (int32 i = 0; i < NW; ++i)
			{
				Pup[i].Everyone = Everyone;
			}
			int32 Ticks = 0, Compared = 0, Skipped = 0, Bad = 0, OvrBad = 0, PadTicks = 0, PadBad = 0, CntBad = 0, FavBad = 0, C4Bad = 0;
			TMap<int32, int32> OvrSeen;
			TArray<FString> Notes;
			for (int32 t = 1; t < T.Num(); ++t)
			{
				const FRefRecTick& Now = T[t];
				const FRefRecTick& Prev = T[t - 1];
				TMap<uint32, int32> SlotOf;
				for (int32 i = 0; i < NW; ++i)
				{
					SlotOf.Add(Prev.W[i].Addr, i);
				}
				auto Slot = [&SlotOf](uint32 A) { const int32* S = SlotOf.Find(A); return S ? *S : -1; };
				for (int32 k : Refs)
				{
					const FRefRecW& R = Now.W[k];
					const FRefRecW& PR = Prev.W[k];
					if (!R.bAi || !PR.bAi || R.U32(0xCC) != PR.U32(0xCC) + 1 || Now.Bd90 < 12)
					{
						continue;                                        // the AI did not run this tick (or not seeded yet)
					}
					++Ticks;
					// a running non-referee action / override the replay can't rebuild: skip (its object is not in the record's
					// terms of the port's classes)
					const bool bRefOvr = PR.OvrVt == TEXT("0x8001205C") || PR.OvrVt == TEXT("0x80012044") || PR.OvrVt == TEXT("0x8001202C");
					const bool bOtherOvr = !PR.OvrVt.IsEmpty() && !bRefOvr;
					const bool bAction = !PR.ActObj.IsEmpty() && PR.ActObj != TEXT("0x00000000");
					// the write-trace record of an object on the tick it is made is not reliable (its fields arrive in the next
					// tick's trace; recorded: an override id with no object, or a fresh object's counter 0): such ticks are skipped
					const bool bNoObj = PR.U8(0xBB) != 0 && PR.OvrVt.IsEmpty();
					const bool bFreshPrev = bRefOvr && t >= 2 && T[t - 2].W[k].OvrObj != PR.OvrObj;
					if (bOtherOvr || (bAction && !bRefOvr) || bNoObj || bFreshPrev)
					{
						++Skipped;
						continue;
					}
					++Compared;
					// the wrestlers as the AI read them (the end of the previous tick)
					for (int32 i = 0; i < NW; ++i)
					{
						const FRefRecW& W = Prev.W[i];
						FSD2Fighter& F = Pup[i];
						F.ControlType = ESD2MatchRole(W.Ctl);
						F.Team = W.Team;
						F.MatchRole = (uint8)W.A6;
						F.Runner.Id = W.Mot;
						F.Runner.Var = W.Var;
						F.Runner.Frame = W.Frame;
						F.Flags = W.Flags;
						F.RefCounting = W.S57C;
						F.bSpecialReady = W.bF1F2;
						F.Location = (uint8)W.Loc;
						const int32 TS = Slot(W.Target);
						F.Opponent = TS >= 0 ? &Pup[TS] : nullptr;
					}
					struct FOut { uint8 Req = 0, Run = 0, Act = 0; uint16 Btn = 0, C4 = 0; int32 Fav = -1; int32 Cnt = -1; bool bOvr = false; };
					auto RunOnce = [&](int32 J, FSD2CpuController& C) -> FOut
					{
						FOut O;
						FSD2Fighter& Self = Pup[k];
						Self.LastAttacker = PR.F90 == -1 || PR.F90 == (int32)0xFFFFFFFF ? -1 : PR.F90;
						C.Init(Self, SD2CpuProfile(Profiles[k]), Prev.Difficulty);
						C.SetShared(&Sh);
						C.BuildBehavioursForTest();
						Sh.Setup.Difficulty = (uint8)Prev.Difficulty;
						Sh.MatchTick = Prev.Bd90;
						Sh.Rng.Lcg = LcgAdvance(Prev.Lcg, J);
						Sh.Rng.LcgDraws = 0;
						Sh.Rng.Index = (uint8)(R.RngBefore >= 0 ? R.RngBefore : 0);
						Rf.State = Prev.RState;
						Rf.Count = Prev.RCount;
						// perception (AI_Perceive's fields as recorded at this tick's end) + the four bodies
						FSD2AiPerception& P = C.P;
						P = FSD2AiPerception();
						for (int32 i = 0; i < 4; ++i)
						{
							P.St[i] = R.U32(0x5C + 4 * i);
							P.Loc[i] = R.U8(0x6C + i);
							P.Pos[i].Facing = R.U16(0x78 + 12 * i + 2) & 0xFFF;
							P.Pos[i].Z = R.S16(0x78 + 12 * i + 6);
							P.Pos[i].X = R.S16(0x78 + 12 * i + 8);
						}
						P.Out[0] = R.U8(0x70); P.Out[1] = R.U8(0x71);
						for (int32 i = 0; i < 3; ++i)
						{
							P.Side[i] = R.U8(0x72 + i);
							P.Corner[i] = R.U8(0x75 + i);
						}
						P.Angle = R.U16(0xA8); P.Dist = R.U16(0xAA); P.DistOther = R.U16(0xAC); P.DistPartner = R.U16(0xAE);
						P.B0 = R.U8(0xB0); P.B1 = R.U8(0xB1); P.B2 = R.U8(0xB2); P.DamageLevel = R.U8(0xB3);
						P.Situation = R.U16(0xBE);
						P.FacingTarget = R.U8(0xC6); P.TargetFacing = R.U8(0xC7);
						const int32 BodySlot[4] = { k, Slot(R.AiTarget), Slot(R.AiOther), Slot(R.AiPartner) };
						for (int32 b = 0; b < 4; ++b)
						{
							FSD2AiBody& Bd = P.Body[b];
							const int32 S = BodySlot[b] >= 0 ? BodySlot[b] : k;
							const FRefRecW& W = Prev.W[S];
							Bd.F = &Pup[S];
							Bd.Slot = S; Bd.Team = W.Team; Bd.Loc = (uint8)W.Loc; Bd.Role = (uint8)W.A6; Bd.Motion = W.Mot; Bd.Frame = W.Frame;
							Bd.St = P.St[b]; Bd.Flags = W.Flags; Bd.Stun = W.Stun; Bd.Facing = P.Pos[b].Facing; Bd.PelvisX = P.Pos[b].X; Bd.PelvisZ = P.Pos[b].Z;
							Bd.AnchorX = W.X; Bd.AnchorZ = W.Z; Bd.ControlType = ESD2MatchRole(W.Ctl); Bd.bSpecialReady = W.bF1F2; Bd.TargetSlot = Slot(W.Target);
							Bd.LastAttacker = b == 0 ? Self.LastAttacker : -1;
						}
						P.bHasOther = BodySlot[2] >= 0 && BodySlot[2] != BodySlot[1];
						P.bHasPartner = BodySlot[3] >= 0 && BodySlot[3] != k;
						P.Body[0].OppDist = P.Dist;
						// the AI object before the tick
						C.OverrideReq = PR.U8(0xBA);
						C.OverrideRun = PR.U8(0xBB);
						C.ActionId = PR.U8(0xBC);
						C.Param = PR.U16(0xB4);
						C.RetargetCooldown = PR.U16(0xC0);
						C.SwitchSlot = PR.U8(0xC2);
						C.RefCooldown = PR.U16(0xC4);
						C.FavSlot = Slot(PR.U32(0x34));
						C.RevLatchGrab = PR.U8(0xCA);
						C.RevLatchStrike = PR.U8(0xCB);
						C.OverrideSlot.Obj.Reset();
						C.ActionSlot.Obj.Reset();
						if (bRefOvr && PR.U8(0xBB))
						{
							C.OverrideSlot.Obj = FSD2AiActionRegistry::Get().MakeOverride(C, PR.U8(0xBB));
							if (C.OverrideSlot.Obj)
							{
								SD2AiRefereeLoadOverride(*C.OverrideSlot.Obj, PR.OvrHex);
							}
						}
						// AI_Tick from the pre-triggers on
						C.ForceRunForTest();
						C.RunPreTriggers();
						C.RunBehaviours();
						O.bOvr = C.RunOverride();
						if (!O.bOvr && !C.RunAction())
						{
							C.Evaluate();
						}
						O.Req = C.OverrideReq; O.Run = C.OverrideRun; O.Act = C.ActionId; O.Btn = C.GetButtons(); O.C4 = C.RefCooldown; O.Fav = C.FavSlot;
						O.Cnt = C.OverrideSlot.Obj ? C.OverrideSlot.Obj->Counter : -1;
						return O;
					};
					const bool bEndRef = (R.OvrVt == TEXT("0x8001205C") || R.OvrVt == TEXT("0x80012044") || R.OvrVt == TEXT("0x8001202C")) && R.OvrObj == PR.OvrObj;
					const int32 WantCnt = bEndRef && R.OvrHex.Num() >= 4 ? (int32)(R.OvrHex[0] | R.OvrHex[1] << 8 | R.OvrHex[2] << 16 | R.OvrHex[3] << 24) : -1;
					FOut Got;
					bool bMatch = false;
					for (int32 J = 0; J <= Now.LcgStores && !bMatch; ++J)
					{
						FSD2CpuController C;
						Got = RunOnce(J, C);
						bMatch = Got.Req == R.U8(0xBA) && Got.Run == R.U8(0xBB) && Got.C4 == R.U16(0xC4) && Got.Fav == Slot(R.U32(0x34))
							&& (!bEndRef || Got.Cnt == WantCnt) && (!Got.bOvr || Got.Btn == R.U16(0xB6));
					}
					if (R.U8(0xBB))
					{
						++OvrSeen.FindOrAdd(R.U8(0xBB));
					}
					if (Got.bOvr)
					{
						++PadTicks;
						PadBad += Got.Btn != R.U16(0xB6) ? 1 : 0;
					}
					if (!bMatch)
					{
						++Bad;
						OvrBad += (Got.Req != R.U8(0xBA) || Got.Run != R.U8(0xBB)) ? 1 : 0;
						CntBad += bEndRef && Got.Cnt != WantCnt ? 1 : 0;
						FavBad += Got.Fav != Slot(R.U32(0x34)) ? 1 : 0;
						C4Bad += Got.C4 != R.U16(0xC4) ? 1 : 0;
						if (Notes.Num() < 12)
						{
							Notes.Add(FString::Printf(TEXT("demo %d t %d W%d: got ovr %x/%x act %x btn %04x c4 %d fav %d cnt %d | want ovr %x/%x act %x btn %04x c4 %d fav %d cnt %d "
								"(prev ovr %x/%x %s, R %d/%d, sit %x st %08x)"), Demo, t, k, Got.Req, Got.Run, Got.Act, Got.Btn, Got.C4, Got.Fav, Got.Cnt,
								R.U8(0xBA), R.U8(0xBB), R.U8(0xBC), R.U16(0xB6), R.U16(0xC4), Slot(R.U32(0x34)), WantCnt, PR.U8(0xBA), PR.U8(0xBB), *PR.OvrVt,
								Prev.RState, Prev.RCount, R.U16(0xBE), R.U32(0x5C)));
						}
					}
				}
			}
			for (const FString& S : Notes)
			{
				Info(S);
			}
			FString Hist;
			OvrSeen.KeySort([](int32 L, int32 Rr) { return L < Rr; });
			for (const auto& KV : OvrSeen)
			{
				Hist += FString::Printf(TEXT("%x:%d "), KV.Key, KV.Value);
			}
			const bool bAllRef = OvrSeen.Contains(0x36) && (OvrSeen.Contains(0x33) || OvrSeen.Contains(0x34) || OvrSeen.Contains(0x35))
				&& (OvrSeen.Contains(0x30) || OvrSeen.Contains(0x31) || OvrSeen.Contains(0x32));
			Check(Compared > 1000 && bAllRef && Bad * 1000 <= Compared,
				FString::Printf(TEXT("AI referee demo_%d (%s): %d AI ticks, %d replayed (%d skipped: another action / override running), %d off "
					"(override %d, counter %d, +0x34 %d, +0xC4 %d), pad word %d / %d ticks exact; override ticks %s"),
					Demo, Demo == 1 ? TEXT("ONE REFEREE") : TEXT("TWO REFEREES"), Ticks, Compared, Skipped, Bad, OvrBad, CntBad, FavBad, C4Bad,
					PadTicks - PadBad, PadTicks, *Hist));
		}
	}

	/** a whole COM vs COM (COM) SPECIAL REFEREE match on the port: three CPUs, the referee's own AI counting, no KO / GIVE UP
	 *  (row 28): it must end in a pinfall (or a count-out) counted by him, a wrestler the winner */
	void TestSpecialRefereeCpuMatch()
	{
		FRefMatch M;
		if (!M.Setup())
		{
			Check(false, TEXT("special referee CPU match: fighters"));
			return;
		}
		FSD2AiShared Sh;
		Sh.Referee = &M.Ref;
		Sh.Setup = FSD2AiMatchSetup::FromRules(M.Rules, 2);
		Sh.Setup.Falls = ESD2FallRule::InTheRing;
		Sh.Setup.bRingOutCount = true;
		Sh.Rng.Index = 77;
		FSD2CpuController C[3];
		for (int32 i = 0; i < 3; ++i)
		{
			M.W[i].SharedRng = &Sh.Rng;
			C[i].Init(M.W[i], nullptr, 2);
			C[i].SetShared(&Sh);
		}
		Check(C[2].Profile && C[2].Profile == M.W[2].CpuProfileAsReferee && C[2].Profile != M.W[2].CpuProfile, FString::Printf(TEXT("special referee CPU match: the referee has the chances %s"),
			*C[2].GetProfileName()));
		uint16 Prev[3] = {};
		TMap<int32, int32> RefOvr;
		int32 Slaps = 0, Calls = 0, RefHit = 0, RefCounts = 0, Tick = 0, PinHolds = 0;
		int32 LastMot = -1;
		const int32 Limit = 40000;
		for (; Tick < Limit && M.Ref.Result == ESD2MatchResult::None; ++Tick)
		{
			uint16 Pad[3], Pr[3];
			for (int32 i = 0; i < 3; ++i)
			{
				Pad[i] = C[i].Tick(0);
			}
			for (int32 i = 0; i < 3; ++i)
			{
				Pr[i] = Pad[i] & ~Prev[i];
				Prev[i] = Pad[i];
			}
			const int32 Hits = M.W[2].Deeds.HitsTaken;
			const bool bPin = (M.W[0].Flags & 0xC00) == 0x800 || (M.W[1].Flags & 0xC00) == 0x800;
			M.Step(Pad, Pr);
			Sh.EndFrame();
			PinHolds += !bPin && ((M.W[0].Flags & 0xC00) == 0x800 || (M.W[1].Flags & 0xC00) == 0x800) ? 1 : 0;
			RefHit += M.W[2].Deeds.HitsTaken > Hits ? 1 : 0;
			if (C[2].OverrideRun) ++RefOvr.FindOrAdd(C[2].OverrideRun);
			const int32 Mot = M.W[2].Runner.Id;
			if (Mot != LastMot)
			{
				Slaps += Mot == 0xBE ? 1 : 0;
				Calls += Mot == 0xBF ? 1 : 0;
			}
			LastMot = Mot;
			RefCounts = FMath::Max(RefCounts, M.Ref.Count);
		}
		FString Hist;
		RefOvr.KeySort([](int32 L, int32 R) { return L < R; });
		for (const auto& KV : RefOvr)
		{
			Hist += FString::Printf(TEXT("%x:%d "), KV.Key, KV.Value);
		}
		const bool bEnd = M.Ref.Result == ESD2MatchResult::Pinfall || M.Ref.Result == ESD2MatchResult::RingOut;
		Check(bEnd && (M.Ref.Winner == 0 || M.Ref.Winner == 1) && M.W[2].Decided == 0 && RefOvr.Contains(0x36) && (Slaps > 0 || Calls > 0),
			FString::Printf(TEXT("special referee CPU match: result %d winner %d after %d ticks (recomp demo_1: pinfall at 7321) | the referee: overrides %s, "
				"0xBE x%d, 0xBF x%d, max count %d, hit %d times, never decided (%d); pin holds %d"),
				(int32)M.Ref.Result, M.Ref.Winner, Tick, *Hist, Slaps, Calls, RefCounts, RefHit, M.W[2].Decided, PinHolds));
	}
