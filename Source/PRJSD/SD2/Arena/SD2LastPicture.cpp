// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Arena/SD2LastPicture.h"
#include "Engine/TextureRenderTarget2D.h"
#include "PostProcess/PostProcessMaterialInputs.h"
#include "RenderGraphUtils.h"
#include "ScreenPass.h"
#include "TextureResource.h"

UTextureRenderTarget2D* FSD2LastPicture::MakePicture(UObject* Owner, const FIntPoint& Size, bool bAlsoSmaller)
{
	UTextureRenderTarget2D* Picture = NewObject<UTextureRenderTarget2D>(Owner);
	Picture->ClearColor = FLinearColor::Black;
	Picture->bAutoGenerateMips = bAlsoSmaller;
	Picture->InitCustomFormat(Size.X, Size.Y, PF_B8G8R8A8, true);          // ("linear": what is in it is not changed when it is read)
	return Picture;
}

void FSD2LastPicture::CopyInto(UTextureRenderTarget2D* Picture)
{
	const FTextureRenderTargetResource* Now = Picture ? Picture->GameThread_GetRenderTargetResource() : nullptr;
	ENQUEUE_RENDER_COMMAND(SD2LastPictureInto)([This = StaticCastSharedRef<FSD2LastPicture>(AsShared()), Now](FRHICommandListImmediate&)
	{
		This->Into = Now;
	});
}

void FSD2LastPicture::Copy(UTextureRenderTarget2D& From, UTextureRenderTarget2D& To)
{
	const FTextureRenderTargetResource* A = From.GameThread_GetRenderTargetResource();
	const FTextureRenderTargetResource* B = To.GameThread_GetRenderTargetResource();
	if (!A || !B)
	{
		return;
	}
	ENQUEUE_RENDER_COMMAND(SD2LastPictureCopy)([A, B](FRHICommandListImmediate& RHICmdList)
	{
		FRDGBuilder GraphBuilder(RHICmdList, RDG_EVENT_NAME("SD2LastPicture"));
		AddCopyTexturePass(GraphBuilder, RegisterExternalTexture(GraphBuilder, A->GetRenderTargetTexture(), TEXT("SD2LastPicture")),
			RegisterExternalTexture(GraphBuilder, B->GetRenderTargetTexture(), TEXT("SD2LivePicture")), FRHICopyTextureInfo());
		GraphBuilder.Execute();
	});
}

void FSD2LastPicture::SubscribeToPostProcessingPass(EPostProcessingPass Pass, const FSceneView& View, FPostProcessingPassDelegateArray& InOutPassCallbacks, bool bIsPassEnabled)
{
	// after the tone mapper: from there on these are the colours one sees
	if (Pass != EPostProcessingPass::Tonemap || !Into || View.bIsSceneCapture)
	{
		return;
	}
	InOutPassCallbacks.Add(FPostProcessingPassDelegate::CreateLambda([To = Into](FRDGBuilder& GraphBuilder, const FSceneView& Seen, const FPostProcessMaterialInputs& Inputs)
	{
		const FScreenPassTexture Whole = FScreenPassTexture::CopyFromSlice(GraphBuilder, Inputs.GetInput(EPostProcessMaterialInput::SceneColor));
		const FIntPoint Size = To->GetSizeXY();
		if (Whole.IsValid() && To->GetRenderTargetTexture() && Size.X > 0 && Size.Y > 0)
		{
			// a wide view loses its sides, a narrow one its top and bottom
			const FIntPoint All = Whole.ViewRect.Size();
			const FIntPoint Part(FMath::Min(All.X, All.Y * Size.X / Size.Y), FMath::Min(All.Y, All.X * Size.Y / Size.X));
			AddDrawTexturePass(GraphBuilder, FScreenPassViewInfo(Seen), Whole.Texture, RegisterExternalTexture(GraphBuilder, To->GetRenderTargetTexture(), TEXT("SD2LastPicture")),
				Whole.ViewRect.Min + (All - Part) / 2, Part, FIntPoint::ZeroValue, Size, TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI());
		}
		return Inputs.ReturnUntouchedSceneColorForPostProcessing(GraphBuilder);
	}));
}
