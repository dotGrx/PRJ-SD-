// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Core/SD2FilmTexture.h"
#include "BinkMediaTexture.h"
#include "RenderingThread.h"
#include "RHICommandList.h"
#include "TextureResource.h"

void FSD2FilmTexture::Prepare(UBinkMediaTexture* Texture)
{
	if (Texture && (Texture->PixelFormat != PF_B8G8R8A8 || !Texture->SRGB || !Texture->DecodeSRGB))
	{
		Texture->PixelFormat = PF_B8G8R8A8;
		Texture->SRGB = true;
		Texture->DecodeSRGB = true;
		Texture->UpdateResource();
	}
}

void FSD2FilmTexture::Clear(UBinkMediaTexture* Texture)
{
	if (FTextureResource* Resource = Texture ? Texture->GetResource() : nullptr)
	{
		// (what the render thread is told comes in order: the resource is made before this, and deleted only after it)
		ENQUEUE_RENDER_COMMAND(SD2ClearFilm)([Resource](FRHICommandListImmediate& RHICmdList)
		{
			if (FRHITexture* Picture = Resource->TextureRHI)
			{
				RHICmdList.Transition(FRHITransitionInfo(Picture, ERHIAccess::Unknown, ERHIAccess::RTV));
				RHICmdList.BeginRenderPass(FRHIRenderPassInfo(Picture, ERenderTargetActions::Clear_Store), TEXT("SD2ClearFilm"));
				RHICmdList.EndRenderPass();
				RHICmdList.Transition(FRHITransitionInfo(Picture, ERHIAccess::RTV, ERHIAccess::SRVGraphics));
			}
		});
	}
}
