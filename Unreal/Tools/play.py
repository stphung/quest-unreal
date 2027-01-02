"""Build and open Quest from source, with the installed Unreal editor.

play.sh and play.cmd both start this, so a Mac and a Windows PC run the same
steps. Start it through them.
"""
from __future__ import annotations

from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import threading
import time

import binary_cache
import build_status
from bridge import cargo_environment
import host

TOOLS = Path(__file__).resolve().parent
ROOT = TOOLS.parent
REPO = ROOT.parent
PROJECT = ROOT / "Quest.uproject"
COMMANDS = ("--build", "--check", "--debug", "--journey", "--screenshots", "--motion", "--departure-parts")
SCENES = ("Pond", "Return", "Entrance", "Escape", "Trail", "Room", "Handoff")
WINDOW = ("-windowed", "-ResX=1600", "-ResY=900")
QUIET = ("-RenderOffscreen", "-unattended", "-nosound", "-ForceRes")


class Stop(Exception):
    def __init__(self, status, message=""):
        super().__init__(message)
        self.status = status


def terminal_folder(name, usual):
    """The terminal's own save folder, wherever this was started."""
    given = os.environ.get(name, "")
    return str(Path.cwd() / given) if given.strip() else str(usual)


def script(name, *options, env=None):
    status = subprocess.run([sys.executable, "-B", str(TOOLS / name), *options], cwd=ROOT, env=env).returncode
    if status:
        raise Stop(status)


def compile_game(rules, *, editor_ready=False):
    """Compile the rules and the game at once. The game loads the rules, but does not link them."""
    env = cargo_environment()

    def rust():
        result = subprocess.run(["cargo", "build", "--release", "--locked", "--manifest-path",
                                 str(ROOT / "Bridge/Cargo.toml"), *rules], cwd=ROOT, env=env)
        return result.returncode, True

    def editor():
        with host.editor_build(ROOT, ubt_environment(env)) as (options, build_env):
            result = subprocess.run([*host.compile_editor(PROJECT), *options], cwd=ROOT, env=build_env)
            return result.returncode, "-VFS" in options

    with ThreadPoolExecutor(1) as pool:
        if rules:
            flavor = "Playtest" if "playtest" in rules else "Bridge"
            cargo = pool.submit(binary_cache.build, ROOT, flavor, rust)
        game = 0 if editor_ready else binary_cache.build(ROOT, "QuestEditor", editor)
        status = (cargo.result() if rules else 0) or game
    if status:
        raise Stop(status)


def ubt_environment(env):
    """Speed up .NET startup for UnrealBuildTool without overriding local tuning."""
    # Copying os.environ to a dict loses Windows' case-insensitive lookup.
    key = str.upper if host.WINDOWS else str
    existing = {key(name) for name in env}

    def configured(*names):
        return any(key(prefix + name) in existing for name in names for prefix in ("DOTNET_", "COMPlus_"))

    # Compile methods quickly on first use and optimize hot ones later.
    build_env = env.copy()
    for option in ("TieredCompilation", "TC_QuickJit", "TC_QuickJitForLoops"):
        if not configured(option):
            build_env["DOTNET_" + option] = "1"
    # Engine file prefetch can occupy every worker while the main thread
    # waits for the continuation of SingleInstanceMutex.AcquireAsync.
    if not configured("ThreadPool_ForceMinWorkerThreads", "ThreadPool_ForceMaxWorkerThreads", "PROCESSOR_COUNT"):
        build_env["DOTNET_ThreadPool_ForceMinWorkerThreads"] = hex(host.logical_cpus() + 1)
    return build_env


