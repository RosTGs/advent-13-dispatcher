using UnrealBuildTool;

public class Advent13_CPPTarget : TargetRules
{
    public Advent13_CPPTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("Dispatcher");
    }
}
