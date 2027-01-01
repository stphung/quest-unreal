#!/usr/bin/env python3
"""Play the real game from a terminal, with the playtest tools, and take pictures of it.

  playtest.py start                      build and open the game without a window
  playtest.py --audio start              render the game mix offscreen without using speakers
  playtest.py actions [WORDS]            list what the tools can do, by name
  playtest.py do jump.zone:12 "wait 2"   run orders one after another
  playtest.py shot forge [ORDER ...]     run orders, take a picture and print its path
  playtest.py state [FIELD ...]          print the hero, or any fields of the frame
  playtest.py stop

An order is the name of an action, with :NUMBER for an exact value, or one of
  key Escape        press a key by Unreal's name for it
  type Nia          type text
  pad Gamepad_FaceButton_Bottom
  input 4 DualSense Gamepad_DPad_Right press   device, model, key and press/repeat/release
  input 4 DualSense Gamepad_LeftX 0.8          or an axis value
  input 0 Xbox Gamepad_DPad_Down press Gamepad_LeftY -1   two events in one tick
  disconnect 4      simulate losing that device
  refocus           send viewport focus loss and return without switching windows
  press Menu:Open   click whatever on the screen sends this. See targets
  click 800 450     click a place on the 1600 x 900 screen. point X Y only moves
  point             save this moment
  send Text:h       send a key straight to the game
  wait 1.5          let the game play
  wait-scene        wait for the cinematic to give the camera back
  visit 4 3 20      walk up to room 4 of the open Haven map, at tier 3, turned by 20
                    degrees. visit alone goes back to the map
  film Haven        play a cinematic scene. film Haven 12.5 holds that second of it
  mix start         start recording the running game audio
  mix stop NAME     save NAME.wav under Saved/BouncedWavFiles
  record 30 FOLDER  save every picture of the next scene, and its sound
  tune r.Name 1     set one of Unreal's console variables for this run
  look 40 150       stand beside the hero's head. Give degrees round from the
                    face, distance, then height, lens angle and aim if needed
  look left 90 80   the same beside a hand, left or right. A sixth number cuts
                    away everything nearer to the camera than that
  look materials 1  compare materials in road light (even pages dyed, odd grey, 0 to 9)
  look away         go back to the usual camera
  pace LABEL        write the frame rate of the last second or so to the log
  finish            wait for a skip to end
  targets           print everything on the screen that can be pressed
  survey            show finish and material bindings by LOD and section on recently drawn parts
  bindings          include other recent draws, marked unconfirmed when the camera timestamp is missing or stale
  library           show saved materials and exported finishes on models and effect meshes

The heroes live in Unreal/Saved/Playtests/<account>, never among personal ones.
"""
from __future__ import annotations

import argparse
from contextlib import contextmanager, nullcontext
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time

import host

ROOT = Path(__file__).resolve().parents[1]
VERBS = ("key", "type", "pad", "input", "disconnect", "refocus", "press", "click", "point", "send", "wait", "film", "record", "visit",
         "tune", "look", "pace", "mix")


def written(path, deadline=float("inf")):
    """What the game just wrote. Windows can refuse a new file for a moment, while something else reads it."""
    end = min(deadline, time.monotonic() + 10)
    while True:
        try:
            return path.read_bytes()
        except PermissionError:
            remaining = end - time.monotonic()
            if remaining <= 0:
                raise
            time.sleep(min(.05, remaining))
            if time.monotonic() >= end:
                raise


def named(survey):
    """Put the names from Grain.h in place of the numbers that the meshes carry."""
    from fabrics import FINISH
    names = {str(layer): name for name, (layer, *_) in FINISH.items()}
    states = {"Painted", "Other", "Water", "Missing", "Invalid", "Mixed", "Empty", "Unused", "Unavailable"}
    head, *rows = (line.split("\t") for line in survey.splitlines())
    column = head.index("finish")
    for row in rows:
        if row[column] not in states:
            row[column] = names.get(row[column], "INVALID " + row[column])
    return "\n".join("\t".join(row) for row in (head, *rows))


