from contextlib import nullcontext
import os
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest import mock

import bridge
import contract

FIELDS = contract.parse('''\
# A comment
archetype  ""|"Insect"
combat?  object
combat.flash  int
fish  object|null
fish.phase  "Casting"|"Reeling"
hero  string
hp  int
maxHP  int
panel  object
panel.board  object
panel.board<Go>.ko  [2]|null
panel.board<Go>.score  number
panel.haven  object
panel.haven.balance  long
panel.haven.rooms  list
panel.haven.rooms[]  object
panel.haven.rooms[].name  string
panel.haven.vault?  object
panel.loom  object
panel.loom.speed  int
''')


def found(file, code, fields=FIELDS, known=()):
    return "\n".join(contract.problems(fields, {file: code}, set(known)))


class ReadsTest(unittest.TestCase):
    def test_accepts_each_way_that_the_game_reads_a_field(self):
        self.assertEqual("", found("Haven.cpp", '''
            N(TEXT("balance")); L(TEXT("rooms"));
            Room->GetStringField(TEXT("name"));
            D.TryGetObjectField(TEXT("vault"), Out);
            Run.Number(TEXT("hp")); Run.Text(TEXT("hero"));
            for (const TCHAR *Key : {TEXT("hp"), TEXT("maxHP")}) Run.Frame->GetIntegerField(Key);
        '''))

    def test_refuses_a_renamed_field(self):
        self.assertIn('Haven.cpp:1: "title": Rust sends no such field',
                      found("Haven.cpp", 'S(TEXT("title"))'))

    def test_audio_compares_known_fields_and_only_counts_numeric_changes(self):
        file = "InterfaceAudio.cpp"
        self.assertEqual("", found(file, 'Page.Changed(TEXT("ko")); Page.Increased(TEXT("score"));'))
        self.assertIn("Rust sends no such field", found(file, 'Page.Changed(TEXT("missing"))'))
        self.assertIn("Increased cannot read", found(file, 'Page.Increased(TEXT("ko"))'))

    def test_refuses_a_field_of_another_panel(self):
        self.assertIn('"speed": not in panel.haven. Rust sends it as panel.loom.speed',
                      found("Haven.cpp", 'N(TEXT("speed"))'))

    def test_refuses_a_panel_field_at_the_top_of_the_frame(self):
        self.assertIn('"name": not in the top of the frame', found("Meadow.cpp", 'Run.Text(TEXT("name"))'))

    def test_refuses_the_wrong_type(self):
        self.assertIn('S cannot read list', found("Haven.cpp", 'S(TEXT("rooms"))'))

    def test_refuses_a_large_number_in_an_int(self):
        self.assertIn('GetIntegerField cannot read long',
                      found("Haven.cpp", 'D.GetIntegerField(TEXT("balance"))'))

    def test_refuses_an_unguarded_read_of_a_missing_or_null_field(self):
        for file, code in (("Haven.cpp", 'D.GetObjectField(TEXT("vault"))'),
                           ("Meadow.cpp", 'Run.Frame->GetObjectField(TEXT("fish"))')):
            self.assertIn("Use TryGetObjectField", found(file, code))

    def test_refuses_a_name_it_cannot_see(self):
        self.assertIn("hides which field it reads", found("Haven.cpp", "D.GetStringField(Pick(I))"))

    def test_ignores_comments_and_command_line_options(self):
        self.assertEqual("", found("Meadow.cpp", '''
            // GetStringField(TEXT("gone"))
            /* S(TEXT("gone")) */
            FParse::Value(FCommandLine::Get(), TEXT("QuestTake="), Name);
        '''))

    def test_leaves_alone_only_what_a_review_adds(self):
        staged = 'Run.Frame->TryGetObjectField(TEXT("deepScene"), Staged); (*Staged)->GetNumberField(TEXT("at"));'
        self.assertEqual("", found("Meadow.cpp", staged))
        self.assertEqual("", found("Meadow.cpp", staged.replace("Staged", "Posed")))
        self.assertIn('"at": Rust sends no such field', found("Meadow.cpp", staged.replace("(*Staged)", "(*Scene)")))

    def test_refuses_a_shape_that_no_test_renders(self):
        self.assertIn("no test ever renders panel.rows[]",
                      found("Meadow.cpp", "", contract.parse("panel.rows[]  unseen\n")))


