// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "SD2LightingSettings.generated.h"

/**
 *  Edit > Project Settings > Game > SD2 Lighting (saved in Config/DefaultGame.ini). The arena reads it every frame of the game (ASD2Venue,
 *  USD2ModelLight), so a change is seen at once, also while playing (PIE).
 */
UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="SD2 Lighting"))
class USD2LightingSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:

	USD2LightingSettings();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** what SD2 has round the ring: its back colour 768 of 2048 */
	static constexpr float OwnAmbient = 0.375f;

	/** How bright the men and the things are where no lamp reaches them, as a fraction of their picture. 0.375 is SD2's own: nothing on them goes
	 *  darker than that. Less: deeper shadows on them, 0 = black. More: flatter, 1 = the whole picture everywhere. An arena or an entrance that
	 *  has another ambient light changes by as much. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadWrite, Category="Wrestlers", meta=(ClampMin=0, ClampMax=1, UIMin=0, UIMax=1))
	float WrestlerAmbient = OwnAmbient;

	/** ...as a factor on the arena's own */
	float GetAmbientScale() const { return WrestlerAmbient / OwnAmbient; }

	static const USD2LightingSettings* Get() { return GetDefault<USD2LightingSettings>(); }
};
