"""Programs for tests that take the place of Cargo or the engine and record how they were called."""
import atexit
from functools import lru_cache
import io
import os
from pathlib import Path
import shlex
import sys
from tempfile import TemporaryDirectory
import zipfile


@lru_cache(maxsize=None)
def launcher():
    """One script that runs the Python file beside whatever name it was started by.

    macOS inspects each new program for over a tenth of a second, and only one at a time. Links to
    the same one are inspected once.
    """
    folder = TemporaryDirectory(prefix="quest-stand-in-")
    atexit.register(folder.cleanup)
    path = Path(folder.name) / "launcher"
    path.write_text(f'#!/bin/sh\nexec {shlex.quote(sys.executable)} "$0.py" "$@"\n')
    path.chmod(0o555)  # Writing through a link would change every stand-in.
    return path


def program(path, code):
    """Write a program that runs this Python code. Windows starts only an .exe or .bat by name."""
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    if os.name != "nt":
        path.with_name(path.name + ".py").write_text(code + "\n")
        path.unlink(missing_ok=True)
        path.symlink_to(launcher())
    elif path.suffix == ".bat":
        path.with_suffix(".py").write_text(code)
        path.write_text(f'@"{sys.executable}" "%~dpn0.py" %*\n@exit /b %ERRORLEVEL%\n')
    else:
        # The launcher that pip puts in front of every script that it installs.
        from pip._vendor import distlib
        packed = io.BytesIO()
        with zipfile.ZipFile(packed, "w") as archive:
            archive.writestr("__main__.py", code)
        path.with_suffix(".exe").write_bytes(
            (Path(distlib.__file__).parent / "t64.exe").read_bytes()
            + f'#!"{sys.executable}"\n'.encode() + packed.getvalue())
