"""Compare the Deep's ground probes with the places used by its builders."""
import unittest

import check_ground


class BuildingTest(unittest.TestCase):
    def test_only_the_first_third_and_fourth_builders_stand_at_the_site(self):
        yard = (check_ground.ROOT / 'Source/Quest/Taproot.cpp').read_text(encoding='utf-8')
        work = check_ground.table(yard, 'V Work(')
        self.assertEqual(30, len(work))
        stops = check_ground.places()['Work']
        self.assertNotIn((-128, 620, True), stops)
        self.assertEqual([(x, y, True) for i, (x, y, _) in enumerate(work) if i % 5 in (0, 2, 3)], stops)

    def test_both_carriers_have_ground_probes_while_a_tower_goes_up(self):
        fetching = check_ground.places()['Fetching']
        for start, end in [((-196, 770), (-150, 606)), ((-232, 184), (-200, 270))]:
            with self.subTest(start=start):
                first, last = fetching.index((*start, True)), fetching.index((*end, True))
                self.assertGreater(last, first + 1)
                self.assertTrue(all(not stop for x, y, stop in fetching[first + 1:last]))


if __name__ == '__main__':
    unittest.main()
