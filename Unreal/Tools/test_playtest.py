"""Keep a terminal in step with the game that it plays."""
import io
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
import time
import unittest
from unittest import mock

from fabrics import FINISH
import check_window
import playtest


class StartupTests(unittest.TestCase):
    def test_failed_start_reaps_only_the_game_the_checker_launched(self):
        with TemporaryDirectory() as temp, mock.patch.object(playtest, "ROOT", Path(temp)), \
                mock.patch.object(playtest.subprocess, "Popen") as launch, \
                mock.patch.object(playtest.host, "free_port", return_value=12345), \
                mock.patch.object(playtest.host, "end") as end, mock.patch.object(playtest.host, "WINDOWS", False), \
                mock.patch.object(playtest, "wait_for_editor") as ready, \
                mock.patch.object(playtest.Game, "send", side_effect=SystemExit("no reply")), \
                mock.patch.dict(os.environ, QUEST_CHECK_PROJECT=str(Path(temp) / "Quest.uproject")):
            child = launch.return_value
            child.pid = 123
            child.poll.return_value = None
            for name, fault in (("Build", SystemExit("stalled")), ("Drive", None)):
                child.reset_mock()
                ready.side_effect = fault
                with self.assertRaisesRegex(SystemExit, "stalled" if fault else "no reply"):
                    playtest.Game(name).start(False, [])
                child.kill.assert_called_once()
                child.wait.assert_called_once_with(timeout=30)
                end.assert_not_called()

    def test_verified_games_share_the_supervisor_group_and_only_their_own_settings(self):
        with TemporaryDirectory() as temp, mock.patch.object(playtest, "ROOT", Path(temp)), \
                mock.patch.object(playtest.subprocess, "Popen") as launch, \
                mock.patch.object(playtest.host, "free_port", return_value=12345), \
                mock.patch.object(playtest, "wait_for_editor"), mock.patch.object(playtest.Game, "send"), \
                mock.patch.dict(os.environ, QUEST_CHECK_USER_DIR=str(Path(temp) / "isolated game"),
                                QUEST_CHECK_PROJECT=str(Path(temp) / "Quest.uproject")):
            launch.return_value.pid = 123
            game = playtest.Game("Window")
            game.start(False, [], game.home / "Settings.ini")
            command = launch.call_args.args[0]
            self.assertFalse(set(launch.call_args.kwargs).intersection(playtest.host.APART))
            self.assertIn(f"-UserDir={Path(temp).as_posix()}/isolated game", command)
            self.assertIn("-MultiprocessSaveConfig", command)
            self.assertIn("-NoAssetRegistryCacheWrite", command)
            self.assertIn("-Multiprocess", command)
            self.assertEqual("-DisablePython" in command, playtest.host.MAC)
            with mock.patch.object(playtest.host, "WINDOWS", False):
                game.end()
                game.process.kill.assert_called_once()
            del os.environ["QUEST_CHECK_USER_DIR"]
            playtest.Game("Serial").start(False, [])
            self.assertEqual("-DisablePython" in launch.call_args.args[0], playtest.host.MAC)
            self.assertNotIn("-Multiprocess", launch.call_args.args[0])
            self.assertNotIn("-MultiprocessSaveConfig", launch.call_args.args[0])
            os.environ["QUEST_CHECK_USER_DIR"] = str(Path(temp) / "isolated game")
            os.environ["QUEST_CHECK_PROJECT"] = "another project"
            playtest.Game("Other").start(False, [])
            self.assertTrue(set(launch.call_args.kwargs).issuperset(playtest.host.APART))
            self.assertNotIn("-Multiprocess", launch.call_args.args[0])
            self.assertNotIn("-DisablePython", launch.call_args.args[0])

    def test_first_batch_checks_the_actual_window_and_other_games_still_wait(self):
        with TemporaryDirectory() as temp, mock.patch.object(playtest, "ROOT", Path(temp)), \
                mock.patch.object(playtest.subprocess, "Popen") as launch, \
                mock.patch.object(playtest.host, "free_port", return_value=12345), \
                mock.patch.object(playtest, "wait_for_editor"):
            process = launch.return_value
            process.pid = 123
            game = playtest.Game("Window")
            path = game.home / "display.txt"
            game.home.mkdir(parents=True)
            path.write_text("stale")
            snapshot = "window 2 1600 900\ncurrent 2 1600 900\nconfirmed 2 1600 900\ntrial 0\nmenu 0 1600 900"

            def answer(orders, **kwargs):
                self.assertFalse(path.exists())
                path.write_text(snapshot)

            game.send = mock.Mock(side_effect=answer)
            first = check_window.settle(game, settings=game.home / "Game.ini")
            self.assertEqual(first["window"], (2, 1600, 900))
            game.send.assert_called_once_with(["wait 0.3", f"display {path}"], timeout=1800, game=process)
            ordinary = playtest.Game("Other")
            ordinary.send = mock.Mock()
            ordinary.start(False, [])
            ordinary.send.assert_called_once_with(["wait 1"], timeout=1800, game=process)


