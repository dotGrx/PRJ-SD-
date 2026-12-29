// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// How a match ends: the message, the bell, the winners' screen (included inside the SD2CombatTest commandlet's test class). Ground truth:
// the game's own code, run for every result and for 400 line-ups (RE/tools/match_end_ref.py; the line-ups are in RE/work/replay/winners.txt).

	static FString MatchEndSounds(const TArray<TPair<int32, FSD2TimedSound>>& Heard)
	{
		return FString::JoinBy(Heard, TEXT(" "), [](const TPair<int32, FSD2TimedSound>& X) { return FString::Printf(TEXT("%d %d %d"), X.Key, X.Value.Sound, X.Value.Volume); });
	}

	/** pictures by their number among the HUD's sprites, and where */
	static FString MatchEndPictures(TConstArrayView<FSD2HudPicture> Pictures)
	{
		return FString::JoinBy(Pictures, TEXT(" "), [](const FSD2HudPicture& P)
		{
			return FString::Printf(TEXT("%d %d %d"), FParse::HexNumber(*GetNameSafe(P.Picture).Mid(4, 2)), P.Corner.X, P.Corner.Y);
		});
	}

	/** one message frame by frame: "delay frames last-frames-Start-ends-it-in | pictures | sounds" */
	static FString MatchEndMessage(ESD2MatchResult Result, bool bSilent = false)
	{
		TArray<TPair<int32, FSD2TimedSound>> Heard;
		FString Pictures;
		int32 FirstSeen = 0, Last[2] = {};
		for (const uint16 Pressed : { uint16(0), uint16(SD2Pad::Start) })
		{
			FSD2MatchEnding E;
			E.Begin(Result, bSilent);
			int32 Frame = 0;
			do
			{
				++Frame;
				E.Tick([&](const FSD2TimedSound& S) { if (!Pressed) Heard.Emplace(Frame, S); });
				if (E.GetPictures().Num() > 0 && !FirstSeen)
				{
					FirstSeen = Frame;
					Pictures = MatchEndPictures(E.GetPictures());
				}
			}
			while (Frame < 1000 && !E.IsOver(Pressed));
			Last[Pressed ? 1 : 0] = Frame;
		}
		FirstSeen = FirstSeen ? FirstSeen : 2;
		return FString::Printf(TEXT("%d %d %d | %s | %s"), FirstSeen - 2, Last[0] + 1 - FirstSeen, Last[0] + 1 - Last[1], *Pictures, *MatchEndSounds(Heard));
	}

	/** the message over a match that goes on: "frames | sounds"; the frame after the decision is its first */
	static FString MatchEndRunningMessage(ESD2MatchResult Result)
	{
		TArray<TPair<int32, FSD2TimedSound>> Heard;
		FSD2ContinuousMatch C;
		C.Kind = Result;
		C.Msg = 0;
		int32 Seen = 0, Frame = 0;
		C.OnSound = [&](int32 Id, int32 Volume)
		{
			FSD2TimedSound S;
			S.Sound = Id;
			S.Volume = Volume;
			Heard.Emplace(Frame, S);
		};
		while (C.Msg >= 0 && Frame < 1000)
		{
			++Frame;
			C.TickMessage();
			Seen += C.GetPictures().Num() > 0;
		}
		return FString::Printf(TEXT("%d | %s"), Seen, *MatchEndSounds(Heard));
	}

	/** the records of a match type (the SLOBBER KNOCKER's), as the game's own code keeps them (RE/tools/records_ref.py) */
	static void TestRecords()
	{
		TArray<FString> Lines;
		if (!FFileHelper::LoadFileToStringArray(Lines, *SD2RecordedFile(TEXT("work/replay/records.txt"))))
		{
			Info(TEXT("matchend: no RE/work/replay/records.txt (RE/tools/records_ref.py writes it)"));
			return;
		}
		auto Record = [](int32 Number, int32 Wins)
		{
			FSD2MatchRecord R;
			R.Wrestler = TSoftObjectPtr<USD2WrestlerData>(FSoftObjectPath(SD2FindWrestler(FString::FromInt(Number))));
			R.Wins = Wins;
			return R;
		};
		int32 Num = 0, NumSame = 0;
		for (const FString& Line : Lines)
		{
			TArray<FString> Parts;
			if (Line.ParseIntoArray(Parts, TEXT("|")) != 3)
			{
				continue;
			}
			const TArray<int32> Before = EntranceNumbers(Parts[0]), New = EntranceNumbers(Parts[1]), Want = EntranceNumbers(Parts[2]);
			TArray<FSD2MatchRecord> Records;
			for (int32 i = 0; i < Before.Num(); i += 2)
			{
				Records.Add(Record(Before[i], Before[i + 1]));
			}
			USD2MatchSetupSubsystem::InsertRecord(Records, Record(New[0], New[1]));
			bool bSame = Records.Num() * 2 == Want.Num();
			for (int32 i = 0; bSame && i < Records.Num(); ++i)
			{
				const FSD2MatchRecord W = Record(Want[2 * i], Want[2 * i + 1]);
				bSame = Records[i].Wrestler == W.Wrestler && !W.Wrestler.IsNull() && Records[i].Wins == W.Wins;
			}
			++Num;
			NumSame += bSame;
		}
		Check(Num == 300 && NumSame == Num, FString::Printf(TEXT("matchend: a result finds its place among the records as in the game in %d of %d cases"), NumSame, Num));
	}

	static void TestMatchEnd()
	{
		const USD2MatchEndData* Data = USD2GameData::GetMatchEnd();
		if (!Data)
		{
			Check(false, TEXT("matchend: the game's data about the end of a match"));
			return;
		}
		auto Nothing = [](const FSD2TimedSound&) {};

		// ---- the messages (FUN_80018520, FUN_800181A4, FUN_8001845C, FUN_80018004, FUN_800185F4, FUN_800180D8) and FUN_800182A8
		struct FMessage { int32 Result; const TCHAR* Alone; const TCHAR* OverAMatch; };
		const FMessage Messages[] = {
			{ 1, TEXT("0 120 30 | 8 130 108 | 1 47 100 31 128 127"), TEXT("60 | 1 47 100 30 128 127") },
			{ 2, TEXT("30 120 30 | 10 138 99 | 31 130 127 61 49 100"), TEXT("60 | 1 47 100 1 130 127 30 49 100") },
			{ 3, TEXT("0 120 30 | 12 104 108 11 152 108 | 31 129 127"), TEXT("60 | 1 47 100 30 129 127") },
			{ 5, TEXT("0 120 30 | 9 112 108 | 11 131 127 31 47 100"), TEXT("60 | 1 47 100 10 131 127 30 47 100") },
			{ 6, TEXT("0 60 30 |  | 1 47 100"), nullptr },
			{ 7, TEXT("0 120 30 | 12 104 108 11 152 108 | 31 129 127"), TEXT("60 | 1 47 100 30 129 127") },
			{ 8, TEXT("0 120 30 | 13 114 108 | 11 132 127"), nullptr } };
		for (const FMessage& M : Messages)
		{
			const FString Alone = MatchEndMessage((ESD2MatchResult)M.Result);
			const FString Over = M.OverAMatch ? MatchEndRunningMessage((ESD2MatchResult)M.Result) : FString();
			Check(Alone == M.Alone && (!M.OverAMatch || Over == M.OverAMatch), FString::Printf(TEXT("matchend: the message of result %d: %s (SD2 %s); over a match that goes on: %s (SD2 %s)"),
				M.Result, *Alone, M.Alone, *Over, M.OverAMatch ? M.OverAMatch : TEXT("never")));
		}
		Check(MatchEndMessage(ESD2MatchResult::TimeUp, true) == TEXT("0 120 30 | 13 114 108 | "), TEXT("matchend: TIME-UP that is no draw is only shown"));
		{
			FSD2MatchEnding E;
			E.Begin(ESD2MatchResult::Special, false);
			E.Tick(Nothing);
			Check(E.GetPictures().IsEmpty() && E.IsOver(0), TEXT("matchend: who got out of the cage poses in the very next frame"));
		}

		// ---- the bell (FUN_8004E7A4): every decision has its own
		{
			FSD2DecisionBell Bell;
			FString Rung;
			for (int32 Frame = 1; Frame < 120; ++Frame)
			{
				if (Frame == 1 || Frame == 21)
				{
					Bell.Ring();
				}
				Bell.Tick([&](const FSD2TimedSound& S) { Rung += FString::Printf(TEXT(" %d:%d/%d"), Frame, S.Sound, S.Volume); });
			}
			Check(Rung == TEXT(" 30:25/127 40:25/127 50:25/127 50:25/127 60:25/127 70:25/127") && Bell.NumRinging() == 0,
				FString::Printf(TEXT("matchend: the bells of two decisions, 20 frames apart:%s"), *Rung));
			Check(!Data->Find(ESD2MatchResult::TimeUp)->bBell && !Data->Find(ESD2MatchResult::TimeUp)->bWinnersPose && !Data->Find(ESD2MatchResult::DoubleCountOut)->bWinnersPose
				&& Data->Find(ESD2MatchResult::Prize)->bBell && Data->Find(ESD2MatchResult::Special)->bWinnersPose,
				TEXT("matchend: no bell when the time is up, nobody poses then or after a double count-out"));
		}

		// ---- how long the winners' screen lasts (FUN_800186A0's loop)
		FSD2Fighter Base;
		if (!SD2LoadWrestler(Base, TEXT("TheRock")))
		{
			Check(false, TEXT("matchend: a wrestler"));
			return;
		}
		{
			auto Lasts = [&](uint16 Pressed)
			{
				FSD2Fighter F = Base;
				F.Init(0, 0, 0);
				F.PlayMotion(0x78B);                                       // (no victory pose of its own kind)
				FSD2MatchEnding E;
				E.Phase = FSD2MatchEnding::EPhase::Winners;
				E.Winners = { &F };
				int32 n = 0;
				for (; n < 2000 && !E.IsOver(Pressed); ++n)
				{
					E.Tick(Nothing);
				}
				return n;
			};
			int32 Ending = 0;
			for (int32 b = 0; b < 16; ++b)
			{
				Ending |= Lasts(uint16(1 << b)) == 12 ? 1 << b : 0;
			}
			int32 First = 0, Last = 0, Num = 0;
			for (int32 i = 0x800; i < 0x9FF; ++i)
			{
				if (Data->EndsWithThePose(i))
				{
					First = First ? First : i;
					Last = i;
					++Num;
				}
			}
			Check(Lasts(0) == 501 && Ending == 0x860 && First == 0x898 && Last == 0x8FC && Num == 0x65,
				FString::Printf(TEXT("matchend: the winners' screen lasts %d frames (501), after 12 of them the buttons %x end it (860), and the poses %x..%x do (898..8fc)"), Lasts(0), Ending, First, Last));
		}

		// ---- who poses how: result winner cell slobber random-index | (team control-type role victory-pose) x4 | (motion track in-sight place height side) x4
		TArray<FString> Lines;
		if (!FFileHelper::LoadFileToStringArray(Lines, *SD2RecordedFile(TEXT("work/replay/winners.txt"))))
		{
			Info(TEXT("matchend: no RE/work/replay/winners.txt (RE/tools/match_end_ref.py writes it)"));
			return;
		}
		TArray<FSD2Fighter> Men;
		Men.SetNum(4);
		int32 Screens = 0, Wrong = 0, Together = 0;
		FString FirstWrong;
		for (const FString& Line : Lines)
		{
			TArray<FString> Parts, LineUp, Want;
			if (Line.ParseIntoArray(Parts, TEXT("|")) != 3 || Parts[1].ParseIntoArrayWS(LineUp) != 4 || Parts[2].ParseIntoArrayWS(Want) != 4)
			{
				continue;
			}
			const TArray<int32> Case = EntranceNumbers(Parts[0]);
			FSD2Rng Rng;
			Rng.Index = uint8(Case[4]);
			FSD2MatchRules Rules = FSD2MatchRules::Default();
			Rules.bCell = Case[2] != 0;
			TArray<FSD2Fighter*> BySlot;
			for (int32 k = 0; k < 4; ++k)
			{
				const TArray<int32> N = EntranceNumbers(LineUp[k].Replace(TEXT(","), TEXT(" ")));
				if (N.Num() < 4)
				{
					BySlot.Add(nullptr);
					continue;
				}
				FSD2Fighter& F = Men[k];
				F = Base;
				F.Index = k;
				F.Init(1200 * k - 1800, 4000, 0);
				F.Location = 1;
				F.AnchorY = 0;
				F.RopeSide = 0;
				F.Team = N[0];
				F.ControlType = ESD2MatchRole(N[1]);
				F.MatchRole = N[2];
				F.Moveset[68] = N[3];
				F.SharedRng = &Rng;
				BySlot.Add(&F);
			}
			FSD2MatchEnding E;
			E.BeginWinners(BySlot, Case[1], (ESD2MatchResult)Case[0], Rules);
			++Screens;
			Together += E.Winners.Num() > 1;
			bool bSame = E.Winners.Num() > 0 && E.Winners[0] == BySlot[Case[1]];
			FString Have;
			for (int32 k = 0; k < 4; ++k)
			{
				const FSD2Fighter* F = BySlot[k];
				const TArray<int32> W = EntranceNumbers(Want[k].Replace(TEXT(","), TEXT(" ")));
				const int32 Seen = F && (F->Flags & SD2Flags::Solid) ? 1 : 0;
				Have += F ? FString::Printf(TEXT("%d,%d,%d,%d,%d,%d "), F->Runner.Id, F->Runner.Sel, Seen, F->Location, F->AnchorY, F->RopeSide) : FString(TEXT("- "));
				// (whom nobody sees lies wherever he was; who poses outside takes his side from there)
				bSame &= F ? W.Num() == 6 && F->Runner.Id == W[0] && F->Runner.Sel == W[1] && Seen == W[2] && (!Seen || (F->Location == W[3] && F->AnchorY == W[4] && (W[3] || F->RopeSide == W[5])))
						&& (F->BaseFlags & SD2Flags::Solid) && F->bHuman && F->bMatchOver
					: W.Num() == 1;
			}
			if (!bSame && Wrong++ < 4)
			{
				FirstWrong += FString::Printf(TEXT("\n    %s\n      port: %s"), *Line, *Have);
			}
		}
		Check(Screens >= 400 && Wrong == 0, FString::Printf(TEXT("matchend: %d winners' screens, %d of them with a team: %d not as in SD2%s"), Screens, Together, Wrong, *FirstWrong));
	}
