"""Host-specific tools and paths for building and running the editor.

Import this instead of naming a platform, a program's folder or a Unix-only call.
test_host.py fails when another tool does either.
"""
from __future__ import annotations

from contextlib import contextmanager, ExitStack, suppress
import ctypes
import os
from pathlib import Path
import re
import select
import shutil
import socket
import subprocess
import sys
import time
from typing import NamedTuple

WINDOWS = os.name == "nt"
MAC = sys.platform == "darwin"
LINUX = sys.platform == "linux"

if WINDOWS and not sys.flags.utf8_mode:
    # Windows reads and prints text in a regional encoding, which these files are not in.
    # Python can change that only as it starts, so start it again.
    os.environ["PYTHONUTF8"] = "1"
    if Path(sys.argv[0]).suffix == ".py" or "unittest" in sys.orig_argv:
        sys.exit(subprocess.run([sys.executable, *sys.orig_argv[1:]]).returncode)


def setting(name, usual):
    return Path(os.environ.get(name) or usual).expanduser()


def visual_studio():
    """The newest Visual Studio 2022. Unreal 5.9 rejects some compilers in later ones."""
    where = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    if where.is_file():
        found = subprocess.run([where, "-products", "*", "-version", "[17,18)", "-latest", "-property", "installationPath"],
                               text=True, stdout=subprocess.PIPE).stdout.strip()
        if found:
            return Path(found)
    return Path(os.environ["ProgramFiles"]) / "Microsoft Visual Studio/2022/Community"


if WINDOWS:
    PLATFORM, STAGED = "Win64", "Windows"
    PROGRAMS = Path(os.environ["ProgramFiles"])
    UNREAL = setting("UE_ROOT", PROGRAMS / "Epic Games/UE_5.9")
    ENGINE = UNREAL / "Engine"
    # The same editor as UnrealEditor.exe, but it prints its log and returns its result.
    EDITOR = ENGINE / "Binaries/Win64/UnrealEditor-Cmd.exe"
    BUILD = ENGINE / "Build/BatchFiles/Build.bat"
    PACKAGER = ENGINE / "Build/BatchFiles/RunUAT.bat"
    BLENDER = setting("BLENDER", PROGRAMS / "Blender Foundation/Blender 5.3/blender.exe")
    # Clang takes the same options here as on a Mac. It comes with Visual Studio.
    COMPILER = os.environ.get("CXX") or str(visual_studio() / "VC/Tools/Llvm/x64/bin/clang++.exe")
    LIBRARY = "quest_bridge.dll"
    # A folder for recordings that show their path, without the user's name in it.
    PLAIN = os.environ.get("PUBLIC") or "C:/Users/Public"
    CACHES = Path(os.environ.get("LOCALAPPDATA") or Path.home() / "AppData/Local")
    FFMPEG = "Run winget install --exact --id Gyan.FFmpeg, then open a new terminal."
    # The part of the film that draws with Direct3D, and the libraries it needs.
    FILM = ("direct3d.cpp", "-ld3d11", "-ldxgi", "-ld3dcompiler")
    # Windows has its own bash.exe, which opens Linux.
    BASH = str(next((folder / "bin/bash.exe" for folder in Path(shutil.which("git") or "git").parents
                     if (folder / "bin/bash.exe").is_file()), PROGRAMS / "Git/bin/bash.exe"))
elif LINUX:
    PLATFORM, STAGED = "Linux", "Linux"
    UNREAL = setting("UE_ROOT", "~/UE_5.9")
    ENGINE = UNREAL / "Engine"
    EDITOR = ENGINE / "Binaries/Linux/UnrealEditor"
    BUILD = ENGINE / "Build/BatchFiles/Linux/Build.sh"
    PACKAGER = ENGINE / "Build/BatchFiles/RunUAT.sh"
    BLENDER = setting("BLENDER", shutil.which("blender") or "/usr/bin/blender")
    # The film scene uses Clang's vector types even when no renderer is available.
    COMPILER = os.environ.get("CXX") or "clang++"
    LIBRARY = "libquest_bridge.so"
    PLAIN = "/tmp"
    CACHES = setting("XDG_CACHE_HOME", "~/.cache")
    FFMPEG = "Install FFmpeg with ffprobe."
    FILM = ()
    BASH = "/bin/bash"