class ResponseDeadlineTests(unittest.TestCase):
    def setUp(self):
        drive = TemporaryDirectory()
        self.addCleanup(drive.cleanup)
        self.folder = Path(drive.name)
        self.game = playtest.Game("Disposable")
        self.game.running = mock.Mock(return_value={"folder": drive.name})
        self.now = 0
        self.arrival = None
        self.read = mock.Mock(side_effect=PermissionError(13, "Permission denied"))
        for patch in (mock.patch.object(playtest, "time", self),
                      mock.patch.object(Path, "read_bytes", self.read)):
            patch.start()
            self.addCleanup(patch.stop)

    def monotonic(self):
        return self.now

    def sleep(self, seconds):
        self.now += seconds
        if self.arrival is not None and self.now >= self.arrival:
            (self.folder / "0.out").touch()

    def test_late_locked_answer_uses_only_remaining_time(self):
        self.arrival = .15
        with self.assertRaisesRegex(SystemExit, r"Timed out.*0[.]out.*Permission denied.*game[.]log"):
            self.game.send(["wait 1"], timeout=.18)
        self.assertAlmostEqual(.18, self.now)
        self.assertEqual(1, self.read.call_count)

    def test_fast_response_is_read_before_the_next_long_poll(self):
        self.arrival = .016
        self.read.side_effect = [b""]
        self.game.send(["frame frame.json"])
        self.assertLess(self.now, .05)

    def test_directory_changes_only_wake_the_game_and_never_replace_an_answer(self):
        self.game.supervised = True
        self.arrival = .012
        self.read.side_effect = [b""]
        with mock.patch.object(playtest.host, "watch_writes") as watch:
            wake = watch.return_value.__enter__.return_value
            wake.side_effect = lambda limit: self.sleep(min(.006, limit))
            self.assertEqual(self.game.send(["targets"], timeout=.02), self.folder)
        watch.assert_called_once_with(self.folder)
        self.assertEqual(wake.call_count, 2)
        self.assertAlmostEqual(wake.call_args.args[0], .014)
        self.read.assert_called_once()

    def test_lost_notifications_fall_back_to_polling_with_the_original_deadline(self):
        self.game.supervised = True
        self.arrival = .04
        with mock.patch.object(playtest.host, "watch_writes") as watch:
            wake = watch.return_value.__enter__.return_value
            wake.side_effect = OSError("closed")
            with self.assertRaisesRegex(SystemExit, "No answer"):
                self.game.send(["frame frame.json"], timeout=.025)
        wake.assert_called_once_with(.025)
        self.assertAlmostEqual(self.now, .025)
        self.read.assert_not_called()

    def test_batches_follow_other_writers_and_restart_at_zero_in_a_new_drive(self):
        self.read.side_effect = [b""] * 3
        (self.folder / "0.out").touch()
        self.game.send(["first"])
        (self.folder / "1.in").write_text("other")
        (self.folder / "2.out").touch()
        with mock.patch.object(Path, "glob", side_effect=AssertionError("rescanned the drive")):
            self.game.send(["third"])
        self.assertEqual((self.folder / "1.in").read_text(), "other")
        self.assertEqual((self.folder / "2.in").read_text(), "third\n")
        next_drive = self.folder / "next"
        next_drive.mkdir()
        (next_drive / "0.out").touch()
        self.game.running.return_value = {"folder": str(next_drive)}
        self.game.send(["restart"])
        self.assertEqual((next_drive / "0.in").read_text(), "restart\n")

    def test_transient_lock_recovers_within_deadline(self):
        (self.folder / "0.out").touch()
        self.read.side_effect = [PermissionError(), PermissionError(), b""]
        self.assertEqual(self.folder, self.game.send(["wait 1"], timeout=.2))
        self.assertAlmostEqual(.1, self.now)

    def test_persistent_lock_respects_short_timeout(self):
        (self.folder / "0.out").touch()
        with self.assertRaisesRegex(SystemExit, "Timed out"):
            self.game.send(["wait 1"], timeout=.2)
        self.assertAlmostEqual(.2, self.now)
        self.assertEqual(4, self.read.call_count)

    def test_long_command_still_caps_read_at_ten_seconds(self):
        (self.folder / "0.out").touch()
        with self.assertRaisesRegex(SystemExit, "Timed out"):
            self.game.send(["wait 1"], timeout=120)
        self.assertAlmostEqual(10, self.now)

    def test_answer_after_deadline_is_not_read(self):
        self.arrival = .13
        self.read.side_effect = [b""]
        with self.assertRaisesRegex(SystemExit, "No answer"):
            self.game.send(["wait 1"], timeout=.12)
        self.assertAlmostEqual(.12, self.now)
        self.read.assert_not_called()

    def test_other_read_errors_propagate(self):
        (self.folder / "0.out").touch()
        self.read.side_effect = FileNotFoundError()
        with self.assertRaises(FileNotFoundError):
            self.game.send(["wait 1"])
        self.assertEqual(0, self.now)


