"""A review preset must reach the game in each pass, including motion."""
import argparse
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest import mock

import clip
import frame_check


class ReviewPresets(unittest.TestCase):
    def test_same_preset_for_timing_still_and_movie(self):
        parser = argparse.ArgumentParser()
        frame_check.add_presets(parser)
        shots = {"Bay": {"tickMs": 100, "place": "Moonlit Bay"}}
        with TemporaryDirectory() as folder, \
                mock.patch.multiple(frame_check, DATA=Path(folder), RESULTS=Path(folder)), \
                mock.patch.multiple(clip, ROOT=Path(folder), CLIPS=Path(folder), TAKES=Path(folder)), \
                mock.patch("subprocess.run", side_effect=InterruptedError) as launch:
            for flags, quality in (([], None), (["--smooth"], "Smooth"), (["--performance"], "Performance")):
                with self.subTest(flags=flags):
                    launch.reset_mock()
                    options = parser.parse_args(flags)
                    for capture in (False, True):
                        with self.assertRaises(InterruptedError):
                            frame_check.run("Test", shots, 1, [], capture, preset=options.preset)
                    movie = argparse.Namespace(**vars(options), height=900, port=1, trim=0, study=None, frames=False,
                                               clean=False, look=None, reply=False, quartet=False, high=False, no_trails=False)
                    with self.assertRaises(InterruptedError):
                        clip.export("TimingTest", movie)
                    self.assertEqual(launch.call_count, 3)
                    for call in launch.call_args_list:
                        command = list(map(str, call.args[0]))
                        self.assertIn("-QuestReview", command)
                        self.assertEqual([arg for arg in command if arg.startswith(("-QuestQuality=", "-ExecCmds="))],
                                         [f"-QuestQuality={quality}"] if quality else [])

    def test_timing_keeps_experiment_controls_separate(self):
        def measure(command, *, stdout, **kwargs):
            self.assertIn("-QuestQuality=Smooth", command)
            self.assertIn("-ExecCmds=t.MaxFPS 0", command)
            stdout.write("Quest timing Bay: 150 frames, 80.0 fps, 12.5 ms median, 13.0 ms p95, 14.0 ms worst\n")

        with TemporaryDirectory() as folder, \
                mock.patch.multiple(frame_check, DATA=Path(folder), RESULTS=Path(folder)), \
                mock.patch("subprocess.run", side_effect=measure):
            frame_check.run("Test", {"Bay": {"place": "Moonlit Bay"}}, 1, ["t.MaxFPS 0"], False, preset="Smooth")
            report = json.loads((Path(folder) / "Measure-Test.json").read_text())
            self.assertEqual(report["preset"], "Smooth")
            self.assertEqual(report["overrides"], ["t.MaxFPS 0"])
