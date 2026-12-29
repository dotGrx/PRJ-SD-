// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// Saving (included inside the SD2CombatTest commandlet's test class): the profile, the game that is saved by itself, the players' places and the page
// SAVE DATA. Nobody plays here, so everything stays in the memory; that the files are written and read is seen in the game (RE/agent/probes/keys_saves*.json).

	/** a game as it is when somebody plays, with all its subsystems, but without a player */
	struct FGameToSave
	{
		TStrongObjectPtr<UGameInstance> Game;
		USD2SaveSubsystem* Saves = nullptr;
		USD2SeasonSubsystem* Season = nullptr;
		USD2MatchSetupSubsystem* Setup = nullptr;

		FGameToSave() : Game(NewObject<UGameInstance>(GEngine))
		{
			Game->Init();
			Saves = Game->GetSubsystem<USD2SaveSubsystem>();
			Season = Game->GetSubsystem<USD2SeasonSubsystem>();
			Setup = Game->GetSubsystem<USD2MatchSetupSubsystem>();
		}
		~FGameToSave() { Game->Shutdown(); }
	};

	/** the file of a save game and back */
	static USD2GameSave* ThroughAFile(USD2GameSave& Game)
	{
		TArray<uint8> File;
		Game.HandlePreSave();
		return UGameplayStatics::SaveGameToMemory(&Game, File) ? Cast<USD2GameSave>(UGameplayStatics::LoadGameFromMemory(File)) : nullptr;
	}

	void TestSaves()
	{
		using EPhase = FSD2OptionsFlow::EPhase;
		USD2DataSubsystem& Data = *GEngine->GetEngineSubsystem<USD2DataSubsystem>();
		const TMap<FName, int32> OptionsBefore = Data.GetChanges();
		const FSD2Unlocks UnlocksBefore = Data.Unlocks;
		Data.SetChanges({});
		{
			FGameToSave G;
			Check(G.Saves && G.Season && G.Setup && G.Season->Open(), TEXT("SAVES: a game has its subsystems and a season"));
			if (!G.Saves || !G.Season || !G.Setup || !G.Season->Open())
			{
				return;
			}
			const int32 NumSlots = USD2GameData::Get()->Saving.NumSlots;
			auto IsEmpty = [&](int32 Slot) { return G.Saves->GetSlot(Slot).IsEmpty(); };
			Check(G.Saves->NumSlots() == NumSlots + 1 && NumSlots > 0 && IsEmpty(0) && IsEmpty(1), FString::Printf(TEXT("SAVES: %d places and the autosave, all empty"), NumSlots));

			// ---- the profile
			FSD2GameOptions New = Data.GetOptions();
			New.Difficulty = New.Difficulty == 2 ? 0 : 2;
			New.bRopeBreaks = !New.bRopeBreaks;
			Data.SetOptions(New);
			Check(Data.GetChanges().Num() == 2 && Data.GetChanges().FindRef(TEXT("Difficulty")) == New.Difficulty,
				TEXT("SAVES: the profile has the options that were changed, and only them"));
			G.Saves->SaveOptions();
			const TMap<FName, int32> Kept = Data.GetChanges();
			Data.SetChanges({});
			TMap<FName, int32> Old = Kept;
			Old.Add(TEXT("SomethingOfAnOlderGame"), 7);
			Data.SetChanges(Old);
			Check(Data.GetOptions() == New && Data.GetChanges().Num() == 2, TEXT("SAVES: ...and gives them back; an option there isn't any more is left out"));
			const USD2MatchTypeData* WithRecords = nullptr;
			for (const USD2MatchTypeData* Type : USD2MatchTypeData::FindAll())
			{
				WithRecords = Type->HasRecords() ? Type : WithRecords;
			}
			if (WithRecords)
			{
				TArray<FSD2MatchRecord> Records = G.Setup->GetRecords(*WithRecords);
				Check(Records.Num() == WithRecords->Records.Num(), TEXT("SAVES: as long as nobody has a record the match type's own ones are there"));
				Records[0].Wins = 98;
				G.Saves->SaveRecords(*WithRecords, Records);
				Check(G.Setup->GetRecords(*WithRecords)[0].Wins == 98, TEXT("SAVES: a record is in the profile"));
			}

			// ---- the autosave: only when there is something new
			const int32 Before = G.Saves->GetRevision();
			G.Saves->Autosave();
			Check(G.Saves->GetRevision() == Before && IsEmpty(0), TEXT("SAVES: nothing has happened, nothing is saved"));
			TArray<const USD2WrestlerData*> Men = SD2PlayableWrestlers();
			G.Season->bBeginsAnew = true;
			G.Season->GetRules().Enter({ Men[0]->Number }, {});
			G.Season->BeginIfWanted();
			G.Saves->Autosave();
			const FSD2SaveSlot& Auto = G.Saves->GetSlot(0);
			Check(Auto.Game && Auto.Game->Summary.bSeason && Auto.Game->Summary.Year == 1 && Auto.Game->Summary.Players == TArray<int32>({ Men[0]->Number }) && !Auto.Game->bShowIsOn,
				TEXT("SAVES: a season has begun, it is saved by itself: ") + G.Saves->GetDebugState());
			const int32 Begun = G.Saves->GetRevision();
			G.Season->MenuCursor = 2;
			G.Saves->Autosave();
			Check(G.Saves->GetRevision() == Begun, TEXT("SAVES: that the cursor has moved is no reason to save"));

			// ---- in the middle of a show
			FSD2SeasonShow& Show = G.Season->GetShow();
			Show.Begin();
			for (int32 i = 0; i < 40 && !(Show.GetStep() == ESD2ShowStep::Card && G.Season->Card.Match >= 2); ++i)
			{
				if (Show.GetStep() == ESD2ShowStep::Scene || Show.GetStep() == ESD2ShowStep::Fight || Show.GetStep() == ESD2ShowStep::Match)
				{
					const int32 Was = G.Saves->GetRevision();
					G.Saves->Autosave();
					Check(G.Saves->GetRevision() == Was, TEXT("SAVES: nothing is saved in the middle of a scene or a match"));
				}
				switch (Show.GetStep())
				{
				case ESD2ShowStep::Card: Show.Choose(true); break;
				case ESD2ShowStep::Scene: Show.SceneIsOver(1); break;
				case ESD2ShowStep::Fight: Show.FightIsOver(ESD2MatchResult::Pinfall, 0, 1); break;
				case ESD2ShowStep::Match: Show.MatchIsOver(ESD2MatchResult::Pinfall, 0, 1); break;
				case ESD2ShowStep::Versus:
					if (Show.IsSkipped())
					{
						Show.BeginGauges();
					}
					Show.VersusIsOver();
					break;
				default: i = 40; break;
				}
			}
			Check(Show.GetStep() == ESD2ShowStep::Card && G.Season->Card.Match >= 2, FString::Printf(TEXT("SAVES: a show is on, match %d comes next"), G.Season->Card.Match));
			bool bSaved = false;
			G.Saves->Save(1, [&bSaved](bool bWorked) { bSaved = bWorked; });
			const FString There = G.Season->DebugGet();
			USD2GameSave* First = G.Saves->GetSlot(1).Game;
			Check(bSaved && First && First->bShowIsOn && First->Card.Match == G.Season->Card.Match, TEXT("SAVES: the game is in place 1, with the show that is on"));

			// ---- another game, and back
			G.Season->Take(nullptr);
			Check(!G.Season->State.bBegun && !G.Season->IsShowOn() && G.Season->DebugGet() != There, TEXT("SAVES: a new game knows nothing of it"));
			USD2GameSave* Read = First ? ThroughAFile(*First) : nullptr;
			G.Season->Take(Read);
			Check(Read && Read->GetSavedDataVersion() == Read->GetLatestDataVersion() && G.Season->DebugGet() == There && G.Season->IsShowOn()
				&& G.Season->GetShow().GetStep() == ESD2ShowStep::Card, TEXT("SAVES: through a file everything is as it was, the show goes on from its card"));
			G.Season->Take(nullptr);
			Check(G.Saves->Load(1) && G.Season->DebugGet() == There && Auto.Game && Auto.Game->bShowIsOn, TEXT("SAVES: place 1 is loaded, from now on this is the game that is saved by itself"));
			Check(!G.Saves->Load(2) && G.Season->DebugGet() == There, TEXT("SAVES: an empty place can't be loaded, and nothing happens"));
			{
				// before the season is open: the show waits until then
				FGameToSave Later;
				Later.Season->Take(Read);
				const bool bWaits = Later.Season->IsShowOn();
				Later.Saves->Autosave();
				const bool bKept = Later.Saves->GetSlot(0).Game && Later.Saves->GetSlot(0).Game->bShowIsOn;
				Later.Season->Open();
				Check(bWaits && bKept && Later.Season->GetShow().GetStep() == ESD2ShowStep::Card && Later.Season->DebugGet() == There,
					TEXT("SAVES: a show that was on when the game was left waits until the season is opened, and isn't lost meanwhile"));
			}
			if (Read)
			{
				Read->State.Roles.Reset();
				G.Season->Take(Read);
				Check(!G.Season->State.bBegun && !G.Season->IsShowOn(), TEXT("SAVES: a season that can't go on is a new game"));
			}
			G.Saves->Load(1);

			// ---- the page SAVE DATA
			TUniquePtr<FOptionsWalk> Walk = MakeUnique<FOptionsWalk>();
			if (!Walk->Art.Load())
			{
				Check(false, TEXT("the game has a front end (DA_SD2_FrontEnd)"));
				return;
			}
			Walk->Flow.Games = G.Saves;
			Walk->Flow.Begin(Walk->Art);
			Walk->OpenPage(Walk->EntryOf(ESD2OptionsEntry::Saves));
			const FSD2SavesPage& Page = Walk->Flow.Saves;
			Check(Walk->OnPage() && Page.Rows.Num() == NumSlots + 2 && Page.SlotOf(0) == 0 && Page.SlotOf(1) == 1 && Page.Cursor == 1 && Page.NameOf(0) == Page.NameOf(1)
				&& !Page.NameOf(1).IsEmpty() && Page.NameOf(2) != Page.NameOf(1), TEXT("SAVE DATA: a row for the autosave, for each place and EXIT: ") + Page.DebugState());
			/** the value of a place's pop-up, and the answers to what is asked then */
			auto Do = [&](int32 Slot, int32 Value, bool bYes)
			{
				const bool bThere = Walk->Find(Slot, Value);
				Walk->Press(SD2Pad::Cross);
				FString Said;
				for (int32 i = 0; i < 400; ++i)
				{
					const FString Now = Page.GetBox().IsOpen() ? Page.GetBox().DebugState() : FString();
					if (Page.GetBox().IsWaiting())
					{
						Said += (Said.IsEmpty() ? TEXT("") : TEXT("; ")) + Now;
						if (bYes)
						{
							Walk->Press(SD2Pad::Left);
						}
						Walk->Press(SD2Pad::Cross);
					}
					Walk->Frame();
				}
				return bThere ? Said : TEXT("(it can't be reached)");
			};
			FString Said = Do(2, 0, true);
			Check(G.Saves->GetSlot(2).Game && Page.NameOf(2) == Page.NameOf(1), TEXT("SAVE DATA: an empty place takes the game at once: ") + Said + TEXT(" / ") + Page.DebugState());
			const USD2GameSave* Was = G.Saves->GetSlot(2).Game;
			Said = Do(2, 0, false);
			Check(G.Saves->GetSlot(2).Game == Was && !Said.IsEmpty(), TEXT("SAVE DATA: over another game only after a question, No: ") + Said);
			Said = Do(2, 0, true);
			Check(G.Saves->GetSlot(2).Game && G.Saves->GetSlot(2).Game != Was, TEXT("SAVE DATA: ...and Yes: ") + Said);
			G.Season->Take(nullptr);
			G.Saves->Autosave();
			Walk->Frame();
			Check(Page.NameOf(0) != Page.NameOf(1), TEXT("SAVE DATA: the autosave has no season any more: ") + Page.DebugState());
			Said = Do(2, 1, false);
			Check(!G.Season->State.bBegun, TEXT("SAVE DATA: LOAD, No: ") + Said);
			Said = Do(2, 1, true);
			Check(G.Season->State.bBegun && G.Season->DebugGet() == There && Page.NameOf(0) == Page.NameOf(1), TEXT("SAVE DATA: LOAD, Yes: ") + Said);
			Said = Do(2, 2, false);
			Check(!IsEmpty(2), TEXT("SAVE DATA: DELETE, No: ") + Said);
			Said = Do(2, 2, true);
			Check(IsEmpty(2) && !IsEmpty(1) && Page.Rows[2].Names.Num() == 1, TEXT("SAVE DATA: DELETE, Yes, only that one: ") + Said + TEXT(" / ") + Page.DebugState());
			Walk->Press(SD2Pad::Triangle);
			Check(Walk->ToTheMenu(), TEXT("SAVE DATA: Triangle leads back to the menu"));
			Info(TEXT("saves: ") + G.Saves->GetDebugState());
		}
		Data.SetChanges(OptionsBefore);
		Data.Unlocks = UnlocksBefore;
	}
