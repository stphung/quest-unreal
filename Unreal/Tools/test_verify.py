"""Watch the checker fail. Uses scratch repositories, no build, network access or player data."""
import _thread
from concurrent.futures import Future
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
import threading
import time
import unittest
from unittest.mock import Mock, patch

import art_cache
import check_strikes
import check_syntax
import host
from test_host import gone

# The film has a verify.py too, which test_departure.py has already imported.
spec = importlib.util.spec_from_file_location("quest_verify", Path(__file__).with_name("verify.py"))
verify = sys.modules[spec.name] = importlib.util.module_from_spec(spec)
spec.loader.exec_module(verify)

ZERO = "0" * 40
REGISTRY = verify.CHECKS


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
    fabrics = next(c for c in verify.CHECKS if c.name == "fabric-pattern")

    def editor_cleanup(self, code, locks, filename="CrashReportClient.log", winerror=32, editor=True):
        folder = TemporaryDirectory(dir=self.root)
        home = Path(folder.name)
        check = script(home.name, code, needs=("unreal",) if editor else (), editor=editor, expect="done")
        log = home / "AppData/Local/CrashReportClient/Saved/Logs" / filename
        cleanup = folder.cleanup
        self.addCleanup(cleanup)
        attempts = 0

        # Simulate the initial failure during tree removal and subsequent
        # attempts on the file itself. The child and its output are real.
        def remove(path=log, *, missing_ok=False):
            nonlocal attempts
            self.assertEqual(path, log)
            attempts += 1
            if attempts <= locks:
                error = PermissionError(13, "busy", str(log))
                error.winerror = winerror
                raise error
            if attempts == 1:
                cleanup()

        folder.cleanup = remove
        with patch.multiple(verify, TemporaryDirectory=Mock(return_value=folder), find=Mock(return_value=True)), \
                patch.multiple(host, WINDOWS=True, apart=Mock(return_value={}), check_scratch=Mock(return_value=None)), \
                patch.object(host, "time", create=True) as clock, patch.object(Path, "unlink", autospec=True, side_effect=remove):
            result = verify.run(check, [])
        self.assertEqual(clock.sleep.call_count, attempts - 1)
        self.assertEqual(home.exists(), attempts <= locks)
        return result, attempts

    def test_editor_cleanup_does_not_rerun_the_child(self):
        for locks in (0, 2):
            count = self.root / f"runs{locks}"
            code = f"with open({str(count)!r}, 'a') as f: f.write('x')\nprint('done')"
            result, attempts = self.editor_cleanup(code, locks)
            self.assertEqual((result.status, result.detail, attempts), ("PASS", "done", locks + 1))
            self.assertEqual(count.read_text(), "x")

    def test_numbered_crash_reporter_log_after_multiple_editor_runs(self):
        result, attempts = self.editor_cleanup("print('done')", 2, filename="CrashReportClient_2.log")
        self.assertEqual((result.status, attempts), ("PASS", 3))

    def test_persistent_lock_keeps_the_check_diagnostics(self):
        for code, reason in (("print('done')", "busy"), ("print('early')", "never matched"),
                             ("print('LogJson: Warning: lost field'); raise SystemExit(3)", "exit status 3")):
            result, attempts = self.editor_cleanup(code, 100)
            self.assertEqual(result.status, "FAIL")
            self.assertIn(reason, result.detail)
            self.assertIn("CrashReportClient.log", result.detail)
            self.assertEqual(attempts, 31)
            self.assertTrue(result.tail)
            if "lost field" in code:
                self.assertIn("1 presentation errors", result.detail)
                self.assertIn("LogJson: Warning: lost field", result.tail)

    def test_other_cleanup_errors_fail_without_waiting(self):
        for options in (dict(filename="other.log"), dict(filename="sub/CrashReportClient.log"),
                        dict(filename="CrashReportClient_old.log"), dict(filename="sub/CrashReportClient_2.log"),
                        dict(winerror=5), dict(editor=False)):
            result, attempts = self.editor_cleanup("print('done')", 1, **options)
            self.assertEqual((result.status, attempts), ("FAIL", 1))
            self.assertIn("busy", result.detail)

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

    @staticmethod
    def report(paths):
        return dict(succeeded=len(paths), succeededWithWarnings=0, failed=0, notRun=0, inProcess=0,
                    tests=[dict(fullTestPath=path, testDisplayName=path.split(".")[-1], state="Success", errors=0)
                           for path in paths])

    def test_controller_report_must_match_the_run(self):
        path = "Quest.Environment.Fabrics"
        target = f"Name={{Fabrics}} Path={{{path}}}"
        output = (f"LogAutomationController: Display: Test Started. {target}\n"
                  f"LogAutomationController: Display: Test Completed. Result={{Success}} {target}\n")
        report = self.root / "index.json"
        good = self.report([path])
        row = good["tests"][0]
        for data in (self.report([]), self.report([path, path]), self.report(["Quest.Environment.Woodland"]),
                     dict(good, failed=1), dict(good, inProcess=1), dict(good, notRun=1),
                     *(dict(good, tests=[dict(row, **change)]) for change in
                       (dict(errors=1), dict(state="Fail"), dict(state="Skipped"), dict(testDisplayName="Another"))),
                     {}, None, "broken"):
            report.write_text(json.dumps(data), encoding="utf-8-sig")
            with self.subTest(data=data):
                self.assertTrue(verify.automation_errors([path], output, report))
        report.write_text(json.dumps(good), encoding="utf-8-sig")
        self.assertEqual([], verify.automation_errors([path], output, report))
        # A valid old report and fresh log must not satisfy a new invocation.
        command = (sys.executable, "-c", f"print({output!r}); print('**** TEST COMPLETE. EXIT CODE: 0 ****')")
        child = replace(self.fabrics, command=command, automation=(path,), needs=(), after=())
        self.assertIn("invalid automation report", self.results(child)[2][child.name][1])

    def test_editor_registration(self):
        source = Path(__file__).resolve().parents[1] / "Source/Quest"
        registered = [name for file in source.glob("*.cpp")
                      for name in re.findall(r'IMPLEMENT_\w+_AUTOMATION_TEST\(\w+,\s*"(Quest\.[^"]+)"',
                                             file.read_text(encoding="utf-8"))]
        # NameEntry needs the client viewport and a disposable account.
        self.assertCountEqual(registered, [*verify.EDITOR_PATHS, "Quest.Input.NameEntry"])

    def test_fabrics_requires_clean_start_execution_success_and_exit(self):
        check = self.fabrics
        target = "Name={Fabrics} Path={Quest.Environment.Fabrics}"
        start = f"LogAutomationController: Display: Test Started. {target}\n"
        done = f"LogAutomationController: Display: Test Completed. Result={{Success}} {target}"
        error = "LogMacTextInputMethodSystem: Error: Activating a context failed when its window couldn't be found.\n"
        scenes = [(start + done).replace("Environment.Fabrics", f"Scenes.{name}").replace("Fabrics", name)
                  for name in ("Sequencer", "Preview", "Owners", "Road", "Deep")]
        surfaces = [(start + done).replace("Fabrics", name)
                    for name in ("SharedSteel", "Survey", "Soulforge", "StoneRelief", "FlurryStream", "ReachStream", "LoomSurfaces",
                                 "DungeonSurfaces", "TombSurfaces",
                                 "HavenSurfaces", "ChallengeSurfaces", "WinterSurfaces", "SkySurfaces", "ReefSurfaces",
                                 "FurnaceSurfaces", "PrismSurfaces", "FractureSurfaces", "Woodland", "GroveSurfaces",
                                 "FishingPier", "Lakeside", "GaleSurfaces", "WindHistory", "FishingWater", "FishingScenery")]
        hud = (start + done).replace("Environment.Fabrics", "HUD.MainQuest").replace("Fabrics", "MainQuest")
        audio = [(start + done).replace("Environment.Fabrics", f"Audio.{name}").replace("Fabrics", name)
                 for name in ("FieldEvents", "Interface", "Score", "Mix", "SliderCue")]
        streaming = (start + done).replace("Environment.Fabrics", "Assets.Streaming").replace("Fabrics", "Streaming")
        graphics = [(start + done).replace("Environment.Fabrics", f"Graphics.{name}").replace("Fabrics", name)
                    for name in ("Recommendation", "Sample", "Output")]
        clearance = (start + done).replace("Environment.Fabrics", "Motion.Clearance").replace("Fabrics", "Clearance")
        required = surfaces + audio + graphics + scenes + [streaming, clearance]
        others = "".join(required) + hud
        # Exercise the real process, status and report boundary.
        writer = self.root / "controller.py"
        writer.write_text("import pathlib,sys\n"
                          "folder = pathlib.Path(sys.argv[-1].split('=', 1)[1])\n"
                          f"(folder / 'index.json').write_text({json.dumps(self.report(check.automation))!r})\n"
                          "print(sys.argv[1])\nprint('**** TEST COMPLETE. EXIT CODE: 0 ****')\n"
                          "sys.exit(int(sys.argv[2]))\n")
        for output, code, expected in (
            (start + done + others, 0, "PASS"),
            (others + start + done, 0, "PASS"),
            (start + done + start + done + others, 0, "FAIL"),
            (start + done + others + done.replace("Success", "Skipped"), 0, "FAIL"),
            (start + done + others + error, 0, "FAIL"),
            (start + done, 0, "FAIL"),
            (start + done + "".join(surfaces), 0, "FAIL"),
            (start + done + others.replace("Scenes.Owners", "Scenes.Other"), 0, "FAIL"),
            (start + done + others.replace(hud, ""), 0, "FAIL"),
            (others, 0, "FAIL"),
            *((start + done + others.replace(test, ""), 0, "FAIL") for test in required),
            *((start + done + others.replace(test, test.replace("Success", "Fail")), 0, "FAIL") for test in required),
            (error + start + done + others, 0, "FAIL"),
            (done + others, 0, "FAIL"),
            (start + others, 0, "FAIL"),
            (start + done.replace("Success", "Fail") + others, 0, "FAIL"),
            (start + done.replace("Fabrics", "Other") + others, 0, "FAIL"),
            (start + done + others, 1, "FAIL"),
        ):
            with self.subTest(output=output, code=code):
                command = (sys.executable, "-S", str(writer), output, str(code))
                child = replace(check, command=command, needs=(), after=())
                self.assertEqual(self.results(child)[2][check.name][0], expected)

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

    def test_long_suites_start_first_but_report_in_registry_order(self):
        checks = (script("short", ""), script("tools", ""), script("tests", "", tier="core", heavy=True),
                  script("dependent", "", after=("short",)))
        started = []

        def run(check, earlier, start_after, slots):
            self.assertFalse(start_after)
            started.append(check.name)
            self.assertEqual([task.result().name for task in earlier], list(check.after))
            return verify.Result(check.name, verify.PASS, "")

        # A single worker makes the submission order observable without a timer.
        pool = verify.ThreadPoolExecutor(1)
        with patch.object(verify, "ThreadPoolExecutor", return_value=pool), patch.object(verify, "run", run):
            status, _, results = self.results(*checks)
        self.assertEqual(status, 0)
        self.assertCountEqual(started[:2], ["tests", "tools"])
        self.assertEqual(list(results), [check.name for check in checks])

    def test_blender_checks_run_together_and_keep_separate_results(self):
        checks = [script(name, "", heavy=True) for name in sorted(verify.BLENDER_ONLY)]
        meeting = threading.Barrier(len(checks), timeout=5)

        def fit(check, log):
            log.write_text(check.name)
            meeting.wait()
            return [], check.name, ()

        with patch.dict(os.environ, QUEST_BLENDER_JOBS="4"), \
                patch.object(host, "capacity", return_value=host.Capacity(4, 12, 8)), \
                patch.object(verify, "execute", fit):
            status, _, results = self.results(*checks)
        self.assertEqual(status, 0)
        self.assertEqual(results, {c.name: ("PASS", c.name) for c in checks})

    def test_blender_can_share_with_only_one_rust_build(self):
        engine = [c for c in REGISTRY if c.heavy and c.tier == "engine"]
        self.assertEqual(verify.BLENDER_ONLY, {c.name for c in engine if c.needs == ("blender",)})
        self.assertEqual(verify.RUST_ONLY, {c.name for c in engine if c.needs in
                                           (("rust", "questcore"), ("rust", "questcore", "links"))})
        with patch.dict(os.environ, QUEST_BLENDER_JOBS="4"), \
                patch.object(host, "capacity", return_value=host.Capacity(12, 24, 12)):
            with verify.turn(script("ascent", "", heavy=True)):
                self.assertTrue(verify.can_start("surface"))
                for other in ("deep-library", "release", "replay-frames", "compile", "smoke", "assets"):
                    self.assertFalse(verify.can_start(other), other)

    def test_replay_prepares_beside_blender_but_draws_alone(self):
        checks = [script("replay-frames", "", heavy=True), script("surface", "", heavy=True),
                  script("replay", "", heavy=True, after=("replay-frames",))]
        meeting = threading.Barrier(2, timeout=5)

        def observe(check, log):
            log.write_text(check.name)
            if check.name == "replay":
                self.assertEqual(verify.active_heavy, {"replay"})
            else:
                meeting.wait()
            return [], check.name, ()

        with patch.dict(os.environ, QUEST_BLENDER_JOBS="2"), \
                patch.object(host, "capacity", return_value=host.Capacity(8, 12, 8)), \
                patch.object(verify, "execute", observe):
            self.assertEqual(self.results(*checks)[0], 0)

    def test_fitting_studies_can_finish_during_build_smoke_and_validation(self):
        with patch.object(host, "MAC", True), patch.object(host, "capacity") as capacity, \
                patch.dict(os.environ, QUEST_BLENDER_JOBS="4", QUEST_ENGINE_WORKERS="2", QUEST_HEADLESS_GAMES="2"):
            capacity.return_value = host.Capacity(12, 24, 13)
            with verify.turn(script("surface", "", heavy=True)), verify.turn(script("rowan-surface", "", heavy=True)):
                for name in ("compile", "smoke", "assets", "fabric-pattern"):
                    self.assertTrue(verify.can_start(name))
                for name in ("replay", "controller", "scenes", "hero-motion", "arms", "departures"):
                    self.assertFalse(verify.can_start(name))
                with verify.turn(script("assets", "", heavy=True)):
                    self.assertTrue(verify.can_start("fabric-pattern"))
                    self.assertFalse(verify.can_start("smoke"))
                    with patch.dict(os.environ, QUEST_HEADLESS_GAMES="1"):
                        self.assertFalse(verify.can_start("fabric-pattern"))
                with patch.dict(os.environ, QUEST_BLENDER_JOBS="2"):
                    self.assertFalse(verify.can_start("compile"))
                with patch.dict(os.environ, QUEST_ENGINE_WORKERS="1"):
                    self.assertFalse(verify.can_start("smoke"))
                capacity.return_value = host.Capacity(12, 24, 11)
                self.assertFalse(verify.can_start("smoke"))

    def test_both_validators_can_start_while_rust_and_both_fittings_finish(self):
        checks = [script("replay-frames", "", heavy=True), script("release", "", heavy=True),
                  script("compile", "", heavy=True), script("smoke", "", heavy=True, after=("compile", "release")),
                  script("assets", "", heavy=True, after=("smoke",)),
                  script("fabric-pattern", "", heavy=True, after=("compile",)),
                  script("surface", "", heavy=True), script("rowan-surface", "", heavy=True)]

        def observe(check, log):
            log.write_text(check.name)
            # Exercise the busy host case. With an idle host the routes
            # can legitimately go first with their own worker budget.
            if check.name == "surface":
                fitting.set()
            if check.name == "smoke":
                self.assertTrue(fitting.wait(5))
            if check.name == "replay-frames":
                self.assertTrue({"compile", "release"} <= completed)
            if check.name in verify.BACKGROUND | verify.HEADLESS_EDITORS | {"departures"}:
                together.wait()
            completed.add(check.name)
            return [], check.name, ()

        with patch.object(host, "MAC", True), patch.object(host, "capacity", return_value=host.Capacity(12, 24, 14)), \
                patch.dict(os.environ, QUEST_ENGINE_WORKERS="2", QUEST_HEADLESS_GAMES="2"), \
                patch.object(verify, "execute", observe):
            for count in (5, 6):
                with self.subTest(count=count):
                    os.environ["QUEST_BLENDER_JOBS"] = str(count)
                    if count == 6:
                        del os.environ["QUEST_HEADLESS_GAMES"]
                        checks.append(script("departures", "", heavy=True, after=("smoke",)))
                    fitting = threading.Event()
                    together = threading.Barrier(count, timeout=5)
                    completed = set()
                    self.assertEqual(self.results(*checks)[0], 0)

    def test_arm_game_can_use_a_freed_fitting_slot_with_both_validators(self):
        with patch.object(host, "MAC", True), patch.object(host, "capacity") as capacity, patch.dict(os.environ):
            os.environ.pop("QUEST_HEADLESS_GAMES", None)
            os.environ["QUEST_ENGINE_WORKERS"] = os.environ["QUEST_REPLAY_WORKERS"] = "1"
            os.environ["QUEST_BLENDER_JOBS"] = "5"
            capacity.return_value = host.Capacity(12, 24, 16)

            def arms():
                return next(c for c in verify.schedule_run(REGISTRY, {}) if c.name == "arms")

            self.assertFalse(arms().partner)
            os.environ["QUEST_ENGINE_WORKERS"] = "2"
            self.assertEqual((arms().partner, arms().start_after), ("assets", ("replay-frames",)))
            with patch.dict(os.environ, QUEST_HEADLESS_GAMES="2"):
                self.assertFalse(arms().partner)
            with patch.dict(os.environ, QUEST_REPLAY_WORKERS="2"):
                self.assertEqual(arms().partner, "assets")
            with patch.object(verify, "active_heavy", {"assets", "fabric-pattern", "surface"}) as active:
                self.assertTrue(verify.can_start("arms", "assets"))
                for other in ("replay-frames", "rowan-surface", "smoke", "replay"):
                    active.add(other)
                    self.assertFalse(verify.can_start("arms", "assets"))
                    active.remove(other)
                capacity.return_value = host.Capacity(12, 24, 8)
                self.assertFalse(verify.can_start("arms", "assets"))
                capacity.return_value = host.Capacity(12, 24, 10)
                active.remove("assets")
                self.assertFalse(verify.can_start("arms", "assets"))

    def test_departures_can_share_validation_before_the_take_is_ready(self):
        with patch.object(host, "MAC", True), patch.object(host, "capacity") as capacity, patch.dict(os.environ):
            os.environ.pop("QUEST_HEADLESS_GAMES", None)
            os.environ.update(QUEST_ENGINE_WORKERS="2", QUEST_REPLAY_WORKERS="1", QUEST_BLENDER_JOBS="6")
            capacity.return_value = host.Capacity(12, 24, 16)

            def route():
                return next(c for c in verify.schedule_run(REGISTRY, {}) if c.name == "departures")

            self.assertEqual((route().partner, route().start_after), ("assets", ()))
            with verify.turn(route()) as alone:
                self.assertFalse(alone.partner)
            for key, value, partner in (("QUEST_HEADLESS_GAMES", "1", ""), ("QUEST_ENGINE_WORKERS", "1", ""),
                                        ("QUEST_REPLAY_WORKERS", "2", "assets")):
                with patch.dict(os.environ, {key: value}):
                    self.assertEqual(route().partner, partner)
            with patch.object(verify, "active_heavy", verify.HEADLESS_EDITORS | verify.BACKGROUND) as active:
                self.assertTrue(verify.can_start("departures", "assets"))
                with patch.dict(os.environ, QUEST_BLENDER_JOBS="5"):
                    self.assertFalse(verify.can_start("departures", "assets"))
                capacity.return_value = host.Capacity(12, 24, 11)
                self.assertFalse(verify.can_start("departures", "assets"))
                active.difference_update({"replay-frames", "rowan-surface"})
                active.add("departures")
                self.assertTrue(verify.can_start("arms", "assets"))
                active.remove("assets")
                self.assertFalse(verify.can_start("arms", "assets"))
            # A quick smoke can unblock both validators before a fitting or
            # the Rust test process gets its first turn.
            capacity.return_value = host.Capacity(12, 24, 16)
            with patch.object(verify, "active_heavy", verify.HEADLESS_EDITORS | {"departures"}):
                for name in verify.BACKGROUND:
                    self.assertTrue(verify.can_start(name))
                self.assertFalse(verify.can_start("smoke"))

    def test_frame_preparation_keeps_a_thread_override_and_runs_even_if_the_editor_did_not_build(self):
        probe = "import os; print(os.environ['RUST_TEST_THREADS'])"
        with patch.object(host, "MAC", True), patch.object(host, "capacity", return_value=host.Capacity(12, 24, 14)), \
                patch.object(host, "refresh_mac_objects"), \
                patch.dict(os.environ, QUEST_ENGINE_WORKERS="2", QUEST_BLENDER_JOBS="5"):
            os.environ.pop("RUST_TEST_THREADS", None)
            for limit in ("4", "3"):
                checks = [script("replay-frames", probe, heavy=True, expect=limit), script("release", ""),
                          script("compile", "raise SystemExit(1)"), script("smoke", "", after=("compile", "release"))]
                status, _, results = self.results(*checks)
                self.assertEqual(status, 1)
                self.assertEqual(results["replay-frames"], ("PASS", limit))
                self.assertEqual(results["smoke"][0], "SKIP")
                os.environ["RUST_TEST_THREADS"] = "3"
            self.assertFalse(next(verify.schedule(checks[:1])).prepare_during_smoke)
            with patch.dict(os.environ, QUEST_ENGINE_WORKERS="1"):
                self.assertFalse(any(c.prepare_during_smoke for c in verify.schedule(checks)))

    def test_a_single_rehearsal_can_follow_a_failed_partner_without_blocking_the_other_game(self):
        probe = "import os; assert os.environ['QUEST_CHECK_USER_DIR']; print(os.environ['QUEST_HEADLESS_GAMES'])"
        execute = verify.execute
        with patch.object(host, "MAC", True), patch.object(host, "capacity", return_value=host.Capacity(12, 24, 14)), \
                patch.dict(os.environ, QUEST_ENGINE_WORKERS="2"), patch.object(verify, "find", return_value=True):
            os.environ.pop("QUEST_HEADLESS_GAMES", None)
            for slow, quick, next_up in (("hero-motion", "controller", "departures"), ("roster", "quit", "arms")):
                checks = [script(next_up, probe, heavy=True, needs=("art",), expect="1"),
                          script(slow, "", heavy=True), script(quick, "", heavy=True)]
                together = threading.Barrier(2, timeout=5)
                done = threading.Event()

                def observe(check, log):
                    if check.name == next_up:
                        try:
                            self.assertEqual(verify.active_heavy, {slow, next_up})
                            return execute(check, log)
                        finally:
                            done.set()
                    log.write_text(check.name)
                    together.wait()
                    if check.name == slow:
                        self.assertTrue(done.wait(5))
                        return [], check.name, ()
                    return ["failed"], "", ()

                with patch.object(verify, "execute", observe):
                    status, _, results = self.results(*checks)
                self.assertEqual(status, 1)
                self.assertEqual(results[next_up], ("PASS", "1"))
                self.assertEqual(results[slow][0], "PASS")
                self.assertEqual(results[quick][0], "FAIL")
                first = next(c for c in verify.schedule(checks) if c.name == next_up)
                with verify.turn(first) as alone:
                    self.assertFalse(alone.partner)
                with patch.dict(os.environ, QUEST_HEADLESS_GAMES="2"):
                    self.assertEqual(verify.game_groups({slow, quick, next_up}), [(slow, quick)])

    def test_only_the_replay_inherits_the_render_worker_limit(self):
        probe = "import os; print(os.environ.get('QUEST_REPLAY_WORKERS', 'unset'))"
        with patch.dict(os.environ), patch.object(verify, "find", return_value=True):
            os.environ.pop("QUEST_REPLAY_WORKERS", None)
            os.environ.pop("QUEST_ENGINE_WORKERS", None)
            for options, limit in (({}, "1"), ({"QUEST_ENGINE_WORKERS": "2"}, "2"),
                                   ({"QUEST_ENGINE_WORKERS": "2", "QUEST_REPLAY_WORKERS": "1"}, "1"),
                                   ({"QUEST_REPLAY_WORKERS": "2"}, "2")):
                checks = [script("replay", probe, needs=("art",), expect=limit),
                          script("hero-motion", probe, needs=("art",), expect="unset")]
                with patch.dict(os.environ, options):
                    self.assertEqual(self.results(*checks)[0], 0)

    def test_pair_only_selected_games_on_capable_macs_by_default(self):
        names = {"scenes", "window", "quit"}
        expected = [("scenes", "window")]
        with patch.object(host, "capacity") as capacity, patch.dict(os.environ), patch.object(host, "MAC", True):
            os.environ.pop("QUEST_ENGINE_WORKERS", None)
            capacity.return_value = host.Capacity(12, 24, 14)
            self.assertEqual(verify.game_groups(names), expected)
            self.assertFalse(verify.game_groups({"window"}))
            with patch.object(host, "MAC", False):
                self.assertFalse(verify.game_groups(names))
            with patch.dict(os.environ, QUEST_ENGINE_WORKERS="1"):
                self.assertFalse(verify.game_groups(names))
            for limits in (host.Capacity(10, 24, 18), host.Capacity(12, 16, 13), host.Capacity(12, 24, 11)):
                capacity.return_value = limits
                self.assertFalse(verify.game_groups(names))
                with patch.dict(os.environ, QUEST_ENGINE_WORKERS="2"):
                    self.assertEqual(verify.game_groups(names), expected if limits.available >= 12 else [])

    def test_preparation_and_both_replay_modes_schedule_each_game_once(self):
        engine = [c for c in REGISTRY if c.tier == "engine"]
        games = {"window", "roster", "quit", "scenes", "controller", "hero-motion", "replay"}
        setup = {c.name for c in engine if c.heavy and c.name not in games}
        with patch.object(host, "capacity") as capacity, patch.object(host, "MAC", True), patch.dict(os.environ):
            os.environ.update(QUEST_ENGINE_WORKERS="2", QUEST_BLENDER_JOBS="6")
            os.environ.pop("QUEST_HEADLESS_GAMES", None)
            # Use the actual memory reading after validation and after a standalone replay.
            for workers, start, ready, after, plan in (
                ("2", 16, 16, 13, "after-replay"), ("1", 14, 16, 16, "with-replay"),
                ("1", 16, 14, 13, "after-replay"), ("1", 16, 10, 10, ""), ("2", 15, 15, 11, ""),
            ):
                os.environ["QUEST_REPLAY_WORKERS"] = workers
                capacity.return_value = host.Capacity(12, 24, start)
                order = {}

                def complete(pool, check, earlier, start_after, slots):
                    self.assertTrue(set(check.after + check.start_after) <= order.keys(), check)
                    self.assertNotIn(check.name, order)
                    if check.name in games:
                        self.assertFalse(setup - order.keys(), check.name)
                    order[check.name] = check
                    if setup <= order.keys():
                        capacity.return_value = host.Capacity(12, 24, after if "replay" in order else ready)
                    future = Future()
                    future.set_result(verify.Result(check.name, verify.PASS, ""))
                    return future

                with patch.multiple(verify, submit=complete, disk_inputs=Mock(), record=Mock()), \
                        patch.object(host, "sponsor_zen", return_value=True) as sponsor:
                    self.assertEqual(self.call(verify.verify, "engine", engine)[0], 0)
                self.assertEqual(set(order), {c.name for c in engine})
                self.assertEqual(sponsor.call_count, int(bool(plan)))
                self.assertEqual({name for name, check in order.items() if check.shared_zen},
                                 {name for name in games if order[name].partner in verify.GAME_QUEUES})
                for name in games:
                    expected = "" if name == "replay" and plan != "with-replay" else plan
                    self.assertEqual(order[name].partner, expected, (workers, ready, after, name))
                for name in verify.HEADLESS_GAMES:
                    self.assertEqual(order[name].partner, "assets")

    def test_only_a_full_selection_with_enough_room_can_pair_with_replay(self):
        names = {"hero-motion", "controller", "scenes", "window", "replay", "roster", "quit"}
        with patch.object(host, "capacity", return_value=host.Capacity(12, 24, 16)), \
                patch.object(host, "MAC", True), patch.dict(os.environ, QUEST_ENGINE_WORKERS="2", QUEST_REPLAY_WORKERS="1"):
            for absent in names:
                checks = [script(n, "", heavy=True) for n in names - {absent}]
                self.assertFalse(any(c.partner in verify.GAME_QUEUES for c in verify.schedule_run(checks, {})))
            for env in ({"QUEST_ENGINE_WORKERS": "1"}, {"QUEST_BLENDER_JOBS": "4"}):
                with patch.dict(os.environ, env):
                    checks = [script(n, "", heavy=True) for n in names]
                    self.assertFalse(any(c.partner in verify.GAME_QUEUES for c in verify.schedule_run(checks, {})))

    def test_only_window_can_boot_while_both_validators_and_arm_fittings_finish(self):
        engine = [c for c in REGISTRY if c.tier == "engine"]
        tail = {"assets", "fabric-pattern", "arms"}
        with patch.object(host, "capacity") as capacity, patch.object(host, "MAC", True), patch.dict(os.environ):
            os.environ.update(QUEST_ENGINE_WORKERS="2", QUEST_BLENDER_JOBS="6")
            for start, available, renderers, running, recover, early in (
                (16, 10, "1", tail, False, True), (14, 10, "1", tail, False, True),
                (11, 10, "1", tail, False, False), (16, 9, "1", tail, False, False),
                (14, 9, "1", tail, True, True), (16, 10, "2", tail, False, False),
                (16, 10, "1", tail - {"arms"}, False, False),
            ):
                capacity.return_value = host.Capacity(12, 24, start)
                os.environ["QUEST_REPLAY_WORKERS"] = renderers
                order, futures = {}, {}

                def finish(name):
                    if name in tail:
                        self.assertEqual("window" in order, early)
                    verify.active_heavy.discard(name)
                    capacity.return_value = host.Capacity(12, 24, available if verify.active_heavy else 16)

                def advance(seconds):
                    self.assertEqual(wait.call_count, 1)
                    self.assertEqual(seconds, 1)
                    self.assertEqual(verify.active_heavy, tail)
                    if recover:
                        capacity.return_value = host.Capacity(12, 24, 10)
                    else:
                        verify.active_heavy.remove("arms")

                with patch.object(verify, "active_heavy", running.copy()), patch.object(verify, "finished", finish), \
                        patch.object(verify.heavy, "wait", side_effect=advance) as wait:
                    for check in verify.schedule_run(engine, futures):
                        self.assertNotIn(check.name, order)
                        order[check.name] = check
                        futures[check.name] = check.name
                    self.assertEqual(wait.call_count, int(available < 10))
                self.assertEqual(set(order), {c.name for c in engine})
                self.assertEqual(list(order).index("window") < list(order).index("replay"), early)
                if early:
                    self.assertEqual(order["roster"].start_after, ("window",))
            capacity.return_value = host.Capacity(12, 24, 10)
            with patch.object(verify, "active_heavy", tail):
                self.assertTrue(verify.can_start("window", "with-replay"))
                for other in ("roster", "controller", "scenes", "replay", "quit", "hero-motion"):
                    self.assertFalse(verify.can_start(other, "with-replay"))
                with patch.dict(os.environ, QUEST_BLENDER_JOBS="3"):
                    self.assertFalse(verify.can_start("window", "with-replay"))

    def test_queues_share_only_across_rows_with_room_and_never_with_a_third_game(self):
        for mac in (False, True):
            with self.subTest(mac=mac), patch.object(host, "MAC", mac):
                self.check_queue_pairs(mac)

    def check_queue_pairs(self, mac):
        with patch.object(host, "capacity") as capacity, patch.dict(os.environ, QUEST_BLENDER_JOBS="6"):
            for plan, queues in verify.GAME_QUEUES.items():
                for row, other in zip(queues, reversed(queues)):
                    for name in row:
                        minimum = 12 if name == row[0] else 9
                        for used in (*row, *other, "arms", "assets", "fabric-pattern", "smoke", "compile"):
                            pair = used in other and {name, used} != {"replay", "hero-motion"}
                            early = mac and name == "window" and plan == "with-replay" and used in verify.VALIDATION_TAIL
                            for free in (8, 9, 10, 11, 12):
                                capacity.return_value = host.Capacity(12, 24, free)
                                with patch.object(verify, "active_heavy", {used}):
                                    self.assertEqual(verify.can_start(name, plan), (pair and free >= minimum) or (early and free >= 10),
                                                     (name, plan, used, free))
                                with patch.object(verify, "active_heavy", {used, "surface"}):
                                    self.assertFalse(verify.can_start(name, plan))
            capacity.return_value = host.Capacity(7, 24, 18)
            with patch.object(verify, "active_heavy", {"roster"}):
                self.assertFalse(verify.can_start("quit", "with-replay"))

    def test_waiting_game_rechecks_when_memory_recovers_before_the_renderer_exits(self):
        renderer = script("replay", "", heavy=True)
        game = script("roster", "", heavy=True, partner="with-replay")
        samples = [host.Capacity(12, 24, free) for free in (8.9, 9.1)]
        with verify.turn(renderer), patch.object(host, "capacity", side_effect=samples), \
                patch.object(verify.heavy, "wait") as wait:
            with verify.turn(game):
                self.assertEqual(verify.active_heavy, {"roster", "replay"})
            wait.assert_called_once_with(1)

    def test_either_renderer_count_keeps_both_queues_moving_after_failure(self):
        names = ("hero-motion", "replay", "controller", "scenes", "roster", "quit", "window")
        checks = [script(name, "", heavy=True, after=("replay",) if name in ("controller", "scenes") else ())
                  for name in names]
        # Each gate holds both checks inside execute until their partner arrives.
        # With two renderers the whole replay must finish before either queue starts.
        for workers, pairs in (
                ("1", (("replay", "window"), ("quit", "roster"), ("scenes", "controller"))),
                ("2", (("scenes", "window"), ("roster", "hero-motion"), ("controller", "quit")))):
            gates = {}
            for pair in pairs:
                meet = threading.Barrier(2, timeout=5)
                for name in pair:
                    gates[name] = meet
            order = []

            def observe(check, log):
                name = check.name
                log.write_text(name)
                order.append(name)
                if workers == "2" and name == "replay":
                    self.assertEqual(verify.active_heavy, {"replay"})
                if name in gates:
                    gates[name].wait()
                self.assertLessEqual(len(verify.active_heavy), 2)
                return (["failed"] if name in ("window", "controller") else []), name, ()

            with patch.object(host, "MAC", True), patch.object(host, "capacity", return_value=host.Capacity(12, 24, 16)), \
                    patch.dict(os.environ, QUEST_ENGINE_WORKERS="2", QUEST_REPLAY_WORKERS=workers, QUEST_BLENDER_JOBS="6"), \
                    patch.object(verify, "execute", observe):
                code, _, results = self.results(*checks)
            self.assertEqual(code, 1)
            self.assertCountEqual(order, names)
            self.assertLess(order.index("replay"), order.index("hero-motion"))
            for name, (status, _) in results.items():
                self.assertEqual(status, "FAIL" if name in ("window", "controller") else "PASS")

    def test_failed_replay_only_skips_checks_that_read_it(self):
        names = ("hero-motion", "replay", "controller", "scenes", "roster", "quit", "window")
        checks = [script(name, "", heavy=True, after=("replay",) if name in ("controller", "scenes") else ())
                  for name in names]

        def fail_replay(check, log):
            log.write_text(check.name)
            return (["failed"] if check.name == "replay" else []), check.name, ()

        for workers in ("1", "2"):
            with patch.object(host, "MAC", True), patch.object(host, "capacity", return_value=host.Capacity(12, 24, 16)), \
                    patch.dict(os.environ, QUEST_ENGINE_WORKERS="2", QUEST_REPLAY_WORKERS=workers, QUEST_BLENDER_JOBS="6"), \
                    patch.object(verify, "execute", fail_replay):
                code, _, results = self.results(*checks)
            self.assertEqual(code, 1)
            self.assertEqual([results[n][0] for n in names], ["PASS", "FAIL", "SKIP", "SKIP", "PASS", "PASS", "PASS"])

    def test_only_two_games_share_a_turn_and_only_with_room(self):
        with patch.object(host, "capacity") as capacity, patch.dict(os.environ, QUEST_ENGINE_WORKERS="2"):
            capacity.return_value = host.Capacity(8, 24, 12)
            checks = {c.name: c for c in verify.schedule(REGISTRY) if c.heavy}
            for name, partner in (("controller", "hero-motion"), ("roster", "quit"), ("window", "scenes")):
                capacity.return_value = host.Capacity(8, 24, 12)
                with verify.turn(checks[name]):
                    for other, check in checks.items():
                        if other != name:
                            self.assertEqual(verify.can_start(other, check.partner), other == partner, other)
                    with verify.turn(checks[partner]):
                        self.assertFalse(verify.can_start("quit", "roster"))
                    for limits in (host.Capacity(7, 24, 18), host.Capacity(12, 24, 11)):
                        capacity.return_value = limits
                        self.assertFalse(verify.can_start(partner, checks[partner].partner))
        with patch.dict(os.environ, QUEST_ENGINE_WORKERS="3"), self.assertRaisesRegex(SystemExit, "QUEST_ENGINE_WORKERS"):
            self.call(verify.verify, "test", [script("window", "", "engine")])

    def test_waiting_for_replay_does_not_invent_a_dependency(self):
        checks = [script("replay", "raise SystemExit(1)", heavy=True),
                  script("hero-motion", "", heavy=True), script("window", "", heavy=True),
                  script("controller", "", heavy=True, after=("replay",)),
                  script("scenes", "", heavy=True, after=("replay",))]
        with patch.dict(os.environ, QUEST_ENGINE_WORKERS="2"), \
                patch.object(host, "capacity", return_value=host.Capacity(12, 24, 14)):
            status, _, results = self.results(*checks)
        self.assertEqual(status, 1)
        self.assertEqual([results[c.name][0] for c in checks], ["FAIL", "PASS", "PASS", "SKIP", "SKIP"])

    def test_overlapping_games_have_private_directories_and_independent_results(self):
        probe = """import os, pathlib, sys, time
home = pathlib.Path(os.environ['QUEST_CHECK_USER_DIR'])
assert home == pathlib.Path(os.environ['HOME']).resolve()
assert all(pathlib.Path(os.environ[key]).resolve() == home for key in ('TMP', 'TEMP', 'TMPDIR'))
name, partner = sys.argv[1:]
print(home, flush=True)
pathlib.Path(name).touch()
end = time.monotonic() + 5
while not pathlib.Path(partner).exists():
    assert time.monotonic() < end
    time.sleep(.01)
sys.exit(int(name == 'window'))
"""
        checks = []
        for name, partner in (("scenes", "window"), ("window", "scenes")):
            check = script(name, probe, heavy=True, needs=("art",))
            checks.append(replace(check, command=(*check.command, name, partner)))
        with patch.dict(os.environ, QUEST_ENGINE_WORKERS="2", QUEST_CHECK_USER_DIR="/personal"), \
                patch.object(host, "capacity", return_value=host.Capacity(12, 24, 14)), \
                patch.object(verify, "find", return_value=True):
            status, _, results = self.results(*checks)
        self.assertEqual(status, 1)
        self.assertEqual(results["scenes"][0], "PASS")
        self.assertEqual(results["window"], ("FAIL", "exit status 1"))
        homes = {Path((verify.LOGS / f"{c.name}.log").read_text().strip()) for c in checks}
        self.assertEqual(len(homes), 2)
        self.assertFalse(any(home.exists() for home in homes))

    def test_replay_needs_a_fresh_private_take_even_after_failure(self):
        record = """import pathlib, sys
path = pathlib.Path(sys.argv[1])
print(path)
with path.open("x") as stream:
    stream.write("current")
"""
        draw = script("replay", "import pathlib, sys; print(pathlib.Path(sys.argv[1]).read_text())",
                      after=("replay-frames",), expect="current")
        stale = self.root / "shots.json"
        stale.write_text("stale")
        seen = set()
        with patch.dict(os.environ, QUEST_REPLAY_FRAMES=str(stale)):
            for failure in (False, True):
                producer = script("replay-frames", record + ("raise SystemExit(1)" if failure else ""))
                status, _, results = self.results(producer, draw)
                self.assertEqual(status, int(failure))
                self.assertEqual(results["replay"][0], "SKIP" if failure else "PASS")
                path = Path((verify.LOGS / "replay-frames.log").read_text().strip())
                self.assertTrue(path.is_absolute())
                self.assertFalse(path.parent.exists())
                self.assertNotIn(path, seen)
                seen.add(path)
        self.assertEqual(stale.read_text(), "stale")

    def test_linux_validators_cannot_replace_each_others_zen_server(self):
        with patch.object(host, "LINUX", True), patch.object(host, "capacity", return_value=host.Capacity(8, 16, 13)):
            for first, other in (("assets", "fabric-pattern"), ("fabric-pattern", "assets")):
                with patch.dict(os.environ, QUEST_HEADLESS_GAMES="2"), verify.turn(script(first, "", heavy=True)):
                    self.assertFalse(verify.can_start(other))
                self.assertTrue(verify.can_start(other))

    @patch.object(host, "LINUX", False)
    def test_headless_editors_share_only_with_room_for_both(self):
        with patch.dict(os.environ, QUEST_HEADLESS_GAMES="2"), patch.object(host, "capacity") as capacity:
            for first, other in (("assets", "fabric-pattern"), ("fabric-pattern", "assets")):
                with verify.turn(script(first, "", heavy=True)):
                    capacity.return_value = host.Capacity(8, 24, 11)
                    self.assertTrue(verify.can_start(other))
                    for check in REGISTRY:
                        if check.heavy and check.name not in verify.HEADLESS_EDITORS:
                            self.assertFalse(verify.can_start(check.name), check.name)
                    for limit in ("1", "invalid"):
                        with patch.dict(os.environ, QUEST_HEADLESS_GAMES=limit):
                            self.assertFalse(verify.can_start(other))
                    for machine in (host.Capacity(7, 24, 12), host.Capacity(12, 24, 10)):
                        capacity.return_value = machine
                        self.assertFalse(verify.can_start(other))

    @patch.object(host, "LINUX", False)
    def test_headless_checks_meet_after_smoke_and_report_independently(self):
        checks = [script("compile", "", heavy=True), script("smoke", "", heavy=True, after=("compile",)),
                  script("assets", "", heavy=True, after=("compile", "smoke")),
                  script("fabric-pattern", "", heavy=True, after=("compile",))]
        meeting = threading.Barrier(2, timeout=5)

        def check_result(check, log):
            log.write_text(check.name)
            if check.name in verify.HEADLESS_EDITORS and failure != "smoke":
                meeting.wait()
            return (["failed"] if check.name == failure else []), check.name, ()

        with patch.dict(os.environ, QUEST_HEADLESS_GAMES="2"), \
                patch.object(host, "capacity", return_value=host.Capacity(12, 24, 12)), \
                patch.object(verify, "execute", check_result):
            for failure in ("assets", "smoke"):
                status, _, results = self.results(*checks)
                self.assertEqual(status, 1)
                self.assertEqual(results["assets"][0], "FAIL" if failure == "assets" else "SKIP")
                self.assertEqual(results["fabric-pattern"], ("PASS", "fabric-pattern"))
        self.assertNotIn("smoke", {c.name for c in verify.only(["fabric-pattern"])})

    def test_blender_checks_respect_limits_and_exclude_other_heavy_checks(self):
        with patch.dict(os.environ, QUEST_BLENDER_JOBS="2"), \
                patch.object(host, "capacity", return_value=host.Capacity(4, 12, 8)) as capacity:
            with verify.turn(script("rowan-surface", "", heavy=True)):
                self.assertFalse(verify.can_start("smoke"))
                self.assertTrue(verify.can_start("surface"))
                with verify.turn(script("surface", "", heavy=True)):
                    self.assertFalse(verify.can_start("fabrics"), "two workers are the limit")
                for limit in ("1", "invalid"):
                    with patch.dict(os.environ, QUEST_BLENDER_JOBS=limit):
                        self.assertFalse(verify.can_start("surface"))
                for machine in (host.Capacity(1, 12, 8), host.Capacity(4, 12, 3)):
                    capacity.return_value = machine
                    self.assertFalse(verify.can_start("surface"))
            with verify.turn(script("smoke", "", heavy=True)):
                self.assertFalse(verify.can_start("surface"))
            self.assertTrue(verify.can_start("smoke"))

    def test_hung_check_ends_with_its_children(self):
        code = ("import subprocess, sys, time\n"
                "print(subprocess.Popen([sys.executable, '-c', 'import time; time.sleep(60)']).pid, flush=True)\n"
                "time.sleep(60)")
        status, _, results = self.results(script("slow", code, timeout=2))
        self.assertEqual((status, results["slow"]), (1, ("FAIL", "no result after 2 s")))
        self.assertTrue(gone(int((verify.LOGS / "slow.log").read_text())))

    def test_interrupt_during_worker_registration_cannot_launch_a_child(self):
        pool = Mock()
        pool.submit.side_effect = KeyboardInterrupt
        with self.assertRaises(KeyboardInterrupt):
            verify.submit(pool, script("one", ""), [], [], threading.Semaphore(1))
        # The executor already queued this callback when registration was interrupted.
        with patch.object(verify, "run") as run:
            pool.submit.call_args.args[0]()
            run.assert_not_called()

    def test_interrupt_starts_nothing_else(self):
        self.addCleanup(verify.interrupted.clear)
        # A shell starts a background job with Ctrl-C ignored, and Python then ignores this one too.
        self.addCleanup(signal.signal, signal.SIGINT, signal.signal(signal.SIGINT, signal.default_int_handler))

        def press():
            while not verify.running:
                time.sleep(.01)
            _thread.interrupt_main()

        # Either one can take the only turn first. The other must never start.
        checks = tuple(script(name, "import time; time.sleep(60)", heavy=True, preparation_limit=5400)
                       for name in ("one", "other"))
        threading.Thread(target=press).start()
        with self.assertRaises(KeyboardInterrupt):
            self.call(verify.verify, "test", checks)
        self.assertEqual(len(list(verify.LOGS.glob("*.log"))), 1)
        self.assertFalse(verify.running)

    def test_only_the_current_build_reaches_smoke_and_its_playtests(self):
        probe = "import os; print(os.getenv('QUEST_CHECK_PROJECT', 'none'))"
        checks = [script("compile", probe), script("release", probe),
                  script("smoke", probe, after=("compile", "release")),
                  script("controller", probe, after=("smoke",))]
        with patch.dict(os.environ, QUEST_CHECK_PROJECT="another checkout"):
            status, _, _ = self.results(*checks)
        self.assertEqual(status, 0)
        for check in checks:
            expected = str(self.root / "Unreal/Quest.uproject") if check.after else "none"
            self.assertEqual((verify.LOGS / f"{check.name}.log").read_text().strip(), expected)

    def test_checks_never_see_personal_saves_or_hook_state(self):
        personal = {name: "/personal" for name in (
            "QUEST_DIR", "QUEST_CLI_DIR", "QUEST_TERMINAL_ROOT", "QUEST_UNREAL_SAVE", "QUEST_UNREAL_ROSTER",
            "QUEST_IMPORT_SOURCE", "QUEST_IMPORT_REVIEW", "GIT_DIR", "GIT_INDEX_FILE", "SDKROOT")}
        home = self.root / "personal"
        with patch.dict(os.environ, dict(personal, **host.home(home), CARGO_HOME="", RUSTUP_HOME="/rust")):
            self.results(script("env", "import json, os; print(json.dumps(dict(os.environ)))"))
        env = json.loads((verify.LOGS / "env.log").read_text())
        self.assertEqual({k for k in env if k.startswith(("QUEST_", "GIT_"))}, {"QUEST_DIR", "QUEST_CLI_DIR"})
        self.assertFalse([k for k in ("HOME", "QUEST_DIR", "QUEST_CLI_DIR") if env[k].startswith(str(home))])
        if host.WINDOWS:
            self.assertEqual(env["USERPROFILE"], env["HOME"])
        self.assertNotIn("SDKROOT", env)
        self.assertEqual((env["CARGO_HOME"], env["RUSTUP_HOME"]), (str(home / ".cargo"), "/rust"))

    @unittest.skipUnless(host.LINUX, "Linux editor scratch")
    @patch.object(verify, "find", return_value=True)
    @patch.object(host.shutil, "disk_usage")
    def test_editor_scratch_avoids_a_small_system_temp(self, usage, find):
        check = script("probe", """import json, os, pathlib, tempfile
home = pathlib.Path.home()
zen = pathlib.Path(os.getenv('UE_ZenDataPath', home / '.config/Epic/UnrealEngine/Common/Zen/Data'))
print(json.dumps([str(home), tempfile.gettempdir(), str(zen), os.environ['UE_CmdLineArgs']]))
""", needs=("unreal",))
        with patch.dict(os.environ):
            for key in ("TMPDIR", "TEMP", "TMP", "UE_ZenDataPath", "UE_ZenSubprocessDataPath", "UE_LocalDataCachePath",
                        "UE-ZenDataPath", "UE-ZenSubprocessDataPath", "UE-LocalDataCachePath"):
                os.environ.pop(key, None)
            usage.return_value.free = 10 * 2**30
            homes = set()
            for _ in range(2):
                self.assertEqual(verify.run(check, []).status, verify.PASS)
                home, temporary, zen, args = json.loads((verify.LOGS / "probe.log").read_text())
                self.assertEqual(Path(home).parent, verify.LOGS)
                self.assertEqual(temporary, home)
                self.assertFalse(Path(home).exists())
                homes.add(home)
                self.assertEqual(Path(zen), verify.LOGS.parent / "Zen")
                self.assertIn("-ini:Engine:[Zen.AutoLaunch]:bDesiredPortFromDataPath=True", args)
                self.assertNotIn("bAllowAsynchronousShaderCompiling", args)
            self.assertEqual(len(homes), 2)
            usage.side_effect = [usage.return_value, Mock(free=4 * 2**30 - 1)]
            result = verify.run(check, [])
            self.assertEqual(result.status, verify.FAIL)
            self.assertIn("UE_ZenDataPath", result.detail)
            usage.side_effect = None
            usage.return_value.free -= 1
            result = verify.run(check, [])
            self.assertEqual(result.status, verify.FAIL)
            self.assertIn("TMPDIR", result.detail)
            self.assertFalse((verify.LOGS / "probe.log").exists())

    @unittest.skipUnless(host.LINUX, "Linux editor scratch")
    def test_explicit_editor_paths_win(self):
        with patch.dict(os.environ, TMPDIR=str(self.root), UE_ZenDataPath="/custom/zen"):
            with patch.object(host.shutil, "disk_usage") as usage:
                usage.return_value.free = 10 * 2**30
                self.assertEqual(host.check_scratch(verify.LOGS), self.root)
            env = verify.child_environment(self.root, verify.LOGS.parent / "Zen")
            self.assertEqual(env["UE_ZenDataPath"], "/custom/zen")
            self.assertEqual(env["TMPDIR"], str(self.root))
            del os.environ["UE_ZenDataPath"]
            os.environ["UE_LocalDataCachePath"] = "/custom/ddc"
            self.assertNotIn("UE_ZenDataPath", verify.child_environment(self.root, verify.LOGS.parent / "Zen"))

    @patch.object(verify, "find", return_value=True)
    def test_art_checks_share_the_cache_but_keep_private_homes(self, find):
        check = script("probe", """import json, os, pathlib
print(json.dumps([os.environ.get("QUEST_ART_CACHE"), str(pathlib.Path.home()), os.environ["QUEST_DIR"]]))
""", needs=("art",))
        with patch.object(art_cache, "HOME", self.root / "Shared Art"):
            for _ in range(2):
                self.assertEqual(verify.run(check, []).status, verify.PASS)
                cache, home, save = json.loads((verify.LOGS / "probe.log").read_text())
                self.assertEqual(cache, str(art_cache.HOME))
                self.assertEqual(Path(save).parent, Path(home))
                self.assertFalse(Path(home).exists())

    def test_save_tests_get_a_private_home_in_memory_when_there_is_one(self):
        memory = self.root / "memory"
        memory.mkdir()
        probe = "import os, pathlib, tempfile; print(pathlib.Path.home(), tempfile.gettempdir(), os.environ['QUEST_DIR'], sep='|')"
        for saves, folder in ((True, memory), (True, None), (False, memory)):
            with patch.object(host, "memory_folder", return_value=contextlib.nullcontext(folder)) as given:
                self.assertEqual(verify.run(script("probe", probe, saves=saves), []).status, verify.PASS)
            home, temporary, save = (verify.LOGS / "probe.log").read_text().strip().split("|")
            self.assertEqual(given.called, saves)
            self.assertEqual(Path(save).parent, Path(home))
            self.assertEqual(memory in Path(home).parents, bool(saves and folder))
            self.assertEqual(temporary == home, bool(saves and folder))
            self.assertEqual(list(memory.iterdir()), [])
        self.assertEqual([c.name for c in REGISTRY if c.saves], ["tests"])

    def test_writing_to_the_terminal_save_fails(self):
        status, _, results = self.results(script("leak", "import pathlib; (pathlib.Path.home() / '.quest').mkdir()"))
        self.assertEqual((status, results["leak"][1]), (1, "it wrote to ~/.quest"))

    def test_an_isolated_check_still_finds_the_installed_editor(self):
        env = verify.child_environment(self.root)
        found = subprocess.check_output([sys.executable, "-B", "-c", "import host; print(host.EDITOR)"],
                                        cwd=Path(host.__file__).parent, env=env, text=True)
        self.assertEqual(Path(found.strip()), host.EDITOR)


