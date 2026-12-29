// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#pragma once

#include "CoreMinimal.h"
#include "SceneViewExtension.h"

class FTextureRenderTargetResource;
class UTextureRenderTarget2D;

/**
 *  Copies every finished view of the match into a picture, in the colours one sees (the HUD is not on it yet). The screens of an arena show it in the
 *  next frame, as SD2's show its other frame buffer (FUN_80035808, FUN_8002334C). It is as sharp as the window, and the arena is not drawn a second time.
 */
class FSD2LastPicture : public FWorldSceneViewExtension
{
public:

	FSD2LastPicture(const FAutoRegister& AutoRegister, UWorld* InWorld) : FWorldSceneViewExtension(AutoRegister, InWorld) {}

	/** An empty picture for the colours one sees. bAlsoSmaller: for a screen that is far away it is kept in smaller sizes, too
	 *  (UpdateResourceImmediate(false) makes them) */
	static UTextureRenderTarget2D* MakePicture(UObject* Owner, const FIntPoint& Size, bool bAlsoSmaller);

	/** From now on the view goes there: the middle of it, in the shape of that picture; null = nowhere */
	void CopyInto(UTextureRenderTarget2D* Picture);

	/** one picture into another one of the same size */
	static void Copy(UTextureRenderTarget2D& From, UTextureRenderTarget2D& To);

	virtual void SubscribeToPostProcessingPass(EPostProcessingPass Pass, const FSceneView& View, FPostProcessingPassDelegateArray& InOutPassCallbacks, bool bIsPassEnabled) override;

private:

	/** the render thread's */
	const FTextureRenderTargetResource* Into = nullptr;
};
