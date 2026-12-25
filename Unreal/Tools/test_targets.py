import unittest

import targets
from targets import Target


def line(name, *box, press="Enter"):
    return "\t".join([f"[1]LogTemp: Display: QuestTarget {name}", *map(str, box), press, ""])


class TargetsTest(unittest.TestCase):
    def wrong(self, *found):
        return "\n".join(targets.problems("Still", found))

    def test_a_button_may_sit_on_a_row(self):
        row, button = Target(0, 0, 400, 50, "Row"), Target(350, 5, 390, 45, "Next")
        self.assertEqual("", self.wrong(row, button))
        self.assertIn("Row hides Next", self.wrong(button, row))

    def test_refuses_what_a_person_cannot_press(self):
        self.assertIn("only 10 × 40", self.wrong(Target(0, 0, 10, 40, "Enter")))
        self.assertIn("outside", self.wrong(Target(1580, 0, 1640, 40, "Enter")))
        self.assertIn("B covers part of A", self.wrong(Target(0, 0, 60, 60, "A"), Target(40, 0, 100, 60, "B")))
        self.assertEqual("", self.wrong(Target(0, 0, 60, 60, "A"), Target(58, 0, 100, 60, "B")))

    def test_an_interface_without_targets_fails(self):
        log = line("One", 0, 0, 60, 60)
        targets.check(log, ["One"])
        with self.assertRaisesRegex(SystemExit, "Only 1 of 2"):
            targets.check(log, ["One", "Two"])


if __name__ == "__main__":
    unittest.main()
