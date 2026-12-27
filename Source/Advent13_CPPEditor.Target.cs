using UnrealBuildTool;

public class Advent13_CPPEditorTarget : TargetRules
{
    public Advent13_CPPEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("Dispatcher");
    }
}
