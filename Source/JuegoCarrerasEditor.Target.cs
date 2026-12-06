using UnrealBuildTool;
using System.Collections.Generic;

public class JuegoCarrerasEditorTarget : TargetRules
{
	public JuegoCarrerasEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V4;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_3;
		ExtraModuleNames.Add("JuegoCarreras");
	}
}
