"""Watch the checker fail. Uses scratch repositories, no build, network access or player data."""
import _thread
import contextlib
from dataclasses import replace
import importlib.util
import io
import json
import os
from pathlib import Path
import re
import shutil
import signal
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

import check_strikes
import check_syntax

# The film has a verify.py too, which test_departure.py has already imported.
spec = importlib.util.spec_from_file_location("quest_verify", Path(__file__).with_name("verify.py"))
verify = sys.modules[spec.name] = importlib.util.module_from_spec(spec)
spec.loader.exec_module(verify)

ZERO = "0" * 40


def script(name, code, tier="fast", **fields):
    return verify.Check(name, tier, (sys.executable, "-c", code), "A test.", f"Repair {name}.", **fields)


class Scratch(unittest.TestCase):
    checks = ()

    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name).resolve()
        config = patch.multiple(verify, REPO=self.root, LOGS=self.root / "Unreal/Saved/Checks",
                                CHECKS=self.checks)
        config.start()
        self.addCleanup(config.stop)
        self.addCleanup(verify.find.cache_clear)
        verify.find.cache_clear()

    def call(self, function, *args, **options):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            status = function(*args, **options)
        return status, out.getvalue()


class ResultTests(Scratch):
    def results(self, *checks, **options):
        with patch.object(verify, "CHECKS", checks):
            status, output = self.call(verify.verify, "test", checks, as_json=True, **options)
        report = json.loads(output)
        return status, report["status"], {c["name"]: (c["status"], c["detail"]) for c in report["checks"]}

    def test_failure_fails_the_run_and_the_rest_still_report(self):
        checks = (script("bad", "print('the reason'); raise SystemExit(3)"), script("good", "print('fine')"))
        with patch.object(verify, "CHECKS", checks):
            status, output = self.call(verify.main, ["fast"])
        self.assertEqual(status, 1)
        for text in ("FAIL  bad", "exit status 3", "| the reason", "Repair bad.", "PASS  good", "FAILED fast"):
            self.assertIn(text, output)
        self.assertEqual((verify.LOGS / "bad.log").read_text(), "the reason\n")

    def test_missing_program_is_a_failure(self):
        check = replace(script("gone", ""), command=("/nonexistent/tool",))
        self.assertEqual(self.results(check)[0], 1)

    def test_skip_is_never_a_pass(self):
        checks = (script("good", ""), script("away", "", needs=("unreal",)))
        with patch.object(verify, "CHECKS", checks), patch.object(verify, "BUILD", self.root / "none"):
            status, output = self.call(verify.main, ["fast"])
            self.assertEqual(status, 0)
            self.assertIn("SKIP  away", output)
            self.assertIn("UE_ROOT", output)
            self.assertIn("INCOMPLETE fast", output)
            self.assertNotIn("PASSED", output)
            status, output = self.call(verify.main, ["--strict", "fast"])
        self.assertEqual(status, 1)
        self.assertIn("FAILED fast", output)

    def test_a_check_that_left_something_out_is_not_a_pass(self):
        checks = (script("part", "print('fine')\nprint('NOT CHECKED: the history is shallow')"),)
        for strict, status, word in ((False, 0, "INCOMPLETE"), (True, 1, "FAILED")):
            result = self.results(*checks, strict=strict)
            self.assertEqual(result, (status, word, {"part": ("SKIP", "the history is shallow")}))

    def test_exit_zero_without_the_completion_line_fails(self):
        # The Mac editor does this when a session fails to start.
        check = script("smoke", "print('Quest live session')", expect="session reached", editor=True)
        self.assertEqual(self.results(check)[2]["smoke"][0], "FAIL")

    def test_presentation_error_fails_a_completed_session(self):
        code = "print('LogJson: Warning: lost field\\nsession reached')"
        for editor, expected in ((True, "FAIL"), (False, "PASS")):
            check = script("smoke", code, expect="session reached", editor=editor)
            self.assertEqual(self.results(check)[2]["smoke"][0], expected)

    def test_old_log_cannot_pass(self):
        verify.LOGS.mkdir(parents=True)
        log = verify.LOGS / "smoke.log"
        log.write_text("session reached")
        self.assertEqual(self.results(script("smoke", "", expect="session reached"))[0], 1)
        log.write_text("session reached")
        with patch.object(verify, "BUILD", self.root / "none"):
            self.results(script("smoke", "", needs=("unreal",)))
        self.assertFalse(log.exists())

    def test_broken_build_leaves_nothing_to_test(self):
        status, _, results = self.results(script("library", "raise SystemExit(1)"),
                                          script("session", "", after=("library",)))
        self.assertEqual(status, 1)
        self.assertEqual(results["session"], ("SKIP", "library did not pass"))

    def test_hung_check_ends_with_its_children(self):
        code = ("import subprocess, sys, time\n"
                "child = subprocess.Popen([sys.executable, '-c', 'import time; time.sleep(60)'])\n"
                "print(child.pid, flush=True)\ntime.sleep(60)")
        status, _, results = self.results(script("slow", code, timeout=2))
        self.assertEqual((status, results["slow"]), (1, ("FAIL", "no result after 2 s")))
        child = int((verify.LOGS / "slow.log").read_text())
        if os.name == "nt":
            rows = subprocess.check_output(["tasklist", "/FI", f"PID eq {child}", "/FO", "CSV", "/NH"])
            self.assertNotIn(f'"{child}"'.encode(), rows)
        else:
            state = subprocess.run(["ps", "-o", "stat=", "-p", str(child)], text=True, stdout=subprocess.PIPE)
            self.assertIn(state.stdout.strip()[:1], ("", "Z"))

    def test_interrupt_starts_nothing_else(self):
        self.addCleanup(verify.interrupted.clear)

        # os.kill(parent, SIGINT) terminates the entire test runner on Windows.
        class InterruptOnStart(set):
            def add(self, process):
                super().add(process)
                if os.name == "nt":
                    _thread.interrupt_main()
                else:
                    os.kill(os.getpid(), signal.SIGINT)

        # Either one can take the only turn first. The other must never start.
        checks = tuple(script(name, "import time; time.sleep(10)", heavy=True) for name in ("one", "other"))
        running = InterruptOnStart()
        with patch.object(verify, "running", running), self.assertRaises(KeyboardInterrupt):
            self.call(verify.verify, "test", checks)
        self.assertEqual(len(list(verify.LOGS.glob("*.log"))), 1)
        self.assertFalse(running)

    def test_checks_never_see_personal_saves_or_hook_state(self):
        personal = {name: "/personal" for name in (
            "QUEST_DIR", "QUEST_CLI_DIR", "QUEST_TERMINAL_ROOT", "QUEST_UNREAL_SAVE", "QUEST_UNREAL_ROSTER",
            "QUEST_IMPORT_SOURCE", "QUEST_IMPORT_REVIEW", "QUEST_ACT2", "GIT_DIR", "GIT_INDEX_FILE", "SDKROOT")}
        home = self.root / "personal"
        with patch.dict(os.environ, dict(personal, HOME=str(home), USERPROFILE=str(home),
                                         CARGO_HOME="", RUSTUP_HOME="/rust")):
            self.results(script("env", "import json, os; print(json.dumps(dict(os.environ)))"))
        env = json.loads((verify.LOGS / "env.log").read_text())
        self.assertEqual({k for k in env if k.startswith(("QUEST_", "GIT_"))}, {"QUEST_DIR", "QUEST_CLI_DIR"})
        self.assertFalse([k for k in ("HOME", "QUEST_DIR", "QUEST_CLI_DIR") if env[k].startswith(str(home))])
        if os.name == "nt":
            self.assertEqual(env["USERPROFILE"], env["HOME"])
        self.assertNotIn("SDKROOT", env)
        self.assertEqual((env["CARGO_HOME"], env["RUSTUP_HOME"]), (str(home / ".cargo"), "/rust"))

    def test_writing_to_the_terminal_save_fails(self):
        status, _, results = self.results(script("leak", "import pathlib; (pathlib.Path.home() / '.quest').mkdir()"))
        self.assertEqual((status, results["leak"][1]), (1, "it wrote to ~/.quest"))


