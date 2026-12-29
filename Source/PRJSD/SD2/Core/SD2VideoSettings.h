// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "Scalability.h"
#include "SD2VideoSettings.generated.h"

/** The options of the picture, as the page VIDEO of the OPTIONS sets them: its rows name them. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2VideoOptions
{
	GENERATED_BODY()

	/** RESOLUTION: of the window or of the full screen. The game is drawn at that size (times RenderScale). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window")
	FIntPoint Size = FIntPoint::ZeroValue;

	/** Unreal's EWindowMode: 0 the full screen, 1 a window without a border as big as the screen, 2 a window. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window", meta=(ClampMin=0, ClampMax=2))
	int32 WindowMode = 1;

	/** The picture waits for the screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window")
	bool bVSync = false;

	/** Pictures a second at most, 0 = as many as the computer can draw. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Window", meta=(ClampMin=0))
	int32 FrameRateLimit = 0;

	/** The arena and the men are drawn at so much of the window's width and height; over 100 it is finer than the screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quality", meta=(ClampMin=1, ClampMax=200, Units="Percent"))
	int32 RenderScale = 100;

	/** Unreal's levels of quality: 0 low, 1 medium, 2 high, 3 epic. The lowest one of the shadows is none at all. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quality", meta=(ClampMin=0, ClampMax=3))
	int32 Shadows = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quality", meta=(ClampMin=0, ClampMax=3))
	int32 Textures = 3;

	/** Particles, reflections, light and everything that is done to the finished picture. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quality", meta=(ClampMin=0, ClampMax=3))
	int32 Effects = 3;

	/** Unreal's EAntiAliasingMethod: 0 none, 1 FXAA, 2 TAA, 4 TSR, 5 SMAA. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quality", meta=(ClampMin=0, ClampMax=5))
	int32 AntiAliasing = 4;

	/** those of them that are numbers or switches */
	static TArray<FName> GetNames();
	int32 GetNumber(FName Name) const;
	void SetNumber(FName Name, int32 Number);
	bool HasSameWindow(const FSD2VideoOptions& Other) const { return Size == Other.Size && WindowMode == Other.WindowMode; }
	FString ToString() const;
};

/**
 *  Unreal's own user settings (GameUserSettings.ini: the window, V-Sync, the frame rate, the levels of quality), and with them how edges are
 *  smoothed and how fine the picture is drawn. The engine uses them from the start of the game on: DefaultEngine.ini names this class.
 *  A run nobody plays has the game's own settings, never the player's, and saves nothing. In the editor's Play mode the window belongs to the
 *  editor; what is set there holds until Play ends.
 */
UCLASS(config=GameUserSettings, configdonotcheckdefaults)
class PRJSD_API USD2VideoSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:

	/** none: the project uses other ones */
	static USD2VideoSettings* Get();

	/** the options as they are in use right now */
	UFUNCTION(BlueprintCallable, Category="SD2|Video")
	FSD2VideoOptions GetOptions() const;
	/** uses other ones at once. Keep saves them */
	UFUNCTION(BlueprintCallable, Category="SD2|Video")
	void SetOptions(const FSD2VideoOptions& New);
	UFUNCTION(BlueprintCallable, Category="SD2|Video")
	void Keep();

	/** the game has a window of its own, not one of the editor's */
	static bool OwnsTheWindow() { return !GIsEditor; }
	/** the sizes the display offers for a window mode, the smallest first; the one it has now is among them */
	UFUNCTION(BlueprintCallable, Category="SD2|Video")
	TArray<FIntPoint> GetSizes(int32 WindowMode) const;
	/** how big the desktop is, also while the full screen has another size */
	UFUNCTION(BlueprintCallable, Category="SD2|Video")
	FIntPoint GetDesktop() const;

	/** the editor's Play mode has ended: the editor gets its own settings back */
	void EndOfPlay();

	virtual void LoadSettings(bool bForceReload = false) override;
	virtual void SaveSettings() override;
	virtual void ApplyNonResolutionSettings() override;
	virtual void SetToDefaults() override;

protected:

	/** Not chosen yet: the project's own (r.AntiAliasingMethod). */
	UPROPERTY(config)
	int32 AntiAliasing = INDEX_NONE;

	/** Not chosen yet: the project's own (r.ScreenPercentage.Default). */
	UPROPERTY(config)
	int32 RenderScale = 0;

private:

	/** what the editor had before something was set in its Play mode */
	struct FEditorsOwn
	{
		Scalability::FQualityLevels Levels;
		int32 AntiAliasing = 0;
		float ScreenPercentage = 0.0f;
		float MostFrames = 0.0f;
	};
	TOptional<FEditorsOwn> EditorsOwn;

	/** the desktop when it was last to be seen */
	mutable FIntPoint Desktop = FIntPoint::ZeroValue;

	/** the settings are a player's: they are loaded and saved */
	static bool ArePlayers();
	/** the two Unreal has no user settings for */
	void UseOwn() const;
};
