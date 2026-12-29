// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Arena/SD2Prop.h"
#include "SD2EntranceProp.generated.h"

class ASD2Wrestler;
class UStaticMesh;

/**
 *  An entrance prop (EXE/0000 FUN_800B15A8 -> FUN_800AF560, RE/entrance_findings.md 7): for a part-1 entrance id in
 *  1000..1999 or 2100..2999 the entrance program makes a one-bone model object from DENT.PAC ENT/0200 #0 (the entrance asset's Props;
 *  7 = the Undertaker's motorcycle for 0x3E8, 8 = Triple H's water bottle for 0x3E9) owned by member 0 (or 1), and it
 *  plays track `sel` of the same entrance motion: 7B pose keys (dur, x, y, z, angles) relative to its parent, `06 bb`
 *  re-parents it to the owner's bone bb (0xFF = the owner's anchor). That is what the match's things do in a man's hands,
 *  so the logic is an FSD2Prop that never collides, hits or falls.
 */
struct PRJSD_API FSD2EntranceProp : public FSD2Prop
{
	FSD2EntranceProp();

	/** owned by Owner, playing track Sel of entrance motion Id (the entrance bank must be the library's bank) */
	void Begin(FSD2Fighter& Owner, int32 Id, int32 Sel);

	virtual void GameFrame(const TArray<FSD2Fighter*>& Men) override;
};

/** The model of an entrance prop: made by the entrance show for one act, stepped after the man who has it */
UCLASS()
class PRJSD_API ASD2EntrancePropActor : public ASD2PropActor
{
	GENERATED_BODY()

public:

	ASD2EntrancePropActor();

	/** a prop that Track of the motion moves, on Owner: he has begun the motion. The light on him is on it too */
	static ASD2EntrancePropActor* Spawn(UWorld* World, const TSoftObjectPtr<UStaticMesh>& Model, ASD2Wrestler& Owner, int32 Motion, int32 Track);

	/** one entrance tick, after the owner's frame (bCut: a camera cut, shown without interpolation) */
	void EntranceStep(bool bCut);

	/** between ticks */
	void EntrancePresent(float Alpha);

protected:

	virtual TUniquePtr<FSD2Prop> MakeLogic() const override { return MakeUnique<FSD2EntranceProp>(); }
	virtual void PlaceLogic() override {}

	TWeakObjectPtr<ASD2Wrestler> OwnerActor;
	bool bSnapNext = false;
};