class WindowsToolsTests(unittest.TestCase):
    def test_git_bash_and_visual_studio_clang_outside_path(self):
        with TemporaryDirectory() as temp:
            programs = Path(temp)
            git = programs / "Git/cmd/git.exe"
            bash = programs / "Git/bin/bash.exe"
            locator = programs / "Microsoft Visual Studio/Installer/vswhere.exe"
            clang = programs / "Visual Studio/bin/clang++.exe"
            for path in (git, bash, locator, clang):
                path.parent.mkdir(parents=True, exist_ok=True)
                path.touch()
            env = {"PATH": str(git.parent), "ProgramFiles(x86)": temp}
            with patch.dict(os.environ, env, clear=True), \
                    patch.object(shutil, "which", side_effect={"git": str(git)}.get), \
                    patch.object(subprocess, "run", return_value=subprocess.CompletedProcess([], 0, f"{clang}\n")):
                verify.windows_tools()
                self.assertEqual(os.environ["PATH"].split(os.pathsep)[0], str(bash.parent))
                self.assertEqual(os.environ["CXX"], str(clang))
                self.assertEqual(os.environ["PYTHONUTF8"], "1")

    def test_windows_tools_keep_an_explicit_compiler(self):
        with patch.dict(os.environ, CXX="custom"), patch.object(shutil, "which", return_value=None):
            verify.windows_tools()
            self.assertEqual(os.environ["CXX"], "custom")


