// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "SD2/Arena/SD2Prop.h"
#include "SD2ThrownOff.generated.h"

class USD2MoveData;

/**
 *  What a man has taken off and throws away in a move: The Rock's elbow pad (FUN_8004E1EC, the object it makes in the People's Elbow). It is
 *  none of the match's things: nobody can touch it or take it up. It goes along its own track of the move's motion, which also says from when
 *  on it is seen, and is gone when that is over, whatever has become of the move. RE/part_variants_findings.md 7.
 */
struct PRJSD_API FSD2ThrownOff : public FSD2Prop
{
	/** By has just begun the move */
	FSD2ThrownOff(const USD2MoveData& Move, const FSD2Fighter& By);

	virtual bool HasContact() const override { return false; }
	/** its first turn is in the frame after the one it is made in, like the first frame of the move */
	virtual void GameFrame(const TArray<FSD2Fighter*>& Men) override;
	virtual void LateStep() override {}

	/** its track is over */
	bool IsGone() const { return bGone; }
	bool IsSeen() const { return (Flags & SD2Flags::Solid) != 0; }

private:
	bool bGone = false;
};

/** FSD2ThrownOff in the level */
UCLASS()
class PRJSD_API ASD2ThrownOffActor : public ASD2PropActor
{
	GENERATED_BODY()

public:

	ASD2ThrownOffActor();

	/** null: the move throws nothing off */
	static ASD2ThrownOffActor* Spawn(UWorld* World, const USD2MoveData& Move, const FSD2Fighter& By);

	bool IsGone() const { return static_cast<const FSD2ThrownOff*>(Logic.Get())->IsGone(); }

protected:

	virtual TUniquePtr<FSD2Prop> MakeLogic() const override;
	virtual void PlaceLogic() override {}

private:

	/** only while it is made */
	const USD2MoveData* Move = nullptr;
	const FSD2Fighter* By = nullptr;
};
