"""The normal build and test suite do not need a private audio library."""
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest import mock
import wave

import gameplay_audio as audio
import playtest


class LibraryTest(unittest.TestCase):
    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        for name in audio.LIBRARY:
            self.write(name)

    def write(self, name, rate=48000, channels=2, width=2, frames=10):
        with wave.open(str(self.root / (name + ".wav")), "wb") as clip:
            clip.setparams((channels, width, rate, 0, "NONE", ""))
            clip.writeframes(bytes(frames * channels * width))

    def test_complete(self):
        self.write("Unrelated")
        self.assertEqual(len(audio.LIBRARY), 54)
        self.assertEqual(set(audio.sources(self.root)), audio.LIBRARY)

    def test_missing_alternate(self):
        (self.root / "PlateLight.wav").unlink()
        with self.assertRaisesRegex(FileNotFoundError, "PlateLight"):
            audio.sources(self.root)

    def test_wrong_format(self):
        for options in (dict(rate=44100), dict(channels=1), dict(width=3), dict(frames=0)):
            self.write("Meadow", **options)
            with self.subTest(options=options), self.assertRaisesRegex(ValueError, "Meadow"):
                audio.sources(self.root)

    def test_short_read(self):
        file = self.root / "Stream.wav"
        file.write_bytes(file.read_bytes()[:-4])
        with self.assertRaisesRegex(ValueError, "Stream"):
            audio.sources(self.root)


class CaptureTest(unittest.TestCase):
    def test_offscreen_is_silent_unless_rendering_a_mix(self):
        for capture in (False, True):
            with self.subTest(capture=capture), TemporaryDirectory() as temp, \
                    mock.patch.object(playtest, "ROOT", Path(temp)), \
                    mock.patch.object(playtest.subprocess, "Popen") as start, \
                    mock.patch.object(playtest, "wait_for_editor"), \
                    mock.patch.object(playtest.Game, "send"), mock.patch("builtins.print"):
                start.return_value.pid = 1234
                game = playtest.Game("Audio")
                game.start(False, [], audio=capture)
                command = start.call_args.args[0]
                self.assertIn("-RenderOffscreen", command)
                self.assertEqual("-NonRealtimeAudio" in command, capture)
                self.assertEqual("-nosound" in command, not capture)
