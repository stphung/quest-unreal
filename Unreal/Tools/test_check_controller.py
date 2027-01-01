"""Controller replay uses the normal game clock and handles either Vault Warden opening."""
import configparser
import unittest
from unittest.mock import patch

import check_controller


class ReplayTests(unittest.TestCase):
    def test_offscreen_replay_keeps_smooth_and_the_foreground_clock(self):
        with patch.object(check_controller.Game, "start", side_effect=InterruptedError) as start:
            with self.assertRaises(InterruptedError):
                check_controller.main()
        window, options = start.call_args.args
        self.assertFalse(window)
        self.assertNotIn("-UseFixedTimeStep", options)
        config = check_controller.ROOT / "Config"
        settings = configparser.ConfigParser()
        settings.read(config / "DefaultGameUserSettings.ini", encoding="utf-8")
        rate = settings.getint("/Script/Quest.QuestUserSettings", "FrameRateLimit")
        smooth = (config / "Smooth.txt").read_text().strip()
        self.assertIn(f"-ExecCmds={smooth},t.MaxFPS {rate}", options)


class VaultOpeningTests(unittest.TestCase):
    def setUp(self):
        self.start = {"walls": [[False] * 5 for _ in range(5)], "hero": [2, 2],
                      "boxes": [[1, 2], [3, 2], [2, 1], [2, 3]]}

    def test_walk_before_pushing(self):
        self.start["boxes"].remove([2, 3])
        self.assertEqual(check_controller.vault_step(self.start), ([2, 3], None))

    def test_surrounded_by_crates(self):
        self.start["walls"][0][2] = True
        self.start["walls"][4][2] = True
        self.start["boxes"].append([2, 0])
        self.assertEqual(check_controller.vault_step(self.start), ([2, 3], [2, 4]))

    def test_no_move_across_the_edge(self):
        start = {"walls": [[False, False, True, False]], "hero": [0, 1], "boxes": [[0, 0]]}
        with self.assertRaisesRegex(AssertionError, "Vault Warden"):
            check_controller.vault_step(start)


if __name__ == "__main__":
    unittest.main()
