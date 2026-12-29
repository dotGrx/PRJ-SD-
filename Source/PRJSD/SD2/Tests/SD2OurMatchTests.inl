// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// What happens in a match where the original goes wrong (included inside the SD2CombatTest commandlet's test class): M1 .. M22 of
// RE/original_bugs.md. Each check runs twice where it can: with SD2's mistake, then without.

	static int32 AllHp(const FSD2Fighter& F) { return F.Hp[0] + F.Hp[1] + F.Hp[2] + F.Hp[3]; }

	/** runs What with SD2's mistakes and without, and tells the two answers */
	template <typename T>
	static TPair<T, T> BothWays(TFunctionRef<T()> What)
	{
		TPair<T, T> Out;
		for (const bool bOriginal : { true, false })
		{
			const SD2::FOriginalScope Way(bOriginal);
			(bOriginal ? Out.Key : Out.Value) = What();
		}
		return Out;
	}

	void TestOurReferee()
	{
		{
			// M21: knocked out while the referee counts
			const TPair<int32, int32> R = BothWays<int32>([]
			{
				FMatch M;
				M.Setup(-400, 400);
				Stage(M.B, -4600, 2000, 1024);
				M.RunUntil([&] { return M.Ref.Count == 3; }, 600);
				M.B.Decide(SD2Defeat::KnockedOut, 0);
				M.Step();
				M.Step();
				const bool bAtOnce = M.Ref.Result == ESD2MatchResult::KnockOut && M.Ref.Winner == 0 && M.Ref.Loser == 1 && M.Ref.Count == 0;
				M.RunUntil([&] { return M.Ref.Result != ESD2MatchResult::None; }, 1300);
				return bAtOnce ? 100 : (int32)M.Ref.Result;
			});
			Check(R.Key == (int32)ESD2MatchResult::RingOut && R.Value == 100,
				FString::Printf(TEXT("our matches: knocked out while the count runs: SD2 counts on (result %d), here he has lost at once (%d)"), R.Key, R.Value));
			// ... and nobody beaten: the count goes on as ever
			const TPair<int32, int32> N = BothWays<int32>([]
			{
				FMatch M;
				M.Setup(-400, 400);
				Stage(M.B, -4600, 2000, 1024);
				return M.RunUntil([&] { return M.Ref.Result != ESD2MatchResult::None; }, 1400);
			});
			Check(N.Key > 1100 && N.Key == N.Value, FString::Printf(TEXT("our matches: a plain count-out is the same (%d, %d frames)"), N.Key, N.Value));
		}
		{
			// M4: two referees, one counts at a time
			const TPair<int32, int32> R = BothWays<int32>([]
			{
				FRefMatch M;
				M.Setup(4);
				M.Step();
				M.W[2].RefCounting = 1;
				return (M.Ref.MayCountOut(M.W[2]) ? 1 : 0) + (M.Ref.MayCountOut(M.W[3]) ? 2 : 0);
			});
			Check(R.Key == 3 && R.Value == 1, FString::Printf(TEXT("our matches: while one referee counts the other one does not (SD2 %d, here %d)"), R.Key, R.Value));
		}
		{
			// M1: TIME LIMIT TITLE without the champion in it
			const TPair<int32, int32> R = BothWays<int32>([]
			{
				static FSD2MatchRules Rules;
				Rules.bTitleHolder = true;
				Rules.bContinuous = true;
				FSD2ContinuousMatch Cont;
				FMatch M;
				M.Setup(-700, 700);
				M.Ref.Continuous = &Cont;
				for (FSD2Fighter* F : { &M.A, &M.B })
				{
					F->Rules = &Rules;
					F->Referee = &M.Ref;
				}
				M.A.Partner = &M.B;                                    // (they have been in a move together)
				M.B.Partner = &M.A;
				const int32 Nobody = (M.A.FallsCountForTest() ? 1 : 0) + (M.B.FallsCountForTest() ? 2 : 0);
				Cont.Falls[1] = 1;
				return Nobody * 10 + (M.A.FallsCountForTest() ? 1 : 0) + (M.B.FallsCountForTest() ? 2 : 0);
			});
			Check(R.Key == 2 && R.Value == 32, FString::Printf(TEXT("our matches: as long as nobody holds the title everybody can be beaten, then only the holder (SD2 %02d, here %02d)"), R.Key, R.Value));
		}
	}

	void TestOurBlows()
	{
		FMatch M;
		{
			// M8: a strike from the front knocks him onto the table that stands behind him
			const TPair<int32, int32> R = BothWays<int32>([&M]
			{
				static FSD2MatchRules Rules;
				M.Setup(-1200, 1200);
				FSD2AnnounceTable Table(0x0C);
				Table.Slot = 0;
				M.Props.Insert(&Table, 0);
				PutThing(Table, 0, 1600);
				Stage(M.A, 0, -1200, 0x800);
				Stage(M.B, 0, 200, 0, 0x14A);
				const int32 On = M.RunUntil([&] { return M.B.Runner.Id == 0x622; }, 90);
				M.Props.RemoveAt(0);
				return On;
			});
			Check(R.Key < 0 && R.Value >= 0, FString::Printf(TEXT("our matches: a strike from the front knocks him onto the table behind him (SD2 %d, here after %d frames)"), R.Key, R.Value));
		}
		{
			// M9, M13: through the table
			for (const int32 Spot : { 0x62C, 0x62E, 0x62F })
			{
				const TPair<int32, int32> R = BothWays<int32>([&M, Spot]
				{
					M.Setup(-400, 400);
					Stage(M.A, -1500, -4300, 0);
					Stage(M.B, -1500, -4800, 0);
					M.Step();
					M.Press(SD2Pad::Circle);
					for (int32 t = 0; t < 160 && M.B.Runner.Id != 0x622; ++t)
					{
						M.StepWhip(SD2Pad::Down);
					}
					M.B.Stun = 300;
					Stage(M.A, M.B.Loco.X, M.B.Loco.Z + 900, 0);
					M.A.Attr = FSD2MoveAttr();                         // (what he did before)
					M.A.SlotProp = &M.TableL;
					const int32 Hp = AllHp(M.B);
					M.A.DebugStartPaired(M.B, Spot);
					M.RunUntil([&] { return M.TableL.Record == 1; }, 200);
					M.RunUntil([&] { return false; }, 12);
					return Hp - AllHp(M.B);
				});
				Check(R.Key < R.Value && R.Value >= 15, FString::Printf(TEXT("our matches: move %x through the table hurts (SD2 %d, here %d)"), Spot, R.Key, R.Value));
			}
		}
		{
			// M10: into the ring steps; M11: onto a table
			auto Whipped = [&M](bool bSteps)
			{
				M.Setup(-400, 400);
				if (bSteps)
				{
					Stage(M.A, -4600, -1900, 0xE00);
					Stage(M.B, -4250, -2250, 0x600);
				}
				else
				{
					Stage(M.A, -1500, -4300, 0);
					Stage(M.B, -1500, -4800, 0);
				}
				M.Step();
				const int32 Hp = AllHp(M.B);
				M.Press(SD2Pad::Circle);
				bool bThere = false;
				for (int32 t = 0; t < 160 && !bThere; ++t)
				{
					M.StepWhip(bSteps ? SD2Pad::Down | SD2Pad::Right : SD2Pad::Down);
					bThere = M.B.Runner.Id == (bSteps ? 0x29F : 0x622);
				}
				M.RunUntil([&] { return false; }, 40);
				return bThere ? Hp - AllHp(M.B) : -1;
			};
			const TPair<int32, int32> Steps = BothWays<int32>([&] { return Whipped(true); });
			const TPair<int32, int32> Table = BothWays<int32>([&] { return Whipped(false); });
			Check(Steps.Key >= 0 && Steps.Value >= 10 && Steps.Value > Steps.Key, FString::Printf(TEXT("our matches: whipped into the ring steps hurts (SD2 %d, here %d)"), Steps.Key, Steps.Value));
			Check(Table.Key == 0 && Table.Value >= 10, FString::Printf(TEXT("our matches: whipped onto a table hurts (SD2 %d, here %d)"), Table.Key, Table.Value));
		}
		{
			// M12: into a corner of the arena
			const TPair<int32, int32> R = BothWays<int32>([&M]
			{
				M.Setup(-400, 400);
				Stage(M.A, 0, 5000, 0);
				Stage(M.B, -4600, 4600, 0x600);                        // toward (-x, +z)
				M.B.bWhipped = true;
				M.B.PlayMotion(SD2::Motions().Run.Runs);
				M.B.State = ESD2FighterState::Action;
				M.B.Loco.RunLock = 60;
				const int32 Hp = AllHp(M.B);
				const int32 At = M.RunUntil([&] { return M.B.Runner.Id == SD2::Motions().Run.HitsAWall; }, 120);
				Info(FString::Printf(TEXT("our matches: whipped into the arena's corner: %d, %s"), At, *M.B.DebugString()));
				M.RunUntil([&] { return false; }, 40);
				return At >= 0 ? Hp - AllHp(M.B) : 0;
			});
			Check(R.Key == 0 && R.Value > 0, FString::Printf(TEXT("our matches: whipped into the arena's corner he crashes into it (SD2 %d, here %d)"), R.Key, R.Value));
		}
		{
			// M2, M3: the moves for two hurt their victim
			for (const int32 Id : { 0x96E, 0x976, 0x9C8, 0x965, 0x971 })
			{
				const TPair<FIntVector, FIntVector> R = BothWays<FIntVector>([Id]
				{
					FRefMatch T;
					T.Setup(3);
					FSD2Fighter& A = T.W[0], &V = T.W[1], &P = T.W[2];
					P.ControlType = ESD2MatchRole::Wrestler;
					P.Team = A.Team;
					P.MatchRole = SD2Role::Legal;
					T.Step();
					const FIntVector Hp(AllHp(A), AllHp(V), AllHp(P));
					A.DebugStartPaired(V, Id);
					P.DebugJoin(Id, V, A);
					T.RunUntil([&] { return A.Runner.Id != Id && V.Runner.Id != Id; }, 400);
					return FIntVector(Hp.X - AllHp(A), Hp.Y - AllHp(V), Hp.Z - AllHp(P));
				});
				Check(R.Value.X == 0 && R.Value.Y > 0 && R.Value.Z == 0 && R.Value.Y > R.Key.Y,
					FString::Printf(TEXT("our matches: the move for two %x hurts the opponent (SD2: him %d, them %d and %d; here %d, %d and %d)"), Id, R.Key.Y, R.Key.X, R.Key.Z, R.Value.Y, R.Value.X, R.Value.Z));
			}
		}
	}

	void TestOurHelpers()
	{
		// M17: who offers INTERFERENCE has somebody who comes; M22: the rumble can be held anywhere
		int32 Offers = 0, OriginalOnly = 0;
		FString Missing;
		for (const USD2MatchTypeData* Type : USD2MatchTypeData::FindAll())
		{
			if (!Type || Type->Options.RunIns == ESD2RuleOption::AlwaysOff)
			{
				continue;
			}
			++Offers;
			const USD2RunInFeature* F = Type->FindFeature<USD2RunInFeature>();
			Missing += F || Type->FindFeature<USD2TournamentFeature>() ? FString() : Type->GetName() + TEXT(" ");
			const SD2::FOriginalScope Way(true);
			OriginalOnly += F && F->DoesAnybodyCome() ? 1 : 0;
		}
		Check(Offers >= 5 && Missing.IsEmpty() && OriginalOnly < Offers, FString::Printf(TEXT("our matches: %d match types offer INTERFERENCE, in SD2 somebody comes in %d; nobody comes in: %s"), Offers, OriginalOnly, *Missing));

		// M23: who runs in runs all the way down the aisle
		{
			const TPair<int32, int32> Farthest = BothWays<int32>([]
			{
				FSD2Fighter Man;
				SD2LoadWrestler(Man, TEXT("3"));
				Man.Init(0, 0, 0);
				FSD2Arrival().Start(Man, FSD2AisleEnd());
				FSD2ObjectPass Pass;
				int32 Most = 0;
				for (int32 t = 0; t < 40; ++t)
				{
					const int32 Was = Man.Loco.Z;
					Pass.SetFighters({ &Man });
					Pass.Think([](FSD2Fighter& F) { F.Think(0, 0); });
					Pass.Finish([] {});
					Most = FMath::Max(Most, FMath::Abs(Man.Loco.Z - Was));
				}
				return Most;
			});
			Check(Farthest.Key > 1500 && Farthest.Value > 100 && Farthest.Value < 200,
				FString::Printf(TEXT("our matches: who runs in makes %d units a frame at most, nothing pushes him on (SD2: %d)"), Farthest.Value, Farthest.Key));
		}

		// M17: backstage he comes through the door farthest from the man he is after, and is there from then on
		const USD2MatchTypeData* Hardcore = USD2MatchTypeData::FindByName(TEXT("Hardcore_Single"));
		const USD2RunInFeature* Friends = Hardcore ? Hardcore->FindFeature<USD2RunInFeature>() : nullptr;
		const USD2ArenaData* Back = USD2ArenaCatalog::Get() ? USD2ArenaCatalog::Get()->LoadArena(6) : nullptr;
		if (Friends && Back)
		{
			FSD2Fighter Men[3];
			TArray<FSD2Fighter*> All;
			for (int32 i = 0; i < 3; ++i)
			{
				SD2LoadWrestler(Men[i], FString::FromInt(TArray<int32>{ 3, 0, 4 }[i]));
				Men[i].Index = i;
				Men[i].Init(i * 800 - 400, 0, 0);
				Men[i].Team = i & 1;
				Men[i].ControlType = i < 2 ? ESD2MatchRole::Wrestler : ESD2MatchRole::ComesLater;
				Men[i].MatchRole = i < 2 ? SD2Role::Legal : SD2Role::NotLegal;
				All.Add(&Men[i]);
			}
			for (FSD2Fighter& F : Men) F.Everyone = All;
			USD2RunInFeature::Hide(Men[2]);
			Men[2].ArrivesIn = 2;
			TArray<FSD2ExitTrigger> Doors;
			Doors.SetNum(2);
			Doors[0].X = 500; Doors[0].Z = 3000; Doors[0].Side = 2;
			Doors[1].X = -4000; Doors[1].Z = 2000; Doors[1].Side = 1;
			Friends->TickBackstage(All, *Back, Doors);
			const bool bNotYet = !(Men[2].Flags & SD2Flags::Solid);
			Friends->TickBackstage(All, *Back, Doors);
			const FSD2Fighter& H = Men[2];
			Check(bNotYet && (H.Flags & SD2Flags::Solid) && (H.BaseFlags & SD2Flags::Solid) && H.Loco.X == -4000 && H.Loco.Z == 2000 && (H.Loco.Facing & 0xFFF) == 0xC00
				&& H.Location == Back->ComesInAt() && H.Runner.Id == H.IdleMotion() && H.Opponent == &Men[1],
				FString::Printf(TEXT("our matches: backstage a helper comes through the farthest door: at (%d, %d) facing %x, location %d, motion %x, flags %x, against W%d"),
					H.Loco.X, H.Loco.Z, H.Loco.Facing & 0xFFF, H.Location, H.Runner.Id, H.Flags, H.Opponent ? H.Opponent->Index : -1));

			// and he comes along to the next area
			SD2Backstage::Arrive(All, FIntVector(0, 0, -2300), FSD2ExitRules(), Back->ComesInAt());
			const bool bAlong = (H.Flags & SD2Flags::Solid) && (H.BaseFlags & SD2Flags::Solid);
			USD2RunInFeature::Hide(Men[2]);
			SD2Backstage::Arrive(All, FIntVector(0, 0, -2300), FSD2ExitRules(), Back->ComesInAt());
			Check(bAlong && !(H.BaseFlags & SD2Flags::Solid), FString::Printf(TEXT("our matches: a helper who is there comes along to the next area (%d), one who is not yet does not (%x)"), bAlong, H.BaseFlags));

			// the first man looks to where the other one is, not to where he was before they left
			FSD2ExitRules Apart;
			Apart.Spots = { FIntPoint(-600, 0), FIntPoint(600, 0), FIntPoint(0, 900) };
			const TPair<int32, int32> Looks = BothWays<int32>([&]
			{
				Men[1].PutAt(FIntVector(-5000, 0, 3000), 0);
				SD2Backstage::Arrive(All, FIntVector(0, 0, -2300), Apart, Back->ComesInAt());
				return Men[0].Loco.Facing & 0xFFF;
			});
			Check(Looks.Key != 0xC00 && Looks.Value == 0xC00, FString::Printf(TEXT("our matches: after an exit the first man looks at the other one: %x (SD2: %x)"), Looks.Value, Looks.Key));
		}
		else
		{
			Check(false, TEXT("our matches: MT_Hardcore_Single has helpers"));
		}

		const USD2MatchTypeData* Rumble = USD2MatchTypeData::FindByName(TEXT("RoyalRumble"));
		const TPair<int32, int32> Arenas = BothWays<int32>([Rumble]
		{
			int32 N = 0;
			for (int32 i = 0; Rumble && i < 32; ++i) N += Rumble->AllowsStage(i) ? 1 : 0;
			return N;
		});
		Check(Rumble && Arenas.Key == 1 && Arenas.Value == 3 && Rumble->GetOnlyArena() < 0, FString::Printf(TEXT("our matches: the ROYAL RUMBLE can be held in %d arenas (SD2: %d)"), Arenas.Value, Arenas.Key));

		// M19: who is in the match is not drawn
		const USD2RosterData* Roster = USD2GameData::GetRoster();
		const USD2MatchTypeData* Single = USD2MatchTypeData::FindByName(TEXT("Single"));
		const USD2RunInFeature* RunIns = Single ? Single->FindFeature<USD2RunInFeature>() : nullptr;
		if (!Roster || !RunIns)
		{
			Check(false, TEXT("our matches: MT_Single has helpers"));
			return;
		}
		const TPair<int32, int32> Wasted = BothWays<int32>([&]
		{
			int32 N = 0;
			for (int32 Draw = 0; Draw < 60; ++Draw)
			{
				TArray<FSD2MatchEntrant> Men;
				Men.SetNum(2);
				Men[0].Wrestler = const_cast<USD2WrestlerData*>(Roster->FindByNumber(3));     // Triple H and X-Pac: friends
				Men[1].Wrestler = const_cast<USD2WrestlerData*>(Roster->FindByNumber(4));
				Men[0].Team = 0;
				Men[1].Team = 1;
				int32 n = Draw;
				RunIns->Invite(Men, *Roster, TeamsOfANewGame(), [&n](int32 Below) { n = n * 5 + 3; return n % Below; });
				N += (Men[2].IsFilled() ? 0 : 1) + (Men[3].IsFilled() ? 0 : 1);
			}
			return N;
		});
		Check(Wasted.Key > 0 && Wasted.Value == 0, FString::Printf(TEXT("our matches: Triple H against X-Pac, 120 draws: nobody comes %d times in SD2, %d times here"), Wasted.Key, Wasted.Value));
	}

	void TestOurComputer()
	{
		{
			// C1: his man stands on the roof of the cell, all doors are out
			struct FLoop { int32 Up = 0, Enters = 0, Crashes = 0, Ticks = 0; };
			const TPair<FLoop, FLoop> R = BothWays<FLoop>([]
			{
				FLoop L;
				const FIntVector4 Trials[] = { { -1200, 0, 1400, 2600 }, { 0, 1500, -2200, 400 }, { 800, -800, 300, -2000 }, { 1200, 0, 1400, 2600 }, { -300, 600, 2300, -300 } };
				for (int32 Seed = 0; Seed < 8; ++Seed)
				{
					TUniquePtr<FCellRoofRun> Run = MakeUnique<FCellRoofRun>();
					Run->Setup(TEXT("TheUndertaker"), 1, Seed * 37 + 5, 0xF);
					for (const FIntVector4& T : Trials)
					{
						const FCellRoofRun::FResult One = Run->Trial(T.X, T.Y, T.Z, T.W, 6000, false, 0);
						L.Up += One.Up >= 0 ? 1 : 0;
						L.Enters += One.Enters;
						L.Crashes += One.Crashes;
						L.Ticks += One.Up >= 0 ? One.Up : 6000;
					}
				}
				return L;
			});
			Check(R.Value.Up == 40 && R.Value.Enters == 0 && R.Key.Enters > 20 && R.Value.Ticks < R.Key.Ticks * 3 / 4,
				FString::Printf(TEXT("our matches: 40 times his man stands on the cell's roof: here he walks in through a door again %d times (SD2: %d), out %d times (%d), is up there %d times after %d frames (%d, %d)"),
					R.Value.Enters, R.Key.Enters, R.Value.Crashes, R.Key.Crashes, R.Value.Up, R.Value.Ticks / 40, R.Key.Up, R.Key.Ticks / 40));
		}
		{
			// C4: two rooms in which a wall can stand between two men (areas 10 and 17): from their door niches
			const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
			FString Stuck;
			int32 There = 0, Asked = 0;
			for (const int32 Number : { 5, 6, 8, 9, 10, 11, 12, 13, 14, 16, 17, 18 })
			{
				const USD2ArenaData* Data = Catalog ? Catalog->LoadArena(Number) : nullptr;
				if (!Data)
				{
					continue;
				}
				const FSD2Arena Area = Data->MakeArena(FSD2MatchRules::Default());
				FSD2Fighter Man;
				Man.Arena = &Area;
				Man.Location = SD2Location::Backstage;
				FSD2AiShared Sh;
				Sh.Setup.Arena = Data;
				FSD2CpuController C;
				C.Init(Man, SD2CpuProfile(22), 2);
				C.SetShared(&Sh);
				auto PushedAt = [&Area](const FVector& At)
				{
					FIntVector P = FIntVector::ZeroValue;
					uint8 Wall = 0, Apron = 0;
					for (const FSD2Boundary& B : Area.Floor) B.Push(At, P, Wall, Apron);
					return FVector(P);
				};
				FRandomStream Luck(Number);
				auto Spot = [&]
				{
					FVector At;
					do At = FVector(Luck.RandRange(-8000, 8500), 0, Luck.RandRange(-7500, 5500)); while (!PushedAt(At).IsZero());
					return At;
				};
				for (int32 n = 0; n < 1500; ++n)
				{
					const FVector From = Spot(), To = Spot();
					FVector At = From;
					FSD2AiPosRec Goal;
					Goal.X = (int16)To.X;
					Goal.Z = (int16)To.Z;
					++Asked;
					bool bThere = false;
					for (int32 t = 0; t < 600 && !bThere; ++t)
					{
						C.P.Pos[0].X = (int16)At.X;
						C.P.Pos[0].Z = (int16)At.Z;
						int32 D = C.NavLookup(Goal);
						D = D < 0 ? SD2Ai::AngleToDir8((0x1C00 - FSD2Locomotion::RAtan2((int32)(To.Z - At.Z), (int32)(To.X - At.X))) & 0xFFF) & 7 : D;
						static const FVector Ways[8] = { { 0, 0, -1 }, { -.7, 0, -.7 }, { -1, 0, 0 }, { -.7, 0, .7 }, { 0, 0, 1 }, { .7, 0, .7 }, { 1, 0, 0 }, { .7, 0, -.7 } };
						At += Ways[D] * 60.0;
						At += PushedAt(At);
						bThere = FVector::Dist2D(FVector(At.X, At.Z, 0), FVector(To.X, To.Z, 0)) < 700.0;
					}
					There += bThere;
					Stuck += bThere || Stuck.Len() > 200 ? FString() : FString::Printf(TEXT("%d: (%.0f, %.0f) to (%.0f, %.0f) "), Number, From.X, From.Z, To.X, To.Z);
				}
			}
			Check(Asked == There && Asked == 18000, FString::Printf(TEXT("our matches: %d of %d walks through the twelve areas without a map get there; stuck: %s"), There, Asked, *Stuck));
		}
		{
			// C4: diagonally into an exit
			const TPair<int32, int32> R = BothWays<int32>([]
			{
				FMatch M;
				M.Setup(-400, 400);
				int32 Sides = 0;
				for (int32 Side = 0; Side < 4; ++Side)
				{
					FSD2ExitTrigger T;
					T.Side = Side;
					for (int32 D = 0; D < 8; ++D)
					{
						M.A.DebugPlace(0, 0, 0);
						M.A.Location = SD2Location::Backstage;
						M.A.StickDir = D;
						M.A.WallId = 1;
						Sides |= (T.Scan({ &M.A }, 1500) & 0x10) ? 1 << (Side * 8 + D) : 0;
					}
				}
				return Sides;
			});
			Check((uint32)R.Key == 0xC0300C01u && (uint32)R.Value == 0xE0380E83u, FString::Printf(TEXT("our matches: the stick into an exit, 8 directions for each side: SD2 %08x, here %08x"), R.Key, R.Value));
		}
	}

	void TestOurTraffic()
	{
		// P17: in the PLAZA a car is there and gone behind the pictures that close the street off, 15000 to the one side and 16000 to the other
		const USD2ArenaData* Plaza = nullptr;
		FSD2Arena Street;
		BackstageArena(9, Street, Plaza);
		const FSD2ArenaStageObject* Traffic = Plaza ? Plaza->StageObjects.FindByPredicate([](const FSD2ArenaStageObject& O) { return O.Kind == ESD2StageObjectKind::Traffic; }) : nullptr;
		int32 Cars = 0;
		for (const int32 Type : Traffic ? Traffic->Items : TArray<int32>())
		{
			const UStaticMesh* Mesh = Plaza->FindPropMesh(Type).LoadSynchronous();
			const int32 Half = Mesh ? FMath::CeilToInt32(Mesh->GetBounds().BoxExtent.GetMax() / SD2::UnitToCm) : 0;
			using FEnds = TPair<int32, int32>;
			const TPair<FEnds, FEnds> Ends = BothWays<FEnds>([&]
			{
				FSD2Prop Car(Type);
				Car.ComeBy(Type, FVector(Traffic->X, Traffic->Y, Traffic->Z), Plaza->ComesInAt());
				FEnds E(Car.X, Car.X);
				for (int32 t = 0; t < 400 && !Car.bEmptySlot; ++t)
				{
					E.Value = Car.X;
					Car.GameFrame({});
				}
				return Car.bEmptySlot ? E : FEnds(0, 0);
			});
			Cars += Half > 2000 && Ends.Value.Key - Half >= 15000 && Ends.Value.Value + Half <= -16000 && Ends.Key.Key == 13000 && FMath::Abs(Ends.Key.Value + 13000) <= 320 ? 1 : 0;
			Info(FString::Printf(TEXT("car 0x%02X, %d to either side of its middle, from %d to %d (SD2: %d to %d)"), Type, Half, Ends.Value.Key, Ends.Value.Value, Ends.Key.Key, Ends.Key.Value));
		}
		Check(Cars == 2, FString::Printf(TEXT("our matches: %d of the 2 cars in the PLAZA come and go out of sight"), Cars));
	}

	void TestOurMatches()
	{
		TestOurReferee();
		TestOurBlows();
		TestOurHelpers();
		TestOurComputer();
		TestOurTraffic();
	}
