"""Check the seam between the Unreal bridge and the pinned Quest revision.

check        The pin, upstream.lock, dependencies and modules. Needs no compiler.
trial [REV]  Build and test the bridge against another Quest revision in a temporary
             copy, by default the latest origin/main. The checkout and the pin stay put.
             Lists what an agent may adapt alone apart from what a person decides.
"""
from __future__ import annotations

import argparse
import difflib
from functools import lru_cache
import json
import os
from pathlib import Path
import re
import shutil
import signal
import subprocess
import sys
import tempfile
from zipfile import ZipFile

import host  # Text is UTF-8 on Windows too.

REPO = Path(__file__).resolve().parents[2]
BRIDGE = "Unreal/Bridge"
LOCK = f"{BRIDGE}/upstream.lock"
CARGO_TEST = f"cargo test --locked --manifest-path {BRIDGE}/Cargo.toml"
ACCEPT = f"QUEST_BLESS=1 {CARGO_TEST} upstream"
GOLDEN = {"rules": "Balance", "saves": "Save files"}
CORPUS = "every_save_in_quests_corpus_opens"

# Deliberate differences only, each with its reason. An entry that is no longer
# needed fails the check as well, so these lists cannot outlive their purpose.
DEPENDENCY_EXCEPTIONS: dict[str, str] = {}
SPRITES = "Private to Quest's ui module. The bridge reads the archetype and palette of each enemy."
MODULE_EXCEPTIONS = {
    "ui/enemy_sprite_data": SPRITES,
    "ui/enemy_sprites": SPRITES,
    "ui/fracture_sprites_1": SPRITES,
    "ui/fracture_sprites_2": SPRITES,
}


class Problem(Exception):
    """Something to fix, worded as the next step."""


def git(repo, *args):
    run = subprocess.run(["git", "-C", str(repo), *args], stdout=subprocess.PIPE,
                         stderr=subprocess.PIPE, encoding="utf-8")
    if run.returncode:
        raise Problem(f"git {' '.join(args)} failed in {repo}\n{run.stderr.strip()}")
    return run.stdout.strip()


def quest(root):
    # In an empty submodule folder Git would answer for the outer repository.
    if not (root / "QuestCore/.git").exists():
        raise Problem("QuestCore is not checked out. Run git submodule update --init QuestCore")
    return root / "QuestCore"


def files(folder):
    def read(name):
        path = folder / name
        return path.read_text(encoding="utf-8") if path.is_file() else None
    return read


def revision(repo, rev):
    @lru_cache(maxsize=None)
    def read(name):
        # Match files()'s universal newlines, including for CRLF blobs in Git.
        run = subprocess.run(["git", "-C", str(repo), "show", f"{rev}:{name}"],
                             stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, encoding="utf-8")
        return None if run.returncode else run.stdout
    return read


# The lock. Keep the format, cut and hash in step with Bridge/src/upstream.rs.

def digest(text):
    value = 0xCBF29CE484222325
    for word in text.split():
        for byte in word.encode() + b" ":
            value = (value ^ byte) * 0x100000001B3 % 2**64
    return f"{value:016x}"


class Entry:
    def __init__(self, line):
        self.kind, self.hash, self.file, rest = line.split(" ", 3)
        self.block, self.steps, quoted = f"{self.file} {rest}", [], json.JSONDecoder().raw_decode
        while True:
            last = rest.startswith("last ")
            start, end = quoted(rest[5 * last:])
            rest = rest[5 * last + end:]
            stop, end = quoted(rest[len(" .. "):])
            rest = rest[len(" .. ") + end:]
            self.steps.append((last, start, stop))
            if not rest.startswith(" > "):
                break
            rest = rest[len(" > "):]
        if not rest.startswith(" => "):
            raise ValueError(line)
        self.user = rest[len(" => "):]
        self.block = self.block[:-len(rest)]

    def cut(self, read):
        text = read(self.file)
        if text is None:
            raise Problem("Quest moved this file")
        for last, start, stop in self.steps:
            found = text.count(start)
            if not found:
                raise Problem(f"Quest moved {json.dumps(start, ensure_ascii=False)}")
            if found > 1 and not last:
                raise Problem(f"Quest now has {found} matches for {json.dumps(start, ensure_ascii=False)}")
            text = text[text.rindex(start) if last else text.index(start):]
            text, matched, _ = text.partition(stop)
            if not matched:
                raise Problem(f"Quest moved {json.dumps(stop, ensure_ascii=False)}")
        return text


