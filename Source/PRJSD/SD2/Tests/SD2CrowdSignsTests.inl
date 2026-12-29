// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// Whose signs the crowd holds up (included inside the SD2CombatTest commandlet's test class). Ground truth: the picture memory of the running
// game in these matches (RE/arena_findings.md 3).

	void TestCrowdSigns()
	{
		constexpr int32 Nobody = -1, Nothing = -1, Arenas = -2;  // (Arenas: the arena's own signs)
		const USD2ArenaCatalog* Catalog = USD2ArenaCatalog::Get();
		auto Picture = [&](int32 Whose, int32 Arena) -> UTexture2D*
		{
			const USD2ArenaData* Data = Catalog ? Catalog->FindArena(Arena) : nullptr;
			const USD2WrestlerData* Who = Whose >= 0 ? SD2FindWrestler(FString::FromInt(Whose)) : nullptr;
			return Who ? Who->CrowdSigns.LoadSynchronous() : Whose == Arenas && Data ? Data->CrowdSigns.LoadSynchronous() : nullptr;
		};
		auto Man = [](int32 Number) { return TSoftObjectPtr<USD2WrestlerData>(FSoftObjectPath(SD2FindWrestler(FString::FromInt(Number)))); };
		auto Is = [&](const FSD2CrowdSigns& Signs, int32 Arena, const TArray<int32>& Want, FString& Out)
		{
			bool bOk = true;
			for (int32 i = 0; i < 4; ++i)
			{
				const UTexture2D* Up = Signs.For(i);
				bOk &= Up == Picture(Want[i], Arena) && (Want[i] == Nothing) == (Up == nullptr);
				Out += FString::Printf(TEXT(" %s"), Up ? *Up->GetName() : TEXT("nothing"));
			}
			return bOk;
		};
		auto Match = [&](int32 Arena, const TArray<int32>& Men, int32 ComesLater = -1)
		{
			TArray<FSD2MatchEntrant> Entrants;
			for (int32 i = 0; i < Men.Num(); ++i)
			{
				FSD2MatchEntrant& E = Entrants.AddDefaulted_GetRef();
				E.Wrestler = Man(Men[i]);
				E.Role = i == ComesLater ? ESD2MatchRole::ComesLater : ESD2MatchRole::Wrestler;
			}
			FSD2CrowdSigns Signs;
			Signs.ArenaIsBuilt(Catalog ? Catalog->FindArena(Arena) : nullptr, Entrants);
			for (int32 i = 0; i < Men.Num(); ++i)
			{
				Signs.ManIsHere(i, Entrants[i].Wrestler.LoadSynchronous());
			}
			return Signs;
		};
		struct FCase { const TCHAR* What; int32 Arena; TArray<int32> Men; TArray<int32> Want; };
		const FCase Cases[] = {
			{ TEXT("a tag match, Saturn has none"), 0, { 37, 45, 14, 8 }, { 37, 45, Nothing, 8 } },
			{ TEXT("Saturn first: nothing for the empty places either"), 0, { 14, 2, Nobody, Nobody }, { Nothing, 2, Nothing, Nothing } },
			{ TEXT("Saturn first in the arena with signs of its own"), 2, { 14, 2, Nobody, Nobody }, { Arenas, 2, Arenas, Arenas } },
			{ TEXT("Saturn second"), 1, { 2, 14, Nobody, Nobody }, { 2, Nothing, 2, 2 } } };
		for (const FCase& C : Cases)
		{
			FString Up;
			const bool bOk = Is(Match(C.Arena, C.Men), C.Arena, C.Want, Up);
			Check(bOk, FString::Printf(TEXT("the crowd's signs, %s:%s"), C.What, *Up));
		}

		// a friend who may run in has his place, but the people there cheer for the first man; a new man brings his own, unless he has none; when
		// the match comes back from backstage the arena's own signs are up again
		FString Later, New, Back;
		const bool bLater = Is(Match(0, { 0, 1, 8, Nobody }, 2), 0, { 0, 1, 0, 0 }, Later);
		FSD2CrowdSigns Signs = Match(0, { 2, 1 });
		Signs.ManIsHere(1, SD2FindWrestler(TEXT("8")));
		Signs.ManIsHere(0, SD2FindWrestler(TEXT("14")));
		const bool bNew = Is(Signs, 0, { 2, 8, 2, 2 }, New);
		Signs = Match(2, { 37, 45 });
		TArray<FSD2MatchEntrant> Two;
		Two.SetNum(2);
		Two[0].Wrestler = Man(37);
		Two[1].Wrestler = Man(45);
		Signs.ArenaIsBuilt(Catalog ? Catalog->FindArena(2) : nullptr, Two);
		const bool bBack = Is(Signs, 2, { Arenas, 45, Arenas, Arenas }, Back);
		Check(bLater && bNew && bBack, FString::Printf(TEXT("the crowd's signs: with a friend outside%s; after two new men%s; back in the arena%s"), *Later, *New, *Back));
	}
