// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Core/SD2PsxCanvas.h"
#include "SD2SavingSign.generated.h"

class USD2SaveSubsystem;

/** The sign in the corner of the screen while the game saves, or a word when that has failed (FSD2SavingData). It is there for a moment at least, so
 *  that it can be read, and goes by itself. */
UCLASS()
class PRJSD_API USD2SavingSign : public USD2PsxCanvasWidget
{
	GENERATED_BODY()

public:

	USD2SavingSign(const FObjectInitializer& ObjectInitializer);

	/** something is being saved from now on */
	void Begin(const USD2SaveSubsystem& InSaves);

protected:

	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void BuildPrims(TArray<FSD2PsxPrim>& Out) const override;

private:

	TWeakObjectPtr<const USD2SaveSubsystem> Saves;
	/** real seconds: the match can stand still meanwhile */
	double Since = 0.0;
	double FailedSince = 0.0;
};
