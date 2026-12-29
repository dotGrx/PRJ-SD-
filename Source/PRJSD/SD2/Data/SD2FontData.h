// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Data/SD2DataAsset.h"
#include "SD2FontData.generated.h"

class UTexture2D;

/** Where a letter is in the picture of its font, in pixels. */
USTRUCT(BlueprintType)
struct PRJSD_API FSD2FontLetter
{
	GENERATED_BODY()

	/** A character, or a word that is one picture. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Letter")
	FString Letter;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Letter")
	FIntPoint Corner = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Letter")
	FIntPoint Size = FIntPoint(8, 8);

	/** How far it is from its left edge to the next letter's. 0: its width and the gap of the font. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Letter", meta=(ClampMin=0))
	int32 Advance = 0;
};

/** A font whose letters are cut out of one picture, each as wide as it needs to be (FN_*). */
UCLASS(BlueprintType)
class PRJSD_API USD2FontData : public USD2DataAsset
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Font")
	TObjectPtr<UTexture2D> Picture;

	/** The space of a letter: a line is as high. On the menus a text is not there before the first of these is on the screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Font")
	FIntPoint Cell = FIntPoint(8, 8);

	/** Pixels between two letters. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Font")
	int32 Gap = 1;

	/** Stands for every character that the font does not have. Empty: nothing does. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Font")
	FString Unknown = TEXT("@");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Font", meta=(TitleProperty="Letter"))
	TArray<FSD2FontLetter> Letters;

	/** the letter a text has at At, or the longest word the font has there; At goes on behind it. Null: nothing stands for it */
	const FSD2FontLetter* Next(const FString& Text, int32& At) const;
	/** how far it is from this letter to the next */
	int32 StepOf(const FSD2FontLetter& L) const { return L.Advance > 0 ? L.Advance : L.Size.X + Gap; }
	/** how wide a line is, the gap after its last letter included */
	int32 WidthOf(const FString& Text) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

private:

	/** the places of the letters in the list by their first character, the longest first; made anew when an asset was edited */
	mutable TMap<TCHAR, TArray<int32>> ByFirst;
	mutable uint32 ByFirstRevision = 0;

	const FSD2FontLetter* Longest(const TCHAR* Text) const;
};
