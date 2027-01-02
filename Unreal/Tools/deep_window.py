"""The real game for the Deep playtest: in a window for a person, or without one for an agent.

An agent talks to the running game through files in the folder of its run. The
game reads `request`, applies it like a real press, draws the result and writes
`frame.json` and `reply`. Source/Quest/DeepPlay.cpp is the other side.
"""
from __future__ import annotations

import json
from pathlib import Path
from shutil import copyfile
import socket
import subprocess
import time

import deep_library
import deep_run
import host
from deep_run import alive
from live_check import EDITOR

ROOT = Path(__file__).resolve().parents[1]
PROJECT = ROOT / "Quest.uproject"
WIDTH, HEIGHT = 1600, 900
# What the engine itself calls them, for the names that people type.
KEYS = {"esc": "Escape", "escape": "Escape", "return": "Enter", "enter": "Enter", "space": "SpaceBar",
        "spacebar": "SpaceBar", "up": "Up", "down": "Down", "left": "Left", "right": "Right", "tab": "Tab",
        "backspace": "BackSpace", "pageup": "PageUp", "pagedown": "PageDown", "home": "Home", "end": "End",
        "delete": "Delete", "f2": "F2"}


# Requests


def coordinates(x, y):
    try:
        place = float(x), float(y)
    except ValueError:
        raise SystemExit(f"{x} {y} is not a place. Give two numbers, as in click 800 450") from None
    if not (0 <= place[0] <= WIDTH and 0 <= place[1] <= HEIGHT):
        raise SystemExit(f"{x} {y} is outside the picture of {WIDTH} x {HEIGHT}")
    return [f"{v:g}" for v in place]


def count(words, least, most, usage):
    if not least <= len(words) <= most:
        raise SystemExit(f"Usage: {usage}")


def number(word, usage):
    try:
        value = float(word)
    except ValueError:
        value = -1.
    if not 0 <= value < 1e6:
        raise SystemExit(f"Usage: {usage}")
    return value


def key(name):
    if name == " ":
        return "SpaceBar"
    if len(name) == 1 and name.isprintable():
        return name
    if name.lower() not in KEYS:
        raise SystemExit(f"No key is called {name}. Use one character, or one of " + ", ".join(sorted(KEYS)))
    return KEYS[name.lower()]


def request(verb, words):
    """The line that the game reads for a command that a player typed."""
    if verb in ("click", "doubleclick", "rightclick", "move"):
        count(words, 2, 2, f"{verb} X Y")
        return [verb, *coordinates(*words)]
    if verb == "key":
        count(words, 1, 9, "key NAME, such as Enter, Escape, Left, space, d or ?. Several names fall into one picture")
        return [verb, *map(key, words)]
    if verb == "wheel":
        count(words, 1, 1, "wheel STEPS, where -1 scrolls down")
        try:
            return [verb, f"{float(words[0]):g}"]
        except ValueError:
            raise SystemExit("Usage: wheel STEPS") from None
    if verb == "wait":
        count(words, 1, 1, "wait SECONDS")
        return [verb, f"{number(words[0], 'wait SECONDS'):g}"]
    if verb == "skip":
        usage = "skip [HOURS]"
        count(words, 0, 1, usage)
        if not words or words[0] in ("next", "sleep"):
            return [verb, words[0] if words else "next"]
        return [verb, str(round(number(words[0], usage) * 3600))]
    if verb == "shot":
        count(words, 1, 1, "shot PATH.png")
        path = Path(words[0]).expanduser().absolute()
        if path.suffix.lower() != ".png":
            raise SystemExit("Give a path that ends in .png")
        return [verb, str(path)]
    if verb in ("state", "stop"):
        count(words, 0, 0, verb)
        return [verb]
    raise SystemExit(f"Unknown command {verb}")


# The process


def running():
    return [run for run in sorted(deep_run.DECK.glob("deep-*")) if (run / "game.json").is_file() and alive(run)]


def port():
    """Two free ports. A busy one is an error in the engine's log."""
    for first in range(41000, 42000, 64):
        try:
            for number_ in (first, first + 31):
                with socket.socket() as trial:
                    trial.bind(("127.0.0.1", number_))
            return first
        except OSError:
            continue
    raise SystemExit("No free port for the game")


