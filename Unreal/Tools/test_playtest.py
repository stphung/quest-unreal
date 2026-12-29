"""Keep a terminal in step with the game that it plays."""
import io
import json
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
import time
import unittest
from unittest import mock

import playtest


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
