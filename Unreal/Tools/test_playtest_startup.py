"""Exercise the real drive protocol with a simulated launcher and clock."""
import os
from pathlib import Path
import tempfile
import unittest
from unittest import mock

import playtest


class StartupTests(unittest.TestCase):
    def setUp(self):
        root = tempfile.TemporaryDirectory()
        self.addCleanup(root.cleanup)
        self.root = Path(root.name)
        self.now = 0
        self.editor = None
        self.exit = None
        self.answer = ""
        self.import_until = 0
        self.process = mock.Mock(pid=123, poll=mock.Mock(return_value=None))
        self.launch = mock.Mock(return_value=self.process)
        # Both polling and directory notifications wait on the simulated clock.
        self.watch = mock.MagicMock()
        self.watch.return_value.__enter__.return_value = self.advance
        for patch in (mock.patch.object(playtest, "ROOT", self.root),
                      mock.patch.object(playtest.host, "alive", return_value=True),
                      mock.patch.object(playtest.host, "end"),
                      mock.patch.object(playtest.host, "watch_writes", self.watch),
                      mock.patch.object(playtest.subprocess, "Popen", self.launch),
                      mock.patch.object(playtest.time, "monotonic", lambda: self.now),
                      mock.patch.object(playtest.time, "sleep", self.advance)):
            patch.start()
            self.addCleanup(patch.stop)
        self.game = playtest.Game("Disposable")

    def advance(self, seconds):
        self.now += 300
        self.folder = next((self.game.home / "Drive").iterdir())
        log = self.folder / "game.log"
        if self.exit == self.now:
            self.process.poll.return_value = 7
            return
        if self.editor is None or self.now < self.editor:
            if self.now <= self.import_until:
                log.write_text("Importing 823 models\n")
                progress = self.root / "Saved/SourceBuild/import2.log"
                progress.parent.mkdir(exist_ok=True)
                with progress.open("a") as stream:
                    stream.write("another model\n")
            return
        log.write_text("Starting Quest playtest session\n")
        if self.answer is not None and (self.folder / "0.in").exists():
            (self.folder / "0.out").write_text(self.answer)

    def test_progressing_import_then_first_command(self):
        self.import_until = 6000
        self.editor = 2700
        self.game.start(False, [])
        self.launch.assert_called_once()
        self.assertEqual("Disposable", self.launch.call_args.kwargs["env"]["QUEST_PLAYTEST"])
        self.assertEqual("wait 1\n", (self.folder / "0.in").read_text())
        self.assertTrue((self.folder / "0.out").exists())

    def test_launch_preserves_only_the_art_cache_from_quest_settings(self):
        self.editor = 300
        with mock.patch.dict(os.environ, QUEST_ART_CACHE="Shared Art", QUEST_PERSONAL_SAVE="1"):
            self.game.start(False, [])
        env = self.launch.call_args.kwargs["env"]
        self.assertEqual({k: v for k, v in env.items() if k.startswith("QUEST_")},
                         {"QUEST_PLAYTEST": "Disposable", "QUEST_ART_CACHE": "Shared Art"})

    def test_a_verified_checkout_reaches_the_driven_game(self):
        self.editor = 300
        project = str(self.root / "Quest.uproject")
        with mock.patch.dict(os.environ, QUEST_CHECK_PROJECT=project):
            self.game.start(False, [])
        self.watch.assert_called_once_with(self.folder)
        self.assertTrue((self.folder / "0.out").exists())
        self.assertEqual(self.launch.call_args.kwargs["env"]["QUEST_CHECK_PROJECT"], project)

    def test_a_verified_checkout_still_times_out_without_an_answer(self):
        self.editor = 300
        self.answer = None
        with mock.patch.dict(os.environ, QUEST_CHECK_PROJECT=str(self.root / "Quest.uproject")):
            with self.assertRaisesRegex(SystemExit, "first response.*1800 s.*game.log"):
                self.game.start(False, [])
        self.watch.assert_called_once_with(self.folder)
        self.assertEqual(self.now, self.editor + 1800)
        self.process.wait.assert_called_once_with(timeout=30)

    def test_warm_launch_keeps_ordinary_deadline(self):
        self.editor = 300
        self.game.start(False, [])
        with self.assertRaisesRegex(SystemExit, "No answer after 120 s"):
            self.game.send(["wait 2"])

    def test_stalled_preparation(self):
        with self.assertRaisesRegex(SystemExit, "preparation.*no import progress.*game.log"):
            self.game.start(False, [])
        self.assertEqual(1800, self.now)
        self.assertFalse((self.folder / "0.in").exists())

    def test_stalled_import(self):
        self.import_until = 900
        with self.assertRaisesRegex(SystemExit, "preparation.*no import progress.*game.log"):
            self.game.start(False, [])
        self.assertEqual(900 + 1800, self.now)

    def test_progress_cannot_extend_total_limit(self):
        self.import_until = 6000
        with self.assertRaisesRegex(SystemExit, "preparation.*total limit.*game.log"):
            self.game.start(False, [])
        self.assertEqual(5400, self.now)

    def test_launcher_exit(self):
        self.exit = 300
        with self.assertRaisesRegex(SystemExit, "preparation.*7.*game.log"):
            self.game.start(False, [])

    def test_marker_without_answer(self):
        self.editor = 1500
        self.answer = None
        with self.assertRaisesRegex(SystemExit, "first response.*1800 s.*game.log"):
            self.game.start(False, [])
        self.assertGreaterEqual(self.now, self.editor + 1800)
        self.launch.assert_called_once()

    def test_command_error_is_not_readiness(self):
        self.editor = 300
        self.answer = "command failed"
        with self.assertRaisesRegex(SystemExit, "first response.*command failed.*game.log"):
            self.game.start(False, [])
