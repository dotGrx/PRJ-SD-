// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2ProgramFlow.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

void FSD2ProgramFlow::Reset(const FSD2MenuArt& Art, FSD2Rng& Rng)
{
	FSD2ProgramContext& Ctx = GetContext();
	bGoesOn = false;
	Ctx.Wait = 0;
	Ctx.Art = &Art;
	Ctx.Bg = &Bg;
	Ctx.Rng = &Rng;
	Ctx.UnderlineCount = 0;
	Ctx.World.Look = &*Art;
}

void FSD2ProgramFlow::MoveStar(bool bCloses)
{
	GetContext().World.Spawn<FSD2MenuIris>()->bCloses = bCloses;
	Go(bCloses ? EPhase::Closes : EPhase::Opens);
}

int32 FSD2ProgramFlow::GetStarFrames() const
{
	return GetContext().Menus().Star.WaitFrames;
}

bool FSD2ProgramFlow::Tick(TConstArrayView<uint16> Pads, int32 Connected, FSD2MenuCanvas& C)
{
	FSD2ProgramContext& Ctx = GetContext();
	Ctx.Sounds.Reset();
	Ctx.Jingle = nullptr;
	Ctx.Connected = Connected;
	for (int32 i = 0; i < SD2::NumPads; ++i)
	{
		Ctx.Held[i] = Pads.IsValidIndex(i) ? Pads[i] : 0;
	}
	if (Ctx.Wait > 0)
	{
		--Ctx.Wait;
		return false;
	}
	Ctx.World.C = &C;
	Ctx.World.Bg = &Bg;
	switch (Phase)
	{
	case EPhase::Screen:
		return TickScreen(C);
	case EPhase::Opens:
	case EPhase::Closes:
		Ctx.Read();
		Ctx.World.Frame();
		if (++PhaseFrame >= GetStarFrames())
		{
			Phase == EPhase::Opens ? OnOpened() : OnClosed();
		}
		return true;
	default:
		return false;
	}
}

FString FSD2ProgramFlow::DescribePhase() const
{
	static const TCHAR* Names[] = { TEXT("Opens"), TEXT("Screen"), TEXT("Closes"), TEXT("Finished") };
	return FString::Printf(TEXT("phase=%s/%d wait=%d"), Names[int32(Phase)], PhaseFrame, GetContext().Wait);
}

// ================================================================================================================ the widget

void USD2ProgramWidget::GameFrame(TConstArrayView<uint16> Pads, int32 Connected)
{
	FSD2MenuCanvas C;
	if (Program->Tick(Pads, Connected, C))
	{
		Frame = MoveTemp(C);                                              // a frame without drawing keeps the picture, like the console
		++Drawn;
	}
	for (const ESD2MenuSound Sound : Program->GetContext().Sounds)
	{
		PlayMenuSound(Sound);
	}
	if (USoundBase* Jingle = Program->GetContext().Jingle)
	{
		UGameplayStatics::PlaySound2D(this, Jingle);
	}
}

void USD2ProgramWidget::EndOfFrame(uint8 Picture)
{
	GetProgram().GetContext().Rng->Index += Picture;
}

FString USD2ProgramWidget::GetDebugState() const
{
	const FSD2ProgramContext& Ctx = Program->GetContext();
	TArray<FString> Sounds;
	for (const ESD2MenuSound Sound : Ctx.Sounds)
	{
		Sounds.Add(StaticEnum<ESD2MenuSound>()->GetNameStringByValue(int64(Sound)));
	}
	if (Ctx.Jingle)
	{
		Sounds.Add(Ctx.Jingle->GetName());
	}
	return FString::Printf(TEXT("%s sounds=%s song=%s drawn=%d"), *Program->DebugState(), *FString::Join(Sounds, TEXT(",")), *GetNameSafe(GetSong()), Drawn);
}