def load_lock(root):
    path = root / LOCK
    try:
        lines = path.read_text(encoding="utf-8").splitlines()
        rev = [line.split()[1] for line in lines if line.startswith("revision ")]
        entries = [Entry(line) for line in lines if line.startswith(("compile ", "mirror "))]
        if len(rev) != 1 or not entries:
            raise ValueError("no revision or entries")
    except (OSError, ValueError) as e:
        raise Problem(f"Cannot read {LOCK} ({e}). Restore it with git checkout -- {LOCK}")
    return rev[0], entries


def changed_lines(entry, before, now, limit=12):
    """The lines that differ in one block. The diff of its whole file is often much longer."""
    try:
        old = entry.cut(before)
    except Problem:
        return []  # The reviewed revision is not in this clone.
    old, new = ([" ".join(line.split()) for line in code.splitlines()] for code in (old, now))
    found = [line for line in list(difflib.unified_diff(old, new, lineterm="", n=0))[2:] if line[0] in "+-"]
    if len(found) > limit:
        found[limit:] = [f"and {len(found) - limit} more lines"]
    return [f"      {line}" for line in found]


def fragments(read, entries, diff, before):
    """Every compiled block and mirrored function that is not the reviewed text."""
    found = []
    for entry in entries:
        lines = []
        try:
            block = entry.cut(read)
            if digest(block) == entry.hash:
                continue
            what, lines = "Changed", changed_lines(entry, before, block)
        except Problem as e:
            what = f"{e}. Correct the anchor in " + (
                "build.rs" if entry.kind == "compile" else "MIRRORS (src/upstream.rs)")
        role = "Compiled into" if entry.kind == "compile" else "Mirrored by"
        found.append("\n".join([what, f"    {entry.block}", f"    {role} {entry.user}", *lines,
                                f"    See {diff} -- {entry.file}"]))
    return found


# Presentation/ compiles Quest's modules in a crate of its own, so its manifest
# and module list have to follow the original ones.

def manifest(text, name):
    """The dependency tables, features and edition. Python 3.9 has no TOML parser."""
    found, section = {}, ""
    for line in text.splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        if line.startswith("["):
            section = line.split("#")[0].strip()[1:-1]
            continue
        table = re.fullmatch(r"((?:target\..+\.)?dependencies)(?:\.([\w-]+))?|features", section)
        key, _, value = (part.strip() for part in line.partition("="))
        if section == "package" and key == "edition":
            found["edition"] = value
        if not table:
            continue
        value = re.sub(r'\s+#[^"]*$', "", value)
        fields = re.findall(r'([\w-]+)\s*=\s*("[^"]*"|true|false|\[[^\]]*\])', value)
        whole = re.fullmatch(r'"[^"]*"|true|false|\[[^\]]*\]', value)
        if not re.fullmatch(r'"?[\w-]+"?', key) or not (whole or value.startswith("{") and value.endswith("}")):
            raise Problem(f"Cannot compare this line of {name}. Write the entry on one line or extend "
                          f"manifest() in upstream.py\n    {line}")
        if table.group(2):
            fields, key = [(key, value)], table.group(2)
        elif whole:
            fields = [("version", value)]
        # The order of features has no meaning.
        fields = [(k, ", ".join(sorted(re.findall(r'"[^"]*"', v)))) if v.startswith("[") else (k, v)
                  for k, v in fields]
        found.setdefault(f"{table.group(1) or section}.{key}", {}).update(fields)
    return {k: v if isinstance(v, str) else ", ".join(f"{a} {b}" for a, b in sorted(v.items()))
            for k, v in found.items()}


