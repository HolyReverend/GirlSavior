using UnrealBuildTool;
public class Lab : ModuleRules {
 public Lab(ReadOnlyTargetRules Target):base(Target) {
 PCHUsage=PCHUsageMode.UseExplicitOrSharedPCHs;
 PrivateIncludePaths.Add(ModuleDirectory);
 PublicDependencyModuleNames.AddRange(new string[]{"Core","CoreUObject","Engine","InputCore","ProceduralMeshComponent","RenderCore","RHI","ImageCore"});
 if(Target.bBuildEditor) PrivateDependencyModuleNames.AddRange(new string[]{"UnrealEd","AssetRegistry","MeshDescription","StaticMeshDescription"});
 }
}