else:
    PLATFORM, STAGED = "Mac", "Mac"
    UNREAL = setting("UE_ROOT", "/Users/Shared/Epic Games/UE_5.9")
    ENGINE = UNREAL / "Engine"
    EDITOR = ENGINE / "Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
    BUILD = ENGINE / "Build/BatchFiles/Mac/Build.sh"
    PACKAGER = ENGINE / "Build/BatchFiles/RunUAT.sh"
    BLENDER = setting("BLENDER", "/Applications/Blender.app/Contents/MacOS/Blender")
    # The film needs Clang, which is what c++ is on a Mac.
    COMPILER = os.environ.get("CXX") or "c++"
    LIBRARY = "libquest_bridge.dylib"
    PLAIN = "/private/tmp"
    CACHES = Path("~/Library/Caches").expanduser()
    FFMPEG = "Run brew install ffmpeg."
    FILM = ("metal.mm", "-fobjc-arc", "-framework", "Foundation", "-framework", "Metal")
    BASH = "/bin/bash"

# Unreal keeps the editor's screenshots and settings in a folder with this name.
EDITOR_FOLDER = STAGED + "Editor"


def install(mac, windows, linux):
    """The way to install something here, for messages."""
    return windows if WINDOWS else linux if LINUX else mac


def winget(package):
    return f"Run winget install --exact --id {package}, then open a new terminal."


def compiler_cache():
    # Editor checks change HOME before launching play.py.
    return setting("QUEST_COMPILER_CACHE", CACHES / "QuestUnreal").absolute()


# A Development editor module and the metadata Unreal loads alongside it.
EDITOR_MODULE = "libUnrealEditor-Quest.dylib"
EDITOR_FILES = tuple(map(Path, (EDITOR_MODULE, "UnrealEditor.modules", "UnrealEditor.uclasses", "QuestEditor.target")))
METALFX_FILES = (Path("libUnrealEditor-QuestMetalFX.dylib"), *EDITOR_FILES[1:3])


def mac_build_configs(project):
    folders = [project / "Saved", ENGINE / "Saved", Path("/usr/share/Unreal Engine"),
               Path.home() / "Library/Application Support/Unreal Engine", Path.home() / "Documents/Unreal Engine",
               Path.home() / ".config/Unreal Engine", project / "Config"]
    return [folder / "UnrealBuildTool/BuildConfiguration.xml" for folder in folders]


def mac_build_tools(project):
    """Watch the actual tools, their selectors and alternatives earlier on PATH."""
    for config in mac_build_configs(project):
        # UBT writes an empty project config on the first compile. The launcher
        # checks that it stayed empty before saving the resulting file identity.
        if not config.is_relative_to(project / "Saved") or config.exists():
            yield config
    yield from (EDITOR, BLENDER, BUILD, Path(sys.executable), ENGINE / "Build/InstalledBuild.txt",
                ENGINE / "Build/Build.version", ENGINE / "Binaries" / PLATFORM / EDITOR_FILES[1],
                ENGINE / "Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.dll",
                ENGINE / "Source/ThirdParty/Intel/ISPC/bin/Mac/ispc", Path("/var/db/xcode_select_link"))
    for args in (("--find", "clang"), ("--find", "ld"), ("--sdk", "macosx", "--show-sdk-path")):
        path = Path(subprocess.check_output(["xcrun", *args], text=True, timeout=10).strip())
        yield path / "SDKSettings.json" if args[0] == "--sdk" else path
    rustup = Path.home() / ".rustup"
    yield rustup / "settings.toml"
    yield rustup / "toolchains"
    for name in ("rustc", "cargo"):
        yield from (rustup / "toolchains").glob(f"*/bin/{name}")
    for name in ("rustc", "cargo", "sccache", COMPILER, "xcrun", "python3"):
        for folder in os.get_exec_path():
            path = Path(folder) / name
            yield path
            if path.is_file() and os.access(path, os.X_OK):
                break


def mac_toolchain():
    return [subprocess.check_output(command, text=True, timeout=10).strip() for command in
            (["xcrun", "clang", "--version"], ["xcrun", "--sdk", "macosx", "--show-sdk-build-version"])]


