"""The editor audit must reject a pose dump, missed cue or floating rear palm."""
from contextlib import redirect_stdout
from io import StringIO
import os
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest import mock

import check_hero_motion
from check_hero_motion import check, check_rivals


class MotionLog(unittest.TestCase):
    def test_loading_outfits_keeps_only_the_supervisor_markers_for_the_rehearsal(self):
        marker = str(check_hero_motion.ROOT / "Quest.uproject")
        with mock.patch.dict(os.environ, QUEST_CHECK_PROJECT=marker, QUEST_CHECK_ZEN=marker, QUEST_PERSONAL_SAVE="1",
                             QUEST_CHECK_USER_DIR="another game"), \
                mock.patch.object(check_hero_motion.bridge, "load") as load, mock.patch.object(check_hero_motion, "cases"):
            load.return_value.quest_step.return_value = b"{}"
            check_hero_motion.outfits()
            self.assertEqual({k: v for k, v in os.environ.items() if k.startswith("QUEST_")},
                             {"QUEST_CHECK_PROJECT": marker, "QUEST_CHECK_ZEN": marker})

    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.path = Path(folder.name) / "shot.log"
        self.rows = [f"Quest motion hero {i} 100 0 0 0 -70 120 10" for i in range(90)]
        self.rows[23] = "Quest motion hero 23 .38 0 1 1 -35 143 10"

    def verify(self, rows, name="hero", slide=False):
        self.path.write_text("\n".join(row.replace("hero", name) + (" 2" if slide and i == 23 else " 0") + " 0 0 1 2 3"
                                       for i, row in enumerate(rows)))
        with redirect_stdout(StringIO()):
            check(self.path, [name])

    def test_starter_requires_fitted_contact_on_the_selected_clip(self):
        cases = {"femaleStarterReply": {"enemy": "Grass Hare", "studyReply": .1}}
        line = "Quest blade cue Starter femaleStarterReply GrassHare 0.50000 HeroThrust 1.2 1.0 1.2 1"
        check_hero_motion.check_blades(line, cases, "Thrust")
        for bad in ("", line + "\n" + line, line.replace("GrassHare", "FieldBoar"), line.replace("0.50000", ".38"),
                    line.replace("HeroThrust", "HeroCut"), line.replace("1.2 1.0", ".8 1.0"),
                    line.replace("1.0", "0"), line.replace("1.0", "nan"), line[:-1] + "0"):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                check_hero_motion.check_blades(bad, cases, "Thrust")
        cancelled = {"femaleStarterCancel": {"enemy": "Grass Hare"}}
        line = "Quest blade cue Starter femaleStarterCancel GrassHare 100 None 0 0 0 0"
        check_hero_motion.check_blades(line, cancelled, "Thrust")
        for bad in (line.replace("None", "HeroCut"), line[:-1] + "1"):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                check_hero_motion.check_blades(bad, cancelled, "Thrust")

    def test_wrong_weapon_cannot_certify_a_contact(self):
        cases = {"maleDaggerReply": {"enemy": "Grass Mantis", "studyReply": .1}}
        line = "Quest blade cue Dagger maleDaggerReply LeafMantis .5 HeroCut 1.13 1 1.13 1"
        check_hero_motion.check_blades(line, cases, "Cut")
        with self.assertRaises(ValueError):
            check_hero_motion.check_blades(line.replace("Dagger ", "Sword "), cases, "Cut")

    def test_complete_log(self):
        self.verify(self.rows)

    def test_low_guard_compares_contact_points_on_all_four_strokes(self):
        logs = [self.path.with_name(f"stroke{i}.log") for i in range(4)]
        # Identical tips do not imply identical contacts along the blade.
        prefix = "Quest gesture heroBeetle 23 .38 " + "0 " * 13
        hit = prefix + "0 135 73 1 1"
        for log in logs:
            log.write_text(hit)
        logs[0].write_text(prefix + "0 132 73 1 1")
        check_hero_motion.check_low_guard(logs, ["heroBeetle"])
        for bad in ("", hit + "\n" + hit, prefix + "nan 135 73 1 1", prefix + "0 129 75 1 1"):
            logs[0].write_text(bad)
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                check_hero_motion.check_low_guard(logs, ["heroBeetle"])

    def test_planted_feet(self):
        with self.assertRaises(ValueError):
            self.verify(self.rows, slide=True)

    def test_cancel_and_absent_cue(self):
        rows = self.rows.copy()
        rows[23] = "Quest motion hero 23 100 0 0 0 -70 120 10"
        self.verify(rows, "heroMiss")
        with self.assertRaises(ValueError):
            self.verify(rows, "heroCancel")
        rows[16] = "Quest motion hero 16 .15 0 1 0 -66 122 10"
        self.verify(rows, "heroCancel")
        with self.assertRaises(ValueError):
            self.verify(rows, "heroMiss")

    def test_requires_every_frame(self):
        for rows in (self.rows[:-1], self.rows + [self.rows[0]]):
            with self.assertRaises(ValueError):
                self.verify(rows)

    def test_motion_and_contact_failures(self):
        for frame, sample in (
            (23, ".38 0 0 1 -35 143 10"),  # no active montage
            (23, ".38 0 1 0 -35 143 10"),  # above the ducking serpent
            (23, ".41 0 1 1 -35 143 10"),  # late
            (23, ".38 0 1 1 -80 222 10"),  # charging opponent drags the hilt overhead
            (28, ".55 3.14 1 0 -45 103 10"),  # support hand leaves the grip
            (28, ".55 nan 1 0 -45 103 10"),
            (28, ".55 0 1 0 -45 103 -5"),  # crosses the ground
            (80, "100 0 1 0 -70 120 10"),  # no return to guard
            (80, "100 0 0 0 -45 155 10"),  # montage ended, hilt didn't settle
        ):
            rows = self.rows.copy()
            rows[frame] = f"Quest motion hero {frame} {sample}"
            with self.subTest(sample=sample), self.assertRaises(ValueError):
                self.verify(rows)

