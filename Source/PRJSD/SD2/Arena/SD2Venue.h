// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SD2Venue.generated.h"

class UStaticMeshComponent;
class UDirectionalLightComponent;
class UPostProcessComponent;
class UTextureRenderTarget2D;
class UMaterialInstanceDynamic;
class UNiagaraComponent;
class FSD2LastPicture;
struct FSD2ArenaLight;
struct FSD2RingSim;
class USD2ArenaData;

/**
 *  The arena around the ring (any ring stage, built from its USD2ArenaData, RE/arena_findings.md): the venue, the crowd cards and their signs
 *  (three groups cycling three poses on the game's frame counter), the titantron (the last picture of the match,
 *  flickering between 0.625 and 0.75 brightness), the placed props, the light on men, things and floor with its flicker
 *  (USD2ModelLight), and the crowd's camera flashes. The venue is drawn unlit like the game (its lighting is painted in).
 */
UCLASS()
class ASD2Venue : public AActor
{
	GENERATED_BODY()

public:

	ASD2Venue();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Why) override;

	/** builds an arena. Home: the one the match or the show belongs to, by its place in the list; bUnlocked: what is locked at first is open;
	 *  bBroken: its weak wall is; Ring: what the ring in it does, null = there is none */
	static ASD2Venue* Build(UWorld& World, const USD2ArenaData* Arena, int32 Home, bool bUnlocked, bool bBarricadeStraight, bool bBroken, FSD2RingSim* Ring);

	/** One 30 Hz game frame (FUN_80035808 stage draw: crowd counter, light flicker, flashes, titantron) */
	void GameFrame(const class USD2PsxCanvasWidget* Hud = nullptr);

	/** The picture of the match that the big screen at the stage and the TV sets show, with the HUD on it (SD2 shows them its previous frame);
	 *  null: there is no screen in this arena */
	UTextureRenderTarget2D* GetLivePicture() const { return LivePicture; }

	/** that of the arena that is there now */
	static UTextureRenderTarget2D* FindLivePicture(const UWorld* World);

	/** What a screen looks like that shows this picture ("Brightness" is for its flicker). bBig: a big screen, else a TV set */
	static UMaterialInstanceDynamic* MakeScreen(UObject* Owner, UTextureRenderTarget2D* Picture, bool bBig);

	/** Shared match state the flashes come from (motion events 0x64..0x67) */
	FSD2RingSim* Ring = nullptr;

	/** The stage to build (the game mode sets it before the venue finishes spawning); null = the catalog's stage 0 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="SD2")
	TObjectPtr<const USD2ArenaData> ArenaData;

	/** Same frame as the ring mesh: the imported meshes face local +Y */
	UPROPERTY(EditAnywhere, Category="SD2")
	float MeshYawOffset = 90.0f;

	/** The game's per-frame light flicker (cos / sin of four counters) */
	UPROPERTY(EditAnywhere, Category="SD2|Lighting")
	bool bFlicker = true;

	/** the flicker stands at this value (0x8008BED8), for a picture that is to be compared; bHold false: it goes on by itself */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugHoldFlicker(int32 Value, bool bHold = true) { HeldFlicker = bHold ? TOptional<int32>(Value) : TOptional<int32>(); }

	/** which of the arena's Variants are up: what is locked at first is unlocked (DAT_80093886 & 1), and the arena the match belongs to
	 *  (DAT_80080E47); set before the venue finishes spawning (the game mode's BuildStageLook) */
	UPROPERTY(EditAnywhere, Category="SD2")
	bool bUnlocked = false;

	UPROPERTY(EditAnywhere, Category="SD2")
	TSoftObjectPtr<USD2ArenaData> HomeArena;

	/** EMD 0x50 record 1 (the stage's bit of DAT_80080E4C: the wall broken through, FUN_80033510) */
	UPROPERTY(EditAnywhere, Category="SD2")
	bool bBreakableBroken = false;

	/** a tag match: the barricade on the camera's side without the announcers' place; set before the venue finishes spawning */
	UPROPERTY(EditAnywhere, Category="SD2")
	bool bBarricadeStraight = false;

	/** shows EMD 0x50 record 1 (broken) or 0 (FUN_80033510 sets the record byte when the wall is broken) */
	void SetBreakableBroken(bool bBroken);

	/** What the people for one of the match's four places hold up, in each of the crowd's groups: three signs side by side (FUN_8003AA94).
	 *  Null = nothing */
	void SetSigns(int32 Place, UTexture2D* Picture);

