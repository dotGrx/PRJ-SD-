// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// DISQUALIFICATION (included inside the SD2CombatTest commandlet's test class). SmackDown! 2 has no such rule, so there is nothing to compare it with: what
// is a foul, who loses, what the computer players keep from doing, and that nothing of it is there while the option is off.

	/** 0 = nothing happened, else the result, the winner and the loser as one number: 1101 = disqualification, 0 has won, 1 has lost */
	static int32 Verdict(const FSD2Referee& Ref)
	{
		return Ref.Result == ESD2MatchResult::None ? 0 : (int32)Ref.Result * 100 + Ref.Winner * 10 + Ref.Loser;
	}

	/** runs What with the option on and off, and tells the two answers */
	static TPair<int32, int32> OnAndOff(TFunctionRef<int32(const FSD2MatchRules&)> What)
	{
		static FSD2MatchRules On, Off;
		On = Off = FSD2MatchRules();
		On.bDisqualification = true;
		const int32 First = What(On);
		return { First, What(Off) };
	}

	void TestFouls()
	{
		auto Begin = [](FMatch& M, const FSD2MatchRules& R)
		{
			M.Setup(-450, 450);
			M.RefRules = &R;
			M.A.Rules = M.B.Rules = &R;
			M.A.Referee = M.B.Referee = &M.Ref;
			M.Step();
		};
		{
			const TPair<int32, int32> R = OnAndOff([&Begin](const FSD2MatchRules& Rules)
			{
				FMatch M;
				Begin(M, Rules);
				M.B.TakeItemHit(&M.A, M.B.BoneT[1] + FVector(-300, 0, 0), 0x2);
				M.Step();
				return Verdict(M.Ref);
			});
			Check(R.Key == 1110 && R.Value == 0, FString::Printf(TEXT("disqualification: who hits the other one with a thing has lost (%d), without the option he goes on (%d)"), R.Key, R.Value));
		}
		{
			const TPair<int32, int32> R = OnAndOff([&Begin](const FSD2MatchRules& Rules)
			{
				FMatch M;
				Begin(M, Rules);
				M.B.TakeItemHit(nullptr, M.B.BoneT[1] + FVector(-300, 0, 0), 0x2);
				M.Step();
				return Verdict(M.Ref);
			});
			Check(R.Key == 0 && R.Value == 0, TEXT("disqualification: a thing that falls on somebody by itself is nobody's foul"));
		}
		{
			const TPair<int32, int32> R = OnAndOff([&Begin](const FSD2MatchRules& Rules)
			{
				FMatch M;
				Begin(M, Rules);
				for (const uint16 Button : { SD2Pad::Cross, SD2Pad::Circle, SD2Pad::Triangle })
				{
					M.Press(Button);
					M.RunUntil([&M] { return M.A.State == ESD2FighterState::Free && M.B.State == ESD2FighterState::Free; }, 300);
				}
				return M.B.Deeds.HitsTaken > 0 ? Verdict(M.Ref) : -1;
			});
			Check(R.Key == 0 && R.Value == 0, FString::Printf(TEXT("disqualification: a strike, a grapple and a run are no fouls (%d, %d)"), R.Key, R.Value));
		}
		{
			const TPair<int32, int32> R = OnAndOff([&Begin](const FSD2MatchRules& Rules)
			{
				FMatch M;
				Begin(M, Rules);
				M.B.Decide(SD2Defeat::Pinned, 0);
				M.B.TakeItemHit(&M.A, M.B.BoneT[1] + FVector(-300, 0, 0), 0x2);
				M.Step();
				return Verdict(M.Ref);
			});
			Check(R.Key == 101 && R.Value == 101, FString::Printf(TEXT("disqualification: who was beaten before the foul stays beaten (%d, %d)"), R.Key, R.Value));
		}
		{
			const TPair<int32, int32> R = OnAndOff([&Begin](const FSD2MatchRules& Rules)
			{
				FMatch M;
				Begin(M, Rules);
				Stage(M.B, -4600, 2000, 1024);
				M.RunUntil([&M] { return M.Ref.Count == 3; }, 600);
				M.B.TakeItemHit(&M.A, M.B.BoneT[1] + FVector(-300, 0, 0), 0x2);
				M.Step();
				return M.Ref.Count == 0 || !Rules.bDisqualification ? Verdict(M.Ref) : -1;
			});
			Check(R.Key == 1110 && R.Value == 0, FString::Printf(TEXT("disqualification: the count outside does not go on after a foul (%d, %d)"), R.Key, R.Value));
		}
		{
			// IRON MAN: a fall for the other one, and on it goes; while it is announced nothing else counts
			const TPair<int32, int32> R = OnAndOff([&Begin](const FSD2MatchRules& Rules)
			{
				static FSD2MatchRules Iron;
				Iron = Rules;
				Iron.bContinuous = Iron.bFallsScore = true;
				FSD2ContinuousMatch Cont;
				FMatch M;
				Begin(M, Iron);
				M.Ref.Continuous = &Cont;
				int32 Falls = 0;
				for (int32 n = 0; n < 2; ++n)
				{
					M.B.TakeItemHit(&M.A, M.B.BoneT[1] + FVector(-300, 0, 0), 0x2);
					M.Step();
					Falls += Cont.ScoreFall(M.Ref, { &M.A, &M.B }, Iron) ? 1 : 0;
				}
				return Falls * 100 + Cont.Falls[0] * 10 + Cont.Falls[1] + (M.Ref.Result == ESD2MatchResult::None && !M.Ref.bClockStopped ? 0 : 1000);
			});
			Check(R.Key == 101 && R.Value == 0, FString::Printf(TEXT("disqualification: in an IRON MAN match a foul is a fall for the other one (%d, %d)"), R.Key, R.Value));
		}
	}

	void TestFoulsOfOthers()
	{
		// the third one is a referee or the manager of the first
		auto Begin = [](FRefMatch& M, const FSD2MatchRules& R, bool bManager)
		{
			M.Setup(3);
			M.Rules.bDisqualification = R.bDisqualification;
			M.W[2].ControlType = bManager ? ESD2MatchRole::Manager : ESD2MatchRole::Referee;
			M.W[2].Team = bManager ? 0 : 2;
			M.Step();
		};
		auto Strike = [](FRefMatch& M, int32 Who, int32 Whom)
		{
			Stage(M.W[Who], -400, 0, 3072);
			Stage(M.W[Whom], 400, 0, 1024);
			Stage(M.W[3 - Who - Whom], 0, 2200, 2048);
			M.W[Who].Opponent = &M.W[Whom];
			M.W[Who].TargetSlot = Whom;
			M.Press(Who, SD2Pad::Cross);
			M.RunUntil([&] { return M.W[Whom].Deeds.HitsTaken > 0 || M.Ref.Result != ESD2MatchResult::None; }, 60);
			M.Step();
		};
		{
			const TPair<int32, int32> R = OnAndOff([&](const FSD2MatchRules& Rules)
			{
				FRefMatch M;
				Begin(M, Rules, true);
				Strike(M, 2, 1);
				return M.W[1].Deeds.HitsTaken > 0 ? Verdict(M.Ref) : -1;
			});
			Check(R.Key == 1110 && R.Value == 0, FString::Printf(TEXT("disqualification: when a manager strikes the opponent his man has lost (%d, %d)"), R.Key, R.Value));
		}
		{
			const TPair<int32, int32> R = OnAndOff([&](const FSD2MatchRules& Rules)
			{
				FRefMatch M;
				Begin(M, Rules, true);
				Strike(M, 1, 2);
				const int32 Hit = M.W[2].Deeds.HitsTaken > 0 ? Verdict(M.Ref) : -1;
				// ... and he turns the next one round: he only defends himself
				M.W[2].DefendsWith = M.W[2].Runner.Id;
				M.W[2].NoteFoul(M.W[1]);
				M.Step();
				return Hit == 0 ? Verdict(M.Ref) : Hit;
			});
			Check(R.Key == 0 && R.Value == 0, FString::Printf(TEXT("disqualification: a manager may be struck, and may defend himself (%d, %d)"), R.Key, R.Value));
		}
		{
			// how long he defends himself: as long as the motion lasts
			FRefMatch M;
			Begin(M, FSD2MatchRules(), true);
			M.W[2].StartPlain(0x14A);
			M.W[2].DefendsWith = 0x14A;
			M.W[2].StartPlain(0x14A);
			const bool bSame = M.W[2].DefendsWith == 0x14A;
			M.W[2].StartPlain(0xDC);
			Check(bSame && M.W[2].DefendsWith == -1, TEXT("disqualification: with his next motion he attacks again"));
		}
		{
			const TPair<int32, int32> R = OnAndOff([&](const FSD2MatchRules& Rules)
			{
				FRefMatch M;
				Begin(M, Rules, false);
				Strike(M, 0, 2);
				return M.W[2].Deeds.HitsTaken > 0 ? Verdict(M.Ref) : -1;
			});
			Check(R.Key == 1110 && R.Value == 0, FString::Printf(TEXT("disqualification: who goes for the referee has lost (%d, %d)"), R.Key, R.Value));
		}
		{
			const TPair<int32, int32> R = OnAndOff([&](const FSD2MatchRules& Rules)
			{
				FRefMatch M;
				Begin(M, Rules, false);
				M.W[0].Opponent = &M.W[1];
				M.W[0].NoteFoul(M.W[2]);                                   // (the referee stood in the way of a blow for the other one)
				M.W[2].NoteFoul(M.W[0]);                                   // (the referee himself may do anything)
				M.Step();
				return Verdict(M.Ref);
			});
			Check(R.Key == 0 && R.Value == 0, TEXT("disqualification: a blow that only happens to hit the referee is no foul, and he commits none"));
		}
		{
			// two teams: the partner on the apron with a thing
			const TPair<int32, int32> R = OnAndOff([&](const FSD2MatchRules& Rules)
			{
				FRefMatch M;
				M.Setup(4);
				M.Rules.bDisqualification = Rules.bDisqualification;
				for (int32 i = 2; i < 4; ++i)
				{
					M.W[i].ControlType = ESD2MatchRole::Wrestler;
					M.W[i].MatchRole = SD2Role::NotLegal;
				}
				M.Step();
				M.W[0].TakeItemHit(&M.W[2], M.W[0].BoneT[1] + FVector(-300, 0, 0), 0x2);
				M.Step();
				const int32 Friend = Verdict(M.Ref);
				M.W[0].TakeItemHit(&M.W[3], M.W[0].BoneT[1] + FVector(-300, 0, 0), 0x2);
				M.Step();
				return Friend == 0 ? Verdict(M.Ref) : -1;
			});
			Check(R.Key == 1101 && R.Value == 0, FString::Printf(TEXT("disqualification: a partner's foul costs his team the match, a thing that hits his own man does not (%d, %d)"), R.Key, R.Value));
		}
	}

	void TestDisqualificationOfTheComputer()
	{
		// two of them, both with a thing in their hands and things around them
		int32 Used = 0, Fouls = 0, PickedUp = 0, Before = 0, Dropped = 0;
		FString Results;
		for (const int32 Seed : { 11, 77, 140 })
		{
			const FHardcoreCpuStats Free = RunHardcoreCpuMatch(Seed, 3, false);
			const FHardcoreCpuStats Ours = RunHardcoreCpuMatch(Seed, 3, false, true);
			Before += Free.Swings + Free.Throws + Free.Smashes;
			Used += Ours.Swings + Ours.Throws + Ours.Smashes;
			PickedUp += Ours.PickUps;
			Dropped += Ours.Drops;
			Fouls += Ours.Result == (int32)ESD2MatchResult::Disqualification ? 1 : 0;
			Results += FString::Printf(TEXT(" %d after %d"), Ours.Result, Ours.Ticks);
		}
		Check(Before > 5 && Used == 0 && PickedUp == 0 && Dropped >= 6 && Fouls == 0,
			FString::Printf(TEXT("disqualification: computer players put their things down (%d) and use none: %d, picked up %d (HARDCORE: %d); results:%s"), Dropped, Used, PickedUp, Before, *Results));

		// a manager of theirs beside the ring, for a minute
		int32 Blows[2] = { 0, 0 }, Went[2] = { 0, 0 }, Verdicts = 0;
		for (int32 k = 0; k < 2; ++k)
		{
			for (const int32 Seed : { 5, 60, 200 })
			{
				FRefMatch M;
				M.Setup(3);
				M.Rules.bDisqualification = k == 1;
				M.Rules.bRingOutCount = false;
				FSD2Fighter& Him = M.W[2];
				Him.ControlType = ESD2MatchRole::Manager;
				Him.Team = 0;
				Stage(M.W[1], -4600, 600, 1024);
				Stage(Him, -4600, -1500, 0);
				Him.TargetFirstEnemy();
				FSD2AiShared Sh;
				Sh.Referee = &M.Ref;
				Sh.Setup = FSD2AiMatchSetup::FromRules(M.Rules, 2);
				Sh.Rng.Index = (uint8)Seed;
				FSD2CpuController C;
				C.Init(Him, nullptr, 2);
				C.SetShared(&Sh);
				uint16 Prev = 0;
				FVector Was = Him.RootWorld();
				for (int32 t = 0; t < 1800; ++t)
				{
					const uint16 Pad = C.Tick(0);
					const uint16 Held[4] = { 0, 0, Pad, 0 }, Pressed[4] = { 0, 0, uint16(Pad & ~Prev), 0 };
					Prev = Pad;
					M.Step(Held, Pressed);
					Sh.EndFrame();
					Went[k] += FVector::Dist(Was, Him.RootWorld()) > 10.0 ? 1 : 0;
					Was = Him.RootWorld();
				}
				Blows[k] += M.W[1].Deeds.HitsTaken;
				Verdicts += k == 1 && M.Ref.Result != ESD2MatchResult::None ? 1 : 0;
			}
		}
		Check(Blows[0] > 0 && Blows[1] == 0 && Verdicts == 0 && Went[1] > 100,
			FString::Printf(TEXT("disqualification: a computer's manager keeps his hands off the opponent (%d blows, without the option %d) and still walks about (%d frames, %d)"), Blows[1], Blows[0],
				Went[1], Went[0]));
	}

	void TestDisqualificationRules()
	{
		// where it can be chosen; whatever was chosen, SD2's own block of rules is the same
		FString Offers;
		bool bBlocks = true, bNever = true;
		int32 NumOffers = 0;
		for (const USD2MatchTypeData* Type : USD2MatchTypeData::FindAll())
		{
			const FSD2MatchRuleSetup S = FSD2MatchRuleSetup::For(Type);
			const bool bCan = Type->Options.Disqualification == ESD2RuleOption::PlayersChoice;
			FSD2MatchRules With = S.Rules;
			With.bDisqualification = true;
			bBlocks &= With.ToBlock() == S.Rules.ToBlock();
			bNever &= S.Rules.bDisqualification == (bCan && USD2GameData::GetOptions().bDisqualification);
			bNever &= !bCan || (!S.Rules.bHardcore && !S.Rules.bCage && !S.Rules.bCell && !S.Rules.bLadder && !S.Rules.bTables && !S.Rules.bCasket && !S.Rules.bIQuit && !S.Rules.bOverTheTop);
			NumOffers += bCan ? 1 : 0;
			Offers += bCan ? TEXT(" ") + Type->GetName() : FString();
		}
		Check(NumOffers == 12 && bBlocks && bNever, FString::Printf(TEXT("disqualification: a choice in %d kinds of match, never where everything is allowed:%s"), NumOffers, *Offers));
		Check(!USD2GameData::Get()->Options.bDisqualification && FSD2GameOptions::GetSwitches().Contains(TEXT("bDisqualification")), TEXT("disqualification: off until somebody chooses it, and one of the options that are saved"));

		const USD2FrontEndData* Menus = USD2GameData::Get()->FrontEnd.LoadSynchronous();
		int32 Rows = 0;
		for (int32 p = 0; Menus && p < Menus->Rules.Pages.Num(); ++p)
		{
			for (const FSD2RulesRow& Row : Menus->Rules.Pages[p].Rows)
			{
				Rows += Row.Rule == ESD2RulesRow::Disqualification && Row.Option == TEXT("bDisqualification") && Row.Values.Num() == 2 && Row.Values[Row.Default].Number == 0 ? 1 : 0;
			}
		}
		Check(Rows == 1, FString::Printf(TEXT("disqualification: a row of the RULES (%d)"), Rows));

		const USD2MatchEndData* End = USD2GameData::GetMatchEnd();
		const FSD2ResultMessage* Message = End ? End->Find(ESD2MatchResult::Disqualification) : nullptr;
		Check(Message && Message->bBell && Message->bWinnersPose && Message->Pictures.Num() == 1 && Message->Pictures[0].Picture, TEXT("disqualification: the bell, its message, the winner"));

		// a title stays where it is; else it is a win like any other
		FSD2Rankings R;
		R.Load();
		if (!R.Titles || R.Tables.Num() == 0)
		{
			Check(false, TEXT("disqualification: the rankings are there"));
			return;
		}
		const int32 Title = R.Tables[0].Title, Champion = R.ManAt(Title, 0), Second = R.ManAt(Title, 1), Third = R.ManAt(Title, 2);
		FSD2Rankings T = R;
		FSD2RankedMatch M = RankedMatch(T, { Champion }, { Second }, Second, 1 << (Title - 1));
		M.Result = ESD2MatchResult::Disqualification;
		T.AfterMatch(M);
		const bool bStays = T.Champion(Title) == Champion && T.RankingOf(Title) == R.RankingOf(Title);
		FSD2Rankings N = R, P = R;
		M = RankedMatch(N, { Second }, { Third }, Third, 0);
		P.AfterMatch(M);
		M.Result = ESD2MatchResult::Disqualification;
		N.AfterMatch(M);
		Check(bStays && N.RankingOf(Title) == P.RankingOf(Title), TEXT("disqualification: no title changes hands by it, in the rankings it is a win"));
	}

	void TestDisqualification()
	{
		TestFouls();
		TestFoulsOfOthers();
		TestDisqualificationOfTheComputer();
		TestDisqualificationRules();
	}
