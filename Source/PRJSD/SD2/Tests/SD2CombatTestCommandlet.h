// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "SD2CombatTestCommandlet.generated.h"

/**
 *  Checks the runtime motion decoder and the strike / grapple logic headless.
 *  1. FSD2MotionPose vs the Python reference decoder (RE/dumps/ref_pose.json, bit-exact)
 *  2. Unreal bone conversion vs the imported idle clip of the same frame
 *  3. scripted fights (strike, grapples, whip, block, knockdown + get-up, ground moves)
 *  usage: UnrealEditor-Cmd.exe PRJSD.uproject -run=SD2CombatTest [-ref=<ref_pose.json>]
 */
UCLASS()
class USD2CombatTestCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:

	USD2CombatTestCommandlet();

	virtual int32 Main(const FString& Params) override;
};