def text(read, name):
    content = read(name)
    if content is None:
        raise Problem(f"Quest moved {name}. Update upstream.py to follow it")
    return content


def unused(exceptions, differences, name):
    return [f"{key} is no longer a difference. Remove it from {name} in upstream.py"
            for key in sorted(exceptions.keys() - differences)]


def dependencies(root, read):
    ours = manifest((root / BRIDGE / "Presentation/Cargo.toml").read_text(encoding="utf-8"),
                    "Presentation/Cargo.toml")
    theirs = manifest(text(read, "Cargo.toml"), "QuestCore/Cargo.toml")
    differ = {key for key in ours.keys() | theirs.keys() if ours.get(key) != theirs.get(key)}
    return [f"{key} is {ours.get(key, 'missing')} here and {theirs.get(key, 'missing')} in Quest. Match "
            f"{BRIDGE}/Presentation/Cargo.toml to QuestCore/Cargo.toml, then run cargo build in {BRIDGE}"
            for key in sorted(differ - DEPENDENCY_EXCEPTIONS.keys())
            ] + unused(DEPENDENCY_EXCEPTIONS, differ, "DEPENDENCY_EXCEPTIONS")


def modules(root, read):
    ours = (root / BRIDGE / "Presentation/lib.rs").read_text(encoding="utf-8")
    ours = set(re.findall(r'^#\[path = "\.\./\.\./\.\./QuestCore/src/(.+?)(?:/mod)?\.rs"\]$', ours, re.M))
    theirs = {name for file in ("src/lib.rs", "src/main.rs")
              for name in re.findall(r"^(?:pub(?:\(\w+\))? )?mod (\w+);", text(read, file), re.M)}
    found = [f"Quest has a new module {name}. Add it to {BRIDGE}/Presentation/lib.rs, or to "
             "MODULE_EXCEPTIONS in upstream.py with a reason"
             for name in sorted(theirs - ours - MODULE_EXCEPTIONS.keys())]
    found += [f"{BRIDGE}/Presentation/lib.rs has a module {name} that Quest's lib.rs and main.rs do not. "
              "Remove it, or add it to MODULE_EXCEPTIONS in upstream.py with a reason"
              for name in sorted(ours - theirs - MODULE_EXCEPTIONS.keys())]
    return found + unused(MODULE_EXCEPTIONS, ours ^ theirs, "MODULE_EXCEPTIONS")


def pinned(root):
    """The staged revision, which is the committed one unless a new pin is staged."""
    entry = git(root, "ls-files", "--stage", "--", "QuestCore").split()
    if len(entry) < 2 or entry[0] != "160000":
        raise Problem("QuestCore is not a submodule in the index. Run git status")
    return entry[1]


def pin(root, core, reviewed):
    now, checkout = pinned(root), git(core, "rev-parse", "HEAD")
    found, skipped = [], []
    if checkout != now:
        found.append(f"QuestCore is at {checkout} but the pin is {now}. Stage the new pin with "
                     "git add QuestCore, or return to the old one with git submodule update QuestCore")
    if reviewed != now:
        found.append(f"{LOCK} was reviewed at {reviewed} but the pin is {now}. Check out the pin, review "
                     f"git -C QuestCore log {reviewed}..{now} and accept with\n    {ACCEPT}")
    run = ["git", "-C", str(core)]
    if subprocess.run([*run, "rev-parse", "--verify", "--quiet", "origin/main"],
                      stdout=subprocess.DEVNULL).returncode:
        skipped.append(f"Whether {now} is on Quest's main branch. There is no local origin/main. "
                       "Run git -C QuestCore fetch origin main:refs/remotes/origin/main")
    elif subprocess.run([*run, "merge-base", "--is-ancestor", now, "origin/main"],
                        stderr=subprocess.DEVNULL).returncode:
        if git(core, "rev-parse", "--is-shallow-repository") == "true":
            skipped.append(f"Whether {now} is on Quest's main branch. The local history is shallow. "
                           "Run git -C QuestCore fetch --unshallow origin")
        else:
            found.append(f"The pin {now} is not on the local origin/main. Run git -C QuestCore fetch origin "
                         "and check again. If it still fails, merge the revision into Quest first")
    return found, skipped


