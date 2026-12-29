// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2VideoPage.h"
#include "Algo/AllOf.h"

/** the pictures of the menus a second */
static constexpr int32 MenuFrames = 60;

void FSD2VideoPage::Begin(const FSD2MenuArt& InArt, const FSD2VideoLook& InLook)
{
	Video = &InLook;
	Box = FSD2MenuBox();
	const USD2VideoSettings* Settings = USD2VideoSettings::Get();
	Now = Old = Settings ? Settings->GetOptions() : FSD2VideoOptions();
	NameSizes();
	Start(InArt, InLook.Look, InLook.Look.Pages[0]);
	ShowNow();
	while (Cursor < Rows.Num() - 1 && IsFixed(Cursor))
	{
		++Cursor;
	}
	Show();
}

void FSD2VideoPage::NameSizes()
{
	const USD2VideoSettings* Settings = USD2VideoSettings::Get();
	Sizes = Settings ? Settings->GetSizes(Now.WindowMode) : TArray<FIntPoint>();
	if (Sizes.IsEmpty())
	{
		Sizes.Add(Now.Size);
	}
}

void FSD2VideoPage::NameValues(FRow& Row)
{
	if (Row.Data->Rule == ESD2RulesRow::WindowSize)
	{
		Row.Names.Reset();
		for (const FIntPoint& Size : Sizes)
		{
			Row.Names.Add(FString::Format(*Video->SizeName, FStringFormatNamedArguments{ { TEXT("Width"), Size.X }, { TEXT("Height"), Size.Y } }));
		}
	}
}

FString FSD2VideoPage::GetValueName(const FRow& Row) const
{
	if (Row.Names.IsValidIndex(Row.Value))
	{
		return Row.Names[Row.Value];
	}
	// (set in the console or in the file: none of the page's values)
	return Row.Data->Rule == ESD2RulesRow::Preset ? Video->NoPreset : Row.Data->HasValues() ? FString::FromInt(Now.GetNumber(Row.Data->Option)) : FString();
}

bool FSD2VideoPage::IsFixed(int32 Row) const
{
	// in the editor's Play mode the window is the editor's
	const FSD2RulesRow& Data = *Rows[Row].Data;
	return !USD2VideoSettings::OwnsTheWindow() && (Data.Rule == ESD2RulesRow::WindowSize || Data.Option == GET_MEMBER_NAME_CHECKED(FSD2VideoOptions, WindowMode)
		|| Data.Option == GET_MEMBER_NAME_CHECKED(FSD2VideoOptions, bVSync));
}

void FSD2VideoPage::ShowNow()
{
	for (FRow& Row : Rows)
	{
		const FSD2RulesRow& Data = *Row.Data;
		if (Data.Rule == ESD2RulesRow::WindowSize)
		{
			Row.Value = Sizes.IndexOfByKey(Now.Size);
		}
		else if (Data.Rule == ESD2RulesRow::Preset)
		{
			Row.Value = Data.Values.IndexOfByPredicate([this](const FSD2RulesValue& V)
			{
				const FSD2VideoPreset* Preset = Video->Presets.FindByPredicate([&V](const FSD2VideoPreset& P) { return P.Number == V.Number; });
				return Preset && Algo::AllOf(Preset->Options, [this](const TPair<FName, int32>& Each) { return Now.GetNumber(Each.Key) == Each.Value; });
			});
		}
		else if (Data.HasValues())
		{
			const int32 Number = Now.GetNumber(Data.Option);
			Row.Value = Data.Values.IndexOfByPredicate([Number](const FSD2RulesValue& V) { return V.Number == Number; });
		}
	}
}

