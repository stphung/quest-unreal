#!/usr/bin/env python3
"""Run the project's checks. Agents, git hooks and GitHub all use this one list.

  verify.py fast            seconds, no compile
  verify.py core            fast, then the Rust bridge and an isolated session (default)
  verify.py engine          the C++ build, the release library and the Unreal smoke test
  verify.py receipt [REV]   which engine checks passed for these exact inputs
  verify.py doctor          missing tools, each with its fix
  verify.py setup           load the pinned rules and turn on the git hooks

A skipped check is never a pass. --strict turns it into a failure.
"""
from __future__ import annotations

import argparse
from concurrent.futures import ThreadPoolExecutor, wait
from contextlib import contextmanager, nullcontext
from dataclasses import asdict, dataclass, replace
from functools import lru_cache
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import shutil
import signal
import subprocess
import sys
from tempfile import TemporaryDirectory, mkdtemp
import threading
import time
from typing import Callable, Optional

import art_cache
import build_figures
import check_syntax
import frame_check
from editor_log import has_presentation_error
import host

REPO = Path(__file__).resolve().parents[2]
LOGS = REPO / "Unreal/Saved/Checks"
BUILD, BLENDER = host.BUILD, host.BLENDER
# Everything Git tracks that the editor compiles or loads as rules, plus the shared motion sources.
ENGINE_INPUTS = ("Unreal/Source", "Unreal/Plugins", "Unreal/Config", "Unreal/Quest.uproject", "Unreal/Bridge", "QuestCore",
                 "Unreal/Tools/sculpt_heads.py", "Unreal/Tools/measure_mannequins.py", "Unreal/Tools/import_heads.py",
                 "Unreal/Motion", "Unreal/Tools/bake_motion.py", "Unreal/Tools/build_motion.py")
# What must pass here before a push that changes any of those. make smoke runs both.
SMOKE = ("compile", "smoke")
PASS, FAIL, SKIP = "PASS", "FAIL", "SKIP"
REPLAY_SETUP = 1200
# The editor can load a fresh world between numeric takes. Keep the
# individual launches on hosts where we haven't compared their traces.
REHEARSE = ("--batch",) if host.MAC else ()


@dataclass(frozen=True)
class Check:
    name: str
    tier: str
    command: tuple
    proves: str
    fix: str
    needs: tuple = ()      # Keys of TOOLS. A missing one skips the check.
    after: tuple = ()      # Checks whose output this one reads.
    expect: str = ""       # A pattern the output must contain. Shown as the result.
    editor: bool = False   # The output is an editor log. Any presentation error fails it.
    heavy: bool = False    # It needs the computer alone, unless can_start says otherwise.
    timeout: int = 900
    preparation_limit: int = 0
    saves: bool = False    # It writes so many saves that its home belongs in memory.
    partner: str = ""      # Another game, the full viewport schedule or asset validation.
    start_after: tuple = ()  # For scheduling only. A failed test here does not block us.
    prepare_during_smoke: bool = False  # Reserve CPU time for the editor while learning frames.
    automation: tuple = ()  # Exact controller paths for this invocation.
    shared_zen: bool = False  # The verifier is a confirmed sponsor of Unreal's local cache.


def tool(script, *args):
    return (sys.executable, "-B", "Unreal/Tools/" + script, *args)


BRIDGE_TARGET = "Unreal/Bridge/target"


def cargo(verb, *args):
    # check_session.py and Unreal load the library from this exact folder,
    # even if Cargo has a global target directory.
    return ("cargo", verb, "--locked", "--manifest-path", "Unreal/Bridge/Cargo.toml",
            "--target-dir", BRIDGE_TARGET, *args)


def session(profile):
    # The prerequisite just built this library. A second Cargo call would wait
    # behind unrelated clippy and test builds holding the target directory lock.
    return tool("check_session.py", "--library", str(REPO / BRIDGE_TARGET / profile / host.LIBRARY))


EDITOR_TESTS = (("Environment", "Fabrics"), ("Environment", "SharedSteel"), ("Environment", "Survey"), ("Environment", "Soulforge"),
                ("Environment", "StoneRelief"), ("Environment", "FlurryStream"), ("Environment", "ReachStream"),
                ("Environment", "LoomSurfaces"), ("Environment", "DungeonSurfaces"), ("Environment", "TombSurfaces"),
                ("Environment", "ChallengeSurfaces"), ("Environment", "HavenSurfaces"), ("Environment", "WinterSurfaces"),
                ("Environment", "SkySurfaces"), ("Environment", "ReefSurfaces"),
                ("Environment", "FurnaceSurfaces"), ("Environment", "PrismSurfaces"), ("Environment", "FractureSurfaces"),
                ("Environment", "Woodland"), ("Environment", "GroveSurfaces"), ("Environment", "FishingPier"),
                ("Environment", "Lakeside"), ("Environment", "GaleSurfaces"), ("Environment", "WindHistory"),
                ("Environment", "FishingWater"), ("Environment", "FishingScenery"),
                ("Scenes", "Sequencer"), ("Scenes", "Preview"), ("Scenes", "Owners"),
                ("Scenes", "Road"), ("Scenes", "Deep"), ("HUD", "MainQuest"),
                ("Audio", "FieldEvents"), ("Audio", "Interface"), ("Audio", "Score"), ("Audio", "Mix"),
                ("Audio", "SliderCue"), ("Graphics", "Recommendation"), ("Graphics", "Sample"),
                ("Graphics", "Output"), ("Assets", "Streaming"), ("Motion", "Clearance"))

EDITOR_PATHS = tuple(f"Quest.{group}.{name}" for group, name in EDITOR_TESTS)


def automation_command(paths):
    # Keep discovery local and queue shutdown after the controller writes its report.
    # -TestExit forces exit 1 on Unix. SoftQuit also runs normal Linux teardown.
    quit_command = "SoftQuit" if host.LINUX else "Quit"
    return (str(host.EDITOR), str(REPO / "Unreal/Quest.uproject"), "-unattended", "-nullrhi", "-nosplash",
            "-nosound", "-nop4", "-nopause", "-stdout", "-FullStdOutLogOutput", "-NoAutoSave",
            f"-ModelContextProtocolPort={host.free_port()}",
            # Never restore a focused preferences search box without a native window.
            f"-EditorLayoutIni={LOGS / 'QuestFabricLayout.ini'}", "-NoLoadStartupPackages",
            "-ExecCmds=Automation Now;RunTests " + "+".join(paths) + ";" + quit_command)


def automation_errors(paths, text, report):
    """The controller can collapse repeated executions into a single report row."""
    expected = set(paths)
    if len(expected) != len(paths) or not paths:
        return ["empty or duplicate automation selection"]
    events = {path: [] for path in paths}
    for match in re.finditer(r"LogAutomationController: Display: Test (Started|Completed)\. "
                             r"(?:Result=\{([^}]+)\} )?Name=\{([^}]+)\} Path=\{([^}]+)\}", text):
        action, state, name, path = match.groups()
        if path not in expected or name != path.split(".")[-1]:
            return [f"unexpected automation event {name} at {path}"]
        events[path].append((action, state))
    errors = [f"{path} events {seen}" for path, seen in events.items()
              if seen != [("Started", None), ("Completed", "Success")]]
    try:
        data = json.loads(report.read_text(encoding="utf-8-sig"))
        rows = data["tests"]
        if (sorted(row["fullTestPath"] for row in rows) != sorted(paths)
                or data["succeeded"] + data["succeededWithWarnings"] != len(paths)
                or any(data[key] != 0 for key in ("failed", "notRun", "inProcess"))):
            errors.append(f"wrong automation selection or totals in {report}")
        for row in rows:
            if (row["state"] != "Success" or row["errors"] != 0
                    or row["testDisplayName"] != row["fullTestPath"].split(".")[-1]):
                errors.append(f"{row['fullTestPath']} did not pass in {report}")
    except (OSError, ValueError, KeyError, TypeError, AttributeError) as error:
        errors.append(f"invalid automation report {report}: {error}")
    return errors


