// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// HARDCORE tests (included inside the SD2CombatTest commandlet's test class; RE/hardcore_findings.md). Ground truth: the debug
// recomp on the raw disc, EXHIBITION > HARDCORE > SINGLE, COM vs COM (RE/tools/hardcore_capture: rec_cpu1 The Rock vs The
// Undertaker, rec_cpu2 / rec_cpu3 + RE/dumps/hardcore/snap_cpu3 The Rock vs Triple H).

	/** the match load: each man's own weapon at his feet, then in his hands (W+0x33E = i, 0x5FD) */
	static void ArmMen(FMatch& M, FSD2Prop& WA, FSD2Prop& WB)
	{
		FSD2Prop* const Things[2] = { &WA, &WB };
		for (FSD2Fighter* F : { &M.A, &M.B })
		{
			FSD2Prop& W = *Things[F->Index];
			W.Slot = F->Index;
			W.Retype(W.Type, *F);
			W.Entered = 0;
			F->SlotProp = &W;
			F->StartPlain(0x5FD);
		}
	}

	/** the HARDCORE rules and weapons: the menu's bytes, every weapon type's table row, the random weapon pick (FUN_800172A4),
	 *  the own-weapon start (0x5FD), the swap under the ring (FUN_8003FB70 / FUN_8003F9C4 / FUN_80017278), falls anywhere,
	 *  no count-out */
	void TestHardcoreMatch(bool bLog)
	{
		FMatch M;
		static FSD2MatchRules HcRules;
		HcRules.Falls = ESD2FallRule::Anywhere;
		HcRules.bKnockOuts = false;
		HcRules.bRopeBreaks = false;
		HcRules.bRingOutCount = false;
		HcRules.bSubmissions = true;
		HcRules.bHardcore = true;
		HcRules.Stage = 0;
		FSD2Rng Rng;
		FSD2Weapon WA(0x0B), WB(0x32);
		FSD2MotionLibrary::Get().EnsureLoaded();
		TArray<FName> Notes[2];
		TArray<int32> Swaps;
		auto Reset = [&](const FSD2MatchRules* Rules, int32 TypeA = 0x0B, int32 TypeB = 0x32)
		{
			M.BFile = TEXT("TripleH");
			M.Setup(-1200, 1200);
			M.BFile = TEXT("StoneCold");
			M.RefRules = Rules;
			for (FSD2Fighter* F : { &M.A, &M.B })
			{
				F->Rules = Rules;
				F->Everyone = { &M.A, &M.B };
				F->SharedRng = &Rng;
			}
			Notes[0].Reset();
			Notes[1].Reset();
			Swaps.Reset();
			M.A.OnNotify = [&](FName N, int32 V) { Notes[0].Add(N); if (N == TEXT("WeaponFromUnderRing")) Swaps.Add(V); };
			M.B.OnNotify = [&](FName N, int32) { Notes[1].Add(N); };
			// FUN_80033854 under C5: no ring steps; the wrestlers' items are slots 0 / 1, the announce tables after them
			M.Props = { &WA, &WB, &M.TableL, &M.TableR };
			WA = FSD2Weapon(TypeA);
			WB = FSD2Weapon(TypeB);
			WA.Rng = WB.Rng = &Rng;
			WA.Slot = 0;
			WB.Slot = 1;
			ArmMen(M, WA, WB);
		};
		// ---- the rules: the menu's bytes for HARDCORE (type 3) sub n = rows 10 + n; SINGLE = the recomp's live block after the
		// VS screen (EXHIBITION > HARDCORE > SINGLE > COM vs COM, RE/tools/hardcore_capture nav_cpu2.log / st_bell.json)
		{
			const FSD2MatchRuleSetup R = SD2MenuMatch(TEXT("MT_Hardcore_Single"));
			Check(SD2SameRules(R.Rules, TEXT("0200000000010F0000010000010000000001000000000000000006")),
				FString::Printf(TEXT("hardcore: HARDCORE SINGLE (3 / 0, row 10) -> bytes %s (recomp live: 0200000000010F0000010000010000000001000000000000000006)"), *SD2RuleBytes(R.Rules)));
			for (int32 Sub = 0; Sub < 8; ++Sub)
			{
				const USD2MatchTypeData* Type = USD2MatchTypeData::FindByName(TEXT("3"), Sub);
				const FSD2MatchRules S = FSD2MatchRuleSetup::For(Type).Rules;
				Check(Type && Type->Variation == Sub && S.Falls == ESD2FallRule::Anywhere && S.bExits && S.bHardcore && !S.bKnockOuts && !S.bRingOutCount,
					FString::Printf(TEXT("hardcore: variation %d is %s: %s"), Sub, *GetNameSafe(Type), *S.Describe()));
			}
			const FSD2MatchRules T = SD2MenuMatch(TEXT("MT_Hardcore_TimeLimitTitle")).Rules;
			Check(T.bTitleHolder && T.bContinuous && T.Minutes == 15, FString::Printf(TEXT("hardcore: TIME LIMIT TITLE (row 17) has CA %d CB %d, MATCH LENGTH %d (the OPTIONS default 15 over the row's 10, as IRON MAN's live block)"),
				T.bTitleHolder, T.bContinuous, T.Minutes));
		}

		// ---- every weapon type of the random list: its class / collision / sounds rows (0x800102E4 / 0x80010348 / 0x800101B4 /
		// 0x80010218, read from the exe); the ring stages' random choice (FUN_800172A4: never 0x35 / 0x0C / the old type, only a
		// type the stage's item set has: 0x01 0x08 0x0B 0x0E 0x0F 0x10 0x13 0x15 0x16 0x17 0x2C 0x2F 0x32 0x33 0x34, all seen live)
		{
			const USD2ItemLibrary* Items = USD2GameData::GetItems();
			if (!Items)
			{
				Check(false, TEXT("hardcore: the item library"));
				return;
			}
			// the exe's list (0x800102C0): every number of it is an item of the project and stands at its place in the lottery
			static const uint8 List[0x23] = { 0x01, 0x08, 0x0B, 0x0C, 0x0E, 0x0F, 0x10, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1D, 0x1E, 0x1F, 0x20,
				0x21, 0x22, 0x23, 0x26, 0x28, 0x29, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F, 0x31, 0x32, 0x33, 0x34 };
			int32 Missing = FMath::Abs(Items->RandomItems.Num() - 0x23);
			for (int32 i = 0; i < 0x23 && Missing == 0; ++i)
			{
				FSD2Weapon W(List[i]);
				Missing += W.Type != List[i] || !Items->RandomItems[i].Item || Items->RandomItems[i].Item->Number != List[i];
			}
			FSD2Weapon Sledge(0x32), Bat(0x13), Pipe(0x15), Chair(0x0B), Urn(0x34);
			Check(Missing == 0 && Sledge.Class == 2 && Sledge.BaseRadius == 400 && Sledge.HitSound == 0x2B && Sledge.LandSound == 0x1A
				&& Bat.Class == 2 && Bat.SphereA == 200 && Pipe.SphereA == 400 && Chair.Class == 3 && Urn.Class == 1,
				FString::Printf(TEXT("hardcore: the 35 random-list types all have rows (%d missing); sledgehammer class %d R %d sounds %x/%x, bat class %d a %d"),
					Missing, Sledge.Class, Sledge.BaseRadius, Sledge.HitSound, Sledge.LandSound, Bat.Class, Bat.SphereA));
			static const int32 Ring[] = { 0x01, 0x08, 0x0B, 0x0E, 0x0F, 0x10, 0x13, 0x15, 0x16, 0x17, 0x2C, 0x2F, 0x32, 0x33, 0x34 };
			TSet<int32> Seen;
			int32 Bad = 0, Draws = 0;
			FSD2Rng R;
			for (int32 s = 0; s < 3; ++s)
			{
				for (int32 i = 0; i < 400; ++i)
				{
					const int32 Prev = i % 2 ? 0x0B : 0x32;
					const int32 Before = R.TableDraws;
					const USD2ItemData* Got = Items->PickRandom(R, s, Items->Find(Prev));
					const int32 T = Got ? Got->Number : -1;
					Draws += R.TableDraws - Before;
					bool bOk = T != Prev && T != 0x0C && T != 0x35;
					bool bIn = false;
					for (int32 X : Ring) bIn |= X == T;
					Bad += !(bOk && bIn);
					Seen.Add(T);
				}
			}
			Check(Bad == 0 && Seen.Num() == UE_ARRAY_COUNT(Ring), FString::Printf(TEXT("hardcore: random weapons on the ring stages: %d types seen (15), %d bad picks, %.2f RAND() per pick"),
				Seen.Num(), Bad, Draws / 1200.0));
			// one pick by hand: RAND() byte b -> list[b % 35], skipping 0x35 / 0x0C / prev / types the stage lacks
			FSD2Rng P;
			P.Index = 0;
			int32 Expect = -1, k = 0;
			while (Expect < 0)
			{
				const int32 T = List[FSD2Rng::Table[k++ & 0xFF] % 0x23];
				if (T != 0x35 && T != 0x0C && T != 0x0B && Items->HasItem(0, Items->Find(T))) Expect = T;
			}
			const USD2ItemData* Picked = Items->PickRandom(P, 0, Items->Find(0x0B));
			const int32 Got = Picked ? Picked->Number : -1;
			Check(Got == Expect && P.Index == k, FString::Printf(TEXT("hardcore: the pick walks RAND() like FUN_800172A4 (got 0x%02X after %d draws, expected 0x%02X after %d)"), Got, P.Index, Expect, k));
		}

		// ---- the match load: holding his own weapon, 0x5FD (2 frames) -> the carry idle 0x5DE var = class (recomp at the bell:
		// both 0x5DE var 3 with the chairs, items 0x5DE var 3 sel 1 attached to bone 18)
		{
			Reset(&HcRules);
			const bool bStart = M.A.Runner.Id == 0x5FD && M.A.Runner.Var == 3 && M.B.Runner.Id == 0x5FD && M.B.Runner.Var == 2;
			for (int32 t = 0; t < 4; ++t) M.Step();
			Check(bStart && M.A.Runner.Id == 0x5DE && M.A.Runner.Var == 3 && M.B.Runner.Id == 0x5DE && M.B.Runner.Var == 2
				&& WA.Carrier == &M.A && WB.Carrier == &M.B && WA.Runner.Id == 0x5DE && WA.Runner.Sel == 1 && WA.AttachBone == 18,
				FString::Printf(TEXT("hardcore: the bell - A %x var %d holding %d (item %x sel %d bone %d), B %x var %d holding %d"),
					M.A.Runner.Id, M.A.Runner.Var, WA.Carrier == &M.A, WA.Runner.Id, WA.Runner.Sel, WA.AttachBone, M.B.Runner.Id, M.B.Runner.Var, WB.Carrier == &M.B));
		}

		// ---- the swap under the ring: on the floor at each side, R1 with the stick toward the ring -> a new random weapon in the
		// same slot, 0x5E4 var = its class, facing = side * 0x400 + 0x400, then carried (0x5DE); never the old type
		{
			struct FCase { int32 X, Z, Side; uint16 Stick; };
			const FCase Cases[] = { { 0, -3500, 0, SD2Pad::Up }, { -3500, 0, 1, SD2Pad::Right }, { 0, 3500, 2, SD2Pad::Down }, { 3500, 0, 3, SD2Pad::Left } };
			for (const FCase& C : Cases)
			{
				Reset(&HcRules);
				for (int32 t = 0; t < 3; ++t) M.Step();
				Stage(M.A, C.X, C.Z, 0, 0x5DE);
				Stage(M.B, 6000, 6000, 0);
				M.Step();
				const int32 Old = WA.Type, Put = WA.Placements;
				M.Step(C.Stick | SD2Pad::R1, SD2Pad::R1);
				const bool bInHand = WA.Carrier == &M.A && WA.AttachBone >= 0 && WA.Placements != Put;
				const double FromHand = bInHand ? (WA.ModelT - M.A.BoneT[WA.AttachBone]).Size() * SD2::UnitToCm : 0.0;
				Check(bInHand && FromHand < 60.0, FString::Printf(TEXT("shown: side %d - what comes out from under the ring is in his hand at once (%.0f cm from it, bone %d)"),
					C.Side, FromHand, WA.AttachBone));
				const bool bReach = M.A.Runner.Id == 0x5E4 && (M.A.Loco.Facing & 0xFFF) == ((C.Side * 0x400 + 0x400) & 0xFFF) && M.A.ApronSide == C.Side;
				const int32 New = WA.Type;
				M.RunUntil([&] { return M.A.Runner.Id == 0x5DE; }, 60);
				Check(bReach && New != Old && New != 0x0C && New != 0x35 && M.A.Carried() == &WA && WA.Slot == 0 && M.A.Runner.Var == WA.Class
					&& Swaps.Num() == 1 && M.Props.Num() == 4,
					FString::Printf(TEXT("hardcore: side %d - R1 toward the ring swaps 0x%02X -> 0x%02X (0x5E4 facing %x, side %d), carried again %x var %d (class %d): %s"),
						C.Side, Old, New, M.A.Loco.Facing, M.A.ApronSide, M.A.Runner.Id, M.A.Runner.Var, WA.Class, *M.A.DebugString()));
			}
			// no swap: no stick (drop), stick away from the ring (drop), too far out (> 0x1004 along the axis), in the ring, or no C5
			struct FNo { int32 X, Z; uint16 Stick; bool bRules; const TCHAR* What; };
			static FSD2MatchRules Plain;
			Plain = HcRules;
			Plain.bHardcore = false;
			const FNo Nos[] = { { 0, -3500, 0, true, TEXT("no stick") }, { 0, -3500, SD2Pad::Down, true, TEXT("stick away") },
				{ 0, -4200, SD2Pad::Up, true, TEXT("4200 out") }, { 0, -1500, SD2Pad::Up, true, TEXT("in the ring") }, { 0, -3500, SD2Pad::Up, false, TEXT("not C5") } };
			for (const FNo& N : Nos)
			{
				Reset(N.bRules ? &HcRules : &Plain);
				for (int32 t = 0; t < 3; ++t) M.Step();
				Stage(M.A, N.X, N.Z, 0, 0x5DE);
				Stage(M.B, 6000, 6000, 0);
				M.Step();
				const int32 Old = WA.Type;
				M.Step(N.Stick | SD2Pad::R1, SD2Pad::R1);
				for (int32 t = 0; t < 30; ++t) M.Step();
				Check(Swaps.Num() == 0 && WA.Type == Old && M.A.Carried() == nullptr && WA.Carrier == nullptr,
					FString::Printf(TEXT("hardcore: %s - R1 drops the weapon (no swap: type 0x%02X, carried %d): %s"), N.What, WA.Type, M.A.Carried() != nullptr, *M.A.DebugString()));
			}
		}

		// ---- falls count anywhere (B4 2): an armed pin (0x15B1's hold) on the floor is counted to 3 = pinfall; the same pin in a
		// SINGLE match (B4 1) is broken at once (the pin-hold handler releases it outside: match_all.c 29455)
		for (int32 Falls : { 2, 1 })
		{
			static FSD2MatchRules R;
			R = HcRules;
			R.Falls = ESD2FallRule(Falls);
			Reset(&R);
			for (int32 t = 0; t < 3; ++t) M.Step();
			Stage(M.A, -700, -4300, 0xC00);
			Stage(M.B, 700, -4300, 0x400);
			M.A.DebugStartPaired(M.B, 0x15B1);
			M.RunUntil([&] { return M.A.Runner.Var == 1; }, 150);
			M.A.bPinArmed = true;
			M.B.Stun = 300;
			const int32 Loc = M.A.Location;
			const int32 T = M.RunUntil([&] { return M.Ref.Result != ESD2MatchResult::None; }, 200);
			if (Falls == 2)
			{
				Check(Loc == 1 && M.Ref.Result == ESD2MatchResult::Pinfall && M.Ref.Winner == M.A.Index && T >= 90 && T <= 100,
					FString::Printf(TEXT("hardcore: an armed pin on the floor (A5 %d) is a pinfall after %d ticks (result %d winner %d)"), Loc, T, (int32)M.Ref.Result, M.Ref.Winner));
			}
			else
			{
				Check(Loc == 1 && M.Ref.Result == ESD2MatchResult::None, FString::Printf(TEXT("hardcore: (B4 1) the same pin on the floor is not counted (result %d)"), (int32)M.Ref.Result));
			}
		}

		// ---- no count-out (B7 0): both outside for 1500 ticks, no count, no result
		{
			Reset(&HcRules);
			for (int32 t = 0; t < 3; ++t) M.Step();
			Stage(M.A, -1000, -4300, 0xC00);
			Stage(M.B, 1000, -4300, 0x400);
			int32 MaxState = 0;
			for (int32 t = 0; t < 1500; ++t) { M.Step(); MaxState = FMath::Max(MaxState, M.Ref.State); }
			Check(M.Ref.Result == ESD2MatchResult::None && MaxState != 4, FString::Printf(TEXT("hardcore: no count-out (referee state max %d, result %d)"), MaxState, (int32)M.Ref.Result));
		}
		M.Props.Reset();
	}

	/** CPU vs CPU HARDCORE (The Rock vs Triple H, both starting with their weapons): the weapon use, the floor, the result,
	 *  against the recomp's COM vs COM matches (RE/tools/hardcore_capture rec_cpu2 / rec_cpu3, RE/dumps/hardcore/snap_cpu3) */
	struct FHardcoreCpuStats
	{
		int32 Ticks = 0, Result = 0, Winner = -1, PickUps = 0, Swings = 0, Throws = 0, Smashes = 0, Swaps = 0, Drops = 0;
		int32 FloorTicks = 0, PinHolds = 0, FirstDrop = -1, OwnKeptTicks[2] = { 0, 0 }, PinLocation = -1;
		int32 FirstRockSwing = -1, FirstRockSwingId = 0, FirstHHHSwing = -1, FirstHHHSwingId = 0;
	};
	FHardcoreCpuStats RunHardcoreCpuMatch(int32 RandIndex, int32 BRoster, bool bLog, bool bFouls = false)
	{
		FMatch M;
		static FSD2MatchRules HcRules;
		HcRules.Falls = ESD2FallRule::Anywhere;
		HcRules.bKnockOuts = false;
		HcRules.bRopeBreaks = false;
		HcRules.bRingOutCount = false;
		HcRules.bSubmissions = true;
		HcRules.bHardcore = !bFouls;
		HcRules.bDisqualification = bFouls;
		HcRules.Stage = 0;
		FSD2AiShared Sh;
		Sh.Referee = &M.Ref;
		Sh.Setup = FSD2AiMatchSetup::FromRules(HcRules, 2);
		Sh.Rng.Index = (uint8)RandIndex;
		M.BFile = FString::FromInt(BRoster);
		M.Setup(-1200, 1200);
		M.BFile = TEXT("StoneCold");
		M.RefRules = &HcRules;
		FSD2Weapon WA(0x0B), WB(BRoster == 3 ? 0x32 : BRoster == 10 ? 0x13 : BRoster == 12 ? 0x15 : 0x0B);
		WA.Rng = WB.Rng = &Sh.Rng;
		WA.Slot = 0;
		WB.Slot = 1;
		M.Props = { &WA, &WB, &M.TableL, &M.TableR };
		for (FSD2Fighter* F : { &M.A, &M.B })
		{
			F->Rules = &HcRules;
			F->Everyone = { &M.A, &M.B };
			F->SharedRng = &Sh.Rng;
		}
		ArmMen(M, WA, WB);
		FHardcoreCpuStats S;
		M.A.OnNotify = [&](FName N, int32) { S.Swaps += N == TEXT("WeaponFromUnderRing"); };
		M.B.OnNotify = [&](FName N, int32) { S.Swaps += N == TEXT("WeaponFromUnderRing"); };
		FSD2CpuController CA, CB;
		CA.Init(M.A, nullptr, 2);
		CB.Init(M.B, nullptr, 2);
		CA.SetShared(&Sh);
		CB.SetShared(&Sh);
		uint16 PrevA = 0, PrevB = 0;
		int32 PrevMot[2] = { -1, -1 };
		bool bWasCarry[2] = { true, true }, bOwn[2] = { true, true };
		FSD2Prop* Own[2] = { &WA, &WB };
		for (; S.Ticks < 40000 && M.Ref.Result == ESD2MatchResult::None; ++S.Ticks)
		{
			const uint16 PadA = CA.Tick(0);
			const uint16 PadB = CB.Tick(0);
			M.Step(PadA, PadA & ~PrevA, PadB, PadB & ~PrevB);
			Sh.EndFrame();
			FSD2Fighter* F[2] = { &M.A, &M.B };
			const uint16 Pads[2] = { PadA, PadB };
			for (int32 w = 0; w < 2; ++w)
			{
				const int32 Id = F[w]->Runner.Id;
				if (Id != PrevMot[w])
				{
					S.PickUps += Id == 0x5E4;
					S.Swings += Id == 0x5E7 || Id == 0x5E8 || Id == 0x5E9 || Id == 0x5EA;
					S.Smashes += Id == 0x5EB;
					S.Throws += Id == 0x5E5 || Id == 0x5E6;
					if (Id >= 0x5E7 && Id <= 0x5EB)
					{
						int32& First = w == 0 ? S.FirstRockSwing : S.FirstHHHSwing;
						if (First < 0)
						{
							First = S.Ticks;
							(w == 0 ? S.FirstRockSwingId : S.FirstHHHSwingId) = Id;
						}
					}
					if (bLog && S.Ticks < 400)
					{
						Info(FString::Printf(TEXT("hardcore cpu t=%d W%d %x/%d pad %04x loc %d carry %d"), S.Ticks, w, Id, F[w]->Runner.Var, Pads[w], F[w]->Location, F[w]->Carried() != nullptr));
					}
					PrevMot[w] = Id;
				}
				const bool bCarry = F[w]->Carried() != nullptr;
				if (bWasCarry[w] && !bCarry)
				{
					++S.Drops;
					if (S.FirstDrop < 0) S.FirstDrop = S.Ticks;
				}
				bWasCarry[w] = bCarry;
				if (bOwn[w] && F[w]->Carried() == Own[w]) ++S.OwnKeptTicks[w];
				else bOwn[w] = false;
				S.FloorTicks += F[w]->Location == 1;
				if ((F[w]->Flags & 0xC00) == 0x800)
				{
					++S.PinHolds;
					S.PinLocation = F[w]->Location;
				}
			}
			PrevA = PadA;
			PrevB = PadB;
		}
		S.Result = (int32)M.Ref.Result;
		S.Winner = M.Ref.Winner;
		M.Props.Reset();
		return S;
	}

	void TestHardcoreCpuMatch(bool bLog)
	{
		FSD2MotionLibrary::Get().EnsureLoaded();
		// the opening, from SD2's RAND() index at the bell (17, RE/dumps/hardcore/snap_cpu4.jsonl; the LCG 0): the recomp's CPUs
		// (snap_cpu3, The Rock vs Triple H) - both 0x5FD -> 0x5DE, Triple H's pole swing 0x5E9 (Cross + Down) at tick 9.5, the
		// Rock's 0x5E8 (Cross) at 13, the Rock hit and his chair down at 18
		{
			const FHardcoreCpuStats S = RunHardcoreCpuMatch(17, 3, bLog);
			Check(S.FirstHHHSwing >= 0 && S.FirstHHHSwing <= 30 && S.FirstRockSwing >= 0 && S.FirstRockSwing <= 40 && S.FirstDrop >= 0 && S.FirstDrop <= 60,
				FString::Printf(TEXT("hardcore CPU opening: Triple H's first swing %x at tick %d (recomp 0x5E9 at 9.5), the Rock's %x at %d (recomp 0x5E8 at 13), "
					"the first weapon down at %d (recomp 18)"), S.FirstHHHSwingId, S.FirstHHHSwing, S.FirstRockSwingId, S.FirstRockSwing, S.FirstDrop));
		}
		// whole matches: the result, the weapon use and the floor against the recomp's COM vs COM matches (rec_cpu1: The Rock vs
		// The Undertaker, pinfall at clock 4614; rec_cpu2 / cpu3: The Rock vs Triple H, pinfall at 7645, 12 pick-ups, 39 swings, 1
		// smash, no throws, no swaps, floor about 1 % / cpu1 6 %)
		struct FRun { int32 Index, B; };
		const FRun Runs[] = { { 17, 3 }, { 34, 3 }, { 77, 2 }, { 120, 2 }, { 200, 3 }, { 5, 2 } };
		int32 Decided = 0, PickUps = 0, Swings = 0, Smashes = 0, Throws = 0, Swaps = 0, Matches = 0;
		double Floor = 0.0, Ticks = 0.0;
		for (const FRun& R : Runs)
		{
			const FHardcoreCpuStats S = RunHardcoreCpuMatch(R.Index, R.B, false);
			++Matches;
			Decided += (S.Result == (int32)ESD2MatchResult::Pinfall || S.Result == (int32)ESD2MatchResult::Submission) ? 1 : 0;
			PickUps += S.PickUps; Swings += S.Swings; Smashes += S.Smashes; Throws += S.Throws; Swaps += S.Swaps;
			Floor += 50.0 * S.FloorTicks / FMath::Max(1, S.Ticks);
			Ticks += S.Ticks;
			Info(FString::Printf(TEXT("hardcore CPU match (Rock vs %s, RAND() %d): %d ticks, result %d winner %d, own weapons kept %d / %d ticks, first drop %d, "
				"pick-ups %d, swings %d, smashes %d, throws %d, swaps %d, drops %d, floor %.0f%%, pin-hold ticks %d (last on loc %d)"),
				R.B == 3 ? TEXT("Triple H") : TEXT("The Undertaker"), R.Index, S.Ticks, S.Result, S.Winner, S.OwnKeptTicks[0], S.OwnKeptTicks[1], S.FirstDrop,
				S.PickUps, S.Swings, S.Smashes, S.Throws, S.Swaps, S.Drops, 50.0 * S.FloorTicks / FMath::Max(1, S.Ticks), S.PinHolds, S.PinLocation));
		}
		Check(Decided == Matches && PickUps > 0 && Swings > 0 && Swaps == 0,
			FString::Printf(TEXT("hardcore CPU matches: %d / %d decided (pinfall / give up), per match %.0f ticks, %.1f pick-ups, %.1f swings, %.1f smashes, "
				"%.1f throws, %d swaps, floor %.0f%% (recomp: 4614 / 7645 ticks, 12 pick-ups, 39 swings, 1 smash, 0 throws, 0 swaps, floor 1..6 %%)"),
				Decided, Matches, Ticks / Matches, double(PickUps) / Matches, double(Swings) / Matches, double(Smashes) / Matches, double(Throws) / Matches, Swaps,
				Floor / Matches));
	}

	/** the multi-man rows (BE: the first decision ends it, FUN_8004F1B0), the TIME LIMIT TITLE's holder rules (CA: only the
	 *  holder can be pinned, a fall makes its winner the holder through the CB flow, FSD2ContinuousMatch) and the type rules of
	 *  FUN_800aebc4 (the HARDCORE title only in hardcore matches; no TITLE SELECT for the one on two / three) */
	void TestHardcoreRulesMulti()
	{
		FSD2MotionLibrary::Get().EnsureLoaded();
		// ---- BE: three legal men, one decided -> the result at once (with BE / C3 / CA), else he is eliminated (A6 4)
		for (int32 Mode = 0; Mode < 2; ++Mode)
		{
			FSD2Fighter W[3];
			for (int32 i = 0; i < 3; ++i)
			{
				SD2LoadWrestler(W[i], TEXT("TheRock"));
				W[i].Index = i;
				W[i].Init(-1500 + 1500 * i, 0, 0);
			}
			FSD2MatchRules R;
			R.Falls = ESD2FallRule::Anywhere;
			R.bRingOutCount = false;
			R.bFirstFallWins = Mode == 0;
			FSD2Referee Ref;
			W[2].Decide(3, 0);
			Ref.Tick({ &W[0], &W[1], &W[2] }, R);
			if (Mode == 0)
			{
				Check(Ref.Result == ESD2MatchResult::Pinfall && Ref.Winner == 0 && Ref.Loser == 2,
					FString::Printf(TEXT("hardcore: BE (triple threat / fatal 4 way) - the first fall ends the match (result %d winner %d loser %d)"), (int32)Ref.Result, Ref.Winner, Ref.Loser));
			}
			else
			{
				Check(Ref.Result == ESD2MatchResult::None && W[2].MatchRole == 4,
					FString::Printf(TEXT("hardcore: without BE (battle royal) the decided man is eliminated (A6 %d, result %d)"), W[2].MatchRole, (int32)Ref.Result));
			}
		}

		// ---- CA + CB: the armed pin (0x15B1) on a man who does not hold the title is let go at once; on the holder it is counted,
		// the fall makes the pinner the holder and the match goes on (recomp TIME LIMIT TITLE: the holder from the bell, slot 0)
		for (int32 Holder : { 0, 1 })
		{
			FMatch M;
			static FSD2MatchRules R;
			R.Falls = ESD2FallRule::Anywhere;
			R.bKnockOuts = false;
			R.bRopeBreaks = false;
			R.bRingOutCount = false;
			R.bHardcore = true;
			R.bTitleHolder = true;
			R.bContinuous = true;
			FSD2ContinuousMatch Cont;
			Cont.Falls[Holder] = 1;
			M.Setup(-700, 700);
			M.RefRules = &R;
			M.Ref.Continuous = &Cont;
			for (FSD2Fighter* F : { &M.A, &M.B })
			{
				F->Rules = &R;
				F->Referee = &M.Ref;
			}
			M.A.DebugStartPaired(M.B, 0x15B1);
			const int32 T1 = M.RunUntil([&] { return M.A.Runner.Var == 1; }, 150);
			M.A.bPinArmed = true;
			M.B.Stun = 300;
			int32 MaxCount = 0;
			const int32 T = M.RunUntil([&] { MaxCount = FMath::Max(MaxCount, M.Ref.Count); return M.Ref.Result != ESD2MatchResult::None || M.A.Runner.Var != 1; }, 200);
			if (Holder == 1)
			{
				const bool bFall = M.Ref.Result == ESD2MatchResult::Pinfall && M.Ref.Winner == M.A.Index;
				const bool bScored = bFall && Cont.ScoreFall(M.Ref, { &M.A, &M.B }, R);
				Check(T1 >= 0 && bFall && bScored && Cont.Falls[0] == 1 && Cont.Falls[1] == 0 && M.B.Decided == 0 && M.Ref.Result == ESD2MatchResult::None,
					FString::Printf(TEXT("hardcore: TIME LIMIT TITLE - the pin on the holder is a fall (after %d ticks), the pinner holds the title now (%d %d), the match goes on"),
						T, Cont.Falls[0], Cont.Falls[1]));
			}
			else
			{
				Check(T1 >= 0 && M.Ref.Result == ESD2MatchResult::None && MaxCount == 0 && M.A.Runner.Var == 2,
					FString::Printf(TEXT("hardcore: TIME LIMIT TITLE - a pin on a man without the title is let go at once (var %d after %d ticks, count %d)"),
						M.A.Runner.Var, T, MaxCount));
				// nor can he be made to give up / KO'd (FUN_80050920 / FUN_80050A24 on the holder only)
				Check(!M.B.FallsCountForTest() && M.A.FallsCountForTest(), TEXT("hardcore: TIME LIMIT TITLE - only the holder is eligible for a give up / KO roll"));
			}
		}

		// ---- FUN_800aebc4's type rules: the HARDCORE title (4) is offered only in hardcore matches (the champion against the no. 1
		// contender of its table); no TITLE SELECT in a HARDCORE one on two / three
		{
			FSD2Rankings Save;
			Save.Load();
			const int32 Champ = Save.Champion(4);
			int32 Contender = -1;
			for (int32 c = 0; c < 200 && Contender < 0; ++c)
			{
				if (Save.RankOf(4, c) == 1) Contender = c;
			}
			TArray<FSD2MuEntrant> E;
			E.AddDefaulted(2);
			E[0].CharId = Champ;
			E[1].CharId = Contender;
			E[1].Team = 1;
			auto Mask = [&](const TCHAR* Type)
			{
				const USD2MatchTypeData* T = USD2MatchTypeData::FindByName(Type);
				return T ? FSD2TitleSelect::ComputeMask(Save, E, *T) : -2;
			};
			const int32 Hc = Mask(TEXT("MT_Hardcore_Single"));
			const int32 Single = Mask(TEXT("MT_Single"));
			const int32 Handicap = Mask(TEXT("MT_Hardcore_OneOnTwo"));
			Check(Champ == 40 && Hc > 0 && (Hc & 0x10) && (Single <= 0 || !(Single & 0x10)) && Handicap == -1,
				FString::Printf(TEXT("hardcore: HARDCORE champion %d vs no. 1 contender %d - HARDCORE offers 0x%x (bit 4), SINGLE 0x%x (no bit 4), ONE ON TWO %d (none)"),
					Champ, Contender, Hc, Single, Handicap));
		}
	}
