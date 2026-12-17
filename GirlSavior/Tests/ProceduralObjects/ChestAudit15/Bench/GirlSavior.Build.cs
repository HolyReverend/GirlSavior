// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class GirlSavior : ModuleRules
{
	public GirlSavior(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateIncludePaths.Add(ModuleDirectory);
		PrivateDependencyModuleNames.AddRange(new string[] { "ProceduralMeshComponent", "RHI", "RenderCore" });
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "UMG", "PhysicsCore" });

		PrivateDependencyModuleNames.AddRange(new string[] { "GeometryCore", "GeometryAlgorithms", "AIModule", "NavigationSystem", "Slate", "SlateCore", "AssetRegistry", "Niagara", "Json", "JsonUtilities" });
	}
}