class RegistryTests(unittest.TestCase):
    def test_entries_are_complete(self):
        names = [c.name for c in verify.CHECKS]
        self.assertEqual(len(names), len(set(names)))
        for index, check in enumerate(verify.CHECKS):
            with self.subTest(check=check.name):
                self.assertIn(check.tier, ("fast", "core", "engine"))
                self.assertTrue(check.proves and check.fix)
                self.assertLessEqual(set(check.needs), set(verify.TOOLS))
                self.assertLessEqual(set(check.after), set(names[:index]))

    def test_core_includes_fast_and_a_selection_includes_what_it_reads(self):
        self.assertLess({c.name for c in verify.tier("fast")}, {c.name for c in verify.tier("core")})
        self.assertEqual([c.name for c in verify.only(["session"])], ["library", "session"])

    def test_sessions_load_the_output_of_their_prerequisite_without_rebuilding(self):
        for name, build, profile in (("session", "library", "debug"), ("session-release", "release", "release")):
            with self.subTest(profile=profile):
                compile_check, session = verify.only([name])
                self.assertEqual(compile_check.name, build)
                command = compile_check.command
                target = verify.REPO / command[command.index("--target-dir") + 1]
                self.assertEqual("--release" in command, profile == "release")
                self.assertIn("--library", session.command)
                library = Path(session.command[session.command.index("--library") + 1])
                self.assertEqual(library.parent, target / profile)
                self.assertTrue(library.is_absolute())

    def test_compile_is_the_launcher_build(self):
        launcher = (verify.REPO / "Unreal/play.sh").read_text().replace("\\\n", " ")
        line = re.search(r'Mac/Build\.sh" (QuestEditor .*)', launcher).group(1)
        compile_args = verify.by_name("compile").command[1:]
        self.assertEqual([a for a in line.split() if "-Project" not in a],
                         [a for a in compile_args if "-Project" not in a])


class SyntaxTests(unittest.TestCase):
    def test_newer_python_is_rejected(self):
        for source in ("zip(a, b, strict=True)", "match a:\n    case 1: pass", "def f(a: int | None): pass",
                       "def f() -> int | None: pass", "a: int | None = None", "def f(:"):
            with self.subTest(source=source):
                self.assertTrue(check_syntax.python_faults(source, "new.py"))
        later = "from __future__ import annotations\ndef f(a: int | None) -> dict[str, int]: return a | 1"
        self.assertEqual(check_syntax.python_faults(later, "old.py"), [])

    def test_unequal_rows_still_fail_without_strict_zip(self):
        self.assertEqual(list(check_strikes.pairs("ab", [1, 2])), [("a", 1), ("b", 2)])
        for left, right in (("ab", [1]), ("a", [1, 2])):
            with self.assertRaises(ValueError):
                check_strikes.pairs(left, right)


