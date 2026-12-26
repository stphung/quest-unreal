"""Run the real play.sh with a stand-in for the engine, Cargo and the art build."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest

UNREAL = Path(__file__).resolve().parents[1]
TELL = 'echo "$0 $*" >> "$CALLS"; env | grep ^QUEST_ >> "$CALLS"\n'
FINISHED = "Quest live session reached Zone 1 at level 3"


class PlayTest(unittest.TestCase):
    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name).resolve()
        # Compare the paths play.sh sees, including Git Bash's /c/... spelling.
        self.shell_root = subprocess.check_output(["bash", "-c", "pwd"], cwd=self.root, text=True).strip()
        for part in ("play.sh", "Config/Smooth.txt", "Tools/editor_log.py"):
            target = self.root / "Unreal" / part
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy(UNREAL / part, target)
        rules = self.root / "QuestCore/src/lib.rs"
        rules.parent.mkdir(parents=True)
        rules.touch()
        engine = self.root / "UE/Engine"
        self.editor = engine / "Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
        self.program(self.editor, TELL + 'echo "$EDITOR_SAYS"')
        self.program(engine / "Build/BatchFiles/Mac/Build.sh", TELL)
        self.program(self.root / "bin/cargo", TELL)
        self.program(self.root / "bin/python3",
                     TELL + f'case "$*" in *editor_log.py*) exec "{sys.executable}" "$@" ;; esac')
        self.calls = self.root / "calls"

    def program(self, path, body):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(("#!/bin/bash\n" + body + "\n").encode())
        path.chmod(0o755)

    def play(self, *options, says=FINISHED, **more):
        self.calls.write_text("")
        env = {k: v for k, v in os.environ.items() if not k.startswith("QUEST_")}
        env.update(PATH=f"{self.root / 'bin'}{os.pathsep}{env['PATH']}", UE_ROOT=self.shell_root + "/UE",
                   CALLS=self.shell_root + "/calls",
                   HOME=str(self.root), EDITOR_SAYS=says, **more)
        result = subprocess.run(["bash", str(self.root / "Unreal/play.sh"), *options], env=env, text=True,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        calls = self.calls.read_text()
        editor = self.shell_root + "/" + self.editor.relative_to(self.root).as_posix()
        return result, calls.partition(editor)[2], calls

    def test_an_ordinary_game_opens_the_personal_heroes(self):
        for options in ((), ("--native",), ("-nosound",), ("--import-cli", "/tmp/Hero.json")):
            result, editor, _ = self.play(*options)
            self.assertEqual(0, result.returncode, result.stdout)
            for setting in ("QUEST_UNREAL_SAVE=1", "QUEST_UNREAL_ROSTER=1", "QUEST_PERSONAL_SAVE=1",
                            f"QUEST_DIR={self.shell_root}/Unreal/Saved/QuestProfiles"):
                self.assertIn(setting, editor, options)

    def test_a_failed_compile_never_opens_the_game(self):
        builds = (self.root / "bin/cargo", self.root / "UE/Engine/Build/BatchFiles/Mac/Build.sh")
        for broken in builds:
            for program in builds:
                self.program(program, TELL + ("exit 7" if program == broken else ""))
            result, editor, calls = self.play()
            self.assertEqual(7, result.returncode, broken)
            self.assertEqual("", editor)
            self.assertNotIn("build_art.py", calls)

    def test_an_ordinary_game_keeps_the_players_settings(self):
        kept = self.root / "Unreal/Saved/Config/MacEditor/GameUserSettings.ini"
        kept.parent.mkdir(parents=True)
        first = self.play()[1]
        self.assertIn("-windowed -ResX=1600 -ResY=900", first)
        # The engine writes this file by itself, without anything a player chose.
        kept.write_text("[/Script/Engine.GameUserSettings]\nFullscreenMode=1\n")
        self.assertIn("-windowed", self.play()[1])
        kept.write_text("[Quest.Preferences]\nVersion=1\n")
        for options, quality in (((), None), (("--smooth",), "Smooth"), (("--native",), "Native")):
            editor = self.play(*options)[1]
            for forced in ("-windowed", "-ResX", "-ExecCmds"):
                self.assertNotIn(forced, editor, options)
            self.assertEqual(bool(quality), "-QuestQuality=" in editor, options)
            self.assertIn(f"-QuestQuality={quality}" if quality else "-game", editor)

    def test_checks_and_reviews_ignore_them(self):
        kept = self.root / "Unreal/Saved/Config/MacEditor/GameUserSettings.ini"
        kept.parent.mkdir(parents=True)
        kept.write_text("[Quest.Preferences]\nVersion=1\n")
        for options in (("--check",), ("--smooth", "--screenshots")):
            editor = self.play(*options)[1]
            self.assertIn("-windowed -ResX=1600 -ResY=900", editor, options)
            self.assertIn("-ExecCmds=r.ScreenPercentage", editor, options)
        self.assertNotIn("-ExecCmds", self.play("--motion")[1])

    def test_checks_and_reviews_never_do(self):
        # Even when the shell that starts them has been used to play.
        left = dict(QUEST_UNREAL_SAVE="1", QUEST_UNREAL_ROSTER="1", QUEST_PERSONAL_SAVE="1")
        for option in ("--check", "--screenshots", "--motion", "--journey"):
            _, editor, _ = self.play(option, **left)
            self.assertIn("-game", editor, option)
            for name in left:
                self.assertNotIn(name, editor, option)

    def test_the_playtest_tools_open_only_test_heroes(self):
        left = dict(QUEST_PERSONAL_SAVE="1", QUEST_DEBUG="1")
        result, editor, calls = self.play("--debug", "-nosound", **left)
        self.assertEqual(0, result.returncode, result.stdout)
        self.assertIn("QUEST_DEBUG=1", editor)
        self.assertNotIn("QUEST_PERSONAL_SAVE", editor)
        self.assertIn(f"QUEST_DIR={self.shell_root}/Unreal/Saved/Playtests/Debug/Saved/QuestProfiles", editor)
        self.assertIn(f"QUEST_CLI_DIR={self.shell_root}/Unreal/Saved/Playtests/Debug/Terminal", editor)
        # The library with the tools never lands where another game would load it.
        self.assertIn(f"--features playtest --target-dir {self.shell_root}/Unreal/Bridge/target/playtest\n", calls)
        self.assertIn("/Playtests/Robot/", self.play("--debug", QUEST_PLAYTEST="Robot")[1])
        self.assertEqual("", self.play("--debug", QUEST_PLAYTEST="../../QuestProfiles")[1])

    def test_nothing_else_has_the_playtest_tools(self):
        for options in ((), ("--native",), ("--check",), ("--build",), ("--screenshots",)):
            _, editor, calls = self.play(*options, QUEST_DEBUG="1")
            self.assertNotIn("playtest", calls, options)
            self.assertNotIn("QUEST_DEBUG", editor, options)

    def test_a_misspelled_or_misplaced_command_builds_and_opens_nothing(self):
        for options in (("--chekc",), ("-nosound", "--check"), ("-QuestCheck",), ("--native", "--screenshot"),
                        ("--import-cli", "--chekc")):
            result, _, calls = self.play(*options)
            self.assertEqual(2, result.returncode, options)
            self.assertIn("Unknown option", result.stdout)
            self.assertEqual("", calls, options)

    def test_a_check_fails_unless_the_session_finishes_cleanly(self):
        # The stand-in exits with 0 each time, as the Mac editor does.
        self.assertEqual(0, self.play("--check")[0].returncode)
        for says, reason in (("", "The run ended before"),
                             (f"LogQuest: Error: no frame\n{FINISHED}", "LogQuest: Error: no frame"),
                             (f"LogJson: Warning: Field hp was not found.\n{FINISHED}", "Field hp")):
            result = self.play("--check", says=says)[0]
            self.assertEqual(1, result.returncode, says)
            self.assertIn(reason, result.stdout.splitlines()[-2])


if __name__ == "__main__":
    unittest.main()
