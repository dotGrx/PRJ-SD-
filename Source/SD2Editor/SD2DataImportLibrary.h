// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SD2DataImportLibrary.generated.h"

class UCurveFloat;
class UDataTable;
class UStringTable;

/**
 *  Fills the data assets from the JSON the exporters write (files/ue_data, RE/tools/export_ue_data.py). Used by
 *  Scripts/sd2_import_data.py. Nothing is ever skipped in silence: a key no property has, a property no key sets and a
 *  reference to an asset that does not exist are all errors, and then the asset is left as it was.
 */
UCLASS()
class USD2DataImportLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	/** Sets every editable property of Asset from Json (one object, keys = property names; keys starting with _ are notes).
	 *  Returns "SAME" when it already had those values, "OK" when it changed, else the problems, one per line.
	 *  An object with the note "_only" (the asset's own or one inside it) has just some of the properties; the others stay as they are. */
	UFUNCTION(BlueprintCallable, Category="SD2|Import")
	static FString FillFromJson(UObject* Asset, const FString& Json);

	/** A new, empty asset of a class whose factory is out of reach for a script. */
	UFUNCTION(BlueprintCallable, Category="SD2|Import")
	static UObject* MakeAsset(UClass* Class, const FString& Path);

	/** The editable properties of an asset as such a JSON. */
	UFUNCTION(BlueprintCallable, Category="SD2|Import")
	static FString ToJson(const UObject* Asset);

	/** Puts a motion pack file (files/Motions/MOT_*.bin, SD2's own format) into a motion pack asset. Same answers. */
	UFUNCTION(BlueprintCallable, Category="SD2|Import")
	static FString FillMotionPack(UObject* Pack, const FString& File, const FString& Source);

	/** The keys of a curve: time, value, time, value... bSteps: it keeps a value until the next key, else straight lines. Same answers. */
	UFUNCTION(BlueprintCallable, Category="SD2|Import")
	static FString FillCurve(UCurveFloat* Curve, const TArray<float>& Keys, bool bSteps);

	/** The rows of a data table: "Rows" = an object with an object for every row; a row has every property of the table's struct. Same answers. */
	UFUNCTION(BlueprintCallable, Category="SD2|Import")
	static FString FillTable(UDataTable* Table, const FString& Json);

	/** The texts of a string table: "_strings" = an object with a text for every key. Same answers. */
	UFUNCTION(BlueprintCallable, Category="SD2|Import")
	static FString FillStrings(UStringTable* Table, const FString& Json);

	/** What the asset's own validation says about it: empty when it is fine, else the errors, one per line. */
	UFUNCTION(BlueprintCallable, Category="SD2|Import")
	static FString Validate(const UObject* Asset);
};
