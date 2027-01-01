"""Controller replay, returning heroes and both Vault Warden openings."""
import configparser
import unittest
from unittest.mock import Mock, call, patch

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


class ReturningHeroTests(unittest.TestCase):
    def setUp(self):
        self.game = Mock()
        self.road = {"hero": "Nia", "panel": None}
        self.report = {"hero": "Nia", "panel": {"decision": {"mode": "OfflineWelcome"}},
                       "moments": {"card": "ShortReturn"}}
        self.ready = {"style": "Keyboard", "Gamepad_FaceButton_Bottom": "Enter"}

    def test_no_report_needs_no_input(self):
        self.assertIs(check_controller.resume_hero(self.game, "Nia", self.road), self.road)
        self.game.send.assert_not_called()

    def test_wait_for_continue_then_for_the_film_to_release_input(self):
        rolling = {"Gamepad_FaceButton_Right": "Escape", "Gamepad_FaceButton_Bottom": "SpaceBar"}
        repainted = dict(self.report, panel=dict(self.report["panel"], bounds=[38, 15, 82, 25]))
        self.game.frame.side_effect = [self.report, self.report, repainted, self.road, self.road]
        with patch.object(check_controller, "bindings", side_effect=[{}, rolling, self.ready]):
            self.assertEqual(check_controller.resume_hero(self.game, "Nia", self.report), self.road)
        self.assertEqual(self.game.mock_calls, [
            call.frame(), call.frame(), call.frame(), call.send(["key Enter"]), call.frame(),
            call.send(["wait-scene"]), call.frame()])

    def test_long_return_with_reduced_motion_can_offer_continue_immediately(self):
        report = dict(self.report, moments={"card": "LongReturn"})
        self.game.frame.side_effect = [report, self.road, self.road]
        with patch.object(check_controller, "bindings", return_value=self.ready):
            self.assertEqual(check_controller.resume_hero(self.game, "Nia", report), self.road)
        self.assertEqual(self.game.send.call_args_list, [call(["key Enter"]), call(["wait-scene"])])

    def test_wrong_hero_or_another_screen_never_gets_a_key(self):
        for change in ({"hero": "Orin"}, {"panel": {"lobby": {}}},
                       {"panel": {"decision": {"mode": "AchievementUnlocked"}}},
                       {"moments": {"card": "Haven"}}):
            changed = dict(self.report, **change)
            with self.subTest(change=change), self.assertRaises(AssertionError):
                check_controller.resume_hero(self.game, "Nia", changed)
            self.game.frame.return_value = changed
            with self.subTest(during=change), patch.object(check_controller, "bindings", return_value=self.ready):
                with self.assertRaises(AssertionError):
                    check_controller.resume_hero(self.game, "Nia", self.report)
        self.game.send.assert_not_called()

    def test_conflicting_buttons_time_out_without_input(self):
        self.game.frame.return_value = self.report
        hidden = dict(self.ready, Gamepad_FaceButton_Right="Escape")
        with patch.object(check_controller, "bindings", return_value=hidden), \
                patch.object(check_controller.time, "monotonic", side_effect=[0, 1, 61]):
            with self.assertRaisesRegex(AssertionError, "did not offer Continue"):
                check_controller.resume_hero(self.game, "Nia", self.report)
        self.game.send.assert_not_called()

    def test_stuck_report_fails_before_waiting_for_a_held_film(self):
        self.game.frame.return_value = self.report
        with patch.object(check_controller, "bindings", return_value=self.ready):
            with self.assertRaises(AssertionError):
                check_controller.resume_hero(self.game, "Nia", self.report)
        self.game.send.assert_called_once_with(["key Enter"])

    def test_wrong_hero_after_fade_fails(self):
        self.game.frame.side_effect = [self.report, self.road, dict(self.road, hero="Orin")]
        with patch.object(check_controller, "bindings", return_value=self.ready):
            with self.assertRaises(AssertionError):
                check_controller.resume_hero(self.game, "Nia", self.report)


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
