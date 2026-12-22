using UnrealBuildTool;

public class Quest : ModuleRules
{
    public Quest(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "InputCore", "Json", "RenderCore", "SlateCore", "ProceduralMeshComponent"
        });
    }
}
