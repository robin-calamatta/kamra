// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Kamra : ModuleRules
{
	public Kamra(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"GameplayTags",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate",
			"SlateCore",
			"MoviePlayer"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { "AssetRegistry" });

		// Editor-only: asset import and material authoring used by the KAMRA commandlets.
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "AssetTools", "MaterialEditor" });
		}

		PublicIncludePaths.AddRange(new string[] {
			"Kamra",
			"Kamra/Variant_Horror",
			"Kamra/Variant_Horror/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
