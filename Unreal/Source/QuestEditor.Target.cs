using UnrealBuildTool;

public class QuestEditorTarget : TargetRules
{
    public QuestEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        ExtraModuleNames.Add("Quest");
    }
}
