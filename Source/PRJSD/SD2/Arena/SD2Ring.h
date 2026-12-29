// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SD2/Arena/SD2RingSim.h"
#include "SD2Ring.generated.h"

class UStaticMeshComponent;
class UProceduralMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;

/**
 *  The SmackDown! 2 ring: mat + apron skirt + posts (exported from RING / STG data), 12 turnbuckle pads
 *  and 12 ropes driven by FSD2RingSim. The ring sim steps with the match at 30 Hz; ropes, pads and the
 *  mat bounce are blended between game frames for smooth high frame rates. Ropes are drawn as the game's
 *  tubes through its rope points.
 *
 *  Mat, apron, posts and ropes look as their pictures do, like in the game (USD2ModelLight). The shadows on them are Unreal's: the
 *  arena's lamps (USD2ArenaCatalog::Lights) throw them, and everything casts its own.
 */
UCLASS()
class ASD2Ring : public AActor
{
	GENERATED_BODY()

public:

	ASD2Ring();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

	/** One game frame of the ring (after the wrestlers have pushed it this frame) */
	void GameFrame();

	/** Blend ropes / pads / mat between the last two game frames (Alpha 0..1) */
	void Present(float Alpha);

	FSD2RingSim Sim;

	/** from a rope's middle to its edges, in PS1 units */
	UPROPERTY(EditAnywhere, Category="SD2")
	float RopeRadius = 20.0f;

	/** corners of a rope's cross-section: 4 is the game's own diamond, more make it rounder (even, so that one lies at the bottom) */
	UPROPERTY(EditAnywhere, Category="SD2", meta=(ClampMin=4, ClampMax=24))
	int32 RopeSides = 4;

	/** Same as the wrestlers: turns the imported (PS1 -> mesh) frame into the world frame */
	UPROPERTY(EditAnywhere, Category="SD2")
	float MeshYawOffset = 90.0f;

	/** The arena's and the MATS option's look (RE/arena_findings.md section 10): the stage's rope texture (ROPE/000<stage>),
	 *  the mat and apron skirt of the chosen ring skin (RING/00nn); null keeps the imported default. Call after BeginPlay. */
	void ApplyLook(class UTexture2D* RopeTexture, class UTexture2D* MatTexture, class UTexture2D* SkirtTexture);

	/** it is this arena's ring (none: the default one) with a mat of the arenas' list; in an arena without one it is not there */
	void BelongTo(const class USD2ArenaData* Arena, int32 Mat);

	/** the stage has a ring (stages 0..2) or not (the backstage areas: hidden, unlit, the sim kept) */
	void SetPresent(bool bPresent);
	bool IsPresent() const { return bRingPresent; }

	/** Testing: view the match from a fixed camera (world pose, horizontal FOV) instead of the match camera, e.g. a
	 *  recomp capture's camera for side-by-side shots; Fov <= 0 gives the view back */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugViewFrom(FVector Location, FRotator Rotation, float Fov);

	/** Testing: start the crowd's camera flashes (motion events 0x64 + Level) */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugCameraFlash(int32 Level) { Sim.CameraFlash(Level); }

	/** Testing: the mat bounce this game frame (PS1 units down, FSD2RingSim::MatOffset) */
	UFUNCTION(BlueprintPure, Category="SD2|Debug")
	int32 GetMatOffset() const { return Sim.MatOffset; }

	/** Testing: the apron skirt vertex colour this game frame (0x80 = texture x 1; side 0..3, column 0..16, row 0..4) */
	UFUNCTION(BlueprintPure, Category="SD2|Debug")
	int32 GetSkirtColour(int32 Side, int32 Column, int32 Row) const
	{
		int32 DZ, DY, Colour;
		Sim.SkirtVertex(Side & 3, Column, Row, DZ, DY, Colour);
		return Colour;
	}

	/** Testing: a mat impact of this power (motion events 0x60..0x63, FUN_800396B8) */
	UFUNCTION(BlueprintCallable, Category="SD2|Debug")
	void DebugMatImpact(int32 Power) { Sim.MatImpact(FMath::Clamp(Power, 0, 3)); }

protected:
	bool bRingPresent = true;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> Root;

	/** the ring posts (the exported STG EMD 0xC8 meshes) */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> RingMesh;

	/** the apron skirt: code geometry like the game's (FUN_800397B8 / FUN_8003A478): 4 sides of 17 x 5 vertices that flap
	 *  and ripple after mat impacts (FSD2RingSim skirt state), per-vertex colours = the game's gouraud shading; drawn with
	 *  M_SD2_Skirt (texture x vertex colour like the PS1's texture modulation, and shadows fall on it) */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UProceduralMeshComponent> Skirt;

	/** the mat */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> MatMesh;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UProceduralMeshComponent> Ropes;

	UPROPERTY(Transient)
	TObjectPtr<class UCameraComponent> DebugCamera;

	UPROPERTY(Transient)
	TObjectPtr<AActor> DebugPreviousViewTarget;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TArray<TObjectPtr<UStaticMeshComponent>> Turnbuckles;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MatMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SkirtMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> RopeMaterial;

	/** game-frame snapshots: rope points (a, b) per rope vertex, pad offsets, mat offset */
	struct FSnapshot
	{
		FIntPoint Rope[FSD2RingSim::NumSides * FSD2RingSim::NumRopes][FSD2RingSim::NumSegments + 1];
		int32 Pad[FSD2RingSim::NumSides * FSD2RingSim::NumRopes];
		int32 Mat = 0;
		/** skirt vertex offsets (toward the centre / down, PS1 units) and colours (0x80 = texture x 1) per column and row;
		 *  colours per side (the flash brightens one side) */
		int16 SkirtDZ[FSD2RingSim::SkirtColumns][FSD2RingSim::SkirtRows];
		int16 SkirtDY[FSD2RingSim::SkirtColumns][FSD2RingSim::SkirtRows];
		uint8 SkirtColour[FSD2RingSim::NumSides][FSD2RingSim::SkirtColumns][FSD2RingSim::SkirtRows];
	};
	FSnapshot Previous;
	FSnapshot Current;

	void Capture(FSnapshot& Out) const;
	/** rope tubes through the interpolated rope points */
	void BuildRopes(const FSnapshot& A, const FSnapshot& B, float Alpha, bool bCreate);
	/** the skirt's vertices between two game frames (positions and colours blended: smooth at any frame rate) */
	void BuildSkirt(const FSnapshot& A, const FSnapshot& B, float Alpha, bool bCreate);
	TArray<FVector> BuiltSkirt;
	TArray<FColor> BuiltSkirtColours;
	FVector PsxToLocal(const FVector& P) const;
	bool bRopesBuilt = false;
	/** last built rope centre lines: unchanged ropes are not re-sent to the renderer */
	TArray<FVector> BuiltCentres;
	float BuiltRadius = 0.0f;
};
