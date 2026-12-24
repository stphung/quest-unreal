"""Keep one GitHub issue about how Quest's latest main fits this game.

GitHub runs these in order every day, each on its own machine. Only the first and
last can write to GitHub, because the middle one runs the build scripts of Quest
and its dependencies.

look          Close the issue if the pin has caught up. Say whether Quest has moved since.
try FILE      Build and test the game with Quest's main, and write the issue to a file.
publish FILE  Open the issue, or update the one that is open.
"""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryFile

import upstream

COMPARE = "https://github.com/stphung/quest/compare"
GUIDE = "https://github.com/stphung/quest-unreal/blob/main/Unreal/Bridge/AGENTS.md#move-the-questcore-pin"
MARKER = "<!-- quest-update"
REPORT, ERRORS = 45_000, 12_000  # GitHub accepts 65,536 characters in all.


def gh(*args, text=None):
    return subprocess.run(["gh", *args], input=text, check=True, stdout=subprocess.PIPE, encoding="utf-8").stdout


def current():
    """The issue this tool opened, if it is still open. Never any other issue."""
    issues = json.loads(gh("issue", "list", "--state", "open", "--limit", "500", "--json", "number,body"))
    return next((issue for issue in issues if issue["body"].startswith(MARKER)), None)


def revisions(root):
    """The pin, Quest's main as last fetched, and the commits between them."""
    core, base = upstream.quest(root), upstream.pinned(root)
    latest = upstream.git(core, "rev-parse", "origin/main")
    return base, latest, upstream.git(core, "log", "--oneline", f"{base}..{latest}").splitlines()


def marker(base, latest):
    return f"{MARKER} {base} {latest} -->"


def look(root):
    base, latest, commits = revisions(root)
    issue = current()
    if not commits:
        print(f"The pin has everything on Quest's main ({latest[:12]})")
        if issue:
            gh("issue", "close", str(issue["number"]), "--comment", f"The pin now has everything up to {latest[:12]}.")
        return False
    if issue and issue["body"].startswith(marker(base, latest)):
        print(f"Issue {issue['number']} already covers {latest[:12]}")
        return False
    print(f"Quest's main has {len(commits)} commits to try")
    return True


def run_trial(root, latest):
    """Whether nothing needs adapting, the report, and the output of the compiler and the tests."""
    with TemporaryFile("w+", encoding="utf-8", errors="replace") as errors:
        trial = subprocess.run([sys.executable, "-B", str(root / "Unreal/Tools/upstream.py"), "trial", latest],
                               stdout=subprocess.PIPE, stderr=errors, encoding="utf-8")
        errors.seek(0)
        output = errors.read()
    # The report always reaches its last heading. Anything less is a broken tool, not an answer.
    if "NEEDS A PERSON" not in trial.stdout:
        sys.exit(f"The trial stopped before its report.\n{trial.stdout}\n{output}")
    return trial.returncode == 0, trial.stdout.strip(), output.strip()


def fold(title, text):
    # In a code block, GitHub does not link #123 to this repository or notify anyone.
    return ["", f"<details><summary>{title}</summary>", "", "~~~~text", text, "~~~~", "", "</details>"]


def describe(base, latest, commits, clean, report, output):
    count = f"{len(commits)} commit{'s' if len(commits) != 1 else ''}"
    result = ("The game builds and passes its tests with it, and no balance or save file changes. "
              "Only the pin has to move." if clean else
              "Something has to be adapted or agreed first. The report lists what an agent can do alone "
              "and what needs a person.")
    if len(report) > REPORT:
        report = report[:REPORT] + "\n… The rest is in the log of the workflow run."
    if len(output) > ERRORS:
        output = "The start is in the log of the workflow run. …\n" + output[-ERRORS:]
    body = [marker(base, latest),
            f"Quest's main is [{count} ahead]({COMPARE}/{base[:12]}...{latest[:12]}) of the revision this game uses.",
            "", f"**Result:** {result}", "", f"To bring it in, follow [the guide]({GUIDE})."]
    # The report speaks of the errors above it.
    if not clean and output:
        body += fold("Errors from the build and the tests", output)
    body += fold("Full report", report)
    body += ["", "This issue follows Quest every day and closes when the pin catches up."]
    return dict(title=f"Bring in the latest Quest ({count})", body="\n".join(body))


def publish(update):
    issue = current()
    if issue:
        gh("issue", "edit", str(issue["number"]), "--title", update["title"], "--body-file", "-", text=update["body"])
        print(f"Updated issue {issue['number']}")
    else:
        print(gh("issue", "create", "--title", update["title"], "--label", "Not started", "--body-file", "-",
                 text=update["body"]).strip())


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("look")
    for name in ("try", "publish"):
        commands.add_parser(name).add_argument("file", type=Path)
    options = parser.parse_args()
    if options.command == "look":
        new = look(upstream.REPO)
        if "GITHUB_OUTPUT" in os.environ:
            with open(os.environ["GITHUB_OUTPUT"], "a") as output:
                output.write(f"new={'true' if new else 'false'}\n")
    elif options.command == "publish":
        publish(json.loads(options.file.read_text(encoding="utf-8")))
    else:
        base, latest, commits = revisions(upstream.REPO)
        clean, report, output = run_trial(upstream.REPO, latest)
        print(f"{output}\n\n{report}")
        update = describe(base, latest, commits, clean, report, output)
        options.file.write_text(json.dumps(update), encoding="utf-8")


if __name__ == "__main__":
    try:
        main()
    except upstream.Problem as problem:
        sys.exit(str(problem))
