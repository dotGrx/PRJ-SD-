// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/ObjectKey.h"
#include "SD2ModelLight.generated.h"

class UMaterialParameterCollectionInstance;
class UPrimitiveComponent;

/** A light on the men and the things */
struct FSD2ModelLamp
{
	/** 1 = what faces it looks as its picture does */
	FLinearColor Colour = FLinearColor::Black;
	/** where it comes from (world), as long as it is strong */
	FVector To = FVector::UpVector;
};

/** A light beside them for a moment (FUN_8001D644): flames, an alarm, the pyros of an entrance. A black one counts as well: those near it
 *  do without one of their own lights. */
struct FSD2Glow
{
	/** PS1 units */
	FVector Place = FVector::ZeroVector;
	/** the game's colour bytes, 128 = 1 of FSD2ModelLamp::Colour */
	FColor Colour = FColor::Black;
};

/**
 *  The light, handed to the materials it falls on (the parameter collection that the arenas' catalog names; Scripts/sd2_light.py makes it and
 *  them).
 *
 *  SmackDown! 2 works out for every corner of a model how bright it is (GTE NCS): the ambient light, the front key, the back key and the fill
 *  from below. The nearest glow beside the model takes the place of the fill and the next one that of the back key; on a man a camera's flash
 *  takes the fill's, and the glows are gone. The materials do this sum, and of the result they take as much from Unreal's lamps as these give
 *  the surface, which is why they have to know the lamps too. So whatever nothing stands in front of looks exactly as on the PlayStation,
 *  wherever the lamps hang and however strong they are, and what does stand in the way casts a real shadow.
 *
 *  What SD2 draws as its picture is (arena, ring, some things) is done the same way, with the picture itself as the result.
 */
UCLASS()
class PRJSD_API USD2ModelLight : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** how many of them the materials know (sd2_light.py: LAMPS, GLOWS); of the glows as many as SD2 keeps */
	static constexpr int32 MaxLamps = 8;
	static constexpr int32 MaxGlows = 11;

	static USD2ModelLight* Get(const UObject* InWorld);

	/** SD2's own lights */
	void SetKeys(const FSD2ModelLamp& KeyFront, const FSD2ModelLamp& KeyBack, const FSD2ModelLamp& Fill, const FLinearColor& Ambient);

	/** a camera's flash, black = none */
	void SetFlash(const FSD2ModelLamp& Flash);

	/** one of Unreal's lamps: what it gives a white surface that faces it, black = it is off */
	void SetLamp(int32 Index, const FSD2ModelLamp& Lamp);

	/** how much thinner (cm) the men are in the shadow maps */
	void SetThinner(float Cm);

	/** what glows at the owner now, instead of what did before; an owner that goes must take its glows with it */
	void SetGlows(const UObject* Owner, const TArray<FSD2Glow>& Glows);

	/** The materials of men light every model as a man, those of all else show it as its picture is; this mesh is a thing then: it has the
	 *  light of the models, but no camera's flash is seen on it. False: as its material has it. */
	static void LightAsThing(UPrimitiveComponent& Mesh, bool bThing);

	/** Which glows are near a model is told by where its first bone is (FUN_8001D6A4). Without this, by where the mesh stands: as it is for
	 *  whatever has only one bone. Place: PS1 units */
	void SetFirstBone(UPrimitiveComponent& Mesh, const FVector& Place) const;

private:
	void Write(FName Name, const FLinearColor& Value);
	void WriteLamp(FName Name, FName To, const FSD2ModelLamp& Lamp);
	void WriteGlows();

	TWeakObjectPtr<UMaterialParameterCollectionInstance> Known;
	TArray<TPair<FObjectKey, TArray<FSD2Glow>>> Glowing;
	int32 ShownGlows = 0;
};