def play(options):
    env = dict(os.environ)
    prepared = env.pop("QUEST_CHECK_PROJECT", "") == str(PROJECT)
    terminal = terminal_folder("QUEST_DIR", Path.home() / ".quest")
    env.update(QUEST_TERMINAL_ROOT=terminal, QUEST_CLI_DIR=terminal_folder("QUEST_CLI_DIR", terminal))
    for name in ("QUEST_IMPORT_REVIEW", "QUEST_IMPORT_SOURCE", "QUEST_CLOUD"):
        env.pop(name, None)
    options, quality = list(options), None
    while options:
        if options[0] in ("--native", "--smooth"):
            quality = options.pop(0)
        elif options[0] == "--import-cli":
            options.pop(0)
            env["QUEST_IMPORT_REVIEW"] = "1"
            if options and not options[0].startswith("-"):
                env["QUEST_IMPORT_SOURCE"] = str(Path.cwd() / options.pop(0))
        else:
            break
    # Only an ordinary game opens the personal heroes. A misspelled or misplaced
    # command must never become one, so stop before building anything.
    command = options.pop(0) if options and options[0] in COMMANDS else None
    for option in options if not command else ():
        if option.startswith(("--", "-Quest")):
            raise Stop(2, f"Unknown option {option}. To play: [--native|--smooth] [--import-cli [PATH]]\n"
                          "To build or review, begin with one of: --build --check --debug --screenshots\n"
                          "--motion --journey [SCENE] --departure-parts")
    scene = None
    if command == "--journey":
        scene = options.pop(0) if options else "Pond"
        if scene not in SCENES:
            raise Stop(1, "Choose Pond, Return, Entrance, Escape, Trail, Room or Handoff.")
    account = env.get("QUEST_PLAYTEST") or "Debug"
    if command == "--debug" and not re.fullmatch(r"[A-Za-z0-9_-]+", account):
        raise Stop(1, "Name QUEST_PLAYTEST with letters, digits, - and _ only.")
    if not host.EDITOR.is_file():
        raise Stop(1, "Set UE_ROOT to your UE_5.9 installation.")

    # The wardrobe export for the reference film never loads a game or save.
    if command == "--departure-parts":
        compile_game(None)
        host.become([host.EDITOR, PROJECT, "-game", "-QuestDepartureParts", "-nullrhi", "-unattended", "-nosplash",
                     "-nosound", "-nop4"], env)
        return
    if not (REPO / "QuestCore/src/lib.rs").is_file():
        raise Stop(1, "QuestCore is missing. From the quest-unreal repository root, run "
                      "git submodule update --init QuestCore.")
    # QuestSession loads this precise path even if Cargo has a global target-dir.
    # The playtest tools are compiled only for --debug, into a folder that nothing
    # else reads. An ordinary game and a release never contain them.
    start = time.monotonic()
    target = ROOT / "Bridge/target"
    # Keep relative tool and cache paths anchored to the project, as for the other
    # build scripts. Restore the terminal folder before starting the game.
    launch = Path.cwd()
    try:
        os.chdir(ROOT)
        rules = (["--features", "playtest", "--target-dir", str(target / "playtest")] if command == "--debug"
                 else ["--target-dir", str(target)])
        if prepared and command == "--debug" and any(option.startswith("-QuestDrive=") for option in options):
            # Smoke already prepared this editor and its assets. The debug
            # bridge has its own features and target directory.
            compile_game(rules, editor_ready=True)
        elif command is None and host.MAC and build_status.current():
            print("Using the current local build.", flush=True)
        else:
            # Only the read-only tool lookup can start before the module is ready.
            import build_art
            before = build_status.begin(ROOT) if command in (None, "--build") else None
            with ThreadPoolExecutor(1) as pool:
                detected = pool.submit(build_art.tools)
                if not (prepared and command == "--check"):
                    compile_game(rules)
                compiled = time.monotonic()
            build_art.run(detected=detected)
            import gameplay_audio
            gameplay_audio.ensure()
            if before is not None:
                build_status.remember(ROOT, before)
    finally:
        os.chdir(launch)
    if command == "--build":
        end = time.monotonic()
        print(f"Build complete in {end - start:.1f}s · Rust and QuestEditor {compiled - start:.1f}s "
              f"in parallel · art {end - compiled:.1f}s")
        return

    run = ["-game", "-QuestRelease", "-nosplash", "-nop4"]
    # An ordinary game opens the window that its player last kept, and so does
    # a test with a settings file of its own.
    if command and not any(option.startswith("-GameUserSettingsINI=") for option in options):
        run += WINDOW
    # Use the game's whole preset, including the ray tracing scene switch.
    # A review without a request stays Native. An ordinary game keeps its settings.
    if command == "--check" and not quality:
        quality = "--smooth"
    if quality:
        run.append(f"-QuestQuality={quality[2:].capitalize()}")
    for name in ("QUEST_UNREAL_SAVE", "QUEST_UNREAL_ROSTER", "QUEST_PERSONAL_SAVE", "QUEST_DEBUG"):
        env.pop(name, None)
    env.update(QUEST_DIR=str(ROOT / "Saved/QuestProfiles"), QUEST_BRIDGE_RELEASE="1")

    if command == "--check":
        run += ["-QuestCheck", *QUIET, "-stdout", "-FullStdOutLogOutput"]
        print("Starting Quest smoke session", flush=True)
        check(run + options, env)
        return
    if command == "--debug":
        # Heroes made for testing live apart from the personal ones, and the
        # library refuses to open the tools on any others.
        home = ROOT / "Saved/Playtests" / account
        env.update(QUEST_DIR=str(home / "Saved/QuestProfiles"), QUEST_UNREAL_SAVE="1", QUEST_UNREAL_ROSTER="1",
                   QUEST_DEBUG="1")
        # A test has no business with the terminal's heroes unless it asks for them.
        if "QUEST_IMPORT_REVIEW" not in env:
            env["QUEST_CLI_DIR"] = str(home / "Terminal")
        Path(env["QUEST_DIR"]).mkdir(parents=True, exist_ok=True)
        print("Starting Quest playtest session", flush=True)
    elif command == "--journey":
        script("record.py", "--journey", env=env)
        run += [f"-QuestTake={scene}", "-QuestMotion", "-QuestReview", *QUIET]
    elif command in ("--screenshots", "--motion"):
        script("record.py", env=env)
        run += ["-QuestTake=Motion", "-QuestMotion"] if command == "--motion" else ["-QuestTake=Act"]
        run += ["-QuestReview", *QUIET]
    else:
        env.update(QUEST_UNREAL_SAVE="1", QUEST_UNREAL_ROSTER="1", QUEST_PERSONAL_SAVE="1")
    host.become([host.EDITOR, PROJECT, *run, *options], env)


