// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).
// The ROYAL RUMBLE (included inside the SD2CombatTest commandlet's test class): who comes when, the select screen's entry number, the
// countdown to the next man, the players' cursors. Ground truth: RE/work/replay/rumble.txt (RE/tools/rumble_ref.py: the game's own draw
// FUN_800B08B4, and recordings of the real game), the recorded display lists of the select screen. Whole recorded rumbles play in the group
// "replay".

	/** the select screen's primitives as text: the port's and those of a recorded display list. They are from the back to the front where
	 *  they cover each other; what lies side by side is in the order of the text */
	struct FSelectPicture
	{
		struct FPart
		{
			FString Text;
			FIntRect At;
		};

		FMenuPictureNames Names;

		static FPart Part(const FString& Name, int32 X, int32 Y, int32 W, int32 H, uint32 Colour, const TCHAR* Blend)
		{
			return { FString::Printf(TEXT("%s at %d,%d %dx%d %06x %s"), *Name, X, Y, W, H, Colour & 0xFFFFFF, Blend), FIntRect(X, Y, X + W, Y + H) };
		}

		static TArray<FString> InOrder(TArray<FPart> Parts)
		{
			TArray<FString> Out;
			while (Parts.Num() > 0)
			{
				// of everything that covers nothing that is still to come, the first one in the alphabet
				int32 Next = 0;
				for (int32 i = 1; i < Parts.Num(); ++i)
				{
					bool bFree = Parts[i].Text < Parts[Next].Text;
					for (int32 k = 0; k < i && bFree; ++k)
					{
						bFree = !Parts[k].At.Intersect(Parts[i].At);
					}
					Next = bFree ? i : Next;
				}
				Out.Add(Parts[Next].Text);
				Parts.RemoveAt(Next);
			}
			return Out;
		}

		static TArray<FString> Of(TArray<FSD2PsxPrim> Prims)
		{
			Algo::Reverse(Prims);                                            // (at one depth the last one is drawn first)
			Prims.StableSort([](const FSD2PsxPrim& A, const FSD2PsxPrim& B) { return A.Z > B.Z; });
			TArray<FPart> Out;
			for (const FSD2PsxPrim& P : Prims)
			{
				const FString Name = FMenuPictureNames::Of(P.Texture);
				const bool bPhoto = P.Texture && P.Size.X != P.UVSize.X;
				const int32 X = FMath::RoundToInt32(P.Pos.X), Y = FMath::RoundToInt32(P.Pos.Y), H = FMath::RoundToInt32(P.Size.Y);
				const uint32 Colour = P.Colour.R | P.Colour.G << 8 | P.Colour.B << 16;
				const TCHAR* Blend = P.Blend == ESD2PsxBlend::Average ? TEXT("half") : P.Blend == ESD2PsxBlend::Additive ? TEXT("glow") : TEXT("full");
				const int32 Most = P.Texture ? 256 : H;                      // (a PS1 sprite is 256 lines high at most)
				for (int32 At = (H - 1) / Most * Most; At >= 0; At -= Most)
				{
					Out.Add(Part(bPhoto ? FString(TEXT("photo")) : Name, X, Y + At, FMath::RoundToInt32(P.Size.X), FMath::Min(H - At, Most), Colour, Blend));
				}
			}
			return InOrder(MoveTemp(Out));
		}

		/** (scr.py: ['s', bank/type, x, y, w, h, colour, semi], ['t' = a letter, the same], ['r', x, y, w, h, colour, semi], ['p', op, [corner,
		 *  its texel, ..], colour]) */
		TArray<FString> Of(const TArray<TSharedPtr<FJsonValue>>& Recorded) const
		{
			TArray<FPart> Out;
			for (const TSharedPtr<FJsonValue>& V : Recorded)
			{
				const TArray<TSharedPtr<FJsonValue>>& P = V->AsArray();
				const FString Kind = P[0]->AsString();
				auto I = [&P](int32 n) { return int32(P[n]->AsNumber()); };
				if (Kind == TEXT("r"))
				{
					Out.Add(Part(TEXT("box"), I(1), I(2), I(3), I(4), I(5), I(6) == 0 ? TEXT("half") : I(6) == 1 ? TEXT("glow") : TEXT("full")));
				}
				else if (Kind == TEXT("p"))
				{
					const TArray<TSharedPtr<FJsonValue>>& C = P[2]->AsArray();
					const FIntPoint First(int32(C[0]->AsArray()[0]->AsNumber()), int32(C[0]->AsArray()[1]->AsNumber())), Last(int32(C[6]->AsArray()[0]->AsNumber()), int32(C[6]->AsArray()[1]->AsNumber()));
					Out.Add(Part(TEXT("photo"), First.X, First.Y, Last.X - First.X, Last.Y - First.Y, I(3), TEXT("full")));
				}
				else
				{
					const FString Name = Names.Of(P[1]->AsString());
					Out.Add(Part(Name, I(2), I(3), I(4), I(5), I(6), I(7) == 1 && Names.Glowing.Contains(Name) ? TEXT("glow") : TEXT("full")));
				}
			}
			return InOrder(MoveTemp(Out));
		}
	};

	static TArray<int32> NumbersOf(const FString& Line)
	{
		TArray<FString> Words;
		Line.RightChop(2).ParseIntoArray(Words, TEXT(" "));
		TArray<int32> Out;
		for (const FString& W : Words)
		{
			Out.Add(FCString::Atoi(*W));
		}
		return Out;
	}

	/** who comes when: the game's own draw */
	static void TestRumbleDraw(const USD2MatchTypeData& Type, const TArray<FString>& Lines)
	{
		const USD2RosterData* Roster = USD2GameData::GetRoster();
		auto NumberOf = [](const USD2WrestlerData* W) { return W ? W->Number : 255; };
		TSet<int32> May;
		int32 Num = 0, NumSame = 0;
		for (const FString& Line : Lines)
		{
			if (Line.StartsWith(TEXT("A ")))
			{
				May = TSet<int32>(NumbersOf(Line));
			}
			if (!Line.StartsWith(TEXT("R ")))
			{
				continue;
			}
			const TArray<int32> V = NumbersOf(Line);
			const int32* Slot = &V[1];
			const int32* Want = &V[13];
			FSD2Rng Rng;
			Rng.Index = uint8(V[0]);
			TArray<FSD2MatchEntrant> Places;
			for (int32 k = 0; k < 4; ++k, Slot += 3)
			{
				FSD2MatchEntrant& P = Places.AddDefaulted_GetRef();
				P.Wrestler = const_cast<USD2WrestlerData*>(Slot[0] == 255 ? nullptr : Roster->FindByNumber(Slot[0]));
				P.PadSlot = Slot[1] == 0 ? k : INDEX_NONE;
				P.EntryNumber = Slot[2];
			}
			FSD2RumbleDraw Draw;
			Draw.Draw(Type, Places, Rng, [&May](const USD2WrestlerData& W) { return May.Contains(W.Number); });
			TArray<int32> Got, Pads;
			for (const TObjectPtr<const USD2WrestlerData>& W : Draw.Order)
			{
				Got.Add(NumberOf(W));
			}
			for (int32 k = 0; k < 4; ++k)
			{
				Got.Add(Places[k].PadSlot < 0 ? 1 : 0);
				Pads.Add(Places[k].PadSlot);
			}
			SD2::HandOutPads(Pads);                                          // (the match does that when it starts)
			Got.Append(Pads);
			for (int32 k = 0; k < 4; ++k)
			{
				Got.Add(Places[k].EntryNumber);
			}
			for (int32 k = 0; k < 4; ++k)
			{
				Got.Add(NumberOf(Draw.PlayersMen[k]));
			}
			Got.Add(Rng.Index);
			const bool bSame = Got == TArray<int32>(Want, V.Num() - 13);
			++Num;
			NumSame += bSame;
			if (!bSame && Num - NumSame <= 5)
			{
				auto Text = [](const TArray<int32>& A) { return FString::JoinBy(A, TEXT(" "), [](int32 N) { return FString::FromInt(N); }); };
				Info(FString::Printf(TEXT("rumble: %s\n  drew %s"), *Line, *Text(Got)));
			}
		}
		Check(Num >= 500 && NumSame == Num, FString::Printf(TEXT("ROYAL RUMBLE: %d of %d draws are the game's own: all thirty, whose they are, the numbers, the random numbers used"), NumSame, Num));
	}

	/** the countdown to the next man, as recorded */
	static void TestRumbleCountdown(const USD2RumbleFeature& Feature, const TArray<FString>& Lines)
	{
		struct FSound { int32 Left, Before, Volume; };
		TArray<FSound> Want;
		int32 WantFrames = 0;
		for (const FString& Line : Lines)
		{
			const TArray<int32> V = Line.StartsWith(TEXT("C ")) || Line.StartsWith(TEXT("L ")) ? NumbersOf(Line) : TArray<int32>();
			if (V.Num() == 3)
			{
				Want.Add({ V[0], V[1], V[2] });
			}
			WantFrames = V.Num() == 1 ? V[0] : WantFrames;
		}
		FSD2Rumble R;
		FSD2Rng Rng;
		TArray<int32> Out = { 2, 0 };
		TArray<FString> Heard, Boxes;
		int32 FadeAt = -1, Frames = 0, NumRight = 0, LoadingFrames = 0;
		R.OnSound = [&](int32 Id, int32 Volume)
		{
			const FSound* S = Want.FindByPredicate([&R](const FSound& X) { return X.Left == R.Countdown; });
			NumRight += S && S->Volume == Volume && Id == (S->Left == 30 ? 0x65 : 0x33) && (S->Before < 0 || Rng.Index == uint8(S->Before + 1)) ? 1 : 0;
			Heard.Add(FString::Printf(TEXT("%d:%x/%d"), R.Countdown, Id, Volume));
		};
		R.OnFadeMusic = [&] { FadeAt = R.Countdown; };
		R.Begin(4, 26);
		const bool bStarted = !R.TickCountdown(Feature, Out, Rng) && R.Countdown == 329 && R.Place == 2 && Out.Num() == 1 && R.GetShownCount() < 0;
		int32 Last = -1;
		for (bool bIn = false; !bIn && Frames < 1000;)
		{
			if (const FSound* S = Want.FindByPredicate([&R](const FSound& X) { return X.Left == R.Countdown && X.Before >= 0; }))
			{
				Rng.Index = uint8(S->Before);
			}
			bIn = R.TickCountdown(Feature, Out, Rng);
			++Frames;
			if (R.GetShownCount() != Last)
			{
				Last = R.GetShownCount();
				Boxes.Add(FString::Printf(TEXT("%d from %d"), Last, Frames));
			}
			LoadingFrames += R.IsLoadingShown();
		}
		Check(bStarted && Frames == WantFrames + 1 && NumRight == Want.Num() && Heard.Num() == Want.Num() && FadeAt == 71,
			FString::Printf(TEXT("ROYAL RUMBLE: the next man is there after %d frames (the game: %d), %d of %d sounds as recorded, the music fades at %d: %s"),
				Frames, WantFrames + 1, NumRight, Want.Num(), FadeAt, *FString::Join(Heard, TEXT(" "))));
		// (counted when a frame is drawn already: the box shows it one frame later, the ten as long as the others)
		const bool bNextWaits = R.CameIn == 1 && R.Countdown == -1 && R.IsMoreToCome() && !R.TickCountdown(Feature, Out, Rng) && R.Countdown == 329 && R.Place == 0;
		Check(FString::Join(Boxes, TEXT(", ")) == TEXT("10 from 2, 9 from 32, 8 from 62, 7 from 92, 6 from 122, 5 from 152, 4 from 182, 3 from 212, 2 from 242, 1 from 272, 0 from 302")
			&& LoadingFrames == 3 && bNextWaits && R.GetShownCount() < 0,
			FString::Printf(TEXT("ROYAL RUMBLE: the box counts %s; NOW LOADING for %d frames; then whoever is out next is counted for"), *FString::Join(Boxes, TEXT(", ")), LoadingFrames));
		FSD2Rumble End;
		TArray<int32> LastOut = { 1 };
		End.Begin(4, 0);
		Check(!End.TickCountdown(Feature, LastOut, Rng) && End.Countdown < 0 && LastOut.Num() == 1 && !End.IsMoreToCome(), TEXT("ROYAL RUMBLE: when all thirty have been in nobody is counted for any more"));
	}

	/** the players' cursors, whose man is whose: recorded with one pad that takes over men, loses them, gets its own */
	static void TestRumblePads(const TArray<FString>& Lines)
	{
		USD2PadSubsystem* Players = nullptr;
		TUniquePtr<FSD2Fighter[]> Man;
		TArray<FSD2Fighter*> Men;
		TArray<int32> PadOfPlace, Now;
		FSD2MatchPads Pads;
		FSD2Rumble R;
		int32 Num = 0, NumSame = 0, NumTaken = 0, NumOwn = 0, NumNew = 0, NumRecordings = 0;
		for (const FString& Line : Lines)
		{
			if (Line == TEXT("T"))
			{
				Players = NewObject<USD2PadSubsystem>(NewObject<UGameInstance>(GEngine));
				Man = MakeUnique<FSD2Fighter[]>(4);
				Men = { &Man[0], &Man[1], &Man[2], &Man[3] };
				Pads = FSD2MatchPads();
				R = FSD2Rumble();
				R.Begin(4, 26);
				Now.Reset();
				++NumRecordings;
			}
			if (!Line.StartsWith(TEXT("P ")))
			{
				continue;
			}
			// the buttons, the cursor, then (played by somebody, pad, entry timer, character) of every place
			const TArray<int32> V = NumbersOf(Line);
			auto Of = [&V](int32 k, int32 n) { return V[2 + 4 * k + n]; };
			Players->Feed(0, uint16(V[0]));
			Pads.Poll(Players);
			if (Now.IsEmpty())
			{
				R.Cursors[0] = V[1];
				for (int32 k = 0; k < 4; ++k)
				{
					Men[k]->Index = k;
					Men[k]->bHuman = Of(k, 0) != 0;
					Men[k]->PadIndex = Of(k, 1);
					Men[k]->EntryTimer = Of(k, 2);
				}
				PadOfPlace = { Of(0, 1), Of(1, 1), Of(2, 1), Of(3, 1) };
				Now = V;
				continue;
			}
			for (int32 k = 0; k < 4; ++k)
			{
				if (Of(k, 3) == Now[5 + 4 * k])
				{
					Men[k]->EntryTimer = Of(k, 2);                               // (counted down by himself)
				}
				if (!Men[k]->bHuman)
				{
					Pads.Press(Men[k]->PadIndex, SD2Pad::Up | SD2Pad::Right);    // what the computer presses moves no cursor
				}
			}
			const int32 Before = Men[0]->bHuman + Men[1]->bHuman + Men[2]->bHuman + Men[3]->bHuman;
			R.TickPlayers(Men, Pads, PadOfPlace);
			NumTaken += Men[0]->bHuman + Men[1]->bHuman + Men[2]->bHuman + Men[3]->bHuman - Before;
			for (int32 k = 0; k < 4; ++k)
			{
				if (Of(k, 3) != Now[5 + 4 * k])
				{
					// somebody new on the place: the computer plays him with its pad, unless he is the player's own man
					++NumNew;
					Men[k]->bHuman = false;
					Men[k]->EntryTimer = Of(k, 2);
					if (Of(k, 0))
					{
						++NumOwn;
						FSD2Rumble::GiveToPlayer(Men, PadOfPlace, k, 0);
					}
				}
			}
			Now = V;
			TArray<int32> Got = { V[0], R.Cursors[0] };
			for (int32 k = 0; k < 4; ++k)
			{
				Got.Append({ Men[k]->bHuman ? 1 : 0, Men[k]->PadIndex, Men[k]->EntryTimer, Of(k, 3) });
			}
			const bool bPadsStay = PadOfPlace == TArray<int32>({ Of(0, 1), Of(1, 1), Of(2, 1), Of(3, 1) });      // for whoever comes next on the place
			++Num;
			NumSame += Got == V && bPadsStay;
			if ((Got != V || !bPadsStay) && Num - NumSame <= 5)
			{
				auto Text = [](const TArray<int32>& A) { return FString::JoinBy(A, TEXT(" "), [](int32 N) { return FString::FromInt(N); }); };
				Info(FString::Printf(TEXT("rumble: recording %d, frame %d: %s, the game %s"), NumRecordings, Num, *Text(Got), *Text(V)));
			}
		}
		Check(NumRecordings == 3 && Num > 3000 && NumSame == Num && NumTaken == 3 && NumOwn == 1 && NumNew == 4,
			FString::Printf(TEXT("ROYAL RUMBLE: the player's cursor and man as recorded in %d of %d frames (%d taken over with SELECT, %d new men, %d of them his own)"), NumSame, Num, NumTaken, NumNew, NumOwn));
	}

	/** the select screen: ENTRY NUMBER in place of START and MAX, its picture */
	static void TestRumbleSelect(const USD2MatchTypeData& Type, const USD2RumbleFeature& Feature)
	{
		FSD2MenuArt Art;
		FSD2MenuBackground Bg;
		FSD2MenuFlow Flow;
		FSelectPicture Picture;
		FString Text;
		TSharedPtr<FJsonObject> Recorded;
		if (!Art.Load())
		{
			Check(false, TEXT("the game has a front end (DA_SD2_FrontEnd)"));
			return;
		}
		if (!Picture.Names.Load(TEXT("select")) || !FFileHelper::LoadFileToString(Text, *SD2RecordedFile(TEXT("tools/rumble_capture/rec/select_screens.json")))
			|| !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Recorded))
		{
			Info(TEXT("rumble: no recorded select screens"));
			return;
		}
		Flow.Init(Art, Bg);
		Flow.ConnectedPads = 15;
		const bool bWay = Flow.GoToSelect(&Type, 0);
		const FSD2LineUp* Line = Flow.Choice.GetLine();
		Check(bWay && Line && Line->NumPads() == 1 && Type.SelectStep == ESD2SelectStep::EntryNumber && Type.Picture.IsNull(), TEXT("ROYAL RUMBLE: its first line-up is one player who gives a number"));
		USD2CharacterSelectWidget* Select = NewObject<USD2CharacterSelectWidget>(GetTransientPackage());
		Select->SetHeader(Flow.Choice.Header, Flow.Choice.Label1, Flow.Choice.Label2, Type.Picture);
		FSD2Rankings Save;
		Save.Load();
		FSD2CsRules Rules;
		Rules.Step = Type.SelectStep;
		Rules.Start = Type.StartSpecials;
		Rules.Max = Type.MaxSpecials;
		Rules.NumEntries = Feature.Entrants;
		auto Begin = [&](int32 NumPlayers)
		{
			TArray<FSD2CsPlace> Places;
			Places.SetNum(4);
			for (int32 k = 0; k < NumPlayers; ++k)
			{
				Places[k].Pad = Places[k].Team = k;
			}
			Select->Begin(Places, Rules, Save);
		};
		FSD2CharSelect& M = Select->GetMutableModel();
		auto Frames = [&](int32 Num, std::initializer_list<uint16> Held = {})
		{
			for (int32 i = 0; i < Num; ++i)
			{
				Select->GameFrame(TArray<uint16>(Held));
			}
		};
		auto Tap = [&](std::initializer_list<uint16> Held) { Frames(1, Held); Frames(8); };

		// ---- the picture
		int32 NumPictures = 0, NumRight = 0;
		auto Compare = [&](const TCHAR* Show, const TCHAR* Key)
		{
			const TArray<FString> Want = Picture.Of(Recorded->GetObjectField(Show)->GetArrayField(Key));
			// where the columns are and how bright, from the picture itself; the arrows' pulse: whichever frame fits best
			const TArray<TSharedPtr<FJsonValue>>& Column = Recorded->GetObjectField(Show)->GetArrayField(Key)[2]->AsArray();
			M.Bg.FreezeTint = int32(Column[6]->AsNumber()) & 0xFF;
			M.Bg.FreezeTop = (int32(Column[3]->AsNumber()) - 256) % 512 - 512;
			TArray<FString> Best;
			int32 Fewest = MAX_int32;
			for (int32 f = 0; f < 64 && Fewest > 0; ++f)
			{
				M.Panels[0].Frame = f;
				const TArray<FString> Got = FSelectPicture::Of(Select->GetPrims());
				int32 Wrong = 0;
				for (int32 i = 0; i < FMath::Max(Want.Num(), Got.Num()); ++i)
				{
					Wrong += !Want.IsValidIndex(i) || !Got.IsValidIndex(i) || Want[i] != Got[i];
				}
				if (Wrong < Fewest)
				{
					Fewest = Wrong;
					Best = Got;
				}
			}
			++NumPictures;
			NumRight += Fewest == 0;
			if (Fewest > 0)
			{
				Info(FString::Printf(TEXT("rumble: %s %s: %d wrong of %d (%d here)"), Show, Key, Fewest, Want.Num(), Best.Num()));
				for (const FString& W : Want)
				{
					if (!Best.Contains(W))
					{
						Info(FString::Printf(TEXT("rumble:   only the game has %d: %s"), Want.Find(W), *W));
					}
				}
				for (const FString& G : Best)
				{
					if (!Want.Contains(G))
					{
						Info(FString::Printf(TEXT("rumble:   only here is %d: %s"), Best.Find(G), *G));
					}
				}
				TArray<FString> Both = Best;
				Both.RemoveAll([&Want](const FString& G) { return !Want.Contains(G); });
				int32 At = 0;
				for (const FString& W : Want)
				{
					const int32 Here = Best.Contains(W) ? Both.Find(W) : At;
					if (Here != At)
					{
						Info(FString::Printf(TEXT("rumble:   %s is number %d, the game's %d"), *W, Here, At));
						Both.RemoveAt(Here);
						Both.Insert(W, At);
					}
					At += Best.Contains(W);
				}
			}
		};
		Begin(1);
		Frames(40);
		M.Panels[0].Index = M.IndexOfChar(48);                               // Lita is under the cursor
		Compare(TEXT("man_list"), TEXT("0"));
		Compare(TEXT("man_list"), TEXT("2"));
		M.Panels[0].Index = M.IndexOfChar(0);                                // The Rock, and the first number
		Tap({ SD2Pad::Cross });
		Compare(TEXT("entry_number"), TEXT("0"));
		Compare(TEXT("entry_number"), TEXT("2"));
		Check(NumPictures == 4 && NumRight == NumPictures, FString::Printf(TEXT("ROYAL RUMBLE: %d of %d pictures of the select screen are the real game's"), NumRight, NumPictures));

		// ---- the numbers: 1 to 30 and ??, round and round; not while Up or Down is held; back to the list and on again
		TArray<int32> Seen;
		auto Number = [&](int32 k) { return M.Panels[k].EntryNumber; };
		for (const uint16 B : { SD2Pad::Right, SD2Pad::Right, SD2Pad::Left, SD2Pad::Left, SD2Pad::Left, SD2Pad::Left, SD2Pad::Right, SD2Pad::Right })
		{
			Tap({ B });
			Seen.Add(Number(0));
		}
		Tap({ uint16(SD2Pad::Right | SD2Pad::Up) });
		Seen.Add(Number(0));
		Tap({ SD2Pad::Right });
		Tap({ SD2Pad::Triangle });
		const bool bList = M.Panels[0].State == FSD2CsPanel::List && M.Phase == FSD2CharSelect::EPhase::Main;
		Tap({ SD2Pad::Cross });
		Seen.Add(Number(0));
		const FString Ways = FString::JoinBy(Seen, TEXT(" "), [](int32 N) { return FString::FromInt(N); });
		Check(bList && M.Panels[0].State == FSD2CsPanel::Entry && Ways == TEXT("2 3 2 1 0 30 0 1 1 2"), FString::Printf(TEXT("ROYAL RUMBLE: the entry numbers go %s; Triangle goes back to the list, the number stays"), *Ways));
		Tap({ SD2Pad::Cross });
		Frames(60);
		const FSD2CsPanel& One = M.Panels[0];
		Check(One.State == FSD2CsPanel::Done && One.bStored && One.StoredStart == 0 && One.StoredMax == 2 && M.Result == FSD2CharSelect::EResult::Done && Number(1) == -1 && Number(3) == -1,
			FString::Printf(TEXT("ROYAL RUMBLE: with X he is done (%s)"), *M.DebugState()));

		// ---- four players, everybody at his own panel: two can't have the same number, but both can have ??
		Begin(4);
		Frames(40);
		const FString First = FString::Printf(TEXT("%d %d %d %d"), Number(0), Number(1), Number(2), Number(3));
		Tap({ SD2Pad::Cross, SD2Pad::Cross, SD2Pad::Cross, SD2Pad::Cross });
		Tap({ SD2Pad::Right });                                              // 1 -> 5: 2, 3 and 4 are taken
		Tap({ 0, SD2Pad::Left });                                            // 2 -> 1
		Tap({ 0, SD2Pad::Left });                                            // 1 -> ??
		Tap({ 0, 0, SD2Pad::Left });                                         // 3 -> 2
		Tap({ 0, 0, SD2Pad::Left });                                         // 2 -> 1
		Tap({ 0, 0, SD2Pad::Left });                                         // 1 -> ??
		const FString Then = FString::Printf(TEXT("%d %d %d %d"), Number(0), Number(1), Number(2), Number(3));
		Check(First == TEXT("1 2 3 4") && Then == TEXT("5 0 0 4"), FString::Printf(TEXT("ROYAL RUMBLE: four players start with %s, then %s"), *First, *Then));
		Tap({ SD2Pad::Cross, SD2Pad::Cross, SD2Pad::Cross });
		Frames(60);
		const bool bWaits = M.Result == FSD2CharSelect::EResult::None;
		Tap({ 0, 0, 0, SD2Pad::Cross });
		Frames(60);
		Check(bWaits && M.Result == FSD2CharSelect::EResult::Done, TEXT("ROYAL RUMBLE: the screen waits for all four"));
		Select->MarkAsGarbage();
	}

	static void TestRumble()
	{
		const USD2MatchTypeData* Type = USD2MatchTypeData::FindByName(TEXT("RoyalRumble"));
		const USD2RumbleFeature* Feature = Type ? Type->FindFeature<USD2RumbleFeature>() : nullptr;
		Check(Feature && Type->bPlayable && Type->GetOnlyArena() >= 0, TEXT("ROYAL RUMBLE: the match type can be played, in its own arena"));
		TArray<FString> Lines;
		if (!Feature || !FFileHelper::LoadFileToStringArray(Lines, *SD2RecordedFile(TEXT("work/replay/rumble.txt"))))
		{
			Info(TEXT("rumble: no RE/work/replay/rumble.txt (python RE/tools/rumble_ref.py)"));
			return;
		}
		TestRumbleDraw(*Type, Lines);
		TestRumbleCountdown(*Feature, Lines);
		TestRumblePads(Lines);
		TestRumbleSelect(*Type, *Feature);
	}