def rust_cache(env, repo):
    """Share compiler results, never Cargo targets. Leave configured wrappers alone."""
    if (WINDOWS or os.environ.get("QUEST_RUST_CACHE") == "0"
            or any(key in env for key in ("RUSTC_WRAPPER", "RUSTC_WORKSPACE_WRAPPER",
                                          "CARGO_BUILD_RUSTC_WRAPPER", "CARGO_BUILD_RUSTC_WORKSPACE_WRAPPER"))
            or any(key.startswith("SCCACHE_") for key in env)
            or env.get("CARGO_INCREMENTAL") == "1" or os.pathsep in str(repo)):
        return {}
    wrapper = shutil.which("sccache")
    if not wrapper:
        return {}
    # A dedicated server keeps the size limit and local storage independent of other projects.
    folder = compiler_cache() / "Rust"
    address = str(folder / "server.sock")
    if len(os.fsencode(address)) >= 104:
        return {}
    try:
        version = subprocess.check_output([wrapper, "--version"], timeout=3, text=True)
        match = re.match(r"sccache (\d+)\.(\d+)", version)
        if not match or tuple(map(int, match.groups())) < (0, 23):
            return {}
        folder.mkdir(parents=True, exist_ok=True, mode=0o700)
    except (OSError, subprocess.SubprocessError):
        return {}
    return dict(RUSTC_WRAPPER=wrapper, SCCACHE_SERVER_UDS=address,
                SCCACHE_CONF=str(folder / "local.toml"), SCCACHE_DIR=str(folder / "objects"),
                SCCACHE_CACHE_SIZE="1G", SCCACHE_IGNORE_SERVER_IO_ERROR="1",
                SCCACHE_BASEDIRS=str(repo), SCCACHE_DIRECT="false",
                SCCACHE_BASEDIRS_VERBATIM_ENV_DEPS="CARGO_MANIFEST_DIR,CARGO_MANIFEST_PATH")


def cache_port(guard):
    # Changing the command line invalidates UBT's makefile on every launch.
    guard.seek(0)
    saved = guard.read(6)
    if saved.isdigit() and 1024 <= int(saved) <= 65535 and int(saved) != 8000:
        try:
            with socket.create_server(("127.0.0.1", int(saved))):
                return int(saved)
        except OSError:
            pass
    port = free_port()
    guard.seek(0)
    guard.truncate()
    guard.write(str(port).encode())
    guard.flush()
    return port


@contextmanager
def editor_cache(enabled=True):
    """Run the installed Mac UBA service only while building, under one local writer lock."""
    service = ENGINE / "Binaries/Mac/UnrealBuildAccelerator/UbaCacheService"
    if not enabled or not MAC or os.environ.get("QUEST_UBA_CACHE") == "0" or not service.is_file():
        yield []
        return

    folder = compiler_cache() / "UBA"
    with ExitStack() as stack:
        try:
            folder.mkdir(parents=True, exist_ok=True, mode=0o700)
            guard = stack.enter_context((folder / "service.lock").open("a+b"))
            lock(guard)
            address = f"127.0.0.1:{cache_port(guard)}"
            log = folder / "service.log"
            output = stack.enter_context(log.open("wb"))
            process = subprocess.Popen([service, f"-dir={folder}", f"-port={address}", "-capacity=2", "-notips"],
                                       stdout=output, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL)
            stack.callback(stop_cache, process)
            until = time.monotonic() + 5
            while process.poll() is None and time.monotonic() < until:
                if f"Listening on {address}".encode() in log.read_bytes():
                    break
                time.sleep(.05)
            else:
                raise OSError(f"UBA cache did not start. See {log}")
        except OSError as error:
            print(f"Building without the UBA cache · {error}", flush=True)
            stack.close()
            options = []
        else:
            options = ["-VFS", f"-UBACache={address}", "-UBAWriteCache"]
        yield options


def stop_cache(process):
    if process.poll() is None:
        process.terminate()
        try:
            process.wait(timeout=10)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()


def refresh_mac_objects(root):
    """Expire only generated objects whose source edits UBT can miss.

    UE 5.9 ActionGraph.IsIndividualActionOutdated allows a second of
    clock skew on direct prerequisites. Another save can now land within
    that second. A missing object makes UBT compile *and* relink as usual.
    """
    for project, module in ((root, "Quest"), (root / "Plugins/QuestMetalFX", "QuestMetalFX")):
        objects = project / "Intermediate/Build" / PLATFORM / os.uname().machine / "UnrealEditor/Development" / module
        if not objects.is_dir() or objects.resolve() != objects:
            continue
        for source in (project / "Source" / module).rglob("*.cpp"):
            edited = source.stat()
            names = [source.name + ".o"]
            if module != "Quest":  # The plugin can use unity builds.
                names.append(f"Module.{module}.cpp.o")
            for name in names:
                obj = objects / name
                if obj.is_symlink() or not obj.is_file():
                    continue
                info = obj.stat()
                built = max(info.st_mtime_ns, int(getattr(info, "st_birthtime", 0) * 1_000_000_000))
                if (max(edited.st_mtime_ns, edited.st_ctime_ns) > built
                        and edited.st_mtime_ns <= built + 1_000_000_000):
                    obj.unlink()


