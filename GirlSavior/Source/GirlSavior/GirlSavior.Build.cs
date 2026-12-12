// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class GirlSavior : ModuleRules
{
	public GirlSavior(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateIncludePaths.Add(ModuleDirectory);
		if (Target.bBuildEditor && System.IO.Directory.Exists(System.IO.Path.Combine(ModuleDirectory, "Tests", "ChestLab")))
			PrivateDependencyModuleNames.Add("ProceduralMeshComponent");
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "UMG", "PhysicsCore" });

		PrivateDependencyModuleNames.AddRange(new string[] { "GeometryCore", "GeometryAlgorithms", "AIModule", "NavigationSystem", "Slate", "SlateCore", "AssetRegistry", "Niagara", "Json", "JsonUtilities" });
	}
}
