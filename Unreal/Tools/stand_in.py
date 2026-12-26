"""Programs for tests that take the place of Cargo or the engine and record how they were called."""
import io
import os
from pathlib import Path
import sys
import zipfile


def program(path, code):
    """Write a program that runs this Python code. Windows starts only an .exe or .bat by name."""
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    if os.name != "nt":
        path.write_text(f"#!{sys.executable}\n{code}\n")
        path.chmod(0o755)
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