@contextmanager
def editor_build(project, env, *, enabled=True):
    """Keep UBA's object cache. Let the Mac linker create the signed libraries."""
    with editor_cache(enabled) as options:
        if enabled and MAC:
            refresh_mac_objects(project)
            if options:
                # Reusing a link through UBA can leave the kernel's cached
                # signature stale. Apply the UBT setting only to this process.
                env = {"UnrealBuildTool_UnrealBuildAccelerator__CacheLinkActions": "false", **env}
        yield options, env


def compile_editor(project):
    """The command that compiles the game for the editor."""
    command = [str(BUILD), "QuestEditor", PLATFORM, "Development", f"-Project={project}", "-NoHotReloadFromIDE", "-WaitMutex"]
    # Unreal's build accelerator can't follow the link that Ubuntu has for rm, so linking fails with
    # "cannot open rm". Unreal's ordinary local build still uses every core.
    return [*command, "-NoUBA"] if LINUX else command


def program(path):
    """The name that a compiled program needs."""
    return Path(path).with_suffix(".exe") if WINDOWS else Path(path)


def clang_cache():
    """Let Clang reuse object code for the local checks, with a fresh link every time."""
    if not MAC or os.environ.get("CXX") or os.environ.get("QUEST_CLANG_CACHE") == "0":
        return {}
    folder = compiler_cache() / "Clang"
    try:
        folder.mkdir(mode=0o700, parents=True, exist_ok=True)
    except OSError:
        return {}
    return {"QUEST_CLANG_CACHE": str(folder)}


def compile_cpp(source, output, *options):
    """Compile a C++ file, and any more named in the options, into a program and return where it is."""
    output = program(output)
    # Windows would have fopen replaced with a function of its own.
    options = [*options, "-D_CRT_SECURE_NO_WARNINGS"] if WINDOWS else options
    args = ["-std=c++17", "-O2", *options, str(source), "-o", str(output)]
    cache = os.environ.get("QUEST_CLANG_CACHE")
    if MAC and cache and Path(cache).is_absolute() and not os.environ.get("CXX"):
        # The wind, pose and film checks create a new output directory on
        # every run. Clang scans the actual headers, including the ones
        # extracted into this temporary folder, before looking up an object.
        flags = ["-fdepscan=inline", f"-fdepscan-prefix-map={output.parent}=/quest-study",
                 "-Xclang", "-fcas-path", "-Xclang", cache, "-Xclang", "-fcache-compile-job"]
        attempt = subprocess.run([COMPILER, *flags, *args], stderr=subprocess.PIPE)
        if not attempt.returncode:
            if attempt.stderr:
                sys.stderr.write(attempt.stderr.decode(errors="replace"))
            return output
        # Older compilers and unusable caches still get the ordinary build.
    subprocess.run([COMPILER, *args], check=True)
    return output


def blender(script, *options, scene=None):
    """Run a script inside a fresh Blender that saves nothing by itself. Return its exit status."""
    if not BLENDER.is_file():
        sys.exit("Install Blender 5.3.1, or set BLENDER to its executable.")
    # Blender would load a scene's own scripts, so refuse them before it opens the scene.
    command = [BLENDER, "--background", "--factory-startup", "--disable-autoexec", *([scene] if scene else []),
               "--python-exit-code", "1", "--python", script, "--", *options]
    return subprocess.run([str(part) for part in command]).returncode


def home(folder):
    """The settings that move a program's home folder."""
    return {"HOME": str(folder), "USERPROFILE": str(folder)} if WINDOWS else {"HOME": str(folder)}


@contextmanager
def watch_writes(folder):
    """Wake on a new playtest answer. The caller still checks the file and its deadline."""
    if not MAC or not hasattr(select, "kqueue"):
        yield None
        return
    with ExitStack() as cleanup:
        try:
            fd = os.open(folder, os.O_RDONLY)
            cleanup.callback(os.close, fd)
            queue = select.kqueue()
            cleanup.callback(queue.close)
            event = select.kevent(fd, filter=select.KQ_FILTER_VNODE, flags=select.KQ_EV_ADD | select.KQ_EV_CLEAR,
                                  fflags=select.KQ_NOTE_WRITE)
            queue.control([event], 0, 0)
        except OSError:
            yield None
            return
        yield lambda seconds: queue.control(None, 1, seconds)