class Rehearsal(unittest.TestCase):
    def test_every_tick_is_a_thirtieth_of_a_second_without_waiting_for_the_clock(self):
        with TemporaryDirectory() as folder, mock.patch.object(check_hero_motion, "check"), \
                mock.patch("subprocess.run") as run:
            check_hero_motion.rehearse(Path(folder), {})
        self.assertEqual(4, run.call_count)
        for move, call in enumerate(run.call_args_list):
            command = call[0][0]
            self.assertIn(f"-QuestStroke={move}", command)
            self.assertLessEqual({"-UseFixedTimeStep", "-FPS=30", "-RenderOffscreen"}, set(command))
            self.assertIn("-QuestQuality=Smooth", command)
            self.assertFalse(any(str(part).startswith("-ExecCmds=") for part in command))
            smooth = (check_hero_motion.ROOT / "Config/Smooth.txt").read_text()
            self.assertNotIn("MaxFPS", smooth)
            self.assertIn("r.Lumen.HardwareRayTracing 0", smooth)


class EnemyContact(unittest.TestCase):
    def test_missed_frame_requires_a_visible_aligned_response(self):
        name = "femalePlainRivalBoarMiss"
        before = f"Quest rival {name} 60 FieldBoar 1 .36 90 19 -80 118 0 0 0"
        after = f"Quest rival {name} 61 FieldBoar 1 .40 90 19 -84 120 1 -82 119"
        lines = [f"Quest rival {name} {i} FieldBoar 1 100 90 19 10 118 0 0 0"
                 for i in range(12, 90) if i not in (60, 61)]
        text = "\n".join([*lines, before, after])
        check_rivals(text, [name])
        for broken in (text.replace(after, ""), text.replace("1 -82", "0 -82"),
                       text.replace("1 -82", "1 -77"), text.replace(before, after),
                       text.replace("90 19", "90 -1"), text.replace("90 19", "95 19", 1),
                       text.replace("FieldBoar", "GrassHare"), text.replace("FieldBoar 1", "FieldBoar 1.13")):
            with self.assertRaises(ValueError):
                check_rivals(broken, [name])
