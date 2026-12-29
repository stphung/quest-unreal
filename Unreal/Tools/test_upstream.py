"""Break a small copy of the seam in every way that upstream.py has to notice."""
from contextlib import redirect_stdout
import io
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from unittest import mock

import stand_in
import upstream

PANEL = "fn header() {}\nfn cost(rank: u32) -> u32 {\n    rank * 2\n}\n"
CARGO = """[package]
name = "{name}"
edition = "2021"

[dependencies]
serde = {{ version = "1.0", features = [{features}] }}
rand = "0.10"
"""
SOURCES = {
    "rust-toolchain.toml": "[toolchain]\nchannel = \"stable\"\n",
    "QuestCore/Cargo.toml": CARGO.format(name="quest", features='"derive", "rc"'),
    "QuestCore/src/lib.rs": "pub mod items;\n",
    "QuestCore/src/main.rs": "mod tick_events;\nuse quest::items;\n",
    "QuestCore/src/panel.rs": PANEL,
    # The order of features is no difference.
    "Unreal/Bridge/Presentation/Cargo.toml": CARGO.format(name="quest_presentation", features='"rc", "derive"'),
    "Unreal/Bridge/Presentation/lib.rs":
        '#[path = "../../../QuestCore/src/items/mod.rs"]\npub mod items;\n'
        '#[path = "../../../QuestCore/src/tick_events.rs"]\npub mod tick_events;\n'
        '#[path = "../../../QuestCore/src/ui/sprites.rs"]\nmod sprites;\n',
}
BLOCK = 'src/panel.rs "fn cost(" .. "\\n}"'
EXCEPTIONS = {"ui/sprites": "Private to Quest's ui module"}


def git(repo, *args):
    return upstream.git(repo, *args)


class SaveScanTest(unittest.TestCase):
    def test_line_comment_ends_at_newline_even_with_repeated_slashes(self):
        prefix = "#[derive(Serialize)]\n//////// "
        self.assertEqual(upstream.saved(prefix + "struct Hidden;"), {})
        code = prefix + "notes\n#[serde(default)]\npub struct Hero;"
        self.assertIn("Hero", upstream.saved(code))


class SeamTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        # Neither a hook's repository nor the player's Git settings may leak in.
        env = {k: v for k, v in os.environ.items() if not k.startswith("GIT_")}
        env.update(GIT_CONFIG_GLOBAL=os.devnull, GIT_CONFIG_NOSYSTEM="1", GIT_CONFIG_COUNT="1",
                   GIT_CONFIG_KEY_0="core.autocrlf", GIT_CONFIG_VALUE_0="input", GIT_AUTHOR_NAME="Test",
                   GIT_AUTHOR_EMAIL="test@example.com", GIT_COMMITTER_NAME="Test",
                   GIT_COMMITTER_EMAIL="test@example.com")
        for patch in (mock.patch.dict(os.environ, env, clear=True),
                      mock.patch.dict(upstream.MODULE_EXCEPTIONS, EXCEPTIONS, clear=True)):
            patch.start()
            cls.addClassCleanup(patch.stop)
        folder = tempfile.TemporaryDirectory()
        cls.addClassCleanup(folder.cleanup)
        cls.original = Path(folder.name).resolve() / "original"
        for name, text in SOURCES.items():
            (cls.original / name).parent.mkdir(parents=True, exist_ok=True)
            (cls.original / name).write_text(text)
        core = cls.original / "QuestCore"
        git(cls.original, "init", "--quiet")
        git(core, "init", "--quiet")
        cls.pin = cls.commit(core)
        git(core, "update-ref", "refs/remotes/origin/main", cls.pin)
        cls.stage(cls.original, cls.pin)
        cls.lock(cls.original, cls.pin)

    @staticmethod
    def commit(core):
        git(core, "add", "-A")
        git(core, "commit", "--quiet", "--allow-empty", "-m", "Quest")
        return git(core, "rev-parse", "HEAD")

    @staticmethod
    def stage(root, rev):
        git(root, "update-index", "--add", "--cacheinfo", f"160000,{rev},QuestCore")

    @staticmethod
    def lock(root, rev, text=PANEL):
        block = text[text.index("fn cost("):].split("\n}")[0]
        (root / upstream.LOCK).write_text(
            f"# Reviewed\nrevision {rev}\n"
            f"compile {upstream.digest(block)} {BLOCK} => src/view.rs\n"
            f"mirror {upstream.digest(block)} {BLOCK} => src/view.rs price\n")

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name).resolve() / "repo"
        shutil.copytree(self.original, self.root)
        self.core = self.root / "QuestCore"

    def edit(self, name, old, new):
        path = self.root / name
        self.assertIn(old, path.read_text())
        path.write_text(path.read_text().replace(old, new))

    def assert_problem(self, *expected):
        found = "\n".join(upstream.check(self.root)[0])
        for text in expected:
            self.assertIn(text, found)
        return found


