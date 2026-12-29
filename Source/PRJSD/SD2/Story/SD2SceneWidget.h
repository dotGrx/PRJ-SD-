// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SD2/Core/SD2PsxCanvas.h"
#include "SD2SceneWidget.generated.h"

class USD2StoryData;
struct FSD2SceneBox;

/** What lies over the picture of a scene: the box with its text or a question, the black bars above and below, the curtain (EXE/0011 800cc520 ..
 *  800cd96c). What the picture itself goes through, its wipes, is a material on the camera (USD2StoryData::Picture). */
UCLASS()
class PRJSD_API USD2SceneWidget : public USD2PsxCanvasWidget
{
	GENERATED_BODY()

public:

	USD2SceneWidget(const FObjectInitializer& ObjectInitializer);

	/** Box: the scene's, null = there is none any more. It has to stay as long as it is shown. Pad: the number of whoever answers (0 to 3) */
	void Show(const USD2StoryData* InLook, const FSD2SceneBox* InBox, int32 InPad);

	/** a tick of the scene has gone by */
	void GameFrame();

	/** how black everything is, 0 to 1 */
	float Curtain = 1.0f;

protected:

	virtual void BuildPrims(TArray<FSD2PsxPrim>& Out) const override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:

	void DrawText(TArray<FSD2PsxPrim>& Out, const FBox2f& Inside) const;
	void DrawBar(TArray<FSD2PsxPrim>& Out) const;
	void DrawBox(TArray<FSD2PsxPrim>& Out, const FBox2f& Inside) const;

	UPROPERTY(Transient)
	TObjectPtr<const USD2StoryData> Look;

	const FSD2SceneBox* Box = nullptr;
	int32 Pad = 0;
	/** the lines of the bar under the chosen answer: the first one jumps to it, each of the others comes after the one before */
	TArray<int32> Bar;
	FRandomStream Random;
	TArray<int32> Sparks;
};
