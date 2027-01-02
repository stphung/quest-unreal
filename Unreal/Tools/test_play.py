"""Run the real launcher with a stand-in for the engine, Cargo and the art build."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
import textwrap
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


CAPTURES = """
if "QUEST_SMOKE_DIR" in os.environ:
    from pathlib import Path
    for kind in ("Field", "Panel"):
        (Path(os.environ["QUEST_SMOKE_DIR"]) / f"Live-{kind}.png").write_bytes(b"checked by editor")
"""


class PlayTest(unittest.TestCase):
    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        # A folder name with a space is ordinary on Windows.
        self.root = Path(folder.name).resolve() / "Quest here"
        for part in ("play.sh", "play.cmd", "Config/Smooth.txt", "Tools/editor_log.py", "Tools/play.py", "Tools/host.py",
                     "Tools/bridge.py", "Tools/binary_cache.py", "Tools/art_cache.py", "Tools/build_status.py",
                     "Tools/gameplay_audio.py", "Tools/gameplay_waves.json"):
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
        self.program(self.editor, CAPTURES + 'print(os.environ["EDITOR_SAYS"])')
        self.program(self.compiler)
        self.program(self.cargo, 'print("intermediates", os.environ.get("CARGO_BUILD_BUILD_DIR"))')
        tools = self.root / "Unreal/Tools"
        (tools / "record.py").write_text(TELL.format(name="record.py"))
        (tools / "build_art.py").write_text(
            "def tools(): return ('Blender', 'Unreal', 'compiler')\n"
            "def run(*, detected):\n"
            "    assert detected.result() == ('Blender', 'Unreal', 'compiler')\n"
            + textwrap.indent(TELL.format(name="build_art.py"), "    "))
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
            with patch.object(host, "rust_cache", return_value={}), patch.object(bridge.subprocess, "run") as cargo:
                path = bridge.build(**({feature: True} if feature else {}))
            command = cargo.call_args.args[0]
            self.assertEqual(cargo.call_args.kwargs["env"].get("CARGO_BUILD_BUILD_DIR"), str(target))
            self.assertEqual(command[command.index("--target-dir") + 1], str(target / feature))
            self.assertEqual(path, target / feature / "debug" / host.LIBRARY)

    def test_build_reports_wall_time_for_parallel_compilation_and_art(self):
        result, _, _ = self.play("--build")
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertRegex(result.stdout, r"Build complete in [0-9.]+s .*Rust and QuestEditor [0-9.]+s in parallel .*art [0-9.]+s")

    def test_broken_receipt_in_a_path_with_spaces_runs_the_normal_build(self):
        import build_status
        project = self.root / "Unreal"
        receipt = project / build_status.RECEIPT
        receipt.parent.mkdir(parents=True)
        receipt.write_text("interrupted")
        result, editor, calls = self.play("--build", start=[host.BASH, str(project / "play.sh")])
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIn(str(self.compiler), calls)
        self.assertIn(str(self.cargo), calls)
        self.assertIn("build_art.py", calls)
        self.assertFalse(editor)

    def test_quick_start_is_local_to_unreal_build_tool_and_respects_overrides(self):
        minimum = "ThreadPool_ForceMinWorkerThreads"
        options = ("TieredCompilation", "TC_QuickJit", "TC_QuickJitForLoops", minimum)
        report = f"*(os.environ.get('DOTNET_' + name) for name in {options!r})"
        self.program(self.compiler, f"print('Editor build', {report})")
        self.program(self.cargo, f"print('Cargo build', {report})")
        with patch.dict(os.environ):
            for name in (*options, "ThreadPool_ForceMaxWorkerThreads", "PROCESSOR_COUNT"):
                for prefix in ("DOTNET_", "COMPlus_"):
                    os.environ.pop(prefix + name, None)
            result = self.play("--build")[0]
            self.assertEqual(result.returncode, 0, result.stdout)
            cpus = host.logical_cpus()
            self.assertIn(f"Editor build 1 1 1 {hex(cpus + 1)}", result.stdout)
            self.assertIn("Cargo build None None None None", result.stdout)
            custom = self.play("--build", DOTNET_TC_QuickJit="0", COMPlus_TC_QuickJitForLoops="0",
                               DOTNET_ThreadPool_ForceMinWorkerThreads="3")[0]
            self.assertIn("Editor build 1 0 None 3", custom.stdout)
            for name in ("COMPlus_" + minimum, "DOTNET_ThreadPool_ForceMaxWorkerThreads", "DOTNET_PROCESSOR_COUNT"):
                custom = self.play("--build", **{name: "4"})[0]
                self.assertIn("Editor build 1 1 1 None", custom.stdout)

    def test_only_version_detection_overlaps_the_compiler(self):
        import threading
        import build_art
        import gameplay_audio
        import play

        started = threading.Event()
        finished = threading.Event()

        def compile_game(rules):
            self.assertTrue(started.wait(5))
            finished.set()

        def versions():
            started.set()
            self.assertEqual(Path.cwd(), play.ROOT)
            self.assertTrue(finished.wait(5))
            return ("Blender", "Unreal", "compiler")

        def run(*, detected):
            self.assertTrue(finished.is_set())
            self.assertEqual(detected.result(), ("Blender", "Unreal", "compiler"))
            self.assertEqual(Path.cwd(), play.ROOT)

        launch = Path.cwd()
        with patch.object(play, "compile_game", compile_game), patch.object(play.host, "EDITOR", self.editor), \
                patch.object(play, "REPO", self.root), patch.object(play, "ROOT", self.root / "Unreal"), \
                patch.object(build_art, "tools", versions), \
                patch.object(gameplay_audio, "ensure") as audio, \
                patch.object(build_art, "run", side_effect=run) as art:
            play.play(["--build"])
            art.assert_called_once()
            # The real one opens Unreal and installs into this checkout, on a computer with the masters.
            audio.assert_called_once_with()
        self.assertEqual(Path.cwd(), launch)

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
        # Unreal opens the window that its settings name, on the first launch too.
        for options, quality in (((), None), (("--smooth",), "Smooth"), (("--native",), "Native")):
            editor = self.play(*options)[1]
            for forced in ("-windowed", "-ResX", "-ExecCmds"):
                self.assertNotIn(forced, editor, options)
            self.assertEqual(bool(quality), "-QuestQuality=" in editor, options)
            self.assertIn(f"-QuestQuality={quality}" if quality else "-game", editor)

    def test_a_playtest_opens_the_window_of_its_own_settings_file(self):
        self.assertIn("-windowed -ResX=1600 -ResY=900", self.play("--debug")[1])
        named = self.play("--debug", "-GameUserSettingsINI=Settings.ini")[1]
        self.assertNotIn("-windowed", named)
        self.assertNotIn("-ResX", named)

    def test_verified_launches_reuse_only_their_own_prerequisites(self):
        project = str(self.root / "Unreal/Quest.uproject")
        for options, prepared, compiler, art, rust in (
                (("--check",), project, False, True, False),
                (("--debug", "-QuestDrive=test"), project, False, False, True),
                (("--debug", "-QuestDrive=test"), "other", True, True, True),
                (("--debug",), project, True, True, True)):
            with self.subTest(options=options, prepared=prepared):
                result, editor, calls = self.play(*options, QUEST_CHECK_PROJECT=prepared)
                self.assertEqual(result.returncode, 0, result.stdout)
                self.assertEqual(str(self.compiler) in calls, compiler)
                self.assertEqual("build_art.py" in calls, art)
                self.assertEqual(str(self.cargo) in calls, rust)
                self.assertNotIn("QUEST_CHECK_PROJECT=", editor)
                self.assertNotIn("QUEST_PERSONAL_SAVE=", editor)
                if options[0] == "--debug":
                    self.assertIn("--features playtest", calls)
                    self.assertIn("QUEST_DEBUG=1", editor)

    def test_checks_and_reviews_ignore_them(self):
        for options in (("--check",), ("--smooth", "--screenshots"), ("--smooth", "--motion")):
            editor = self.play(*options)[1]
            self.assertIn("-windowed -ResX=1600 -ResY=900", editor, options)
            self.assertIn("-QuestQuality=Smooth", editor, options)
            self.assertNotIn("-ExecCmds", editor, options)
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

    def test_session_marker_cannot_pass_with_missing_or_stale_captures(self):
        self.program(self.editor, 'print(os.environ["EDITOR_SAYS"])')
        folder = self.root / "Unreal/Saved/Screenshots" / host.EDITOR_FOLDER
        folder.mkdir(parents=True)
        for stale in (False, True):
            if stale:
                for name in ("Field", "Panel"):
                    (folder / f"Live-{name}.png").write_bytes(b"old")
            with self.subTest(stale=stale):
                self.assertNotEqual(0, self.play("--check")[0].returncode)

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
        self.program(self.editor, CAPTURES + f"import os, subprocess\nprint({FINISHED!r}, flush=True)\n"
                                  f"subprocess.Popen([sys.executable, '-X', 'utf8', '-c', {helper!r}, str(os.getpid())])")
        start = time.monotonic()
        self.assertEqual(0, self.play("--check")[0].returncode)
        self.assertLess(time.monotonic() - start, 15)


if __name__ == "__main__":
    unittest.main()