class CheckTests(SeamTest):
    def test_matching_seam_passes(self):
        self.assertEqual(upstream.check(self.root), ([], []))

    def test_drifted_block_names_the_bridge_code_and_the_accept_command(self):
        self.edit("QuestCore/src/panel.rs", "rank * 2", "rank * 3")
        self.assert_problem("Changed\n    src/panel.rs", "Compiled into src/view.rs",
                            "Mirrored by src/view.rs price", upstream.ACCEPT)

    def test_only_the_lines_that_changed_in_the_block_are_shown(self):
        self.edit("QuestCore/src/panel.rs", "fn header() {}", "fn header() { title() }")
        self.edit("QuestCore/src/panel.rs", "rank * 2", "rank * 3")
        found = self.assert_problem("      -rank * 2\n      +rank * 3\n    See git")
        self.assertNotIn("title()", found)
        entry = upstream.load_lock(self.root)[1][0]
        lines = upstream.changed_lines(entry, {"src/panel.rs": PANEL}.get, "x\n" * 30)
        self.assertEqual((len(lines), lines[-1].strip()), (13, "and 20 more lines"))
        self.assertEqual(upstream.changed_lines(entry, {}.get, "x"), [])

    def test_indentation_is_not_a_change(self):
        self.edit("QuestCore/src/panel.rs", "    rank * 2", "\trank *\n  2")
        self.assertEqual(upstream.check(self.root), ([], []))

    def test_missing_and_ambiguous_anchors(self):
        self.edit("QuestCore/src/panel.rs", "fn cost(", "fn price(")
        self.assert_problem('Quest moved "fn cost(". Correct the anchor in build.rs',
                            "Correct the anchor in MIRRORS")
        (self.core / "src/panel.rs").write_text(PANEL + PANEL)
        self.assert_problem('Quest now has 2 matches for "fn cost("')
        (self.core / "src/panel.rs").unlink()
        self.assert_problem("Quest moved this file")

    def test_dependency_mismatch(self):
        self.edit("QuestCore/Cargo.toml", 'rand = "0.10"', 'rand = "0.11"\nureq = "3"')
        self.assert_problem('dependencies.rand is version "0.10" here and version "0.11" in Quest',
                            'dependencies.ureq is missing here and version "3" in Quest')

    def test_unreadable_dependency_is_reported_instead_of_ignored(self):
        self.edit("QuestCore/Cargo.toml", 'rand = "0.10"', 'rand = {\n  version = "0.10" }')
        self.assert_problem("Cannot compare this line of QuestCore/Cargo.toml")

    def test_missing_module_and_outdated_exception(self):
        self.edit("QuestCore/src/lib.rs", "pub mod items;", "pub mod items;\npub mod weather;")
        self.assert_problem("Quest has a new module weather. Add it to Unreal/Bridge/Presentation/lib.rs")
        self.edit("Unreal/Bridge/Presentation/lib.rs", "ui/sprites", "items")
        self.assert_problem("ui/sprites is no longer a difference")

    def test_moved_checkout_is_told_to_stage_the_pin(self):
        new = self.commit(self.core)
        found = self.assert_problem(f"QuestCore is at {new} but the pin is {self.pin}", "git add QuestCore")
        self.assertNotIn("--init", found)

    def test_staged_pin_needs_a_reviewed_lock_but_no_commit(self):
        new = self.commit(self.core)
        git(self.core, "update-ref", "refs/remotes/origin/main", new)
        self.stage(self.root, new)
        found = self.assert_problem(f"was reviewed at {self.pin} but the pin is {new}", upstream.ACCEPT)
        self.assertNotIn("submodule update", found)
        self.lock(self.root, new)
        self.assertEqual(upstream.check(self.root), ([], []))

    def test_pin_outside_main(self):
        new = self.commit(self.core)
        self.stage(self.root, new)
        self.lock(self.root, new)
        self.assert_problem(f"The pin {new} is not on the local origin/main")

    def test_unknown_main_is_disclosed_and_not_a_failure(self):
        git(self.core, "update-ref", "-d", "refs/remotes/origin/main")
        found, skipped = upstream.check(self.root)
        self.assertEqual(found, [])
        self.assertIn("There is no local origin/main", skipped[0])

    def test_shallow_history_is_disclosed_and_not_a_failure(self):
        new = self.commit(self.core)
        shutil.move(self.core, self.root / "full")
        full = f"file://{self.root / 'full'}"
        git(self.root, "clone", "--quiet", "--depth", "1", full, str(self.core))
        git(self.core, "fetch", "--quiet", "--depth", "1", full, self.pin)
        git(self.core, "checkout", "--quiet", self.pin)
        git(self.core, "update-ref", "refs/remotes/origin/main", new)
        found, skipped = upstream.check(self.root)
        self.assertEqual(found, [])
        self.assertIn("The local history is shallow", skipped[0])

    def test_missing_checkout_and_lock(self):
        shutil.move(self.core / ".git", self.root / "elsewhere")
        self.assertEqual(upstream.check(self.root)[0],
                         ["QuestCore is not checked out. Run git submodule update --init QuestCore"])
        shutil.move(self.root / "elsewhere", self.core / ".git")
        (self.root / upstream.LOCK).write_text("<<<<<<< HEAD\n")
        self.assert_problem("Cannot read Unreal/Bridge/upstream.lock")