def check(root=REPO):
    """Return the problems, and what could not be verified here."""
    try:
        core = quest(root)
        reviewed, entries = load_lock(root)
        found, skipped = pin(root, core, reviewed)
    except Problem as e:
        return [str(e)], []
    # Compare the checkout, since that is what Cargo compiles.
    read = files(core)
    span = "" if git(core, "rev-parse", "HEAD") == reviewed else f" {reviewed}"
    changed = fragments(read, entries, f"git -C QuestCore diff{span}", revision(core, reviewed))
    if changed:
        found += [*changed, f"Review each block above, correct the anchors that moved, then accept with\n    {ACCEPT}"]
    for compare in (dependencies, modules):
        try:
            found += compare(root, read)
        except Problem as e:
            found.append(str(e))
    return found, skipped


SERDE = re.compile(r"#\[derive\([^)]*(?:Serialize|Deserialize)[^)]*\)\]\s*(?:(?:#\[[^\]]*\]|//[^\n]*\n)\s*)*"
                   r"(?:pub(?:\([^)]*\))? )?(?:struct|enum) (\w+)(?:[^\n]*;|.*?^\})", re.S | re.M)
SAVES = re.compile(r"^.*(?:\w*SAVE\w*VERSION\w*: |\.join\(\"[^\"]*\.json\"\)).*$", re.M)


def shipped(read, file):
    """The code a player runs, without comments and tests."""
    return re.sub(r"(?<!:)//.*", "", (read(file) or "").split("#[cfg(test)]\nmod ")[0])


def saved(code):
    """Serialized types and save locations, by name."""
    found = {match.group(1): digest(match.group()) for match in SERDE.finditer(code)}
    found.update((line.strip(), "") for line in SAVES.findall(code))
    return found


def save_changes(core, base, rev):
    old, new, found = revision(core, base), revision(core, rev), []
    names = git(core, "diff", "--no-renames", "--name-only", base, rev, "--", "src").splitlines()
    for file in (name for name in names if name.endswith(".rs") and "/bin/" not in name):
        was, now = shipped(old, file), shipped(new, file)
        if digest(was) == digest(now):
            continue
        before, after = saved(was), saved(now)
        what = [f"{name} {'changed' if name in before and name in after else 'added' if name in after else 'removed'}"
                for name in sorted(before.keys() | after.keys()) if before.get(name) != after.get(name)]
        if not what and file.endswith("persistence.rs"):
            what = ["Loading or saving changed"]
        found += [f"{file}  {item}" for item in what]
    return found


def report(title, lines, empty="None"):
    print(f"\n{title}" + (f" ({len(lines)})" if lines else ""))
    print("\n".join(f"  {line}" for line in lines or [empty]), flush=True)


def side_by_side(was, now):
    if was == now:
        return was
    # A comma that both words end with is not part of the change.
    end = was[-1] if was[-1] in ",.;:" and now.endswith(was[-1]) else ""
    return f"[{was[:len(was) - len(end)]} -> {now[:len(now) - len(end)]}]{end}"


def outcome(fact):
    """Whether more than a number changed. Long lists of new numbers hide such a line."""
    return fact[0] in "+-" or any(not re.search(r"\d", pair)
                                  for pair in re.findall(r"\[(\S+ -> \S+)\]", fact))


def facts(old, new):
    """The differences between two golden files, with changed words side by side."""
    found = []
    for kind, a, b, c, d in difflib.SequenceMatcher(None, old, new, autojunk=False).get_opcodes():
        if kind == "equal":
            continue
        pairs = [(was.split(), now.split()) for was, now in zip(old[a:b], new[c:d])]
        if b - a == d - c and all(len(was) == len(now) for was, now in pairs):
            found += [" ".join(side_by_side(x, y) for x, y in zip(*pair)) for pair in pairs]
        else:
            found += [f"- {line}" for line in old[a:b]] + [f"+ {line}" for line in new[c:d]]
    return found


