// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// Friends who run in during a SINGLE match (included inside the SD2CombatTest commandlet's test class; RE/interference_findings.md).
// Ground truth: the tables of the running game (1.3), its own arrival code (RE/tools/arrivals.py); the replays compare whole matches.

	void TestRunIns(bool bLog)
	{
		const USD2MatchTypeData* Type = USD2MatchTypeData::FindByName(TEXT("Single"));
		const USD2RunInFeature* RunIns = Type ? Type->FindFeature<USD2RunInFeature>() : nullptr;
		const USD2RosterData* Roster = USD2GameData::GetRoster();
		const FSD2Teams Teams = TeamsOfANewGame();
		if (!RunIns || !Roster || Teams.Known.IsEmpty())
		{
			Check(false, TEXT("runins: the SINGLE match with its helpers, the roster and the teams"));
			return;
		}

		// ---- who comes for whom
		const TMap<int32, TArray<int32>> Friends = {
			{ 3, { 4, 5, 51 } }, { 4, { 3, 5, 43 } }, { 5, { 3, 4 } }, { 8, { 52 } }, { 35, { 46 } }, { 12, { 42 } }, { 42, { 12 } }, { 16, { 55, 66 } }, { 55, { 16, 66 } },
			{ 66, { 16, 55 } }, { 49, { 50, 51 } }, { 50, { 49, 51 } }, { 51, { 49, 50 } }, { 21, { 22 } }, { 22, { 21 } }, { 19, { 20 } }, { 20, { 19 } }, { 23, { 24 } },
			{ 24, { 23 } }, { 25, { 26 } }, { 26, { 25 } }, { 27, { 28 } }, { 28, { 27 } }, { 31, { 32 } }, { 32, { 31 } }, { 56, { 57 } }, { 57, { 56 } } };
		int32 Alone = 0;
		FString Wrong;
		for (const FSD2RosterEntry& For : Roster->Wrestlers)
		{
			TArray<int32> Come;
			for (const FSD2RosterEntry& E : Roster->Wrestlers)
			{
				if (For.Wrestler && E.Wrestler && RunIns->WeightOf(*E.Wrestler, *For.Wrestler, *Roster, Teams) > 0)
				{
					Come.Add(E.Wrestler->Number);
				}
			}
			Come.Sort();
			const TArray<int32>* Want = For.Wrestler ? Friends.Find(For.Wrestler->Number) : nullptr;
			Alone += Come.Num() == 0 ? 1 : 0;
			if (Come != (Want ? *Want : TArray<int32>()))
			{
				Wrong += FString::Printf(TEXT(" %s:%d"), For.Wrestler ? *For.Wrestler->DisplayName : TEXT("?"), Come.Num());
			}
		}
		Check(Wrong.IsEmpty() && Alone == 41, FString::Printf(TEXT("runins: 27 wrestlers have somebody who comes, 41 have nobody (%d)%s"), Alone, *Wrong));

		// ---- the draw: up to seven have the same chance, in the roster's order
		auto Drawn = [&](const USD2WrestlerData& For, TArray<int32> Numbers, int32* Used = nullptr)
		{
			int32 n = 0;
			const USD2WrestlerData* H = RunIns->DrawHelper(For, *Roster, Teams, [&](int32 Below) { return Numbers[n++ % Numbers.Num()] % Below; });
			if (Used) *Used = n;
			return H ? H->Number : -1;
		};
		const USD2WrestlerData* TripleH = Roster->FindByNumber(3);
		const USD2WrestlerData* Kane = Roster->FindByNumber(8);
		const USD2WrestlerData* Rock = Roster->FindByNumber(0);
		// (the number that brings a certain one: the roster's order is not SD2's, their chances are)
		auto NumberFor = [&](int32 For, int32 Who)
		{
			for (int32 n = 0; n < 7; ++n)
			{
				if (Drawn(*Roster->FindByNumber(For), { n }) == Who) return n;
			}
			return -1;
		};
		int32 KaneDraws = 0, RockDraws = 0;
		const int32 Three[3] = { NumberFor(3, 4), NumberFor(3, 5), NumberFor(3, 51) };
		Check(Three[0] >= 0 && Three[1] >= 0 && Three[2] >= 0 && Three[0] + Three[1] + Three[2] == 3 && Drawn(*TripleH, { 252 + Three[2] }) == 51
			&& Drawn(*Kane, { 7 }, &KaneDraws) == 52 && KaneDraws == 0 && Drawn(*Rock, { 0 }, &RockDraws) == -1 && RockDraws == 0,
			TEXT("runins: Triple H's three by the number modulo 3; Paul Bearer without a draw; nobody for The Rock"));
		{
			// a created wrestler who is everybody's friend: his helper is looked for in the whole roster, 40 in a hundred
			USD2WrestlerData* Everybody = NewObject<USD2WrestlerData>();
			Everybody->Relations.bFriendOfAll = true;
			const int32 N = Roster->Wrestlers.Num();
			const int32 Edge = Roster->Wrestlers.IndexOfByPredicate([](const FSD2RosterEntry& E) { return E.Wrestler && E.Wrestler->Number == 21; });
			const int32 Cole = Roster->Wrestlers.IndexOfByPredicate([](const FSD2RosterEntry& E) { return E.Wrestler && E.Wrestler->Number == 53; });
			int32 Hit = 0, Miss = 0;
			const bool bSecond = Drawn(*Everybody, { Edge + N, 40, 100, Edge, 30, 109 }, &Hit) == 21 && Hit == 6;
			const bool bNobody = Drawn(*Everybody, { Cole, 0, 0 }, &Miss) == -1 && Miss == 3 * RunIns->MostTries;
			Check(bSecond && bNobody, FString::Printf(TEXT("runins: with eight and more somebody of the roster is drawn, his weight is his chance (%d draws); nobody after 300 tries (%d)"), Hit, Miss));
		}

		// ---- their places in the match: a draw that hits somebody who is there already is none
		auto Invited = [&](int32 A, int32 B, TArray<int32> Numbers)
		{
			TArray<FSD2MatchEntrant> Men;
			Men.SetNum(2);
			Men[0].Wrestler = const_cast<USD2WrestlerData*>(Roster->FindByNumber(A));
			Men[1].Wrestler = const_cast<USD2WrestlerData*>(Roster->FindByNumber(B));
			Men[0].Team = 0;
			Men[1].Team = 1;
			int32 n = 0;
			RunIns->Invite(Men, *Roster, Teams, [&](int32 Below) { return Numbers[n++ % Numbers.Num()] % Below; });
			FString S;
			for (int32 i = 2; i < Men.Num(); ++i)
			{
				const USD2WrestlerData* W = Men[i].Wrestler.Get();
				S += W ? FString::Printf(TEXT("%d/%d/%d/%d/%d "), W->Number, (int32)Men[i].Role, Men[i].Team, Men[i].StartStock, Men[i].MaxStock) : TEXT("- ");
			}
			return S;
		};
		const FString Both = Invited(12, 35, { 0 }), Hardys = Invited(27, 28, { 0 }), Dx = Invited(3, 4, { NumberFor(3, 4), NumberFor(4, 43) }),
			Same = Invited(16, 55, { NumberFor(16, 66), NumberFor(55, 66) }), Second = Invited(0, 8, { 0 });
		Check(Both == TEXT("42/3/0/1/2 46/3/1/1/2 ") && Hardys == TEXT("- - ") && Dx == TEXT("- 43/3/1/1/2 ") && Same == TEXT("66/3/0/1/2 - ") && Second == TEXT("- 52/3/1/1/2 "),
			FString::Printf(TEXT("runins: Eddie and Val get Chyna and Trish, the Hardys nobody, X-Pac does not help against himself, one man helps one side (%s| %s| %s| %s| %s)"), *Both, *Hardys, *Dx, *Same, *Second));

		// ---- when they come, and how
		FSD2Fighter Men[4];
		TArray<FSD2Fighter*> All;
		for (int32 i = 0; i < 4; ++i)
		{
			SD2LoadWrestler(Men[i], FString::FromInt(TArray<int32>{ 12, 35, 42, 46 }[i]));
			Men[i].Index = i;
			Men[i].Init(i * 800 - 400, 0, 0);
			Men[i].Team = i & 1;
			Men[i].ControlType = i < 2 ? ESD2MatchRole::Wrestler : ESD2MatchRole::ComesLater;
			if (i >= 2) USD2RunInFeature::Hide(Men[i]);
			All.Add(&Men[i]);
		}
		for (FSD2Fighter& F : Men) F.Everyone = All;
		FSD2Rng Rng;
		Rng.Index = 77;
		RunIns->DrawTimes(All, Rng);
		const int32 First = 3600 + (FSD2Rng::Table[77] - 128) * 7, Later = First + 1800 + (FSD2Rng::Table[78] - 128) * 7;
		Check(Men[0].ArrivesIn <= 0 && Men[1].ArrivesIn <= 0 && Men[2].ArrivesIn == First && Men[3].ArrivesIn == Later && Rng.Index == 79,
			FString::Printf(TEXT("runins: the first after %d frames (%d), the second after %d (%d)"), Men[2].ArrivesIn, First, Men[3].ArrivesIn, Later));

		const USD2ArenaCatalog* Arenas = USD2ArenaCatalog::Get();
		const USD2ArenaData* Ring = Arenas ? Arenas->LoadArena(0) : nullptr;
		const USD2ArenaData* King = Arenas ? Arenas->LoadArena(2) : nullptr;
		const USD2ArenaData* Back = Arenas ? Arenas->LoadArena(5) : nullptr;
		Check(Ring && King && Back && Ring->bHasAisle && King->bHasAisle && !Back->bHasAisle && Ring->AisleEnd.X == 0 && Ring->AisleEnd.Z == 10500 && Ring->AisleEnd.GetFacing() == 0
			&& King->AisleEnd.X == -8500 && King->AisleEnd.Z == 8500 && King->AisleEnd.GetFacing() == 0xE00, TEXT("runins: the ends of the aisles (0, 10500) and (-8500, 8500); none backstage"));
		if (!Ring || !King)
		{
			return;
		}
		RunIns->Tick(All, nullptr);
		const bool bWaits = Men[2].ArrivesIn == First && !(Men[2].Flags & SD2Flags::Solid);
		for (int32 t = 1; t < First; ++t) RunIns->Tick(All, &King->AisleEnd);
		const bool bNotYet = Men[2].ArrivesIn == 1 && !(Men[2].Flags & SD2Flags::Solid) && Men[2].Location == 0;
		RunIns->Tick(All, &King->AisleEnd);
		const FSD2Fighter& H = Men[2];
		Check(bWaits && bNotYet && H.ArrivesIn == 0 && (H.Flags & (SD2Flags::Solid | SD2Flags::NoBoundary)) == (SD2Flags::Solid | SD2Flags::NoBoundary) && H.Location == 1 && H.Runner.Id == 0x36
			&& H.Loco.X == -8500 && H.Loco.Z == 8500 && (H.Loco.Facing & 0xFFF) == 0xE00 && H.Loco.RunLock == 50 && H.EntryTimer == 30 && H.Opponent == &Men[1] && Men[3].ArrivesIn == Later - First,
			FString::Printf(TEXT("runins: the time stands still where there is no aisle; then he comes: motion %x at (%d, %d) facing %x, runs %d, protected %d, against W%d"), H.Runner.Id, H.Loco.X, H.Loco.Z,
				H.Loco.Facing & 0xFFF, H.Loco.RunLock, H.EntryTimer, H.Opponent ? H.Opponent->Index : -1));
	}
