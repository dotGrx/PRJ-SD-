// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// What is drawn over a match and over an entrance (included inside the SD2CombatTest commandlet's test class). Ground truth:
// RE/work/replay/hud.txt (RE/tools/hud_ref.py runs the game's own code and writes down what the GPU gets from it).

	/** what the GPU gets, a line each, from the back to the front (hud_ref.py, pause_ref.py) */
	static TArray<FString> HudLines(TArray<FSD2PsxPrim>& Prims)
	{
		auto Rgb = [](const FColor& C) { return FString::Printf(TEXT("%02x%02x%02x"), C.R, C.G, C.B); };
		USD2PsxCanvasWidget::Sort(Prims);
		TArray<FString> Out;
		for (const FSD2PsxPrim& P : Prims)
		{
			const TCHAR* Blend = P.Blend == ESD2PsxBlend::Average ? TEXT(" half") : P.Blend == ESD2PsxBlend::Opaque ? TEXT("") : TEXT(" add");
			if (P.Line.Num() > 0)
			{
				Out.Add(TEXT("line ") + FString::JoinBy(P.Line, TEXT(" - "),
					[&Rgb](const FSD2PsxPoint& L) { return FString::Printf(TEXT("%g,%g %s"), L.At.X, L.At.Y, *Rgb(L.Colour)); }) + Blend);
				continue;
			}
			if (P.bFree && !P.Texture)
			{
				TArray<FString> Corners;
				for (int32 i = 0; i < P.NumVerts; ++i)
				{
					Corners.Add(FString::Printf(TEXT("%g,%g"), P.Verts[i].X, P.Verts[i].Y) + (P.bShaded ? TEXT(" ") + Rgb(P.Shades[i]) : FString()));
				}
				Out.Add((P.NumVerts == 3 ? TEXT("triangle ") : TEXT("quad ")) + FString::Join(Corners, P.bShaded ? TEXT(" - ") : TEXT(" "))
					+ (P.bShaded ? FString() : TEXT(" ") + Rgb(P.Colour)) + Blend);
				continue;
			}
			const FString Place = FString::Printf(TEXT("%g,%g %gx%g"), P.Pos.X, P.Pos.Y, P.Size.X, P.Size.Y);
			Out.Add(P.Texture ? FString::Printf(TEXT("%s %s of %g,%g %s%s"), *P.Texture->GetName(), *Place, P.UV.X, P.UV.Y, *Rgb(P.Colour), Blend)
				: FString::Printf(TEXT("box %s %s%s"), *Place, *Rgb(P.Colour), Blend));
		}
		return Out;
	}

	static FSD2HudState HudState(const FJsonObject& Case)
	{
		FSD2HudState Now;
		const FString Rule = Case.GetStringField(TEXT("rule"));
		Now.bPlates = true;
		Now.Rules.bFallsScore = Rule == TEXT("scores");
		Now.Rules.bTitleHolder = Rule == TEXT("holder");
		Now.Rules.bSlobber = Rule == TEXT("slobber");
		Now.Rules.bOverTheTop = Rule == TEXT("rumble");
		Now.Frame = Case.GetIntegerField(TEXT("hud_frame"));
		Now.Clock = Case.GetIntegerField(TEXT("clock"));
		const TArray<TSharedPtr<FJsonValue>>& Men = Case.GetArrayField(TEXT("men")), & Falls = Case.GetArrayField(TEXT("falls"));
		const TArray<TSharedPtr<FJsonValue>>& Cursors = Case.GetArrayField(TEXT("cursors")), & Pads = Case.GetArrayField(TEXT("pads"));
		for (int32 i = 0; i < Men.Num(); ++i)
		{
			FSD2HudState::FMan& Man = Now.Men.AddDefaulted_GetRef();
			Man.Falls = int32(Falls[i]->AsNumber());
			Now.Cursors[i] = Pads[i]->AsNumber() != 0 ? int32(Cursors[i]->AsNumber()) : -1;
			if (!Men[i]->IsNull())
			{
				const FJsonObject& M = *Men[i]->AsObject();
				Man.bHere = M.GetIntegerField(TEXT("here")) != 0;
				Man.Role = M.GetIntegerField(TEXT("role"));
				Man.Name = M.GetStringField(TEXT("name"));
				Man.Meter = M.GetIntegerField(TEXT("meter"));
				Man.Specials = M.GetIntegerField(TEXT("stock"));
				Man.bHuman = M.GetIntegerField(TEXT("human")) != 0;
				Man.Pad = M.GetIntegerField(TEXT("pad"));
				Man.bComesIn = M.GetIntegerField(TEXT("enters")) != 0;
			}
		}
		return Now;
	}

	/** the plate of an entrance as the planner would fill it; a team's lines are where its own data puts them, or where the name puts them that somebody has entered */
	static FSD2EntrancePlate HudEntrancePlate(const FJsonObject& Case)
	{
		FSD2EntrancePlate Plate;
		Plate.Title = Case.GetStringField(TEXT("title"));
		Plate.First = Case.GetStringField(TEXT("first")).TrimStartAndEnd();
		Plate.SecondPrefix = Case.GetStringField(TEXT("prefix"));
		Plate.Second = Case.GetStringField(TEXT("second")).TrimStartAndEnd();
		Plate.bSmallSecond = Case.GetIntegerField(TEXT("small")) != 0;
		if (Case.GetIntegerField(TEXT("known")) != 0)
		{
			FSD2Stable Own;
			Own.SetName(Case.GetStringField(TEXT("first")) + Case.GetStringField(TEXT("second")));
			const TObjectPtr<USD2TeamData>* Known = USD2GameData::GetTeams()->Teams.FindByPredicate([&Own](const USD2TeamData* T) { return T && T->Stable.GetName() == Own.GetName(); });
			Plate.Offset = (Known ? (*Known)->Stable : Own).GetPlateOffset(USD2GameData::GetEntrances()->NamePlate.NameFont);
		}
		return Plate;
	}

	void TestHud()
	{
		TArray<FString> Lines;
		const USD2HudData* Look = USD2GameData::GetHud();
		const USD2EntranceLibrary* Entrances = USD2GameData::GetEntrances();
		Check(Look && Entrances && USD2GameData::GetTeams(), TEXT("hud: there are DA_SD2_Hud, DA_SD2_Entrances and DA_SD2_Teams"));
		if (!Look || !Entrances || !USD2GameData::GetTeams())
		{
			return;
		}
		if (!FFileHelper::LoadFileToStringArray(Lines, *SD2RecordedFile(TEXT("work/replay/hud.txt"))))
		{
			Info(TEXT("hud: no RE/work/replay/hud.txt (RE/tools/hud_ref.py writes it)"));
			return;
		}
		struct FKind { int32 Cases = 0, Right = 0; FString First; };
		TMap<FString, FKind> Kinds;
		for (const FString& Line : Lines)
		{
			TSharedPtr<FJsonObject> Case;
			if (Line.IsEmpty() || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Line), Case) || !Case)
			{
				continue;
			}
			const FString What = Case->GetStringField(TEXT("what"));
			TArray<FSD2PsxPrim> Prims;
			TArray<FString> Want, Have;
			FSD2HudPainter Painter(*Look, Prims);
			auto Number = [&Case](const TCHAR* Field) { return Case->GetIntegerField(Field); };
			Case->TryGetStringArrayField(TEXT("drawn"), Want);
			if (What == TEXT("plates"))
			{
				Painter.Match(HudState(*Case));
			}
			else if (What == TEXT("clock"))
			{
				FSD2HudState Now;
				Now.bClock = true;
				Now.Rules.Minutes = Number(TEXT("minutes"));
				Now.Rules.bContinuous = Number(TEXT("goes_on")) != 0;
				Now.ShownClock = Number(TEXT("clock"));
				Now.Entrants = Number(TEXT("men")) < 0 ? -1 : Number(TEXT("men")) + 4;        // (the first four are not counted there)
				Painter.Match(Now);
			}
			else if (What == TEXT("count"))
			{
				FSD2HudState Now;
				Now.Count = Number(TEXT("number"));
				Now.CountAge = Number(TEXT("age"));
				Now.bCountsRingOut = Number(TEXT("kind")) == 2;
				Painter.Count(Now);
			}
			else if (What == TEXT("ready"))
			{
				FSD2HudState Now;
				Now.Men.SetNum(4);
				Now.Men[Number(TEXT("slot"))].bReady = true;
				Painter.Match(Now);
			}
			else if (What == TEXT("fly by"))
			{
				Painter.FlyBy(Number(TEXT("frame")));
			}
			else if (What == TEXT("loading"))
			{
				Painter.Loading();
			}
			else if (What == TEXT("countdown"))
			{
				Painter.Countdown(Number(TEXT("seconds")));
			}
			else if (What == TEXT("result"))
			{
				Painter.Beaten(Number(TEXT("men")));
			}
			else if (What == TEXT("entrance"))
			{
				HudEntrancePlate(*Case).Draw(Entrances->NamePlate, Number(TEXT("tick")), Prims);
			}
			else if (What == TEXT("edge"))
			{
				// the lines of NOW LOADING, pixel by pixel in the GPU's colours of 5 bits; where nothing is drawn the screen was black
				Painter.Loading();
				USD2PsxCanvasWidget::Sort(Prims);
				TMap<FIntPoint, FColor> Seen;
				for (const FSD2PsxPrim& P : Prims)
				{
					for (const FSD2PsxPrim& Run : USD2PsxCanvasWidget::PixelsOf(P))
					{
						for (int32 i = 0; i < int32(Run.Size.X * Run.Size.Y); ++i)
						{
							Seen.Add(FIntPoint(int32(Run.Pos.X) + (Run.Size.X > 1.0f ? i : 0), int32(Run.Pos.Y) + (Run.Size.X > 1.0f ? 0 : i)), Run.Colour);
						}
					}
				}
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pixel : Case->GetObjectField(TEXT("pixels"))->Values)
				{
					FString X, Y;
					Pixel.Key.Split(TEXT(","), &X, &Y);
					const FColor Wanted = FColor::FromHex(Pixel.Value->AsString()), Is = Seen.FindRef(FIntPoint(FCString::Atoi(*X), FCString::Atoi(*Y)), FColor::Black);
					auto Say = [&](const FColor& C) { return FString::Printf(TEXT("%s,%s %d %d %d"), *X, *Y, C.R >> 3, C.G >> 3, C.B >> 3); };
					Want.Add(Say(Wanted));
					Have.Add(Say(Is));
				}
				Prims.Reset();
			}
			Have.Append(HudLines(Prims));
			FKind& Kind = Kinds.FindOrAdd(What);
			++Kind.Cases;
			if (Have == Want)
			{
				++Kind.Right;
			}
			else if (Kind.First.IsEmpty())
			{
				int32 At = 0;
				while (At < Have.Num() && At < Want.Num() && Have[At] == Want[At])
				{
					++At;
				}
				Kind.First = FString::Printf(TEXT("; first at line %d of %d / %d: \"%s\", not \"%s\" (%s)"), At, Have.Num(), Want.Num(),
					Have.IsValidIndex(At) ? *Have[At] : TEXT("nothing"), Want.IsValidIndex(At) ? *Want[At] : TEXT("nothing"), *Line.Left(260));
			}
		}
		Check(Kinds.Num() == 10, FString::Printf(TEXT("hud: %d kinds of recorded pictures"), Kinds.Num()));
		for (const TPair<FString, FKind>& K : Kinds)
		{
			Check(K.Value.Right == K.Value.Cases, FString::Printf(TEXT("hud, %s: %d of %d as the game's own code draws them%s"), *K.Key, K.Value.Right, K.Value.Cases,
				*K.Value.First));
		}
	}
