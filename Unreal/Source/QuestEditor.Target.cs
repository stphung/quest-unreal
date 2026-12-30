using UnrealBuildTool;

public class QuestEditorTarget : TargetRules
{
    public QuestEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        ExtraModuleNames.Add("Quest");
        // Apple's Clang describes every engine type again in each object file,
        // which is three quarters of the time to compile one. Line numbers keep
        // crash reports and breakpoints. To inspect variables in a debugger,
        // pass -ForceDebugInfo to the build.
        if (Target.Platform == UnrealTargetPlatform.Mac && !bForceDebugInfo)
            DebugInfoLineTablesOnly = DebugInfoMode.Project;
    }
}