# The only list of checks. To add one, add an entry here.
CHECKS = (
    Check("python", "fast", tool("check_syntax.py", "python"),
          "Every tracked Python file works on 3.9, the version macOS supplies.",
          "Use syntax and keywords that Python 3.9 accepts.", expect=r"\d+ files parse"),
    Check("shell", "fast", tool("check_syntax.py", "shell"),
          "Every launcher, film script and git hook parses.",
          "Correct the line that bash reports.", expect=r"\d+ files parse"),
    Check("javascript", "fast", tool("check_syntax.py", "javascript"),
          "The progress report's scripts parse.",
          "Correct the line that the JavaScript parser reports.",
          needs=("javascript",), expect=r"\d+ files parse"),
    Check("project", "fast", tool("check_project.py"),
          "Equipment, models, film inputs and the report agree with Quest at its pin.",
          "Follow the message. After deleting or moving files, stage the change first.",
          needs=("questcore",)),
    Check("contract", "fast", tool("contract.py", "check"),
          "Every frame field and word that C++ reads is one that the Rust bridge sends.",
          "Correct the C++ named above. If the frame was meant to change, run "
          "python3 -B Unreal/Tools/contract.py accept.",
          needs=("questcore",), expect=r"\d+ C\+\+ reads match the \d+ fields"),
    Check("upstream", "fast", tool("upstream.py", "check"),
          "The Quest code that the bridge compiles or copies is the code that was reviewed.",
          "Follow the message. To move the pin, start with python3 -B Unreal/Tools/upstream.py trial.",
          needs=("questcore",), expect=r"matches the pinned Quest revision"),
    Check("tools", "fast",
          tool("run_tests.py"),
          "Art cache recovery, film builds and this checker behave as their tests describe.",
          "Run the failing test alone with python3 -B -m unittest from Unreal/Tools.",
          needs=("compiler", "links"), expect=r"Ran [1-9]\d* tests"),
    Check("cloth", "fast", tool("check_cloth.py"),
          "A cloak sways with the grass, streams, settles, recovers from a jump and stays off its wearer.",
          "Run python3 -B Unreal/Tools/check_cloth.py and read the scene and the number that failed.",
          needs=("compiler",), expect=r"recovers in \d+ scenes"),
    Check("hands", "fast", tool("check_hands.py"),
          "Fingers never enter each other, the palm or what they hold, and the skin stays whole in every pose.",
          "Run python3 -B Unreal/Tools/check_hands.py and read the hand, the pose and the number that failed.",
          needs=("compiler",), expect=r"hold on in \d+ poses"),
    Check("gait", "fast", tool("check_gait.py"),
          "Heroes of any build keep planted boots still and walk with a person's steps, on hills and stairs too.",
          "Run python3 -B Unreal/Tools/check_gait.py and read the walk and the number that failed.",
          needs=("compiler",), expect=r"hips stay over them in \d+ walks"),
    Check("anatomy", "fast", tool("check_anatomy.py"),
          "Elbows, shoulders and strapped plates turn smoothly through everything that an arm can reach.",
          "Run python3 -B Unreal/Tools/check_anatomy.py --poses and read the reach that failed.",
          needs=("compiler",), expect=r"stays strapped in [1-9]\d* reaches"),
    Check("blows", "fast", tool("check_blows.py"),
          "Both hands get where every blow needs them, at low and high targets, without a jerk of the body.",
          "Run python3 -B Unreal/Tools/check_blows.py --table and read the blow that failed.",
          needs=("compiler",), expect=r"they strike in [1-9]\d* blows"),
    Check("film", "core", tool("check_film.py"),
          "The reference film of the departure compiles, down to the shaders on this computer's graphics card.",
          "Run python3 -B Unreal/Tools/check_film.py and read the first error.",
          needs=("compiler",), expect=r"The film's scene.* compiles?\b"),
    Check("tests", "core", cargo("test"),
          "Progression, combat, fishing, challenges, menus and saves follow Quest's rules.",
          "Run cargo test --locked --manifest-path Unreal/Bridge/Cargo.toml NAME for one test.",
          needs=("rust", "questcore", "links"), expect=r"[1-9]\d* passed", heavy=True, saves=True),
    Check("format", "core", ("cargo", "fmt", "--check", "--manifest-path", "Unreal/Bridge/Cargo.toml"),
          "The bridge matches rustfmt.", "Run make fmt.", needs=("rust", "rustfmt")),
    Check("clippy", "core", cargo("clippy", "--all-targets", "--", "-D", "warnings"),
          "The bridge and its tests have no clippy warnings.",
          "Fix the warning, or allow that one lint on that one item with a reason.",
          needs=("rust", "clippy", "questcore")),
    # The tests compile the tools as well, but not the way ./Unreal/play.sh --debug does.
    Check("playtest-tools", "core", cargo("clippy", "--features", "playtest", "--", "-D", "warnings"),
          "The library for playtesting has no clippy warnings.",
          "Fix the warning in Unreal/Bridge/src/debug.", needs=("rust", "clippy", "questcore")),
    Check("playtest-guard", "core", tool("check_playtest.py"),
          "The playtest tools work on test heroes, stay off personal ones and cannot pass as a release.",
          "Run python3 -B Unreal/Tools/check_playtest.py and read the failed assertion.",
          needs=("rust", "questcore"), expect=r"refused in a release"),
    Check("library", "core", cargo("build"),
          "The debug library builds.", "Fix the first compiler error.", needs=("rust", "questcore")),
    Check("session", "core", session("debug"),
          "The built library saves, resumes and imports a roster through its C interface.",
          "Run python3 -B Unreal/Tools/check_session.py and read the failed assertion.",
          after=("library",), expect=r"return to local heroes passed"),
    # Learn the frames beside independent work. Replay waits for the complete take.
    Check("replay-frames", "engine", tool("contract.py", "prepare-replay"),
          "The bridge tests produce fresh frames and every extra case for this replay.",
          "Read the failed bridge test or missing frame in replay-frames.log.",
          needs=("rust", "questcore", "links"), expect=r"Prepared [1-9]\d* replay shots",
          heavy=True, timeout=REPLAY_SETUP),
    Check("release", "engine", cargo("build", "--release"),
          "The library players load builds.", "Fix the first compiler error.",
          needs=("rust", "questcore"), heavy=True),
    Check("session-release", "engine", session("release"),
          "The release library passes the same session. Arithmetic overflow differs from debug.",
          "Run python3 -B Unreal/Tools/check_session.py --release and read the failed assertion.",
          after=("release",), expect=r"return to local heroes passed"),
    Check("ascent", "engine", tool("ascent.py", "--build"),
          "The full Act I playtest still builds in its private copy of the bridge.",
          "Fix the first compiler error, or the way Unreal/Tools/ascent.py redirects the clock.",
          needs=("rust", "questcore"), expect=r"builds with a private clock", heavy=True),
    Check("deep-library", "engine", tool("deep_library.py"),
          "The Deep playtest still builds in its private copy of the bridge.",
          "Fix the first compiler error, or CHANGES in Unreal/Tools/deep_library.py.",
          needs=("rust", "questcore"), expect=r"builds with a clock that can be skipped", heavy=True),
    # The same call as play.py. It needs no generated art.
    Check("compile", "engine",
          tuple(host.compile_editor(REPO / "Unreal/Quest.uproject")),
          "The C++ compiles and links as QuestEditor.",
          "Fix the first compiler error. Close the editor if the library is in use.",
          needs=("unreal", "questcore"), heavy=True, timeout=5400),
    # The Mac editor exits with 0 even when the session fails. Only its own
    # completion line, in the output of this run, counts.
    Check("smoke", "engine", tool("play.py", "--check"),
          "The editor plays a disposable hero offscreen without a presentation error.",
          f"Read the reported log lines, then the screenshots in Unreal/Saved/Screenshots/{host.EDITOR_FOLDER}.",
          needs=("unreal", "blender", "art"), after=("compile", "release"),
          expect=r"(?m)Quest live session reached \S[^\r\n]* at level [1-9]\d*$",
          editor=True, heavy=True, timeout=1800, preparation_limit=5400),
    # Unreal can exit cleanly without running a rule. Only the script's own count of results passes.
    Check("assets", "engine", tool("check_assets.py"),
          "Every generated asset passes Unreal's data validation, and each of Quest's rules checked its share.",
          "Repair the asset it names, or read Unreal/Saved/AssetReport.log. BUILD.md explains the rules.",
          needs=("unreal", "blender", "art"), after=("compile", "smoke"),
          expect=r"Unreal validated [1-9]\d* assets", heavy=True),
    Check("hero-motion", "engine", tool("check_hero_motion.py", *REHEARSE),
          "Both heroes hold the greatsword and meet a moving target with the attack montage.",
          "Check the MotionCut and MotionThrust logs in Saved/ArtReview.",
          needs=("rust", "unreal", "art"), after=("smoke", "release"),
          expect=r"Verified both hero graphs and moving targets", editor=True, heavy=True, timeout=900),
    Check("replay", "engine", tool("contract.py", "draw-replay"),
          "Unreal draws a real frame of every shape and state that the bridge tests render.",
          "Read the log it names. A LogJson warning names a field that C++ expected.",
          needs=("unreal", "art"), after=("compile", "release", "replay-frames"),
          expect=r"Unreal drew [1-9]\d* frames", heavy=True, timeout=REPLAY_SETUP),
    Check("departures", "engine", tool("check_travel.py", "--departures", *REHEARSE),
          "Boss losses turn away from the survivor. Only a kill shows victory.",
          "Run python3 -B Unreal/Tools/check_travel.py --departures and inspect the route traces.",
          needs=("rust", "unreal", "questcore", "art"), after=("compile", "smoke"),
          expect=r"DungeonDeath +[1-9]\d* frames", heavy=True),
    Check("fabric-pattern", "engine", automation_command(EDITOR_PATHS),
          "Cloth, wraps, borders and cape panels keep the correct material and rest pattern on the runtime mesh. "
          "The survey reads the finishes back. Soulforge, Loom, dungeons, tombs and Haven keep metal, masonry and textiles distinct. "
          "Deep relief stays on its wall when switching halls. Flurries preserve later scenery draws. "
          "Each scene plays from its sequence and has its set in the editor. "
          "Gameplay requests release obsolete assets and keep audio out of story scenes. "
          "Swept surface checks catch brief crossings and a damaged skin weight on each head.",
          "Read the test that failed in fabric-pattern.log.",
          needs=("unreal", "art"), after=("compile",),
          automation=EDITOR_PATHS, expect=r"\*{4} TEST COMPLETE\. EXIT CODE: 0 \*{4}",
          editor=True, heavy=True),
    Check("deep-normals", "engine", tool("check_deep_normals.py"),
          "Deep stone corners retain their normals and material channels, and workers release temporary meshes.",
          "Run python3 -B Unreal/Tools/check_deep_normals.py and inspect the failing export.",
          needs=("blender",), expect=r"Verified Deep bake cleanup and export names", heavy=True),
    Check("fabrics", "engine", tool("check_fabrics.py"),
          "A recruit's apron and a camp panel share canvas and keep their own dyes through FBX export.",
          "Run python3 -B Unreal/Tools/check_fabrics.py and inspect the missing finish or mesh channel.",
          needs=("blender",), expect=r"Verified shared canvas, dye zones and missing finish errors", heavy=True),
    Check("surface", "engine", tool("check_surface.py"),
          "Aspen's fitting skin is continuous and its landmarks follow the rig.",
          "Check the failing section of company/physique/surface.py against the dressed hero.",
          needs=("blender",), expect=r"skin is closed over [1-9]\d* triangles", heavy=True, timeout=900),
    Check("rowan-surface", "engine", tool("check_surface.py", "--rowan"),
          "Rowan's fitting skin is continuous and the dressed forearms turn about the wrist axes.",
          "Check the rig and roll weights in company/physique/rowan_form.py against ArmHarness.cpp.",
          needs=("blender",), expect=r"Rowan's skin is closed over [1-9]\d* triangles", heavy=True, timeout=900),
    Check("arms", "engine", tool("check_arms.py", *REHEARSE),
          "The drawn armor stays on the arms of both heroes through their whole range, in every wardrobe.",
          "Read the measure and the second it names. Inspect that pose with check_arms.py --still FRAME at 30 fps.",
          needs=("rust", "unreal", "questcore", "art"), after=("compile", "release", "smoke"),
          expect=r"stayed on both arms in [1-9]\d* fittings", heavy=True, timeout=1800),
    Check("controller", "engine", tool("check_controller.py"),
          "Viewport controller events can name a hero, play every board and navigate Act I.",
          "Run python3 -B Unreal/Tools/check_controller.py and inspect the playtest log it names.",
          needs=("rust", "unreal", "questcore", "blender", "art"), after=("compile", "smoke", "replay"),
          expect=r"Controller replay passed on 14 boards", heavy=True, timeout=1800),
    Check("scenes", "engine", tool("check_scenes.py"),
          "Any second of a cinematic can be held. A player can pause one and still gets it after the game was closed.",
          "Run python3 -B Unreal/Tools/check_scenes.py and read the end of the game.log it names.",
          needs=("rust", "unreal", "questcore", "blender", "art"), after=("compile", "smoke", "replay"),
          expect=r"came back after the game was closed", heavy=True, timeout=1800),
    Check("roster", "engine", tool("check_roster.py"),
          "Changing heroes clears the field, keeps the selected preview under links and restores the right dungeon.",
          "Run python3 -B Unreal/Tools/check_roster.py and inspect the Roster screenshots.",
          needs=("rust", "unreal", "questcore", "blender", "art"), after=("compile", "smoke"),
          expect=r"Roster, overlays and both dungeon titles passed", heavy=True, timeout=1800),
    Check("quit", "engine", tool("check_quit.py"),
          "Awards leave the menu in place and Quit waits for confirmation and a successful save.",
          "Run python3 -B Unreal/Tools/check_quit.py with the editor closed.",
          needs=("rust", "unreal", "questcore", "blender", "art"), after=("compile", "smoke"),
          expect=r"Quit kept the menu stable, cancelled, saved and reopened the hero", heavy=True, timeout=1800),
    Check("window", "engine", tool("check_window.py"),
          "Only a window that the player kept survives a timeout, a crash, an exit or a restart.",
          "Run python3 -B Unreal/Tools/check_window.py with the editor closed and read the state it prints.",
          needs=("rust", "unreal", "questcore", "blender", "art"), after=("compile", "smoke"),
          expect=r"Only accepted windows survived cancel, timeout, crash, exit, F11 and restart", heavy=True, timeout=1800),
)


