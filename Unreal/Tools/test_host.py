"""Keep platform differences in host.py and let Blender choose available devices."""
import ast
import os
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory
import time
import unittest
from unittest import mock

import check_syntax
import host
import stand_in

TOOLS = Path(__file__).resolve().parent
REPO = TOOLS.parents[1]
FILM = REPO / "Cinematics/Departure-07"
PLATFORM = re.compile(r"/Users/Shared|/Applications/|Epic Games(?!, Inc\.)|UnrealEditor\b|MacEditor|WindowsEditor|BatchFiles|sys\.platform|\bos\.name\b|"
                      r"\bfcntl\b|\bmsvcrt\b|killpg|\bos\.kill\(|start_new_session|creationflags|/bin/bash|sysconf")
# These run inside Blender or Unreal, which bring their own Python.
INSIDE = re.compile(r"^\s*(?:import|from) (?:bpy|unreal|mathutils)\b", re.M)
# A shell that only one computer has, its folders and its compiler.
SHELL = re.compile(r"\bzsh\b|\bxcrun\b|/private/tmp|/Applications/|\$\{\w+:[aAh]")
# Headers that come with macOS or with Windows.
SYSTEM = re.compile(r"#import\b|#include <(?:Metal|Foundation|Core\w+|AppKit|simd|windows|d3d\w*|dxgi\w*|wrl)\b|"
                    r"\[\[|\btexture2d<|\bregister\(|\bSV_\w+", re.I)


def scripts():
    """Keep package paths and the film prefix so modules with the same name stay distinct."""
    texts = {prefix + path.stem: path.read_text(encoding="utf-8")
             for prefix, folder in (("", TOOLS), ("film/", FILM)) for path in folder.glob("*.py")}
    for name in check_syntax.tracked("Unreal/Tools/*/*.py"):
        path = REPO / name
        texts[path.relative_to(TOOLS).with_suffix("").as_posix()] = path.read_text(encoding="utf-8")
    return texts


def fixed_backends(text):
    """Allow backend comparisons and driver probes. Reject assigning a literal Cycles backend."""
    if "compute_device_type" not in text:
        return
    for node in ast.walk(ast.parse(text)):
        if isinstance(node, (ast.Assign, ast.AnnAssign)) and isinstance(node.value, ast.Constant):
            targets = node.targets if isinstance(node, ast.Assign) else [node.target]
            if any(isinstance(t, ast.Attribute) and t.attr == "compute_device_type" for t in targets):
                yield node.lineno, node.value.value


