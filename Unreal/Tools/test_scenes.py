"""Keep every cinematic open to any hero that a player makes."""
from pathlib import Path
import re
import unittest

SOURCE = Path(__file__).resolve().parents[1] / "Source/Quest"
NAMED = re.compile(r"\bRowan\b(?!::)|\bAspen\b|\bFigure::")


class SceneTests(unittest.TestCase):
    def test_ascension_quills_keep_their_size(self):
        scene = (SOURCE / "FirstAscension.cpp").read_text(encoding="utf-8")
        # The caught feathers become the crest. Only move and turn them.
        quill = r"\bLoose(?:\[\w+\])?->Set"
        self.assertNotRegex(scene, quill + r"(?:World|Relative)(?:Transform|Scale3D)")
        self.assertRegex(scene, quill + r"WorldLocationAndRotation\(")

    def test_no_scene_names_a_hero(self):
        scenes = {path.name: text for path in SOURCE.glob("*.cpp")
                  if re.search(r"#include \"(?:Cinema|Scenery|Score)\.h\"", text := path.read_text(encoding="utf-8"))
                  and path.name != "Meadow.cpp"}
        self.assertIn("HavenFound.cpp", scenes)
        for name, text in scenes.items():
            with self.subTest(name):
                self.assertEqual([], NAMED.findall(text), "Ask Cinema::Measure for the body's measures instead")


if __name__ == "__main__":
    unittest.main()