def command(run, first, person, rate=30):
    """How the game starts. The flags of play.sh for a person, those of live_check.py for an agent."""
    line = [str(EDITOR), str(PROJECT), "-game", "-QuestRelease", "-QuestProbe=Deep", f"-QuestDeepRun={run.name}",
            "-nosplash", "-nop4", "-windowed", f"-ResX={WIDTH}", f"-ResY={HEIGHT}", "-Messaging", f"-port={first}",
            f"-ModelContextProtocolPort={first + 31}", "-stdout", "-FullStdOutLogOutput"]
    smooth = (ROOT / "Config/Smooth.txt").read_text().strip()
    if person:
        # What this player changes here stays with this run.
        return [*line, "-QuestDeepHint", f"-GameUserSettingsINI={run / 'Settings.ini'}"]
    # An agent reads for minutes between two presses. It does not need 60 pictures a second.
    return [*line, "-RenderOffscreen", "-unattended", "-ForceRes", "-NoSound", f"-ExecCmds={smooth},t.MaxFPS {rate}"]


def launch(run, person, rate=30):
    run = deep_run.confined(run)
    if alive(run):
        raise SystemExit(f"{run.name} is already open. Close it first, with agent stop if it has no window")
    with deep_run.held(run):  # Not while the bot plays it without a window.
        pass
    if not EDITOR.is_file():
        raise SystemExit("Set UE_ROOT to your UE_5.9 installation")
    deep_library.build()
    if person and not (run / "Settings.ini").exists():
        # Look and sound as in the player's own game.
        for settings in deep_run.places(f"Config/{host.EDITOR_FOLDER}/GameUserSettings.ini"):
            if settings.is_file() and "[Quest.Preferences]" in settings.read_text(errors="replace"):
                copyfile(settings, run / "Settings.ini")
                break
    for name in ("request", "reply", "frame.json"):
        (run / name).unlink(missing_ok=True)
    deep_run.rewind(run)
    first = port()
    with (run / "game.log").open("w") as log:
        game = subprocess.Popen(command(run, first, person, rate), env=deep_run.environment(run), cwd=ROOT, stdout=log,
                                stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, **({} if person else host.APART))
    (run / "game.json").write_text(json.dumps({"pid": game.pid}))
    return game


def failure(run):
    lines = (run / "game.log").read_text(errors="replace").splitlines()
    told = [line for line in lines if "LogQuest" in line or "Quest probe" in line or "Fatal error" in line]
    return "\n".join([*(told or lines)[-8:], f"The game has closed. Its log is {run / 'game.log'}"])


def ask(run, words, patience=60.):
    """Hand one request to the game and wait until it has been drawn.

    Returns the places that can be pressed now, as (x, y, key), and what this press became.
    """
    if any(c in word for word in words for c in "\t\r\n"):
        raise SystemExit("A request cannot hold a tab or a new line")
    label = str(time.time_ns())
    (run / "reply").unlink(missing_ok=True)
    (run / "request.new").write_text("\t".join([label, *words]))
    (run / "request.new").replace(run / "request")
    end = time.monotonic() + patience
    looked = time.monotonic()
    while time.monotonic() < end:
        try:
            first, *rest = (run / "reply").read_text().split("\n")
            got, _, answer = first.partition("\t")
            if got == label:
                places = [line.split("\t") for line in rest]
                return [(int(x), int(y), key) for x, y, key in places], answer
        except OSError:
            pass
        if time.monotonic() > looked + 1:
            looked = time.monotonic()
            if not alive(run):
                raise SystemExit(failure(run))
        time.sleep(.01)
    raise SystemExit(f"The game did not answer {words[0]} within {patience:.0f} s. Its log is {run / 'game.log'}")


def frame(run):
    return json.loads((run / "frame.json").read_bytes())


def start(run, rate=30):
    game = launch(run, False, rate)
    began = time.monotonic()
    try:
        ask(run, ["state"], 900.)
    except SystemExit:
        if game.poll() is None:
            game.terminate()
        raise
    return time.monotonic() - began


def whole(path):
    """Whether the engine has finished writing this picture."""
    try:
        return path.read_bytes()[-12:] == b"\0\0\0\0IEND\xaeB`\x82"
    except OSError:
        return False


