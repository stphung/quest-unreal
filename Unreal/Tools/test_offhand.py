"""The hand audit must catch a wrong wrist even when the blade hits."""
from contextlib import redirect_stdout
from io import StringIO
import unittest
from unittest.mock import patch

import check_offhand as audit


class OffHandTests(unittest.TestCase):
    def setUp(self):
        self.rows = [f"Quest offhand Bare {i} Aspen Starter 3 {i / 30} "
                     f"{max(0., .38 + (i - 23) / 30) if i >= 11 else 100} 0 0 0 1 45 0 45 27.5 0.0 0 0 0" for i in range(90)]

    def verify(self, rows, live=False, weapon="Starter", name="Bare"):
        with redirect_stdout(StringIO()):
            audit.check("\n".join(rows), "Aspen", {name: weapon}, live)

    def test_guard_and_thrust(self):
        self.verify(self.rows)
        self.verify(self.rows, live=True)
        for rows in (self.rows[:21], self.rows[:22] + self.rows[23:],
                     [line.replace("Starter", "Sword") for line in self.rows]):
            with self.assertRaisesRegex(ValueError, "contact"):
                self.verify(rows, live=True)

    def test_steady_guard_cannot_hide_a_folded_free_wrist(self):
        self.rows[10] = self.rows[10].replace("45 0 45", "59.334 0 45")
        for live in (False, True):
            with self.assertRaisesRegex(ValueError, "free wrist"):
                self.verify(self.rows, live=live)

    def test_centered_grip_does_not_excuse_a_folded_sword_wrist(self):
        for sample, fault in (("112.663 0.0", "sword wrist"), ("27.5 1.0", "hilt offset"),
                              ("-1 -1", "missing visible grip"), ("nan 0.0", "Invalid")):
            rows = self.rows.copy()
            rows[10] = rows[10].replace("27.5 0.0", sample)
            with self.subTest(sample=sample), self.assertRaisesRegex(ValueError, fault):
                self.verify(rows)

    def test_live_needs_the_thrust_and_its_return_on_the_requested_weapon(self):
        dagger = [line.replace("Starter", "Dagger") for line in self.rows]
        self.verify(dagger, live=True, weapon="Dagger")
        for rows in ([line.replace("Dagger 3", "Dagger 1") for line in dagger], dagger[21:25], dagger[:35],
                     dagger[:37] + dagger[38:], dagger[:25] + self.rows[25:]):
            with self.assertRaisesRegex(ValueError, "contact"):
                self.verify(rows, live=True, weapon="Dagger")

    def test_live_also_needs_the_fast_rising_cut_on_long_one_handed_weapons(self):
        for weapon in ("Sword", "Axe", "Mace"):
            drive = [line.replace("Starter", weapon) for line in self.rows]
            rise = [f"Quest offhand Bare {90+i} Aspen {weapon} 1 {3+i/30} {i/30} 0 0 0 1 45 0 45 27.5 0.0 0 0 0"
                    for i in range(13)]
            self.verify(drive + rise, live=True, weapon=weapon)
            for rows in (drive, drive + rise[:10], drive + rise[:9] + rise[10:]):
                with self.assertRaisesRegex(ValueError, "missing continuous ReturnCut"):
                    self.verify(rows, live=True, weapon=weapon)
            rise[9] = rise[9].replace("0 0 0 1 45", "0 0 1 0 45")
            with self.assertRaisesRegex(ValueError, r"(?s)missing continuous Drive.*98 to 99.*ReturnCut"):
                self.verify(rise, live=True, weapon=weapon)

    def test_spear_needs_the_crosscut_even_when_the_drive_passes(self):
        drive = [line.replace("Starter", "Spear").replace("45 0 45", "45 46 0") for line in self.rows]
        cross = [f"Quest offhand Bare {90+i} Aspen Spear 2 {3+i/30} {min(.38, i/30)} 0 0 0 1 45 46 0 -1 -1 0 0 0"
                 for i in range(13)]
        self.verify(drive + cross, live=True, weapon="Spear")
        for rows in (drive, drive + cross[:-1], drive + cross[:6] + cross[7:]):
            with self.assertRaisesRegex(ValueError, "missing continuous Crosscut"):
                self.verify(rows, live=True, weapon="Spear")
        cross[10] = cross[10].replace("45 46", "45 -27")
        with self.assertRaisesRegex(ValueError, "100 lost forward grip"):
            self.verify(drive + cross, live=True, weapon="Spear")

    def test_missing_drive_can_extend_same_log_but_never_discards_a_failure(self):
        lines = [r.replace("Bare", "Aspen") for r in self.rows]
        short = "\n".join(lines[:22]) + "\nQuest offhand Aspen"
        full = "\n".join(lines) + "\n"
        for records, words, waits in (([full, full], "", 0), ([short, full, full], "", 1),
                                      ([short, short, full.replace("45 0 45", "45 0 5")], "hilt", 2),
                                      ([short, short, ""], "missing continuous Drive", 2)):
            with patch.object(audit, "Game") as game, redirect_stdout(StringIO()):
                session = game.return_value
                log = session.send.return_value / "game.log"
                log.read_text.side_effect = records
                if words:
                    with self.assertRaisesRegex(ValueError, words):
                        audit.encounter("female", "Aspen", "Starter")
                else:
                    audit.encounter("female", "Aspen", "Starter")
                self.assertEqual([call.args[0] for call in session.send.call_args_list[1:]],
                                 [["wait 9"]] + [["wait 7"]] * waits)
                session.start.assert_called_once()
                session.stop.assert_called_once()

    def test_controlled_needs_real_windup_and_recovery_and_checks_late_turns(self):
        for index in (15, 27, 41):
            rows = self.rows.copy()
            parts = rows[index].split()
            parts[8] = "100"
            rows[index] = " ".join(parts)
            with self.assertRaisesRegex(ValueError, "thrust cue"):
                self.verify(rows)
        self.rows[59] = self.rows[59].replace("0 0 0 1 45", "0 0 1 0 45")
        with self.assertRaisesRegex(ValueError, "58.*59"):
            self.verify(self.rows)

    def test_consecutive_frame_numbers_cannot_hide_skipped_motion(self):
        rows = []
        for i, source in enumerate((11, 22, 23, 42, 44)):
            fields = self.rows[source].split()
            fields[3], fields[7] = str(i), str(i / 30)
            rows.append(" ".join(fields))
        with self.assertRaisesRegex(ValueError, "contact"):
            self.verify(rows, live=True)

    def test_interruption_and_missing_cue(self):
        for name, reset in (("BareCancel", 17), ("BareMiss", 0)):
            rows = [row.replace("Bare", name) for row in self.rows]
            with self.assertRaisesRegex(ValueError, "unexpected attack"):
                self.verify(rows, name=name)
            for i in range(reset, len(rows)):
                fields = rows[i].split()
                fields[6], fields[8] = "-1", "100"
                rows[i] = " ".join(fields)
            self.verify(rows, name=name)

    def test_diving_target_needs_its_own_measured_position_at_contact(self):
        rows = "Quest guard mark Bare 23 0 104 80\nQuest guard mark BareDive 23 0 90 81"
        with redirect_stdout(StringIO()):
            audit.check_targets(rows, ["Bare"])
        for wrong in (rows.splitlines()[0], rows + "\n" + rows, rows.replace("90 81", "104 80"),
                      rows.replace("90 81", "90 nan"), rows.replace("Dive 23", "Dive 22")):
            with self.assertRaises(ValueError):
                audit.check_targets(wrong, ["Bare"])

    def test_angle_ignores_quaternion_sign_but_detects_adjacent_jump(self):
        self.rows[22] = self.rows[22].replace("0 0 0 1 45", "0 0 0 -1 45")
        self.verify(self.rows)
        self.rows[22] = self.rows[22].replace("0 0 0 -1 45", "0 0 1 0 45")
        with self.assertRaisesRegex(ValueError, "21.*22"):
            self.verify(self.rows)

    def test_each_visible_surface(self):
        with self.assertRaisesRegex(ValueError, "hilt"):
            self.verify([r.replace("45 0 45", "45 5 5") for r in self.rows])
        for hit in ("1 0 0", "0 1 0", "0 0 1"):
            self.rows[21] = self.rows[21][:-5] + hit
            with self.subTest(hit=hit), self.assertRaisesRegex(ValueError, "21"):
                self.verify(self.rows)

    def test_guide_must_be_on_the_correct_side_and_on_the_shaft(self):
        for weapon, grip in (("Spear", "46 0"), ("Greatsword", "-21 0")):
            def held(at):
                return [line.replace("Starter", weapon).replace("45 0 45", "45 " + at) for line in self.rows]
            self.verify(held(grip), weapon=weapon)
            for wrong in ("0 0", grip[:-1] + "10"):
                with self.assertRaisesRegex(ValueError, "grip"):
                    self.verify(held(wrong), weapon=weapon)

    def test_bare_support_checks_the_selected_attack_and_both_hands(self):
        for move in range(len(audit.strikes.STROKES)):
            rows = [line.replace("Starter 3", f"Greatsword {move}").replace("45 0 45", "45 -21 0")
                    for line in self.rows]

            def inspect(samples, attack=move):
                with redirect_stdout(StringIO()):
                    audit.check("\n".join(samples), "Aspen", {"Bare": "Greatsword"}, False, attack)

            inspect(rows)
            with self.assertRaisesRegex(ValueError, "cue"):
                inspect(rows, (move + 1) % 4)
            for bad, fault in (("108 0.0", "sword wrist"), ("28 2.5", "hilt offset")):
                rows2 = rows.copy()
                rows2[23] = rows2[23].replace("27.5 0.0", bad)
                with self.assertRaisesRegex(ValueError, fault):
                    inspect(rows2)

    def test_bad_data_cannot_pass_as_a_still_hand(self):
        for rows in (self.rows[1:], self.rows + self.rows[:1],
                     [r.replace("45 0 45", "nan 0 45") for r in self.rows],
                     [r.replace("0 0 0 1 45", "0 0 0 0 45") for r in self.rows],
                     [r.replace("Aspen", "Rowan") for r in self.rows]):
            with self.assertRaises(ValueError):
                self.verify(rows)
