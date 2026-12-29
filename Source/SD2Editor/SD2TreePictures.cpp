// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "AssetRegistry/AssetRegistryModule.h"
#include "BehaviorTree/BehaviorTree.h"
#include "Containers/Ticker.h"
#include "Engine/TextureRenderTarget2D.h"
#include "GraphEditor.h"
#include "HAL/IConsoleManager.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "RenderingThread.h"
#include "Slate/WidgetRenderer.h"
#include "TextureResource.h"
#include "Widgets/Layout/SBox.h"

/** SD2.TreePictures [name=<part of a name>] <folder, may have spaces>: the computer players' behaviour trees as the editor shows them, as pictures; needs no window
 *  (RE/agent/tree_pictures.ps1). Then the editor quits. */
namespace SD2TreePictures
{
	struct FJob
	{
		FString Folder;
		TArray<UBehaviorTree*> Trees;
		int32 At = 0;                                                // two pictures of each: all of it, and its beginning from near
		int32 Frame = 0;
		TSharedPtr<SGraphEditor> Editor;
		TSharedPtr<SWidget> Widget;
		FWidgetRenderer* Renderer = nullptr;
		UTextureRenderTarget2D* Target = nullptr;
	};
	TSharedPtr<FJob> Job;
	const FVector2D Size(2560, 1440);

	bool Save(const FString& File)
	{
		TArray<FColor> Pixels;
		FTextureRenderTargetResource* From = Job->Target->GameThread_GetRenderTargetResource();
		if (!From || !From->ReadPixels(Pixels))
		{
			return false;
		}
		for (FColor& C : Pixels)
		{
			C.A = 255;
		}
		TArray64<uint8> Png;
		FImageUtils::PNGCompressImageArray((int32)Size.X, (int32)Size.Y, TArrayView64<const FColor>(Pixels.GetData(), Pixels.Num()), Png);
		return FFileHelper::SaveArrayToFile(Png, *File);
	}

	bool Tick(float)
	{
		if (Job->At >= Job->Trees.Num() * 2)
		{
			UE_LOG(LogTemp, Display, TEXT("SD2TREES done: %d trees"), Job->Trees.Num());
			Job->Target->RemoveFromRoot();
			BeginCleanup(Job->Renderer);
			Job.Reset();
			FPlatformMisc::RequestExit(false, TEXT("SD2.TreePictures"));
			return false;
		}
		UBehaviorTree* Tree = Job->Trees[Job->At / 2];
		const bool bAll = Job->At % 2 == 0;
		if (Job->Frame == 0)
		{
			FGraphAppearanceInfo Looks;
			Looks.CornerText = FText::FromString(Tree->GetName());
			SAssignNew(Job->Editor, SGraphEditor).GraphToEdit(Tree->BTGraph).Appearance(Looks).IsEditable(false);
			Job->Widget = SNew(SBox).WidthOverride(Size.X).HeightOverride(Size.Y)[Job->Editor.ToSharedRef()];
		}
		Job->Renderer->DrawWidget(Job->Target, Job->Widget.ToSharedRef(), Size, 1.0f / 30.0f, false);
		FlushRenderingCommands();
		++Job->Frame;
		if (Job->Frame == 4)
		{
			if (bAll)
			{
				Job->Editor->ZoomToFit(false);
			}
			else
			{
				Job->Editor->SetViewLocation(FVector2f(0.0f, 0.0f), 0.9f);
			}
		}
		if (Job->Frame >= 14)
		{
			const FString File = Job->Folder / Tree->GetName() + (bAll ? TEXT("_all.png") : TEXT("_near.png"));
			const bool bSaved = Save(File);
			UE_LOG(LogTemp, Display, TEXT("SD2TREES %s %s"), *File, bSaved ? TEXT("ok") : TEXT("FAILED"));
			Job->Editor.Reset();
			Job->Widget.Reset();
			Job->Frame = 0;
			++Job->At;
		}
		return true;
	}

	void Start(const TArray<FString>& Args)
	{
		TArray<FString> Folder = Args;
		FString Part;
		if (Folder.Num() && FParse::Value(*Folder[0], TEXT("name="), Part))
		{
			Folder.RemoveAt(0);
		}
		if (Folder.IsEmpty() || Job.IsValid())
		{
			return;
		}
		Job = MakeShared<FJob>();
		Job->Folder = FString::Join(Folder, TEXT(" "));
		TArray<FAssetData> Found;
		IAssetRegistry::GetChecked().ScanPathsSynchronous({ TEXT("/Game/SD2/AI") });
		IAssetRegistry::GetChecked().GetAssetsByPath(TEXT("/Game/SD2/AI"), Found);
		for (const FAssetData& A : Found)
		{
			UBehaviorTree* Tree = Cast<UBehaviorTree>(A.GetAsset());
			if (Tree && Tree->BTGraph && (Part.IsEmpty() || Tree->GetName().Contains(Part)))
			{
				Job->Trees.Add(Tree);
			}
		}
		Job->Renderer = new FWidgetRenderer(true, true);
		Job->Target = FWidgetRenderer::CreateTargetFor(Size, TF_Bilinear, true);
		Job->Target->AddToRoot();
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&Tick), 0.0f);
	}

	FAutoConsoleCommand Command(TEXT("SD2.TreePictures"), TEXT("SD2.TreePictures [name=<part of a name>] <folder>: the computer players' behaviour trees as pictures, then the editor quits"),
		FConsoleCommandWithArgsDelegate::CreateStatic(&Start));
}