class AnswerTests(unittest.TestCase):
    def test_an_answer_that_something_else_still_reads_is_read_again(self):
        # As a virus scanner on Windows does with every new file.
        real, refused = Path.read_bytes, []

        def busy(path):
            if len(refused) < 2:
                refused.append(path)
                raise PermissionError(13, "Permission denied")
            return real(path)

        with TemporaryDirectory() as folder:
            game = playtest.Game("Robot")
            game.note = Path(folder) / "running.json"
            (Path(folder) / "0.out").write_text("Nothing on the screen does this")
            with mock.patch.object(Path, "read_bytes", busy), \
                    mock.patch.object(game, "running", return_value=dict(folder=folder)):
                with self.assertRaisesRegex(SystemExit, "Nothing on the screen does this"):
                    game.send(["press Menu:Open"])
        self.assertEqual(2, len(refused))

    def test_point_with_and_without_coordinates(self):
        game = playtest.Game("Orders")
        game.send = mock.Mock()
        game.frame = mock.Mock(return_value={"debug": {"note": "Saved this moment"}})
        with mock.patch("builtins.print") as output:
            game.do(["point", "point 800 450"])
        self.assertEqual(output.call_args_list, [mock.call("point: Saved this moment"), mock.call("point 800 450")])
        self.assertEqual([call.args[0][0] for call in game.send.call_args_list],
                         ["send Debug:Do:point", "point 800 450"])

    def test_survey_names_the_finishes_that_the_meshes_carry(self):
        steel = FINISH["Steel"][0]
        head = ("part\tmesh\tparent\tfinish\tdye\tlook\tfaces\tarea\tlod\tsection\tslot\tbinding\tmaterial\tdecoder"
                "\taxis\tmetal_corners\tlit_corners")
        tail = "469\tmetal\t2\t24\t1\t2\t3\toverride\tAnvilSteel\tM_Meadow\t-\t3\t0"
        states = ["Missing", "Other", "Water", "Mixed", "Invalid", "Unavailable", "Unused", "Empty"]
        rows = "\n".join(f"Anvil\truntime\tM_Meadow\t{finish}\t{tail}" for finish in ("Painted", steel, 63, *states))
        game = playtest.Game("Survey")
        for order in ("survey", "bindings", "library"):
            game.send = mock.Mock()
            with self.subTest(order=order), mock.patch.object(playtest, "written", return_value=f"{head}\n{rows}\n".encode()), \
                    mock.patch("builtins.print") as output:
                game.do([order])
            game.send.assert_called_once_with([f"{order} {game.home / (order + '.txt')}"])
            shown = output.call_args.args[0].splitlines()
            self.assertEqual(shown[0], head)
            self.assertEqual([row.split("\t")[3] for row in shown[1:]], ["Painted", "Steel", "INVALID 63", *states])
            self.assertEqual(shown[2].split("\t")[4:], tail.split("\t"))

    def test_answer_and_frame_survive_temporary_locks_and_non_ascii_text(self):
        # Exercise the command path even on hosts where UTF-8 is the default.
        write = Path.write_text

        def regional_default(path, text, encoding=None):
            return write(path, text, encoding=encoding or "cp1252")

        with TemporaryDirectory() as folder, mock.patch.object(playtest, "ROOT", Path(folder)), \
                mock.patch.object(Path, "write_text", regional_default):
            game = playtest.Game("Étoile")
            game.home.mkdir(parents=True)
            game.running = mock.Mock(return_value={"folder": str(game.home)})
            (game.home / "0.out").touch()
            with mock.patch.object(Path, "read_bytes", side_effect=[
                    PermissionError(), b"", PermissionError(), '{"hero":"光 — Étoile"}'.encode("utf-8")
            ]), mock.patch.object(playtest.time, "sleep"):
                self.assertEqual(game.frame()["hero"], "光 — Étoile")
            command = (game.home / "0.in").read_bytes()
            self.assertIn(str(game.home).encode("utf-8"), command)

    def test_permanent_lock_times_out(self):
        path = mock.Mock()
        path.read_bytes.side_effect = PermissionError()
        with mock.patch.object(playtest.time, "monotonic", side_effect=[0, 11]):
            self.assertRaises(PermissionError, playtest.written, path)