class SupervisedCheck(Scratch):
    def simulate(self, events, finish, status=0):
        """Advance the supervised launcher without starting Blender or Unreal."""
        check, = self.checks
        now = 0
        imports = verify.LOGS.parent / "SourceBuild"
        imports.mkdir(parents=True, exist_ok=True)
        shard = imports / "import-1.log"
        process = Mock(returncode=status)
        events = list(events)

        def wait(timeout=None):
            nonlocal now
            if timeout is None:
                return -1
            now = min(now + timeout, finish)
            while events and events[0][0] <= now:
                _, line = events.pop(0)
                if line is None:
                    with shard.open("a") as out:
                        print("Imported model", file=out)
                else:
                    print(line, file=spawn.call_args.kwargs["stdout"], flush=True)
            if now == finish:
                return status
            raise subprocess.TimeoutExpired(check.command, timeout)

        process.wait.side_effect = wait
        # These simulated editors write only a log. Exercise real scratch
        # space limits separately, even when the test runs on a small tmpfs.
        with patch.object(host.shutil, "disk_usage", return_value=Mock(free=10 * 2**30)), \
                patch.object(verify, "time") as clock, patch.object(verify, "stop") as stop, \
                patch.object(verify, "find", return_value=True), patch.object(subprocess, "Popen", return_value=process) as spawn:
            clock.monotonic.side_effect = lambda: now
            result = verify.run(check, [])
        spawn.assert_called_once()
        if now < finish:
            stop.assert_called_once_with(process)
        else:
            stop.assert_not_called()
        self.assertNotIn(process, verify.running)
        return result


