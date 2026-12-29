// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Save/SD2SavingSign.h"
#include "SD2/Data/SD2FontData.h"
#include "SD2/Data/SD2GameData.h"
#include "SD2/Save/SD2SaveSubsystem.h"
#include "Engine/Texture2D.h"

USD2SavingSign::USD2SavingSign(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	bOverTheGame = true;
}

void USD2SavingSign::Begin(const USD2SaveSubsystem& InSaves)
{
	Saves = &InSaves;
	Since = FPlatformTime::Seconds();
	FailedSince = 0.0;
}

void USD2SavingSign::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const USD2GameData* Game = USD2GameData::Get();
	const double Now = FPlatformTime::Seconds();
	if (!Game || !Saves.IsValid())
	{
		RemoveFromParent();
		return;
	}
	if (Saves->HasFailed() && FailedSince == 0.0)
	{
		FailedSince = Now;
	}
	const FSD2SavingData& Look = Game->Saving;
	if (!Saves->IsWriting() && (FailedSince > 0.0 ? Now - FailedSince > Look.FailedSeconds : Now - Since > Look.LeastSeconds))
	{
		RemoveFromParent();
	}
}

void USD2SavingSign::BuildPrims(TArray<FSD2PsxPrim>& Out) const
{
	const USD2GameData* Game = USD2GameData::Get();
	if (!Game || !Game->Saving.Text.Font)
	{
		return;
	}
	const FSD2SavingData& Look = Game->Saving;
	const FSD2MenuTextLook& Text = Look.Text;
	const bool bFailed = FailedSince > 0.0;
	const FString& Says = bFailed ? Look.Failed : Look.Saves;
	const int32 Left = Text.Place.X - Text.Font->WidthOf(Says);
	AddText(Out, Text.Font, Says, Left, Text.Place.Y, bFailed ? Look.FailedColour : Text.Colour, ESD2PsxBlend::Opaque, Text.Depth, 1.0f);
	if (Look.Ball && !bFailed)
	{
		// it glows up and down beside the word
		const float Beat = 0.5f + 0.5f * FMath::Cos(2.0f * UE_PI * float(FPlatformTime::Seconds() - Since) / Look.BeatSeconds);
		const uint8 Grey = uint8(FMath::Lerp(float(Look.DarkestBall), 128.0f, Beat));
		if (FSD2PsxPrim* Ball = AddSprite(Out, Look.Ball, Left + Look.BallPlace.X, Text.Place.Y + Look.BallPlace.Y, 0, 0, Look.Ball->GetSizeX(), Look.Ball->GetSizeY(),
			FColor(Grey, Grey, Grey), ESD2PsxBlend::Opaque, Text.Depth))
		{
			Ball->Anchor = 1.0f;
		}
	}
}
