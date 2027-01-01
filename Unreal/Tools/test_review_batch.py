"""Fresh worlds in one editor still have to report every requested rehearsal."""
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

import check_hero_motion
import check_travel
import review_batch


def sample(names):
    return "startup\n" + "".join(f"Quest audit start {i} {name}\nframe {i}\nQuest audit end {i} {name}\n"
                                for i, name in enumerate(names)) + "shutdown\n"


class Rehearsals(unittest.TestCase):
    def test_crash_and_timeout_identify_the_combined_diagnostic_log(self):
        with TemporaryDirectory() as folder:
            root = Path(folder)
            records = [(root / f"{k}.json", root / f"{k}.log") for k in ("A", "B")]
            for failure in (subprocess.CalledProcessError(1, []), subprocess.TimeoutExpired([], 20)):
                with patch.object(review_batch.subprocess, "run", side_effect=failure), \
                        self.assertRaisesRegex(SystemExit, "A.batch.log"):
                    review_batch.run(root, records, [], 54321, 10)
                self.assertFalse(any(log.exists() for _, log in records))

    def test_private_game_reads_every_fresh_take_without_touching_the_project_registry(self):
        with TemporaryDirectory() as folder:
            root = Path(folder)
            home = root / "private game"
            saved = home / "Saved/ArtReview"
            records = [(root / f"Hero_{i}.json", root / f"Hero_{i}.log") for i in range(2)]
            names = [path.stem for path, _ in records]
            for i, (path, _) in enumerate(records):
                path.write_text(str(i))

            def play(cmd, **kwargs):
                self.assertIn("-UserDir=" + home.as_posix(), cmd)
                self.assertIn("-NoAssetRegistryCacheWrite", cmd)
                self.assertIn("-QuestTake=" + "+".join(names), cmd)
                self.assertFalse(any(key.startswith("QUEST_") for key in kwargs["env"]))
                for path, _ in records:
                    self.assertEqual((saved / path.name).read_bytes(), path.read_bytes())
                kwargs["stdout"].write(sample(names))

            with patch.dict(os.environ, QUEST_CHECK_PROJECT=str(root / "Quest.uproject"), QUEST_CHECK_USER_DIR=str(home)), \
                    patch.object(review_batch.subprocess, "run", side_effect=play):
                review_batch.run(root, records, ["-nullrhi"], 54321, 30)
            self.assertEqual("".join(log.read_text() for _, log in records), sample(names))

    def test_each_pass_must_begin_and_end_in_order_even_when_the_same_take_repeats(self):
        names = ["First", "First", "Last"]
        text = sample(names)
        parts = review_batch.split(text, names)
        self.assertEqual("".join(parts), text)
        for i, part in enumerate(parts):
            self.assertEqual([f"frame {i}"], [line for line in part.splitlines() if line.startswith("frame")])
        for broken in (text.replace("start 1", "start 0"), text.replace("end 1 First", "end 1 Last"),
                       text.replace("audit end 0", "missing"), text + sample(names), sample(names[:-1])):
            with self.subTest(broken=broken), self.assertRaises(ValueError):
                review_batch.split(broken, names)

    def test_a_bad_second_pass_never_publishes_the_first_or_uses_an_old_second_log(self):
        with TemporaryDirectory() as folder:
            root = Path(folder)
            records = [(root / f"{k}.json", root / f"{k}.log") for k in ("A", "B")]
            for take, log in records:
                take.write_text("{}")
                log.write_text("earlier")
            # Unreal can return status zero on Mac even after RequestExitWithStatus(1).
            for broken in (sample(["A"]), sample(["A", "B"]) + "LogJson: Warning: missing field",
                           "LogTemp: Error: Invalid Quest review batch\n" + sample(["A", "B"])):
                with patch.object(review_batch.subprocess, "run", side_effect=lambda *a, **kw: kw["stdout"].write(broken)), \
                        self.assertRaises(SystemExit):
                    review_batch.run(root, records, [], 12345, 100)
                self.assertEqual([log.read_text() for _, log in records], ["earlier", "earlier"])

    def test_one_motion_process_preserves_all_four_validators_the_clock_and_the_renderer(self):
        def render(cmd, **kwargs):
            names = next(s.split("=")[1].split("+") for s in map(str, cmd) if s.startswith("-QuestTake="))
            self.assertEqual(len(names), 4)
            self.assertEqual(len(set(names)), 1)
            self.assertTrue({"-QuestReviewBatch", "-RenderOffscreen", "-QuestQuality=Smooth", "-UseFixedTimeStep",
                             "-FPS=30", "-QuestStrikeAudit", "-QuestMotionAudit"} <= set(cmd))
            self.assertFalse(any(str(arg).startswith("-ExecCmds=") for arg in cmd))
            kwargs["stdout"].write(sample(names))

        with TemporaryDirectory() as folder, patch.object(check_hero_motion, "check") as check, \
                patch.object(review_batch.host, "free_port", return_value=12345), \
                patch.object(review_batch.subprocess, "run", side_effect=render) as run:
            check_hero_motion.rehearse(Path(folder), {}, batch=True)
            run.assert_called_once()
            self.assertEqual([call.args[0].stem for call in check.call_args_list],
                             ["MotionCut", "MotionRise", "MotionCross", "MotionThrust"])
            self.assertEqual([call.args[1] for call in check.call_args_list], [{}] * 4)
            self.assertFalse(list((Path(folder) / "Saved/ArtReview").glob("*.json")))

    def test_late_session_route_keeps_its_clock_and_every_departure_is_measured(self):
        with patch.object(check_travel, "prepare", side_effect=lambda key, *a: (key, key)), \
                patch.object(check_travel, "run") as single, patch.object(check_travel, "check") as check, \
                patch.object(review_batch, "run") as batch:
            check_travel.departures("male", 12345, False)
        single.assert_called_once_with("BossEnrage", 12345, "male")
        self.assertEqual([key for key, _ in batch.call_args.args[1]],
                         ["MeadowDeath", "BossDeath", "BossVictory", "DungeonDeath"])
        self.assertEqual([call.args[0] for call in check.call_args_list], list(check_travel.DEPARTURES))
