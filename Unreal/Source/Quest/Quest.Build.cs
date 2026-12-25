using System.IO;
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
        else
            Package();
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "InputCore", "Json", "RenderCore", "SlateCore", "ProceduralMeshComponent"
        });
    }

    // The editor loads the bridge from Cargo's folder. A package has no such
    // folder, so carry the library beside the executable, and the quality
    // presets that the settings menu applies. Tools/release.py builds
    // this copy for players, apart from the one that the editor uses.
    void Package()
    {
        bool Windows = Target.Platform == UnrealTargetPlatform.Win64;
        string Library = Windows ? "quest_bridge.dll" : "libquest_bridge.dylib";
        string Machine = Windows ? "x86_64-pc-windows-msvc" : "aarch64-apple-darwin";
        string Built = Path.GetFullPath(Path.Combine(ModuleDirectory, "../../Bridge/target/package", Machine, "release", Library));
        if (!File.Exists(Built))
            throw new BuildException("Build the game with Unreal/Tools/release.py. It builds {0} first", Built);
        RuntimeDependencies.Add("$(ProjectDir)/Binaries/" + Target.Platform + "/" + Library, Built);
        foreach (string Preset in new[] { "Smooth", "Performance" })
            RuntimeDependencies.Add("$(ProjectDir)/Config/" + Preset + ".txt", StagedFileType.UFS);
    }
}
