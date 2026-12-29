// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SD2DataAsset.generated.h"

/**
 *  Base of every SmackDown 2 data asset. The simulation keeps some of the data in lookup tables; the revision tells it
 *  that an asset was edited since, so a change in the editor is in the next match without a restart.
 */
UCLASS(Abstract, BlueprintType)
class PRJSD_API USD2DataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:

	/** counts every edit of any SD2 data asset */
	static uint32 GetRevision() { return Revision; }
	static void Touch() { ++Revision; }

#if WITH_EDITOR
	/** every list of numbers in Data, also in the structs in it, has as many as in Like: the code knows them by their place */
	static bool HasListsLike(const UStruct* Struct, const void* Data, const void* Like, class FDataValidationContext& Context);
	/** every asset it names is there, but for the properties that say they MayBeEmpty (what loads later only has to be named) */
	bool HasAllAssets(class FDataValidationContext& Context) const;

	virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override
	{
		Super::PostEditChangeProperty(Event);
		Touch();
	}
	virtual void PostEditUndo() override
	{
		Super::PostEditUndo();
		Touch();
	}
#endif

private:

	static uint32 Revision;
};