def check(options, env):
    """The Mac editor exits with 0 even when the session fails, so read its log."""
    log = ROOT / "Saved/Checks/play.log"
    log.parent.mkdir(parents=True, exist_ok=True)
    shots = ROOT / "Saved/Screenshots" / host.EDITOR_FOLDER
    shots.mkdir(parents=True, exist_ok=True)
    # Never let an earlier run supply either image. Keep failed runs for diagnosis.
    capture = Path(tempfile.mkdtemp(prefix="smoke-", dir=shots))
    print(f"Checking captures in {capture}", flush=True)
    env = dict(env, QUEST_SMOKE_DIR=capture.as_posix())
    command = [str(host.EDITOR), str(PROJECT), *options, f"-ModelContextProtocolPort={host.free_port()}"]
    with log.open("wb") as kept:
        editor = subprocess.Popen(command, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        # The editor's trace server holds this pipe until the editor is gone. A Mac
        # still lists a process that nobody waited for, so wait from the start.
        threading.Thread(target=editor.wait, daemon=True).start()
        try:
            for line in editor.stdout:
                kept.write(line)
                sys.stdout.buffer.write(line)
                sys.stdout.buffer.flush()
        except KeyboardInterrupt:
            editor.wait()  # Ctrl-C reached it too. Let it finish closing.
            raise
    status = editor.wait()
    script("editor_log.py", str(log), "Quest live session reached")
    if status:
        raise Stop(status, f"Unreal exited with {status}. Read {log}")
    images = [capture / f"Live-{kind}.png" for kind in ("Field", "Panel")]
    for image in images:
        if not image.is_file() or not image.stat().st_size:
            raise Stop(1, f"Missing smoke capture {image}")
    for image in images:
        image.replace(shots / image.name)
    capture.rmdir()


def main():
    try:
        play(sys.argv[1:])
    except Stop as stop:
        if str(stop):
            print(stop, file=sys.stderr, flush=True)
        return stop.status
    except KeyboardInterrupt:
        return 130
    return 0


if __name__ == "__main__":
    sys.exit(main())
