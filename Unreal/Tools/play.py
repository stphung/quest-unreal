"""Build and open Quest from source, with the installed Unreal editor.

play.sh and play.cmd both start this, so a Mac and a Windows PC run the same
steps. Start it through them.
"""
from __future__ import annotations

import os
from pathlib import Path
import re
import subprocess
import sys
import threading
import time

from bridge import cargo_environment
import host

TOOLS = Path(__file__).resolve().parent
ROOT = TOOLS.parent
REPO = ROOT.parent
PROJECT = ROOT / "Quest.uproject"
COMMANDS = ("--build", "--check", "--debug", "--journey", "--screenshots", "--motion", "--departure",
            "--departure-parts")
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


def compile_game(rules):
    """Compile the rules and the game at once. The game loads the rules, but does not link them."""
    env = cargo_environment()
    cargo = subprocess.Popen(["cargo", "build", "--release", "--locked", "--manifest-path",
                              str(ROOT / "Bridge/Cargo.toml"), *rules], cwd=ROOT, env=env) if rules else None
    game = subprocess.run(host.compile_editor(PROJECT), cwd=ROOT, env=env).returncode
    # Wait for both, so that neither is still writing files when this ends.
    status = (cargo.wait() if cargo else 0) or game
    if status:
        raise Stop(status)


def kept_settings():
    """Whether the player chose settings in the menu, which an ordinary game keeps."""
    file = ROOT / "Saved/Config" / host.EDITOR_FOLDER / "GameUserSettings.ini"
    # Unreal picks the encoding by what the file holds.
    return file.is_file() and b"[Quest.Preferences]" in file.read_bytes().replace(b"\0", b"")


def play(options):
    env = dict(os.environ)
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
                          "--motion --journey [SCENE] --departure --departure-parts")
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

    # The standalone screening and wardrobe export never load a game or save.
    if command == "--departure":
        film = "Quest-Departure-07.mp4"
        if not ((REPO / "Cinematics/Departure-07" / film).is_file() or (ROOT / "Content/Movies" / film).is_file()
                or any(option.startswith("-QuestDepartureFile=") for option in options)):
            raise Stop(1, "Film missing. Run bash Cinematics/Departure-07/render.sh from the repository root first.")
    if command in ("--departure", "--departure-parts"):
        compile_game(None)
        host.become([host.EDITOR, PROJECT, "-game", *(
            ("-QuestDeparture", "-nosplash", "-nop4", *WINDOW, *options) if command == "--departure" else
            ("-QuestDepartureParts", "-nullrhi", "-unattended", "-nosplash", "-nosound", "-nop4"))], env)
        return
    if not (REPO / "QuestCore/src/lib.rs").is_file():
        raise Stop(1, "QuestCore is missing. From the quest-unreal repository root, run "
                      "git submodule update --init QuestCore.")
    # QuestSession loads this precise path even if Cargo has a global target-dir.
    # The playtest tools are compiled only for --debug, into a folder that nothing
    # else reads. An ordinary game and a release never contain them.
    start = time.monotonic()
    target = ROOT / "Bridge/target"
    compile_game(["--features", "playtest", "--target-dir", str(target / "playtest")] if command == "--debug"
                 else ["--target-dir", str(target)])
    compiled = time.monotonic()
    script("build_art.py")
    if command == "--build":
        end = time.monotonic()
        print(f"Build complete in {end - start:.1f}s · Rust and QuestEditor {compiled - start:.1f}s "
              f"in parallel · art {end - compiled:.1f}s")
        return

    playing = command in (None, "--debug")
    run = ["-game", "-QuestRelease", "-nosplash", "-nop4"]
    # An ordinary game keeps the settings that the player chose in its menu.
    if not playing or not kept_settings():
        run += WINDOW
    if playing or quality == "--native":
        # An explicit choice holds for this launch only.
        run += [f"-QuestQuality={quality[2:].capitalize()}"] if quality else []
    elif quality == "--smooth" or command == "--check":
        # Keep full detail for stills and recorded motion unless explicitly overridden.
        run.append("-ExecCmds=" + (ROOT / "Config/Smooth.txt").read_text(encoding="utf-8").strip())
    for name in ("QUEST_UNREAL_SAVE", "QUEST_UNREAL_ROSTER", "QUEST_PERSONAL_SAVE", "QUEST_ACT2", "QUEST_DEBUG"):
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
