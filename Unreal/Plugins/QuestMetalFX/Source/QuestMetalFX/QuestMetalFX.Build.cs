using UnrealBuildTool;

public class QuestMetalFX : ModuleRules
{
    public QuestMetalFX(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "RenderCore", "Renderer", "RHI", "Projects", "MetalRHI"
        });
        PublicFrameworks.AddRange(new[] { "Metal", "MetalFX" });
    }
}
