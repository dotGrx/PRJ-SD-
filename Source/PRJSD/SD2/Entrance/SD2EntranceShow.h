// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SD2/Core/SD2SceneGate.h"
#include "SD2/Entrance/SD2EntranceLights.h"
#include "SD2/Entrance/SD2EntrancePlanner.h"
#include "SD2EntranceShow.generated.h"

class ASD2EntrancePropActor;
class ASD2MatchCamera;
class ASD2Venue;
class ASD2Wrestler;
class UAudioComponent;
class UBinkMediaPlayer;
class UBinkMediaTexture;
class UMaterialInterface;
class UPrimitiveComponent;

/** which entrance movies play: the game's own STR movies (4:3) or the remastered ones where they exist */
UENUM(BlueprintType)
enum class ESD2TitantronStyle : uint8
{
	Classic,	// the disc's movies, 320x240 4:3, as SD2 shows them
	Modern,		// the movie asset's remastered version where it has one, else the classic one
};

/** What the show plays on. */
struct FSD2EntranceStage
{
	ASD2MatchCamera* Camera = nullptr;
	ASD2Venue* Venue = nullptr;
	/** the wrestlers' own yaw correction */
	float MeshYawOffset = 90.0f;
	float MusicVolume = 1.0f;
	/** a longer frame is not made up, and no more steps than this in one */
	float LongestFrame = 0.1f;
	int32 MostSteps = 3;
	/** what was pressed since the last call on any pad that counts: Start leaves an entrance out */
	TFunction<uint16()> TakePads;
};

/**
 *  The entrances before the match (EXE/0000, RE/entrance_findings.md): one act after the other, each with its movie, its music,
 *  its wrestlers and what they bring, one step per movie frame (15 a second). As in SD2 the men of the show are made for it: the
 *  match's own wait at their places, unseen. Who comes out with whom is not decided here (FSD2EntrancePlanner).
 *  The match game mode owns it and drives it with Advance until it is over.
 */
UCLASS()
class PRJSD_API USD2EntranceShow : public UActorComponent
{
	GENERATED_BODY()

public:

	USD2EntranceShow();

	/** entrance movies: the original 4:3 STR movies or the modern (16:9) remasters where one exists */
	UPROPERTY(EditAnywhere, Category="Entrances")
	ESD2TitantronStyle TitantronStyle = ESD2TitantronStyle::Modern;

	/** a short fade from black as each entrance appears (a modern touch: SD2 cuts straight in); 0 = SD2's cut */
	UPROPERTY(EditAnywhere, Category="Entrances", meta=(ClampMin=0, ClampMax=2, Units="s"))
	float FadeInSeconds = 0.25f;

	/** false: there is nothing to show */
	bool Start(TArray<FSD2EntranceAct>&& InActs, const FSD2EntranceStage& InStage);

	/** one rendered frame. False: the last act is over, everything of the show is gone and the screen is black */
	bool Advance(float DeltaSeconds, bool bPaused);

	bool IsRunning() const { return Current != INDEX_NONE; }

	/** the act on the screen, null when the show is not running */
	const FSD2EntranceAct* GetAct() const { return Acts.IsValidIndex(Current) ? &Acts[Current] : nullptr; }
	/** the men of the act, in its order */
	const TArray<TObjectPtr<ASD2Wrestler>>& GetMen() const { return Men; }

	// ---- for the HUD
	const FSD2EntrancePlate& GetPlate() const { return Plate; }
	/** ticks since the name plate came, -1: it is not there */
	int32 GetPlateTicks() const { return PlateTicks; }
	/** black over everything, 0..1 */
	float GetFade() const { return Fade; }
	/** a grey tile over the screen this tick, 0..248; -1: none */
	int32 GetTileGrey() const { return TileGrey; }

	/** testing: "act 1 of 2 part 0 tick 57 plate 12 | team 1: ..." */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	FString GetDebugState() const;

	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:

	/** black until what comes next can really be shown */
	enum class ECurtain : uint8 { Open, WaitsForScene, WaitsForMovie };

	UPROPERTY(Transient)
	TArray<FSD2EntranceAct> Acts;
	UPROPERTY(Transient)
	TArray<TObjectPtr<ASD2Wrestler>> Men;
	UPROPERTY(Transient)
	TArray<TObjectPtr<ASD2EntrancePropActor>> Props;
	UPROPERTY(Transient)
	TObjectPtr<const USD2EntranceLibrary> Library;
	UPROPERTY(Transient)
	TObjectPtr<UBinkMediaPlayer> Player;
	UPROPERTY(Transient)
	TObjectPtr<UBinkMediaTexture> Texture;             // the player draws into it
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> Backdrop;           // shows it behind the men
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Music;
	UPROPERTY(Transient)
	TObjectPtr<ASD2MatchCamera> Camera;
	UPROPERTY(Transient)
	TObjectPtr<ASD2Venue> Venue;

	FSD2EntranceStage Stage;
	FSD2EntranceLights Lights;
	FSD2EntrancePlate Plate;
	FSD2MovieFile Movie;
	int32 PlateFrame = 0;                    // when the plate comes
	/** the bodies, props and songs of all acts, on their way in from the start */
	TSharedPtr<struct FStreamableHandle> Loading;
	/** the level, unseen while the show is on */
	TArray<TWeakObjectPtr<UPrimitiveComponent>> Hidden;

	int32 Current = INDEX_NONE;
	int32 Tick = 0;                          // of the act
	int32 PartTick = 0;
	int32 Part = 0;
	bool bMoving = false;                    // the men move (the movie can be longer)
	int32 PlateTicks = -1;
	int32 TileGrey = -1;
	float Accumulator = 0.0f;                // of the next tick
	bool bMoviePaused = false;
	bool bMovieFailed = false;

	ECurtain Curtain = ECurtain::Open;
	float CurtainTime = 0.0f;
	FSD2SceneGate Gate;
	float Fade = 0.0f;
	float FadeInLeft = 0.0f;
	float OutTime = -1.0f;                   // since the act ended, -1: it is on
	bool bSkipped = false;

	/** the next act that can be played, from Index on; false: there is none left */
	bool BeginFrom(int32 Index);
	bool BeginAct(int32 Index);
	void ShowMovieOf(const FSD2EntranceAct& Act);
	void MakeMen(const FSD2EntranceAct& Act);
	void MakeProps(const FSD2EntranceAct& Act);
	void OnTrackEvent(uint8 Op, int32 Value);
	void HideTheRest();
	void ClearAct();
	void LoadAhead();

	/** one movie frame */
	void Step();
	void StartPart(int32 Id);
	void EndAct(bool bInSkipped);
	void TickCurtain(float DeltaSeconds);
	void OpenMovie();
	void KeepMovieInTime();
	/** the picture held, then faded out; false: no act follows */
	bool TickOut(float DeltaSeconds);
	void CloseMovie();
	void PresentAll(float Alpha);
	void Finish();
};
