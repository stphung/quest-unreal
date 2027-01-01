using System.IO;
using System.Linq;
using UnrealBuildTool;

public class Quest : ModuleRules
{
    public Quest(ReadOnlyTargetRules Target) : base(Target)
    {
        // Keep the private geometry and palette helpers local to each scene.
        // An editor build must compile the same units after a Git commit.
        bUseUnity = false;
        PrivateDependencyModuleNames.AddRange(new[] { "AnimationCore", "AnimationWarpingRuntime", "AnimGraphRuntime", "ApplicationCore", "AudioMixer", "AudioModulation", "CinematicCamera", "ImageCore", "LevelSequence", "MovieScene", "MovieSceneTracks", "Niagara", "NiagaraCore", "RHI", "Slate" });
        if (Target.Platform == UnrealTargetPlatform.Mac)
            PrivateDependencyModuleNames.Add("Renderer");
        if (Target.bBuildEditor)
            PrivateDependencyModuleNames.AddRange(new[] {
                "DesktopPlatform", "Sequencer", "NiagaraEditor", "UnrealEd", "MeshDescription", "StaticMeshDescription", "MeshConversion",
                "ImageWriteQueue", "ImageWrapper"
            });
        else
        {
            Package();
            Steam();
        }
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        // A shared engine PCH embeds the physical project root. A module PCH
        // uses UBA's virtual project path, including for the generated wrapper.
        if (Target.bBuildEditor && Target.Platform == UnrealTargetPlatform.Mac && Target.bUseVFS)
        {
            PrivateIncludePaths.Add(ModuleDirectory);
            PrivatePCHHeaderFile = "QuestEditorPCH.h";
        }
        ForceIncludeFiles.Add(Path.Combine(ModuleDirectory, "Compiler.h"));
        PublicDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "EnhancedInput", "InputCore", "Json", "RenderCore", "SlateCore", "ProceduralMeshComponent"
        });
    }

    // Only a build for a Steam app needs Steam. The engine has the library.
    void Steam()
    {
        if (!Target.ProjectDefinitions.Contains("QUEST_STEAM_APP=0"))
            AddEngineThirdPartyPrivateStaticDependencies(Target, "Steamworks");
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
