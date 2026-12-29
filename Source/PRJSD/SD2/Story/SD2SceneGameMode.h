// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SD2/Arena/SD2Arena.h"
#include "SD2/Arena/SD2Prop.h"
#include "SD2/Core/SD2SceneGate.h"
#include "SD2/Input/SD2Pads.h"
#include "SD2/Match/SD2CrowdSigns.h"
#include "SD2/Story/SD2ScenePlay.h"
#include "SD2SceneGameMode.generated.h"

class ASD2MatchCamera;
class ASD2Ring;
class ASD2StageObjectsActor;
class ASD2Venue;
class ASD2Wrestler;
class UAudioComponent;
class UMaterialInstanceDynamic;
class USD2ArenaData;
class USD2SceneWidget;
class USD2SeasonSubsystem;

/** Something that somebody has in a scene. The scene's play moves it (FSD2SceneProp), this shows it. */
UCLASS()
class PRJSD_API ASD2SceneThingActor : public ASD2PropActor
{
	GENERATED_BODY()

public:

	ASD2SceneThingActor();

	/** Arena: it can have a look of its own for the thing */
	static ASD2SceneThingActor* Spawn(UWorld& World, const USD2StoryData& Look, const USD2ArenaData* Arena, int32 Type);

	FSD2SceneProp* GetProp() { return static_cast<FSD2SceneProp*>(GetLogic()); }

	/** a tick of the scene is over. bCut: it is somewhere else now, and does not slide there */
	void SceneFrame(bool bCut);

protected:

	virtual TUniquePtr<FSD2Prop> MakeLogic() const override;
	virtual void PlaceLogic() override {}
	virtual void SyncModel() override;

	float Size = 1.0f;
};

/**
 *  A scene of the season's stories, in the level the matches are in: builds its stage, brings in its people and things, plays it (FSD2ScenePlay, 30
 *  ticks a second, everything in between is interpolated) with its cameras, wipes, texts, songs and voices, asks a player if there is something
 *  to ask, and goes on with the season. SD2: the program EXE/0011 (RE/event_scene_findings.md). The scene is the one the season has found
 *  (USD2SeasonSubsystem::Scene).
 */
UCLASS()
class PRJSD_API ASD2SceneGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:

	ASD2SceneGameMode();

	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Why) override;

	/** Longest real frame the clock accepts (s): a longer stall is not made up */
	UPROPERTY(EditAnywhere, Category="SD2|Timing", meta=(ClampMin=0.01))
	float MaxFrameSeconds = 0.1f;

	/** The scene holds still while the window is not looked at */
	UPROPERTY(EditAnywhere, Category="SD2|Timing")
	bool bPauseWhenUnfocused = true;

	/** Black for no longer than this while the stage loads */
	UPROPERTY(EditAnywhere, Category="SD2|Timing", meta=(ClampMin=0))
	float LongestCurtain = 6.0f;

	/** The glTF import faces the wrestlers along local +Y; turn them to the game's facing 0 (PS1 -Z) */
	UPROPERTY(EditAnywhere, Category="SD2")
	float MeshYawOffset = 90.0f;

	/** testing: where the scene is; the ticks only come from DebugStep while it is held */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	FString GetDebugState() const;
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugHold(bool bHold) { bHeld = bHold; }
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugStep(int32 Ticks, int32 Pressed);

private:

	void BuildStage();
	void MakePeople();
	void MakeThings();
	void MakeView();
	/** a tick. false: the scene is over */
	bool Step(uint16 Pressed);
	void Hear();
	void PlaySong(USoundBase* Song, float Volume);
	UFUNCTION()
	void OnSongEnds();
	/** what the wipes do to the picture and to the light */
	void ShowWipes();
	void Present(float Alpha);
	void Finish();
	/** the pad that answers: whose man is asked; nobody's: the first one */
	int32 PadThatAnswers() const;

	UPROPERTY(Transient)
	TObjectPtr<USD2SeasonSubsystem> Season;

	UPROPERTY(Transient)
	TObjectPtr<const USD2StoryData> Look;

	UPROPERTY(Transient)
	TObjectPtr<const USD2ArenaData> ArenaData;

	UPROPERTY(Transient)
	TObjectPtr<ASD2Ring> Ring;

	UPROPERTY(Transient)
	TObjectPtr<ASD2Venue> Venue;

	/** what the arena places itself */
	UPROPERTY(Transient)
	TArray<TObjectPtr<ASD2PropActor>> StageThings;

	UPROPERTY(Transient)
	TObjectPtr<ASD2StageObjectsActor> StageObjects;

	/** by the places of the scene's people, and of its items; null = nobody, nothing */
	UPROPERTY(Transient)
	TArray<TObjectPtr<ASD2Wrestler>> People;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ASD2SceneThingActor>> Things;

	UPROPERTY(Transient)
	TObjectPtr<ASD2MatchCamera> SceneCamera;

	UPROPERTY(Transient)
	TObjectPtr<USD2SceneWidget> Screen;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Picture;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Music;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Voice;

	UPROPERTY(Transient)
	FSD2CrowdSigns CrowdSigns;

	/** the sounds are louder from the first song on */
	bool bSongHasBegun = false;

	FSD2Arena Arena;
	FSD2SceneCast Cast;
	TUniquePtr<FSD2ScenePlay> Play;
	FSD2MatchPads Pads;
	int32 Pad = 0;

	FSD2SceneGate Gate;
	float CurtainTime = 0.0f;
	float Accumulator = 0.0f;
	bool bCurtain = true;
	bool bOver = false;
	bool bLeft = false;
	bool bHeld = false;
};