def wait_for_editor(game, log):
    """Give compilation and art the same idle and total limits as the smoke check."""
    start = progress = time.monotonic()
    previous = None
    while True:
        status = game.poll()
        output = log.read_text(encoding="utf-8", errors="replace")
        if "Starting Quest playtest session" in output.splitlines():
            return
        if status is not None:
            raise SystemExit(f"Playtest preparation exited with {status}. Read {log}")
        now = time.monotonic()
        # Parallel import editors write their own logs. Ignore old runs until
        # this launcher announces an import, and never extend the total limit.
        if previous is not None or re.search(r"(?m)^Importing \d+ models", output):
            sizes = {}
            for path in (ROOT / "Saved/SourceBuild").glob("import*.log"):
                try:
                    sizes[path] = path.stat().st_size
                except FileNotFoundError:
                    continue
            if sizes != previous:
                progress, previous = now, sizes
        remaining = min(start + 5400, progress + 1800) - now
        if remaining <= 0:
            reason = "total limit" if now >= start + 5400 else "no import progress"
            raise SystemExit(f"Playtest preparation timed out after {now - start:.0f} s ({reason}). Read {log}")
        time.sleep(min(1, remaining))


class Game:
    def __init__(self, account):
        self.account = account
        self.process = None  # Only if this program started the game
        self.supervised = False
        self.home = ROOT / "Saved/Playtests" / account
        self.note = self.home / "running.json"
        self.openings = 0
        self.drive = None
        self.batch = 0

    def running(self):
        # On a Mac a game that has quit counts as alive until the program that started it asks.
        if self.process and self.process.poll() is not None:
            return None
        try:
            seen = json.loads(self.note.read_text(encoding="utf-8"))
            return seen if host.alive(seen["pid"]) else None
        except (OSError, ValueError, KeyError):
            return None

    def start(self, window, options, settings=None, *, audio=False, first_orders=None):
        """Open the game. A settings file that outlives the run also decides the window."""
        if self.running():
            raise SystemExit("The game is already running. Use stop first")
        folder = self.home / "Drive" / time.strftime("%Y%m%d-%H%M%S")
        folder.mkdir(parents=True)
        size = [] if settings else ["-windowed", "-ResX=1600", "-ResY=900", *([] if window else ["-ForceRes"])]
        command = [sys.executable, "-B", str(ROOT / "Tools/play.py"), "--debug", f"-QuestDrive={folder.as_posix()}",
                   f"-GameUserSettingsINI={(settings or folder / 'Settings.ini').as_posix()}",
                   *size, "-stdout", "-FullStdOutLogOutput",
                   f"-ModelContextProtocolPort={host.free_port()}", *options]
        if not window:
            command += ["-RenderOffscreen", "-unattended", "-NonRealtimeAudio" if audio else "-nosound"]
        env = {k: v for k, v in os.environ.items() if k == "QUEST_ART_CACHE" or not k.startswith("QUEST_")}
        self.supervised = os.environ.get("QUEST_CHECK_PROJECT") == str(ROOT / "Quest.uproject")
        if self.supervised:
            env["QUEST_CHECK_PROJECT"] = os.environ["QUEST_CHECK_PROJECT"]
            directory = os.environ.get("QUEST_CHECK_USER_DIR")
            command += host.game_worker(ROOT, Path(directory) if directory else None, save_settings=True)
        with (folder / "game.log").open("w") as log:
            # In verify.py's process group a timeout or Ctrl-C also stops the
            # editor. Standalone games must survive the playtest command.
            game = self.process = subprocess.Popen(command, env=dict(env, QUEST_PLAYTEST=self.account), stdin=subprocess.DEVNULL,
                                                   stdout=log, stderr=subprocess.STDOUT, **({} if self.supervised else host.APART))
        try:
            self.note.write_text(json.dumps(dict(pid=game.pid, folder=str(folder))), encoding="utf-8")
            wait_for_editor(game, folder / "game.log")
            self.first_response(game, folder, first_orders)
        except BaseException:
            # Checks normally stop their game in a finally block entered
            # after start returns. A failed startup never reaches that block.
            if self.supervised and game.poll() is None:
                self.end()
                game.wait(timeout=30)
            raise
        print(f"Playing as {self.account}. Log at {folder}/game.log")

    def first_response(self, game, folder, first_orders):
        try:
            # The driver processes the first batch only once a live debug
            # frame exists. A read with its own settling time can go first.
            self.send(first_orders or ["wait 1"], timeout=1800, game=game)
        except SystemExit as error:
            detail = str(error)
            if not detail.endswith(f"Read {folder}/game.log"):
                detail += f". Read {folder}/game.log"
            raise SystemExit(f"Playtest first response failed: {detail}") from None

    def send(self, orders, timeout=120, game=None):
        """Hand over a list of orders and wait until the game has done all of them."""
        seen = self.running()
        if not seen:
            raise SystemExit("The game is not running. Use start first")
        folder = Path(seen["folder"])
        # Follow Unreal's monotonically numbered batches without rescanning
        # the entire drive for every key. Another terminal can send orders too.
        if self.drive != folder:
            self.drive, self.batch = folder, len(list(folder.glob("*.in")))
        index = self.batch
        while (folder / f"{index}.in").exists():
            index += 1
        part = folder / f"{index}.part"
        part.write_text("\n".join(orders) + "\n", encoding="utf-8")
        part.rename(folder / f"{index}.in")
        self.batch = index + 1
        answer, start = folder / f"{index}.out", time.monotonic()
        end = start + timeout
        # A reply may already exist. A change to a different file in this
        # folder can wake us too, so always recheck the expected batch.
        with host.watch_writes(folder) if self.supervised else nullcontext() as changed:
            while True:
                ready = answer.exists()
                if not ready and ((game and game.poll() is not None) or not self.running()):
                    raise SystemExit(f"The game stopped. Read {folder}/game.log")
                now = time.monotonic()
                remaining = end - now
                if remaining <= 0:
                    raise SystemExit(f"No answer after {timeout} s. Read {folder}/game.log")
                if ready:
                    break
                if changed:
                    try:
                        changed(min(.05, remaining))
                    except OSError:
                        changed = None
                    continue
                # A key or a frame query often finishes on the next frame.
                time.sleep(min(.01 if now - start < .1 else .05, remaining))
        try:
            fault = written(answer, end).decode().strip()
        except PermissionError as error:
            raise SystemExit(f"Timed out reading {answer}: {error}. Read {folder}/game.log") from None
        if fault:
            raise SystemExit(fault)
        return folder

    def skip_opening(self, skip=("key Escape",), limit=60):
        """A new hero starts with a scene, which has the keys until it ends. Leave it as a player would."""
        self.openings += 1
        log, end = Path(self.running()["folder"]) / "game.log", time.monotonic() + limit
        while log.read_text(errors="replace").count("Quest scene Opening set up") < self.openings:
            if time.monotonic() > end:
                raise SystemExit(f"The opening did not start for a new hero. Read {log}")
            self.send(["wait 0.1"])
        self.send([*skip, "wait 0.8"])

    def frame(self):
        path = self.home / "frame.json"
        self.send([f"frame {path}"])
        return json.loads(written(path))

    def do(self, orders):
        for order in orders:
            verb = order.split(" ")[0]
            if order == "finish":
                while self.frame()["debug"]["skipped"] is not None:
                    time.sleep(.5)
            elif order in ("targets", "survey", "bindings", "library"):
                path = self.home / f"{order}.txt"
                self.send([f"{order} {path}"])
                text = written(path).decode().strip()
                print(text if order == "targets" else named(text))
                continue
            elif verb in VERBS and order != "point":
                self.send([order, "wait 0.15"], timeout=600)
                if verb == "point":
                    # Moving the pointer leaves the last debug note unchanged.
                    print(order)
                    continue
            elif re.fullmatch(r"[\w.]+(:-?\d+)?", order):
                self.send([f"send Debug:Do:{order}", "wait 0.15"])
            else:
                raise SystemExit(f"There is no order {order!r}. See --help")
            said = self.frame()["debug"]["note"]
            print(f"{order}{': ' + said if said else ''}")

    def shot(self, name):
        path = self.home / "Shots" / f"{name}.png"
        path.parent.mkdir(exist_ok=True)
        self.send([f"shot {path}"])
        # The file appears before all of it is written.
        for _ in range(200):
            if written(path)[-8:-4] == b"IEND":
                break
            time.sleep(.05)
        print(path)

    def actions(self, words):
        before = self.frame()["debug"]
        for index, section in enumerate(before["tabs"]):
            self.send(["send Debug:Open", f"send Debug:Tab:{index}", "wait 0.1"])
            for row in self.frame()["debug"]["rows"]:
                line = f"{row['id']:<22}{row['label']:<36}{row['value']}"
                if row["id"] and all(word.lower() in (section + line).lower() for word in words):
                    print(f"{section:<15}{line}".rstrip())
        self.send([f"send Debug:Tab:{before['tab']}"] + ([] if before["open"] else ["send Debug:Close"]))

    def state(self, fields):
        frame = self.frame()
        for name in fields or (
                "hero", "zone", "place", "activity", "level", "prestige", "hp", "maxHP", "enemy", "life", "panel"):
            value = frame
            for part in name.split("."):
                value = value.get(part) if isinstance(value, dict) else None
            if not fields and isinstance(value, dict):
                value = ", ".join(value)
            print(f"{name}: {json.dumps(value) if isinstance(value, (dict, list)) else value}")

    def end(self, now=True):
        """End only this game, including when simulating a crash inside verify.py."""
        if not self.supervised:
            if seen := self.running():
                host.end(seen["pid"], now=now)
        elif host.WINDOWS:
            host.end(self.process.pid, now=now)
        else:
            # The launcher became the editor and shares the check's process group.
            if now:
                self.process.kill()
            else:
                self.process.terminate()

    def stop(self):
        seen = self.running()
        if not seen:
            print("The game is not running")
            return
        try:
            self.send(["quit"], timeout=20)
        except SystemExit:
            pass  # It can close before it answers.
        for _ in range(100):
            if not self.running():
                break
            time.sleep(.1)
        else:
            self.end(now=False)
        self.note.unlink()
        print("Stopped")


