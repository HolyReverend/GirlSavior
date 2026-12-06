// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class GirlSaviorEditorTarget : TargetRules
{
	public GirlSaviorEditorTarget( TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("GirlSavior");
	}
}