class ReplayTests(SupervisedCheck):
    dependents = (verify.by_name("scenes"), verify.by_name("controller"))
    checks = (verify.by_name("replay"),)
    start = "Starting Quest replay with 339 shots"
    drawn = "Unreal drew 339 frames without a presentation error"

    def test_preparing_the_take_spends_part_of_the_setup_limit(self):
        prepared = Mock(result=Mock(return_value=verify.Result("replay-frames", verify.PASS, "", 70)))
        check = replace(self.checks[0], needs=())
        with patch.object(verify, "execute", return_value=(["stop"], "", ())) as execute:
            verify.run(check, [prepared])
        self.assertEqual(execute.call_args.args[0].timeout, 1130)

    def test_slow_replay_gets_the_whole_frame_budget(self):
        for setup, duration in ((10, 1252), (1199, 2695 + 119)):
            result = self.simulate([(setup, self.start), (setup + duration, self.drawn)], setup + duration)
            self.assertEqual((result.status, result.detail), ("PASS", "Unreal drew 339 frames"))

    def test_setup_and_hung_replay_have_finite_deadlines(self):
        for events, limit, reason in (([], 1200, "setup"),
                                      ([(5, self.start), (100, self.start)], 5 + 2695 + 120, "339 shots"),
                                      ([(5, "Starting Quest replay with 40 shots")], 5 + 1200 + 120, "40 shots")):
            result = self.simulate(events, limit + 1)
            self.assertEqual((result.status, result.seconds), ("FAIL", limit))
            self.assertIn(reason, result.detail)

    def test_drawn_frames_do_not_override_late_failure(self):
        result = self.simulate([(5, self.start), (1252, self.drawn), (1253, "missing target")], 1254, 7)
        self.assertIn("exit status 7", result.detail)
        self.assertIn("missing target", result.tail)
        for check in self.dependents:
            self.assertIn("replay", check.after)
            blocked = verify.run(check, [Mock(result=Mock(return_value=result))])
            self.assertEqual((blocked.status, blocked.detail), ("SKIP", "replay did not pass"))