class HostTests(unittest.TestCase):
    def test_cache_launch_requires_this_sponsor_and_the_default_local_service(self):
        with TemporaryDirectory() as folder, mock.patch.multiple(host, MAC=True, ENGINE=Path(folder)), \
                mock.patch.dict(os.environ, {}, clear=True), mock.patch.object(subprocess, "run") as launch:
            root = Path(folder)
            log = root / "ZenLaunch.log"
            (root / "Quest.uproject").touch()
            launcher = root / "Binaries/Mac/ZenLaunch"
            launcher.parent.mkdir(parents=True)
            env = host.home(root)
            self.assertFalse(host.sponsor_zen(root, log, env))
            launcher.touch()
            for key, value in (("QUEST_SHARE_ZEN", "0"), ("UE_ZenDataPath", "custom"),
                               ("UE-ZenSubprocessDataPath", "custom"), ("UE-LocalDataCachePath", "custom")):
                with mock.patch.dict(os.environ, {key: value}):
                    self.assertFalse(host.sponsor_zen(root, log, env))
            with mock.patch.object(host, "MAC", False):
                self.assertFalse(host.sponsor_zen(root, log, env))
            launch.assert_not_called()

            pid = os.getpid()
            ready = "Unreal Zen Storage Server HTTP service at http://[::1]:8558 status: OK!."
            owner = f"ZenServer is now running with sponsor ids [{pid}]."
            for report, ok in ((ready + "\n" + owner, True), (ready, False), (owner, False),
                               (ready + owner.replace(str(pid), "0"), False), (ready.replace("8558", "9000") + owner, False)):
                def write(cmd, *, stdout, **kwargs):
                    self.assertEqual(cmd[:3], [launcher, root / "Quest.uproject", f"-SponsorProcessID={pid}"])
                    self.assertTrue(kwargs["check"])
                    stdout.write(report)
                launch.side_effect = write
                self.assertEqual(host.sponsor_zen(root, log, env), ok)
            for failure in (OSError(), subprocess.CalledProcessError(1, []), subprocess.TimeoutExpired([], 20)):
                launch.side_effect = failure
                self.assertFalse(host.sponsor_zen(root, log, env))

    def test_a_game_rechecks_its_sponsored_cache_and_can_revert_to_auto_launch(self):
        root = Path("current")
        with mock.patch.object(host, "MAC", True), mock.patch.dict(os.environ, {}, clear=True), \
                mock.patch("http.client.HTTPConnection") as connect:
            connection = connect.return_value
            self.assertNotIn("-NoZenAutoLaunch", host.game_worker(root))
            os.environ["QUEST_CHECK_ZEN"] = str(root / "Quest.uproject")
            self.assertNotIn("-NoZenAutoLaunch", host.game_worker(Path("other")))
            connect.assert_not_called()
            for status in (200, 503):
                connection.getresponse.return_value.status = status
                self.assertEqual("-NoZenAutoLaunch" in host.game_worker(root), status == 200)
                connection.request.assert_called_with("GET", "/health/ready")
            connection.request.side_effect = OSError("not running")
            self.assertNotIn("-NoZenAutoLaunch", host.game_worker(root))
            self.assertEqual(connection.close.call_count, 3)

    def test_playtest_directory_watch_closes_resources_even_if_registration_fails(self):
        with mock.patch.object(host, "MAC", True), mock.patch.object(host, "select") as events, \
                mock.patch.object(os, "open", return_value=7), mock.patch.object(os, "close") as close:
            queue = events.kqueue.return_value
            with host.watch_writes("folder") as wait:
                wait(.02)
            self.assertEqual(queue.control.call_args_list,
                             [mock.call([events.kevent.return_value], 0, 0), mock.call(None, 1, .02)])
            close.assert_called_once_with(7)
            queue.close.assert_called_once_with()
            queue.control.side_effect = OSError("unsupported filesystem")
            with host.watch_writes("folder") as wait:
                self.assertIsNone(wait)
            self.assertEqual(queue.close.call_count, 2)
            self.assertEqual(close.call_count, 2)

    def test_study_cache_keeps_custom_compilers_and_other_platforms_unchanged(self):
        with TemporaryDirectory() as folder, mock.patch.dict(os.environ), mock.patch.object(host, "MAC", True):
            os.environ.pop("CXX", None)
            os.environ.pop("QUEST_CLANG_CACHE", None)
            os.environ["QUEST_COMPILER_CACHE"] = folder
            path = Path(folder) / "Clang"
            self.assertEqual(host.clang_cache(), {"QUEST_CLANG_CACHE": str(path)})
            self.assertTrue(path.is_dir())
            with mock.patch.object(host, "MAC", False):
                self.assertFalse(host.clang_cache())
            for env in ({"CXX": "my-compiler"}, {"QUEST_CLANG_CACHE": "0"}):
                with mock.patch.dict(os.environ, env):
                    self.assertFalse(host.clang_cache())
            with mock.patch.object(Path, "mkdir", side_effect=PermissionError):
                self.assertFalse(host.clang_cache())

    def test_studies_link_new_executables_and_fall_back_to_plain_compilation(self):
        with TemporaryDirectory() as folder, mock.patch.dict(os.environ), mock.patch.object(host, "MAC", True), \
                mock.patch("subprocess.run") as run:
            os.environ.pop("CXX", None)
            root = Path(folder).resolve()
            output, source = root / "example", root / "example.cpp"
            os.environ["QUEST_CLANG_CACHE"] = str(root / "Clang")
            run.return_value = subprocess.CompletedProcess([], 0, stderr=b"")
            self.assertEqual(host.compile_cpp(source, output, "-Werror"), host.program(output))
            cached = run.call_args[0][0]
            self.assertIn("-fcache-compile-job", cached)
            self.assertIn("-fdepscan=inline", cached)
            self.assertIn("-Werror", cached)
            self.assertEqual(cached[-3:], [str(source), "-o", str(host.program(output))])
            run.reset_mock()
            run.return_value = subprocess.CompletedProcess([], 1, stderr=b"unsupported option")
            host.compile_cpp(source, output, "-Werror")
            self.assertEqual(run.call_count, 2)
            plain = run.call_args[0][0]
            self.assertEqual(plain, [cached[0], *cached[cached.index("-std=c++17"):]])
            self.assertTrue(run.call_args[1]["check"])
            run.side_effect = [run.return_value, subprocess.CalledProcessError(1, plain)]
            with self.assertRaises(subprocess.CalledProcessError):
                host.compile_cpp(source, output, "-Werror")

    @unittest.skipIf(host.WINDOWS, "The Mac editor uses Unix object files")
    def test_quick_saves_expire_only_the_affected_mac_objects(self):
        with TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            objects = root / "Intermediate/Build" / host.PLATFORM / os.uname().machine / "UnrealEditor/Development/Quest"
            objects.mkdir(parents=True)
            source = root / "Source/Quest"
            source.mkdir(parents=True)
            # A precise difference independent of scheduler delays or filesystem creation times.
            now = time.time_ns() + 10_000_000_000
            for name, delta in (("Recent", 250_000_000), ("Old", -1_000_000_000), ("Native", 2_000_000_000)):
                unit = source / (name + ".cpp")
                obj = objects / (name + ".cpp.o")
                unit.write_text("source")
                obj.write_bytes(b"compiled")
                os.utime(unit, ns=(now, now + delta))
                os.utime(obj, ns=(now, now))
            (source / "Linked.cpp").write_text("source")
            (objects / "Linked.cpp.o").symlink_to(objects / "Old.cpp.o")
            host.refresh_mac_objects(root)
            self.assertFalse((objects / "Recent.cpp.o").exists())
            self.assertTrue((objects / "Linked.cpp.o").is_symlink())
            self.assertTrue((objects / "Old.cpp.o").is_file())
            self.assertTrue((objects / "Native.cpp.o").is_file())
            self.assertEqual((source / "Recent.cpp").stat().st_mtime_ns, now + 250_000_000)

    def test_rust_cache_keeps_targets_local_and_respects_overrides(self):
        with TemporaryDirectory() as temp, mock.patch.object(host, "WINDOWS", False), \
                mock.patch.object(host, "CACHES", Path(temp)), mock.patch.dict(os.environ, QUEST_RUST_CACHE="1"), \
                mock.patch("shutil.which", return_value="/tools/sccache"), \
                mock.patch("subprocess.check_output", return_value="sccache 0.23.0") as version:
            a = host.rust_cache({}, Path(temp) / "A")
            b = host.rust_cache({}, Path(temp) / "B")
            self.assertEqual(a["SCCACHE_SERVER_UDS"], b["SCCACHE_SERVER_UDS"])
            self.assertEqual(a["SCCACHE_DIR"], b["SCCACHE_DIR"])
            self.assertNotEqual(a["SCCACHE_BASEDIRS"], b["SCCACHE_BASEDIRS"])
            self.assertFalse(set(a) & {"CARGO_BUILD_BUILD_DIR", "CARGO_TARGET_DIR"})
            for env in [{"RUSTC_WRAPPER": ""}, {"CARGO_BUILD_RUSTC_WRAPPER": "other"},
                        {"SCCACHE_DIR": "/mine"}, {"CARGO_INCREMENTAL": "1"}]:
                self.assertEqual(host.rust_cache(env, Path(temp)), {})
            version.return_value = "sccache 0.12.0"
            self.assertEqual(host.rust_cache({}, Path(temp)), {})
            version.side_effect = OSError()
            self.assertEqual(host.rust_cache({}, Path(temp)), {})

    def test_cache_port_stays_stable_until_taken(self):
        with TemporaryDirectory() as temp, (Path(temp) / "lock").open("a+b") as guard:
            first = host.cache_port(guard)
            self.assertEqual(host.cache_port(guard), first)
            with host.socket.create_server(("127.0.0.1", first)):
                second = host.cache_port(guard)
                self.assertNotEqual(second, first)
            self.assertEqual(host.cache_port(guard), second)

    @mock.patch.object(host, "refresh_mac_objects")
    def test_editor_cache_is_loopback_only_and_follows_build_lifetime(self, refresh):
        def launch(command, *, stdout, **options):
            self.assertIn("-capacity=2", command)
            self.assertIn("-port=127.0.0.1:12345", command)
            stdout.write(b"UbaServer - Listening on 127.0.0.1:12345\n")
            stdout.flush()
            return service

        with TemporaryDirectory() as temp, mock.patch.dict(os.environ, QUEST_COMPILER_CACHE=temp, QUEST_UBA_CACHE="1"), \
                mock.patch.object(host, "MAC", True), mock.patch.object(host, "ENGINE", Path(temp)), \
                mock.patch.object(host, "free_port", return_value=12345), mock.patch("subprocess.Popen", side_effect=launch) as start:
            path = Path(temp) / "Binaries/Mac/UnrealBuildAccelerator/UbaCacheService"
            with host.editor_cache() as options:
                self.assertEqual(options, [])
            start.assert_not_called()
            path.parent.mkdir(parents=True)
            path.touch()
            service = mock.Mock()
            service.poll.return_value = None
            env = {"OTHER": "kept"}
            link = "UnrealBuildTool_UnrealBuildAccelerator__CacheLinkActions"
            with self.assertRaisesRegex(OSError, "compiler"):
                with host.editor_build(Path(temp), env) as (options, build_env):
                    self.assertEqual(options, ["-VFS", "-UBACache=127.0.0.1:12345", "-UBAWriteCache"])
                    self.assertEqual(build_env, {**env, link: "false"})
                    self.assertNotIn(link, env)
                    service.terminate.assert_not_called()
                    raise OSError("compiler")
            service.terminate.assert_called_once()
            service.wait.assert_called_once()
            refresh.assert_called_once_with(Path(temp))
            with host.editor_build(Path(temp), {link: "true"}) as (_, build_env):
                self.assertEqual(build_env[link], "true")
            with host.editor_build(Path(temp), env, enabled=False) as (options, child):
                self.assertEqual((options, child), ([], env))
            start.side_effect = OSError("service")
            with host.editor_cache() as options:
                self.assertEqual(options, [])
            with mock.patch.dict(os.environ, QUEST_UBA_CACHE="0"), host.editor_cache() as options:
                self.assertEqual(options, [])
            self.assertEqual(start.call_count, 3)

    def test_platform_guard_covers_nested_generators(self):
        # The two vanguards must not hide each other. Company also has a second level.
        texts = scripts()
        for name in ("deepset/studio", "company/physique/base", "company/vanguard", "bestiary/vanguard"):
            with self.subTest(name):
                self.assertIn(name, texts.keys())

    def test_cycles_backend_must_come_from_available_devices(self):
        self.assertEqual(list(fixed_backends("prefs.compute_device_type = 'METAL'")), [(1, "METAL")])
        self.assertEqual(list(fixed_backends("prefs.compute_device_type: str = ('CUDA')")), [(1, "CUDA")])
        self.assertEqual(list(fixed_backends("if kind == 'OPTIX': prefs.compute_device_type = kind")), [])

    def test_no_other_tool_names_a_platform(self):
        for name, text in scripts().items():
            if name not in ("host", "stand_in") and not Path(name).name.startswith("test_"):
                with self.subTest(name):
                    self.assertEqual([], PLATFORM.findall(text), "Move this into host.py")
                    if "/" in name and not name.startswith("film/"):
                        self.assertEqual([], list(fixed_backends(text)), "Ask Blender which devices are usable")

    def test_only_the_drawing_code_names_a_graphics_system(self):
        # Each computer draws the film its own way. The scene, camera, timing and shaders are shared.
        drawing = {"metal.mm", "metal.shader", "direct3d.cpp", "direct3d.shader"}
        sources = [path for kind in ("*.hpp", "*.cpp", "*.mm", "*.shader") for path in FILM.glob(kind)]
        self.assertGreater(len(sources), 20)
        self.assertLessEqual(drawing, {path.name for path in sources})
        for path in sources:
            if path.name not in drawing:
                with self.subTest(path.name):
                    self.assertEqual([], SYSTEM.findall(path.read_text(encoding="utf-8")), "Move this into the drawing code")

    @unittest.skipUnless(host.WINDOWS, "Only Windows loses its cache with another home folder")
    def test_a_check_never_starts_a_second_cache_server(self):
        # It would stop the one that a game in another checkout is using, or be stopped by it.
        settings = host.apart()
        self.assertIn("-DDC=(InstalledEnginePak,Local)", settings["UE-CmdLineArgs"])
        self.assertTrue(Path(settings["UE-LocalDataCachePath"]).is_relative_to(host.CACHES))

    def test_linux_builds_without_the_accelerator(self):
        # With it, linking fails on Ubuntu, where rm is a link to another program.
        for linux in (True, False):
            with self.subTest(linux=linux), mock.patch.object(host, "LINUX", linux):
                self.assertEqual("-NoUBA" in host.compile_editor("Quest.uproject"), linux)

    def test_no_other_file_needs_the_compiler_of_one_computer(self):
        # Cut 06 is a preserved study. Its README says why it still needs a Mac.
        names = subprocess.check_output(["git", "ls-files", "*.m", "*.mm", "*.metal", "*.swift", "*.hlsl", "*.bat", "*.ps1"],
                                        cwd=REPO, text=True).splitlines()
        self.assertEqual(["Cinematics/Departure-07/metal.mm"],
                         [name for name in names if not name.startswith("Cinematics/Departure-06/")])

    def test_both_computers_give_the_shaders_the_same_words(self):
        # Each computer can compile only its own file, so compare what the two provide.
        words, programs = {}, {}
        for name in ("metal.shader", "direct3d.shader"):
            text = (FILM / name).read_text(encoding="utf-8")
            words[name] = set(re.findall(r"^(?:#define|P|V) ([A-Z_]{3,}|fill\d)\b", text, re.M))
            programs[name] = set(re.findall(r"^(?:\w+ |\[\S+\] )?(?:Q|Out|void) ([a-z]+)\(", text, re.M))
        shared = "".join((FILM / f"{name}.shader").read_text(encoding="utf-8") for name in ("common", "sky", "surface", "optics"))
        spoken = set(re.findall(r"\b(?:[A-Z_]{3,}|fill\d)\b", shared))
        for name, given in words.items():
            self.assertEqual(set(), spoken - given, f"{name} must define these")
        self.assertEqual(*programs.values())
        self.assertEqual(9, len(programs["metal.shader"]))

    def test_scripts_and_guides_work_on_both_computers(self):
        # Cut 06 is a preserved study. Its README says why it still needs a Mac.
        names = subprocess.check_output(["git", "ls-files", "-z", "*.sh", "*.command", "*.md", ".githooks/*"], cwd=REPO, text=True)
        for name in filter(None, names.split("\0")):
            if not name.startswith("Cinematics/Departure-06/") and (REPO / name).is_file():
                with self.subTest(name):
                    self.assertEqual([], SHELL.findall((REPO / name).read_text(encoding="utf-8")),
                                     "Use bash, or a Python tool that asks host.py")

    def test_every_command_reads_text_as_utf8(self):
        # host.py sees to it on Windows, so a command has to import it.
        texts = scripts()
        imports = {name: {part.split(".")[0] for node in ast.walk(ast.parse(text))
                          for part in ([a.name for a in node.names] if isinstance(node, ast.Import)
                                       else [node.module or ""] if isinstance(node, ast.ImportFrom) else [])}
                   for name, text in texts.items()}

        def reaches(name, seen):
            beside = "film/" if name.startswith("film/") else ""
            parts = {beside + part if beside + part in texts else part for part in imports.get(name, set())}
            return name == "host" or any(reaches(part, seen | {part}) for part in parts - seen)

        for name, text in texts.items():
            # ascent.py takes options without that line.
            command = 'if __name__ == "__main__"' in text or "argparse" in imports[name]
            if command and not name.startswith("test_") and not INSIDE.search(text):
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

    def test_no_tool_gives_unreal_a_fixed_port(self):
        for name, text in scripts().items():
            with self.subTest(name):
                self.assertNotRegex(text, r"ModelContextProtocolPort=\d", "Ask host.free_port()")
                # Without one, Unreal asks for 8000, which another program may hold.
                if re.search(r"str\(host\.EDITOR\)", text):
                    self.assertIn("ModelContextProtocolPort=", text)
        self.assertNotEqual(host.free_port(), 0)

    def test_linux_tool_port_avoids_unreal_trace_control(self):
        with mock.patch.object(host, "LINUX", True), mock.patch.object(host.socket, "create_server") as create:
            server = create.return_value.__enter__.return_value
            server.getsockname.side_effect = [("127.0.0.1", port) for port in (39815, 32768, 40959, 41000)]
            self.assertEqual(host.free_port(), 41000)

    def test_only_one_process_holds_a_lock(self):
        with TemporaryDirectory() as folder:
            path = Path(folder) / "lock"
            code = (f"import sys, time; sys.path.insert(0, {str(TOOLS)!r}); import host; f = open({str(path)!r}, 'a')\n"
                    "host.lock(f); print('held', time.time(), flush=True); time.sleep(.5); print(time.time())")
            both = [subprocess.Popen([sys.executable, "-X", "utf8", "-c", code], stdout=subprocess.PIPE, text=True)
                    for _ in range(2)]
            turns = sorted(tuple(float(line.split()[-1]) for line in one.communicate(timeout=60)[0].splitlines())
                           for one in both)
        self.assertLessEqual(turns[0][1], turns[1][0])

    def test_a_parent_slice_can_limit_memory_and_cpu(self):
        gib = 2 ** 30
        with TemporaryDirectory() as root, mock.patch.object(host, "LINUX", True), \
                mock.patch.object(host, "physical_memory", return_value=(32, 25)), \
                mock.patch.object(os, "process_cpu_count", return_value=16, create=True):
            parent = Path(root)
            job = parent / "builder"
            job.mkdir()
            (job / "cpu.max").write_text("max 100000")
            (parent / "cpu.max").write_text("250000 100000")
            (parent / "memory.high").write_text(str(10 * gib))
            (parent / "memory.max").write_text(str(12 * gib))
            (parent / "memory.current").write_text(str(6 * gib))
            (parent / "memory.stat").write_text(f"anon {3 * gib}\ninactive_file {2 * gib}\n")
            (job / "memory.high").write_text("max")
            (job / "memory.max").write_text(str(11 * gib))
            with mock.patch.object(host, "cgroups", return_value=(job, parent)):
                self.assertEqual(host.capacity(), host.Capacity(3, 10, 6))
                (parent / "memory.current").write_text(str(15 * gib))
                self.assertEqual(host.capacity().available, 0)
                (parent / "cpu.max").write_text("bad value")
                self.assertEqual(host.logical_cpus(), 16)

    def test_memory_availability_from_each_system(self):
        with mock.patch.object(host, "WINDOWS", False), mock.patch.object(host, "LINUX", False), \
                mock.patch("os.sysconf", side_effect={"SC_PAGE_SIZE": 16384, "SC_PHYS_PAGES": 1572864}.get, create=True), \
                mock.patch("subprocess.check_output", return_value="Pages free: 262144.\nPages active: 890000.\nPages inactive: 131072.\n") as vm:
            self.assertEqual(host.physical_memory(), (24, 6))
            vm.side_effect = OSError
            self.assertEqual(host.physical_memory(), (24, 24))
            with mock.patch.object(host, "LINUX", True), mock.patch.object(Path, "read_text", return_value="MemAvailable: 8388608 kB\n"):
                self.assertEqual(host.physical_memory(), (24, 8))

        def memory_status(address):
            value = address._obj
            self.assertEqual(value.length, 64)
            value.total = 48 * 2 ** 30
            value.available = 20 * 2 ** 30
            return 1

        with mock.patch.object(host, "WINDOWS", True), mock.patch.object(host.ctypes, "windll", create=True) as windows:
            windows.kernel32.GlobalMemoryStatusEx.side_effect = memory_status
            self.assertEqual(host.physical_memory(), (48, 20))

    def test_linux_rehearsals_do_not_race_the_same_zen_install(self):
        with mock.patch.object(host, "LINUX", True), \
                mock.patch.object(host, "capacity", return_value=host.Capacity(12, 32, 24)), \
                mock.patch.dict(os.environ, QUEST_HEADLESS_GAMES="3"):
            self.assertEqual(host.headless_games(2), 1)
            self.assertEqual(host.headless_games(5), 1)

    @mock.patch.object(host, "LINUX", False)
    def test_headless_games_overlap_only_with_room_for_each(self):
        for cpus, available, count, expected in ((12, 13, 2, 2), (12, 9.9, 2, 1), (12, 60, 2, 2), (4, 60, 2, 1),
                                                 (12, 60, 9, 3), (8, 1, 2, 1)):
            with mock.patch.object(host, "capacity", return_value=host.Capacity(cpus, 64, available)), \
                    mock.patch.dict(os.environ):
                os.environ.pop("QUEST_HEADLESS_GAMES", None)
                self.assertEqual(host.headless_games(count), expected)
                os.environ["QUEST_HEADLESS_GAMES"] = "1"
                self.assertEqual(host.headless_games(count), 1)

    def test_gpu_memory_is_optional_and_not_pooled_across_cards(self):
        with mock.patch.object(host.shutil, "which", return_value=None) as tool, \
                mock.patch("subprocess.check_output", return_value="23552\n6144\n") as query:
            self.assertIsNone(host.free_gpu_memory())
            query.assert_not_called()
            tool.return_value = "nvidia-smi"
            self.assertEqual(host.free_gpu_memory(), 6)
            query.return_value = "[N/A]\n"
            self.assertIsNone(host.free_gpu_memory())
            query.side_effect = subprocess.TimeoutExpired("nvidia-smi", 3)
            self.assertIsNone(host.free_gpu_memory())

    def test_the_computer_describes_itself(self):
        machine = host.capacity()
        self.assertGreater(machine.total, 1)
        self.assertTrue(0 <= machine.available <= machine.total)
        self.assertGreaterEqual(machine.cpus, 1)
        with TemporaryDirectory() as folder:
            found = subprocess.run([sys.executable, "-c", "from pathlib import Path; print(Path.home())"],
                                   env={**os.environ, **host.home(folder)}, stdout=subprocess.PIPE, text=True).stdout
            self.assertEqual(Path(folder), Path(found.strip()))
            stand_in.program(Path(folder) / "tool", "import sys; print(sys.argv[1:]); sys.exit(3)")
            ran = subprocess.run([str(host.program(Path(folder) / "tool")), "two words"], stdout=subprocess.PIPE, text=True)
        self.assertEqual((3, "['two words']"), (ran.returncode, ran.stdout.strip()))


