using UnrealBuildTool;

public class Quest : ModuleRules
{
    public Quest(ReadOnlyTargetRules Target) : base(Target)
    {
        // Keep the private geometry and palette helpers local to each scene.
        // An editor build must compile the same units after a Git commit.
        bUseUnity = false;
        PrivateDependencyModuleNames.AddRange(new[] { "ImageCore", "MediaAssets", "AudioMixer", "MediaUtils", "ApplicationCore", "Slate" });
        if (Target.bBuildEditor)
            PrivateDependencyModuleNames.Add("DesktopPlatform");
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "InputCore", "Json", "RenderCore", "SlateCore", "ProceduralMeshComponent"
        });
    }
}
