"""Keep the differences between a Mac and a Windows PC in host.py."""
import ast
import os
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory
import time
import unittest

import host
import stand_in

TOOLS = Path(__file__).resolve().parent
PLATFORM = re.compile(r"/Users/Shared|/Applications/|Epic Games|UnrealEditor\b|BatchFiles|sys\.platform|\bos\.name\b|"
                      r"\bfcntl\b|\bmsvcrt\b|killpg|\bos\.kill\(|start_new_session|creationflags|/bin/bash|sysconf")
# These run inside Blender or Unreal, which bring their own Python.
INSIDE = re.compile(r"^\s*(?:import|from) (?:bpy|unreal|mathutils)\b", re.M)


def scripts():
    return {path.stem: path.read_text(encoding="utf-8") for path in TOOLS.glob("*.py")}


class HostTests(unittest.TestCase):
    def test_no_other_tool_names_a_platform(self):
        for name, text in scripts().items():
            if name not in ("host", "stand_in") and not name.startswith("test_"):
                with self.subTest(name):
                    self.assertEqual([], PLATFORM.findall(text), "Move this into host.py")

    def test_every_command_reads_text_as_utf8(self):
        # host.py sees to it on Windows, so a command has to import it.
        texts = scripts()
        imports = {name: {part.split(".")[0] for node in ast.walk(ast.parse(text))
                          for part in ([a.name for a in node.names] if isinstance(node, ast.Import)
                                       else [node.module or ""] if isinstance(node, ast.ImportFrom) else [])}
                   for name, text in texts.items()}

        def reaches(name, seen):
            return name == "host" or any(reaches(part, seen | {part}) for part in imports.get(name, set()) - seen)

        for name, text in texts.items():
            if 'if __name__ == "__main__"' in text and not name.startswith("test_") and not INSIDE.search(text):
                with self.subTest(name):
                    self.assertTrue(reaches(name, {name}), "Add import host")

    def test_end_stops_a_command_and_its_children(self):
        code = ("import subprocess, sys, time\nprint(subprocess.Popen([sys.executable, '-c', "
                "'import time; time.sleep(60)']).pid, flush=True)\ntime.sleep(60)")
        with subprocess.Popen([sys.executable, "-c", code], stdout=subprocess.PIPE, text=True, **host.APART) as parent:
            child = int(parent.stdout.readline())
            self.assertTrue(host.alive(parent.pid) and host.alive(child))
            host.end(parent.pid)
        self.assertTrue(gone(child))
        self.assertFalse(host.alive(parent.pid))

    def test_only_one_process_holds_a_lock(self):
        with TemporaryDirectory() as folder:
            path = Path(folder) / "lock"
            code = (f"import sys, time; sys.path.insert(0, {str(TOOLS)!r}); import host; f = open({str(path)!r}, 'a')\n"
                    "host.lock(f); print('held', time.monotonic(), flush=True); time.sleep(.5); print(time.monotonic())")
            both = [subprocess.Popen([sys.executable, "-X", "utf8", "-c", code], stdout=subprocess.PIPE, text=True)
                    for _ in range(2)]
            turns = sorted(tuple(float(line.split()[-1]) for line in one.communicate(timeout=60)[0].splitlines())
                           for one in both)
        self.assertLessEqual(turns[0][1], turns[1][0])

    def test_the_computer_describes_itself(self):
        self.assertGreater(host.memory(), 1)
        with TemporaryDirectory() as folder:
            found = subprocess.run([sys.executable, "-c", "from pathlib import Path; print(Path.home())"],
                                   env={**os.environ, **host.home(folder)}, stdout=subprocess.PIPE, text=True).stdout
            self.assertEqual(Path(folder), Path(found.strip()))
            stand_in.program(Path(folder) / "tool", "import sys; print(sys.argv[1:]); sys.exit(3)")
            ran = subprocess.run([str(host.program(Path(folder) / "tool")), "two words"], stdout=subprocess.PIPE, text=True)
        self.assertEqual((3, "['two words']"), (ran.returncode, ran.stdout.strip()))


def gone(pid):
    """Whether a process ended. A Mac or Linux can list one for a moment longer."""
    for _ in range(50):
        if not host.alive(pid):
            return True
        if not host.WINDOWS and subprocess.run(["ps", "-o", "stat=", "-p", str(pid)], stdout=subprocess.PIPE,
                                               text=True).stdout.strip().startswith("Z"):
            return True
        time.sleep(.1)
    return False


if __name__ == "__main__":
    unittest.main()
