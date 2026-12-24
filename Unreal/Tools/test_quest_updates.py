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
        self.quest = self.root / "quest"
        subprocess.run(["git", "init", "-qb", "main", str(self.quest)], check=True)
        self.pin = commit(self.quest, "Pinned")
        subprocess.run(["git", "clone", "-q", str(self.quest), str(self.root / "QuestCore")], check=True)
        self.issues, self.calls, self.trials = [], [], []
        self.clean = True
        for target, name, value in ((updates, "gh", self.gh), (updates.upstream, "trial", self.trial),
                                    (updates.upstream, "pinned", lambda root: self.pin)):
            change = patch.object(target, name, value)
            change.start()
            self.addCleanup(change.stop)

    def gh(self, *args, text=None):
        self.calls.append((*args[:2], text))
        return json.dumps(self.issues) if args[1] == "list" else "https://example.com/issues/20"

    def trial(self, root, latest):
        self.trials.append(latest)
        print("Commits since the pin\n  abc Pay @someone back (#837)")
        return 0 if self.clean else 1

    def run_once(self, publish=True):
        self.calls.clear()
        with contextlib.redirect_stdout(io.StringIO()):
            updates.update(self.root, publish)
        return [call for call in self.calls if call[1] != "list"]

    def test_one_issue_opens_follows_quest_and_closes(self):
        self.assertEqual(self.run_once(), [])
        self.clean = False
        first = commit(self.quest, "Rebalance")
        (_, action, body), = self.run_once()
        self.assertEqual(action, "create")
        self.assertTrue(body.startswith(updates.marker(self.pin, first)))
        self.assertIn("[1 commit ahead]", body)
        self.assertIn("needs a person", body)
        # A name or number from a Quest commit must stay plain text.
        self.assertLess(body.index("~~~~text"), body.index("@someone"))

        self.issues = [dict(number=3, body="Someone wrote about Quest"), dict(number=20, body=body)]
        self.assertEqual(self.run_once(), [])
        self.assertEqual(self.trials, [first], "an unchanged Quest is not built again")
        second = commit(self.quest, "Fix")
        (_, action, body), = self.run_once()
        self.assertEqual(action, "edit")
        self.assertIn("[2 commits ahead]", body)

        self.issues[1]["body"], self.pin = body, second
        (_, action, _), = self.run_once()
        self.assertEqual(action, "close")

    def test_clean_and_broken_updates_read_differently(self):
        results = [updates.describe("a" * 40, "b" * 40, ["one"], clean, "report")[1] for clean in (True, False)]
        self.assertIn("Only the pin has to move", results[0])
        self.assertNotIn("Only the pin has to move", results[1])

    def test_a_dry_run_never_reaches_github(self):
        commit(self.quest, "Rebalance")
        self.run_once(publish=False)
        self.assertEqual(self.calls, [])

    def test_a_long_report_fits_in_an_issue(self):
        body = updates.describe("a" * 40, "b" * 40, ["one"], False, "x" * 200_000)[1]
        self.assertLess(len(body), 65_536)


if __name__ == "__main__":
    unittest.main()
