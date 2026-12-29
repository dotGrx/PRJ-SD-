// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// Who comes out with whom before a match, and what the name plate says (included inside the SD2CombatTest commandlet's test class;
// RE/entrance_findings.md 2). Ground truth: eight entrances recorded from the running game, and what its own code decides for line-ups
// of every match type (RE/tools/entrance_ref.py -> RE/work/replay/entrances.txt).

	/** only the words count, not the room between them */
	static FString EntranceWords(const FString& Text)
	{
		TArray<FString> Words;
		Text.ParseIntoArrayWS(Words);
		return FString::Join(Words, TEXT(" "));
	}

	/** the numbers of a piece of text */
	static TArray<int32> EntranceNumbers(const FString& Text)
	{
		TArray<FString> Words;
		Text.ParseIntoArrayWS(Words);
		TArray<int32> Out;
		for (const FString& W : Words)
		{
			Out.Add(FCString::Atoi(*W));
		}
		return Out;
	}

	/** the places of a line "M <match type> (character type team flags) x4" */
	static TArray<FSD2EntrancePlace> EntrancePlaces(const TArray<int32>& N, const USD2RosterData& Roster)
	{
		TArray<FSD2EntrancePlace> Places;
		for (int32 i = 0; i + 3 < N.Num(); i += 4)
		{
			FSD2EntrancePlace& P = Places.AddDefaulted_GetRef();
			P.Wrestler = Roster.FindByNumber(N[i]);                    // (255: nobody)
			P.Role = ESD2MatchRole(N[i + 1]);
			P.Team = N[i + 2];
			P.Titles = uint8(N[i + 3]);
		}
		return Places;
	}

	/** an act as the reference writes it: "A light title known movie own-size | motions | (character type track own-motion) ... | (mesh member track) ..." */
	static FString EntranceLine(const FSD2EntranceAct& Act, const FSD2Teams& Teams)
	{
		FString Men, Props;
		for (const FSD2EntranceMember& M : Act.Members)
		{
			Men += FString::Printf(TEXT("%d %d %d %d "), M.Wrestler->Number, int32(M.Role), M.Track, M.OwnMotion);
		}
		for (const FSD2EntrancePropData& P : Act.Props)
		{
			FString Mesh;
			P.Mesh.GetAssetName().Split(TEXT("EntProp_"), nullptr, &Mesh);
			Props += FString::Printf(TEXT("%d %d %d "), FParse::HexNumber(*Mesh.Left(2)), P.Member, P.Track);
		}
		return FString::Printf(TEXT("A %d %d %d %d %d | %s | %s| %s"), Act.LightScript, Act.Title ? Act.Title->Number - 1 : -1,
			Act.KnownAs.IsThere() ? Teams.Stables.IndexOfByKey(Act.KnownAs) : -1, Act.Movie ? Act.Movie->Number : -1,
			Act.Entrance->bOwnSize ? 1 : 0, *FString::JoinBy(Act.Entrance->Motions, TEXT(" "), [](int32 Id) { return FString::FromInt(Id); }), *Men, *Props);
	}

	/** compares the planner with the acts after every "M" line; returns how many line-ups there were */
	static int32 CompareEntrances(const TArray<FString>& Lines, int32& OutActs, int32& OutWrong, FString& OutFirst)
	{
		const USD2RosterData* Roster = USD2GameData::GetRoster();
		const FSD2Teams Teams = TeamsOfANewGame();
		const FSD2EntrancePlanner Planner(Teams);
		int32 LineUps = 0;
		for (int32 i = 0; i < Lines.Num();)
		{
			FString Type, Rest;
			if (!Lines[i].StartsWith(TEXT("M ")) || !Lines[i].Mid(2).Split(TEXT(" "), &Type, &Rest))
			{
				++i;
				continue;
			}
			const FString& LineUp = Lines[i++];
			TArray<FString> Want, Have;
			for (; i < Lines.Num() && Lines[i].StartsWith(TEXT("A ")); ++i)
			{
				Want.Add(EntranceWords(Lines[i]));
			}
			const USD2MatchTypeData* T = USD2MatchTypeData::FindByName(Type);
			++LineUps;
			for (const FSD2EntranceAct& Act : T ? Planner.Plan(EntrancePlaces(EntranceNumbers(Rest), *Roster), T->GetRules()) : TArray<FSD2EntranceAct>())
			{
				Have.Add(EntranceWords(EntranceLine(Act, Teams)));
			}
			OutActs += Want.Num();
			if (Want != Have && OutWrong++ < 4)
			{
				OutFirst += FString::Printf(TEXT("\n    %s\n      SD2:  %s\n      port: %s"), *LineUp, *FString::Join(Want, TEXT(" / ")), *FString::Join(Have, TEXT(" / ")));
			}
		}
		return LineUps;
	}

	/** Four entrances with their light, step by step as the running game had it (RE/tools/entrance_live.py lights): the light script, what glows and
	 *  where, the flashes, and the index of the random table, from which the cameras' choice is drawn as well */
	void TestEntranceLightsLive()
	{
		TArray<FString> Lines;
		const USD2EntranceLibrary* Library = USD2GameData::GetEntrances();
		const USD2RosterData* Roster = USD2GameData::GetRoster();
		if (!Library || !Roster || !FFileHelper::LoadFileToStringArray(Lines, *SD2RecordedFile(TEXT("work/replay/entrance_lights.txt"))))
		{
			Info(TEXT("entrance lights: no RE/work/replay/entrance_lights.txt (RE/tools/entrance_live.py lights writes it)"));
			return;
		}
		FSD2MotionLibrary::Get().SetBank(ESD2MotionBank::Entrance);
		int32 Men = 0, Steps = 0, Flashes = 0, Glows = 0, Early = 0;
		const TCHAR* Names[3] = { TEXT("light"), TEXT("random index"), TEXT("flash and glows") };
		int32 Wrong[3] = { 0, 0, 0 };
		FString First, Man;
		auto Compare = [&](int32 What, int32 Step, bool bSame)
		{
			if (!bSame && Wrong[What]++ < 3)
			{
				First += FString::Printf(TEXT("\n    man %s step %d: %s"), *Man, Step, Names[What]);
			}
		};
		for (int32 i = 0; i < Lines.Num();)
		{
			if (!Lines[i++].Split(TEXT("M "), nullptr, &Man))
			{
				continue;
			}
			++Men;
			const FString LineUp = FString::Printf(TEXT("%s 0 0 0 %d 0 1 0 255 0 2 0 255 0 2 0"), *Man, Man == TEXT("1") ? 2 : 1);
			const TArray<FSD2EntranceAct> Acts = FSD2EntrancePlanner(TeamsOfANewGame()).Plan(EntrancePlaces(EntranceNumbers(LineUp), *Roster), USD2MatchTypeData::FindByName(TEXT("MT_Single"))->GetRules());
			const TArray<int32>& Motions = Acts[0].Entrance->Motions;
			FMatch M;
			M.Setup(-400, 400);
			FSD2Fighter& F = M.A;
			FSD2EntranceLights Lights;
			F.SharedRng = &Lights.Rng;
			F.OnEntranceEvent = [&Lights](uint8 Op, int32 Value) { if (Op >= 0x64 && Op <= 0x67) { Lights.OnFlashEvent(Value); } };
			F.EnterStage(Acts[0].Entrance->bOwnSize);
			Lights.Begin(Library, Acts[0].LightScript);
			Lights.Rng.Index = uint8(EntranceNumbers(Lines[i])[1] - 1);                      // (the first camera is drawn before the first step)
			F.StartEntrancePart(Motions[0], 0);
			Lights.StartEmitters(Motions[0]);
			TArray<int32> Next;                                                             // what was other in the step before
			int32 NextStep = 0, NumThen = 0;
			for (int32 Part = 0, PartTick = 0; i < Lines.Num() && !Lines[i].StartsWith(TEXT("M ")); ++i, ++Steps)
			{
				// (as USD2EntranceShow::Step has it)
				F.EntranceThink();
				Lights.Tick(F);
				if (++PartTick >= Library->PartFrames && Motions.IsValidIndex(Part + 1))
				{
					PartTick = 0;
					F.StartEntrancePart(Motions[++Part]);
					Lights.StartEmitters(Motions[0]);
				}
				TArray<FString> Want;
				Lines[i].ParseIntoArray(Want, TEXT("|"), false);
				if (Want.Num() != 3)
				{
					continue;
				}
				const TArray<int32> Numbers = EntranceNumbers(Want[0]);
				const int32* K = Lights.Key;
				const TArray<int32> Light = { K[0], K[0], 128, K[1], K[1], 128, K[2], K[2], 128, Lights.Ambient[0], Lights.Ambient[1], Lights.Ambient[2] };
				Compare(0, Numbers[0], EntranceNumbers(Want[1]) == Light);
				Compare(1, Numbers[0], Lights.Rng.Index == Numbers[1]);

				// the flash and the glows. (The running game is read between two of its pictures: now and then it is at the next step's already)
				TArray<int32> Now = { Lights.GetNextFlash() }, Listed = { Numbers[2] };
				for (const FSD2EntranceLights::FPoint& P : Lights.GetNextLit())
				{
					Now.Append({ int32(P.Pos.X), int32(P.Pos.Y), int32(P.Pos.Z), P.Rgb[0], P.Rgb[1], P.Rgb[2] });
					++Glows;
				}
				Flashes += Now[0] >= 0;
				Listed.Append(EntranceNumbers(Want[2]));
				if (Next.Num() > 0)
				{
					bool bEarly = Next.Num() == NumThen || Next.Num() == Now.Num();
					for (int32 k = 0; bEarly && k < Next.Num(); ++k)
					{
						bEarly = Next[k] == MAX_int32 || (Now.IsValidIndex(k) && Next[k] == Now[k]);
					}
					Early += bEarly;
					Compare(2, NextStep, bEarly);
					Next.Reset();
				}
				if (Listed != Now)
				{
					NextStep = Numbers[0];
					NumThen = Now.Num();
					for (int32 k = 0; k < Listed.Num(); ++k)
					{
						Next.Add(Now.IsValidIndex(k) && Now[k] == Listed[k] ? MAX_int32 : Listed[k]);
					}
				}
			}
		}
		FSD2MotionLibrary::Get().SetBank(ESD2MotionBank::Match);
		Check(Men == 4 && Steps > 1400 && Early < 20 && Wrong[0] + Wrong[1] + Wrong[2] == 0,
			FString::Printf(TEXT("entrance lights: %d entrances of the running game, %d steps with %d flashes and %d times a glow (%d steps read a little late); other than there: light %d, random index %d, flash and glows %d%s"),
				Men, Steps, Flashes, Glows, Early, Wrong[0], Wrong[1], Wrong[2], *First));
	}

	static void TestEntrancePlan()
	{
		const USD2RosterData* Roster = USD2GameData::GetRoster();
		if (!Roster || !USD2GameData::GetTeams() || !USD2GameData::GetTitles() || !USD2GameData::GetEntrances())
		{
			Check(false, TEXT("entranceplan: the roster, the teams, the titles and what the entrances have in common"));
			return;
		}

		// ---- recorded from the running game (RE/tools/tag_capture/rec/entrance_*.json)
		const TArray<FString> Recorded = {
			TEXT("M MT_OneOnTwo 0 0 0 0 255 0 2 0 27 0 1 0 28 0 1 0"),
			TEXT("A 6000 -1 -1 39 0 | 3000 3001 3002 | 0 0 0 0 | "),
			TEXT("A 6000 -1 2 23 1 | 2002 | 27 0 0 0 28 0 1 0 | "),
			TEXT("M MT_OneOnTwo 0 0 0 0 255 0 2 0 2 0 1 0 8 0 1 0"),
			TEXT("A 6000 -1 -1 39 0 | 3000 3001 3002 | 0 0 0 0 | "),
			TEXT("A 6000 -1 -1 53 0 | 1000 | 2 0 0 0 | 7 0 1"),
			TEXT("A 6001 -1 -1 29 0 | 3006 3007 3008 | 8 0 0 0 52 2 0 900 | "),
			TEXT("M MT_OneOnThree 0 0 0 0 5 0 1 0 4 0 1 0 3 0 1 0"),
			TEXT("A 6000 -1 -1 39 0 | 3000 3001 3002 | 0 0 0 0 | "),
			TEXT("A 6000 -1 -1 38 0 | 1010 | 5 0 0 0 | 9 0 1 8 0 2"),
			TEXT("A 6000 -1 -1 56 0 | 3100 3101 3102 | 4 0 0 0 43 2 0 901 | "),
			TEXT("A 6002 -1 -1 52 0 | 1001 | 3 0 0 0 51 2 0 901 | 8 0 1"),
			TEXT("M MT_OneOnTag 0 0 0 0 255 0 2 0 21 0 1 0 22 0 1 0"),
			TEXT("A 6000 -1 -1 39 0 | 3000 3001 3002 | 0 0 0 0 | "),
			TEXT("A 6000 -1 5 20 1 | 2004 | 21 0 0 0 22 0 1 0 | "),
			TEXT("M MT_SingleWithManager 3 0 0 0 51 2 0 0 8 0 1 0 52 2 1 0"),
			TEXT("A 6002 -1 -1 52 0 | 1001 | 3 0 0 0 51 2 0 901 | 8 0 1"),
			TEXT("A 6001 -1 -1 29 0 | 3006 3007 3008 | 8 0 0 0 52 2 0 900 | "),
			TEXT("M MT_Single 8 0 0 0 0 0 1 0 52 3 0 0 255 0 2 0"),
			TEXT("A 6001 -1 -1 29 0 | 3006 3007 3008 | 8 0 0 0 52 2 0 900 | "),
			TEXT("A 6000 -1 -1 39 0 | 3000 3001 3002 | 0 0 0 0 | "),
			TEXT("M MT_Tag 0 0 0 0 2 0 0 0 27 0 1 0 28 0 1 0"),
			TEXT("A 6000 -1 -1 39 1 | 2050 | 0 0 0 0 2 0 1 0 | "),
			TEXT("A 6000 -1 2 23 1 | 2002 | 27 0 0 0 28 0 1 0 | "),
			TEXT("M MT_Tag 27 0 0 64 28 0 0 0 21 0 1 0 22 0 1 0"),
			TEXT("A 6000 6 2 23 1 | 2150 | 27 0 0 0 28 0 1 0 | 6 0 4 6 1 5"),
			TEXT("A 6000 -1 5 20 1 | 2004 | 21 0 0 0 22 0 1 0 | ") };
		int32 Acts = 0, Wrong = 0;
		FString First;
		int32 LineUps = CompareEntrances(Recorded, Acts, Wrong, First);
		Check(LineUps == 8 && Acts == 19 && Wrong == 0, FString::Printf(TEXT("entranceplan: %d recorded line-ups, %d entrances: %d planned another way%s"), LineUps, Acts, Wrong, *First));

		// ---- decided by the game's own code
		TArray<FString> Lines;
		if (FFileHelper::LoadFileToStringArray(Lines, *SD2RecordedFile(TEXT("work/replay/entrances.txt"))))
		{
			Acts = Wrong = 0;
			First.Reset();
			LineUps = CompareEntrances(Lines, Acts, Wrong, First);
			Check(LineUps > 1000 && Wrong == 0, FString::Printf(TEXT("entranceplan: %d line-ups of all match types, %d entrances: %d planned another way%s"), LineUps, Acts, Wrong, *First));
		}
		else
		{
			Info(TEXT("entranceplan: no RE/work/replay/entrances.txt (RE/tools/entrance_ref.py writes it)"));
		}

		// ---- the name plate (FUN_800B3200)
		auto Plate = [&](const TCHAR* Type, const TCHAR* LineUp, int32 Act)
		{
			const TArray<FSD2EntranceAct> Plan = FSD2EntrancePlanner(TeamsOfANewGame()).Plan(EntrancePlaces(EntranceNumbers(LineUp), *Roster), USD2MatchTypeData::FindByName(Type)->GetRules());
			const FSD2EntrancePlate P = Plan.IsValidIndex(Act) ? Plan[Act].GetPlate() : FSD2EntrancePlate();
			return FString::Printf(TEXT("%s|%s|%s%s%s"), *P.Title, *P.First, *P.SecondPrefix, *P.Second, P.bSmallSecond ? TEXT("|small") : TEXT(""));
		};
		const TTuple<FString, FString> Plates[] = {
			{ Plate(TEXT("MT_Single"), TEXT("0 0 0 1 49 0 1 0"), 0), TEXT("WORLD WRESTLING FEDERATION CHAMPION|THE ROCK|") },
			{ Plate(TEXT("MT_Single"), TEXT("0 0 0 1 49 0 1 0"), 1), TEXT("|VINCE McMAHON|") },
			{ Plate(TEXT("MT_Single"), TEXT("8 0 0 0 0 0 1 0"), 0), TEXT("|KANE|W/ PAUL BEARER|small") },
			{ Plate(TEXT("MT_Tag"), TEXT("0 0 0 0 2 0 0 0 28 0 1 64 27 0 1 0"), 0), TEXT("|THE ROCK|&THE UNDERTAKER") },
			{ Plate(TEXT("MT_Tag"), TEXT("0 0 0 0 2 0 0 0 28 0 1 64 27 0 1 0"), 1), TEXT("TAG TEAM CHAMPION|HARDY BOYZ|") },
			{ Plate(TEXT("MT_Tag"), TEXT("12 0 0 0 42 0 0 0 28 0 1 64 27 0 1 0"), 0), TEXT("|CHYNA|& EDDIE GUERRERO") } };
		FString Said;
		for (const TTuple<FString, FString>& P : Plates)
		{
			Said += P.Key.Equals(P.Value) ? FString() : FString::Printf(TEXT("\n    \"%s\" instead of \"%s\""), *P.Key, *P.Value);
		}
		Check(Said.IsEmpty(), FString::Printf(TEXT("entranceplan: the name plates of a champion, a manager, two strangers and a team%s"), *Said));
	}
