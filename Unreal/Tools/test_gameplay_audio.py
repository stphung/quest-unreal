"""The normal build and test suite do not need a private audio library."""
from pathlib import Path
from tempfile import TemporaryDirectory
import json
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

    def test_only_approved_masters_enter_the_game(self):
        self.assertEqual(set(json.loads(audio.APPROVAL.read_text())), audio.MASTERS)
        self.assertEqual(len(audio.MASTERS), 51)
        (self.root / "PlateLight.wav").unlink()
        manifest = self.root / "masters.json"
        manifest.write_text(json.dumps({n: audio.digest(self.root / (n + ".wav")) for n in audio.MASTERS}))
        with mock.patch.object(audio, "APPROVAL", manifest):
            self.assertEqual(set(audio.approved(self.root)), audio.MASTERS)
            self.write("Tide", frames=20)
            with self.assertRaisesRegex(ValueError, "Tide"):
                audio.approved(self.root)

    def test_build_requires_an_intact_set_when_configured_or_packaging(self):
        with mock.patch.object(audio, "ROOT", self.root), mock.patch.object(Path, "home", return_value=self.root), \
                mock.patch.dict(audio.os.environ, {"QUEST_AUDIO_WAVES": ""}):
            audio.ensure()
            with self.assertRaisesRegex(RuntimeError, "QUEST_AUDIO_WAVES"):
                audio.ensure(required=True)
            bank = self.root / "Content" / audio.PRODUCTION
            bank.mkdir(parents=True)
            for name in audio.MASTERS:
                (bank / (name + ".uasset")).write_bytes(b"wave")
            receipt = self.root / "Saved/Audio/ActOne.json"
            receipt.parent.mkdir(parents=True)
            receipt.write_text(json.dumps(audio.inventory(bank)))
            audio.ensure(required=True)
            (bank / "SwingLight.uasset").write_bytes(b"study")
            with self.assertRaisesRegex(RuntimeError, "stale"):
                audio.ensure()
            (bank / "SwingLight.uasset").unlink()
            (bank / "Meadow.uasset").write_bytes(b"replacement")
            with self.assertRaisesRegex(RuntimeError, "stale"):
                audio.ensure(required=True)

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
