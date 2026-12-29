// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "SD2/Core/SD2SceneGate.h"
#include "ContentStreaming.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "MaterialShared.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#include "TextureCompiler.h"
#endif

void FSD2SceneGate::Frame()
{
	SmoothFrames = FApp::GetDeltaTime() < 0.05 ? SmoothFrames + 1 : 0;
}

bool FSD2SceneGate::IsOpen() const
{
	// (the renderer sees a change a frame later)
	if (GFrameCounter < Changed + 3 || SmoothFrames < 8)
	{
		return false;
	}
#if WITH_EDITOR
	if ((GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) || FTextureCompilingManager::Get().GetNumRemainingTextures() > 0)
	{
		return false;
	}
#endif
	return IStreamingManager::Get().GetNumWantingResources() == 0;
}

void FSD2SceneGate::Prestream(const UWorld& World, float Seconds)
{
	for (TActorIterator<AActor> It(&World); It; ++It)
	{
		It->PrestreamTextures(Seconds, true);
	}
}

void FSD2SceneGate::Precompile(UMaterialInterface* Material)
{
	if (Material && FApp::CanEverRender() && !Material->IsComplete())
	{
		FMaterialUpdateContext Context;                          // (it may be on something already)
		Context.AddMaterialInterface(Material);
		Material->CacheShaders();
	}
}

void FSD2SceneGate::Leave(const UObject& From, const FString& Level, const TCHAR* Options)
{
	UGameplayStatics::OpenLevel(&From, FName(*FPackageName::ObjectPathToPackageName(Level)), true, FString(TEXT("quiet")) + Options);
}