@dataclass(frozen=True)
class Result:
    name: str
    status: str
    detail: str
    seconds: float = 0
    tail: tuple = ()


def clean_environment():
    """Drop what a hook or a play session leaves behind. GIT_DIR would redirect every git call.

    The python3 that macOS supplies adds the last three. Cargo then rebuilds every C dependency
    here, and again at the next play.sh.
    """
    return {k: v for k, v in os.environ.items() if not k.startswith(("QUEST_", "GIT_"))
            and k not in ("SDKROOT", "CPATH", "LIBRARY_PATH")}


def child_environment(home, zen=None):
    """No check may reach a personal save, by an override or by the default of ~/.quest."""
    env = clean_environment()
    for name, folder in (("CARGO_HOME", ".cargo"), ("RUSTUP_HOME", ".rustup")):
        env[name] = env.get(name) or str(Path.home() / folder)
    env.update(**host.home(home), QUEST_DIR=str(home / "Quest"), QUEST_CLI_DIR=str(home / "Terminal"),
               **host.apart(zen), CARGO_TERM_COLOR="never")
    return env


def git(*args, **env):
    return subprocess.run(["git", *args], cwd=REPO, env={**clean_environment(), **env}, check=True,
                          text=True, stdout=subprocess.PIPE).stdout.strip()


# Tools