class MemoryTests(unittest.TestCase):
    """The folder in memory for the save tests. Losing it may cost time, never a test or someone's drive."""

    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.mounts = Path(folder.name) / "Memory"
        for change in (mock.patch.object(host, "compiler_cache", return_value=self.mounts.parent),
                       mock.patch.object(host, "physical_memory", return_value=(24, 12))):
            change.start()
            self.addCleanup(change.stop)

    @unittest.skipUnless(host.MAC, "Only a Mac has to make a volume")
    def test_a_real_volume_takes_saves_and_leaves_nothing(self):
        with host.memory_folder(2**26) as folder:
            self.assertTrue(folder.is_mount())
            self.assertEqual(list(folder.glob("[!.]*")), [])
            with (folder / "save").open("w") as save:
                save.write("hero")
                save.flush()
                os.fsync(save.fileno())
        self.assertEqual(list(self.mounts.iterdir()), [])

    def test_any_failed_step_falls_back_and_ejects_only_its_own_image(self):
        steps = ("attach", "createContainer", "addVolume", "mount")
        for failing in (*steps, "silent"):
            calls = []

            def run(command, **options):
                calls.append(" ".join(command))
                if failing in command:
                    raise subprocess.CalledProcessError(1, command)
                made = {"attach": "/dev/disk70  \n", "createContainer": "Started on disk70\nDisk from APFS operation: disk71\n",
                        "addVolume": "Disk from APFS operation: disk71s1\n"}
                text = next((text for step, text in made.items() if step in command), "")
                return mock.Mock(stdout="" if failing == "silent" else text)

            with self.subTest(failing=failing), mock.patch.multiple(host, MAC=True, LINUX=False), \
                    mock.patch("subprocess.run", run), mock.patch("builtins.print") as said:
                with host.memory_folder() as folder:
                    self.assertIsNone(folder)
                self.assertIn("on the drive", said.call_args.args[0])
                made = failing in steps[1:]
                self.assertEqual([call for call in calls if "detach" in call],
                                 ["hdiutil detach -force /dev/disk70"] if made else [])
                self.assertEqual(list(self.mounts.iterdir()), [])

    def test_only_a_dead_runs_own_mount_is_ejected(self):
        ended = subprocess.Popen([sys.executable, "-c", ""])
        ended.wait()
        # A folder that cannot be removed must not cost every later run its memory.
        stuck = self.mounts / "0"
        (stuck / "file").mkdir(parents=True)
        dead, live, other = (self.mounts / name for name in (str(ended.pid), str(os.getpid()), "notes"))
        for folder in (dead, live, other):
            folder.mkdir(parents=True)
        mounted = {dead, live, other}
        with mock.patch.object(Path, "is_mount", lambda path: path in mounted), \
                mock.patch.object(host, "alive", lambda pid: pid == os.getpid()), \
                mock.patch("subprocess.run", side_effect=lambda command, **_: mounted.discard(Path(command[-1]))) as eject:
            host.eject_abandoned(self.mounts)
        self.assertEqual([call.args[0] for call in eject.call_args_list], [["hdiutil", "detach", "-force", str(dead)]])
        self.assertEqual(set(self.mounts.iterdir()), {live, other, stuck})

    def test_too_little_memory_or_a_chosen_folder_uses_the_drive(self):
        with mock.patch.multiple(host, MAC=True, LINUX=False, physical_memory=mock.Mock(return_value=(8, 1.5))), \
                mock.patch("subprocess.run") as run, host.memory_folder() as folder:
            self.assertIsNone(folder)
            run.assert_not_called()
        with mock.patch.multiple(host, MAC=False, LINUX=True), mock.patch.dict(os.environ), \
                mock.patch("os.access", return_value=True), mock.patch.object(host.shutil, "disk_usage") as usage:
            for name in ("TMPDIR", "TEMP", "TMP"):
                os.environ.pop(name, None)
            for free, chosen, expected in ((2**30, None, Path("/dev/shm")), (2**30 - 1, None, None), (2**30, "/big", None)):
                usage.return_value.free = free
                if chosen:
                    os.environ["TMPDIR"] = chosen
                with host.memory_folder() as folder:
                    self.assertEqual(folder, expected)
        with mock.patch.multiple(host, MAC=False, LINUX=False), host.memory_folder() as folder:
            self.assertIsNone(folder)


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
