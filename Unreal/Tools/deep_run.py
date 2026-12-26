"""A disposable copy of an account for playing the Deep, with a clock of its own.

A run lives in Saved/Playtests/deep-NAME:

  Saved/QuestProfiles   the copied account
  clock                 milliseconds between the real time and the game's
  run.json              where it came from
"""
from __future__ import annotations

from contextlib import contextmanager
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import time

import deep_library
import host
from live_check import copy_profile

ROOT = Path(__file__).resolve().parents[1]
DECK = ROOT / "Saved/Playtests"
MARK = "run.json"
LOCK = "session.lock"


def milliseconds():
    return time.time_ns() // 1_000_000


# Checkpoints


def places(name):
    """A folder or file of Saved, here and in the main checkout of a worktree. Both are only read."""
    found = [ROOT / "Saved" / name]
    common = subprocess.run(["git", "rev-parse", "--path-format=absolute", "--git-common-dir"], cwd=ROOT,
                            text=True, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL).stdout.strip()
    if common:
        found.append(Path(common).parent / "Unreal/Saved" / name)
    return list(dict.fromkeys(found))


def depth(save):
    """The deepest layer and whether the Gateway is open, or None before the Deep."""
    try:
        state = json.loads((save / "deep.json").read_bytes())["persistent"]
        return state["deepest_layer_reached"], state["gateway_opened"]
    except (OSError, ValueError, KeyError):
        return None


def tick(save):
    return int(save.name.partition("-")[2])


def checkpoints(folders):
    """Every saved moment in the Deep, by run and then by time."""
    runs = {}
    for place in folders:
        for save in place.glob("run-*/save-*"):
            if save.name[5:].isdigit() and (save / "clock").is_file() and depth(save):
                runs.setdefault(save.parent, []).append(save)
    return [sorted(saves, key=tick) for _, saves in sorted(runs.items(), key=lambda r: str(r[0]))]


def choose(start, runs):
    """The first save at that depth, from the run that goes deepest."""
    if not runs:
        raise SystemExit("There are no checkpoints. Run python3 -B Unreal/Tools/ascent.py, or name the folder "
                         "that holds its run-* folders with --checkpoints")
    runs = sorted(runs, key=lambda saves: (depth(saves[-1]), tick(saves[-1])), reverse=True)
    layer = re.fullmatch(r"[Ll](\d+)", start)
    for saves in runs:
        for save in saves:
            deepest, gateway = depth(save)
            if (start.isdigit() and tick(save) == int(start) or layer and deepest == int(layer.group(1))
                    or start == "gateway" and gateway):
                return save
    known = ", ".join(dict.fromkeys(f"L{depth(s)[0]}" for s in runs[0]))
    raise SystemExit(f"No checkpoint is called {start}. There are {known}, gateway, fresh and the ticks of each save")


# Runs


def folder(name):
    if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_-]*", name):
        raise SystemExit("Name a run with letters, digits, - and _")
    return DECK / f"deep-{name}"


def confined(run):
    """Refuse everything but a run that this tool made inside Saved/Playtests."""
    run = Path(run)
    real = run.resolve()
    if real.parent != DECK.resolve() or not real.name.startswith("deep-") or run.is_symlink():
        raise SystemExit(f"{run} is not a playtest of the Deep")
    if not (real / MARK).is_file():
        raise SystemExit(f"{real.name} has not been prepared. Run deep_play.py prepare first")
    saves = real / "Saved/QuestProfiles"
    if saves.resolve() != saves or not saves.is_dir():
        raise SystemExit(f"{saves} is not a folder of its own")
    return real


def alive(run):
    """The process of this run, or None. A number from an old file may belong to somebody else."""
    try:
        pid = json.loads((run / "game.json").read_text())["pid"]
    except (OSError, ValueError, KeyError):
        return None
    if not host.alive(pid):
        return None
    if host.WINDOWS:  # It has no ps. The number alone has to do.
        return pid
    shown = subprocess.run(["ps", "-ww", "-o", "command=", "-p", str(pid)], text=True, stdout=subprocess.PIPE).stdout
    return pid if f"-QuestDeepRun={run.name}" in shown.split() else None


