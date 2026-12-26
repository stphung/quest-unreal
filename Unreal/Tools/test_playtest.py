"""Keep a terminal in step with the game that it plays."""
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest import mock

import playtest


class AnswerTests(unittest.TestCase):
    def test_an_answer_that_something_else_still_reads_is_read_again(self):
        # As a virus scanner on Windows does with every new file.
        real, refused = Path.read_bytes, []

        def busy(path):
            if len(refused) < 2:
                refused.append(path)
                raise PermissionError(13, "Permission denied")
            return real(path)

        with TemporaryDirectory() as folder:
            game = playtest.Game("Robot")
            game.note = Path(folder) / "running.json"
            (Path(folder) / "0.out").write_text("Nothing on the screen does this")
            with mock.patch.object(Path, "read_bytes", busy), \
                    mock.patch.object(game, "running", return_value=dict(folder=folder)):
                with self.assertRaisesRegex(SystemExit, "Nothing on the screen does this"):
                    game.send(["press Menu:Open"])
        self.assertEqual(2, len(refused))


if __name__ == "__main__":
    unittest.main()
