// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "SD2/Data/SD2MatchEndData.h"
#include "SD2/Match/SD2Arrival.h"
#include "SD2/Match/SD2MatchFeature.h"
#include "SD2/Match/Types/Rumble/SD2Rumble.h"
#include "SD2RumbleFeature.generated.h"

class UDataTable;

/** Royal rumble: whoever goes over the top rope is out and the next man comes in, the last one in the ring wins. */
UCLASS(meta=(DisplayName="Royal Rumble"))
class PRJSD_API USD2RumbleFeature : public USD2MatchFeature
{
	GENERATED_BODY()

public:

	/** How many men take part, those who start in the ring included. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rumble", meta=(ClampMin=2, ClampMax=99))
	int32 Entrants = 30;

	/** The chances the computer plays everybody with, whoever he is; none = each man his own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rumble", meta=(RequiredAssetDataTags="RowStructure=/Script/PRJSD.SD2AiChance"))
	TObjectPtr<UDataTable> CpuProfile;

	/** How the next man comes into the match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Next Man")
	FSD2Arrival Arrival;

	/** The countdown to him starts with this number, there is one every second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Next Man", meta=(ClampMin=0, ClampMax=99))
	int32 CountsFrom = 10;

	/** The sound that comes with every number, and how loud it is at least. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Next Man")
	FSD2SoundCue CountSound;

	/** Up to how much louder it is by chance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Next Man", meta=(ClampMin=0, ClampMax=127))
	int32 CountVolumeByChance = 32;

	/** How loud it is with the last number. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Next Man", meta=(ClampMin=0, ClampMax=127))
	int32 LastCountVolume = 127;

	/** What else is heard. Here the frame is how many are left until he comes in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Next Man", meta=(TitleProperty="Frame"))
	TArray<FSD2TimedSound> Sounds;

	/** The music fades out when so many game frames (30 a second) are left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Next Man", meta=(ClampMin=0))
	int32 MusicFadesAt = 71;

	/** In SD2 the match's track starts anew so many game frames after that, until the man's own music comes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Next Man", meta=(ClampMin=0))
	int32 MusicStaysOff = 25;

	/** NOW LOADING is on the screen for the last game frames before he comes in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Next Man", meta=(ClampMin=0))
	int32 LoadingFrames = 3;

	virtual void ApplyRules(FSD2MatchRules& Rules) const override;
	virtual void CompleteLineUp(ASD2MatchGameMode& Match) override;
	virtual void WrestlerReady(ASD2MatchGameMode& Match, ASD2Wrestler& Wrestler) override;
	virtual void MenReady(ASD2MatchGameMode& Match) override;
	virtual void AfterFrame(ASD2MatchGameMode& Match) override;
	virtual FString GetDebugState() const override;

	/** what the match does to a wrestler */
	void SetUp(FSD2Fighter& F) const;

	/** the running match, for the HUD */
	const FSD2Rumble& GetRumble() const { return Rumble; }

private:

	/** who takes part in this match */
	UPROPERTY(Transient)
	FSD2RumbleDraw Draw;

	FSD2Rumble Rumble;

	/** the man with a place in the order of coming in (0 = the first), null if there are not that many */
	const USD2WrestlerData* GetEntrant(int32 n) const { return Draw.Order.IsValidIndex(n) ? Draw.Order[n].Get() : nullptr; }
	void SendIn(ASD2MatchGameMode& Match, const TArray<FSD2Fighter*>& Men);
	/** nobody can win as long as somebody comes, and the next man is loaded while the others wrestle */
	void ExpectNext(ASD2MatchGameMode& Match);
};