def answer(*command):
    """The first line a tool prints about itself, or None if it is missing or broken."""
    try:
        result = subprocess.run(command, cwd=REPO, env=clean_environment(), text=True,
                                stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    except OSError:
        return None
    return result.stdout.partition("\n")[0] if result.returncode == 0 else None


def file(path):
    return str(path) if path.is_file() else None


def links():
    """Windows lets only an administrator make symlinks, unless this is on. The tests aim them at saves."""
    with TemporaryDirectory() as folder:
        try:
            (Path(folder) / "link").symlink_to(folder, target_is_directory=True)
        except OSError:
            return None
    return "allowed"


def rust():
    pin = re.search(r'channel = "(.+)"', (REPO / "rust-toolchain.toml").read_text()).group(1)
    version = answer("rustc", "--version")
    return version if version and version.split()[1] == pin else None


def hooks():
    enabled = answer("git", "config", "core.hooksPath") == ".githooks"
    ready = all(os.access(REPO / ".githooks" / name, os.X_OK) for name in ("pre-commit", "pre-push"))
    return ".githooks" if enabled and ready else None


def pinned():
    if not (REPO / "QuestCore/.git").exists():
        return None
    head, pin = git("-C", "QuestCore", "rev-parse", "HEAD"), git("rev-parse", ":QuestCore")
    return head if head == pin else None


# What to look for, and what to do when it isn't there. Rust tools answer for
# themselves because rustup leaves a launcher behind for every missing one.
TOOLS: dict[str, tuple[Callable[[], Optional[str]], str]] = {
    "git": (lambda: answer("git", "--version"),
            host.install("Run xcode-select --install.", host.winget("Git.Git"), "Install Git.")),
    "python": (lambda: sys.version.split()[0] if sys.version_info >= check_syntax.OLDEST else None,
               "Install Python 3.9 or newer."),
    "python3": (lambda: answer("python3", "--version"), "Run python -B Unreal/Tools/verify.py setup."),
    "compiler": (lambda: answer(host.COMPILER, "--version"),
                 host.install("Run xcode-select --install.", "Install Visual Studio 2022 as Unreal/BUILD.md describes.",
                              "Install Clang with clang++.")),
    "javascript": (lambda: (check_syntax.javascript() or [None])[0],
                   host.install("Use macOS, or install Node.js.", host.winget("OpenJS.NodeJS.LTS"), "Install Node.js.")),
    "questcore": (lambda: file(REPO / "QuestCore/src/lib.rs"), "Run make setup."),
    "links": (links, "Turn on Developer Mode in Windows Settings, under System."),
    "rust": (rust, "Install rustup from https://rustup.rs, then run rustup toolchain install in this "
                   "folder. It reads rust-toolchain.toml."),
    "rustfmt": (lambda: answer("cargo", "fmt", "--version"), "Run rustup component add rustfmt in this folder."),
    "clippy": (lambda: answer("cargo", "clippy", "--version"), "Run rustup component add clippy in this folder."),
    "unreal": (lambda: file(BUILD), "Install Unreal Engine 5.9, or set UE_ROOT to the folder containing Engine."),
    "blender": (lambda: file(BLENDER), "Install Blender 5.3.1, or set BLENDER to its executable."),
    "ffmpeg": (lambda: answer("ffmpeg", "-version") and answer("ffprobe", "-version"), host.FFMPEG),
    "art": (lambda: file(REPO / "Unreal/Saved/SourceBuild/manifest.json"),
            "Run ./Unreal/play.sh --build to generate the art."),
}


@lru_cache(maxsize=None)
def find(name):
    return TOOLS[name][0]()


def doctor():
    core = {"git", "python", "python3"}.union(*(c.needs for c in CHECKS if c.tier != "engine"))
    engine = set().union(*(c.needs for c in CHECKS if c.tier == "engine")) - core
    gaps = 0
    rows = [(name, find(name), TOOLS[name][1]) for name in TOOLS if name in core]
    rows.append(("pin", pinned(), "Inspect QuestCore, then run git submodule update --init QuestCore. "
                                  "If you meant to move the pin, stage QuestCore."))
    rows.append(("hooks", hooks(), "Run make setup."))
    rows.append(("endings", not stale_endings() and "the same bytes as Git", "Run make setup."))
    for name, found, fix in rows:
        gaps += not found
        print(f"ok       {name:<11} {found}" if found else f"MISSING  {name:<11} {fix}")
    print("\nNeeded only for the engine checks")
    for name in TOOLS:
        if name in engine:
            print(f"ok       {name:<11} {find(name)}" if find(name) else f"MISSING  {name:<11} {TOOLS[name][1]}")
    print("\nNeeded only for the reference film of the departure and for recordings")
    print(f"ok       {'ffmpeg':<11} {find('ffmpeg')}" if find("ffmpeg") else f"MISSING  {'ffmpeg':<11} {TOOLS['ffmpeg'][1]}")
    print(f"\n{gaps} missing for the core checks" if gaps else "\nReady for the core checks")
    return 1 if gaps else 0


def stale_endings():
    """Files that a Windows checkout gave its own line endings, by repository. Git still calls them unchanged."""
    found = {}
    for folder in (REPO, REPO / "QuestCore"):
        for line in git("-C", str(folder), "ls-files", "--eol", "-z").split("\0"):
            facts, _, name = line.partition("\t")
            if facts.split()[:2] == ["i/lf", "w/crlf"] and "eol=crlf" not in facts:
                found.setdefault(folder, []).append(name)
    return found


def keep_line_endings():
    """The checks compare exact bytes, and Git for Windows rewrites line endings unless told not to.

    Git leaves a file alone when only its settings change, so an older checkout keeps the old endings.
    """
    git("-C", str(REPO / "QuestCore"), "config", "core.autocrlf", "false")
    for folder, names in stale_endings().items():
        edited = git("-C", str(folder), "diff", "--name-only", "-z").split("\0")
        for name in names:
            path = folder / name
            path.write_bytes(path.read_bytes().replace(b"\r\n", b"\n"))
        # Git takes a new size for an edit until it reads the file again. Never stage a real one.
        same = [name for name in names if name not in edited]
        for i in range(0, len(same), 200):
            git("-C", str(folder), "add", "--", *same[i:i + 200])


def add_python3():
    """The hooks and guides say python3, a name that Python for Windows leaves out."""
    python = Path(sys.base_prefix) / "python.exe"
    if not answer("python3", "--version") and python.is_file() and not python.with_name("python3.exe").exists():
        shutil.copyfile(python, python.with_name("python3.exe"))


def setup():
    # Only fill an empty folder. A checkout that differs may hold unpublished work.
    if not (REPO / "QuestCore/.git").exists():
        git("-c", "core.autocrlf=false", "submodule", "update", "--init", "QuestCore")
    elif not pinned():
        print("Left QuestCore alone because it is not at its pin.")
    if host.WINDOWS:
        keep_line_endings()
        add_python3()
    previous = answer("git", "config", "core.hooksPath")
    if previous not in (None, ".githooks"):
        print(f"Replaced the hooks in {previous}. To restore them, run git config core.hooksPath {previous}")
    git("config", "core.hooksPath", ".githooks")
    return doctor()


# Running

running = set()
interrupted = threading.Event()
heavy = threading.Condition()
active_heavy = set()


# Each of these opens one Blender and writes only to its own temporary folders. None times anything or opens Unreal.
BLENDER_ONLY = {"deep-normals", "fabrics", "surface", "rowan-surface"}
# A single Cargo build or test run can use the processors that Blender leaves.
RUST_ONLY = {"release", "ascent", "deep-library", "replay-frames"}
# One NullRHI editor opens the sets in Sequencer. The other is a read-only
# validation commandlet. Both use the finished art and have separate homes.
HEADLESS_EDITORS = {"assets", "fabric-pattern"}
# A viewport can share with the following checks, one at a time. Each
# viewport has a separate hero, settings, drive and screenshot names.
VIEWPORT_GROUPS = (("hero-motion", "controller", "departures"), ("scenes", "window"), ("roster", "quit", "arms"))
# Two queues share the viewport work on a large Mac. The quit/restart
# test fits beside the end of the roster's idle measurements. Both
# controller and scenes need the completed replay. Hero motion and
# replay use the same project directory, so never run them together.
GAME_QUEUES = {
    "with-replay": (("replay", "quit", "scenes"), ("window", "roster", "controller", "hero-motion")),
    "after-replay": (("scenes", "roster", "controller"), ("window", "hero-motion", "quit")),
}
HEADLESS_GAMES = {"arms", "departures"}
VALIDATION_TAIL = HEADLESS_EDITORS | {"arms"}
REPLACEMENTS = {(group[0], name) for group in VIEWPORT_GROUPS for name in group[2:]}
# Both fitting studies build their own meshes. The bridge writes frames to
# a private take. None of these checks reads the installed Unreal assets.
FITTINGS = {"surface", "rowan-surface"}
BACKGROUND = FITTINGS | {"replay-frames"}


def large_host(machine):
    return host.MAC and machine.cpus >= 12 and machine.total >= 24


def worker_limit(checks):
    # While both suites run, leave four places for the short checks.
    # Unreal and Blender have their own limits on top of the usual four.
    if (host.MAC and {"tools", "tests"} <= {c.name for c in checks}
            and not any(c.tier == "engine" for c in checks)):
        machine = host.capacity()
        if large_host(machine) and machine.available >= 12:
            return 6
    return 4


def setup_room(machine, count):
    try:
        return (large_host(machine) and machine.available >= 12 and os.environ.get("QUEST_ENGINE_WORKERS") != "1"
                and build_figures.jobs(machine) >= count)
    except ValueError:
        return False


def replay_workers():
    return os.environ.get("QUEST_REPLAY_WORKERS", os.environ.get("QUEST_ENGINE_WORKERS", "1"))


def game_groups(names):
    """Select only measured combinations, before starting any games."""
    limit = os.environ.get("QUEST_ENGINE_WORKERS")
    groups = [g for g in VIEWPORT_GROUPS if set(g[:2]) <= names]
    if not groups or limit == "1" or (limit is None and not host.MAC):
        return []
    machine = host.capacity()
    if machine.cpus < 8 or machine.available < 12 or (limit is None and not large_host(machine)):
        return []
    if not large_host(machine) or "QUEST_HEADLESS_GAMES" in os.environ:
        return [g[:2] for g in groups]
    return [tuple(n for n in group if n in names) for group in groups]


def can_start(name, partner=""):
    """Only overlap known independent checks within the host's worker budget."""
    if not active_heavy:
        return True
    together = active_heavy | {name}
    try:
        if name in HEADLESS_GAMES and partner == "assets":
            # After both validators start, one private game can rehearse the
            # departures. It records its own routes independently of replay.
            if not HEADLESS_EDITORS <= active_heavy <= HEADLESS_EDITORS | BACKGROUND | HEADLESS_GAMES:
                return False
            machine = host.capacity()
            if name == "departures":
                return setup_room(machine, len(together))
            # The arm game takes a fitting's place after frame preparation.
            if "replay-frames" in together or FITTINGS <= together:
                return False
            return large_host(machine) and machine.available >= 9 and build_figures.jobs(machine) >= len(together)
        if name == "window" and partner == "with-replay" and active_heavy <= VALIDATION_TAIL:
            machine = host.capacity()
            return large_host(machine) and machine.available >= 10 and build_figures.jobs(machine) >= len(together)
        if partner in GAME_QUEUES:
            queues = GAME_QUEUES[partner]
            if (len(active_heavy) != 1 or not all(together.intersection(queue) for queue in queues)
                    or together == {"replay", "hero-motion"}):
                return False
            machine = host.capacity()
            return machine.cpus >= 8 and machine.available >= (12 if any(name == q[0] for q in queues) else 9)
        if partner and active_heavy == {partner}:
            machine = host.capacity()
            return machine.cpus >= 8 and machine.available >= (9 if (partner, name) in REPLACEMENTS else 12)
        other = together - BACKGROUND
        # A fitting or frame preparation can reach the queue after the
        # private departure game has already joined both validators.
        if name in BACKGROUND and other == HEADLESS_EDITORS | {"departures"}:
            return setup_room(host.capacity(), len(together))
        if together & BACKGROUND and other and (
                other <= HEADLESS_EDITORS or other == {"smoke"}
                or (other == {"compile"} and "replay-frames" not in together)):
            machine = host.capacity()
            return setup_room(machine, len(together)) and (
                other != HEADLESS_EDITORS or machine.limit("QUEST_HEADLESS_GAMES", 2) == 2)
        if together == HEADLESS_EDITORS:
            # Separate Linux homes install separate Zen servers. Launching the
            # second can stop the first on the shared worktree cache port.
            if host.LINUX:
                return False
            machine = host.capacity()
            # Allow 6 GiB for Sequencer and 5 GiB for validation.
            return (machine.available >= 11 and machine.cpus >= 8
                    and machine.limit("QUEST_HEADLESS_GAMES", 2) == 2)
        if not together <= BLENDER_ONLY | RUST_ONLY or len(together & RUST_ONLY) > 1:
            return False
        return build_figures.jobs(host.capacity()) > len(active_heavy)
    except ValueError:
        # An invalid override cannot authorize another process.
        return False


@contextmanager
def turn(check):
    if not check.heavy:
        yield check
        return
    with heavy:
        while not can_start(check.name, check.partner):
            # Memory can recover after a game exits without another check
            # finishing to notify us. Recheck only an otherwise eligible pair.
            heavy.wait(1 if check.partner and len(active_heavy) == 1 else None)
        if check.name in HEADLESS_GAMES and check.partner and not active_heavy:
            # It has the host to itself. Keep its ordinary worker budget.
            check = replace(check, partner="")
        active_heavy.add(check.name)
        if check.name in HEADLESS_EDITORS and HEADLESS_EDITORS <= active_heavy:
            # Departures may already be waiting for both validators to start.
            heavy.notify_all()
    try:
        yield check
    finally:
        with heavy:
            active_heavy.remove(check.name)
            heavy.notify_all()


def stop(process):
    host.end(process.pid)


SESSION_START = "Starting Quest smoke session"


def wait_for_replay(process, setup_limit, log):
    # Only the bridge tests know how many shots this revision will produce.
    deadline = time.monotonic() + setup_limit
    while True:
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            return f"replay setup timed out after {setup_limit} s"
        try:
            process.wait(min(5, remaining))
            return None
        except subprocess.TimeoutExpired:
            pass
        output = log.read_text(encoding="utf-8", errors="replace")
        start = re.search(r"(?m)^Starting Quest replay with ([1-9]\d*) shots$", output)
        if start:
            count = int(start[1])
            # Allow time to write the take, reap Unreal and validate targets.
            limit = frame_check.frame_timeout(count) + 120
            try:
                process.wait(limit)
                return None
            except subprocess.TimeoutExpired:
                return f"replay timed out after {limit} s for {count} shots"


def wait_for_result(process, check, log):
    """Return a timeout diagnostic, or None when the child exited."""
    if check.name == "replay":
        return wait_for_replay(process, check.timeout, log)
    if not check.preparation_limit:
        try:
            process.wait(check.timeout)
            return None
        except subprocess.TimeoutExpired:
            return f"no result after {check.timeout} s"

    start = progress = time.monotonic()
    imports = LOGS.parent / "SourceBuild"
    previous = None
    while True:
        now = time.monotonic()
        remaining = min(start + check.preparation_limit, progress + check.timeout) - now
        if remaining <= 0:
            reason = "total limit" if now >= start + check.preparation_limit else "no import progress"
            return f"smoke preparation timed out after {now - start:.0f} s ({reason})"
        try:
            process.wait(min(5, remaining))
            return None
        except subprocess.TimeoutExpired:
            pass
        output = log.read_text(encoding="utf-8", errors="replace")
        if SESSION_START in output.splitlines():
            try:
                process.wait(check.timeout)
                return None
            except subprocess.TimeoutExpired:
                return f"smoke gameplay timed out after {check.timeout} s"
        # The launcher announces the import once. The parallel editors then
        # report progress in separate files, not on the launcher's stdout.
        if previous is not None or re.search(r"(?m)^Importing \d+ models", output):
            sizes = {}
            for path in imports.glob("import*.log"):
                try:
                    sizes[path] = path.stat().st_size
                except FileNotFoundError:
                    continue
            if sizes != previous:
                progress = time.monotonic()
                previous = sizes


def execute(check, log):
    """Run one check. Return what is wrong, the matched output and the lines worth reading."""
    with host.memory_folder() if check.saves else nullcontext() as memory:
        return execute_in(memory, check, log)


def execute_in(memory, check, log):
    problems = []
    editor = "unreal" in check.needs and check.name != "compile"
    scratch = host.check_scratch(LOGS) if editor else memory
    cleanup_error = None
    folder = TemporaryDirectory(prefix="quest-check-", dir=scratch)
    try:
        home = Path(folder.name)
        env = child_environment(home, LOGS.parent / "Zen" if editor else None)
        # Only pass along prerequisites that succeeded in this invocation.
        # A standalone launcher and a different checkout still build normally.
        if (check.name == "smoke" and {"compile", "release"}.issubset(check.after)
                or "smoke" in check.after):
            env["QUEST_CHECK_PROJECT"] = str(REPO / "Unreal/Quest.uproject")
        if check.command[0] == "cargo":
            env["CARGO_BUILD_BUILD_DIR"] = str(REPO / BRIDGE_TARGET)
            env.update(host.rust_cache(env, REPO))
        if check.prepare_during_smoke:
            env.setdefault("RUST_TEST_THREADS", "4")
        if "compiler" in check.needs:
            env.update(host.clang_cache())
        if "art" in check.needs:
            if check.shared_zen:
                env["QUEST_CHECK_ZEN"] = str(REPO / "Unreal/Quest.uproject")
            # A throwaway HOME would copy the entire installed art library just
            # to delete it at the end of each check. Share only the recipe cache.
            env["QUEST_ART_CACHE"] = str(art_cache.HOME.absolute())
            env["QUEST_COMPILER_CACHE"] = str(host.compiler_cache().absolute())
            for key in ("QUEST_RUST_CACHE", "QUEST_UBA_CACHE"):
                if os.environ.get(key) == "0":
                    env[key] = "0"
            if "QUEST_HEADLESS_GAMES" in os.environ:
                env["QUEST_HEADLESS_GAMES"] = os.environ["QUEST_HEADLESS_GAMES"]
            if check.name == "replay":
                env["QUEST_REPLAY_WORKERS"] = replay_workers()
            elif check.partner and check.name != "hero-motion":
                env["QUEST_CHECK_USER_DIR"] = str(home.resolve())
                if check.name in HEADLESS_GAMES:
                    env["QUEST_HEADLESS_GAMES"] = "1"
                else:
                    env.update(TMPDIR=str(home), TMP=str(home), TEMP=str(home))
        if memory or scratch == LOGS:
            env["TMPDIR"] = str(home)
        editor_build = host.editor_build(REPO / "Unreal", env, enabled=check.name == "compile")
        with log.open("w") as stream, editor_build as (options, build_env):
            # Its own group, so that a timeout also ends what the command started.
            if check.automation:
                # Never resume or overwrite another invocation. Keep the native artifacts.
                report = Path(mkdtemp(prefix="Automation-", dir=LOGS)) / "index.json"
                options = [*options, f"-ReportExportPath={report.parent}"]
            process = subprocess.Popen([*check.command, *options], cwd=REPO, env=build_env, stdout=stream,
                                       stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL,
                                       **host.APART)
            running.add(process)
            if interrupted.is_set():
                stop(process)
            try:
                timeout = wait_for_result(process, check, log)
                if timeout:
                    stop(process)
                    process.wait()
                    problems.append(timeout)
                elif process.returncode:
                    problems.append(f"exit status {process.returncode}")
            except OSError:
                stop(process)
                process.wait()
                raise
            finally:
                running.discard(process)
        if (home / ".quest").exists():
            problems.append("it wrote to ~/.quest")
    finally:
        try:
            host.remove_check_home(folder, editor)
        except OSError as error:
            cleanup_error = f"check home cleanup failed: {error}"
    text = log.read_text(encoding="utf-8", errors="replace")
    lines = text.splitlines()
    session = text
    if check.preparation_limit:
        session = "\n".join(lines[lines.index(SESSION_START) + 1:]) if SESSION_START in lines else ""
    found = re.search(check.expect, session)
    # After an ordinary failure this would only repeat it.
    if not found and not problems:
        problems.append(f"the output never matched “{check.expect}”")
    if check.automation:
        problems.extend(automation_errors(check.automation, text, report))
    faults = [line for line in lines if has_presentation_error(line)] if check.editor else []
    if faults:
        problems.append(f"{len(faults)} presentation errors")
    if cleanup_error:
        problems.append(cleanup_error)
    return problems, found.group() if found else "", (*faults[:10], *lines[-25:])


def run(check, earlier, start_after=(), slots=None):
    LOGS.mkdir(parents=True, exist_ok=True)
    log = LOGS / f"{check.name}.log"
    # An old log must never be read as the result of this run.
    if log.exists():
        log.unlink()
    prerequisites = [future.result() for future in earlier]
    blocked = [result.name for result in prerequisites if result.status != PASS]
    if blocked:
        return Result(check.name, SKIP, f"{' and '.join(blocked)} did not pass")
    # Scheduling waits affect only the order. Only prerequisites can skip a check.
    for other in start_after:
        other.result()
    if check.name == "replay":
        # Keep the original setup deadline across both stages, excluding queue time.
        spent = sum(r.seconds for r in prerequisites if r.name == "replay-frames")
        check = replace(check, timeout=max(0, check.timeout - spent))
    # The capped bridge suite and a single departure game have their own
    # places beside the four workers. turn checks the host budget for all six.
    extra = check.prepare_during_smoke or (check.name == "departures" and check.partner == "assets")
    with turn(check) as scheduled, nullcontext() if extra or slots is None else slots:
        # Reserve the slot before probing tools. Otherwise a rustc version
        # probe can put the entire bridge suite behind the short checks.
        missing = [name for name in check.needs if not find(name)]
        if missing:
            return Result(check.name, SKIP, "; ".join(f"no {name}. {TOOLS[name][1]}" for name in missing))
        if interrupted.is_set():
            return Result(check.name, SKIP, "interrupted")
        start = time.monotonic()
        try:
            problems, detail, tail = execute(scheduled, log)
        except OSError as error:
            problems, tail = [str(error)], ()
        seconds = round(time.monotonic() - start, 1)
    if problems:
        return Result(check.name, FAIL, ", ".join(problems), seconds, tail)
    # A check that ran but had to leave something out says so on its own line.
    left_out = re.findall(r"^NOT CHECKED: (.+)", log.read_text(encoding="utf-8", errors="replace"), re.M)
    if left_out:
        return Result(check.name, SKIP, "; ".join(left_out), seconds)
    return Result(check.name, PASS, detail, seconds)


def finished(future):
    """Its result. Windows hears Ctrl-C only between waits, so never wait for long."""
    while not future.done():
        wait([future], timeout=.5)
    return future.result()


def schedule(checks):
    """Submit long suites before the short checks and competing Cargo builds."""
    first = {"tests", "tools"}
    by_check = {c.name: c for c in checks}
    names = by_check.keys()
    # Submit the paired games after their prerequisites. In each group the
    # first two wait for the same inputs. The rest can take turns in the
    # second game's place once it exits. These waits never skip a test.
    partners = {}
    for first_game, second, *rest in game_groups(names):
        partners[first_game] = (second, by_check[second].after)
        partners[second] = (first_game, by_check[first_game].after)
        for other in rest:
            partners[other] = (first_game, (second,))
    together = first <= names
    prepare = {"compile", "release", "smoke", "replay-frames"} <= names and setup_room(host.capacity(), 5)
    if prepare:
        # Let the editor and release library unblock smoke before replay
        # preparation takes the Cargo lock. The other two builds are roots.
        first.update({"release", "compile", "ascent", "deep-library"})
        if HEADLESS_EDITORS <= names and "QUEST_HEADLESS_GAMES" not in os.environ:
            if "departures" in names and "departures" not in partners:
                partners["departures"] = ("assets", ())
            if "arms" in names and "arms" not in partners:
                partners["arms"] = ("assets", ("replay-frames",))
    priority = {name: i + 2 for i, name in enumerate(partners)}

    def order(check):
        if check.name in first and not check.after:
            return 0
        return priority.get(check.name, 1)

    for check in sorted(checks, key=order):
        if check.name in partners:
            partner, waits = partners[check.name]
            check = replace(check, partner=partner, start_after=waits)
        elif prepare and check.name == "replay-frames":
            check = replace(check, prepare_during_smoke=True, start_after=("compile", "release"))
        elif check.name == "fabric-pattern" and "assets" in names:
            check = replace(check, start_after=("smoke",))
        if together and check.name == "tests" and "RUST_TEST_THREADS" not in os.environ:
            # Leave CPU time for Python and the C++ studies alongside libtest.
            threads = max(1, host.logical_cpus() // 2)
            check = replace(check, command=(*check.command, "--", f"--test-threads={threads}"))
        elif host.MAC and not together and check.name == "tools" and check.command == tool("run_tests.py"):
            # Without libtest there are at most three other busy checks.
            cpus = host.logical_cpus()
            if cpus >= 12:
                check = replace(check, command=(*check.command, "--jobs", str(min(16, cpus - 3))))
        yield check


def queued_games(games, plan):
    # Wait for the previous game to finish, even if it failed.
    # Only the dependencies in after can skip another check.
    for queue in GAME_QUEUES[plan]:
        previous = ()
        for name in queue:
            if name in games:  # window may already be running beside validation.
                yield replace(games[name], partner=plan, start_after=previous)
            previous = (name,)


def schedule_run(checks, futures):
    """Wait for setup to release memory before committing to viewport pairs."""
    names = {c.name for c in checks}
    games = {name for queue in GAME_QUEUES["with-replay"] for name in queue}
    if not games <= names or not setup_room(host.capacity(), 5):
        yield from schedule(checks)
        return

    first = [c for c in checks if c.name not in games]
    remaining = {c.name: c for c in checks if c.name in games}
    single = replay_workers() == "1"
    yield from schedule(first)
    busy = {c.name for c in first if c.heavy}
    for name in busy - VALIDATION_TAIL:
        finished(futures[name])

    # Once all three private NullRHI jobs are running there are no more
    # requests for setup slots. Check current memory for one viewport taking
    # a fitting's place. Only simultaneous game starts need the larger reserve.
    ahead = False
    with heavy:
        while single and active_heavy == VALIDATION_TAIL:
            if can_start("window", "with-replay"):
                ahead = True
                break
            # Blender's memory can return a few seconds after it exits.
            # A job finishing wakes us sooner and ends the early-start window.
            heavy.wait(1)
    if ahead:
        yield replace(remaining.pop("window"), partner="with-replay")
    for name in busy & VALIDATION_TAIL:
        finished(futures[name])

    if ahead or (single and host.capacity().available >= 15):
        yield from queued_games(remaining, "with-replay")
        return
    yield remaining.pop("replay")
    finished(futures["replay"])
    if host.capacity().available >= 12:
        yield from queued_games(remaining, "after-replay")
    else:
        yield from schedule(list(remaining.values()))


def submit(pool, check, earlier, start_after, slots):
    # A new worker can run before submit finishes registering its thread.
    # If Ctrl-C interrupts registration, shutdown cannot join that worker.
    # Keep it from launching a child until the pool owns it.
    gate = threading.Lock()
    registered = False

    def start():
        with gate:
            if not registered:
                return
        return run(check, earlier, start_after, slots)

    with gate:
        future = pool.submit(start)
        registered = True
        return future


def verify(label, checks, strict=False, as_json=False):
    """Run independent checks together, report them all in list order, and return the exit status."""
    if any(c.tier == "engine" for c in checks) and os.environ.get("QUEST_ENGINE_WORKERS", "1") not in ("1", "2"):
        raise SystemExit("QUEST_ENGINE_WORKERS must be 1 or 2")
    start = time.monotonic()
    inputs = disk_inputs() if any(c.tier == "engine" for c in checks) else None
    results, futures = [], {}
    slots = threading.Semaphore(worker_limit(checks))
    # A thread each, so that one waiting for another's output can't hold it up.
    # No persistent filename or environment override can substitute an old take.
    # Shut down all workers before removing it, including after Ctrl-C.
    replay_files = nullcontext()
    if any(c.name == "replay-frames" for c in checks):
        # Keep render workers under the supervisor's take directory so an
        # interrupted game cannot leave hundreds of private screenshots behind.
        LOGS.mkdir(parents=True, exist_ok=True)
        replay_files = TemporaryDirectory(prefix="quest-replay-", dir=LOGS)
    with replay_files as folder, ThreadPoolExecutor(len(checks)) as pool:
        try:
            shared_zen = None
            for check in schedule_run(checks, futures):
                if folder and check.partner in GAME_QUEUES:
                    # Start once, after setup, for the two queues of repeated
                    # game launches. Smoke and both validators keep normal startup.
                    if shared_zen is None:
                        shared_zen = ("smoke" in futures and futures["smoke"].result().status == PASS
                                      and host.sponsor_zen(REPO / "Unreal", LOGS / "ZenLaunch.log",
                                                           child_environment(Path(folder))))
                    check = replace(check, shared_zen=shared_zen)
                if folder and check.name in ("replay-frames", "replay"):
                    check = replace(check, command=(*check.command, str(Path(folder) / "shots.json")))
                futures[check.name] = submit(pool, check, [futures[n] for n in check.after],
                                             [futures[n] for n in check.start_after if n in futures], slots)
            for check in checks:
                result = finished(futures[check.name])
                results.append(result)
                if not as_json:
                    show(check, result)
        except KeyboardInterrupt:
            # Checks waiting for a turn must not start once the running ones end.
            interrupted.set()
            for process in list(running):
                stop(process)
            raise
    # A targeted retry must never certify the complete editor suite.
    if not any(c.automation and c.automation != EDITOR_PATHS for c in checks):
        record(results, inputs, quiet=as_json)
    failed = [r.name for r in results if r.status == FAIL]
    skipped = [r.name for r in results if r.status == SKIP]
    status = "FAILED" if failed or (strict and skipped) else "INCOMPLETE" if skipped else "PASSED"
    seconds = round(time.monotonic() - start, 1)
    if as_json:
        print(json.dumps(dict(run=label, status=status, strict=strict, seconds=seconds,
                              checks=[dict(asdict(r), fix=by_name(r.name).fix,
                                           log=str(LOGS / f"{r.name}.log")) for r in results]), indent=1))
    else:
        parts = [f"{len(results) - len(failed) - len(skipped)} of {len(results)} checks passed"]
        parts += [f"failed: {', '.join(failed)}"] if failed else []
        parts += [f"skipped and not verified: {', '.join(skipped)}"] if skipped else []
        print(f"{status} {label} in {seconds:.0f} s. {'. '.join(parts)}.")
    return 1 if status == "FAILED" else 0


def show(check, result):
    seconds = f"{result.seconds:.1f} s" if result.status != SKIP else "not run"
    print(f"{result.status}  {check.name:<16}{seconds:>8}  {result.detail}".rstrip(), flush=True)
    if result.status == FAIL:
        for line in result.tail:
            print("      | " + line)
        print(f"      Fix  {check.fix}\n      Log  {LOGS / (check.name + '.log')}", flush=True)


def by_name(name):
    return next(c for c in CHECKS if c.name == name)


def tier(name):
    return [c for c in CHECKS if c.tier == name or (name == "core" and c.tier == "fast")]


def only(names):
    """The named checks and whatever they read, so that none can pass on an old build."""
    wanted = set(names)
    for check in reversed(CHECKS):
        if check.name in wanted:
            wanted.update(check.after)
    return [c for c in CHECKS if c.name in wanted]


# Receipt. GitHub has no Unreal, so this is the only record that the C++ compiled.

def commit_inputs(rev):
    """Name the exact blobs of the engine inputs in a commit or tree."""
    blobs = git("ls-tree", "-r", rev, "--", *ENGINE_INPUTS).splitlines()
    return sha256("\n".join(b for b in blobs if not b.endswith(".md")).encode()).hexdigest()


def disk_inputs():
    """The same for the files on disk, committed or not. None if no commit could hold them."""
    if not (REPO / "QuestCore/.git").exists() or git("-C", "QuestCore", "status", "--porcelain"):
        return None
    with TemporaryDirectory() as folder:
        # A private index leaves the real one, and anything staged in it, untouched.
        index = str(Path(folder) / "index")
        git("read-tree", "HEAD", GIT_INDEX_FILE=index)
        git("add", "-A", "--", *ENGINE_INPUTS, GIT_INDEX_FILE=index)
        return commit_inputs(git("write-tree", GIT_INDEX_FILE=index))


def receipt_file(inputs):
    """One file for each set of inputs, so that checking another branch here never loses this one's."""
    return LOGS / "engine" / f"{inputs}.json"


def covered(inputs):
    """When each engine check passed for these inputs. Empty for any other inputs."""
    try:
        receipt = json.loads(receipt_file(inputs).read_text())
        return receipt["passed"] if inputs and receipt["inputs"] == inputs else {}
    except (OSError, ValueError, KeyError, TypeError):
        return {}


def record(results, inputs, quiet=False):
    engine = {r.name: r.status for r in results if by_name(r.name).tier == "engine" and r.status != SKIP}
    if not engine:
        return
    if inputs is None or disk_inputs() != inputs:
        if not quiet:
            print("No receipt written. The engine inputs changed during the run, or QuestCore has local edits.")
        return
    passed = {**covered(inputs), **{name: time.strftime("%Y-%m-%d %H:%M") for name in engine}}
    passed = {name: when for name, when in passed.items() if engine.get(name) != FAIL}
    path = receipt_file(inputs)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(dict(inputs=inputs, passed=passed), indent=1) + "\n")


def receipt(rev):
    inputs = commit_inputs(rev + "^{commit}") if rev else disk_inputs()
    print(f"Engine checks for {rev or 'the files on disk'}")
    passed = covered(inputs)
    names = [c.name for c in tier("engine")]
    for name in names:
        print(f"{name:<16}{'passed ' + passed[name] if name in passed else 'NOT VERIFIED'}")
    return 0 if all(name in passed for name in names) else 1


# Git hooks

def pre_commit():
    # The hook's own environment names the index being committed.
    edits = subprocess.run(["git", "diff", "--name-only"], cwd=REPO, check=True, text=True,
                           stdout=subprocess.PIPE).stdout.split("\n")[:-1]
    if edits:
        print(f"WARNING  {len(edits)} files have edits outside this commit, such as {edits[0]}. "
              "These checks read the files on disk. Pre-push checks the commit itself.")
    return verify("pre-commit", tier("fast"), strict=True)


def pushed(remote, lines):
    """The commits being published for the first time, each with its ref and what the remote has."""
    tips = {}
    for line in lines:
        ref, new, _, old = line.split()
        if not new.strip("0"):
            continue  # Deleting a branch publishes nothing.
        commit = git("rev-parse", "--verify", new + "^{commit}")  # An annotated tag names a tag object.
        known = ["--not", f"--remotes={remote}"]
        if old.strip("0") and answer("git", "cat-file", "-t", old):
            known.append(old)
        if git("rev-list", "-n1", commit, *known):
            tips[commit] = (ref, known)
    return tips


def pre_push(remote, lines):
    tips = pushed(remote, lines)
    if not tips:
        print("Nothing new to check. The remote already has these commits.")
        return 0
    here = git("rev-parse", "HEAD^{tree}")
    edits = git("status", "--porcelain", "--untracked-files=normal")
    for commit, (ref, _) in tips.items():
        if git("rev-parse", commit + "^{tree}") != here:
            print(f"BLOCKED  {ref} is not checked out here, so the checks would test other files. "
                  "Push it from a worktree that has it checked out.")
            return 1
    if edits:
        print("BLOCKED  The files on disk differ from the commit being pushed, so the checks would test "
              f"something else. Commit them, or push from a clean worktree.\n{edits}")
        return 1
    status = verify("pre-push", tier("core"), strict=True)
    for commit, (ref, known) in tips.items():
        if not git("rev-list", "-n1", commit, *known, "--", *ENGINE_INPUTS, ":(exclude,glob)**/*.md"):
            continue
        passed = covered(commit_inputs(commit))
        missing = [c.name for c in tier("engine") if c.name not in passed]
        if not find("unreal"):
            print(f"WARNING  {ref} changes engine inputs and Unreal is not installed here. "
                  "Nothing has compiled the C++, and GitHub can't.")
        elif set(SMOKE) & set(missing):
            print(f"BLOCKED  {ref} changes engine inputs and there is no record that these passed: "
                  f"{', '.join(name for name in SMOKE if name in missing)}. "
                  "Close the editor, run make smoke, then push again.")
            status = 1
        elif missing:
            print(f"WARNING  {ref} changes engine inputs. NOT VERIFIED in Unreal: {', '.join(missing)}. "
                  "Run make check-engine before asking for a review.")
    return status


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("action", nargs="?", default="core", choices=(
        "fast", "core", "engine", "receipt", "doctor", "setup", "pre-commit", "pre-push"))
    parser.add_argument("target", nargs="?", help="a revision for receipt")
    parser.add_argument("--list", action="store_true", help="describe every check without running any")
    parser.add_argument("--only", action="append", metavar="NAME", choices=[c.name for c in CHECKS],
                        help="run this check and those it depends on. Repeat for more")
    parser.add_argument("--editor-test", choices=EDITOR_PATHS, help="retry one editor test with its compile dependency")
    parser.add_argument("--strict", action="store_true", help="fail if any check is skipped")
    parser.add_argument("--json", action="store_true", help="print one machine-readable result")
    args = parser.parse_args(argv)
    if args.target and args.action not in ("receipt", "pre-push"):
        parser.error(f"{args.action} takes no other argument")
    if args.list:
        if args.json:
            print(json.dumps([asdict(c) for c in CHECKS], indent=1))
        for c in () if args.json else CHECKS:
            command = " ".join(c.command).replace(sys.executable, "python3")
            needs = f"\n{'':24}needs {', '.join(c.needs)}" if c.needs else ""
            print(f"{c.tier:<8}{c.name:<16}{c.proves}\n{'':24}{command}{needs}")
        return 0
    if args.editor_test:
        if args.only or args.action != "core":
            parser.error("--editor-test runs alone")
        paths = (args.editor_test,)
        checks = [replace(c, command=automation_command(paths), automation=paths) if c.automation else c
                  for c in only(["fabric-pattern"])]
        return verify("selection", checks, True, args.json)
    if args.only:
        return verify("selection", only(args.only), args.strict, args.json)
    if args.action in ("fast", "core", "engine"):
        return verify(args.action, tier(args.action), args.strict, args.json)
    if args.action == "receipt":
        return receipt(args.target)
    if args.action == "pre-push":
        return pre_push(args.target, sys.stdin.read().splitlines())
    return {"doctor": doctor, "setup": setup, "pre-commit": pre_commit}[args.action]()


if __name__ == "__main__":
    # An agent's time limit sends this instead of Ctrl-C. End the children too.
    signal.signal(signal.SIGTERM, signal.default_int_handler)
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        sys.exit(130)
    except subprocess.CalledProcessError as error:
        sys.exit(f"{' '.join(error.cmd)} failed")