class TrialTests(SeamTest):
    def test_a_revision_and_its_checkout_use_the_same_line_endings(self):
        path = "src/panel.rs"
        (self.core / path).write_bytes(PANEL.replace("\n", "\r\n").encode())
        # Override the input conversion in setUpClass to commit actual CRLF bytes.
        with mock.patch.dict(os.environ, GIT_CONFIG_VALUE_0="false"):
            rev = self.commit(self.core)
        self.assertEqual(upstream.revision(self.core, rev)(path), upstream.files(self.core)(path))

    def trial(self, adapt=(), rules=(), saves=(), unchecked=()):
        out = io.StringIO()
        result = list(adapt), {"rules": list(rules), "saves": list(saves)}, list(unchecked)
        with mock.patch.object(upstream, "build", return_value=result), redirect_stdout(out):
            return upstream.trial(self.root, "HEAD"), out.getvalue()

    def test_same_revision_needs_nothing(self):
        status, out = self.trial()
        self.assertEqual(status, 0)
        self.assertIn("Nothing needs adaptation", out)

    def test_adaptation_and_decisions_are_apart(self):
        self.edit("QuestCore/src/panel.rs", "rank * 2", "rank * 3")
        (self.core / "src/save.rs").write_text(
            "#[derive(Serialize)]\npub struct Purse {\n    gold: u32,\n}\n")
        self.commit(self.core)
        status, out = self.trial(rules=["level 1 xp [100 -> 90]"])
        self.assertEqual(status, 1)
        alone, person = out.split("NEEDS A PERSON\n", 1)
        self.assertIn("Compiled blocks to review (1)", alone)
        self.assertIn("src/save.rs  Purse added", alone)
        self.assertIn("level 1 xp [100 -> 90]", person)
        self.assertIn("QUEST_BLESS=rules cargo test", person)

    def test_changed_balance_alone_still_fails(self):
        status, out = self.trial(rules=["level 1 xp [100 -> 90]"])
        self.assertEqual(status, 1)
        self.assertNotIn("Adapt the", out)

    def test_facts_show_changed_words_side_by_side(self):
        self.assertEqual(upstream.facts(["a 1", "b 2", "c 3"], ["a 1", "b 4", "c 3", "d 5 6"]),
                         ["b [2 -> 4]", "+ d 5 6"])
        self.assertEqual(upstream.facts(["a 1"], ["a 1 2"]), ["- a 1", "+ a 1 2"])
        self.assertEqual(upstream.facts(["power 44, had 1,"], ["power 70, had 1;"]), ["power [44 -> 70], had [1, -> 1;]"])

    def test_a_changed_outcome_is_not_lost_among_changed_numbers(self):
        numbers = [f"drop {n} leaves power [{n} -> {n + 1}]" for n in range(20)]
        _, out = self.trial(rules=[*numbers, "drop 20 [wears -> leaves] power [48 -> 62], had 44"])
        self.assertIn("Balance, more than a number (1)\n  drop 20 [wears -> leaves]", out)
        self.assertIn("Balance, numbers alone (20)\n  drop 0 leaves", out)
        self.assertIn("\nBalance (20)\n", self.trial(rules=numbers)[1])
        self.assertIn("\nSave files (1)\n  + reserved loom", self.trial(saves=["+ reserved loom"])[1])

    def test_tests_and_comments_are_not_a_change_to_saves(self):
        save = self.core / "src/persistence.rs"
        save.write_text("/// Gold.\n#[derive(Serialize)]\npub struct Purse {\n    gold: u32, // coins\n}\nfn load() {}\n")
        old = self.commit(self.core)
        save.write_text(save.read_text().replace("Gold.", "Coins.").replace("// coins", "// all of it")
                        + "\n#[cfg(test)]\nmod tests {\n    fn loads() {}\n}\n")
        same = self.commit(self.core)
        self.assertEqual(upstream.save_changes(self.core, old, same), [])
        self.edit("QuestCore/src/persistence.rs", "fn load() {}", 'fn load() { get("https://a") }')
        link = self.commit(self.core)
        self.assertEqual(upstream.save_changes(self.core, same, link),
                         ["src/persistence.rs  Loading or saving changed"])
        self.edit("QuestCore/src/persistence.rs", "gold: u32", "gold: u64")
        self.assertEqual(upstream.save_changes(self.core, link, self.commit(self.core)),
                         ["src/persistence.rs  Purse changed"])

    def run_build(self, failing):
        """Run the real build() with a cargo that only records how it was called."""
        tools = self.root / "tools"
        tools.mkdir()
        calls = tools / "calls"
        cargo = tools / "cargo"
        stand_in.program(cargo, "import fnmatch, sys\nfrom pathlib import Path\n"
                         "assert Path('../../rust-toolchain.toml').exists()\ncall = ' '.join(sys.argv[1:])\n"
                         f"print(call, file=open({str(calls)!r}, 'a'))\nsys.exit(fnmatch.fnmatch(call, {failing!r}))")
        (self.root / upstream.BRIDGE / "src").mkdir()
        for name in ("build.rs", "src/lib.rs", "rules.golden", "saves.golden"):
            (self.root / upstream.BRIDGE / name).write_text("same\n")
        with mock.patch.dict(os.environ, PATH=f"{tools}{os.pathsep}{os.environ['PATH']}"), \
                redirect_stdout(io.StringIO()):
            return (*upstream.build(self.root, self.core, "HEAD"), calls.read_text())

    def test_failed_comparison_cannot_claim_unchanged_balance_or_saves(self):
        adapt, decide, unchecked, _ = self.run_build("*golden*")
        status, out = self.trial(adapt=adapt, unchecked=unchecked, **decide)
        self.assertEqual(status, 1)
        for title in upstream.GOLDEN.values():
            self.assertIn(f"{title}\n  Not compared", out)
        self.assertNotIn("QUEST_BLESS=saves", out)

    def test_what_a_failed_build_leaves_open_is_said(self):
        adapt, decide, unchecked, calls = self.run_build("build*")
        self.assertEqual((len(adapt), decide), (1, {"rules": [], "saves": []}))
        self.assertIn("every old save still opens", " ".join(unchecked))
        self.assertNotIn(upstream.CORPUS, calls)
        out = self.trial(adapt=adapt, unchecked=unchecked)[1]
        self.assertIn("every old save still opens", out.split("NEEDS A PERSON\n", 1)[1])

    def test_old_saves_are_opened_even_when_another_test_fails(self):
        adapt, decide, unchecked, calls = self.run_build("*--skip*")
        self.assertEqual((len(adapt), decide["saves"], unchecked), (1, [], []))
        self.assertTrue(calls.strip().endswith(upstream.CORPUS))

    def test_temporary_copy_is_removed_after_a_failure(self):
        work = self.root / "work"
        work.mkdir()
        with mock.patch.object(upstream.tempfile, "mkdtemp", return_value=str(work)), \
                mock.patch.object(upstream.subprocess, "run", side_effect=KeyboardInterrupt), \
                self.assertRaises(KeyboardInterrupt):
            upstream.build(self.root, self.core, "HEAD")
        self.assertFalse(work.exists())


