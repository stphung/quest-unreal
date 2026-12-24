"""Check the film build with temporary files. No editor, renderer, codecs or player data."""
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

FILM = Path(__file__).resolve().parents[2] / "Cinematics/Departure-07"
with patch.object(sys, "path", [str(FILM), *sys.path]):
    import render as movie


class FilmBuildTests(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.game = self.root / "game.mp4"
        self.game.write_bytes(b"original")
        self.cache = self.root / "cache"
        self.cache.mkdir()
        paths = patch.multiple(movie, GAME=self.game, CACHE=self.cache, UE=self.root / "Unreal")
        paths.start()
        self.addCleanup(paths.stop)
        movie.remember(self.game, "source A")

    def test_identical_movie_never_invokes_encoder(self):
        with patch.object(movie, "encode") as encode:
            movie.produce(self.game, "source A", False)
            encode.assert_not_called()
        self.assertFalse(movie.current(self.game, "source B"))

    def test_same_length_edit_and_missing_receipt_are_preserved(self):
        self.game.write_bytes(b"modified")
        self.assertFalse(movie.current(self.game, "source A"))
        for stamp in (True, False):
            if not stamp:
                movie.receipt(self.game).unlink()
            with self.subTest(receipt=stamp), self.assertRaises(SystemExit):
                movie.preserve(self.game, False)
        self.assertEqual(self.game.read_bytes(), b"modified")

    def test_invalid_render_keeps_last_verified_cut(self):
        def fake_encode(target, width, samples, source):
            target.write_bytes(b"failed")
        with patch.object(movie, "print"), patch.object(movie, "encode", fake_encode), \
                patch.object(movie.verify, "verify", side_effect=ValueError("bad frame")), \
                self.assertRaisesRegex(ValueError, "bad frame"):
            movie.produce(self.game, "source B", False)
        self.assertTrue(movie.current(self.game, "source A"))
        self.assertEqual((self.cache / "review-game.mp4").read_bytes(), b"failed")

    def test_staging_refuses_to_overwrite_another_cut_or_link(self):
        movie.stage_movie(False)
        staged = movie.UE / "Content/Movies" / self.game.name
        self.assertEqual(staged.read_bytes(), self.game.read_bytes())
        staged.write_bytes(b"local edit")
        with self.assertRaises(SystemExit):
            movie.stage_movie(False)
        self.assertEqual(staged.read_bytes(), b"local edit")
        staged.unlink()
        staged.symlink_to(self.game)
        with self.assertRaises(SystemExit):
            movie.stage_movie(True)
        self.assertTrue(movie.current(self.game, "source A"))

    def test_unknown_render_target_is_never_followed(self):
        redirected = self.root / "redirect.mp4"
        redirected.symlink_to(self.game)
        for force in (True, False):
            with self.subTest(force=force), self.assertRaises(SystemExit):
                movie.preserve(redirected, force)
        self.assertTrue(movie.current(self.game, "source A"))