class WordsTest(unittest.TestCase):
    def test_refuses_a_word_that_rust_never_sends(self):
        for code in ('Fish->GetStringField(TEXT("phase")) == TEXT("Reelin")',
                     'const FString Now = Fish->GetStringField(TEXT("phase"));\nif (Now != TEXT("Reelin"))',
                     'if (Phase == TEXT("Reelin"))'):
            self.assertIn('no `phase` is "Reelin". Rust sends Casting, Reeling', found("Meadow.cpp", code))
            self.assertEqual("", found("Meadow.cpp", code.replace("Reelin", "Reeling")))

    def test_knows_the_boards_and_panels(self):
        self.assertEqual("", found("Meadow.cpp", 'Kind == TEXT("Go") || Kind == TEXT("haven")'))
        self.assertIn('no `kind` is "Chess"', found("Meadow.cpp", 'Kind == TEXT("Chess")'))

    def test_refuses_a_name_that_quest_does_not_have(self):
        code = 'if (Name == TEXT("Storm Reef"))'
        self.assertIn('"Storm Reef" is not a name in QuestCore', found("RoadLight.cpp", code))
        self.assertEqual("", found("RoadLight.cpp", code, known=["Storm Reef"]))


class PickTest(unittest.TestCase):
    def test_refuses_a_list_that_rust_would_ignore(self):
        rust = 'vec![list("crew", 0), Cursor { area: "acts" }]'
        self.assertEqual([], list(contract.strays({"A.cpp": 'Pick(TEXT("crew"), I); Pick(TEXT("acts"), 0)'}, rust)))
        self.assertIn('A.cpp:2: Bridge/src/pointer.rs has no list named "team"',
                      "".join(contract.strays({"A.cpp": '\nB.Pick(TEXT("team"), I)'}, rust)))

    def test_leaves_the_games_own_menu_alone(self):
        self.assertEqual("", found("Commands.cpp", 'if (Command == TEXT("Menu:Open"))'))


class LearnTest(unittest.TestCase):
    def test_accept_writes_the_same_contract_bytes_on_every_platform(self):
        with TemporaryDirectory() as folder:
            root = Path(folder)
            learned = root / "learned"
            learned.write_bytes(b"hp  int\r\n")
            target = root / "frame.contract"
            target.write_bytes(b"hp  int\n")
            with mock.patch.multiple(contract, CONTRACT=target, HEADER=root / "header.h"), \
                    mock.patch.object(contract, "learn", return_value=learned), \
                    mock.patch.object(contract, "check"):
                contract.accept()
            self.assertEqual(target.read_bytes(), b"hp  int\n")

    def learn(self, memory=None):
        done = subprocess.CompletedProcess([], 0, "")
        with mock.patch.object(contract.subprocess, "run", return_value=done) as run, \
                mock.patch.object(contract.host, "memory_folder", return_value=nullcontext(memory)), \
                mock.patch.dict(os.environ, TMPDIR="chosen"):
            contract.learn("folder")
        return run.call_args

    def test_a_frame_can_be_accepted_before_a_person_agrees_to_new_figures(self):
        self.assertLessEqual({"--skip=golden::", "--skip=lock_matches_the_sources"}, set(self.learn()[0][0]))

    def test_the_suite_saves_in_its_own_folder_in_memory_when_there_is_one(self):
        with TemporaryDirectory() as memory:
            scratch = Path(self.learn(memory)[1]["env"]["TMPDIR"])
            self.assertEqual(Path(memory), scratch.parent)
            self.assertFalse(scratch.exists())
        self.assertEqual("chosen", self.learn()[1]["env"]["TMPDIR"])


