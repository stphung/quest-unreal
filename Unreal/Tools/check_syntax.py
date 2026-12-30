"""Parse every tracked script in one language without running it."""
import argparse
import ast
from pathlib import Path
import shutil
import subprocess

import host

REPO = Path(__file__).resolve().parents[2]
# macOS ships this parser, so the check doesn't depend on a Node.js install.
JSC = "/System/Library/Frameworks/JavaScriptCore.framework/Versions/Current/Helpers/jsc"
# The Python that comes with macOS. A newer syntax or keyword fails there, not
# on the machine that wrote it.
OLDEST = (3, 9)
NEWER = {("zip", "strict"), ("dataclass", "slots"), ("dataclass", "kw_only"),
         ("TemporaryDirectory", "ignore_cleanup_errors"), ("write_text", "newline")}


def python_faults(source, name):
    """Parsing alone accepts zip(strict=True) and an evaluated X | None, which both crash 3.9."""
    try:
        tree = ast.parse(source, name, feature_version=OLDEST)
    except SyntaxError as error:
        return [f"{name}:{error.lineno}: {error.msg}"]
    deferred = any(isinstance(node, ast.ImportFrom) and node.module == "__future__"
                   and any(item.name == "annotations" for item in node.names) for node in tree.body)
    faults = []
    for node in ast.walk(tree):
        if isinstance(node, ast.Call):
            called = getattr(node.func, "id", getattr(node.func, "attr", None))
            faults += [f"{name}:{node.lineno}: {called}({word.arg}=…) needs a newer Python"
                       for word in node.keywords if (called, word.arg) in NEWER]
        for hint in (getattr(node, "annotation", None), getattr(node, "returns", None)):
            if hint is not None and not deferred and any(
                    isinstance(part, ast.BinOp) and isinstance(part.op, ast.BitOr) for part in ast.walk(hint)):
                faults.append(f"{name}:{hint.lineno}: import annotations from __future__ to write X | Y")
    return faults


def javascript():
    """The command that parses one file, or None without a JavaScript engine."""
    if Path(JSC).is_file():
        return [JSC, "-e", "checkSyntax(arguments[0])", "--"]
    node = shutil.which("node")
    return [node, "--check"] if node else None


def tracked(*patterns):
    names = subprocess.check_output(["git", "ls-files", "-z", "--", *patterns], cwd=REPO, text=True)
    # check_project.py reports a tracked file that is missing.
    return [name for name in names.split("\0") if name and (REPO / name).is_file()]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("language", choices=("python", "shell", "javascript"))
    language = parser.parse_args().language
    if language == "python":
        names = tracked("*.py")
        faults = [fault for name in names for fault in python_faults((REPO / name).read_bytes(), name)]
    else:
        names = tracked("*.js") if language == "javascript" else tracked("*.sh", "*.command", ".githooks/*")
        command = javascript() if language == "javascript" else [host.BASH, "-n"]
        if not command:
            raise SystemExit("Install Node.js, or run this on macOS")
        # One file per process. Both bash and node ignore a second name.
        runs = [(name, subprocess.run([*command, name], cwd=REPO, text=True, stdout=subprocess.PIPE,
                                      stderr=subprocess.STDOUT)) for name in names]
        faults = [f"{name}: {run.stdout.strip()}" for name, run in runs if run.returncode]
    if faults or not names:
        raise SystemExit("\n".join(faults) or f"Found no {language} files")
    print(f"{len(names)} files parse")


if __name__ == "__main__":
    main()