class DisposableTests(unittest.TestCase):
    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        root = mock.patch.object(playtest, "ROOT", Path(folder.name))
        root.start()
        self.addCleanup(root.stop)

    def locked(self, game):
        path = game.home / "Drive" / "run" / "game.log"
        path.parent.mkdir(parents=True)
        path.touch()
        error = PermissionError(13, "sharing violation", str(path))
        error.winerror = 32
        return error

    def test_stop_and_reap_before_removing_only_this_game(self):
        with mock.patch.object(playtest.time, "sleep") as sleep:
            with playtest.disposable("Roster-") as game:
                sibling = game.home.parent / "another"
                sibling.mkdir()
                game.process = mock.Mock()
                game.running = mock.Mock(return_value=True)
                game.stop = mock.Mock()
                game.process.wait.side_effect = lambda **kw: self.assertTrue(game.home.exists())
            game.stop.assert_called_once_with()
            game.process.wait.assert_called_once()
            sleep.assert_not_called()
            self.assertFalse(game.home.exists())
            self.assertTrue(sibling.exists())

    def test_delayed_log_release(self):
        remove = shutil.rmtree
        with mock.patch.object(playtest.time, "sleep") as sleep, mock.patch.object(shutil, "rmtree") as cleanup:
            with playtest.disposable("Quit-") as game:
                error = self.locked(game)

                def attempt(path):
                    if cleanup.call_count <= 2:
                        raise error
                    remove(path)

                cleanup.side_effect = attempt
            self.assertEqual(2, sleep.call_count)
            self.assertFalse(game.home.exists())

    def test_permanent_lock_fails_and_keeps_the_log(self):
        with mock.patch.object(playtest.time, "monotonic", side_effect=[0, 11]), \
                mock.patch.object(shutil, "rmtree") as cleanup:
            with self.assertRaisesRegex(PermissionError, "game.log"):
                with playtest.disposable("Quit-") as game:
                    cleanup.side_effect = self.locked(game)
            self.assertTrue(Path(cleanup.side_effect.filename).exists())

    def test_other_files_and_access_errors_fail_immediately(self):
        for name, code in (("save.json", 32), ("game.log", 5)):
            with self.subTest(name=name, code=code), mock.patch.object(shutil, "rmtree") as cleanup:
                with self.assertRaises(PermissionError):
                    with playtest.disposable("Quit-") as game:
                        error = PermissionError(13, "busy", str(game.home / name))
                        error.winerror = code
                        cleanup.side_effect = error
                cleanup.assert_called_once()

    def test_assertion_survives_cleanup_failure(self):
        with mock.patch.object(shutil, "rmtree", side_effect=PermissionError("access denied")) as cleanup, \
                mock.patch("sys.stderr", new_callable=io.StringIO) as errors:
            with self.assertRaisesRegex(AssertionError, "wrong hero"):
                with playtest.disposable("Roster-"):
                    raise AssertionError("wrong hero")
            cleanup.assert_called_once()
            self.assertIn("access denied", errors.getvalue())


class StopTests(unittest.TestCase):
    def test_a_game_that_quit_is_not_running_for_the_program_that_started_it(self):
        with TemporaryDirectory() as folder:
            game = playtest.Game("Robot")
            game.note = Path(folder) / "running.json"
            game.process = subprocess.Popen([sys.executable, "-c", ""], **playtest.host.APART)
            game.note.write_text(json.dumps(dict(pid=game.process.pid, folder=folder)))
            end = time.monotonic() + 30
            while game.running() and time.monotonic() < end:
                time.sleep(.05)
            self.assertIsNone(game.running())


if __name__ == "__main__":
    unittest.main()
