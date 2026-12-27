using UnrealBuildTool;

public class Dispatcher : ModuleRules
{
    public Dispatcher(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });
        PrivateDependencyModuleNames.AddRange(new[] { "InputCore", "EnhancedInput", "Slate", "SlateCore" });
        if (Target.bBuildEditor)
        {
            PrivateDependencyModuleNames.AddRange(new[] { "UnrealEd", "BlueprintGraph", "AssetRegistry" });
        }
        AddEngineThirdPartyPrivateStaticDependencies(Target, "RapidJSON");
    }
}