class SmokeTests(SupervisedCheck):
    checks = (verify.by_name("smoke"),)
    start = "Starting Quest smoke session"
    reached = "Quest live session reached Sunny Fields at level 1"

    def test_cold_import_and_warm_reuse(self):
        cold = [(100, "Importing 823 models in a clean Unreal project"), (1500, None),
                (2300, self.start), (2310, self.reached)]
        for events, finish in ((cold, 2320), ([(1, self.start), (2, self.reached)], 3)):
            result = self.simulate(events, finish)
            self.assertEqual((result.status, result.detail), ("PASS", self.reached))

    def test_stalled_and_chattering_preparation_are_bounded(self):
        for events in ([], [(i, None) for i in range(100, 7000, 100)]):
            result = self.simulate([(1, "Importing 823 models in a clean Unreal project"), *events], 8000)
            self.assertEqual(result.status, "FAIL")
            self.assertIn("preparation", result.detail)
            self.assertLessEqual(result.seconds, 5400 if events else 1810)
            if events:
                self.assertEqual(result.seconds, 5400)
            self.assertIn("Importing 823 models in a clean Unreal project", result.tail)

    def test_gameplay_has_its_own_fixed_deadline(self):
        result = self.simulate([(1500, self.start), (1510, self.reached), (2600, None)], 5000)
        self.assertEqual(result.status, "FAIL")
        self.assertIn("gameplay", result.detail)
        self.assertAlmostEqual(result.seconds, 3300, delta=5)

    def test_failed_preparation_and_incomplete_session(self):
        for events, status in (([(1, self.reached)], 7), ([(1, self.reached), (2, self.start)], 0),
                               ([(1, self.start)], 0), ([(1, self.start), (2, "Quest live session reached ")], 0)):
            result = self.simulate(events, 3, status)
            self.assertEqual(result.status, "FAIL")
            if status:
                self.assertIn("exit status 7", result.detail)

    def test_failed_smoke_blocks_hero_motion(self):
        smoke = replace(self.checks[0], command=script("fail", "raise SystemExit(7)").command, needs=(), after=())
        motion = script("hero-motion", "raise AssertionError", after=("smoke",))
        checks = (smoke, motion)
        with patch.object(verify, "CHECKS", checks):
            status, output = self.call(verify.verify, "test", checks, as_json=True)
        self.assertEqual(status, 1)
        self.assertEqual(json.loads(output)["checks"][1]["status"], "SKIP")
        self.assertFalse((verify.LOGS / "hero-motion.log").exists())



