// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "SD2/Match/SD2MatchFeature.h"
#include "SD2CageFeature.generated.h"

class ASD2CellActor;
class UStaticMesh;

/** A steel cage around the ring: whoever climbs out of it first wins. */
UCLASS(meta=(DisplayName="Steel Cage"))
class PRJSD_API USD2CageFeature : public USD2MatchFeature
{
	GENERATED_BODY()

public:

	/** One side of it; the four sides shake when somebody hits them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cage")
	TSoftObjectPtr<UStaticMesh> Side;

	/** What of a side stands still. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cage")
	TArray<TSoftObjectPtr<UStaticMesh>> FixedParts;

	/** Moves that go over the ropes do not work in here: everybody gets these instead. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Moves", meta=(TitleProperty="Slot"))
	TArray<FSD2MoveSwap> MoveSwaps;

	virtual void ApplyRules(FSD2MatchRules& Rules) const override;
	virtual void BuildStage(ASD2MatchGameMode& Match) override;
	virtual void WrestlerReady(ASD2MatchGameMode& Match, ASD2Wrestler& Wrestler) override;
	virtual void StageFrame(ASD2MatchGameMode& Match, const TArray<FSD2Fighter*>& Fighters) override;
	virtual void Present(ASD2MatchGameMode& Match, float Alpha) override;

	/** puts the replacement moves into a wrestler's moveset (FUN_8001611C under rule BB) */
	void SwapMoves(FSD2Fighter& Fighter) const;

protected:

	UPROPERTY(Transient)
	TObjectPtr<ASD2CellActor> Cage;
};

/** Hell in a Cell: a cage with a roof, doors that break open and a hatch a man can fall through. */
UCLASS(meta=(DisplayName="Hell In A Cell"))
class PRJSD_API USD2CellFeature : public USD2CageFeature
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cage")
	TSoftObjectPtr<UStaticMesh> Roof;

	/** The door in the middle of each side; knocked out it is a weapon like any other. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cage")
	TObjectPtr<USD2ItemData> Door;

	/** The part of the roof that gives way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cage")
	TObjectPtr<USD2ItemData> Hatch;

	virtual void ApplyRules(FSD2MatchRules& Rules) const override;
	virtual void BuildStage(ASD2MatchGameMode& Match) override;
	virtual void WrestlerReady(ASD2MatchGameMode& Match, ASD2Wrestler& Wrestler) override;
};
