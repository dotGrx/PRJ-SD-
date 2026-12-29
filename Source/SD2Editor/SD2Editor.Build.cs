// PRJ SD! - editor-only tools: filling the data assets from SD2's own data.

using UnrealBuildTool;

public class SD2Editor : ModuleRules
{
	public SD2Editor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bUseUnity = false;    // every file compiles on its own: names that are private to a file may be the same in two of them

		PrivateDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"UnrealEd",
			"AssetRegistry",
			"Json",
			"JsonUtilities",
			"AIModule",
			"AIGraph",
			"BehaviorTreeEditor",
			"GameplayTasks",
			"GraphEditor",
			"Slate",
			"SlateCore",
			"UMG",
			"RenderCore",
			"Niagara",
			"NiagaraCore",
			"NiagaraEditor",
			"PRJSD"
		});
	}
}