void FSD2VideoPage::Changed(const FRow& Row)
{
	const FSD2RulesRow& Data = *Row.Data;
	const USD2VideoSettings* Settings = USD2VideoSettings::Get();
	const FIntPoint Desktop = Settings ? Settings->GetDesktop() : Now.Size;
	if (Data.Rule == ESD2RulesRow::WindowSize)
	{
		// a window without a border is always as big as the screen: another size means the full screen
		Now.Size = Sizes.IsValidIndex(Row.Value) ? Sizes[Row.Value] : Now.Size;
		Now.WindowMode = Now.WindowMode == EWindowMode::WindowedFullscreen && Now.Size != Desktop ? EWindowMode::Fullscreen : EWindowMode::Type(Now.WindowMode);
	}
	else if (Data.Rule == ESD2RulesRow::Preset)
	{
		const int32 Number = Data.Values[Row.Value].Number;
		if (const FSD2VideoPreset* Preset = Video->Presets.FindByPredicate([Number](const FSD2VideoPreset& P) { return P.Number == Number; }))
		{
			for (const TPair<FName, int32>& Each : Preset->Options)
			{
				Now.SetNumber(Each.Key, Each.Value);
			}
		}
	}
	else
	{
		Now.SetNumber(Data.Option, Data.Values[Row.Value].Number);
	}
	if (Data.Option == GET_MEMBER_NAME_CHECKED(FSD2VideoOptions, WindowMode))
	{
		// each mode has sizes of its own: the biggest one that is not bigger than the one before
		NameSizes();
		const FIntPoint Wanted = Now.WindowMode == EWindowMode::WindowedFullscreen ? Desktop : Now.Size;
		const int32 Fits = Sizes.FindLastByPredicate([Wanted](const FIntPoint& S) { return S.X <= Wanted.X && S.Y <= Wanted.Y; });
		Now.Size = Now.WindowMode == EWindowMode::WindowedFullscreen ? Desktop : Sizes[FMath::Max(Fits, 0)];
	}
	for (FRow& Each : Rows)
	{
		NameValues(Each);
	}
	ShowNow();
}

void FSD2VideoPage::Defaults()
{
	const USD2VideoSettings* Settings = USD2VideoSettings::Get();
	for (int32 i = 0; i < Rows.Num(); ++i)
	{
		const FSD2RulesRow& Data = *Rows[i].Data;
		if (Data.Rule == ESD2RulesRow::Option && !IsFixed(i))
		{
			Now.SetNumber(Data.Option, Data.Values[Data.Default].Number);
		}
	}
	if (USD2VideoSettings::OwnsTheWindow() && Settings)
	{
		Now.Size = Settings->GetDesktop();
	}
	NameSizes();
	for (FRow& Each : Rows)
	{
		NameValues(Each);
	}
	ShowNow();
}

bool FSD2VideoPage::Save()
{
	USD2VideoSettings* Settings = USD2VideoSettings::Get();
	if (!Settings)
	{
		return true;
	}
	Old = Settings->GetOptions();
	Settings->SetOptions(Now);
	if (Now.HasSameWindow(Old))
	{
		Settings->Keep();
		return true;
	}
	bTimeIsUp = false;
	FramesLeft = Video->SecondsToAnswer * MenuFrames;
	Question = Video->AskToKeep;
	SaySeconds();
	return !Box.Open(Video->Window, Question, Sounds);
}

void FSD2VideoPage::SaySeconds()
{
	const FStringFormatNamedArguments Words = { { TEXT("Seconds"), FMath::DivideAndRoundUp(FMath::Max(FramesLeft, 0), MenuFrames) } };
	for (int32 i = 0; i < Question.Lines.Num(); ++i)
	{
		Question.Lines[i] = FString::Format(*Video->AskToKeep.Lines[i], Words);
	}
}

bool FSD2VideoPage::Tick(uint16 Held, FSD2MenuBackground& Bg, FSD2MenuCanvas& C)
{
	if (!Box.IsOpen())
	{
		return FSD2RulesScreen::Tick(Held, Bg, C);
	}
	Sounds.Reset();
	Pad.Read(Held);
	Frame(Bg, C);
	if (Box.IsWaiting() && --FramesLeft <= 0)
	{
		bTimeIsUp = true;
		Sounds.Add(ESD2MenuSound::Back);
		Box.Close();
	}
	SaySeconds();
	Box.Tick(Pad.Edge(), Sounds);
	Box.Draw(C);
	if (!Box.IsOpen())
	{
		OnAnswered(Bg);
	}
	return true;
}

void FSD2VideoPage::OnAnswered(FSD2MenuBackground& Bg)
{
	USD2VideoSettings* Settings = USD2VideoSettings::Get();
	const bool bKeep = !bTimeIsUp && Box.GetAnswer() == 0;
	if (!bKeep)
	{
		Now.Size = Old.Size;
		Now.WindowMode = Old.WindowMode;
		Settings->SetOptions(Now);
	}
	Settings->Keep();
	if (bKeep)
	{
		bSaved = true;
		Leave(Bg);
		return;
	}
	// the page stays, and says what there is now
	NameSizes();
	for (FRow& Row : Rows)
	{
		NameValues(Row);
	}
	ShowNow();
}

FString FSD2VideoPage::DebugState() const
{
	return FSD2RulesScreen::DebugState() + FString::Printf(TEXT(" video=[%s]"), *Now.ToString())
		+ (Box.IsOpen() ? FString::Printf(TEXT(" left=%d "), FramesLeft) + Box.DebugState() : FString());
}