def build(root, core, rev):
    """Compile a copy of this working tree's bridge with the other revision.

    Returns what to adapt, by golden file what a person has to decide, and what never ran.
    """
    work = Path(tempfile.mkdtemp(prefix="quest-trial-")).resolve()
    adapt, decide, unchecked = [], {name: [] for name in GOLDEN}, []
    try:
        shutil.copyfile(root / "rust-toolchain.toml", work / "rust-toolchain.toml")
        names = git(root, "ls-files", "-z", "--cached", "--others", "--exclude-standard", "--", BRIDGE)
        for name in filter(None, names.split("\0")):
            if (root / name).is_file():
                (work / name).parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(root / name, work / name)
        (work / "QuestCore").mkdir()
        archive = work / "quest.zip"
        git(core, "-c", "core.autocrlf=false", "archive", "--output", str(archive), rev)
        with ZipFile(archive) as rules:
            rules.extractall(work / "QuestCore")
        bridge = work / BRIDGE
        # As in ascent.py, a setting of the player must not lead to a real save.
        env = {k: v for k, v in os.environ.items() if not k.startswith("QUEST_")}
        env.update(CARGO_TARGET_DIR=str(work / "target"), BUILD_COMMIT=rev[:7])

        def cargo(*args, **extra):
            return not subprocess.run(["cargo", args[0], "--locked", "--quiet", *args[1:]], cwd=bridge,
                                      env={**env, **extra}, stdout=sys.stderr).returncode

        # Otherwise a network problem would read as something Quest broke.
        if not cargo("fetch"):
            raise Problem("Cargo could not download the bridge's dependencies, so nothing was tried. "
                          "Check the toolchain, lockfile and connection against the Cargo error above")

        # golden.rs needs nothing from the bridge. Run it alone first, because the
        # bridge often has to be adapted before it compiles against a new Quest.
        print(f"\nComparing rules and save files in {work}", flush=True)
        own = {name: (bridge / name).read_bytes() for name in ("build.rs", "src/lib.rs")}
        (bridge / "build.rs").write_text("fn main() {}\n")
        (bridge / "src/lib.rs").write_text("#[cfg(test)]\nmod golden;\n")
        compared = cargo("test", "golden", QUEST_BLESS=",".join(GOLDEN))
        for name in GOLDEN:
            old, new = ((folder / f"{name}.golden").read_text(encoding="utf-8").splitlines()
                        for folder in (root / BRIDGE, bridge))
            decide[name] = facts(old, new) if compared else []
        if not compared:
            unchecked.extend(GOLDEN.values())
            adapt.append("The rules and save files could not be compared, so this report may miss changes that need a "
                         f"person. Adapt {BRIDGE}/src/golden.rs to the errors above, then try again")
        for name, content in own.items():
            (bridge / name).write_bytes(content)

        print(f"\nRunning cargo build in {work}", flush=True)
        if not cargo("build"):
            adapt.append("cargo build failed. The errors are above. More can follow once these are fixed")
            unchecked += ["Whether the bridge's tests pass. Their failures show changed behavior that the blocks "
                          "above cannot", "Whether every old save still opens in Unreal"]
            return adapt, decide, unchecked
        # The lock and the golden files are in the report already.
        print(f"\nRunning cargo test in {work}", flush=True)
        if not cargo("test", "--", "--skip", "lock_matches_the_sources", "--skip", "golden::", "--skip", CORPUS):
            adapt.append("cargo test failed. The errors are above. Find out what changed in the game before "
                         "adjusting a test")
        if not cargo("test", CORPUS):
            decide["saves"].append("- An existing save no longer opens in Unreal. The error is above")
        return adapt, decide, unchecked
    finally:
        shutil.rmtree(work, ignore_errors=True)


