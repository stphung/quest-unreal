using EpicGames.Core;
using UnrealBuildTool;

public class QuestTarget : TargetRules
{
    // Tools/release.py names the edition. The playtest and the release keep
    // separate heroes, so nothing moves between them until the player agrees.
    [CommandLine("-QuestEdition=")]
    public string Edition = "Playtest";

    public QuestTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        ExtraModuleNames.Add("Quest");
        if (Edition != "Playtest" && Edition != "Release")
            throw new BuildException("Build -QuestEdition=Playtest or -QuestEdition=Release, not {0}", Edition);
        ProjectDefinitions.Add("QUEST_PLAYTEST=" + (Edition == "Playtest" ? "1" : "0"));
    }
}