@contextmanager
def disposable(prefix):
    """Stop the game before removing just the account this check created."""
    deck = ROOT / "Saved/Playtests"
    deck.mkdir(parents=True, exist_ok=True)
    account = Path(tempfile.mkdtemp(prefix=prefix, dir=deck))
    game = Game(account.name)

    def cleanup():
        if game.running():
            game.stop()
        if game.process:
            game.process.wait(timeout=30)

        # CrashReportClientEditor can inherit stdout and outlive the editor.
        end = time.monotonic() + 10
        while True:
            try:
                shutil.rmtree(account)
                return
            except PermissionError as error:
                if (not host.sharing_violation(error) or not error.filename
                        or Path(error.filename).name != "game.log" or time.monotonic() >= end):
                    raise
                time.sleep(.05)

    try:
        yield game
    except BaseException:
        try:
            cleanup()
        except Exception as error:
            print(f"Also failed to clean up {account}: {error}", file=sys.stderr)
        raise
    else:
        cleanup()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--account", default="Robot", help="which test heroes to use. A new name starts afresh")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--audio", action="store_true", help="with start, render audio offscreen for mix recordings")
    mode.add_argument("--window", action="store_true", help="with start, show the game")
    parser.add_argument("action", choices=("start", "actions", "do", "shot", "state", "stop"))
    parser.add_argument("orders", nargs="*")
    args = parser.parse_args()
    game = Game(args.account)
    if args.action == "start":
        game.start(args.window, args.orders, audio=args.audio)
    elif args.action == "shot":
        if not args.orders:
            parser.error("Name the picture")
        game.do(args.orders[1:])
        game.shot(args.orders[0])
    elif args.action == "stop":
        game.stop()
    else:
        getattr(game, args.action)(args.orders)


if __name__ == "__main__":
    sys.exit(main())
