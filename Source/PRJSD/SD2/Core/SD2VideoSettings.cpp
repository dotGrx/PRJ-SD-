// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Core/SD2VideoSettings.h"
#include "SD2/Core/SD2NamedNumbers.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "SystemSettings.h"
#include "UnrealEngine.h"

static IConsoleVariable& Variable(const TCHAR* Name)
{
	IConsoleVariable* Found = IConsoleManager::Get().FindConsoleVariable(Name);
	checkf(Found, TEXT("Unreal has no %s any more"), Name);
	return *Found;
}

static IConsoleVariable& SmoothedEdges() { return Variable(TEXT("r.AntiAliasingMethod")); }
static IConsoleVariable& Percentage() { return Variable(TEXT("r.ScreenPercentage")); }

// ================================================================================================================ the options

TArray<FName> FSD2VideoOptions::GetNames()
{
	return FSD2NamedNumbers::GetNames(StaticStruct());
}

int32 FSD2VideoOptions::GetNumber(FName Name) const
{
	return FSD2NamedNumbers::Get(StaticStruct(), this, Name);
}

void FSD2VideoOptions::SetNumber(FName Name, int32 Number)
{
	FSD2NamedNumbers::Set(StaticStruct(), this, Name, Number);
}

FString FSD2VideoOptions::ToString() const
{
	return FString::Printf(TEXT("%dx%d"), Size.X, Size.Y)
		+ FString::JoinBy(GetNames(), TEXT(""), [this](FName Name) { return FString::Printf(TEXT(" %s=%d"), *Name.ToString(), GetNumber(Name)); });
}

// ================================================================================================================ using them

USD2VideoSettings* USD2VideoSettings::Get()
{
	return GEngine ? Cast<USD2VideoSettings>(GEngine->GetGameUserSettings()) : nullptr;
}

bool USD2VideoSettings::ArePlayers()
{
	return !FApp::IsUnattended() && !IsRunningCommandlet() && !GIsEditor;
}

FSD2VideoOptions USD2VideoSettings::GetOptions() const
{
	// (what is in use, not what the file says: the command line, Alt+Enter and the window's border change it too)
	FSD2VideoOptions Now;
	const Scalability::FQualityLevels Levels = Scalability::GetQualityLevels();
	Now.Shadows = Levels.ShadowQuality;
	Now.Textures = Levels.TextureQuality;
	Now.Effects = Levels.EffectsQuality;
	Now.AntiAliasing = SmoothedEdges().GetInt();
	const float Scale = Percentage().GetFloat();
	Now.RenderScale = FMath::RoundToInt(Scale > 0.0f ? Scale : Variable(TEXT("r.ScreenPercentage.Default")).GetFloat());
	Now.FrameRateLimit = GEngine ? FMath::RoundToInt(GEngine->GetMaxFPS()) : 0;
	Now.bVSync = Variable(TEXT("r.VSync")).GetInt() != 0;
	if (!OwnsTheWindow())
	{
		Now.WindowMode = EWindowMode::Windowed;
		Now.Size = GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport ? GEngine->GameViewport->Viewport->GetSizeXY() : FIntPoint::ZeroValue;
		return Now;
	}
	Now.WindowMode = GSystemResolution.WindowMode;
	Now.Size = Now.WindowMode == EWindowMode::WindowedFullscreen ? GetDesktop() : FIntPoint(GSystemResolution.ResX, GSystemResolution.ResY);
	return Now;
}

void USD2VideoSettings::SetOptions(const FSD2VideoOptions& New)
{
	const FSD2VideoOptions Old = GetOptions();
	UE_LOG(LogTemp, Display, TEXT("SD2 video: %s -> %s"), *Old.ToString(), *New.ToString());
	Scalability::FQualityLevels Levels = Scalability::GetQualityLevels();
	if (GIsEditor && !EditorsOwn)
	{
		EditorsOwn = { Levels, Old.AntiAliasing, Percentage().GetFloat(), GEngine->GetMaxFPS() };
	}
	Levels.ShadowQuality = New.Shadows;
	Levels.TextureQuality = New.Textures;
	Levels.EffectsQuality = Levels.PostProcessQuality = Levels.GlobalIlluminationQuality = Levels.ReflectionQuality = Levels.ShadingQuality = New.Effects;
	ScalabilityQuality = Levels;
	AntiAliasing = New.AntiAliasing;
	RenderScale = New.RenderScale;
	SetFrameRateLimit(New.FrameRateLimit);
	Scalability::SetQualityLevels(Levels);
	if (!OwnsTheWindow())
	{
		GEngine->SetMaxFPS(New.FrameRateLimit);
		UseOwn();
		return;
	}
	SetVSyncEnabled(New.bVSync);
	ApplyNonResolutionSettings();
	if (!New.HasSameWindow(Old))
	{
		SetFullscreenMode(EWindowMode::ConvertIntToWindowMode(New.WindowMode));
		SetScreenResolution(New.Size);
		ApplyResolutionSettings(false);
	}
}

