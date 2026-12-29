// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SD2EffectsBuilder.generated.h"

/**
 *  Makes the Niagara systems of the particle effects from the JSON RE/tools/ue_effects.py writes (files/ue_data/effects.json): their
 *  user parameters, emitters, modules with every input, renderers. What comes out is an ordinary Niagara system: open it in the
 *  Niagara editor and go on from there. Used by Scripts/sd2_import_effects.py.
 */
UCLASS()
class USD2EffectsBuilder : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	/** One system. An existing one is emptied and filled again (whoever refers to it keeps it). "OK", else the problems, one per line. */
	UFUNCTION(BlueprintCallable, Category="SD2|Import")
	static FString Build(const FString& Json);

	/** A system's stacks with every input and its value, or a module's / dynamic input's inputs: what can be written into the JSON. */
	UFUNCTION(BlueprintCallable, Category="SD2|Import")
	static FString Describe(const FString& Path);
};