def send(run, verb, words):
    """One command of an agent, from the text to its effect."""
    line = request(verb, words)
    if verb == "shot":
        path = Path(line[1])
        path.parent.mkdir(parents=True, exist_ok=True)
        path.unlink(missing_ok=True)
        ask(run, line)
        end = time.monotonic() + 30
        while not whole(path):
            if time.monotonic() > end:
                raise SystemExit(f"The game did not write {path}")
            time.sleep(.05)
        return str(path)
    if verb == "wait":
        return ask(run, line, 60 + float(line[1]))[1]
    if verb == "stop":
        ask(run, line)
        end = time.monotonic() + 60
        while pid := alive(run):
            if time.monotonic() > end:
                host.end(pid, now=False)
                raise SystemExit("The game did not close by itself, so it was ended")
            time.sleep(.1)
        (run / "game.json").unlink(missing_ok=True)
        return "Closed"
    _, answer = ask(run, line)
    if verb == "skip":
        # Quest settles the hours one event at a time, a few ticks for each.
        end = time.monotonic() + 300
        while frame(run)["playClock"]["skipping"]:
            if time.monotonic() > end:
                raise SystemExit("The hours are still passing. Ask for the state again")
            ask(run, ["state"])
    return answer


class Quest:
    """The open game with the methods of deep_run.Quest, so that the bot can play it through its window."""

    # Its own clock runs between two presses.
    paced = True

    def __init__(self, run, album=None):
        self.run, self.album = run, album
        self.places, self.scenes, self.fresh = [], 0, False
        self.look()

    def take(self, words_, patience=60.):
        self.places, answer = ask(self.run, words_, patience)
        self.frame = frame(self.run)
        return answer

    def look(self):
        return self.take(["state"])

    def scene(self):
        """Whether a scene is on. It is one large button over the whole picture."""
        return [key for *_, key in self.places] == ["Enter"] and self.places[0][:2] == (WIDTH // 2, HEIGHT // 2)

    def asked(self):
        """Whether the window itself wants an answer. Quest knows nothing about it, so the frame does not tell.

        It asks before somebody is hired and before a long shot, and it tells a story after the last seal.
        """
        deep = (self.frame.get("panel") or {}).get("deep")
        keys = {key for *_, key in self.places}
        return bool(deep) and not deep["modal"] and not self.scene() and "Enter" in keys and keys <= {"Enter", "Escape"}

    def settle(self):
        """End a scene as an impatient player does, and say yes to whatever the window asks.

        The key that ends a scene means nothing to the Deep, in case the scene ends by itself just before.
        """
        for _ in range(100):
            if not (self.frame.get("panel") or {}).get("deep"):
                return
            if self.asked():
                # The answer counts only after a moment, so that a double press sends nobody away.
                self.take(["wait", ".5"])
                if self.asked():
                    self.take(["key", "Enter"])
            elif self.scene():
                self.scenes += 1
                self.take(["key", "x"])
            elif self.places:
                return
            else:
                # The picture is still changing, so nothing can be pressed yet.
                self.take(["wait", ".1"])
        raise SystemExit("The Deep offers nothing to press. " + describe(self.frame))

    def press(self, key):
        if self.fresh:
            self.look()
            self.fresh = False
        self.settle()
        if key.startswith("QuestPick:"):
            # Use the topmost match, like FScreen::Top. A crew card stays put while its owner walks.
            spot = next(((x, y) for x, y, act in reversed(self.places) if act == key), None)
            if not spot:
                raise SystemExit(f"Nothing in the picture acts as {key}. " + describe(self.frame))
            answer = self.take(["click", str(spot[0]), str(spot[1])])
        else:
            name = key[5:] if key.startswith("Text:") else key
            answer = self.take(["key", name])
            if not answer:
                # The window leaves a key to the system while somebody at this computer holds Command or Option.
                self.take(["wait", "2"])
                answer = self.take(["key", name])
        if not answer:
            raise SystemExit(f"{key} met nothing")
        if key in ("Enter", "Text:G"):
            self.look()
            if self.asked():
                self.settle()
        # A scene can begin a moment after the press that caused it.
        self.fresh = key == "Enter"
        return self.frame

    def step(self, count=1):
        self.take(["wait", f"{count * .1:g}"])
        return self.frame

    def skip(self, wanted="next"):
        self.take(["skip", wanted])
        while self.frame["playClock"]["skipping"]:
            self.look()
        self.fresh = True
        return self.frame

    def photograph(self, name):
        if self.album:
            # Long enough for the camera to arrive.
            self.take(["wait", "1.2"])
            send(self.run, "shot", [str(self.album / f"{name}.png")])


# What the panel says, for a reader without a picture


def span(seconds):
    minutes = (int(seconds) + 59) // 60
    return f"{minutes // 60} h {minutes % 60:02} m"


def words(entry):
    """A row, a card or a dialog of the panel on one line."""
    text = " | ".join(str(entry[k]) for k in ("name", "sub", "badge") if entry.get(k))
    return ("[x] " if entry.get("chosen") else "") + text


def describe(shown):
    """A compact text of the frame: the panel of the Deep, or whatever stands in its place."""
    clock = shown["playClock"]
    day = time.strftime("%Y-%m-%d %H:%M", time.gmtime(clock["now"] / 1000))
    following = clock["next"]
    lines = [f"Clock {day} UTC" + (f", next event {following['kind']} in {span(following['seconds'])}"
                                   if following else "")]
    panel = shown.get("panel") or {}
    deep = panel.get("deep")
    if not deep:
        decision = panel.get("decision")
        if decision:
            lines.append(f"The Deep is hidden by {decision['mode']}: {decision['title']}")
            lines += [f"  {h['key']}: {h['label']}" for h in decision.get("hints", [])]
        else:
            lines.append("The Deep is closed. The d key opens it" if not panel else
                         "Another panel is open: " + ", ".join(k for k, v in panel.items() if v))
        return "\n".join(lines)
    world = deep["world"]
    lines.append(f"{deep['mode']} (tab {deep['tab'] + 1} of {len(deep['tabs'])}: "
                 + ", ".join(f"{t['name']} {t['count']}" for t in deep["tabs"]) + ")")
    rank = f"{deep['guild']} (rank {deep['rank']}"
    if deep["guildCost"]:
        gate = "" if deep["guildGateMet"] else f" and layer {deep['guildGate']}"
        rank += f", next for {deep['guildCost']} marks{gate}"
    lines.append(f"{deep['marks']} marks, {rank}), roster {deep['rosterCount']}/{deep['rosterMax']}, "
                 f"{deep['ready']} ready, {deep['injured']} injured")
    goal = world["goal"]
    cleared = sum(l["cleared"] for l in world["layers"])
    lines.append(f"Frontier {deep['frontier']}, {cleared} layers cleared, Gateway "
                 f"{'open' if world['gateway'] else 'closed'}. Goal {goal['kind']} on layer {goal['layer']}: "
                 f"power {goal['power']} of {goal['need']}{', under way' if goal['underWay'] else ''}")
    lines.append(f"Missions {deep['active']}/{deep['capacity']}, {deep['reports']} reports waiting")
    for m in world["missions"]:
        build = f" {m['build']}" if m["build"] else ""
        lines.append(f"  {m['kind']}{build} on layer {m['layer']}, squad of {len(m['squad'])}, "
                     f"{span(m['remaining']) + ' left' if m['remaining'] else 'finished'}")
    if deep["flash"]:
        lines.append(f"Message: {deep['flash']}")
    modal = deep["modal"]
    if modal:
        lines.append(f"Dialog {modal['kind']}: {words(modal)}")
        lines += [f"  {s['label']}: {s['value']}" for s in [*modal["stats"], *modal["lines"]]]
        lines += [f"  {words(r)}" for r in modal["rows"]]
    lines.append("Rows")
    lines += [f"  {'>' if i == deep['selected'] else ' '} {words(r)}" for i, r in enumerate(deep["rows"])]
    detail = deep["detail"]
    lines.append(f"Selected {words(detail)}")
    if detail["body"]:
        lines.append(f"  {detail['body']}")
    lines += [f"  {s['label']}: {s['value']}" for s in [*detail["stats"], *detail["lines"]]]
    lines.append("Keys " + ", ".join(f"{h['key']} {h['label']}" for h in deep["hints"]))
    return "\n".join(lines)
