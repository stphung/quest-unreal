using UnrealBuildTool;

public class QuestTarget : TargetRules
{
    public QuestTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        ExtraModuleNames.Add("Quest");
    }
}
