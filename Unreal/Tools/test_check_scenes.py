"""Scene discovery runs without starting a game or loading Unreal."""
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

import check_scenes


class SceneDiscoveryTests(unittest.TestCase):
    def test_setup_and_stereo_samples_belong_to_the_same_scene(self):
        setup = "Quest scene Haven set up in 42 ms"
        made = "Quest scene Haven made in 0.25 s with 96000 audio samples"
        check_scenes.check_scene("Haven", made + "\n" + setup)
        for bad in (setup, made, made.replace("Haven", "FirstPrestige") + setup,
                    made.replace("96000", "0") + setup, made.replace("96000", "13") + setup):
            with self.assertRaises(AssertionError):
                check_scenes.check_scene("Haven", bad)

    def test_all_theater_moments_and_the_walk_study(self):
        root = check_scenes.ROOT
        moments = (root / "Bridge/src/moments.rs").read_text(encoding="utf-8")
        all_names = set(moments.split("moments! {", 1)[1].split("}", 1)[0].split())
        # Playbill gives these to Arrivals, CorePulse and the Deep.
        elsewhere = {"ZoneBoss", "NewRegion", "CorePayout", "RedFault", "MirrorScar", "BlackMouth",
                     "HollowThrone", "WailingReach", "Gateway", "GuildRank", "FirstLoss"}
        names = check_scenes.scene_names(root / "Source/Quest")
        self.assertIn("FirstAscension", names)
        self.assertCountEqual(names, (all_names - elsewhere) | {"Walk"})

    def test_only_active_billing_definitions_supply_names(self):
        with TemporaryDirectory() as folder:
            source = Path(folder)
            (source / "Films.cpp").write_text('''
// const Billing Old(TEXT("Unused"), TEXT("Old"), TEXT(""), Make);
/*
static const Billing Draft(TEXT("Draft"), TEXT("Old"), TEXT(""), Make);
*/
const Billing *Found = Find(TEXT("Lookup"));
static const Billing First(TEXT("Haven"), TEXT("Label"), TEXT(""), Make);
    const Billing Second(
        TEXT("FirstAscension"), TEXT("Label"), TEXT(""), Make);
''', encoding="utf-8")
            self.assertEqual(check_scenes.scene_names(source), ["Haven", "FirstAscension"])


if __name__ == "__main__":
    unittest.main()
