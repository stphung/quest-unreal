"""The daily Quest check, without a build, network access or GitHub."""
import contextlib
import io
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

import quest_updates as updates


def commit(repo, text):
    (repo / "rules.rs").write_text(text)
    for args in (["add", "-A"], ["-c", "user.name=Test", "-c", "user.email=test@example.com", "commit", "-qm", text]):
        subprocess.run(["git", "-C", str(repo), *args], check=True)
    return subprocess.run(["git", "-C", str(repo), "rev-parse", "HEAD"], check=True,
                          stdout=subprocess.PIPE, encoding="utf-8").stdout.strip()


class UpdateTests(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.core = self.root / "QuestCore"
        subprocess.run(["git", "init", "-qb", "main", str(self.core)], check=True)
        self.pin = self.move("Pinned")
        self.issues, self.calls = [], []
        for target, name, value in ((updates, "gh", self.gh), (updates.upstream, "pinned", lambda root: self.pin)):
            change = patch.object(target, name, value)
            change.start()
            self.addCleanup(change.stop)

    def move(self, text):
        """Quest's main gets another commit, and it is fetched."""
        latest = commit(self.core, text)
        subprocess.run(["git", "-C", str(self.core), "update-ref", "refs/remotes/origin/main", latest], check=True)
        return latest

    def gh(self, *args, text=None):
        if args[1] == "list":
            return json.dumps(self.issues)
        self.calls.append((args[1], *(a for a in args[2:3] if a.isdigit())))
        return "https://example.com/issues/20"

    def quietly(self, function, *args):
        with contextlib.redirect_stdout(io.StringIO()):
            return function(*args)

    def update(self, clean=False, report="report", output="error: no such field"):
        return updates.describe(*updates.revisions(self.root), clean, report, output)

    def test_one_issue_opens_follows_quest_and_closes(self):
        other = dict(number=3, body="Someone wrote about Quest")
        self.issues = [other]
        self.assertFalse(self.quietly(updates.look, self.root))
        self.move("Rebalance")
        self.assertTrue(self.quietly(updates.look, self.root))
        first = self.update()
        self.quietly(updates.publish, first)
        self.issues = [other, dict(number=20, body=first["body"])]
        self.assertFalse(self.quietly(updates.look, self.root), "an unchanged Quest is not built again")
        latest = self.move("Fix")
        self.assertTrue(self.quietly(updates.look, self.root))
        second = self.update()
        self.assertEqual(second["title"], "Bring in the latest Quest (2 commits)")
        self.quietly(updates.publish, second)
        self.pin = latest
        self.assertFalse(self.quietly(updates.look, self.root))
        self.assertEqual(self.calls, [("create",), ("edit", "20"), ("close", "20")])

    def test_the_issue_says_what_is_wrong_and_notifies_nobody(self):
        self.move("Rebalance")
        body = self.update(report="abc Pay @someone back (#837)")["body"]
        self.assertIn("needs a person", body)
        self.assertLess(body.index("error: no such field"), body.index("Full report"))
        # A name or number from a Quest commit must stay plain text.
        self.assertLess(body.index("~~~~text"), body.index("@someone"))
        clean = self.update(clean=True)["body"]
        self.assertIn("Only the pin has to move", clean)
        self.assertNotIn("no such field", clean)

    def test_a_long_report_fits_in_an_issue(self):
        self.move("Rebalance")
        body = self.update(report="x" * 200_000, output="y" * 200_000 + "last")["body"]
        self.assertLess(len(body), 65_536)
        self.assertIn("last\n~~~~", body)
        self.assertEqual(body.count("in the log of the workflow run"), 2)

    def test_a_trial_that_never_reports_is_a_failure(self):
        tools = self.root / "Unreal/Tools"
        tools.mkdir(parents=True)
        for ending, passes in (("print('NEEDS A PERSON'); sys.exit(1)", True), ("sys.exit(1)", False)):
            (tools / "upstream.py").write_text(f"import sys\nprint('error: E0425', file=sys.stderr)\n{ending}\n")
            with self.subTest(passes=passes):
                if passes:
                    clean, report, output = updates.run_trial(self.root, self.pin)
                    self.assertEqual((clean, report, output), (False, "NEEDS A PERSON", "error: E0425"))
                else:
                    self.assertRaises(SystemExit, updates.run_trial, self.root, self.pin)


if __name__ == "__main__":
    unittest.main()