def sponsor_zen(project, log, env):
    """Ask Unreal to keep its ordinary local cache alive until this verifier exits."""
    launcher = ENGINE / "Binaries/Mac/ZenLaunch"
    if (not MAC or os.environ.get("QUEST_SHARE_ZEN") == "0" or custom_zen_path()
            or not launcher.is_file() or not (project / "Quest.uproject").is_file()):
        return False
    pid = os.getpid()
    command = [launcher, project / "Quest.uproject", f"-SponsorProcessID={pid}", "-unattended", "-stdout",
               "-FullStdOutLogOutput", "-NoSplash", "-NoP4", f"-abslog={Path(env['HOME']) / 'ZenLaunch.log'}"]
    try:
        with log.open("w") as stream:
            subprocess.run(command, cwd=project, env=env, stdin=subprocess.DEVNULL, stdout=stream,
                           stderr=subprocess.STDOUT, check=True, timeout=30)
        text = log.read_text(errors="replace")
    except (OSError, subprocess.SubprocessError):
        return False
    # A successful readiness probe alone says nothing about who owns the
    # server. Without our sponsorship it can disappear as the last game exits.
    return (f"ZenServer is now running with sponsor ids [{pid}]." in text
            and "Unreal Zen Storage Server HTTP service at http://[::1]:8558 status: OK!" in text)


def zen_ready():
    """If the sponsored service has gone away, let Unreal launch it normally."""
    import http.client
    connection = http.client.HTTPConnection("::1", 8558, timeout=1)
    try:
        connection.request("GET", "/health/ready")
        return connection.getresponse().status == 200
    except (OSError, http.client.HTTPException):
        return False
    finally:
        connection.close()


def game_worker(project, folder=None, *, save_settings=False):
    """Start a test game, optionally with its own Unreal Saved and Intermediate."""
    # init_unreal.py registers editor validators. Keep Python on in smoke and
    # the editor itself. These offscreen -game processes don't run validators.
    args = ["-DisablePython"] if MAC else []
    if MAC and os.environ.get("QUEST_CHECK_ZEN") == str(project / "Quest.uproject") and zen_ready():
        args.append("-NoZenAutoLaunch")
    if folder is None:
        return args
    # Multiprocess also prevents startup from cleaning other shader jobs.
    # Only the live viewport tests need to save their own configuration.
    args += [f"-UserDir={folder.as_posix()}", "-ForceUseProjectForEngineSavedDir",
             "-Multiprocess", "-NoAssetRegistryCacheWrite",
             f"-AssetRegistryCacheRootFolder={(project / 'Intermediate').as_posix()}"]
    if save_settings:
        args.append("-MultiprocessSaveConfig")
    return args


def review_worker(project, *recordings):
    """Read fresh takes from private Saved while validation owns the registry."""
    directory = os.environ.get("QUEST_CHECK_USER_DIR")
    if os.environ.get("QUEST_CHECK_PROJECT") != str(project / "Quest.uproject"):
        return []
    if not directory:
        return game_worker(project)
    home = Path(directory)
    folder = home / "Saved/ArtReview"
    folder.mkdir(parents=True, exist_ok=True)
    for recording in recordings:
        shutil.copyfile(recording, folder / recording.name)
    return game_worker(project, home)


def remove_check_home(folder, editor):
    """Allow up to three seconds for the editor's crash reporter to close its log."""
    logs = Path(folder.name) / "AppData/Local/CrashReportClient/Saved/Logs"
    try:
        folder.cleanup()
        return
    except PermissionError as error:
        if not WINDOWS or not editor or getattr(error, "winerror", None) != 32 or not error.filename:
            raise
        # Consecutive launches in one check can leave a numbered reporter log.
        log = Path(error.filename)
        if log.parent != logs or not re.fullmatch(r"CrashReportClient(?:_[0-9]+)?\.log", log.name, re.I):
            raise
    # Older Python versions detach the temporary folder's finalizer on the
    # first cleanup. Retry just the busy file, then remove what remains once.
    for attempt in range(30):
        time.sleep(.1)
        try:
            log.unlink(missing_ok=True)
            break
        except PermissionError as error:
            if getattr(error, "winerror", None) != 32 or attempt == 29:
                raise
    shutil.rmtree(folder.name)


def check_scratch(logs):
    """Keep Linux editor homes off the system tmpfs unless the caller chose a temp folder."""
    if not LINUX:
        return None
    explicit = next((os.environ[key] for key in ("TMPDIR", "TEMP", "TMP") if os.environ.get(key)), None)
    root = Path(explicit).resolve() if explicit else logs
    # Leave room for shader work, editor logs and Zen on the same disk,
    # including its 2 GiB low-space threshold.
    if shutil.disk_usage(root).free < 10 * 2**30:
        raise OSError(f"Need 10 GiB free in {root} for editor checks. Set TMPDIR to a larger disk directory.")
    return root