class RegistryTests(unittest.TestCase):
    def test_core_can_use_more_slots_only_when_both_suites_are_present_and_the_editor_is_absent(self):
        core = verify.tier("core")
        for mac, cpus, total, free, slots in ((True, 12, 24, 12, 6), (True, 8, 24, 12, 4),
                                             (True, 12, 16, 12, 4), (True, 12, 24, 11, 4), (False, 12, 24, 16, 4)):
            with patch.object(host, "MAC", mac), patch.object(host, "capacity", return_value=host.Capacity(cpus, total, free)):
                self.assertEqual(verify.worker_limit(core), slots)
                self.assertEqual(verify.worker_limit(verify.tier("fast")), 4)
                self.assertEqual(verify.worker_limit([c for c in core if c.name != "tools"]), 4)
                self.assertEqual(verify.worker_limit([*core, verify.by_name("compile")]), 4)

    def test_large_macs_can_give_python_more_workers_without_rust(self):
        tools = verify.by_name("tools")
        for mac, cpus, jobs in ((True, 12, 9), (True, 32, 16), (True, 8, None), (False, 12, None)):
            with patch.object(host, "MAC", mac), patch.object(host, "logical_cpus", return_value=cpus):
                expected = (*tools.command, "--jobs", str(jobs)) if jobs else tools.command
                self.assertEqual(next(verify.schedule([tools])).command, expected)
                _, paired = verify.schedule([verify.by_name("tests"), tools])
                self.assertEqual(paired, tools)
                explicit = replace(tools, command=(*tools.command, "--jobs", "1"))
                self.assertEqual(next(verify.schedule([explicit])), explicit)

    def test_rust_shares_cpus_only_with_the_tools_suite_and_respects_overrides(self):
        rust = verify.by_name("tests")
        both = (rust, verify.by_name("tools"))
        with patch.dict(os.environ):
            os.environ.pop("RUST_TEST_THREADS", None)
            self.assertEqual(list(verify.schedule([rust])), [rust])
            for cpus, expected in ((1, 1), (8, 4)):
                with patch.object(host, "logical_cpus", return_value=cpus):
                    scheduled, tools = verify.schedule(both)
                    self.assertEqual(scheduled.command, (*rust.command, "--", f"--test-threads={expected}"))
                    self.assertEqual(tools, both[1])
            os.environ["RUST_TEST_THREADS"] = "2"
            self.assertEqual(tuple(verify.schedule(both)), both)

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
        self.assertEqual({c.name for c in verify.only(["replay"])},
                         {"replay-frames", "compile", "release", "replay"})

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
                self.assertEqual(library, target / profile / host.LIBRARY)
                self.assertTrue(library.is_absolute())


