// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/FrontEnd/SD2MovieWidget.h"
#include "SD2/Core/SD2FilmTexture.h"
#include "SD2/Data/SD2FrontEndData.h"
#include "BinkMediaPlayer.h"
#include "BinkMediaTexture.h"
#include "Blueprint/WidgetTree.h"
#include "Components/AudioComponent.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "Sound/SoundBase.h"

void USD2MovieWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!WidgetTree || WidgetTree->RootWidget)
	{
		return;
	}
	UBorder* Black = WidgetTree->ConstructWidget<UBorder>();
	Black->SetBrushColor(FLinearColor::Black);
	Black->SetPadding(FMargin(0.0f));
	UScaleBox* Fit = WidgetTree->ConstructWidget<UScaleBox>();
	Fit->SetStretch(EStretch::ScaleToFit);
	Frame = WidgetTree->ConstructWidget<USizeBox>();
	Picture = WidgetTree->ConstructWidget<UImage>();
	Frame->AddChild(Picture);
	Fit->AddChild(Frame);
	UBorderSlot* Place = CastChecked<UBorderSlot>(Black->AddChild(Fit));
	Place->SetHorizontalAlignment(HAlign_Fill);
	Place->SetVerticalAlignment(VAlign_Fill);
	WidgetTree->RootWidget = Black;
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

USD2MovieWidget* USD2MovieWidget::ShowCredits(APlayerController* Owner, const FSD2OptionsLook& Look)
{
	USD2MovieWidget* Film = CreateWidget<USD2MovieWidget>(Owner, StaticClass());
	if (Film)
	{
		Film->AddToViewport(MAX_int8);                                     // over every other screen
		Film->Play(Look.Credits, Look.MoviePlayer.LoadSynchronous(), Look.MovieTexture.LoadSynchronous());
	}
	return Film;
}

void USD2MovieWidget::Close()
{
	Stop();
	RemoveFromParent();
}

bool USD2MovieWidget::Play(const FSD2MovieFile& Movie, UBinkMediaPlayer* InPlayer, UBinkMediaTexture* InTexture)
{
	Stop();
	Player = InPlayer;
	Texture = InTexture;
	Film = Movie;
	if (!Player || !Texture || !Movie.IsSet())
	{
		return false;
	}
	Texture->SetMediaPlayer(Player);
	FSD2FilmTexture::Prepare(Texture);
	FSD2FilmTexture::Clear(Texture);
	Player->Looping = false;
	Player->StartImmediately = true;
	// (an absolute path, as a relative one begins in Content)
	const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Movies") / Movie.File);
	if (!Player->OpenUrl(Path))
	{
		UE_LOG(LogTemp, Warning, TEXT("SD2: the film %s did not open"), *Path);
		return false;
	}
	FSlateBrush Brush;
	Brush.SetResourceObject(Texture);
	Brush.ImageSize = FVector2D(FMath::Max(Movie.Aspect, 0.1f) * 1080.0f, 1080.0f);
	Picture->SetBrush(Brush);
	Picture->SetVisibility(ESlateVisibility::Hidden);
	Frame->SetWidthOverride(Brush.ImageSize.X);
	Frame->SetHeightOverride(Brush.ImageSize.Y);
	bPlaying = true;
	bBegun = false;
	Waited = 0.0f;
	Clock = 0.0;
	return true;
}

void USD2MovieWidget::Stop()
{
	if (Sound)
	{
		Sound->Stop();
		Sound = nullptr;
	}
	if (bPlaying)
	{
		Player->CloseUrl();
		FSD2FilmTexture::Clear(Texture);
		Picture->SetVisibility(ESlateVisibility::Hidden);
	}
	bPlaying = false;
}

void USD2MovieWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bPlaying)
	{
		return;
	}
	// Bink's frame number moves on once a frame is on the texture: at 2 the first one is there
	const double Step = 1.0 / FMath::Max(Player->GetFrameRate(), 1.0f), Played = Player->GetTime().GetTotalSeconds();
	if (!bBegun)
	{
		constexpr float LongestWait = 2.0f;
		Waited += InDeltaTime;
		const bool bThere = Player->IsInitialized() && Played >= 1.5 * Step;
		if (!bThere && Waited < LongestWait)
		{
			return;
		}
		bBegun = true;
		Clock = bThere ? Played - Step : 0.0;
		Began = FPlatformTime::Seconds() - Clock;
		Picture->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (USoundBase* Song = Film.Music.LoadSynchronous())
		{
			Sound = UGameplayStatics::SpawnSound2D(this, Song, 1.0f, 1.0f, float(Clock));
		}
		UE_LOG(LogTemp, Display, TEXT("SD2: the film %s begins after %.2f s, with %s"), *Film.File, Waited, *Film.Music.GetAssetName());
		return;
	}
	Clock = FPlatformTime::Seconds() - Began;                                // (Slate's own time leaves out what it takes for a standstill)
	if (!Player->IsPlaying() && !Player->IsGotoing())
	{
		UE_LOG(LogTemp, Display, TEXT("SD2: the film %s is over after %.2f s"), *Film.File, Clock);
		Stop();
		return;
	}
	// its sound goes on through a hitch, the pictures have to catch up
	if (!Player->IsGotoing() && FMath::Abs(Played - Step - Clock) > 0.15)
	{
		Player->Seek(FTimespan::FromSeconds(Clock));
	}
}

void USD2MovieWidget::NativeDestruct()
{
	Stop();
	Super::NativeDestruct();
}

FString USD2MovieWidget::GetDebugState() const
{
	return FString::Printf(TEXT("film %s %s at %.2f s, picture %.2f s"), *Film.File, !bPlaying ? TEXT("is over") : bBegun ? TEXT("plays") : TEXT("opens"), Clock,
		Player ? Player->GetTime().GetTotalSeconds() : 0.0);
}
