// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// Backstage collision / location / stage object tests (worker B; included inside the SD2CombatTest commandlet's test class;
// RE/arena_findings.md 11.2 / 11.3). Ground truth: the debug recomp on the raw disc (RE/tools/backstage_b/coll_probe.py,
// RE/work/backstage/B/coll_s4.json, coll_s5.json): positions written into the attract demo's wrestler, the collision root
// W+0x132 / 0x134, the location W+0xA5 and the results W+0x160..0x163 read back from the frame ring.

	/** the stage's arena (its data asset: the FUN_80036A84 / FUN_80036B58 lists) */
	bool BackstageArena(int32 Stage, FSD2Arena& Out, const USD2ArenaData*& OutData)
	{
		const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
		OutData = Catalog ? Catalog->FindArena(Stage) : nullptr;
		if (!OutData)
		{
			return false;
		}
		Out = OutData->MakeArena(FSD2MatchRules::Default());
		for (const FSD2ArenaItemType& T : OutData->ItemTypes)
		{
			FSD2Prop::ExtraItemTypes().Add(T.Type, T);
		}
		return true;
	}

	/** the first object of a kind that an arena has */
	static TArray<FSD2ArenaStageObject> ObjectOf(int32 Stage, TFunctionRef<bool(const FSD2ArenaStageObject&)> Which)
	{
		const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
		const USD2ArenaData* Data = Catalog ? Catalog->FindArena(Stage) : nullptr;
		const FSD2ArenaStageObject* O = Data ? Data->StageObjects.FindByPredicate(Which) : nullptr;
		return O ? TArray<FSD2ArenaStageObject>{ *O } : TArray<FSD2ArenaStageObject>();
	}

	/** What is seen between two frames of the game (not SD2's: it shows its 30 frames a second and nothing between them). Whatever moves is on its way
	 *  there, but who or what is put somewhere is there at once: the next car does not come back from the end of the street, and nobody who runs in
	 *  slides to the aisle from where he waited unseen */
	void TestWhatIsPutSomewhere(int32 Stage, const FSD2Arena& Street, const USD2ArenaData& Data)
	{
		UWorld* World = MakeAiWorld(TEXT("SD2Shown"));
		constexpr float Between[] = { 0.0f, 0.25f, 0.5f, 0.75f };
		const TArray<FSD2ArenaStageObject> Traffic = ObjectOf(Stage, [](const FSD2ArenaStageObject& O) { return O.Kind == ESD2StageObjectKind::Traffic; });
		ASD2ArenaThingActor* Car = Traffic.Num() ? ASD2ArenaThingActor::SpawnFree(World, &Data, &Street, Traffic[0].Slot) : nullptr;
		FSD2Prop* L = Car ? Car->GetLogic() : nullptr;
		auto Off = [](const FVector& Seen, double X, double Z) { return FVector2D::Distance(FVector2D(Seen.Y, Seen.X), FVector2D(X, Z) * SD2::UnitToCm); };
		int32 Cars = 0, Pictures = 0, Wrong = 0;
		for (int32 n = 0; L && n < 3; ++n)
		{
			L->ComeBy(Traffic[0].Items[n % Traffic[0].Items.Num()], FVector(Traffic[0].X, Traffic[0].Y, Traffic[0].Z), Data.ComesInAt());
			++Cars;
			int32 Was = MAX_int32;
			for (int32 t = 0; t < 200; ++t)
			{
				Car->GameFrame({});
				Car->EndGameFrame();
				if (L->bEmptySlot)
				{
					Car->Present(0.0f);
					Wrong += Car->IsHidden() ? 0 : 1;
					break;
				}
				for (const float Alpha : Between)
				{
					Car->Present(Alpha);
					++Pictures;
					Wrong += Car->IsHidden() || Off(Car->GetShownPlace(), Was == MAX_int32 ? L->X : FMath::Lerp((double)Was, (double)L->X, (double)Alpha), L->Z) > 0.1 ? 1 : 0;
				}
				Was = L->X;
			}
		}
		Check(Cars == 3 && Pictures > 900 && Wrong == 0,
			FString::Printf(TEXT("shown: %d cars one after the other, each comes from its end of the street: %d pictures, %d with the car somewhere else"), Cars, Pictures, Wrong));

		const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
		const USD2RosterData* Roster = USD2GameData::GetRoster();
		const USD2ArenaData* Hall = Catalog ? Catalog->FindArena(0) : nullptr;
		ASD2Wrestler* Man = Hall && Roster && Roster->Wrestlers.Num() ? World->SpawnActor<ASD2Wrestler>() : nullptr;
		if (Man && Man->Setup(Roster->Wrestlers[0].Wrestler, FIntVector::ZeroValue, 0, 0))
		{
			FSD2Fighter& F = Man->Fighter;
			FSD2ObjectPass Pass;
			FIntVector Was, Is;
			auto Frame = [&]()
			{
				Was = F.Drawn.Base;
				ASD2Wrestler::StepThink(Pass, { Man }, FSD2MatchPads());
				ASD2Wrestler::StepFinish(Pass, { Man });
				Is = F.Drawn.Base;
			};
			auto FarthestOff = [&](bool bOnHisWay)
			{
				double Worst = 0.0;
				for (const float Alpha : Between)
				{
					Man->Present(Alpha);
					const FVector At = bOnHisWay ? FMath::Lerp(FVector(Was), FVector(Is), (double)Alpha) : FVector(Is);
					Worst = FMath::Max(Worst, Off(Man->GetActorLocation(), At.X, At.Z));
				}
				return Worst;
			};
			F.BaseFlags &= ~SD2Flags::Solid;                         // he waits, and nobody sees him
			F.Flags &= ~SD2Flags::Solid;
			Frame();
			Man->Present(1.0f);
			const bool bUnseen = Man->IsHidden();
			FSD2Arrival().Start(F, Hall->AisleEnd);
			Frame();
			const double RunsIn = FarthestOff(false), Far = Off(SD2::PsxToWorld(FVector(Was)), Is.X, Is.Z);
			const bool bSeen = !Man->IsHidden();
			double Runs = 0.0, Ran = 0.0;
			for (int32 t = 0; t < 5; ++t)
			{
				Frame();
				Runs = FMath::Max(Runs, FarthestOff(true));
				Ran += Off(SD2::PsxToWorld(FVector(Was)), Is.X, Is.Z);
			}
			F.MatchRole = SD2Role::Legal;
			F.PutAt(FIntVector(-3000, 0, 2500), 0x400);
			Frame();
			const double PutThere = FarthestOff(false);
			Check(bUnseen && bSeen && Far > 100.0 && RunsIn < 0.1 && Ran > 20.0 && Runs < 0.1 && PutThere < 0.1,
				FString::Printf(TEXT("shown: who runs in is at the aisle at once, %.0f cm from where he waited (%.1f cm off); while he runs he is on his way (%.0f cm, %.1f off); who is put somewhere is there (%.1f)"),
					Far, RunsIn, Ran, Runs, PutThere));
		}
		else
		{
			Check(false, TEXT("shown: there is nobody to run in"));
		}
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
	}

	/** Which things have the light of the men on them, and which look as their picture does (I+0x20C: 1 / 2): the constructor FUN_8002D3B8 says it
	 *  of some kinds, each arena's list of what stands there of single ones; one that becomes something else starts anew */
	void TestThingLight()
	{
		int32 Placed = 0, Flat = 0, Wrong = 0;
		const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
		for (int32 Stage = 0; Catalog && Stage < Catalog->Arenas.Num(); ++Stage)
		{
			FSD2Arena Area;
			const USD2ArenaData* Data = nullptr;
			FSD2Prop::ExtraItemTypes().Reset();
			if (!BackstageArena(Stage, Area, Data))
			{
				++Wrong;
				continue;
			}
			for (const FSD2ArenaPropSetup& S : ASD2ArenaThingActor::Placements(*Data, FSD2MatchRules::Default()))
			{
				const TUniquePtr<FSD2Prop> P = ASD2ArenaThingActor::MakePlaced(S, &Area);
				const bool bKind = S.Type >= 200 || S.Type == 0x0D || S.Type == 0x58;
				++Placed;
				Flat += P->bUnlit;
				Wrong += P->bUnlit != (S.bUnlit || bKind);
			}
		}
		Check(Wrong == 0 && Placed > 40 && Flat > 25 && Flat < Placed,
			FString::Printf(TEXT("light on things: %d stand in the arenas, %d of them look as their picture does, %d are not as SD2 has them"), Placed, Flat, Wrong));

		// the Kitchen's own table (0x0C) is one of those; what a match brings along never is, nor what its slot becomes
		FSD2Prop P(0x0C);
		const bool bBrought = P.bUnlit;
		FSD2ArenaPropSetup S;
		S.bUnlit = true;
		P.Setup(S);
		const bool bStood = P.bUnlit;
		P.BecomeA(0x01);
		const bool bBecame = P.bUnlit;
		P.BecomeA(0x0D);
		Check(!bBrought && bStood && !bBecame && P.bUnlit && FSD2CellPanel(0).bUnlit && FSD2CellPanel(4).bUnlit,
			TEXT("light on things: a table brought along has the light of the men, the arena's own has not, a belt in its slot has it again; announce table, doors and hatch of the Cell have not"));
		FSD2Prop::ExtraItemTypes().Reset();
	}

	/** the objects of every area against the game's own code, frame by frame: what they do, how loud, the numbers they draw */
	void TestStageObjects()
	{
		TArray<FString> Lines;
		if (!FFileHelper::LoadFileToStringArray(Lines, *SD2RecordedFile(TEXT("work/replay/stage_objects.txt"))))
		{
			Check(false, TEXT("stage objects: RE/work/replay/stage_objects.txt is missing (python RE/tools/stage_objects_ref.py)"));
			return;
		}
		constexpr int32 PerMan = 8, Points = 9, Head = 5;
		FSD2Rng Rng;
		FSD2Referee Clock;
		FSD2Fighter Men[4];
		TArray<FSD2Fighter*> Active;
		TUniquePtr<FSD2StageObjects> All;
		TArray<FString> Now;
		int32 Areas = 0, Begun = 0, Frames = 0, Same = 0, Events = 0;
		FString First, Name;
		auto Tell = [&](const FString& What) { if (First.IsEmpty()) First = TEXT("; ") + What; };
		for (const FString& Line : Lines)
		{
			TArray<FString> V;
			Line.ParseIntoArrayWS(V);
			if (V.Num() == 0)
			{
				continue;
			}
			auto N = [&V](int32 i) { return FCString::Atoi(*V[i]); };
			if (V[0] == TEXT("A"))
			{
				++Areas;
				Name = Line;
				const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
				const USD2ArenaData* Data = Catalog ? Catalog->FindArena(N(1)) : nullptr;
				Active.Reset();
				for (int32 k = 0; k < N(2); ++k)
				{
					Active.Add(&Men[k]);
				}
				Rng.Index = (uint8)N(3);
				All = MakeUnique<FSD2StageObjects>();
				All->Rng = &Rng;
				All->Referee = &Clock;
				All->Objects = Data ? Data->StageObjects : TArray<FSD2ArenaStageObject>();
				FSD2StageObjects* L = All.Get();
				auto At = [](const FVector& P) { return FString::Printf(TEXT("%.0f:%.0f:%.0f"), P.X, P.Y, P.Z); };
				// (in area 13 SD2 asks for sound 0x89, which its bank does not have: that wall breaks silently. Ours sounds like the one of area 7)
				const int32 Area = N(1);
				L->OnSound = [&Now, Area](int32 Id, int32 Volume) { Now.Add(FString::Printf(TEXT("s:%d:%d"), Area == 13 && Id == 0x22 ? 0x89 : Id, Volume)); };
				L->SpawnItem = [&Now, At](int32 Type, const FVector& P) { Now.Add(FString::Printf(TEXT("i:%d:"), Type) + At(P)); return true; };
				L->BreakSlot = [&Now](int32 Slot) { Now.AddUnique(FString::Printf(TEXT("b:%d"), Slot)); };
				L->NextMusic = [&Now] { Now.Add(TEXT("m")); };
				L->SendVehicle = [&Now, At](int32 Type, const FVector& P, int32) { Now.Add(FString::Printf(TEXT("c:%d:"), Type) + At(P)); return true; };
				L->WallBroken = [&Now] { Now.Add(TEXT("x")); };
				L->StartEffect = [&Now, L](int32 Index, int32 Pitch, int32 Yaw)
				{
					Now.Add(L->Objects[Index].Kind == ESD2StageObjectKind::Oven ? FString::Printf(TEXT("e:%d"), Index)
						: FString::Printf(TEXT("e:%d:%d:%d"), Index, Pitch, Yaw));
				};
				L->StartFlashes = [&Now](int32 Index) { Now.Add(FString::Printf(TEXT("f:%d"), Index)); };
				L->OnSparks = [&Now, At](const FVector& P, int32 Count) { Now.Add(FString::Printf(TEXT("k:%d:"), Count) + At(P)); };
				L->Begin();
				Begun += Rng.Index == N(4) ? 1 : 0;
				if (Rng.Index != N(4))
				{
					Tell(FString::Printf(TEXT("%s: %d after the build"), *Name, Rng.Index));
				}
				continue;
			}
			if (!All || V.Num() < Head + 4 * (PerMan + Points))
			{
				continue;
			}
			Clock.Clock = N(1);
			All->bLeaving = N(2) != 0;
			Rng.Index = (uint8)N(3);
			for (int32 k = 0; k < Active.Num(); ++k)
			{
				FSD2Fighter& W = Men[k];
				const int32 m = Head + PerMan * k, p = Head + 4 * PerMan + Points * k;
				W.Runner.Id = N(m);
				W.Runner.Frame = N(m + 1);
				W.Loco.Facing = (int16)N(m + 2);
				W.Loco.X = N(m + 5);
				W.AnchorY = N(m + 6);
				W.Loco.Z = N(m + 7);
				W.Centre = FVector(N(m + 3), N(p + 1), N(m + 4));
				W.HurtVolumes.SetNum(2);                                 // three points a drop can burst on, whichever of his volumes they are in
				W.AttackVolumes.SetNum(1);
				for (int32 s = 0; s < 3; ++s)
				{
					FSD2Sphere& S = s < 2 ? W.HurtVolumes[s] : W.AttackVolumes[0];
					S.Center = FVector(N(p + 3 * s), N(p + 3 * s + 1), N(p + 3 * s + 2));
					S.Radius = W.BodyRadius;
				}
			}
			Now.Reset();
			All->GameFrame(Active);
			All->LateStep();
			All->LastStep();
			for (const FSD2StageObjects::FPointLight& L : All->Lights)
			{
				Now.Add(FString::Printf(TEXT("g:%.0f:%.0f:%.0f:%d"), L.P.X, L.P.Y, L.P.Z, L.Colour.R | L.Colour.G << 8 | L.Colour.B << 16));
			}
			for (int32 i = 0; i < All->Water.Num(); ++i)
			{
				if (All->Water[i].Drops > 0)
				{
					Now.Add(FString::Printf(TEXT("w:%d:%d:%d"), i, All->Water[i].Drops, All->Water[i].Up));
				}
			}
			if (All->Falling > 0)
			{
				Now.Add(FString::Printf(TEXT("p:%d"), All->Falling));
			}
			TArray<FString> Game(V.GetData() + Head + 4 * (PerMan + Points), V.Num() - Head - 4 * (PerMan + Points));
			Game.Sort();
			Now.Sort();
			++Frames;
			Events += Game.Num();
			const bool bSame = Game == Now && Rng.Index == N(4);
			Same += bSame ? 1 : 0;
			if (!bSame)
			{
				UE_LOG(LogTemp, Verbose, TEXT("stage objects: %s, frame %d: [%s] index %d, the game [%s] %d"), *Name, N(1), *FString::Join(Now, TEXT(" ")), Rng.Index, *FString::Join(Game, TEXT(" ")), N(4));
				Tell(FString::Printf(TEXT("%s, frame %d: [%s] index %d, the game [%s] %d"), *Name, N(1), *FString::Join(Now, TEXT(" ")), Rng.Index, *FString::Join(Game, TEXT(" ")), N(4)));
			}
		}
		Check(Areas >= 20 && Begun == Areas && Frames > 20000 && Same == Frames,
			FString::Printf(TEXT("the walls, ovens, water, steam and traffic of %d areas: %d built with the game's numbers, %d of %d frames as the game's (%d things happened)%s"),
				Areas, Begun, Same, Frames, Events, *First));
	}

	void TestBackstageStage()
	{
		FMatch M;
		FSD2MotionLibrary::Get().EnsureLoaded();
		FSD2Arena S4, S5, S13;
		const USD2ArenaData* D4 = nullptr;
		const USD2ArenaData* D5 = nullptr;
		const USD2ArenaData* D13 = nullptr;
		if (!BackstageArena(4, S4, D4) || !BackstageArena(5, S5, D5) || !BackstageArena(13, S13, D13))
		{
			Check(false, TEXT("backstage: data assets of stages 4 / 5 / 13 with their stage logic"));
			return;
		}
		const FSD2LowerLevel Pit = S4.Lower.Get(FSD2LowerLevel());
		Check(S4.Floor.Num() == 14 && Pit.OverTheEdge.Num() == 4 && Pit.Sides[1].Num() == 1 && Pit.WaysUp.Num() == 6 && S5.Floor.Num() == 2 && !S5.Lower,
			FString::Printf(TEXT("backstage: stage 4 lists %d/%d/%d, 6 climb spots (%d), stage 5 list %d"), S4.Floor.Num(), Pit.OverTheEdge.Num(),
				Pit.Sides[1].Num(), Pit.WaysUp.Num(), S5.Floor.Num()));
		FSD2Rng Rng;
		auto Reset = [&](FSD2Arena& A)
		{
			M.Setup(-400, 400);
			M.Props.Reset();
			for (FSD2Fighter* F : { &M.A, &M.B })
			{
				F->Arena = &A;
				F->Ring = nullptr;
				F->SharedRng = &Rng;
			}
			M.A.Ring = &M.Ring; M.B.Ring = &M.Ring;
		};
		auto Park = [&](FSD2Arena& A, int32 X, int32 Z)
		{
			Stage(M.B, X, Z, 0);
		};

		// ---- stage 4 location 2: the solid box x -9900..-3100 (id 1): recomp (-5000, 0) -> root x -3100, res161 1
		Reset(S4);
		Park(S4, 0, -1500);
		Stage(M.A, -5000, 0, 0);
		M.Step();
		const int32 Res4 = M.A.WallId;
		for (int32 t = 0; t < 2; ++t) M.Step();
		Check(M.A.Location == 2 && FMath::Abs(M.A.BodyCentre().X - (-3100.0)) < 40.0 && Res4 == 1,
			FString::Printf(TEXT("backstage stage 4: pushed out of the side box to x -3100 (recomp root -3100, res161 1): %s wall %d"),
				*M.A.DebugString(), Res4));

		// ---- the pit (|x| > 1500, z < -3000): location 3, ground +1200 (recomp: loc 3, anchor y 1200, no result)
		Reset(S4);
		Park(S4, 0, 0);
		Stage(M.A, 5000, -6000, 0);
		for (int32 t = 0; t < 3; ++t) M.Step();
		Check(M.A.Location == 3 && M.A.AnchorY == 1200 && M.A.WallId == 0,
			FString::Printf(TEXT("backstage stage 4: the pit is location 3 at y +1200: %s"), *M.A.DebugString()));
		// ---- location 3, x < 0: keep inside x -8000..-2050 (recomp (-1700, -6000) -> root x -2066..-2069, res161 1)
		Reset(S4);
		Park(S4, 0, 0);
		Stage(M.A, -1700, -6000, 0);
		for (int32 t = 0; t < 2; ++t) M.Step();
		Check(M.A.Location == 3 && FMath::Abs(M.A.BodyCentre().X - (-2050.0)) < 40.0,
			FString::Printf(TEXT("backstage stage 4: location 3 kept inside x <= -2050 (recomp root -2066): %s"), *M.A.DebugString()));

		// ---- the ledge: an own run (facing 0 = -z) into the id-3 box (z -3400..-2800) -> 0x101 hop down -> location 3, y 1200
		Reset(S4);
		Park(S4, 0, 2000);
		Stage(M.A, -3000, -1600, 0, 0x32);
		int32 Hop = -1, Landed = -1;
		for (int32 t = 0; t < 120 && Landed < 0; ++t)
		{
			M.Step();
			if (Hop < 0 && M.A.Runner.Id == 0x101) Hop = t;
			if (Hop >= 0 && M.A.State == ESD2FighterState::Free && M.A.Location == 3) Landed = t;
		}
		Check(Hop >= 0 && Landed > Hop && M.A.AnchorY == 1200 && M.A.Location == 3,
			FString::Printf(TEXT("backstage stage 4: run into the ledge (id 3) -> 0x101 at %d, down in the pit at %d: %s"), Hop, Landed, *M.A.DebugString()));
		// ---- and back up: a run (facing +z) into the pit's edge inside the climb spot (-3300, -3800, 1200 x 800) -> 0x100
		FSD2StageObjects Obj;
		Obj.Arena = &S4;
		M.Props.Add(&Obj);
		Stage(M.A, -2700, -4600, 0x800, 0x32);
		int32 Climb = -1, Up = -1;
		for (int32 t = 0; t < 140 && Up < 0; ++t)
		{
			M.Step();
			if (Climb < 0 && M.A.Runner.Id == 0x100) Climb = t;
			if (Climb >= 0 && M.A.State == ESD2FighterState::Free) Up = t;
		}
		Check(Climb >= 0 && M.A.Location == 2 && M.A.AnchorY == 0,
			FString::Printf(TEXT("backstage stage 4: run into the pit edge at a climb spot -> 0x100 at %d, back up at %d: %s"), Climb, Up, *M.A.DebugString()));

		// ---- stage 5: keep inside x >= -5400 (recomp (-6000, 0) -> root -5380 / -5379, res161 1); the wall through (7400, 3600)
		//      keeping x + z <= 11000 (recomp (8300, 4500) -> root (7518, 3448): x + z 10966)
		Reset(S5);
		Park(S5, 0, -3000);
		Stage(M.A, -6000, 0, 0);
		M.Step();
		const int32 Res5 = M.A.WallId;
		M.Step();
		Check(M.A.Location == 2 && FMath::Abs(M.A.BodyCentre().X - (-5400.0)) < 40.0 && Res5 == 1,
			FString::Printf(TEXT("backstage stage 5: kept inside x >= -5400: %s"), *M.A.DebugString()));
		Reset(S5);
		Park(S5, 0, -3000);
		Stage(M.A, 8300, 4500, 0);
		for (int32 t = 0; t < 2; ++t) M.Step();
		const FVector W5 = M.A.BodyCentre();
		Check(W5.X + W5.Z < 11050.0 && W5.X + W5.Z > 10850.0,
			FString::Printf(TEXT("backstage stage 5: onto the 45-degree wall x + z = 11000 (recomp 10966): %.0f, %s"), W5.X + W5.Z, *M.A.DebugString()));

		// ---- stage 5 spawner type 8 (-5500, -800, 5500, angle 0x800): a crash into the wall there (0x298 frame 1) -> item 0x1F
		//      made at (-5500, -800, 5500), sound 0x56; then the door of stage 13 (5000, -1700, quadrant 3)
		{
			Reset(S5);
			Park(S5, 0, -3000);
			FSD2StageObjects Sp;
			Sp.Arena = &S5;
			Sp.Rng = &Rng;
			Sp.Objects = D5->StageObjects;
			TArray<FVector> Made;
			TArray<int32> Types, Snd;
			Sp.SpawnItem = [&](int32 T, const FVector& At) { Types.Add(T); Made.Add(At); return true; };
			Sp.OnSound = [&](int32 Id, int32) { Snd.Add(Id); };
			M.Props.Add(&Sp);
			Stage(M.A, -5500, 5300, 0x800, 0x298);
			for (int32 t = 0; t < 3; ++t) M.Step();
			Check(Types.Num() == 1 && Types[0] == 0x1F && Made[0] == FVector(-5500, -800, 5500) && Snd.Contains(0x56),
				FString::Printf(TEXT("backstage stage 5: crash at the spawner -> item 0x%02X at (%s), sounds %s"), Types.Num() ? Types[0] : -1,
					Made.Num() ? *Made[0].ToString() : TEXT("nowhere"),
					*FString::JoinBy(Snd, TEXT(","), [](int32 S) { return FString::Printf(TEXT("%x"), S); })));
			M.Props.Remove(&Sp);

			Reset(S13);
			Park(S13, -2000, 0);
			// (FUN_80033510 asks the match's bits DAT_80080E4C: broken once, it is broken when they come back as well)
			for (const bool bBrokenBefore : { false, true })
			{
				FSD2StageObjects Dr;
				Dr.Arena = &S13;
				Dr.Rng = &Rng;
				Dr.Objects = D13->StageObjects;
				Dr.bWallBroken = bBrokenBefore;
				int32 Broken = 0;
				TArray<int32> DSnd;
				Dr.WallBroken = [&] { ++Broken; };
				Dr.OnSound = [&](int32 Id, int32) { DSnd.Add(Id); };
				M.Props.Add(&Dr);
				for (int32 Time = 0; Time < 2; ++Time)
				{
					Stage(M.A, 4600, -1700, 0xC00, 0x298);
					for (int32 t = 0; t < 3; ++t) M.Step();
				}
				Check(bBrokenBefore ? Broken == 0 && DSnd.IsEmpty() : Broken == 1 && DSnd.Num() == 1 && DSnd[0] == 0x22,
					FString::Printf(TEXT("backstage stage 13: two crashes into the weak wall, broken before %d: breaks %d times, sounds [%s]"), bBrokenBefore, Broken,
						*FString::JoinBy(DSnd, TEXT(","), [](int32 S) { return FString::Printf(TEXT("%x"), S); })));
				M.Props.Remove(&Dr);
			}
		}

		// ---- furniture: stage 6's 0x58 (-6200, 1300, bolted, R 480): an own run at it -> 0x100 var 1 (onto it), occupied
		{
			FSD2Arena S6;
			const USD2ArenaData* D6 = nullptr;
			if (BackstageArena(6, S6, D6))
			{
				Reset(S6);
				Park(S6, 3000, -1500);
				FSD2Prop F(0x58);
				const FSD2ArenaPropSetup* At = D6->PropSetups.FindByPredicate([](const FSD2ArenaPropSetup& S) { return S.Type == 0x58; });
				Check(At && At->X == -6200 && At->Z == 1300, TEXT("backstage stage 6: the 0x58 stands at (-6200, 1300)"));
				F.Arena = &S6;
				if (At)
				{
					F.Setup(*At);
				}
				F.Rng = &Rng;
				M.Props.Add(&F);
				Stage(M.A, -4000, 1300, 0x400, 0x32);                    // facing 0x400 = -x, toward it
				int32 On = -1;
				for (int32 t = 0; t < 60 && On < 0; ++t)
				{
					M.Step();
					if (M.A.Runner.Id == 0x100 && M.A.Runner.Var == 1) On = t;
				}
				Check(On >= 0 && F.bOccupied,
					FString::Printf(TEXT("backstage stage 6: an own run at the bolted 0x58 -> 0x100 var 1 at %d, occupied %d: %s"), On, F.bOccupied, *M.A.DebugString()));
				M.Props.Remove(&F);
			}
		}

		// ---- the effects' logic (what is seen is in the Niagara systems) vs the recomp's GP0 frames (RE/work/backstage/A/s9, A2/s14
		//      gp0_*.json): the SHOWER ROOM has 160 drops in the air (8 a frame x 20 frames). TestStageObjects compares all of it frame by frame
		{
			Reset(S5);
			FSD2StageObjects Fx;
			Fx.Rng = &Rng;
			Fx.Objects = ObjectOf(14, [](const FSD2ArenaStageObject& O) { return O.Kind == ESD2StageObjectKind::Shower && O.X == -750 && O.Z == 4000; });
			Stage(M.A, 3000, -3000, 0);
			Park(S5, 3000, -1500);
			M.Props.Add(&Fx);
			for (int32 t = 0; t < 40; ++t)
			{
				M.Step();
			}
			const int32 InTheAir = Fx.Falling, Running = Fx.Water.Num() ? Fx.Water[0].Drops : -1;
			uint8 Was = Rng.Index;
			M.Step();
			const int32 Taken = (uint8)(Rng.Index - Was);
			// a man under the first head: some of the drops end on him
			Stage(M.A, -750, 4000, 0);
			int32 Fewest = 1000;
			for (int32 t = 0; t < 30; ++t)
			{
				M.Step();
				Fewest = FMath::Min(Fewest, Fx.Falling);
			}
			M.Props.Remove(&Fx);

			Check(InTheAir == 160 && Running == 8 && Taken == 8 * 12 + 2 && Fewest < 160,
				FString::Printf(TEXT("backstage shower: %d drops in the air (recomp 160), %d a frame, %d numbers a frame (96 + the 2 of the contacts), %d with a man under it"),
					InTheAir, Running, Taken, Fewest));

			// the KITCHEN burner variant 1 (5120, -800, -1380): a crash there (0x298 frame 1 facing 0xC00 within 1500) -> sound 0x55, its
			// flames, 30 frames of one point light (0x200000 / 0x202000: blue 0x20), 96 sparks when the count & 7 == 7
			FSD2StageObjects Bu;
			Bu.Rng = &Rng;
			Bu.Objects = ObjectOf(16, [](const FSD2ArenaStageObject& O) { return O.Kind == ESD2StageObjectKind::Oven && O.X == 5120 && O.Z == -1380; });
			TArray<int32> BSnd, Bursts;
			int32 Flames = 0;
			Bu.OnSound = [&](int32 Id, int32) { BSnd.Add(Id); };
			Bu.StartEffect = [&](int32, int32, int32) { ++Flames; };
			Bu.OnSparks = [&](const FVector&, int32 Count) { Bursts.Add(Count); };
			M.Props.Add(&Bu);
			Stage(M.A, 4600, -1380, 0xC00, 0x298);
			int32 LitFrames = 0;
			for (int32 t = 0; t < 45; ++t)
			{
				M.Step();
				LitFrames += Bu.Lights.Num() == 1 && Bu.Lights[0].Colour.B == 0x20 ? 1 : 0;
			}
			M.Props.Remove(&Bu);
			Check(BSnd.Contains(0x55) && Flames == 1 && LitFrames == 30 && Bursts.Num() == 3 && Bursts[0] == 96,
				FString::Printf(TEXT("backstage burner: sound 0x55 %d, flames %d (1), light frames %d (30), bursts of sparks %d (3) of %d (96)"),
					BSnd.Contains(0x55), Flames, LitFrames, Bursts.Num(), Bursts.Num() ? Bursts[0] : 0));
		}

		// ---- the plaza vehicle: drives -x 256 a frame and turns a man in its way to it with 0x17C
		FSD2Arena S9;
		const USD2ArenaData* D9 = nullptr;
		if (BackstageArena(9, S9, D9))
		{
			Reset(S9);
			Park(S9, 0, -4000);
			FSD2Prop V;
			V.BecomeA(0x49);
			V.Location = 2;
			V.Place(3000, 0, 0);
			V.Bolt();
			M.Props.Add(&V);
			Stage(M.A, 0, 0, 0);
			int32 Hit = -1;
			for (int32 t = 0; t < 30 && Hit < 0; ++t)
			{
				M.Step();
				if (M.A.Runner.Id == 0x17C) Hit = t;
			}
			Check(Hit >= 0 && V.X < 3000, FString::Printf(TEXT("backstage vehicle: 0x17C at %d, car at x %d: %s"), Hit, V.X, *M.A.DebugString()));
			M.Props.Remove(&V);
			TestWhatIsPutSomewhere(9, S9, *D9);
		}
		FSD2Prop::ExtraItemTypes().Reset();                             // (the other tests are at the ring)
	}