def trial(root, name):
    core = quest(root)
    _, entries = load_lock(root)
    base = pinned(root)
    if name is None:
        name = "origin/main"
        git(core, "fetch", "--quiet", "origin")
    try:
        rev = git(core, "rev-parse", "--verify", "--quiet", name + "^{commit}")
    except Problem:
        raise Problem(f"Quest has no revision {name} here. Run git -C QuestCore fetch origin, or check the name")
    print(f"Trying Quest {name} ({rev}) in place of the pin {base}")
    report("Commits since the pin", git(core, "log", "--oneline", f"{base}..{rev}").splitlines())
    dropped = git(core, "log", "--oneline", f"{rev}..{base}").splitlines()
    if dropped:
        report("Pinned commits that this revision does not have", dropped)
    failed, decide, unchecked = build(root, core, rev)
    read = revision(core, rev)
    diff = f"git -C QuestCore diff {base[:7]} {rev[:7]}"
    needed = 0
    print("\nAN AGENT MAY ADAPT THESE ALONE")
    for title, kind in (("Compiled blocks to review", "compile"), ("Mirrored code to review", "mirror")):
        found = fragments(read, [entry for entry in entries if entry.kind == kind], diff, revision(core, base))
        report(title, found)
        needed += len(found)
    for title, compare in (("Dependency differences", dependencies), ("Module differences", modules)):
        try:
            found = compare(root, read)
        except Problem as e:
            found = [str(e)]
        report(title, found)
        needed += len(found)
    report("Build and tests", failed, "Passed")
    needed += len(failed)
    report("Serialized types and save code worth a look", save_changes(core, base, rev))
    print("\nNEEDS A PERSON")
    for file, title in GOLDEN.items():
        first = [fact for fact in decide[file] if outcome(fact)]
        rest = [fact for fact in decide[file] if not outcome(fact)]
        if first and rest:
            report(f"{title}, more than a number", first)
            report(f"{title}, numbers alone", rest)
        else:
            report(title, decide[file], "Not compared" if title in unchecked else "None")
    if unchecked:
        print("\nNOT CHECKED YET. Adapt the bridge, then run this trial again")
        print("\n".join(f"  {line}" for line in unchecked))
    changed = [file for file in GOLDEN if decide[file]]
    if not needed and not changed:
        print(f"\nNothing needs adaptation. To move the pin, run git -C QuestCore checkout {rev}, accept the new "
              f"revision with\n  {ACCEPT}\nand stage it with git add QuestCore {LOCK}")
        return 0
    print("\nBefore this revision can be pinned")
    steps = [f"git -C QuestCore checkout {rev}"]
    if needed:
        steps.append(f"Adapt the {needed} items above in {BRIDGE} until cargo test only reports the lock"
                     + (" and the golden files" if changed else ""))
    steps += [ACCEPT, f"git add QuestCore {BRIDGE}", "python3 -B Unreal/Tools/upstream.py check"]
    if changed:
        steps.append("Show a person everything under NEEDS A PERSON. Only once they agree, run\n     "
                     f"QUEST_BLESS={','.join(changed)} {CARGO_TEST} golden\n     "
                     "and commit the result on its own")
    steps.append(f"Read \"Move the QuestCore pin\" in {BRIDGE}/AGENTS.md for what no command checks")
    print("\n".join(f"  {n}. {step}" for n, step in enumerate(steps, 1)))
    return 1


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("check")
    commands.add_parser("trial").add_argument("rev", nargs="?", metavar="REV")
    options = parser.parse_args()
    # Turn a termination into an exception so that the temporary copy goes too.
    signal.signal(signal.SIGTERM, lambda *_: sys.exit("Stopped"))
    if options.command == "trial":
        try:
            return trial(REPO, options.rev)
        except Problem as e:
            sys.exit(str(e))
    found, skipped = check()
    for item in found:
        print(f"- {item}")
    for item in skipped:
        print(f"NOT CHECKED: {item}")
    if found:
        sys.exit(f"\nThe seam to Quest needs attention. {LOCK} explains what is tracked.")
    print("Everything that could be checked matches the pinned Quest revision" if skipped else
          "The bridge matches the pinned Quest revision")
    return 0


if __name__ == "__main__":
    sys.exit(main())
