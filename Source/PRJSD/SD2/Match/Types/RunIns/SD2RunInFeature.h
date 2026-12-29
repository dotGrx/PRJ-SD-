// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "SD2/Match/SD2Arrival.h"
#include "SD2/Match/SD2MatchFeature.h"
#include "SD2RunInFeature.generated.h"

struct FSD2MatchEntrant;
struct FSD2Teams;
class USD2RosterData;
class USD2WrestlerData;

/** What speaks for somebody as a helper. Whoever ends up with nothing or less stays away. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2HelperWeights
{
	GENERATED_BODY()

	/** They are in the same team. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weights")
	int32 Team = 30;

	/** He is a friend of the wrestler, or the wrestler is everybody's friend. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weights")
	int32 Friend = 40;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weights")
	int32 Enemy = -40;

	/** He is the wrestler's manager. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weights")
	int32 Manager = 10;

	/** He likes to run in, whoever it is for. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weights")
	int32 Keen = 60;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weights")
	int32 Reluctant = -60;
};

/** A friend of each of the two wrestlers may run in while the match is on (INTERFERENCE on the RULES screen). */
UCLASS(meta=(DisplayName="Friends Run In"))
class PRJSD_API USD2RunInFeature : public USD2MatchFeature
{
	GENERATED_BODY()

public:

	/** Game frames (30 a second) until the first one comes... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="When", meta=(ClampMin=0))
	int32 FirstAfter = 3600;

	/** ...and how much later the second one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="When", meta=(ClampMin=0))
	int32 SecondAfter = 1800;

	/** Both times move by this times a random number from -128 to 127. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="When", meta=(ClampMin=0))
	int32 Spread = 7;

	/** The first game frames of a match do not count, and not the first ones after it has gone on somewhere else. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="When", meta=(ClampMin=0))
	int32 NotCounted = 9;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Arrival", meta=(ShowOnlyInnerProperties))
	FSD2Arrival Arrival;

	/** SmackDown! specials a helper comes with and can store. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Helpers", meta=(ClampMin=0, ClampMax=5))
	int32 StartSpecials = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Helpers", meta=(ClampMin=0, ClampMax=5))
	int32 MaxSpecials = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Helpers")
	FSD2HelperWeights Weights;

	/** SmackDown! 2 has INTERFERENCE on the RULES screen of this match too, but nobody comes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Helpers", AdvancedDisplay)
	bool bNobodyInTheOriginal = false;

	/** Up to this many who would help all have the same chance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Helpers", meta=(ClampMin=1))
	int32 SameChanceUpTo = 7;

	/** With more of them somebody of the whole roster is drawn, and his weight is his chance in percent. After so many tries nobody comes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Helpers", meta=(ClampMin=1))
	int32 MostTries = 300;

	virtual void CompleteLineUp(ASD2MatchGameMode& Match) override;
	virtual void WrestlerReady(ASD2MatchGameMode& Match, ASD2Wrestler& Wrestler) override;
	virtual void BeforeTheBell(ASD2MatchGameMode& Match) override;
	virtual void MatchFrame(ASD2MatchGameMode& Match) override;

	/** what speaks for Helper when For needs somebody (0 = he does not come) */
	int32 WeightOf(const USD2WrestlerData& Helper, const USD2WrestlerData& For, const USD2RosterData& Roster, const FSD2Teams& Teams) const;
	/** who comes for a wrestler, null = nobody. Rand(n): a random number from 0 to n - 1; Busy: nobody of these, they are in the match already */
	const USD2WrestlerData* DrawHelper(const USD2WrestlerData& For, const USD2RosterData& Roster, const FSD2Teams& Teams, TFunctionRef<int32(int32)> Rand,
		TConstArrayView<const USD2WrestlerData*> Busy = {}) const;
	/** anybody comes in this match at all */
	bool DoesAnybodyCome() const;

	/** the helpers' places in the line-up, behind the two wrestlers' */
	void Invite(TArray<FSD2MatchEntrant>& Men, const USD2RosterData& Roster, const FSD2Teams& Teams, TFunctionRef<int32(int32)> Rand) const;
	/** the same with somebody else's choice: who comes for the first one, for the second one (the SEASON asks its stories' people) */
	void Invite(TArray<FSD2MatchEntrant>& Men, TFunctionRef<const USD2WrestlerData*(int32)> HelperOf) const;

	/** he is not there until his time has come */
	static void Hide(FSD2Fighter& Man);
	/** when each of those who come later comes (FSD2Fighter::ArrivesIn), in the order of their places */
	void DrawTimes(const TArray<FSD2Fighter*>& Men, struct FSD2Rng& Rng) const;
	/** a game frame of the match; From: where they come in, null = nobody can come where the match is now */
	void Tick(const TArray<FSD2Fighter*>& Men, const FSD2AisleEnd* From) const;
	/** the same where the match has gone backstage: through a door of that area */
	void TickBackstage(const TArray<FSD2Fighter*>& Men, const class USD2ArenaData& Arena, const TArray<struct FSD2ExitTrigger>& Doors) const;
};