@contextmanager
def held(run):
    """One player at a time without a window. The system lets go when the process ends, however it ends."""
    with open(run / LOCK, "w") as lock:
        try:
            host.lock(lock, wait=False)
        except OSError:
            raise SystemExit(f"{run.name} is being played by the bot. Stop it first") from None
        yield


def offset(clock, now):
    """What to add to the real time so that it reads `clock`."""
    return int(clock) - int(now)


def write_clock(run, ms):
    # Never let the game read half a number.
    following = run / "clock.new"
    following.write_text(str(ms))
    following.replace(run / "clock")


def last_played(run):
    """The moment of the last save, by the clock of the game, in milliseconds."""
    return json.loads((run / "Saved/QuestProfiles/rowan.json").read_bytes())["last_save_time"] * 1000


def rewind(run):
    """Go on from the last save. No time passes in a run while nobody plays it."""
    write_clock(run, offset(last_played(run), milliseconds()))


def environment(run, base=None):
    """The game and the library take everything from here, and nothing from the player's own setup."""
    base = os.environ if base is None else base
    env = {k: v for k, v in base.items() if not k.startswith("QUEST_")}
    env.update(QUEST_UNREAL_SAVE="1", QUEST_DIR=str(run / "Saved/QuestProfiles"),
               QUEST_CLI_DIR=str(run / "Terminal"), QUEST_PLAYCLOCK=str(run / "clock"))
    return env


def player(name):
    """Who a run was made for, or None if there is none or it does not say."""
    try:
        return json.loads((folder(name) / MARK).read_text()).get("for")
    except (OSError, ValueError, AttributeError):
        return None


def prepare(start, name=None, folders=None, replace=False, whom="person"):
    """Make an isolated account from a checkpoint. The checkpoint itself is only read."""
    run = folder(name or start)
    fresh = start == "fresh"
    source = choose("L1" if fresh else start, checkpoints(folders or places("Ascent")))
    if run.exists() or run.is_symlink():
        if not replace:
            raise SystemExit(f"{run} already exists. Choose another --name, or start over with --replace")
        old = confined(run)
        if alive(old):
            raise SystemExit(f"{old.name} is open. Close its game before you start it over")
        with held(old):
            # Windows never deletes an open file, and the lock is one. It goes last.
            for path in old.iterdir():
                if path.is_dir() and not path.is_symlink():
                    shutil.rmtree(path)
                elif path.name != LOCK:
                    path.unlink()
        shutil.rmtree(old)
    saves = run / "Saved/QuestProfiles"
    saves.mkdir(parents=True)
    copy_profile(source, saves)
    write_clock(run, offset((source / "clock").read_text(), milliseconds()))
    (run / MARK).write_text(json.dumps({"from": start, "checkpoint": str(source), "for": whom}, indent=1))
    if fresh:
        # The hero as they are, and the Deep as Quest leaves it on its discovery.
        with session(run) as quest:
            quest.press("PlayClock:discover")
    return run


class Quest:
    """The private library, driven in this process with the names of real keys."""

    # Time stands still between two presses, unless somebody asks for a step.
    paced = False

    def __init__(self, library, handle):
        self.library, self.handle = library, handle
        self.frame = self.keep(library.quest_step(handle))

    def keep(self, data):
        if not data:
            raise SystemExit("Quest stopped. " + self.library.quest_error().decode())
        self.frame = json.loads(data)
        return self.frame

    def press(self, key):
        return self.keep(self.library.quest_input(self.handle, key.encode(), 0))

    def step(self, count=1):
        for _ in range(count):
            self.keep(self.library.quest_step(self.handle))
        return self.frame

    def skip(self, request="next"):
        """Let hours pass. Quest's own ticks settle each event on the way."""
        self.press(f"PlayClock:{request}")
        for _ in range(100_000):
            self.step()
            if not self.frame["playClock"]["skipping"]:
                return self.frame
        raise SystemExit("The clock stopped before the time that was asked for")


@contextmanager
def session(run):
    run = confined(run)
    library = deep_library.load()
    with held(run):
        rewind(run)
        kept = dict(os.environ)
        os.environ.clear()
        os.environ.update(environment(run, kept))
        handle = None
        try:
            handle = library.quest_start()
            if not handle:
                raise SystemExit("Quest did not start. " + library.quest_error().decode())
            yield Quest(library, handle)
        finally:
            if handle:
                library.quest_stop(handle)
            os.environ.clear()
            os.environ.update(kept)
