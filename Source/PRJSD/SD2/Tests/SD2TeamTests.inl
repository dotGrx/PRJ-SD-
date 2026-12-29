// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// Stables and managers (included inside the SD2CombatTest commandlet's test class): what a new game has, who comes into it later, and the way through CREATE A STABLE and
// CREATE A MANAGER with the pad. That both look and answer as the original does is seen beside recordings of it (RE/tools/menu_capture/compare_teams.py).

	/** goes through one of the two programs, the way a player does */
	struct FTeamsWalk
	{
		FSD2MenuArt Art;
		FSD2TeamsFlow Flow;
		FSD2Rng Rng;

		void Frame(uint16 Held = 0)
		{
			FSD2MenuCanvas C;
			Flow.Tick({ Held, 0, 0, 0 }, 1, C);
		}
		FString State() const { return Flow.DebugState(); }
		/** the page, its words and its window have come and wait */
		bool Rests() const { return Flow.IsFinished() || State().Contains(TEXT("Waits/")) || State().Contains(TEXT("box waits")); }
		void Press(uint16 Button)
		{
			Frame(Button);
			for (int32 i = 0; i < 90; ++i)
			{
				Frame();
			}
		}
		void Press(std::initializer_list<uint16> Buttons)
		{
			for (uint16 Button : Buttons)
			{
				Press(Button);
			}
		}
		bool To(const USD2TeamScreensData& Look, USD2MatchSetupSubsystem& Setup, bool bManagers)
		{
			Flow.Begin(Art, Look, Setup, Rng, bManagers);
			for (int32 i = 0; i < 400 && Flow.GetPage() == ESD2TeamPage::None; ++i)
			{
				Frame();
			}
			Press(0);
			return Flow.GetPage() == (bManagers ? ESD2TeamPage::Managers : ESD2TeamPage::Stables);
		}
	};

	void TestTeams()
	{
		const USD2TeamLibrary* Library = USD2GameData::GetTeams();
		const USD2RosterData* Roster = USD2GameData::GetRoster();
		if (!Library || !Roster)
		{
			Check(false, TEXT("TEAMS: the game has stables and managers (DA_SD2_Teams)"));
			return;
		}
		int32 NumLocked = 0;
		for (const TObjectPtr<USD2TeamData>& T : Library->Teams)
		{
			NumLocked += T->bLocked;
		}
		auto Count = [](const FSD2Teams& T) { int32 n = 0; for (const FSD2Stable& S : T.Stables) { n += S.IsThere(); } return n; };

		// ---- who comes into the game later
		FSD2Teams Teams = TeamsOfANewGame();
		const int32 AtFirst = Library->Teams.Num() - NumLocked;
		Check(Teams.Stables.Num() == Library->NumStables && Teams.Pairs.Num() == Library->NumPairs && Count(Teams) == AtFirst && NumLocked > 0 && Teams.FreeStable() == AtFirst,
			FString::Printf(TEXT("TEAMS: a new game has %d stables, %d more are waiting, and room for %d"), AtFirst, NumLocked, Library->NumStables));
		Teams.Learn([](const USD2WrestlerData&) { return false; });
		Check(Count(Teams) == AtFirst, TEXT("TEAMS: nobody new is there, no stable comes"));
		const USD2TeamData* Waiting = Library->Teams[Library->Teams.IndexOfByPredicate([](const USD2TeamData* T) { return T->bLocked; })];
		const USD2WrestlerData* Last = Waiting->Stable.Members.Last().LoadSynchronous();
		Teams.Learn([Last](const USD2WrestlerData& W) { return &W == Last; });
		Check(Count(Teams) == AtFirst + 1 && Teams.Stables[AtFirst] == Waiting->Stable && Teams.Knows(Waiting), TEXT("TEAMS: its last man is there, so is the stable: ") + Waiting->Stable.Describe());
		Teams.Stables[AtFirst] = FSD2Stable();
		Teams.Learn([](const USD2WrestlerData& W) { return true; });
		Check(Count(Teams) == Library->Teams.Num() - 1 && !Teams.Stables.Contains(Waiting->Stable), TEXT("TEAMS: a stable that was broken up doesn't come back by itself"));

		// ---- who belongs together
		const FSD2Stable& Some = Teams.Stables[0];
		const USD2WrestlerData* A = Some.Members[0].LoadSynchronous();
		const USD2WrestlerData* B = Some.Members[1].LoadSynchronous();
		Check(Teams.Find({ A, B }) == &Some && Teams.Find({ B, A }) == &Some && !Teams.Find({}) && Teams.AreTogether(A, B), TEXT("TEAMS: two men of a stable are found, whoever is named first"));
		const FSD2ManagerPair& Pair = Teams.Pairs[0];
		Check(Teams.ManagerOf(Pair.Wrestler.LoadSynchronous()) == Pair.Manager.LoadSynchronous() && Teams.ManOf(Pair.Manager.LoadSynchronous()) == Pair.Wrestler.LoadSynchronous()
			&& !Teams.ManagerOf(nullptr) && !Teams.ManOf(Pair.Wrestler.LoadSynchronous()), TEXT("TEAMS: somebody's manager, and whose manager they are"));

		// ---- the two programs, in a game that is saved by itself
		USD2DataSubsystem& Data = *GEngine->GetEngineSubsystem<USD2DataSubsystem>();
		const FSD2Unlocks UnlocksBefore = Data.Unlocks;
		{
			FGameToSave G;
			FTeamsWalk Walk;
			const USD2TeamScreensData* Look = Walk.Art.Load() ? Walk.Art.LoadTeams() : nullptr;
			Check(Look && G.Setup && G.Saves && G.Season && G.Season->Open(), TEXT("TEAMS: the screens have their data (DA_SD2_TeamScreens)"));
			if (!Look || !G.Setup || !G.Saves || !G.Season)
			{
				return;
			}
			using namespace SD2Pad;
			const FSD2Teams Before = G.Setup->GetTeams();
			const int32 Free = Before.FreeStable(), Revision = G.Saves->GetRevision();
			Check(Walk.To(*Look, *G.Setup, false), TEXT("CREATE A STABLE opens: ") + Walk.State());
			Walk.Press({ Down, Cross });
			Check(Walk.Flow.GetPage() == ESD2TeamPage::Stable && Walk.Flow.Ctx.bNew && Walk.Flow.Ctx.Stable == Free, TEXT("NEW takes the first free place: ") + Walk.State());
			// its name: the cursor of ENTER A NAME stands on DECISION, the letters are above; START goes back there
			Walk.Press({ Cross, Up, Up, Cross, Start, Cross });
			Check(Walk.Flow.GetPage() == ESD2TeamPage::Stable && Walk.Flow.Ctx.GetStable().GetName().TrimStartAndEnd().Len() == 1, TEXT("NAME: a letter: ") + Walk.State());
			// two members
			Walk.Press({ Down, Cross, Cross, Cross, Down, Cross, Down, Cross, Start, Cross });
			Check(Walk.Flow.GetPage() == ESD2TeamPage::Stable && Walk.Flow.Ctx.GetStable().Members.Num() == 2, TEXT("MEMBERS: ") + Walk.Flow.Ctx.GetStable().Describe());
			Check(G.Setup->GetTeams() == Before && G.Saves->GetRevision() == Revision, TEXT("...the game knows nothing of it before DECISION"));
			const FSD2Stable Made = Walk.Flow.Ctx.GetStable();
			Walk.Press({ Start, Cross });
			Check(Walk.Flow.GetPage() == ESD2TeamPage::Stables && G.Setup->GetTeams().Stables[Free] == Made && Made.IsThere(), TEXT("DECISION: it is one of the game's: ") + Walk.State());
			Check(G.Saves->GetRevision() > Revision && G.Saves->GetSlot(0).Game && G.Saves->GetSlot(0).Game->Teams == G.Setup->GetTeams(), TEXT("...and is saved by itself"));
			Walk.Press(Triangle);
			for (int32 i = 0; i < 300; ++i)
			{
				Walk.Frame();
			}
			Check(Walk.Flow.IsFinished(), TEXT("Triangle leads out of it: ") + Walk.State());

			// ---- a ready-made one gets another name (SD2 has no room for a letter there: RE/original_bugs.md P21)
			Walk.To(*Look, *G.Setup, false);
			Walk.Press({ Down, Down, Down, Cross });
			for (int32 i = Walk.Flow.Ctx.Stable; i > 0; --i)
			{
				Walk.Press(Up);
			}
			Walk.Press({ Cross, Cross, Cross, Up, Up, Cross, Start, Cross });
			const FString Was = Before.Stables[0].GetName(), Is = Walk.Flow.Ctx.GetStable().GetName();
			Check(Walk.Flow.GetPage() == ESD2TeamPage::Stable && Walk.Flow.Ctx.Stable == 0 && Is.Len() == Was.Len() + 1 && Is.StartsWith(Was, ESearchCase::CaseSensitive),
				FString::Printf(TEXT("EDIT, NAME: '%s' becomes '%s': %s"), *Was, *Is, *Walk.State()));

			// ---- a new pair: somebody without a manager, and a manager who is free
			const int32 FreePair = G.Setup->GetTeams().FreePair();
			Check(Walk.To(*Look, *G.Setup, true), TEXT("CREATE A MANAGER opens: ") + Walk.State());
			Walk.Press({ Down, Cross });
			Check(Walk.Flow.GetPage() == ESD2TeamPage::Wrestler && Walk.Flow.Ctx.Pair == FreePair, TEXT("NEW begins with SELECT SUPERSTAR: ") + Walk.State());
			auto Choose = [&](bool bManager)
			{
				const TArray<const USD2WrestlerData*> People = Walk.Flow.Ctx.GetPeople().FilterByPredicate([&](const USD2WrestlerData* W) { return Walk.Flow.Ctx.CanManage(W) == bManager; });
				const int32 n = People.IndexOfByPredicate([&](const USD2WrestlerData* W) { return !Walk.Flow.Ctx.IsInAnotherPair(W, bManager); });
				for (int32 i = 0; i < n; ++i)
				{
					Walk.Press(Down);
				}
				Walk.Press({ Cross, Cross });
				return n == INDEX_NONE ? nullptr : People[n];
			};
			const USD2WrestlerData* Man = Choose(false);
			Check(Man && Walk.Flow.GetPage() == ESD2TeamPage::Manager, TEXT("...and goes on with SELECT MANAGER: ") + Walk.State());
			const USD2WrestlerData* Manager = Choose(true);
			Check(Manager && Walk.Flow.GetPage() == ESD2TeamPage::Pair, TEXT("...and then both are there: ") + Walk.State());
			Walk.Press({ Start, Cross });
			Check(Walk.Flow.GetPage() == ESD2TeamPage::Managers && G.Setup->GetTeams().ManagerOf(Man) == Manager && G.Setup->GetTeams().ManOf(Manager) == Man,
				FString::Printf(TEXT("DECISION: %s comes out with %s"), Man ? *Man->DisplayName : TEXT("-"), Manager ? *Manager->DisplayName : TEXT("-")));

			// ---- the original's slips (RE/original_bugs.md P19, P18): START on an empty place, X on somebody who can't be taken and on the one who is there already
			Walk.Press({ Down, Down, Cross });
			const bool bChooses = Walk.Flow.GetPage() == ESD2TeamPage::ChoosePair;
			const int32 Empty = G.Setup->GetTeams().FreePair();
			for (int32 i = Walk.Flow.Ctx.Pair; i < Empty; ++i)
			{
				Walk.Press(Down);
			}
			Walk.Press({ Start, Cross });
			Check(bChooses && Empty != INDEX_NONE && Walk.Flow.GetPage() == ESD2TeamPage::ChoosePair, TEXT("SELECT EDIT: START takes no empty place: ") + Walk.State());
			for (int32 i = Empty; i > FreePair; --i)
			{
				Walk.Press(Up);
			}
			Walk.Press({ Start, Cross });
			Check(Walk.Flow.GetPage() == ESD2TeamPage::Pair && !Walk.Flow.Ctx.bNew && Walk.Flow.Ctx.Pair == FreePair, TEXT("...but the pair that is shown: ") + Walk.State());
			Walk.Press({ Down, Cross });
			const TArray<const USD2WrestlerData*> Managers = Walk.Flow.Ctx.GetPeople().FilterByPredicate([&](const USD2WrestlerData* W) { return Walk.Flow.Ctx.CanManage(W); });
			const int32 Taken = Managers.IndexOfByPredicate([&](const USD2WrestlerData* W) { return Walk.Flow.Ctx.IsInAnotherPair(W, true); }), Mine = Managers.IndexOfByKey(Manager);
			int32 At = 0;
			auto GoTo = [&](int32 n)
			{
				for (; At != n && n != INDEX_NONE; At += At < n ? 1 : -1)
				{
					Walk.Press(At < n ? Down : Up);
				}
			};
			GoTo(Taken);
			Walk.Press(Cross);
			Check(Taken != INDEX_NONE && Walk.Flow.GetPage() == ESD2TeamPage::Manager && Walk.Flow.Ctx.GetPair().Manager.LoadSynchronous() == Manager,
				TEXT("SELECT MANAGER: another pair's is refused, and who was there stays: ") + Walk.State());
			GoTo(Mine);
			Walk.Press({ Cross, Cross });
			Check(Walk.Flow.GetPage() == ESD2TeamPage::Pair && Walk.Flow.Ctx.GetPair().Manager.LoadSynchronous() == Manager, TEXT("...the pair's own can be taken again: ") + Walk.State());
			Walk.Press({ Start, Cross });
			Check(Walk.Flow.GetPage() == ESD2TeamPage::Managers && G.Setup->GetTeams().ManagerOf(Man) == Manager, TEXT("...and the pair is as it was: ") + Walk.State());

			// ---- through a file: a stable and a pair of one's own are still there
			const FSD2Teams There = G.Setup->GetTeams();
			G.Saves->Autosave();
			USD2GameSave* Read = G.Saves->GetSlot(0).Game ? ThroughAFile(*G.Saves->GetSlot(0).Game) : nullptr;
			G.Season->Take(nullptr);
			Check(G.Setup->GetTeams() == Before, TEXT("TEAMS: a new game has the first ones again"));
			G.Season->Take(Read);
			Check(Read && G.Setup->GetTeams() == There, TEXT("TEAMS: through a file they are as they were"));
			if (Read)
			{
				Read->Teams = FSD2Teams();
				G.Season->Take(Read);
				Check(G.Setup->GetTeams() == Before, TEXT("TEAMS: a game that was saved without any has those of a new one"));
			}
		}
		Data.Unlocks = UnlocksBefore;
	}
