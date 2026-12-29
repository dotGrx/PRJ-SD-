// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// The pause menu of a match and the option PLAYER'S INDICATOR (included inside the SD2CombatTest commandlet's test class). Ground truth:
// RE/work/replay/pause.txt (RE/tools/pause_ref.py runs the game's own menu and writes down what the pads say, what is drawn and what is heard).

	/** How far a line of what is drawn is from SD2's: 0 = the same, -1 = it is something else. SD2 cuts what moves down to whole pixels and what
	 *  glows to whole steps of a colour, the port is in between: less than a pixel, or one step, away. */
	static double DrawnApart(const FString& Have, const FString& Want)
	{
		if (Have == Want)
		{
			return 0.0;
		}
		TArray<FString> A, B;
		Have.ParseIntoArray(A, TEXT(" "));
		Want.ParseIntoArray(B, TEXT(" "));
		if (A.Num() != B.Num())
		{
			return -1.0;
		}
		const bool bGlows = Want.EndsWith(TEXT(" add")) && !Want.StartsWith(TEXT("hud_"));
		double Most = 0.0;
		for (int32 i = 0; i < A.Num(); ++i)
		{
			if (A[i] == B[i])
			{
				continue;
			}
			FString H[2], W[2];
			if (A[i].Split(TEXT(","), &H[0], &H[1]) && B[i].Split(TEXT(","), &W[0], &W[1]))
			{
				for (int32 k : { 0, 1 })
				{
					const double At = FCString::Atod(*H[k]), Apart = FMath::Abs(At - FCString::Atod(*W[k]));
					if (Apart >= 1.0 || (Apart > 0.0 && At == FMath::RoundToDouble(At)))
					{
						return -1.0;
					}
					Most = FMath::Max(Most, Apart);
				}
			}
			else if (bGlows && A[i].Len() == 6 && B[i].Len() == 6)
			{
				const FColor At = FColor::FromHex(A[i]), To = FColor::FromHex(B[i]);
				const int32 Apart = FMath::Max3(FMath::Abs(At.R - To.R), FMath::Abs(At.G - To.G), FMath::Abs(At.B - To.B));
				if (Apart > 1)
				{
					return -1.0;
				}
				Most = FMath::Max(Most, double(Apart));
			}
			else
			{
				return -1.0;
			}
		}
		return Most;
	}

	/** the men and the pads of a recorded pause */
	struct FPauseStage
	{
		TArray<TUniquePtr<FSD2Fighter>> Men;
		TArray<FSD2Fighter*> Places;
		USD2PadSubsystem* Players = NewObject<USD2PadSubsystem>(NewObject<UGameInstance>(GEngine));
		FSD2MatchPads Pads;

		static TArray<int32> Numbers(const FJsonObject& Of, const TCHAR* Field)
		{
			TArray<int32> Out;
			for (const TSharedPtr<FJsonValue>& V : Of.GetArrayField(Field))
			{
				Out.Add(int32(V->AsNumber()));
			}
			return Out;
		}

		void Set(const FJsonObject& Case)
		{
			Men.Reset();
			Places.Reset();
			Pads = FSD2MatchPads();
			for (const TSharedPtr<FJsonValue>& V : Case.GetArrayField(TEXT("men")))
			{
				if (V->IsNull())
				{
					Places.Add(nullptr);
					continue;
				}
				const FJsonObject& M = *V->AsObject();
				FSD2Fighter& Man = *Men.Add_GetRef(MakeUnique<FSD2Fighter>());
				Man.Index = Places.Num();
				Man.Flags = M.GetIntegerField(TEXT("here")) != 0 ? SD2Flags::Solid : 0;
				Man.bHuman = M.GetIntegerField(TEXT("human")) == 1;
				Man.bHumanSlot = M.GetIntegerField(TEXT("other")) != 0;
				Man.PadIndex = M.GetIntegerField(TEXT("pad"));
				Man.Decided = uint8(M.GetIntegerField(TEXT("decided")));
				Places.Add(&Man);
			}
		}

		void Read(const TArray<int32>& There, const TArray<int32>& Held)
		{
			for (int32 k = 0; k < SD2::NumPads; ++k)
			{
				Players->SetDebugPad(k, There[k] ? Held[k] : USD2PadSubsystem::NoPad);
			}
			Pads.Poll(Players);
		}
	};

	struct FPauseCount
	{
		int32 Cases = 0, Frames = 0, Lines = 0, Between = 0, Wrong = 0;
		FString First;

		void Miss(const FString& What)
		{
			First += ++Wrong <= 8 ? TEXT("\n    ") + What : FString();
		}
	};

	/** a whole pause with its pads: what is drawn, heard, set and how it ends */
	static void PlayPause(const USD2PauseData& Look, const FJsonObject& Case, FPauseStage& On, FPauseCount& All)
	{
		USD2DataSubsystem* Data = GEngine->GetEngineSubsystem<USD2DataSubsystem>();
		const TArray<FName> Switches = { TEXT("bCameraAngles"), TEXT("bPlayersIndicator") };
		auto Number = [&Case](const TCHAR* Field) { return Case.GetIntegerField(Field); };
		const TArray<int32> First = FPauseStage::Numbers(Case, TEXT("options"));
		for (int32 i = 0; i < Switches.Num(); ++i)
		{
			Data->SetOption(Switches[i], First[i] == 0);                       // (SD2: 0 = ON)
		}
		On.Set(Case);
		On.Read(FPauseStage::Numbers(Case, TEXT("there")), FPauseStage::Numbers(Case, TEXT("held")));
		const FString Name = FString::Printf(TEXT("menu %d"), All.Cases++);
		const int32 Pad = FSD2PauseMenu::WhoPauses(On.Places, On.Pads);
		if (Pad != Number(TEXT("owner")))
		{
			All.Miss(FString::Printf(TEXT("%s: pad %d opens it, not %d"), *Name, Pad, Number(TEXT("owner"))));
			return;
		}
		FSD2PauseMenu Menu;
		FSD2Rng Rng;
		Menu.Open(Look, Pad, Rng);
		if (Rng.TableDraws != Number(TEXT("draws")))
		{
			All.Miss(FString::Printf(TEXT("%s: %d random numbers, not %d"), *Name, Rng.TableDraws, Number(TEXT("draws"))));
		}
		TArray<FString> Heard, Want;
		auto Play = [&Heard](const FSD2SoundCue& Cue) { Heard.Add(FString::Printf(TEXT("%02x at %d"), Cue.Sound, Cue.Volume)); };
		auto Drawn = [&]
		{
			TArray<FSD2PsxPrim> Prims;
			Menu.Draw(Look, 1.0f, Prims);
			return HudLines(Prims);
		};
		const TArray<TSharedPtr<FJsonValue>>& Frames = Case.GetArrayField(TEXT("frames"));
		for (int32 f = 0; f < Frames.Num(); ++f)
		{
			const FJsonObject& Frame = *Frames[f]->AsObject();
			const FString At = FString::Printf(TEXT("%s frame %d"), *Name, f);
			++All.Frames;
			On.Read(FPauseStage::Numbers(Frame, TEXT("there")), FPauseStage::Numbers(Frame, TEXT("held")));
			Heard.Reset();
			const FSD2PauseMenu::EResult Result = Menu.Step(Look, On.Places, On.Pads, Play);

			TArray<FString> Said;
			Frame.TryGetStringArrayField(TEXT("said"), Said);
			TArray<FString> Sounds;
			for (const FString& S : Said)
			{
				// (the crowd's two beds start again when the match goes on: that is the match's)
				if (S.StartsWith(TEXT("sound ")) && !S.StartsWith(TEXT("sound 2d")) && !S.StartsWith(TEXT("sound 2e")))
				{
					Sounds.Add(S.Mid(6, 2) + TEXT(" at 100"));
				}
			}
			if (Heard != Sounds)
			{
				All.Miss(FString::Printf(TEXT("%s: heard %s, not %s"), *At, *FString::Join(Heard, TEXT(", ")), *FString::Join(Sounds, TEXT(", "))));
			}
			const TArray<int32> Set = FPauseStage::Numbers(Frame, TEXT("options"));
			for (int32 i = 0; i < Switches.Num(); ++i)
			{
				if (USD2GameData::GetOptions().GetSwitch(Switches[i]) != (Set[i] == 0))
				{
					All.Miss(FString::Printf(TEXT("%s: %s is not as it should be"), *At, *Switches[i].ToString()));
				}
			}
			if (f == Frames.Num() - 1)
			{
				if (Number(TEXT("result")) == 0)
				{
					if (Result != FSD2PauseMenu::EResult::TheMatchGoesOn)
					{
						All.Miss(At + TEXT(": the match should go on"));
					}
					break;
				}
				// it is left, after a while in which the last picture stays
				TArray<FString> Stays = Drawn();
				bool bStays = Result == FSD2PauseMenu::EResult::Stays && Stays.Num() == Want.Num();
				for (int32 i = 0; bStays && i < Stays.Num(); ++i)
				{
					bStays = DrawnApart(Stays[i], Want[i]) >= 0.0;
				}
				Heard.Reset();
				int32 Waited = 0;
				for (; Waited < 100 && Menu.Step(Look, On.Places, On.Pads, Play) == FSD2PauseMenu::EResult::Stays; ++Waited)
				{
					bStays &= Drawn() == Stays;
				}
				if (!bStays || Heard.Num() > 0 || Waited + 1 != 30 / 2)          // (SD2 waits for 30 pictures, 60 of them a second)
				{
					All.Miss(FString::Printf(TEXT("%s: the match is left after %d frames, the picture %s"), *At, Waited + 1, bStays ? TEXT("stays") : TEXT("changes")));
				}
				break;
			}
			if (Result != FSD2PauseMenu::EResult::Stays)
			{
				All.Miss(At + TEXT(": it is over too soon"));
				break;
			}
			// (a number: that line of the frame before)
			TArray<FString> Now;
			for (const TSharedPtr<FJsonValue>& V : Frame.GetArrayField(TEXT("drawn")))
			{
				Now.Add(V->Type == EJson::String ? V->AsString() : Want[int32(V->AsNumber())]);
			}
			Want = MoveTemp(Now);
			const TArray<FString> Have = Drawn();
			for (int32 i = 0; i < FMath::Max(Have.Num(), Want.Num()); ++i)
			{
				const FString H = Have.IsValidIndex(i) ? Have[i] : TEXT("nothing"), W = Want.IsValidIndex(i) ? Want[i] : TEXT("nothing");
				const double Apart = DrawnApart(H, W);
				++All.Lines;
				All.Between += Apart > 0.0 ? 1 : 0;
				if (Apart < 0.0)
				{
					All.Miss(FString::Printf(TEXT("%s line %d: %s, not %s"), *At, i, *H, *W));
				}
			}
		}
	}

	/** the ring under a man, as its material draws it from the numbers in the data: the corners of SD2's thirteen shapes lie on it. (It cuts down
	 *  to whole numbers three times on the way, always to the same side: so they are up to three tenths of a centimetre away) */
	static void CompareRing(const FSD2IndicatorLook& Look, const FJsonObject& Case, FPauseCount& All)
	{
		auto Number = [&Case](const TCHAR* Field) { return Case.GetIntegerField(Field); };
		const FTransform Lies(FRotator(0.0, ASD2Indicators::RingYaw(Number(TEXT("angle"))), 0.0),
			SD2::PsxToWorld(FVector(Number(TEXT("x")), Number(TEXT("y")), Number(TEXT("z")))));
		TArray<FString> Shapes;
		Case.TryGetStringArrayField(TEXT("drawn"), Shapes);
		const int32 Slot = Number(TEXT("slot")), Target = Number(TEXT("target"));
		++All.Cases;
		if (!Look.Rings.IsValidIndex(Slot) || !Look.Rings.IsValidIndex(Target) || Shapes.Num() == 0)
		{
			All.Miss(TEXT("there are no colours for this place, or there is nothing to compare"));
			return;
		}
		// the ring's parts are drawn from the last to the first, the arrowhead behind them
		const int32 Parts = Shapes.Num() - 1;
		const double Part = (4096.0 - Look.RingGap) / Parts;
		for (int32 s = 0; s < Shapes.Num(); ++s)
		{
			TArray<TPair<FVector2D, FColor>> Mine;
			auto Add = [&](double Forward, double Aside, const FColor& Colour) { Mine.Add({ FVector2D(Forward, Aside), Colour }); };
			if (s < Parts)
			{
				for (const bool bOutside : { false, true })
				{
					for (const int32 End : { 1, 0 })
					{
						const double Turned = (Look.RingGap / 2.0 + Part * (Parts - s - End)) * UE_DOUBLE_TWO_PI / 4096.0;
						const int32 Far = bOutside ? Look.RingOutside : Look.RingInside;
						Add(Far * FMath::Cos(Turned), Far * FMath::Sin(Turned), bOutside ? Look.Rings[Slot].Outside : Look.Rings[Slot].Inside);
					}
				}
			}
			else
			{
				Add(Look.HeadWing.X, -Look.HeadWing.Y, Look.Rings[Target].Outside);
				Add(Look.HeadTip, 0, Look.Rings[Target].Inside);
				Add(Look.HeadNotch, 0, Look.Rings[Target].Outside);
				Add(Look.HeadWing.X, Look.HeadWing.Y, Look.Rings[Target].Outside);
			}
			TArray<FString> Corners;
			Shapes[s].Mid(8).ParseIntoArray(Corners, TEXT(" - "));
			bool bSame = Corners.Num() == Mine.Num();
			FString Have;
			for (int32 i = 0; i < Mine.Num(); ++i)
			{
				const FVector At = SD2::WorldToPsx(Lies.TransformPosition(FVector(Mine[i].Key, 0.0) * SD2::UnitToCm));
				Have += FString::Printf(TEXT(" - %.1f,%.1f %02x%02x%02x"), At.X, At.Z, Mine[i].Value.R, Mine[i].Value.G, Mine[i].Value.B);
				FString Place, Colour, X, Z;
				bSame = bSame && Corners[i].Split(TEXT(" "), &Place, &Colour) && Place.Split(TEXT(","), &X, &Z) && FColor::FromHex(Colour) == Mine[i].Value
					&& FMath::Abs(FCString::Atod(*X) - At.X) < 3.0 && FMath::Abs(FCString::Atod(*Z) - At.Z) < 3.0;
			}
			++All.Lines;
			if (!bSame)
			{
				All.Miss(FString::Printf(TEXT("ring %d shape %d: %s, not %s"), All.Cases, s, *Have.Mid(3), *Shapes[s]));
			}
		}
	}

	static void CompareArrow(const FSD2IndicatorLook& Look, const FJsonObject& Case, FPauseCount& All)
	{
		auto Number = [&Case](const TCHAR* Field) { return Case.GetIntegerField(Field); };
		TArray<FString> Shapes, Mine;
		Case.TryGetStringArrayField(TEXT("drawn"), Shapes);
		const int32 Type = Number(TEXT("type"));
		if (!USD2ItemLibrary::FindItem(Type) && !FSD2Prop::ExtraItemTypes().Contains(Type))
		{
			return;                                                          // (nothing in the game has this number)
		}
		FSD2Prop Thing(Type);
		Thing.X = Number(TEXT("x"));
		Thing.Y = Number(TEXT("y"));
		Thing.Z = Number(TEXT("z"));
		Thing.Runner.Id = Number(TEXT("motion"));
		++All.Cases;
		bool bSame = true;
		if (ASD2Indicators::HasArrow(Thing))
		{
			const FVector At = ASD2Indicators::ArrowAt(Thing, Look);
			const FIntPoint Size = Look.ArrowSize;
			auto Rgb = [](const FColor& C) { return FString::Printf(TEXT("%02x%02x%02x"), C.R, C.G, C.B); };
			Mine.Add(FString::Printf(TEXT("triangle %g,%g %s - %g,%g %s - %g,%g %s"), At.X, At.Z + Size.Y, *Rgb(Look.ArrowTip),
				At.X - Size.X / 2, At.Z, *Rgb(Look.ArrowEdge), At.X + Size.X / 2, At.Z, *Rgb(Look.ArrowEdge)));
			bSame = Case.HasTypedField<EJson::Number>(TEXT("up")) && Number(TEXT("up")) == int32(At.Y);
		}
		All.Lines += Mine.Num();
		if (!bSame || Mine != Shapes)
		{
			All.Miss(FString::Printf(TEXT("item 0x%02X, motion 0x%X: %s, not %s"), Thing.Type, Thing.Runner.Id, *FString::Join(Mine, TEXT(" ")), *FString::Join(Shapes, TEXT(" "))));
		}
	}

	void TestPause()
	{
		const USD2PauseData* Look = USD2GameData::GetPause();
		const USD2HudData* Hud = USD2GameData::GetHud();
		USD2DataSubsystem* Data = GEngine ? GEngine->GetEngineSubsystem<USD2DataSubsystem>() : nullptr;
		Check(Look && Hud && Data && Look->Lines.Num() == 4, TEXT("pause: there are DA_SD2_Pause with SD2's four lines and DA_SD2_Hud"));
		if (!Look || !Hud || !Data)
		{
			return;
		}
		const FSD2GameOptions New;
		Check(New.bCameraAngles && !New.bPlayersIndicator && USD2GameData::Get()->Options.bCameraAngles && !USD2GameData::Get()->Options.bPlayersIndicator,
			TEXT("a new game: CAMERA ANGLE is ON, PLAYER'S INDICATOR is OFF"));
		TArray<FString> Lines;
		if (!FFileHelper::LoadFileToStringArray(Lines, *SD2RecordedFile(TEXT("work/replay/pause.txt"))))
		{
			Info(TEXT("pause: no RE/work/replay/pause.txt (RE/tools/pause_ref.py writes it)"));
			return;
		}
		const FSD2GameOptions Before = USD2GameData::GetOptions();
		FPauseStage On;
		FPauseCount Openings, Menus, Rings, Arrows;
		int32 Opened = 0;
		for (const FString& Line : Lines)
		{
			TSharedPtr<FJsonObject> Case;
			if (Line.IsEmpty() || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Line), Case) || !Case)
			{
				continue;
			}
			const FString What = Case->GetStringField(TEXT("what"));
			if (What == TEXT("opening"))
			{
				On.Set(*Case);
				On.Read({ 1, 1, 1, 1 }, FPauseStage::Numbers(*Case, TEXT("last")));
				On.Read(FPauseStage::Numbers(*Case, TEXT("there")), FPauseStage::Numbers(*Case, TEXT("held")));
				const int32 Pad = FSD2PauseMenu::WhoPauses(On.Places, On.Pads);
				++Openings.Cases;
				Opened += Pad >= 0 ? 1 : 0;
				if (Pad != Case->GetIntegerField(TEXT("owner")))
				{
					Openings.Miss(FString::Printf(TEXT("pad %d, not %d: %s"), Pad, Case->GetIntegerField(TEXT("owner")), *Line));
				}
			}
			else if (What == TEXT("menu"))
			{
				PlayPause(*Look, *Case, On, Menus);
			}
			else if (What == TEXT("ring"))
			{
				CompareRing(Hud->Indicator, *Case, Rings);
			}
			else if (What == TEXT("arrow"))
			{
				CompareArrow(Hud->Indicator, *Case, Arrows);
			}
		}
		for (const FName Switch : FSD2GameOptions::GetSwitches())
		{
			Data->SetOption(Switch, Before.GetSwitch(Switch));
		}
		Check(Openings.Cases > 0 && Openings.Wrong == 0 && Opened > 0 && Opened < Openings.Cases,
			FString::Printf(TEXT("who can pause: %d of %d cases as in SD2 (in %d somebody does) %s"), Openings.Cases - Openings.Wrong, Openings.Cases, Opened, *Openings.First));
		Check(Menus.Cases > 0 && Menus.Wrong == 0,
			FString::Printf(TEXT("%d whole pauses, %d frames: what is drawn, heard and set is SD2's (%d lines, %d of them between two of its pixels or shades), %d wrong %s"),
			Menus.Cases, Menus.Frames, Menus.Lines, Menus.Between, Menus.Wrong, *Menus.First));
		Check(Rings.Cases > 0 && Rings.Wrong == 0, FString::Printf(TEXT("the ring under a man: %d of them, %d shapes where SD2 draws them, %d wrong %s"),
			Rings.Cases, Rings.Lines, Rings.Wrong, *Rings.First));
		Check(Arrows.Cases > 0 && Arrows.Wrong == 0 && Arrows.Lines > 0, FString::Printf(TEXT("the arrow over a thing: %d things, %d arrows, %d wrong %s"),
			Arrows.Cases, Arrows.Lines, Arrows.Wrong, *Arrows.First));
	}