class GitTests(Scratch):
    checks = (script("unit", "", "core"), script("compile", "", "engine"), script("smoke", "", "engine"))

    def git(self, *args, cwd=None):
        return subprocess.run(["git", "-c", "user.name=Test", "-c", "user.email=test@example.com", "-c",
                               "commit.gpgsign=false", "-c", "core.hooksPath=/dev/null", *args],
                              cwd=cwd or self.root, env=verify.clean_environment(), check=True, text=True,
                              stdout=subprocess.PIPE, stderr=subprocess.DEVNULL).stdout.strip()

    def write(self, name, text):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text)

    def commit(self):
        self.git("add", "-A")
        self.git("commit", "-qm", "test")
        return self.git("rev-parse", "HEAD")

    @classmethod
    def setUpClass(cls):
        # Every test starts from a copy. Building it takes most of the time.
        temp = TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        case = cls()
        case.root = cls.template = Path(temp.name).resolve() / "repo"
        case.write(".gitignore", "Saved/\n")
        for name in ("Source/Game.cpp", "Config/Game.ini", "Quest.uproject", "Bridge/lib.rs", "notes.md"):
            case.write("Unreal/" + name, "first")
        case.write("QuestCore/rules.rs", "first")
        core = case.root / "QuestCore"
        for folder in (case.root, core):
            case.git("init", "-q", cwd=folder)
        case.git("add", "-A", cwd=core)
        case.git("commit", "-qm", "rules", cwd=core)
        cls.base = case.commit()
        case.git("update-ref", "refs/remotes/origin/main", cls.base)

    def setUp(self):
        super().setUp()
        shutil.copytree(self.template, self.root, dirs_exist_ok=True)
        self.core = self.root / "QuestCore"
        installed = patch.object(verify, "BUILD", self.root / "Unreal/Quest.uproject")
        installed.start()
        self.addCleanup(installed.stop)

    def engine(self, *names):
        """Pass the named engine checks for the files on disk."""
        return self.call(verify.main, [word for name in names for word in ("--only", name)])

    def push(self, new, old=ZERO, ref="refs/heads/work"):
        return self.call(verify.pre_push, "origin", [f"{ref} {new} {ref} {old}"])

    def test_receipt_follows_every_engine_input(self):
        self.engine("compile", "smoke")
        self.assertEqual(self.call(verify.receipt, "HEAD")[0], 0)
        for name in ("Source/Game.cpp", "Source/New.cpp", "Config/Game.ini", "Quest.uproject", "Bridge/lib.rs"):
            path = self.root / "Unreal" / name
            old = path.read_text() if path.exists() else None
            with self.subTest(changed=name):
                path.write_text("second")
                self.assertEqual(self.call(verify.receipt, None)[0], 1)
                self.assertEqual(self.call(verify.receipt, "HEAD")[0], 0)
            path.write_text(old) if old else path.unlink()
        self.write("Unreal/notes.md", "second")
        self.assertEqual(self.call(verify.receipt, None)[0], 0)

    def test_a_guide_beside_the_bridge_is_not_an_engine_input(self):
        self.engine("compile", "smoke")
        self.write("Unreal/Bridge/AGENTS.md", "second")
        self.assertEqual(self.call(verify.receipt, None)[0], 0)
        commit = self.commit()
        (verify.LOGS / "engine.json").unlink()
        status, output = self.push(commit)
        self.assertEqual(status, 0)
        self.assertNotIn("engine inputs", output)

    def test_receipt_for_edits_covers_only_the_commit_that_holds_them(self):
        self.write("Unreal/Source/Game.cpp", "second")
        self.engine("compile", "smoke")
        self.assertEqual(self.call(verify.receipt, "HEAD")[0], 1)
        self.assertEqual(self.git("diff", "--cached", "--name-only"), "")
        self.commit()
        self.assertEqual(self.call(verify.receipt, "HEAD")[0], 0)

    def test_receipt_follows_the_pin_and_refuses_edited_rules(self):
        self.engine("compile", "smoke")
        self.write("QuestCore/rules.rs", "second")
        self.assertEqual(self.call(verify.receipt, None)[0], 1)
        self.assertIn("No receipt written", self.engine("compile")[1])
        self.git("commit", "-qam", "rules", cwd=self.core)
        self.assertEqual(self.call(verify.receipt, None)[0], 1)
        self.commit()
        self.assertEqual(self.call(verify.receipt, "HEAD")[0], 1)

    def test_later_failure_and_edits_during_a_run_leave_no_receipt(self):
        self.engine("compile", "smoke")
        broken = (self.checks[0], script("compile", "raise SystemExit(1)", "engine"), self.checks[2])
        with patch.object(verify, "CHECKS", broken):
            self.engine("compile")
        self.assertEqual(set(verify.covered(verify.disk_inputs())), {"smoke"})
        (verify.LOGS / "engine.json").unlink()
        busy = script("compile", "open('Unreal/Source/Game.cpp', 'w').write('second')", "engine")
        with patch.object(verify, "CHECKS", (busy,)):
            self.assertIn("No receipt written", self.engine("compile")[1])
        self.assertFalse((verify.LOGS / "engine.json").exists())

    def test_push_of_nothing_new_runs_nothing(self):
        self.git("tag", "-a", "old", "-m", "old", self.base)
        self.write("Unreal/Source/Game.cpp", "unfinished")
        for new, ref in ((ZERO, "refs/heads/gone"), (self.base, "refs/heads/new"),
                         (self.git("rev-parse", "old"), "refs/tags/old")):
            with self.subTest(ref=ref):
                status, output = self.push(new, ref=ref)
                self.assertEqual(status, 0)
                self.assertIn("Nothing new", output)
        self.assertEqual(self.call(verify.pre_push, "origin", [])[0], 0)

    def test_push_checks_the_commit_not_whatever_is_on_disk(self):
        self.write("Unreal/notes.md", "second")
        commit = self.commit()
        self.assertEqual(self.push(commit)[0], 0)
        self.write("Unreal/notes.md", "third")
        self.assertIn("BLOCKED  The files on disk differ", self.push(commit)[1])
        self.git("checkout", "-q", "--", ".")
        self.write("Unreal/Forgotten.cpp", "")
        status, output = self.push(commit)
        self.assertEqual(status, 1)
        self.assertIn("Forgotten.cpp", output)
        (self.root / "Unreal/Forgotten.cpp").unlink()
        self.git("checkout", "-q", self.base)
        self.assertIn("not checked out here", self.push(commit)[1])

    def test_failed_check_blocks_a_push(self):
        self.write("Unreal/notes.md", "second")
        commit = self.commit()
        with patch.object(verify, "CHECKS", (script("unit", "raise SystemExit(1)", "core"),)):
            self.assertEqual(self.push(commit)[0], 1)

    def test_engine_change_needs_a_compile_and_warns_without_a_smoke_test(self):
        self.write("Unreal/Source/Game.cpp", "second")
        engine = self.commit()
        # A tag, a new branch and an update all publish the change.
        self.git("tag", "-a", "next", "-m", "next")
        for new, old, ref in ((engine, ZERO, "refs/heads/work"), (engine, self.base, "refs/heads/main"),
                              (self.git("rev-parse", "next"), ZERO, "refs/tags/next")):
            with self.subTest(ref=ref):
                status, output = self.push(new, old, ref)
                self.assertEqual(status, 1)
                self.assertIn("no record that its C++ compiles", output)
        # A later commit that only edits notes doesn't hide the unpublished change.
        self.write("Unreal/notes.md", "second")
        commit = self.commit()
        self.assertEqual(self.push(commit)[0], 1)
        self.engine("compile")
        status, output = self.push(commit)
        self.assertEqual(status, 0)
        self.assertIn("NOT VERIFIED in Unreal: smoke", output)
        self.engine("smoke")
        self.assertNotIn("WARNING", self.push(commit)[1])
        # Once the change is on the remote, a notes commit needs nothing more.
        self.git("update-ref", "refs/remotes/origin/work", engine)
        (verify.LOGS / "engine.json").unlink()
        self.assertEqual(self.push(commit, engine)[0], 0)

    def test_push_without_unreal_says_that_nothing_compiled(self):
        self.write("Unreal/Source/Game.cpp", "second")
        commit = self.commit()
        with patch.object(verify, "BUILD", self.root / "none"):
            status, output = self.push(commit)
        self.assertEqual(status, 0)
        self.assertIn("Nothing has compiled the C++", output)


if __name__ == "__main__":
    unittest.main()
