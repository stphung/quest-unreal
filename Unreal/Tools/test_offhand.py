"""The hand audit must catch a wrong wrist even when the blade hits."""
from contextlib import redirect_stdout
from io import StringIO
import unittest

import check_offhand as audit


class OffHandTests(unittest.TestCase):
    def setUp(self):
        self.rows = [f"Quest offhand Bare {i} Aspen Starter 3 {i / 30} "
                     f"{max(0., .38 + (i - 23) / 30) if i >= 11 else 100} 0 0 0 1 45 0 45 0 0 0" for i in range(90)]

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

    def test_live_needs_the_thrust_and_its_return_on_the_requested_weapon(self):
        sword = [line.replace("Starter", "Sword") for line in self.rows]
        self.verify(sword, live=True, weapon="Sword")
        for rows in ([line.replace("Sword 3", "Sword 1") for line in sword], sword[21:25], sword[:35],
                     sword[:37] + sword[38:], sword[:25] + self.rows[25:]):
            with self.assertRaisesRegex(ValueError, "contact"):
                self.verify(rows, live=True, weapon="Sword")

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

    def test_bad_data_cannot_pass_as_a_still_hand(self):
        for rows in (self.rows[1:], self.rows + self.rows[:1],
                     [r.replace("45 0 45", "nan 0 45") for r in self.rows],
                     [r.replace("0 0 0 1 45", "0 0 0 0 45") for r in self.rows],
                     [r.replace("Aspen", "Rowan") for r in self.rows]):
            with self.assertRaises(ValueError):
                self.verify(rows)
