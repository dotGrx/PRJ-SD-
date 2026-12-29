// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class PRJSD : ModuleRules
{
	public PRJSD(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bUseUnity = false;    // every file compiles on its own: names that are private to a file may be the same in two of them

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"ApplicationCore",
			"EnhancedInput",
			"AIModule",
			"UMG",
			"Slate",
			"SlateCore",
			"Json",
			"ProceduralMeshComponent",
			"Niagara",             // the particle effects
			"BinkMediaPlayer",  // entrance movies (BinkMedia plugin, Content/Movies/*.bk2)
			"AudioExtensions"   // the mono effect of the OPTIONS
		});


		PrivateDependencyModuleNames.Add("DeveloperSettings");                    // Project Settings > SD2 Lighting
		PrivateDependencyModuleNames.AddRange(new string[] { "RenderCore", "Renderer", "RHI" });      // the picture on the arenas' screens
		PrivateDependencyModuleNames.Add("AssetRegistry");                        // all match types (USD2MatchTypeData::FindAll)
		PrivateDependencyModuleNames.Add("JsonUtilities");                        // the tests read whole structs
		PrivateDependencyModuleNames.AddRange(new string[] { "AudioMixer", "AudioModulation" });      // BGM VOLUME, SE VOLUME, MONO

		PublicIncludePaths.Add("PRJSD");

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
