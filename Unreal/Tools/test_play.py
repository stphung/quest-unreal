"""Run the real launcher with a stand-in for the engine, Cargo and the art build."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
import time
import unittest
from unittest.mock import patch

import bridge
import host
import stand_in

UNREAL = Path(__file__).resolve().parents[1]
TELL = """import os, sys
with open(os.environ["CALLS"], "a", encoding="utf-8") as calls:
    print({name!r}, *sys.argv[1:], file=calls)
    for name, value in os.environ.items():
        if name.startswith("QUEST_"):
            print(f"{{name}}={{value}}", file=calls)
"""
FINISHED = "Quest live session reached Zone 1 at level 3"


class PlayTest(unittest.TestCase):
    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        # A folder name with a space is ordinary on Windows.
        self.root = Path(folder.name).resolve() / "Quest here"
        for part in ("play.sh", "play.cmd", "Config/Smooth.txt", "Tools/editor_log.py", "Tools/play.py", "Tools/host.py",
                     "Tools/bridge.py"):
            target = self.root / "Unreal" / part
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy(UNREAL / part, target)
        rules = self.root / "QuestCore/src/lib.rs"
        rules.parent.mkdir(parents=True)
        rules.touch()
        engine = self.root / "UE/Engine"
        self.editor = engine / host.EDITOR.relative_to(host.ENGINE)
        self.compiler = engine / host.BUILD.relative_to(host.ENGINE)
        self.cargo = self.root / "bin/cargo"
        self.program(self.editor, 'print(os.environ["EDITOR_SAYS"])')
        self.program(self.compiler)
        self.program(self.cargo, 'print("intermediates", os.environ.get("CARGO_BUILD_BUILD_DIR"))')
        for part in ("build_art.py", "record.py"):
            (self.root / "Unreal/Tools" / part).write_text(TELL.format(name=part))
        self.calls = self.root / "calls"

    def program(self, path, code=""):
        stand_in.program(path, TELL.format(name=str(path)) + code)

    def play(self, *options, says=FINISHED, start=None, **more):
        self.calls.write_text("")
        env = {k: v for k, v in os.environ.items() if not k.startswith("QUEST_")}
        env.update(PATH=f"{self.root / 'bin'}{os.pathsep}{env['PATH']}", UE_ROOT=str(self.root / "UE"),
                   CALLS=str(self.calls), **host.home(self.root), EDITOR_SAYS=says, **more)
        start = start or [sys.executable, "-B", str(self.root / "Unreal/Tools/play.py")]
        result = subprocess.run([*start, *options], env=env, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        calls = self.calls.read_text(encoding="utf-8")
        return result, calls.partition(str(self.editor))[2], calls

    def test_both_launchers_pass_everything_on(self):
        launchers = [[host.BASH, str(self.root / "Unreal/play.sh")]]
        launchers += [[str(self.root / "Unreal/play.cmd")]] if host.WINDOWS else []
        for start in launchers:
            result = self.play("--chekc", "two words", start=start)[0]
            self.assertEqual(2, result.returncode, result.stdout)
            self.assertIn("Unknown option --chekc", result.stdout)

    def test_build_and_offscreen_editor_use_the_same_platform(self):
        engine = self.root / "UE/Engine"
        if host.WINDOWS:
            build, target, folder = "Build.bat", "Win64", "WindowsEditor"
            executable, library = "Win64/UnrealEditor-Cmd.exe", "quest_bridge.dll"
        elif host.MAC:
            build, target, folder = "Mac/Build.sh", "Mac", "MacEditor"
            executable, library = "Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor", "libquest_bridge.dylib"
        else:
            build, target, folder = "Linux/Build.sh", "Linux", "LinuxEditor"
            executable, library = "Linux/UnrealEditor", "libquest_bridge.so"
        result, editor, calls = self.play("--check")
        self.assertEqual(0, result.returncode, result.stdout)
        self.assertLess(result.stdout.index("Starting Quest smoke session"), result.stdout.index(FINISHED))
        self.assertIn(f"{engine / 'Build/BatchFiles' / build} QuestEditor {target} Development ", calls)
        self.assertIn(f"{engine / 'Binaries' / executable} {self.root / 'Unreal/Quest.uproject'} -game", calls)
        self.assertIn("-RenderOffscreen", editor)
        self.assertEqual(folder, host.EDITOR_FOLDER)
        self.assertEqual(library, host.LIBRARY)

    def test_an_ordinary_game_opens_the_personal_heroes(self):
        for options in ((), ("--native",), ("-nosound",), ("--import-cli", "/tmp/Hero.json")):
            result, editor, _ = self.play(*options)
            self.assertEqual(0, result.returncode, result.stdout)
            for setting in ("QUEST_UNREAL_SAVE=1", "QUEST_UNREAL_ROSTER=1", "QUEST_PERSONAL_SAVE=1",
                            f"QUEST_DIR={self.root / 'Unreal/Saved/QuestProfiles'}"):
                self.assertIn(setting, editor, options)

    def test_launcher_reuses_intermediates_only_in_this_checkout(self):
        target = self.root / "Unreal/Bridge/target"
        for option, output in [("--build", target), ("--debug", target / "playtest")]:
            result, _, calls = self.play(option, CARGO_BUILD_BUILD_DIR="other checkout")
            self.assertEqual(result.returncode, 0, result.stdout)
            self.assertIn(f"intermediates {target}\n", result.stdout)
            self.assertIn(f"--target-dir {output}\n", calls)

    def test_feature_libraries_share_compilation_but_have_private_outputs(self):
        target = bridge.CRATE / "target"
        for feature in ("", "playtest", "viewport"):
            with patch.object(bridge.subprocess, "run") as cargo:
                path = bridge.build(**({feature: True} if feature else {}))
            command = cargo.call_args.args[0]
            self.assertEqual(cargo.call_args.kwargs["env"].get("CARGO_BUILD_BUILD_DIR"), str(target))
            self.assertEqual(command[command.index("--target-dir") + 1], str(target / feature))
            self.assertEqual(path, target / feature / "debug" / host.LIBRARY)

    def test_build_reports_wall_time_for_parallel_compilation_and_art(self):
        result, _, _ = self.play("--build")
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertRegex(result.stdout, r"Build complete in [0-9.]+s .*Rust and QuestEditor [0-9.]+s in parallel .*art [0-9.]+s")

    def test_a_failed_compile_never_opens_the_game(self):
        builds = (self.cargo, self.compiler)
        for broken in builds:
            for program in builds:
                self.program(program, "sys.exit(7)" if program == broken else "")
            result, editor, calls = self.play()
            self.assertEqual(7, result.returncode, broken)
            self.assertEqual("", editor)
            self.assertNotIn("build_art.py", calls)

    def test_an_ordinary_game_keeps_the_players_settings(self):
        kept = self.root / "Unreal/Saved/Config" / host.EDITOR_FOLDER / "GameUserSettings.ini"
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
        kept = self.root / "Unreal/Saved/Config" / host.EDITOR_FOLDER / "GameUserSettings.ini"
        kept.parent.mkdir(parents=True)
        kept.write_text("[Quest.Preferences]\nVersion=1\n")
        for options in (("--check",), ("--smooth", "--screenshots")):
            editor = self.play(*options)[1]
            self.assertIn("-windowed -ResX=1600 -ResY=900", editor, options)
            self.assertIn("-ExecCmds=r.ScreenPercentage", editor, options)
        self.assertNotIn("-ExecCmds", self.play("--motion")[1])
        self.assertIn("-QuestQuality=Native", self.play("--native", "--check")[1])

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
        self.assertLess(result.stdout.index("Starting Quest playtest session"), result.stdout.index(FINISHED))
        self.assertEqual(1, calls.count("build_art.py"))
        self.assertIn("QUEST_DEBUG=1", editor)
        self.assertNotIn("QUEST_PERSONAL_SAVE", editor)
        self.assertIn(f"QUEST_DIR={self.root / 'Unreal/Saved/Playtests/Debug/Saved/QuestProfiles'}", editor)
        self.assertIn(f"QUEST_CLI_DIR={self.root / 'Unreal/Saved/Playtests/Debug/Terminal'}", editor)
        # The library with the tools never lands where another game would load it.
        self.assertIn(f"--features playtest --target-dir {self.root / 'Unreal/Bridge/target/playtest'}\n", calls)
        self.assertIn(str(Path("/Playtests/Robot/Saved")), self.play("--debug", QUEST_PLAYTEST="Robot")[1])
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

    def test_a_check_ends_when_a_helper_waits_for_the_editor(self):
        # As the trace server does, which holds the editor's output until the editor is gone.
        helper = (f"import sys, time; sys.path.insert(0, {str(Path(host.__file__).parent)!r}); import host\n"
                  "for _ in range(200):\n    if not host.alive(int(sys.argv[1])): break\n    time.sleep(.1)")
        self.program(self.editor, f"import os, subprocess\nprint({FINISHED!r}, flush=True)\n"
                                  f"subprocess.Popen([sys.executable, '-X', 'utf8', '-c', {helper!r}, str(os.getpid())])")
        start = time.monotonic()
        self.assertEqual(0, self.play("--check")[0].returncode)
        self.assertLess(time.monotonic() - start, 15)


if __name__ == "__main__":
    unittest.main()