class ReplayTest(unittest.TestCase):
    def test_replay_requires_completed_writes_even_for_the_last_frame(self):
        check = contract.frame_check.check_writes
        names = ["Sheet", "SheetGear", "Last"]
        rows = [f"LogTemp: Display: Quest saved still Melee-{n}.png" for n in names]
        check("\n".join(rows), names)
        for bad in (rows[1:], rows[:-1], rows[::-1], rows + rows[-1:]):
            with self.assertRaises(SystemExit):
                check("\n".join(bad), names)

    def page(self, count, **changes):
        layers = [{"layer": i + 1, "cleared": True} for i in range(count)]
        deep = dict(mode="Layers", modal=None, selected=count - 1, world={"layers": layers}) | changes
        return {"panel": {"deep": deep}}

    def test_breaks_the_lowest_seal_between_two_frames(self):
        frames = [{"panel": None}, {"panel": {}}, self.page(3, mode="Roster"), self.page(4, modal={"kind": "Report"}),
                  self.page(0), self.page(30), self.page(5, selected=0), self.page(7)]
        shots = contract.seal(frames)
        self.assertEqual(["SealShut", "SealBroken"], list(shots))
        shut, broken = ([layer["cleared"] for layer in shot["panel"]["deep"]["world"]["layers"]]
                        for shot in shots.values())
        self.assertEqual([True] * 6 + [False], shut)
        self.assertEqual([True] * 7, broken)

    def test_says_when_there_is_nothing_to_break(self):
        with self.assertRaisesRegex(SystemExit, "lowest layer"):
            contract.seal([{"panel": None}, self.page(30)])

    def test_split_replay_draws_the_same_ordered_shots_as_standalone(self):
        frames = [{"panel": None, "journal": {"objective": "road"}}, self.page(2)]
        log = "QuestTarget SheetPath\t0\t0\t40\t40\tJourneyNote:0\t"
        with TemporaryDirectory() as folder, mock.patch.object(contract, "recorded_frames", return_value=frames) as learn, \
                mock.patch.object(contract.host, "free_port", return_value=12345), \
                mock.patch.object(contract.frame_check, "run", return_value=log) as draw, \
                mock.patch.object(contract.targets, "check") as targets:
            path = Path(folder) / "shots.json"
            contract.prepare_replay(path)
            draw.assert_not_called()
            contract.replay(path)
            learn.assert_called_once()
            contract.replay()
            self.assertEqual(learn.call_count, 2)
            expected = draw.call_args_list[1].args[1]
            self.assertTrue(all(call.kwargs["queue_writes"] for call in draw.call_args_list))
            self.assertTrue(all(call.kwargs.get("preset") == "Smooth" for call in draw.call_args_list))
            self.assertEqual(list(draw.call_args_list[0].args[1].items()), list(expected.items()))
            self.assertEqual(targets.call_args_list, [mock.call(log, list(expected))] * 2)
            with self.assertRaises(FileExistsError):
                contract.prepare_replay(path)


class BridgeTest(unittest.TestCase):
    def test_git_keeps_byte_compared_inputs_at_lf(self):
        paths = ["Unreal/Bridge/" + name for name in ("frame.contract", "upstream.lock", "rules.golden",
                                                       "saves.golden")]
        attrs = subprocess.check_output(["git", "check-attr", "eol", "--", *paths],
                                        cwd=bridge.ROOT.parent, text=True)
        self.assertEqual(attrs.splitlines(), [f"{path}: eol: lf" for path in paths])

    def test_reads_the_type_of_every_export(self):
        found = bridge.exports('pub unsafe extern "C" fn quest_poll(\n    a: *mut Session,\n    b: u64,\n'
                               ') -> *const c_char {}\npub extern "C" fn quest_go() {}')
        self.assertEqual([("quest_poll", ("*mut Session", "u64"), "*const c_char"), ("quest_go", (), None)], found)

    def test_refuses_a_type_without_a_cpp_and_python_equal(self):
        with self.assertRaisesRegex(SystemExit, "quest_go passes `usize`"):
            bridge.exports('pub extern "C" fn quest_go(a: usize) {}')

    def test_fingerprints_the_contract_like_the_library(self):
        # Published FNV-1a values. quest_contract in lib.rs uses the same constants.
        self.assertEqual(0xCBF29CE484222325, bridge.fingerprint(b""))
        self.assertEqual(0x85944171F73967E8, bridge.fingerprint(b"foobar"))


if __name__ == "__main__":
    unittest.main()
