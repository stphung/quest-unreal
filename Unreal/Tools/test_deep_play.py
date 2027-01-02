"""The Deep playtest, without Unreal, Cargo or a checkpoint from ascent.py."""
from contextlib import contextmanager
import json
import os
import os
from pathlib import Path
import re
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch

import deep_bot
import deep_library
import deep_play
import deep_run
import deep_window
import playclock

REPO = Path(__file__).resolve().parents[2]


class PlaytestTest(unittest.TestCase):
    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name).resolve()
        self.ascent, self.deck = self.root / "Ascent", self.root / "Playtests"
        swap = patch.object(deep_run, "DECK", self.deck)
        swap.start()
        self.addCleanup(swap.stop)

    def checkpoint(self, run, tick, deepest=None, gateway=False, clock=1_000_000):
        save = self.ascent / f"run-{run}/save-{tick}"
        save.mkdir(parents=True)
        (save / "clock").write_text(str(clock))
        (save / "rowan.json").write_text(json.dumps({"last_save_time": clock // 1000}))
        if deepest:
            state = {"deepest_layer_reached": deepest, "gateway_opened": gateway}
            (save / "deep.json").write_text(json.dumps({"persistent": state}))
        return save


class CheckpointTest(PlaytestTest):
    def choose(self, start):
        return deep_run.choose(start, deep_run.checkpoints([self.ascent]))

    def test_takes_the_first_save_of_a_depth_from_the_run_that_goes_deepest(self):
        self.checkpoint("short", 5, 7)
        self.checkpoint("long", 20, 7)
        self.checkpoint("long", 9, 3)
        first = self.checkpoint("long", 10, 7)
        self.checkpoint("long", 100, 30)
        gateway = self.checkpoint("long", 101, 30, gateway=True)
        self.assertEqual(first, self.choose("L7"))
        self.assertEqual(first, self.choose("l7"))
        self.assertEqual(gateway, self.choose("gateway"))
        self.assertEqual(first, self.choose("10"))
        # Only the shorter run has this moment.
        self.assertEqual("run-short", self.choose("5").parent.name)

    def test_a_save_from_before_the_deep_is_no_beginning(self):
        self.checkpoint("only", 1)
        later = self.checkpoint("only", 2, 1)
        self.assertEqual([[later]], deep_run.checkpoints([self.ascent]))

    def test_says_what_there_is(self):
        with self.assertRaisesRegex(SystemExit, "no checkpoints.*ascent.py"):
            self.choose("L1")
        self.checkpoint("only", 1, 3)
        self.checkpoint("only", 2, 12)
        for start in ("L4", "gateway", "3", "deepest"):
            with self.assertRaisesRegex(SystemExit, "L3, L12, gateway"):
                self.choose(start)


class ClockTest(PlaytestTest):
    def test_the_game_goes_on_from_the_moment_of_the_checkpoint(self):
        self.checkpoint("only", 1, 3, clock=5_000_000)
        with patch.object(deep_run, "milliseconds", return_value=9_000_000):
            run = deep_run.prepare("L3", "one", [self.ascent])
        self.assertEqual(5_000_000, 9_000_000 + int((run / "clock").read_text()))

    def test_no_time_passes_while_nobody_plays(self):
        self.checkpoint("only", 1, 3, clock=5_000_000)
        run = deep_run.prepare("L3", "one", [self.ascent])
        (run / "Saved/QuestProfiles/rowan.json").write_text(json.dumps({"last_save_time": 6_000}))
        with patch.object(deep_run, "milliseconds", return_value=50_000_000):
            deep_run.rewind(run)
        self.assertEqual(6_000_000, 50_000_000 + int((run / "clock").read_text()))


class IsolationTest(PlaytestTest):
    def run_of(self, name="one"):
        if not self.ascent.exists():
            self.checkpoint("only", 1, 3)
        return deep_run.prepare("L3", name, [self.ascent])

    def test_the_checkpoint_stays_as_it_was(self):
        save = self.checkpoint("only", 1, 3)
        before = {p.name: p.read_bytes() for p in save.iterdir()}
        run = self.run_of()
        for file in (run / "Saved/QuestProfiles").iterdir():
            file.write_text("played")
        self.assertEqual(before, {p.name: p.read_bytes() for p in save.iterdir()})

    def test_opens_only_what_it_prepared(self):
        run = self.run_of()
        self.assertEqual(run, deep_run.confined(run))
        personal = self.root / "QuestProfiles"
        personal.mkdir()
        unmarked = self.deck / "deep-unmarked/Saved/QuestProfiles"
        unmarked.mkdir(parents=True)
        (self.deck / "deep-link").symlink_to(run)
        outside = self.root / "deep-outside"
        (outside / "Saved/QuestProfiles").mkdir(parents=True)
        (outside / "run.json").write_text("{}")
        for wrong in (personal, unmarked.parents[1], self.deck / "deep-link", outside, self.deck,
                      run / "Saved/QuestProfiles", self.deck / "deep-one/../../deep-outside"):
            with self.subTest(wrong=wrong.name), self.assertRaises(SystemExit):
                deep_run.confined(wrong)

    def test_a_run_whose_saves_lead_elsewhere_stays_closed(self):
        run = self.run_of()
        saves = run / "Saved/QuestProfiles"
        saves.rename(self.root / "personal")
        saves.symlink_to(self.root / "personal")
        with self.assertRaisesRegex(SystemExit, "not a folder of its own"):
            deep_run.confined(run)

    def test_never_starts_over_unless_told_to(self):
        run = self.run_of()
        (run / "Saved/QuestProfiles/rowan.json").write_text("played")
        with self.assertRaisesRegex(SystemExit, "already exists"):
            self.run_of()
        self.assertEqual("played", (run / "Saved/QuestProfiles/rowan.json").read_text())
        deep_run.prepare("L3", "one", [self.ascent], replace=True)
        self.assertNotEqual("played", (run / "Saved/QuestProfiles/rowan.json").read_text())

    def test_replace_spares_a_run_whose_game_is_open(self):
        run = self.run_of()
        (run / "Saved/QuestProfiles/rowan.json").write_text("played")
        with patch.object(deep_run, "alive", return_value=1), self.assertRaisesRegex(SystemExit, "is open"):
            deep_run.prepare("L3", "one", [self.ascent], replace=True)
        self.assertEqual("played", (run / "Saved/QuestProfiles/rowan.json").read_text())

    def test_replace_spares_a_run_that_the_bot_is_playing(self):
        run = self.run_of()
        (run / "Saved/QuestProfiles/rowan.json").write_text("played")
        with deep_run.held(run), self.assertRaisesRegex(SystemExit, "by the bot"):
            deep_run.prepare("L3", "one", [self.ascent], replace=True)
        self.assertEqual("played", (run / "Saved/QuestProfiles/rowan.json").read_text())
        deep_run.prepare("L3", "one", [self.ascent], replace=True)

    def test_starts_over_without_deleting_an_open_file(self):
        # Windows refuses that. This holds every other system to the same rule.
        run, held, unlink, locked = self.run_of(), deep_run.held, os.unlink, []

        @contextmanager
        def watched(folder):
            with held(folder):
                locked.append(folder)
                yield
                locked.pop()

        def strict(path, *args, **options):
            if locked and Path(path).name == deep_run.LOCK:
                raise PermissionError(f"{path} is open")
            unlink(path, *args, **options)

        (run / "Saved/QuestProfiles/rowan.json").write_text("played")
        with patch.object(deep_run, "held", watched), patch("os.unlink", strict):
            deep_run.prepare("L3", "one", [self.ascent], replace=True)
        self.assertNotEqual("played", (run / "Saved/QuestProfiles/rowan.json").read_text())

    def test_the_bot_starts_over_only_its_own_runs(self):
        self.run_of()
        args = SimpleNamespace(checkpoints=[self.ascent], replace=False)
        with self.assertRaisesRegex(SystemExit, "already exists"):
            deep_play.afresh(args, "L3", "one")
        deep_play.afresh(args, "L3", "two")
        deep_play.afresh(args, "L3", "two")
        args.replace = True
        deep_play.afresh(args, "L3", "one")

    def test_no_window_opens_on_a_run_that_the_bot_is_playing(self):
        run = self.run_of()
        with deep_run.held(run), self.assertRaisesRegex(SystemExit, "by the bot"):
            deep_window.launch(run, person=True)

    def test_replace_spares_a_folder_that_somebody_else_made(self):
        self.checkpoint("only", 1, 3)
        theirs = self.deck / "deep-theirs"
        theirs.mkdir(parents=True)
        (theirs / "notes").touch()
        with self.assertRaises(SystemExit):
            deep_run.prepare("L3", "theirs", [self.ascent], replace=True)
        self.assertTrue((theirs / "notes").exists())

    def test_a_name_cannot_leave_the_playtests(self):
        for name in ("../QuestProfiles", "a/b", "", ".", "-x"):
            with self.subTest(name=name), self.assertRaises(SystemExit):
                deep_run.folder(name)

    def test_the_players_own_setup_never_reaches_the_game(self):
        run = self.run_of()
        env = deep_run.environment(run, {"PATH": "/bin", "QUEST_PERSONAL_SAVE": "1", "QUEST_CLOUD": "1",
                                         "QUEST_DIR": "/home/me/.quest"})
        self.assertEqual({"PATH", "QUEST_UNREAL_SAVE", "QUEST_DIR", "QUEST_CLI_DIR", "QUEST_PLAYCLOCK"}, set(env))
        self.assertTrue(all(env[k].startswith(str(run)) for k in ("QUEST_DIR", "QUEST_CLI_DIR", "QUEST_PLAYCLOCK")))


class LibraryTest(unittest.TestCase):
    def test_every_read_of_the_wall_clock_is_redirected(self):
        code = "let a = SystemTime::now(); let b = std::time::SystemTime::now();"
        made = deep_library.private(Path("Unreal/Bridge/src/some.rs"), code)
        self.assertEqual("let a = quest::playclock::system(); let b = quest::playclock::system();", made)
        self.assertIn("crate::playclock::system()",
                      deep_library.private(Path("QuestCore/src/some.rs"), "SystemTime::now()"))
        clock = (REPO / "QuestCore/src/core/clock.rs").read_text()
        self.assertIn("crate::playclock::utc()", playclock.redirect(clock))
        with self.assertRaisesRegex(SystemExit, "clock changed"):
            playclock.redirect(clock + clock)

    def test_an_unknown_way_to_read_the_clock_stops_the_build(self):
        with self.assertRaisesRegex(SystemExit, "some.rs reads the wall clock"):
            deep_library.private(Path("QuestCore/src/some.rs"), "let now = odd::SystemTime::now();")

    def test_private_sources_use_their_own_cargo_intermediates(self):
        with patch.dict(os.environ, CARGO_BUILD_BUILD_DIR="another checkout"), \
                patch.object(playclock, "mirror"), patch.object(deep_library.subprocess, "run") as cargo:
            library = deep_library.build()
        command = cargo.call_args.args[0]
        self.assertEqual(cargo.call_args.kwargs["env"]["CARGO_BUILD_BUILD_DIR"], str(deep_library.TARGET))
        self.assertEqual(command[command.index("--target-dir") + 1], str(deep_library.TARGET))
        self.assertEqual(library.parent.parent, deep_library.TARGET)

    def test_the_changes_still_fit_the_bridge(self):
        for name in deep_library.CHANGES:
            with self.subTest(name=name):
                code = (REPO / name).read_text()
                made = deep_library.private(Path(name), code)
                self.assertNotEqual(code, made)

    def test_no_library_that_people_play_has_the_clock(self):
        for file in (REPO / "Unreal/Bridge").rglob("*"):
            path = file.relative_to(REPO / "Unreal/Bridge")
            if path.parts[0] == "target" or file.suffix not in (".rs", ".toml"):
                continue
            with self.subTest(file=str(path)):
                self.assertIsNone(re.search(r"QUEST_PLAYCLOCK|PlayClock|mod skipping", file.read_text()))


class RequestTest(unittest.TestCase):
    def test_understands_what_a_player_types(self):
        for typed, sent in (("click 800 450", ["click", "800", "450"]), ("move 12.5 0", ["move", "12.5", "0"]),
                            ("key enter", ["key", "Enter"]), ("key D", ["key", "D"]), ("key enter r", ["key", "Enter", "r"]), ("key ?", ["key", "?"]),
                            ("key space", ["key", "SpaceBar"]), ("wheel -1", ["wheel", "-1"]),
                            ("wait 1.5", ["wait", "1.5"]), ("skip", ["skip", "next"]), ("skip 1.5", ["skip", "5400"]),
                            ("skip sleep", ["skip", "sleep"]), ("state", ["state"]), ("stop", ["stop"])):
            with self.subTest(typed=typed):
                verb, *words = typed.split()
                self.assertEqual(sent, deep_window.request(verb, words))

    def test_a_picture_gets_a_full_path(self):
        self.assertEqual(["shot", os.path.join(os.getcwd(), "a.png")], deep_window.request("shot", ["a.png"]))

    def test_refuses_what_the_game_would_misread(self):
        for typed in ("click 800", "click a b", "click 1601 10", "click 10 -1", "click nan 5", "key", "key Entre",
                      "wait", "wait -1", "wait soon", "skip -2", "skip never", "skip 1 2", "shot", "shot a.jpg",
                      "state now", "dance"):
            with self.subTest(typed=typed), self.assertRaises(SystemExit):
                verb, *words = typed.split()
                deep_window.request(verb, words)

    def test_the_game_opens_only_on_a_run_and_the_private_library(self):
        run = Path("/tmp/deep-one")
        for person in (True, False):
            line = deep_window.command(run, 41000, person)
            self.assertIn("-QuestProbe=Deep", line)
            self.assertIn("-QuestDeepRun=deep-one", line)
            self.assertEqual(person, "-RenderOffscreen" not in line)
            self.assertEqual(person, "-NoSound" not in line)


class SquadTest(unittest.TestCase):
    def play(self, path, mouse, interrupt=None):
        """Use the window's actual button lookup with two available people."""
        crew = [{"id": 12}, {"id": 7}]
        deep = dict(mode="Deploy", rows=[{"kind": "BRK"}], selected=0, modal=None,
                    active=0, capacity=2, ready=2, world={"orders": [{}]})
        # A moving person and the stationary card drawn over the scene offer the same action.
        places = [(765, 550, "QuestPick:crew:1,0:SpaceBar"),
                  (100, 200, "QuestPick:crew:0,0:SpaceBar"), (100, 300, "QuestPick:crew:1,0:SpaceBar")]
        sent = []

        def ask(_, words, patience):
            if words[0] != "state":
                sent.append(words)
                if words == ["key", "Enter"]:
                    if deep["mode"] == "Deploy":
                        deep.update(mode="Squad", rows=crew)
                    else:
                        deep.update(mode="Active", active=1)
                elif words == ["key", "Down"]:
                    deep["selected"] = 1
                if words == interrupt:
                    deep["modal"] = {"kind": "Report"}
            return places, "ok"

        with (patch.object(deep_window, "ask", ask), patch.object(deep_window, "describe", return_value="Squad"),
              patch.object(deep_window, "frame", return_value={"panel": {"deep": deep}})):
            player = deep_bot.Player(deep_window.Quest(None), mouse=mouse)
            bot = deep_bot.Bot(player, deep_bot.Camera())
            player.tab = lambda index: deep
            bot.choose = lambda page: (0, crew)
            action = bot.deploy if path == "deploy" else lambda: bot.tour(1)
            if interrupt:
                with self.assertRaises(deep_bot.Interrupted):
                    action()
            else:
                action()
        return sent

    def test_tour_and_deployment_toggle_each_person_once(self):
        for path, last in (("tour", "Escape"), ("deploy", "Enter")):
            with self.subTest(path=path):
                self.assertEqual([["key", "Enter"], ["click", "100", "200"], ["click", "100", "300"], ["key", last]],
                                 self.play(path, mouse=True))
                self.assertEqual([["key", "Enter"], ["key", "SpaceBar"], ["key", "Down"], ["key", "SpaceBar"], ["key", last]],
                                 self.play(path, mouse=False))

    def test_a_report_stops_selection_before_another_press(self):
        for path in ("tour", "deploy"):
            for mouse, key in ((True, ["key", "Enter"]), (True, ["click", "100", "200"]), (True, ["click", "100", "300"]),
                               (False, ["key", "Down"]), (False, ["key", "SpaceBar"])):
                with self.subTest(path=path, mouse=mouse, key=key):
                    self.assertEqual(key, self.play(path, mouse, interrupt=key)[-1])


class QuestionTest(unittest.TestCase):
    """The window asks things that Quest itself knows nothing about."""

    PAGE = [(300, 30, "QuestPick:tabs:0,1"), (1400, 700, "Enter"), (900, 860, "Escape")]
    QUESTION = [(1300, 420, "Enter"), (1500, 420, "Escape")]
    SCENE = [(800, 450, "Enter")]

    def play(self, screens, press):
        """Press one key in a window that shows the next screen whenever a key arrives."""
        screens, sent = list(screens), []

        def ask(_, words, patience=60.):
            if words[0] == "key":
                sent.append(words[1])
                if len(screens) > 1:
                    screens.pop(0)
            return screens[0], "key"

        shown = {"panel": {"deep": {"modal": None}}}
        with patch.object(deep_window, "ask", ask), patch.object(deep_window, "frame", lambda _: shown):
            deep_window.Quest(Path("/tmp/deep-one")).press(press)
        return sent

    def test_says_yes_to_a_question_after_its_press(self):
        self.assertEqual(["Enter", "Enter"], self.play([self.PAGE, self.QUESTION, self.PAGE], "Enter"))
        self.assertEqual(["Enter"], self.play([self.PAGE, self.PAGE], "Enter"))

    def test_leaves_the_fire_before_the_next_press(self):
        self.assertEqual(["x", "Enter", "Down"], self.play([self.SCENE, self.QUESTION, self.PAGE], "Down"))


if __name__ == "__main__":
    unittest.main()