class LockFormatTests(unittest.TestCase):
    def test_hash_matches_the_rust_copy(self):
        # upstream.rs asserts the same value.
        self.assertEqual(upstream.digest('fn a() {\n    "é"\n}'), "77b7c9a21016a891")

    def test_last_and_nested_anchors(self):
        entry = upstream.Entry('compile 0 a.rs last "fn b(" .. "}" > "3 \\"" .. "x" => b.rs')
        self.assertEqual(entry.steps, [(True, "fn b(", "}"), (False, '3 "', "x")])
        self.assertEqual(entry.cut({"a.rs": 'fn b( 2 } fn b( 3 "yx }'}.get), '3 "y')

    def test_committed_lock_is_readable_and_names_the_same_command(self):
        revision, entries = upstream.load_lock(upstream.REPO)
        self.assertRegex(revision, "^[0-9a-f]{40}$")
        self.assertEqual({entry.kind for entry in entries}, {"compile", "mirror"})
        self.assertIn(upstream.ACCEPT, (upstream.REPO / upstream.LOCK).read_text(encoding="utf-8"))
        for name in upstream.GOLDEN:
            golden = (upstream.REPO / upstream.BRIDGE / f"{name}.golden").read_text(encoding="utf-8")
            self.assertIn(f"QUEST_BLESS={name} {upstream.CARGO_TEST} golden", golden)


if __name__ == "__main__":
    unittest.main()