class SyntaxTests(unittest.TestCase):
    def test_newer_python_is_rejected(self):
        for source in ("zip(a, b, strict=True)", "path.write_text(a, newline=b)", "match a:\n    case 1: pass",
                       "def f(a: int | None): pass", "def f() -> int | None: pass", "a: int | None = None", "def f(:"):
            with self.subTest(source=source):
                self.assertTrue(check_syntax.python_faults(source, "new.py"))
        later = "from __future__ import annotations\ndef f(a: int | None) -> dict[str, int]: return a | 1"
        self.assertEqual(check_syntax.python_faults(later, "old.py"), [])

    def test_unequal_rows_still_fail_without_strict_zip(self):
        self.assertEqual(list(check_strikes.pairs("ab", [1, 2])), [("a", 1), ("b", 2)])
        for left, right in (("ab", [1]), ("a", [1, 2])):
            with self.assertRaises(ValueError):
                check_strikes.pairs(left, right)


class GripTests(unittest.TestCase):
    def test_one_measurement_per_log_line(self):
        line = "LogTemp: Display: Quest missed FitLegendary 22 0 0"
        self.assertEqual(list(check_strikes.measurements([line])),
                         [("missed", ["FitLegendary", "22", "0", "0"], line)])
        readings = {
            "handle": "FitBare 7 0", "spear point": "FitLancer 0",
            "hand gap": "FitLegendary 22 21 3.7 .54", "grip fit": "FitLegendary 22 1 3.7 .54 0 0 0 0 0 0 1 1",
            "mace gap": "FitEpic 11 165", "missed": "FitLegendary 22 0 0",
            "edge": "FitBare 0" + " 0" * 12, "support": "FitBare 0" + " 0" * 7,
            "gesture": "FitBare 0" + " 0" * 19,
        }
        with TemporaryDirectory() as folder, patch.object(check_strikes, "LOGS", Path(folder)):
            for kind, fields in readings.items():
                good = f"Quest {kind} {fields}"
                for value in ("14.32", "nan"):
                    bad = good.rsplit(" ", 1)[0] + " " + value
                    for pair in (good + " " + bad, bad + " " + good):
                        (Path(folder) / "FirstCut-male.log").write_text(pair)
                        with self.subTest(pair=pair), self.assertRaisesRegex(AssertionError, "multiple strike"):
                            check_strikes.record(0, 0, True, "male", contact=True)

    def test_unused_handle_and_mace_gap_must_be_finite(self):
        with TemporaryDirectory() as folder, patch.object(check_strikes, "LOGS", Path(folder)):
            for line in ("Quest handle FitBare 7 nan", "Quest handle FitCommon inf 0",
                         "Quest mace gap FitEpic 22 nan"):
                (Path(folder) / "FirstCut-male.log").write_text(line)
                with self.subTest(line=line), self.assertRaisesRegex(AssertionError, "nonfinite"):
                    check_strikes.record(0, 0, True, "male")

    def test_duplicate_cannot_replace_a_missed_grip(self):
        with TemporaryDirectory() as folder, patch.object(check_strikes, "LOGS", Path(folder)):
            log = Path(folder) / "FirstCut-male.log"
            log.write_text("Quest missed FitLegendary 22 0 14.32\nQuest missed FitLegendary 22 0 0\n")
            with self.assertRaisesRegex(AssertionError, "duplicate strike measurement"):
                check_strikes.record(0, 0, True, "male")

    def test_each_surface_pair_matters_even_when_projected_gaps_are_positive(self):
        good = (1, 3.7, .54, 0, 0, 0, 0, 0, 0, 1, 1)
        fits = {(name + suffix, frame): good for name in ("Legendary", "God")
                for suffix in check_strikes.HEIGHTS for frame in range(10, 47)}
        with contextlib.redirect_stdout(io.StringIO()):
            check_strikes.contacts("FirstCut", fits)
            for i in range(3, len(good)):
                with self.subTest(pair=i), self.assertRaisesRegex(AssertionError, "Legendary frame 22"):
                    fits["Legendary", 22] = good[:i] + (1 - good[i],) + good[i + 1:]
                    check_strikes.contacts("FirstCut", fits)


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
        for name in ("Source/Game.cpp", "Config/Game.ini", "Quest.uproject", "Bridge/lib.rs",
                     "Plugins/Test/Shaders/Prepare.usf", "Plugins/Test/Source/Test.cpp",
                     "Tools/sculpt_heads.py", "Tools/measure_mannequins.py", "Tools/import_heads.py",
                     "Motion/Cleave.json", "Tools/bake_motion.py", "Tools/build_motion.py", "notes.md"):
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

    def test_setup_repairs_files_that_windows_rewrote(self):
        """A checkout from before .gitattributes keeps old line endings, and Git calls it clean."""
        self.write(".gitattributes", "* text=auto eol=lf\n*.cmd text eol=crlf\n")
        for name in ("Unreal/rules.golden", "Unreal/edited.py"):
            (self.root / name).write_bytes(b"first\nsecond\n")
        (self.root / "Unreal/play.cmd").write_bytes(b"first\r\nsecond\r\n")
        (self.core / "rules.rs").write_bytes(b"first\nsecond\n")
        self.git("commit", "-qam", "lines", cwd=self.core)
        self.commit()
        old = b"first\r\nsecond\r\n"
        for path in ("Unreal/rules.golden", "Unreal/play.cmd", "QuestCore/rules.rs"):
            (self.root / path).write_bytes(old)
        (self.root / "Unreal/edited.py").write_bytes(old + b"mine\r\n")
        stale = verify.stale_endings()
        self.assertLessEqual({"Unreal/rules.golden", "Unreal/edited.py"}, set(stale[self.root]))
        self.assertNotIn("Unreal/play.cmd", stale[self.root])
        self.assertEqual(stale[self.core], ["rules.rs"])
        verify.keep_line_endings()
        self.assertEqual(verify.stale_endings(), {})
        for path in ("Unreal/rules.golden", "QuestCore/rules.rs"):
            self.assertEqual((self.root / path).read_bytes(), b"first\nsecond\n")
        self.assertEqual((self.root / "Unreal/play.cmd").read_bytes(), old)
        self.assertEqual((self.root / "Unreal/edited.py").read_bytes(), b"first\nsecond\nmine\n")
        # Only the edit is left, and it is not staged.
        self.assertEqual(self.git("status", "--porcelain"), "M Unreal/edited.py")
        self.assertEqual(self.git("diff", "--cached", "--name-only"), "")
        self.assertEqual(self.git("status", "--porcelain", cwd=self.core), "")

    def test_receipt_follows_every_engine_input(self):
        self.engine("compile", "smoke")
        self.assertEqual(self.call(verify.receipt, "HEAD")[0], 0)
        for name in ("Source/Game.cpp", "Source/New.cpp", "Config/Game.ini", "Quest.uproject", "Bridge/lib.rs",
                     "Plugins/Test/Shaders/Prepare.usf", "Plugins/Test/Source/Test.cpp",
                     "Tools/sculpt_heads.py", "Tools/measure_mannequins.py", "Tools/import_heads.py",
                     "Motion/Cleave.json", "Tools/bake_motion.py", "Tools/build_motion.py"):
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
        shutil.rmtree(verify.LOGS / "engine")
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

    def test_checking_another_branch_keeps_the_receipt_of_the_first(self):
        self.engine("compile", "smoke")
        self.write("Unreal/Source/Game.cpp", "second")
        self.commit()
        self.engine("compile")
        self.assertEqual(self.call(verify.receipt, "HEAD")[0], 1)
        self.assertEqual(self.call(verify.receipt, self.base)[0], 0)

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
        shutil.rmtree(verify.LOGS / "engine")
        busy = script("compile", "open('Unreal/Source/Game.cpp', 'w').write('second')", "engine")
        with patch.object(verify, "CHECKS", (busy,)):
            self.assertIn("No receipt written", self.engine("compile")[1])
        self.assertFalse((verify.LOGS / "engine").exists())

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

    def test_engine_change_needs_a_compile_and_a_smoke_test(self):
        self.write("Unreal/Source/Game.cpp", "second")
        engine = self.commit()
        # A tag, a new branch and an update all publish the change.
        self.git("tag", "-a", "next", "-m", "next")
        for new, old, ref in ((engine, ZERO, "refs/heads/work"), (engine, self.base, "refs/heads/main"),
                              (self.git("rev-parse", "next"), ZERO, "refs/tags/next")):
            with self.subTest(ref=ref):
                status, output = self.push(new, old, ref)
                self.assertEqual(status, 1)
                self.assertIn("no record that these passed: compile, smoke", output)
        # A later commit that only edits notes doesn't hide the unpublished change.
        self.write("Unreal/notes.md", "second")
        commit = self.commit()
        self.assertEqual(self.push(commit)[0], 1)
        self.engine("compile")
        status, output = self.push(commit)
        self.assertEqual(status, 1)
        self.assertIn("no record that these passed: smoke", output)
        self.engine("smoke")
        status, output = self.push(commit)
        self.assertEqual(status, 0)
        self.assertNotIn("WARNING", output)
        # The slower engine checks still only warn.
        slow = script("replay", "print('fine')", "engine")
        with patch.object(verify, "CHECKS", (*self.checks, slow)):
            status, output = self.push(commit)
        self.assertEqual(status, 0)
        self.assertIn("NOT VERIFIED in Unreal: replay", output)
        # Once the change is on the remote, a notes commit needs nothing more.
        self.git("update-ref", "refs/remotes/origin/work", engine)
        shutil.rmtree(verify.LOGS / "engine")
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