protected:

	UPROPERTY(VisibleAnywhere, Category="SD2")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category="SD2")
	TObjectPtr<UStaticMeshComponent> Venue;

	/** the floor, ramp, stage and barricades: the shadows of men and things fall on them */
	UPROPERTY(VisibleAnywhere, Category="SD2")
	TObjectPtr<UStaticMeshComponent> VenueFloor;

	/** the barricade on the camera's side */
	UPROPERTY(VisibleAnywhere, Category="SD2")
	TObjectPtr<UStaticMeshComponent> Barricade;

	/** the PS1 semi-transparent records (STP texels blend, the rest opaque): record 5, the crown behind the stage,
	 *  and record 23, the truss light flares. Translucent, sorted to the PS1 draw order: titantron video, then the
	 *  crown (fixed-order record drawn after the video), then the flares (depth-sorted, later), then the flashes */
	UPROPERTY(VisibleAnywhere, Category="SD2")
	TObjectPtr<UStaticMeshComponent> VenueCrown;

	UPROPERTY(VisibleAnywhere, Category="SD2")
	TObjectPtr<UStaticMeshComponent> VenueFlares;

	/** every semi-transparent part of the stage in order (VenueCrown, VenueFlares, then more; the data's SemiParts) */
	UPROPERTY(VisibleAnywhere, Category="SD2")
	TArray<TObjectPtr<UStaticMeshComponent>> SemiParts;

	/** EMD 0x6E poses (stage 1), one shown at a time like a crowd group */
	UPROPERTY(VisibleAnywhere, Category="SD2")
	TArray<TObjectPtr<UStaticMeshComponent>> AnimatedPoses;

	/** crowd group g pose p at [g * 3 + p] (groups 0x64 / 0x65 / 0x66) */
	UPROPERTY(VisibleAnywhere, Category="SD2")
	TArray<TObjectPtr<UStaticMeshComponent>> Crowd;

	/** sign set e (0x96 + e) height h at [e * 3 + h]; set e follows crowd group e / 4, wrestler slot e % 4 */
	UPROPERTY(VisibleAnywhere, Category="SD2")
	TArray<TObjectPtr<UStaticMeshComponent>> Signs;
	bool bSigns[4] = {};

	UPROPERTY(VisibleAnywhere, Category="SD2")
	TObjectPtr<UStaticMeshComponent> Titantron;

	/** EMD 0x50 records 0 / 1 (stages 7 / 13) */
	UPROPERTY(VisibleAnywhere, Category="SD2")
	TArray<TObjectPtr<UStaticMeshComponent>> Breakable;

	/** stage 0x12's 16 TV screens (FUN_80035808) with their timers (0x80085FEE + 0x20 i) */
	UPROPERTY(VisibleAnywhere, Category="SD2")
	TArray<TObjectPtr<UStaticMeshComponent>> TVs;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> TVMaterials;
	TArray<int32> TVTimer;
	void UpdateTVs();
	/** swaps the pictures of the Variants that are up into the components' materials */
	void ApplyVariants();

	/** one per entry of Lights() */
	UPROPERTY(VisibleAnywhere, Category="SD2|Lighting")
	TArray<TObjectPtr<UDirectionalLightComponent>> RigLights;

	UPROPERTY(VisibleAnywhere, Category="SD2|Lighting")
	TObjectPtr<UPostProcessComponent> PostProcess;

	UPROPERTY(VisibleAnywhere, Category="SD2")
	TObjectPtr<UNiagaraComponent> FlashStars;

	/** what the screens show: SeenLast with the HUD on it, made once in each frame of the game */
	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> LivePicture;

	/** the last view that was drawn, and what brings it there */
	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> SeenLast;
	TSharedPtr<FSD2LastPicture, ESPMode::ThreadSafe> LastPicture;

	/** the HUD once more, for the live picture, and what draws it there */
	UPROPERTY(Transient)
	TObjectPtr<class USD2PsxCanvasCopy> HudInPicture;
	class FWidgetRenderer* HudPainter = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> TitantronMaterial;

	FVector PsxToLocal(const FVector& P) const;
	/** the arena's own lights or the catalog's */
	const TArray<FSD2ArenaLight>& Lights() const;
	/** makes and turns RigLights */
	void HangLights();
	/** the light set of the arena, Delta added to its colours (the flicker) */
	void ApplyLights(int32 Delta);
	/** a light set in these colours, as SD2 has it for the models and as the lamps that cast the shadows */
	void ShineAs(const FLinearColor& Front, const FLinearColor& Back, const FLinearColor& Fill, const FLinearColor& Ambient);
	/** gives a lamp its share of its part of the light set, in this colour */
	void Shine(int32 Light, const FLinearColor& Colour);

public:
	/** the entrance's lighting (from the arena's directions): the colour of both keys, ambient, the flash, what glows;
	 *  EndEntranceLights puts the arena's back */
	void ApplyEntranceLights(const struct FSD2EntranceLights& L);
	void EndEntranceLights();
	/** the ambient light on men and things is this one (GTE back colour, 0 to 1 = its byte); none: the arena's */
	TOptional<FLinearColor> OtherAmbient;

protected:
	void ShowCrowd();
	void UpdateFlashes();

	TOptional<int32> HeldFlicker;
	void UpdateLivePicture(const USD2PsxCanvasWidget* Hud);
	int32 Rand();

	int32 Counter = 0;                       // 0x8008BED4
	int32 Waver[4] = { 0, 0, 0, 0 };                        // 0x8008BF6C..78
	FRandomStream Random;
};
