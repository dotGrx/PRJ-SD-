// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2MovesetData.h"
#include "SD2MatchFeature.generated.h"

class ASD2MatchGameMode;
class ASD2Wrestler;
class USD2ItemData;
struct FSD2Fighter;
struct FSD2MatchRules;

UENUM(BlueprintType)
enum class ESD2ItemPlacement : uint8
{
	/** Anywhere around the ring; what would lie in the ring slides out over the apron. */
	Random,
	/** At one of the four spots beside the ring that Distance gives, dropped in from above. */
	BesideTheRing,
};

/**
 *  Something that makes a match special: a cage, a title over the ring, tag teams, tables. A match type (USD2MatchTypeData)
 *  lists the features it has, with their settings; any of them can be combined. The match game mode knows none of them: it
 *  makes its own copy of each and calls the functions below at the right moments. A new kind of match that needs new
 *  behaviour is a new class of this kind, and nothing else changes.
 *
 *  What the simulation has to know goes into the rules (ApplyRules): the referee, the wrestlers and the CPU players read
 *  only those.
 */
UCLASS(Abstract, BlueprintType, EditInlineNew, DefaultToInstanced, CollapseCategories)
class PRJSD_API USD2MatchFeature : public UObject
{
	GENERATED_BODY()

public:

	/** adds the rules that come with it */
	virtual void ApplyRules(FSD2MatchRules& Rules) const {}

	// ---- during a match, on the match's own copy

	/** who takes part is known: a feature can add men who only this match has (Match.Entrants) */
	virtual void CompleteLineUp(ASD2MatchGameMode& Match) {}

	/** what stands around the ring; before the arena's own props, so that its items get the first item slots */
	virtual void BuildStage(ASD2MatchGameMode& Match) {}

	/** its items: first what lies somewhere (before the arena's own things), then what lies beside the ring (after them) */
	virtual void PlaceItems(ASD2MatchGameMode& Match, ESD2ItemPlacement Which) {}

	/** a wrestler is in the match and wired up (also one who only joins later) */
	virtual void WrestlerReady(ASD2MatchGameMode& Match, ASD2Wrestler& Wrestler) {}

	/** all who start the match are there and wired up, before the arena's looks and the entrances */
	virtual void MenReady(ASD2MatchGameMode& Match) {}

	/** whether the man on a place comes out before the match; not when nobody knows yet who it will be */
	virtual bool HasEntrance(const ASD2MatchGameMode& Match, int32 Place) const { return true; }

	/** after the entrances, just before the bell */
	virtual void BeforeTheBell(ASD2MatchGameMode& Match) {}

	/** every game frame, before anybody moves */
	virtual void MatchFrame(ASD2MatchGameMode& Match) {}

	/** every game frame: what stands around the wrestlers or hangs over them moves, once they and the items have */
	virtual void StageFrame(ASD2MatchGameMode& Match, const TArray<FSD2Fighter*>& Fighters) {}

	/** every game frame while the match is on: everybody has moved and the referee has looked. SD2 has drawn the frame by now, so
	 *  what this puts on the screen is seen in the next one */
	virtual void AfterFrame(ASD2MatchGameMode& Match) {}

	/** every rendered frame, Alpha = how far between the last two game frames */
	virtual void Present(ASD2MatchGameMode& Match, float Alpha) {}

	/** the match is decided, the winner's pose comes next */
	virtual void WinnerScreen(ASD2MatchGameMode& Match) {}

	/** testing: where it stands (at the end of ASD2MatchGameMode::GetFlowState) */
	virtual FString GetDebugState() const { return FString(); }
};

// ---------------------------------------------------------------------------------------------- moves

/** A move a match takes out of everybody's moveset, and the one everybody has instead. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2MoveSwap
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Move")
	ESD2MoveSlot Slot = ESD2MoveSlot::Idle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Move")
	TObjectPtr<USD2MoveData> Move;
};

// ---------------------------------------------------------------------------------------------- items

USTRUCT(BlueprintType)
struct PRJSD_API FSD2MatchItem
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	TObjectPtr<USD2ItemData> Item;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	ESD2ItemPlacement Placement = ESD2ItemPlacement::Random;

	/** Beside the ring: how far from its centre (PS1 units), to one side or the other at random. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item", meta=(EditCondition="Placement == ESD2ItemPlacement::BesideTheRing"))
	FIntPoint Distance = FIntPoint(3500, 1000);
};

/** Items that lie around at the ring from the start. */
UCLASS(meta=(DisplayName="Items At The Ring"))
class PRJSD_API USD2ItemsFeature : public USD2MatchFeature
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Items", meta=(TitleProperty="Item"))
	TArray<FSD2MatchItem> Items;

	/** Leave them out where there is no ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Items")
	bool bOnlyWithRing = false;

	virtual void PlaceItems(ASD2MatchGameMode& Match, ESD2ItemPlacement Which) override;

	/** FUN_800172A4 without a position: x = sin(RAND() << 4), z = cos(RAND() << 4), two draws */
	static FIntPoint RandomSpot(struct FSD2Rng& Rng);
};

/** Whoever is shut into the casket loses. */
UCLASS(meta=(DisplayName="Casket"))
class PRJSD_API USD2CasketFeature : public USD2ItemsFeature
{
	GENERATED_BODY()

public:

	virtual void ApplyRules(FSD2MatchRules& Rules) const override;
};

/** Whoever says "I quit" into the microphone loses. */
UCLASS(meta=(DisplayName="I Quit"))
class PRJSD_API USD2IQuitFeature : public USD2ItemsFeature
{
	GENERATED_BODY()

public:

	virtual void ApplyRules(FSD2MatchRules& Rules) const override;
};

/** Whoever goes through a table loses. */
UCLASS(meta=(DisplayName="Tables"))
class PRJSD_API USD2TablesFeature : public USD2ItemsFeature
{
	GENERATED_BODY()

public:

	virtual void ApplyRules(FSD2MatchRules& Rules) const override;
};

/** Tables, ladders and chairs lie around, everything is allowed with them. */
UCLASS(meta=(DisplayName="Tables, Ladders And Chairs"))
class PRJSD_API USD2TlcFeature : public USD2ItemsFeature
{
	GENERATED_BODY()

public:

	virtual void ApplyRules(FSD2MatchRules& Rules) const override;
};

/** The doors to the backstage areas are open. */
UCLASS(meta=(DisplayName="Backstage"))
class PRJSD_API USD2BackstageFeature : public USD2MatchFeature
{
	GENERATED_BODY()

public:

	virtual void ApplyRules(FSD2MatchRules& Rules) const override;
};