def mac_volume(mount, size):
    """Mount an empty volume that is kept in memory and hidden from the Finder. Return the image to eject."""
    def disk(*command, made=r"Disk from APFS operation: (disk\d\S*)"):
        """Run one of the system's disk tools and return the device that it made."""
        out = subprocess.run(command, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=30, check=True)
        found = re.search(made, out.stdout)
        if not found:
            raise OSError(f"{command[0]} did not name a new disk: {out.stdout.strip()}")
        return found[1]

    # This name belongs to the image until it is ejected, so it cannot be another drive.
    image = disk("hdiutil", "attach", "-nomount", f"ram://{size // 512}", made=r"/dev/(disk\d+)")
    try:
        # The same file system as the drive of every Mac that runs Unreal 5.9.
        container = disk("diskutil", "apfs", "createContainer", image)
        volume = disk("diskutil", "apfs", "addVolume", container, "APFS", "QuestChecks", "-nomount")
        disk("diskutil", "mount", "nobrowse", "-mountPoint", str(mount), volume, made=r"(mounted)")
    except BaseException:
        eject("/dev/" + image)
        raise
    return "/dev/" + image


def eject(volume):
    """Give back the memory. If that fails, a later run tries again."""
    with suppress(OSError, subprocess.SubprocessError):
        subprocess.run(["hdiutil", "detach", "-force", str(volume)], timeout=30,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def eject_abandoned(mounts):
    """Return the memory of a run that was killed. Only a volume mounted at our own path is ever ejected."""
    for mount in mounts.iterdir():
        if mount.name.isdigit() and not alive(int(mount.name)):
            if mount.is_mount():
                eject(mount)
            with suppress(OSError):  # It refuses a mounted volume and a folder with anything in it.
                mount.rmdir()


@contextmanager
def memory_folder(size=2**30):
    """An empty folder in memory, or None where the computer has no room or no way to make one.

    A save waits until the drive has it, as it must for a player. The save tests write thousands,
    and on a Mac that wait was over half of their time. Here they make the same calls and wait for nothing.
    """
    if LINUX:
        # Respect a folder that the caller chose. A container can have a very small one here.
        shared = Path("/dev/shm")
        chosen = any(os.environ.get(key) for key in ("TMPDIR", "TEMP", "TMP"))
        ready = not chosen and os.access(shared, os.W_OK | os.X_OK) and shutil.disk_usage(shared).free >= size
        yield shared if ready else None
        return
    if not MAC or physical_memory()[1] < 2 * size / 2**30:
        yield None
        return
    mounts = compiler_cache() / "Memory"
    mount, image = mounts / str(os.getpid()), None
    try:
        mounts.mkdir(parents=True, exist_ok=True, mode=0o700)
        eject_abandoned(mounts)
        mount.mkdir()
        image = mac_volume(mount, size)
    except (OSError, subprocess.SubprocessError) as error:
        print(f"Testing saves on the drive, which takes longer · {error}", file=sys.stderr, flush=True)
    try:
        yield mount if image else None
    finally:
        if image:
            eject(image)
        with suppress(OSError):
            mount.rmdir()


def custom_zen_path():
    """Whether this build redirects the editor's local data cache."""
    return any(os.environ.get(prefix + name) for prefix in ("UE_", "UE-")
               for name in ("ZenDataPath", "ZenSubprocessDataPath", "LocalDataCachePath"))


def apart(zen=None):
    """Options and settings that keep an editor with another home folder out of the way of the others here."""
    # The editor leaves its trace server running in that home, which then can't be removed.
    options, settings = ["-notraceserver"], {}
    if LINUX:
        # Resolve a user installation before a check switches to a temporary home.
        settings["UE_ROOT"] = str(UNREAL)
        if zen is not None:
            # A second Zen with the default port can shut down another checkout's server.
            options.append("-ini:Engine:[Zen.AutoLaunch]:bDesiredPortFromDataPath=True")
            if not custom_zen_path():
                zen.mkdir(exist_ok=True)
                if shutil.disk_usage(zen).free < 4 * 2**30:
                    raise OSError(f"Need 4 GiB free in {zen} for editor checks. "
                                  "Set UE_ZenDataPath to a larger disk cache.")
                settings["UE_ZenDataPath"] = str(zen)
    if WINDOWS:
        # There Unreal can't find its usual cache, so it starts a second cache server. Both take the same port, and
        # the later one stops the other, whose editor may then stop as well. Plain files need no server.
        options.append("-DDC=(InstalledEnginePak,Local)")
        settings["UE-LocalDataCachePath"] = str(CACHES / "QuestUnreal/Unreal")
    # Unreal reads the first name on Windows and the second on a Mac.
    return {**settings, "UE-CmdLineArgs": " ".join(options), "UE_CmdLineArgs": " ".join(options)}


def free_port():
    """A port that no program holds, for Unreal's tool server. A busy one is an error in the log,
    and with a fixed number two checkouts could not check at the same time."""
    # UE 5.9 Trace/Control.cpp binds before MCP. If 1985 is busy it
    # chooses 0x8000..0x9fff, inside Linux's ephemeral port range.
    for _ in range(32):
        with socket.create_server(("127.0.0.1", 0)) as server:
            port = server.getsockname()[1]
            if not LINUX or (port not in (1985, 8000) and not 0x8000 <= port <= 0x9fff):
                return port
    raise OSError("No free Linux tool port outside Unreal Trace's control range")


def physical_memory():
    """Total and currently available RAM in GiB. Include reclaimable pages."""
    if WINDOWS:
        class MemoryStatus(ctypes.Structure):
            _fields_ = [("length", ctypes.c_uint32), ("load", ctypes.c_uint32),
                        ("total", ctypes.c_uint64), ("available", ctypes.c_uint64),
                        ("other", ctypes.c_uint64 * 5)]

        status = MemoryStatus(length=ctypes.sizeof(MemoryStatus))
        if ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(status)):
            return status.total / 2**30, status.available / 2**30
        kilobytes = ctypes.c_ulonglong()
        ctypes.windll.kernel32.GetPhysicallyInstalledSystemMemory(ctypes.byref(kilobytes))
        return (kilobytes.value / 2**20,) * 2

    page = os.sysconf("SC_PAGE_SIZE") / 2**30
    total = os.sysconf("SC_PHYS_PAGES") * page
    try:
        if LINUX:
            for line in Path("/proc/meminfo").read_text().splitlines():
                if line.startswith("MemAvailable:"):
                    return total, int(line.split()[1]) / 2**20
        else:
            stats = subprocess.check_output(["/usr/bin/vm_stat"], text=True, timeout=3)
            pages = dict(line.split(":", 1) for line in stats.splitlines() if ":" in line)
            return total, sum(int(pages[k].strip().rstrip(".")) for k in ("Pages free", "Pages inactive")) * page
    except (OSError, subprocess.SubprocessError, IndexError, KeyError, ValueError):
        pass
    return total, total