void USD2VideoSettings::UseOwn() const
{
	if (AntiAliasing != INDEX_NONE)
	{
		SmoothedEdges().Set(AntiAliasing, ECVF_SetByGameSetting);
	}
	if (RenderScale > 0)
	{
		// (Unreal's own user setting for it ends at 100 %)
		Percentage().Set(float(RenderScale), ECVF_SetByGameSetting);
	}
}

void USD2VideoSettings::ApplyNonResolutionSettings()
{
	Super::ApplyNonResolutionSettings();
	UseOwn();
}

void USD2VideoSettings::SetToDefaults()
{
	Super::SetToDefaults();
	AntiAliasing = INDEX_NONE;
	RenderScale = 0;
}

void USD2VideoSettings::EndOfPlay()
{
	if (EditorsOwn)
	{
		Scalability::SetQualityLevels(EditorsOwn->Levels);
		SmoothedEdges().Set(EditorsOwn->AntiAliasing, ECVF_SetByGameSetting);
		Percentage().Set(EditorsOwn->ScreenPercentage, ECVF_SetByGameSetting);
		GEngine->SetMaxFPS(EditorsOwn->MostFrames);
		EditorsOwn.Reset();
	}
}

// ================================================================================================================ the display

FIntPoint USD2VideoSettings::GetDesktop() const
{
	if (GSystemResolution.WindowMode != EWindowMode::Fullscreen || !OwnsTheWindow())
	{
		Desktop = GetDesktopResolution();
	}
	else if (Desktop == FIntPoint::ZeroValue)
	{
		// (the full screen has its own size from the start: what the display was built for)
		FDisplayMetrics Display;
		if (FSlateApplication::IsInitialized())
		{
			FSlateApplication::Get().GetCachedDisplayMetrics(Display);
		}
		else
		{
			FDisplayMetrics::RebuildDisplayMetrics(Display);
		}
		const FMonitorInfo* First = Display.MonitorInfo.FindByPredicate([](const FMonitorInfo& M) { return M.bIsPrimary; });
		Desktop = First && First->NativeWidth > 0 ? FIntPoint(First->NativeWidth, First->NativeHeight) : GetDesktopResolution();
	}
	return Desktop;
}

TArray<FIntPoint> USD2VideoSettings::GetSizes(int32 WindowMode) const
{
	TArray<FIntPoint> Sizes;
	UKismetSystemLibrary::GetSupportedFullscreenResolutions(Sizes);
	const FIntPoint Whole = GetDesktop();
	if (WindowMode == EWindowMode::Windowed)
	{
		// (a window as big as the desktop would hang over its edge)
		Sizes.RemoveAll([Whole](const FIntPoint& S) { return S.X >= Whole.X || S.Y >= Whole.Y; });
		if (Sizes.IsEmpty())
		{
			UKismetSystemLibrary::GetConvenientWindowedResolutions(Sizes);
		}
	}
	else
	{
		Sizes.Add(Whole);
	}
	const FSD2VideoOptions Now = GetOptions();
	if ((Now.WindowMode == EWindowMode::Windowed) == (WindowMode == EWindowMode::Windowed))
	{
		Sizes.Add(Now.Size);
	}
	Sizes.RemoveAll([](const FIntPoint& S) { return S.X <= 0 || S.Y <= 0; });
	Sizes.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });
	for (int32 i = Sizes.Num() - 1; i > 0; --i)
	{
		if (Sizes[i] == Sizes[i - 1])
		{
			Sizes.RemoveAt(i);
		}
	}
	return Sizes;
}

// ================================================================================================================ the file

void USD2VideoSettings::Keep()
{
	ConfirmVideoMode();
	SaveSettings();
}

void USD2VideoSettings::SaveSettings()
{
	if (ArePlayers())
	{
		Super::SaveSettings();
	}
}

void USD2VideoSettings::LoadSettings(bool bForceReload)
{
	if (ArePlayers())
	{
		Super::LoadSettings(bForceReload);
		return;
	}
	// a run nobody plays looks the same on every computer, and the engine writes nothing into the player's file either (it does when a window
	// is moved or closed)
	if (FConfigBranch* Branch = GConfig ? GConfig->FindBranch(TEXT("GameUserSettings"), GGameUserSettingsIni) : nullptr)
	{
		Branch->InMemoryFile.NoSave = true;
	}
	SetToDefaults();
	UpdateVersion();
	Scalability::SetQualityLevels(ScalabilityQuality);
}
