"""Check the film build with temporary files. No editor, renderer, codecs or player data."""
from pathlib import Path
import re
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

FILM = Path(__file__).resolve().parents[2] / "Cinematics/Departure-07"
with patch.object(sys, "path", [str(FILM), *sys.path]):
    import render as movie


RANDOM = re.compile(r"\b(?:rnd|jitter)\(")


def random_calls(code):
    """Every call that takes random numbers in more than one of its arguments."""
    for call in re.finditer(r"\b(?!for\b|if\b|while\b|switch\b)\w+\(", code):
        depth, start, parts = 0, call.end(), []
        for at in range(call.end(), len(code)):
            if code[at] in ")]}" and depth == 0 or code[at] == "," and depth == 0:
                parts.append(code[start:at])
                start = at + 1
                if code[at] != ",":
                    break
            depth += (code[at] in "([{") - (code[at] in ")]}")
        if sum(bool(RANDOM.search(part)) for part in parts) > 1:
            yield " ".join(code[call.start():at + 1].split())


class SceneTests(unittest.TestCase):
    def test_every_computer_rolls_the_same_dice(self):
        # C++ leaves the order of a call's arguments open. A Mac takes the first one first and Windows the
        # last, so two random numbers in one call would trade places. Name them on a line of their own.
        self.assertEqual(["f(rnd(), g(rnd(1,2)))"], list(random_calls("f(rnd(), g(rnd(1,2))); h(a,V{rnd(),rnd()}); k(rnd())")))
        for path in (*FILM.glob("*.hpp"), movie.ORIGINAL / "lift.hpp"):
            with self.subTest(path.name):
                self.assertEqual([], list(random_calls(re.sub(r"//.*", "", path.read_text(encoding="utf-8")))))


class SoundtrackTests(unittest.TestCase):
    def test_cut_06_supplies_its_own_commands(self):
        for script, inputs, output in (("score.sh", ["music-72s-9b34e0dffd93.wav"], "score.wav"),
                                       ("mix.sh", ["score.wav", "music-12s-", "music-18s-"], "mix.wav")):
            command = movie.mix.original(script, output="OUT/score.wav", dir="OUT")
            with self.subTest(script):
                files = [Path(command[at + 1]) for at, word in enumerate(command) if word == "-i"]
                self.assertEqual(len(inputs), len(files))
                for name, file in zip(inputs, files):
                    self.assertTrue(file.name.startswith(name), file)
                self.assertEqual(["ffmpeg", f"OUT/{output}"], [command[0], command[-1]])
                # The levels and cues reach FFmpeg exactly as cut 06 wrote them.
                graph = command[command.index("-filter_complex") + 1]
                self.assertIn(graph, (movie.ORIGINAL / script).read_text(encoding="utf-8"))
                self.assertIn("amix", graph)

    def test_an_unknown_variable_is_refused(self):
        with TemporaryDirectory() as folder, patch.object(movie.mix, "ORIGINAL", Path(folder)):
            (Path(folder) / "mix.sh").write_text('ffmpeg -i "$elsewhere/score.wav" \\\n "$dir/mix.wav"\n')
            with self.assertRaisesRegex(SystemExit, "elsewhere"):
                movie.mix.original("mix.sh", dir="OUT")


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
