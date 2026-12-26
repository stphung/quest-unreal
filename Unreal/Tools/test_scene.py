"""Checks for the tool that looks at scenes, without a game."""
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

import scene


class LogTests(unittest.TestCase):
    def test_the_end_of_a_scene_is_found_in_a_log_from_windows(self):
        with TemporaryDirectory() as folder:
            log = Path(folder) / "game.log"
            log.write_bytes(b"An earlier line\r\n" * 200)
            seen = log.stat().st_size
            with log.open("ab") as more:
                more.write(b"Quest scene Haven: 60.0 fps, 20 ms longest frame\r\n")
            self.assertEqual(scene.since(log, seen).strip(), "Quest scene Haven: 60.0 fps, 20 ms longest frame")


if __name__ == "__main__":
    unittest.main()
