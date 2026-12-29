// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// The scenes of the season's stories (included inside the SD2CombatTest commandlet's test class). Ground truth: RE/work/replay/event_*.txt, 21 scenes
// of the running game tick by tick (RE/tools/event_capture), and story_all.txt, all 1,820 that have a part, played by the reference that those
// recordings prove (RE/tools/story_ref.py).

	/** SD2's codes of the wipes */
	static int32 WipeCode(ESD2SceneWipe W)
	{
		switch (W)
		{
		case ESD2SceneWipe::Blaze:         return 3;
		case ESD2SceneWipe::FromWhite:     return 4;
		case ESD2SceneWipe::RedLight:      return 5;
		case ESD2SceneWipe::FromBlack:     return 6;
		case ESD2SceneWipe::ToBlack:       return 7;
		case ESD2SceneWipe::FromTheCorner: return 8;
		default:                           return 10;
		}
	}

	static ESD2SceneWipe WipeOf(int32 Code)
	{
		return Code == 6 ? ESD2SceneWipe::FromBlack : Code == 8 ? ESD2SceneWipe::FromTheCorner : ESD2SceneWipe::FromTheMiddle;
	}

	/** a scene without any actors */
	struct FStoryStage
	{
		TUniquePtr<FSD2Fighter> Men[4];
		TArray<TUniquePtr<FSD2SceneProp>> Props;
		FSD2RingSim Ring;
		TUniquePtr<FSD2ScenePlay> Play;
		bool bRing = false;

		/** Items: the codes of the eight places, -1 nothing */
		bool Begin(FSD2SceneCast& Cast, int32 Scene, TConstArrayView<int32> People, TConstArrayView<int32> Items)
		{
			const USD2SeasonData* Season = USD2GameData::GetSeason();
			const USD2StoryData* Look = USD2StoryData::Get();
			UDataTable* Table = Season ? Season->Stagings.LoadSynchronous() : nullptr;
			Cast.Staging = Table ? Table->FindRow<FSD2StagingRow>(*FString::Printf(TEXT("Staging_%d"), Scene), TEXT("story"), false) : nullptr;
			if (!Look || !Cast.Staging || !FSD2MotionLibrary::Get().SetStory(Cast.Staging->Motions.LoadSynchronous()))
			{
				return false;
			}
			bRing = Cast.bInTheRing;
			FSD2Fighter* Man[4] = {};
			for (int32 i = 0; i < 4; ++i)
			{
				if (const USD2WrestlerData* W = Cast.People[i] = People[i] == 255 ? nullptr : Season->FindPerson(People[i]))
				{
					Men[i] = MakeUnique<FSD2Fighter>();
					FSD2ScenePlay::Enter(*Men[i], *W, *W->FindCostume(false));
					Man[i] = Men[i].Get();
				}
			}
			TArray<FSD2SceneProp*> Things;
			for (const FSD2SceneItem& Item : Cast.Staging->Items)
			{
				const int32 Code = Items[Item.Person * 2 + Item.Place];
				const FSD2SceneThing* Thing = Man[Item.Person] ? Look->FindThing(Code) : nullptr;
				FSD2SceneProp* P = nullptr;
				if (Thing && Item.Things.Contains(Code))
				{
					P = Props.Add_GetRef(MakeUnique<FSD2SceneProp>()).Get();
					P->Size = FMath::RoundToInt32(Thing->Size * 0x1000);
				}
				Things.Add(P);
			}
			Play = MakeUnique<FSD2ScenePlay>(Cast, *Look, Man, Things, bRing ? &Ring : nullptr);
			return true;
		}

		bool Tick(uint16 Pressed)
		{
			const bool bOn = Play->Tick(Pressed);
			if (bOn && bRing)
			{
				Ring.Tick();
			}
			return bOn;
		}
	};

	/** the pad as the program reads it: ten times a tick, and what a button does is only seen by its repeat (800d3428) */
	struct FStoryPad
	{
		int32 Now = 0;
		int32 Held[16] = {};

		uint16 Read(const TSharedPtr<FJsonObject>& Tick)
		{
			int32 One = 0;
			Tick->TryGetNumberField(TEXT("pad"), One);
			const TArray<TSharedPtr<FJsonValue>>* Many = nullptr;
			Tick->TryGetArrayField(TEXT("pad"), Many);
			int32 Pressed = 0;
			for (int32 k = 0; k < (Many ? Many->Num() : 10); ++k)
			{
				const int32 Was = Now;
				Now = Many ? (int32)(*Many)[k]->AsNumber() : One;
				Pressed = Now & ~Was;
				for (int32 b = 0; b < 16; ++b)
				{
					Held[b] = (Now >> b) & 1 ? Held[b] + 1 : 0;
					if (Held[b] > 17)
					{
						Held[b] = 15;
						Pressed |= 1 << b;
					}
				}
			}
			return (uint16)Pressed;
		}
	};

	static TArray<int32> Ints(const TSharedPtr<FJsonObject>& O, const TCHAR* Field)
	{
		TArray<int32> Out;
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if (O->TryGetArrayField(Field, Values))
		{
			for (const TSharedPtr<FJsonValue>& V : *Values)
			{
				Out.Add((int32)V->AsNumber());
			}
		}
		return Out;
	}

	static TArray<TSharedPtr<FJsonObject>> StoryLines(const FString& File)
	{
		TArray<FString> Lines;
		TArray<TSharedPtr<FJsonObject>> Out;
		FFileHelper::LoadFileToStringArray(Lines, *File);
		for (const FString& Line : Lines)
		{
			TSharedPtr<FJsonObject> O;
			if (!Line.IsEmpty() && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Line), O))
			{
				Out.Add(O);
			}
		}
		return Out;
	}

	/** whole numbers of matrices: 12 shorts each */
	static TArray<int16> Shorts(const FString& Base64)
	{
		TArray<uint8> Bytes;
		FBase64::Decode(Base64, Bytes);
		TArray<int16> Out;
		Out.SetNumUninitialized(Bytes.Num() / 2);
		FMemory::Memcpy(Out.GetData(), Bytes.GetData(), Out.Num() * 2);
		return Out;
	}

	static int32 OffBy(const int16* Game, const FSD2Mat3& R, const FVector& T)
	{
		int32 Off = 0;
		for (int32 i = 0; i < 9; ++i)
		{
			Off = FMath::Max(Off, FMath::Abs(Game[i] - R.M[i]));
		}
		for (int32 i = 0; i < 3; ++i)
		{
			Off = FMath::Max(Off, FMath::Abs(Game[9 + i] - (int32)T[i]));
		}
		return Off;
	}

	/** the view as the program keeps it: squeezed to the lines the television shows */
	static void DrawnView(const FSD2ScenePlay& Play, int32 (&Out)[12])
	{
		const SD2::FFixedMatrix V = FSD2MatchView::Drawn(Play.View);
		for (int32 i = 0; i < 9; ++i)
		{
			Out[i] = V.R[i / 3][i % 3];
		}
		for (int32 i = 0; i < 3; ++i)
		{
			Out[9 + i] = V.T[i];
		}
	}

	static TArray<int32> BoxNumbers(const FSD2SceneBox& B)
	{
		return { (int32)B.State, B.Clock, B.Wait, (int32)B.Phase, B.bAsks ? 1 : 0, B.Chosen, B.NumLines, B.Scroll, B.Delay };
	}

	/** the name of a sound that a part starts, from its code (800a8310; ue_story.py, say) */
	static FName SayOf(int32 Code)
	{
		return Code < 100 ? FName(*FString::Printf(TEXT("Voice_%02d"), Code)) : Code < 102 ? FName(TEXT("Song_SmackDown"))
			: Code < 0x75 ? FName(*FString::Printf(TEXT("Song_%02d"), Code - 0x65)) : Code < 0x79 ? FName(*FString::Printf(TEXT("ThemeOfPerson%d"), Code - 0x74))
			: Code == 0x79 ? FName(TEXT("SongOfTheShow")) : FName();
	}

	/** what is heard then, as the recordings have it: "GAME 8 1" */
	static FString DiscNameOf(const FSD2SceneCast& Cast, FName Say)
	{
		const FSD2SceneSound* S = USD2StoryData::Get()->Sounds.Find(Say);
		const FString Name = S ? Cast.WaveOf(*S).GetAssetName() : FString();
		FString Number;
		if (Name.Split(TEXT("_"), nullptr, &Number, ESearchCase::CaseSensitive, ESearchDir::FromEnd))
		{
			const TCHAR* File = Name.Contains(TEXT("_Voice_")) ? TEXT("VOIC") : Name.Contains(TEXT("_BGM_")) ? TEXT("GAME") : TEXT("WRES");
			return FString::Printf(TEXT("%s %d %d"), File, FCString::Atoi(*Number), S->bVoice ? 0 : 1);
		}
		return FString();
	}

	static bool BeginStory(FStoryStage& Set, FSD2SceneCast& Cast, const TSharedPtr<FJsonObject>& Head, int32 Show, bool bRing)
	{
		Cast.bInTheRing = bRing;
		if (const FSD2ShowKind* Kind = USD2GameData::GetSeason()->FindShow(Show))
		{
			Cast.SongOfTheShow = Kind->Music;
		}
		return Set.Begin(Cast, Head->GetIntegerField(TEXT("scene")), Ints(Head, TEXT("men")), Ints(Head, TEXT("items")));
	}

	/** a recorded scene, tick by tick, against everything that was read from the running game */
	void TestStoryRecording(const FString& File)
	{
		const TArray<TSharedPtr<FJsonObject>> L = StoryLines(File);
		Check(L.Num() > 2, FString::Printf(TEXT("story: %s can be read"), *File));
		if (L.Num() <= 2)
		{
			return;
		}
		const TSharedPtr<FJsonObject>& Head = L[0];
		const FString Name = Head->GetStringField(TEXT("name"));
		const TArray<TSharedPtr<FJsonValue>>& Words = Head->GetArrayField(TEXT("words"));
		const TArray<int32> Says = Ints(Head, TEXT("say"));
		FSD2SceneCast Cast;
		Cast.bSecondCamera = Head->GetIntegerField(TEXT("camera")) == 1;
		for (int32 i = 0; i < 6; ++i)
		{
			FString Text;
			Words[i]->TryGetString(Text);
			Cast.Lines[i] = Text.Replace(TEXT("\r"), TEXT("\n"));
			Cast.Says[i] = SayOf(Says[i]);
		}
		FString Camera;
		for (const TSharedPtr<FJsonValue>& P : Head->GetArrayField(TEXT("parts")))
		{
			P->AsObject()->TryGetStringField(TEXT("camera"), Camera);
		}
		Cast.bSecondInsteadOfFar = Camera == TEXT("B");
		Cast.Opening = ESD2SceneWipe::FromTheCorner;
		for (int32 i = 1; i < 4; ++i)
		{
			const TArray<TSharedPtr<FJsonValue>>* Wipes = nullptr;
			if (L[i]->TryGetArrayField(TEXT("wipes"), Wipes) && Wipes->Num() > 0)
			{
				Cast.Opening = WipeOf((int32)(*Wipes)[0]->AsArray()[0]->AsNumber());
				break;
			}
		}
		FStoryStage Set;
		const bool bBegins = BeginStory(Set, Cast, Head, Head->GetIntegerField(TEXT("show")), Head->GetIntegerField(TEXT("stage")) < 3);
		Check(bBegins, FString::Printf(TEXT("story: %s begins"), *Name));
		if (!bBegins)
		{
			return;
		}
		FSD2ScenePlay& Play = *Set.Play;

		TMap<FString, int32> Seen, Wrong;
		FString First;
		int32 Now = 0;
		auto Note = [&](const TCHAR* What, bool bRight)
		{
			++Seen.FindOrAdd(What);
			if (!bRight)
			{
				++Wrong.FindOrAdd(What);
				if (First.IsEmpty())
				{
					First = FString::Printf(TEXT("%s in tick %d"), What, Now);
				}
			}
		};
		FStoryPad Pad;
		bool bVoice = false;
		const TArray<int32> Bones = Ints(Head, TEXT("bones"));
		for (int32 i = 1; i + 1 < L.Num(); ++i)
		{
			const TSharedPtr<FJsonObject>& T = L[i];
			Now = i - 1;
			const bool bOn = Set.Tick(Pad.Read(T));
			Note(TEXT("length"), bOn);
			if (!bOn)
			{
				break;
			}
			Note(TEXT("part, tick"), T->GetIntegerField(TEXT("part")) == Play.Part && T->GetIntegerField(TEXT("t")) == Play.Clock);

			FString Mine, Game;
			for (const FSD2SoundCue& C : Play.Cues.Sounds)
			{
				Mine += FString::Printf(TEXT("%d %d,"), C.Sound, C.Volume);
			}
			const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
			if (T->TryGetArrayField(TEXT("sounds"), Values))
			{
				for (const TSharedPtr<FJsonValue>& V : *Values)
				{
					Game += FString::Printf(TEXT("%d %d,"), (int32)V->AsArray()[0]->AsNumber(), (int32)V->AsArray()[1]->AsNumber());
				}
			}
			Note(TEXT("sounds"), Mine == Game);
			Mine.Reset();
			Game.Reset();
			for (const FName Say : Play.Cues.Says)
			{
				Mine += DiscNameOf(Cast, Say) + TEXT(",");
			}
			bool bStops = false;
			if (T->TryGetArrayField(TEXT("music"), Values))
			{
				for (const TSharedPtr<FJsonValue>& V : *Values)
				{
					const TArray<TSharedPtr<FJsonValue>>* Song = nullptr;
					if (!V->TryGetArray(Song))
					{
						bStops |= V->AsString() == TEXT("fade");
					}
					else if ((*Song)[0]->AsString() != TEXT("volume"))
					{
						Game += FString::Printf(TEXT("%s %d %d,"), *(*Song)[0]->AsString(), (int32)(*Song)[1]->AsNumber(), (int32)(*Song)[2]->AsNumber());
					}
				}
			}
			Note(TEXT("music"), Mine == Game && bStops == Play.Cues.bFades);

			const TArray<TSharedPtr<FJsonValue>>* Men = nullptr;
			if (!T->TryGetArrayField(TEXT("men"), Men))
			{
				continue;                                            // (its memory was not read in time)
			}
			for (int32 m = 0; m < 4; ++m)
			{
				const FSD2Fighter* Man = Play.GetMan(m);
				const TArray<TSharedPtr<FJsonValue>>* His = nullptr;
				const bool bThere = (*Men)[m]->TryGetArray(His);
				Note(TEXT("persons"), bThere == (Man != nullptr));
				if (!bThere || !Man)
				{
					continue;
				}
				auto Number = [&](int32 k) { return (int32)(*His)[k]->AsNumber(); };
				const FSD2MotionRunner& Run = Man->Runner;
				Note(TEXT("motions"), Number(0) == Run.Id && Number(1) == Run.Var && Number(2) == Run.Sel && Number(3) == Run.Frame && Number(4) == Run.Ticks);
				Note(TEXT("who is seen"), (Number(5) != 0) == Play.IsSeen(m));
				bool bShapes = true;
				for (int32 g = 0; g < 8; ++g)
				{
					bShapes &= ((int32)(*His)[6]->AsArray()[g]->AsNumber() & 0xFF) == Man->PartVariant[g];
				}
				Note(TEXT("shapes"), bShapes);
				const TArray<int16> M = Shorts((*His)[7]->AsString());
				for (int32 b = 0; b < Bones.Num(); ++b)
				{
					Note(TEXT("bones"), OffBy(&M[12 * b], Man->BoneR[Bones[b]], Man->BoneT[Bones[b]]) == 0);
				}
			}

			TMap<int32, const TArray<TSharedPtr<FJsonValue>>*> There;
			T->TryGetArrayField(TEXT("items"), Values);
			for (const TSharedPtr<FJsonValue>& V : *Values)
			{
				There.Add((int32)V->AsArray()[0]->AsNumber(), &V->AsArray());
			}
			for (int32 p = 0; p < Play.NumProps(); ++p)
			{
				const FSD2SceneItem& Item = Cast.Staging->Items[p];
				const TArray<TSharedPtr<FJsonValue>>* const* It = There.Find(Item.Person * 2 + Item.Place);
				const FSD2SceneProp* P = Play.GetProp(p);
				Note(TEXT("things that are seen"), (It != nullptr) == (P && P->bSeen));
				if (It && P)
				{
					Note(TEXT("things"), (int32)(**It)[1]->AsNumber() == P->Record && OffBy(Shorts((**It)[3]->AsString()).GetData(), P->ModelR, P->ModelT) == 0);
				}
			}

			const TArray<int32> Cam = Ints(T, TEXT("cam"));
			int32 View[12];
			DrawnView(Play, View);
			Note(TEXT("camera"), FMemory::Memcmp(Cam.GetData(), View, sizeof(View)) == 0);

			TArray<int32> Box = Ints(T, TEXT("box"));
			if (Box.Num() > 0)
			{
				Box[4] = Box[4] == 10;
				Box[8] &= 0xFFF;
				Note(TEXT("text box"), Box == BoxNumbers(Play.Box));
			}
			else
			{
				Note(TEXT("text box"), Play.Box.State == FSD2SceneBox::EState::Shut && Play.Box.Delay == 0);
			}
			const TArray<int32> Rect = Ints(T, TEXT("rect"));
			if (Rect.Num() > 0)
			{
				Note(TEXT("text box as it is drawn"), Rect[2] == 2 * Play.Box.Shown.X && Rect[3] == 2 * Play.Box.Shown.Y);
			}
			Mine.Reset();
			Game.Reset();
			for (const FSD2ScenePlay::FWipe& W : Play.Wipes)
			{
				Mine += FString::Printf(TEXT("%d %d,"), WipeCode(W.Kind), W.Clock);
			}
			if (T->TryGetArrayField(TEXT("wipes"), Values))
			{
				for (const TSharedPtr<FJsonValue>& V : *Values)
				{
					Game += FString::Printf(TEXT("%d %d,"), (int32)V->AsArray()[0]->AsNumber(), (int32)V->AsArray()[1]->AsNumber());
				}
			}
			Note(TEXT("wipes"), Mine == Game);
			int32 Mat = SD2::MatY;
			T->TryGetNumberField(TEXT("mat"), Mat);
			Note(TEXT("mat"), !Set.bRing || Mat == SD2::MatY + Set.Ring.MatOffset);
		}
		Now = L.Num() - 2;
		Note(TEXT("end"), !Set.Tick(0));
		Note(TEXT("answer"), L.Last()->GetObjectField(TEXT("end"))->GetIntegerField(TEXT("answer")) == Play.GetAnswer());

		FString Report, Bad;
		for (const TPair<FString, int32>& S : Seen)
		{
			Report += FString::Printf(TEXT("%s %d, "), *S.Key, S.Value);
			if (const int32* W = Wrong.Find(S.Key))
			{
				Bad += FString::Printf(TEXT("%s %d, "), *S.Key, *W);
			}
		}
		Info(FString::Printf(TEXT("story %s: %s"), *Name, *Report));
		Check(Wrong.Num() == 0, FString::Printf(TEXT("story: %s, %d ticks, is the game's own%s"), *Name, L.Num() - 2,
			*(Wrong.Num() ? FString::Printf(TEXT(" (wrong: %sfirst: %s)"), *Bad, *First) : FString())));
	}

	/** all the numbers of a tick, as story_ref.py (numbers) puts them together */
	static TArray<int32> StoryNumbers(const FSD2ScenePlay& Play, const FSD2SceneCast& Cast, TConstArrayView<int32> Items)
	{
		TArray<int32> N;
		auto Add = [&N](const FSD2Mat3& R, const FVector& T)
		{
			N.Append(R.M, 9);
			N.Append({ (int32)T.X, (int32)T.Y, (int32)T.Z });
		};
		N.Append({ Play.Part, Play.Clock, Play.GetAnswer() });
		for (int32 m = 0; m < 4; ++m)
		{
			if (const FSD2Fighter* Man = Play.GetMan(m))
			{
				N.Append({ Man->Runner.Id, Man->Runner.Var, Man->Runner.Sel, Man->Runner.Frame, Man->Runner.Ticks, Play.IsSeen(m) ? 1 : 0 });
				for (int32 g = 0; g < 8 && Play.IsSeen(m); ++g)
				{
					N.Add(Man->PartVariant[g]);
				}
				for (int32 b = 0; b < 31; ++b)
				{
					Add(Man->BoneR[b], Man->BoneT[b]);
				}
			}
		}
		for (int32 p = 0; p < Play.NumProps(); ++p)
		{
			const FSD2SceneProp* P = Play.GetProp(p);
			if (P && P->bSeen)
			{
				N.Append({ Items[Cast.Staging->Items[p].Person * 2 + Cast.Staging->Items[p].Place], P->Record });
				Add(P->ModelR, P->ModelT);
			}
		}
		int32 View[12];
		DrawnView(Play, View);
		N.Append(View, 12);
		const FSD2SceneBox& B = Play.Box;
		if (B.Shown.X >= 0)
		{
			N.Append(BoxNumbers(B));
			N.Append({ 2 * B.Shown.X, 2 * B.Shown.Y });
		}
		else
		{
			N.Append({ (int32)B.State, B.Delay });
		}
		for (const FSD2ScenePlay::FWipe& W : Play.Wipes)
		{
			N.Append({ WipeCode(W.Kind), W.Clock });
		}
		for (const FSD2SoundCue& C : Play.Cues.Sounds)
		{
			N.Append({ C.Sound, C.Volume });
		}
		for (const FName Say : Play.Cues.Says)
		{
			N.Add(FCString::Atoi(*Say.ToString().RightChop(6)));     // (only voices of the motions: these scenes have no Says)
		}
		return N;
	}

	/** every scene of the season, by a check value for each tick */
	void TestAllStories()
	{
		const TArray<TSharedPtr<FJsonObject>> L = StoryLines(*SD2RecordedFile(TEXT("work/replay/story_all.txt")));
		Check(L.Num() > 1800, TEXT("story: the reference for all scenes can be read"));
		int32 Ticks = 0, Right = 0, Scenes = 0, Whole = 0, Shown = 0;
		for (const TSharedPtr<FJsonObject>& H : L)
		{
			FSD2SceneCast Cast;
			Cast.bSecondCamera = H->GetIntegerField(TEXT("camera")) == 1;
			Cast.bSecondInsteadOfFar = H->GetIntegerField(TEXT("spare")) == 1;
			Cast.Opening = WipeOf(H->GetIntegerField(TEXT("wipe")));
			for (int32 i = 0; i < 6; ++i)
			{
				Cast.Lines[i] = H->GetArrayField(TEXT("lines"))[i]->AsString();
			}
			TMap<int32, uint16> Pressed;
			for (const auto& P : H->GetObjectField(TEXT("pressed"))->Values)
			{
				Pressed.Add(FCString::Atoi(*FString(P.Key)), (uint16)P.Value->AsNumber());
			}
			const int32 Scene = H->GetIntegerField(TEXT("scene"));
			const TArray<int32> Items = Ints(H, TEXT("items"));
			const FString Crc = H->GetStringField(TEXT("crc"));
			FStoryStage Set;
			if (!BeginStory(Set, Cast, H, 0, H->GetBoolField(TEXT("ring"))))
			{
				Check(false, FString::Printf(TEXT("story: scene %d begins"), Scene));
				continue;
			}
			++Scenes;
			const int32 Last = H->GetIntegerField(TEXT("ticks"));
			int32 Wrong = INDEX_NONE;
			for (int32 t = 0; t < Last && Wrong == INDEX_NONE; ++t)
			{
				const uint16* P = Pressed.Find(t);
				const bool bOn = Set.Tick(P ? *P : 0);
				const TArray<int32> N = StoryNumbers(*Set.Play, Cast, Items);
				const uint32 Mine = FCrc::MemCrc32(N.GetData(), N.Num() * sizeof(int32)) & 0xFFFF;
				++Ticks;
				if (bOn && Mine == FParse::HexNumber(*Crc.Mid(4 * t, 4)))
				{
					++Right;
					continue;
				}
				Wrong = t;
				if (Shown++ < 12)
				{
					FString All;
					for (int32 k = FMath::Max(0, N.Num() - 45); k < N.Num(); ++k)
					{
						All += FString::Printf(TEXT("%d "), N[k]);
					}
					Info(FString::Printf(TEXT("story: scene %d differs in tick %d (%d numbers: %s)"), Scene, t, N.Num(), *All));
				}
			}
			Whole += Wrong == INDEX_NONE && !Set.Tick(0) && Set.Play->GetAnswer() == H->GetIntegerField(TEXT("answer"));
		}
		Check(Whole == L.Num() && Scenes == L.Num(), FString::Printf(TEXT("story: %d of %d scenes run as in SmackDown! 2 (%d of %d ticks compared)"), Whole, L.Num(),
			Right, Ticks));
	}

	/** the texts with the names put in: the reference has the first row of each scene */
	void TestStoryTexts()
	{
		const USD2SeasonData* Season = USD2GameData::GetSeason();
		const UDataTable* Rows = Season->Scenes.LoadSynchronous();
		TMap<FName, int32> FirstRow;
		for (const FName Name : Rows->GetRowNames())
		{
			const int32 Number = FCString::Atoi(*Name.ToString().RightChop(6));
			int32& First = FirstRow.FindOrAdd(Rows->FindRow<FSD2SeasonSceneRow>(Name, TEXT("story"))->Staging, Number);
			First = FMath::Min(First, Number);
		}
		int32 Lines = 0, Right = 0;
		FString Wrong;
		for (const TSharedPtr<FJsonObject>& H : StoryLines(*SD2RecordedFile(TEXT("work/replay/story_all.txt"))))
		{
			const int32* Row = FirstRow.Find(*FString::Printf(TEXT("Staging_%d"), H->GetIntegerField(TEXT("scene"))));
			const FSD2SeasonSceneRow* R = Row ? Rows->FindRow<FSD2SeasonSceneRow>(*FString::Printf(TEXT("Scene_%d"), *Row), TEXT("story")) : nullptr;
			const USD2WrestlerData* People[4] = {};
			const TArray<int32> Men = Ints(H, TEXT("men"));
			for (int32 i = 0; i < 4; ++i)
			{
				People[i] = Season->FindPerson(Men[i]);
			}
			for (int32 i = 0; R && i < R->Lines.Num(); ++i)
			{
				if (R->Lines[i].IsNone())
				{
					continue;
				}
				const FString Mine = FSD2SceneCast::Finish(*Season, R->Lines[i], People, [&](FName) { return People[0]; },
					[](int32 Ahead) { return FString(Ahead ? TEXT("THE NEXT SHOW") : TEXT("THE SHOW")); });
				const FString Game = H->GetArrayField(TEXT("lines"))[i]->AsString();
				++Lines;
				Right += Mine == Game;
				if (Mine != Game && Wrong.Len() < 600)
				{
					Wrong += FString::Printf(TEXT(" [%s: %s | %s]"), *R->Lines[i].ToString(), *Mine, *Game);
				}
			}
		}
		Check(Lines > 3000 && Right == Lines, FString::Printf(TEXT("story: %d of %d texts read as in SmackDown! 2%s"), Right, Lines, *Wrong));
	}

	/** two of the season's scenes have nobody in them, and a question can be without a text: SD2 stops there */
	void TestStoriesWithoutAnEnd()
	{
		FSD2SceneCast Cast;
		FStoryStage Empty;
		const int32 Nobody[4] = { 255, 255, 255, 255 };
		const int32 Nothing[8] = { -1, -1, -1, -1, -1, -1, -1, -1 };
		Check(Empty.Begin(Cast, 716, Nobody, Nothing) && !Empty.Play->HasParts() && !Empty.Tick(0), TEXT("story: a scene with nobody in it is over at once"));
		FSD2SceneCast Asks;
		FStoryStage Wordless;
		const int32 Four[4] = { 0, 1, 2, 3 };
		int32 Ticks = 0;
		const bool bBegins = Wordless.Begin(Asks, 553, Four, Nothing);
		while (bBegins && Ticks < 5000 && Wordless.Tick(0))
		{
			++Ticks;
		}
		Check(bBegins && Ticks > 60 && Ticks < 5000 && Wordless.Play->GetAnswer() == 1, FString::Printf(TEXT("story: a question without words is not asked (%d ticks)"), Ticks));
	}

	void TestStory()
	{
		FSD2MotionLibrary& Lib = FSD2MotionLibrary::Get();
		const ESD2MotionBank Was = Lib.GetBank();
		Lib.SetBank(ESD2MotionBank::Story);
		TArray<FString> Files;
		const FString Folder = SD2RecordedFile(TEXT("work/replay/"));
		IFileManager::Get().FindFiles(Files, *(Folder + TEXT("event_*.txt")), true, false);
		Files.Sort();
		Check(Files.Num() == 24, TEXT("story: 24 recorded scenes are there"));
		for (const FString& File : Files)
		{
			TestStoryRecording(Folder + File);
		}
		TestAllStories();
		TestStoryTexts();
		TestStoriesWithoutAnEnd();
		Lib.SetBank(Was);
	}
