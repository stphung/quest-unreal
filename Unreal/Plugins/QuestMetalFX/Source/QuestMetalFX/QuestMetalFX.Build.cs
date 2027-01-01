using UnrealBuildTool;

public class QuestMetalFX : ModuleRules
{
    public QuestMetalFX(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "RenderCore", "Renderer", "RHI", "Projects", "MetalRHI", "Slate", "SlateCore", "ApplicationCore"
        });
        // UE 5.9 declares ISpatialUpscaler with the renderer's post-process passes.
        PrivateIncludePaths.Add(System.IO.Path.Combine(EngineDirectory, "Source/Runtime/Renderer/Private/PostProcess"));
        PrivateIncludePaths.Add(System.IO.Path.Combine(EngineDirectory, "Source/Runtime/Renderer/Internal"));
        PublicFrameworks.AddRange(new[] { "Metal", "MetalFX", "QuartzCore", "AppKit" });
    }
}
