"""Try Quest's latest main against this game and keep one GitHub issue about the difference.

GitHub runs this every day. The issue opens when Quest moves ahead of the pin,
follows it, and closes once the pin has caught up. Without --publish, the result
is only printed.
"""
import argparse
import contextlib
import io
import json
import subprocess
import sys

import upstream

COMPARE = "https://github.com/stphung/quest/compare"
GUIDE = "https://github.com/stphung/quest-unreal/blob/main/Unreal/Bridge/AGENTS.md#move-the-questcore-pin"
MARKER = "<!-- quest-update"
LIMIT = 60_000  # GitHub accepts 65,536 characters.


def gh(*args, text=None):
    return subprocess.run(["gh", *args], input=text, check=True, stdout=subprocess.PIPE, encoding="utf-8").stdout


def marker(base, latest):
    return f"{MARKER} {base} {latest} -->"


def current():
    """The issue this tool opened, if it is still open. Never any other issue."""
    issues = json.loads(gh("issue", "list", "--state", "open", "--limit", "500", "--json", "number,body"))
    ours = [issue for issue in issues if issue["body"].startswith(MARKER)]
    return ours[0] if ours else None


def try_out(root, latest):
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        status = upstream.trial(root, latest)
    return status == 0, out.getvalue()


def describe(base, latest, commits, clean, report):
    count = f"{len(commits)} commit{'s' if len(commits) != 1 else ''}"
    result = ("The game builds and passes its tests with it, and no balance or save file changes. "
              "Only the pin has to move." if clean else
              "Something has to be adapted or agreed first. The report lists what an agent can do alone "
              "and what needs a person.")
    if len(report) > LIMIT:
        report = report[:LIMIT] + "\n… The rest is in the log of the workflow run."
    # In a code block, GitHub does not link #123 to this repository or notify anyone.
    body = "\n".join([
        marker(base, latest),
        f"Quest's main is [{count} ahead]({COMPARE}/{base[:12]}...{latest[:12]}) of the revision this game uses.",
        "", f"**Result:** {result}", "",
        f"To bring it in, follow [the guide]({GUIDE}).", "",
        "<details><summary>Full report</summary>", "", "~~~~text", report.strip(), "~~~~", "", "</details>", "",
        "This issue is updated every day and closes when the pin catches up.",
    ])
    return f"Bring in the latest Quest ({count})", body


def update(root, publish):
    core = upstream.quest(root)
    base = upstream.pinned(root)
    upstream.git(core, "fetch", "--quiet", "origin")
    latest = upstream.git(core, "rev-parse", "origin/main")
    commits = upstream.git(core, "log", "--oneline", f"{base}..{latest}").splitlines()
    issue = current() if publish else None
    if not commits:
        print(f"The pin has everything on Quest's main ({latest[:12]})")
        if issue:
            gh("issue", "close", str(issue["number"]), "--comment", f"The pin now has everything up to {latest[:12]}.")
        return
    if issue and issue["body"].startswith(marker(base, latest)):
        print(f"Issue {issue['number']} already covers {latest[:12]}")
        return
    title, body = describe(base, latest, commits, *try_out(root, latest))
    if not publish:
        print(f"{title}\n\n{body}")
    elif issue:
        gh("issue", "edit", str(issue["number"]), "--title", title, "--body-file", "-", text=body)
        print(f"Updated issue {issue['number']}")
    else:
        print(gh("issue", "create", "--title", title, "--label", "Not started", "--body-file", "-", text=body).strip())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--publish", action="store_true", help="open, update or close the issue on GitHub")
    options = parser.parse_args()
    try:
        update(upstream.REPO, options.publish)
    except upstream.Problem as problem:
        sys.exit(str(problem))
