// PRJ SD! - hobbyist port of WWF SmackDown! 2 (PS1, SLUS-01234).

#include "Editor.h"
#include "Modules/ModuleManager.h"
#include "SD2/Core/SD2VideoSettings.h"

class FSD2EditorModule : public FDefaultModuleImpl
{
public:
	virtual void StartupModule() override
	{
		// what was set on the page VIDEO in the Play mode is not the editor's
		EndOfPlay = FEditorDelegates::EndPIE.AddLambda([](bool)
		{
			if (USD2VideoSettings* Settings = USD2VideoSettings::Get())
			{
				Settings->EndOfPlay();
			}
		});
	}

	virtual void ShutdownModule() override
	{
		FEditorDelegates::EndPIE.Remove(EndOfPlay);
	}

private:
	FDelegateHandle EndOfPlay;
};

IMPLEMENT_MODULE(FSD2EditorModule, SD2Editor);