def cgroups():
    """The Linux job and its parents can each impose a stricter limit."""
    if LINUX:
        try:
            root = Path("/sys/fs/cgroup")
            for line in Path("/proc/self/cgroup").read_text().splitlines():
                if line.startswith("0::/"):
                    parts = Path(line[3:]).parts[1:]
                    if ".." not in parts:
                        for end in range(len(parts), -1, -1):
                            yield root.joinpath(*parts[:end])
        except OSError:
            pass


def logical_cpus():
    """Respect affinity and the CPU time granted to this process."""
    cpus = getattr(os, "process_cpu_count", os.cpu_count)() or 1
    if not hasattr(os, "process_cpu_count") and hasattr(os, "sched_getaffinity"):
        cpus = min(cpus, len(os.sched_getaffinity(0)))
    for group in cgroups():
        try:
            quota, period = map(int, (group / "cpu.max").read_text().split())
            if period > 0:
                cpus = min(cpus, (quota + period - 1) // period)
        except (OSError, ValueError):  # "max" means no quota.
            continue
    return max(1, cpus)


class Capacity(NamedTuple):
    cpus: int
    total: float
    available: float

    def limit(self, setting, maximum, *, threads=1):
        """Apply a user cap after the CPU, memory and workload limits."""
        limit = max(1, min((self.cpus + threads - 1) // threads, int(maximum)))
        try:
            return max(1, min(limit, int(os.environ.get(setting, limit))))
        except ValueError:
            raise ValueError(f"{setting} must be a number of processes") from None


def capacity():
    """Sample once per build stage, before any of its workers start."""
    total, available = physical_memory()
    for group in cgroups():
        limits = []
        for name in ("memory.high", "memory.max"):
            try:
                limits.append(int((group / name).read_text()))
            except (OSError, ValueError):
                continue
        if not limits:
            continue
        limit = min(limits)
        total = min(total, limit / 2**30)
        try:
            used = int((group / "memory.current").read_text())
        except (OSError, ValueError):
            continue
        try:
            stats = dict(line.split() for line in (group / "memory.stat").read_text().splitlines())
            used -= int(stats.get("inactive_file", 0))
        except (OSError, ValueError):
            pass
        available = min(available, (limit - max(0, used)) / 2**30)
    return Capacity(logical_cpus(), total, max(0, min(total, available)))


def headless_games(count):
    """How many games without a picture can run at once. Each keeps several processors busy and can need 5 GiB.

    Only for rehearsals that draw nothing and wait for no clock. The checker budgets viewport games separately.
    """
    machine = capacity()
    # Rehearsals share one home. On Linux a second editor can try to execute
    # the Zen utility while the first is still copying it (ETXTBSY).
    maximum = 1 if LINUX else min(count, machine.available // 5)
    return machine.limit("QUEST_HEADLESS_GAMES", maximum, threads=4)


def free_gpu_memory():
    """Free GiB on the smallest visible NVIDIA card. Unified memory is already in the RAM budget."""
    tool = shutil.which("nvidia-smi")
    if not tool:
        return None
    try:
        lines = subprocess.check_output([tool, "--query-gpu=memory.free", "--format=csv,noheader,nounits"],
                                        text=True, stderr=subprocess.DEVNULL, timeout=3)
        return min(int(line) for line in lines.splitlines()) / 1024
    except (OSError, subprocess.SubprocessError, ValueError):
        return None


def sharing_violation(error):
    return getattr(error, "winerror", None) == 32


def lock(stream, wait=True):
    """Hold this open file, once no other process does. Closing it lets go. Without wait, raise OSError instead."""
    if not WINDOWS:
        import fcntl
        fcntl.flock(stream, fcntl.LOCK_EX | (0 if wait else fcntl.LOCK_NB))
        return
    import msvcrt
    stream.seek(0)
    while True:
        try:
            msvcrt.locking(stream.fileno(), msvcrt.LK_LOCK if wait else msvcrt.LK_NBLCK, 1)
            return
        except OSError:
            if not wait:
                raise
            # It gave up after ten tries, one a second.


def copy(sources, folder):
    """Copy files into a folder. On a Mac they take no extra space until one changes."""
    if MAC:
        for i in range(0, len(sources), 200):
            subprocess.run(["/bin/cp", "-c", *sources[i:i + 200], folder], check=True)
    else:
        for source in sources:
            shutil.copyfile(source, Path(folder) / Path(source).name)


# Processes

def politely(command):
    """A command, and its options for subprocess, that gives way to other work."""
    if WINDOWS:
        return command, dict(creationflags=subprocess.BELOW_NORMAL_PRIORITY_CLASS)
    return ["nice", "-n", "5", *command], {}


# Options for subprocess that let end() stop a command and everything it started.
APART = dict(creationflags=subprocess.CREATE_NEW_PROCESS_GROUP) if WINDOWS else dict(start_new_session=True)


def end(pid, now=True):
    """Stop a command that was started with APART, and everything it started."""
    if WINDOWS:
        subprocess.run(["taskkill", "/T", "/F", "/PID", str(pid)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        return
    import signal
    try:
        os.killpg(pid, signal.SIGKILL if now else signal.SIGTERM)
    except ProcessLookupError:
        pass


def editors():
    """How many copies of Unreal run on this computer. Each one slows down the others."""
    command = ["tasklist"] if WINDOWS else ["ps", "-axo", "comm"]
    names = subprocess.run(command, text=True, stdout=subprocess.PIPE).stdout.splitlines()
    return sum("UnrealEditor" in name for name in names)


def alive(pid):
    if not WINDOWS:
        try:
            os.kill(pid, 0)
        except OSError:
            return False
        return True
    # os.kill(pid, 0) would send Ctrl-C here.
    kernel = ctypes.windll.kernel32
    kernel.OpenProcess.restype = ctypes.c_void_p
    process = kernel.OpenProcess(0x1000, False, pid)  # Only to ask about it.
    if not process:
        return False
    status = ctypes.c_ulong()
    kernel.GetExitCodeProcess(ctypes.c_void_p(process), ctypes.byref(status))
    kernel.CloseHandle(ctypes.c_void_p(process))
    return status.value == 259  # Still running.


def become(command, env):
    """Hand this process over to a command. Windows can only wait for it."""
    command = [str(part) for part in command]
    if not WINDOWS:
        sys.stdout.flush()
        os.execve(command[0], command, env)
    try:
        sys.exit(subprocess.run(command, env=env).returncode)
    except KeyboardInterrupt:
        sys.exit(130)
