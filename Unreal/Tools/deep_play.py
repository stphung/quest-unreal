#!/usr/bin/env python3
"""Play the Deep from its discovery to the end, in a test account whose hours can be skipped.

  deep_play.py prepare --from L12    an isolated copy of a checkpoint
  deep_play.py bot                   a program plays it all, without Unreal
  deep_play.py play                  you play it, in a window. ] skips to the next event
  deep_play.py agent start           an agent plays the same game without a window
  deep_play.py agent click 800 450   see agent --help for the other commands
"""
from __future__ import annotations

import argparse
from contextlib import contextmanager
import json
from pathlib import Path
import subprocess
import time

import deep_bot
import deep_run
import deep_window

ROOT = Path(__file__).resolve().parents[1]
FRAMES = ROOT / "Saved/ArtReview/deep-frames"

# The stills that a full run has to leave behind.
WANTED = (
    "first-visit", *(f"l{layer:02}-{tab}" for layer in deep_bot.TOURS for tab in deep_bot.TABS),
    "l01-squad-full", *(f"active-{n}" for n in range(1, 5)),
    *(f"{stage}-{build}" for stage in ("building-underway", "report-built", "layer-with")
      for build in ("supply-cache", "outpost", "watchtower", "bridge")),
    "report-success", "report-partial-success", "report-failure", "report-with-loss", "report-with-injury",
    "report-breakthrough-l02", *(f"report-breakthrough-l{layer:02}" for layer in deep_bot.CORES),
    "report-gateway-open", "promotion-prompt", "guild-rank-2-available", "broke", "empty-roster-roster",
    "covered-by-sleep",
)
TROUBLE = ("empty-roster-recruit", "report-failure", "report-with-loss", "report-with-injury")


def prepare(args):
    run = deep_run.prepare(args.start, args.name, args.checkpoints, args.replace)
    saved = json.loads((run / deep_run.MARK).read_text())
    print(f"{run}\nCopied from {saved['checkpoint']}")


def verdict(run):
    """What the save itself says about the end of the Deep."""
    deep = json.loads((run / "Saved/QuestProfiles/deep.json").read_bytes())["persistent"]
    cores = sorted(deep["power_core_last_granted"])
    return deep["gateway_opened"], cores, deep["fracture_zone_cap"]


@contextmanager
def windowed(run, camera):
    """The real game without a window, played through its keys and buttons, with pictures of what it shows."""
    deep_window.start(run, rate=60)
    try:
        quest = deep_window.Quest(run, run / "Pictures")
        camera.photograph = quest.photograph
        yield quest
        print(f"Ended {quest.scenes} scenes with a key. Pictures in {quest.album}", flush=True)
    finally:
        if deep_window.alive(run):
            deep_window.send(run, "stop", [])


def afresh(args, start, name):
    """The bot starts its own runs over. A run that somebody else has played needs --replace."""
    return deep_run.prepare(start, name, args.checkpoints, args.replace or deep_run.player(name) == "bot", "bot")


def bot(args):
    began = time.monotonic()
    # The game itself draws the stills of a run through its window.
    folder = None if args.no_frames or args.window else args.frames
    if folder == FRAMES:
        for old in folder.glob("*.json"):
            old.unlink()
    camera = deep_bot.Camera(folder)
    lines = []

    def say(text=""):
        lines.append(text)
        print(text, flush=True)

    run = afresh(args, args.start, args.name)
    with (windowed(run, camera) if args.window else deep_run.session(run)) as quest:
        player = deep_bot.Player(quest, args.mouse)
        hero = deep_bot.Bot(player, camera, args.style, say)
        done = hero.play(args.until, args.days)
    gateway, cores, cap = verdict(run)
    say()
    lines.extend(deep_bot.table(hero.log))
    print("\n".join(deep_bot.table(hero.log)))
    say()
    say(f"{'Finished' if done else 'NOT FINISHED'} with {player.presses} keys. Gateway "
        f"{'open' if gateway else 'closed'}, {len(cores)} of 6 power cores, zones open up to {cap}")
    say(f"Dead ends: {len(hero.log.places)}")
    for place in hero.log.places:
        say("  " + place)
    say("Shown in the Deep: " + ", ".join(f"{k} {n}" for k, n in hero.log.modals.items()))
    say("Shown in place of the Deep while it was open: " + (", ".join(player.covered) or "nothing"))
    for moment in hero.log.after:
        say(f"  After {moment['after']}, once the Deep was closed: {', '.join(moment['once closed']) or 'nothing'}")
    if folder and args.until >= deep_bot.LAST:
        trouble(args, camera, say)
        missing = [name for name in WANTED if name not in camera.taken]
        say(f"{len(camera.taken)} frames in {folder}")
        if missing:
            say("No frame of " + ", ".join(missing))
    say(f"Took {time.monotonic() - began:.0f} s")
    (run / "report.txt").write_text("\n".join(lines) + "\n")
    if not done:
        raise SystemExit(1)


def trouble(args, camera, say):
    """A second account, played badly, for the frames that a good player never sees."""
    run = afresh(args, "L12", f"{args.name}-trouble")
    with deep_run.session(run) as quest:
        player = deep_bot.Player(quest)
        hero = deep_bot.Bot(player, camera, "reckless", lambda _: None)
        hero.toured = set(deep_bot.TOURS)
        hero.play(deep_bot.LAST, 60, TROUBLE)
        player.open()
        quest.press("PlayClock:sleep")
        player.watch()
        camera.shoot("covered-by-sleep", quest.frame)
        shown = player.what()
        back = player.press("Enter")
    total = sum((c for c in hero.log.layers.values()), start=deep_bot.Counter())
    say(f"A reckless warband sent {total['missions']} missions: {total['Failure']} failed, {total['lost']} people were "
        f"lost, {len(hero.log.places)} dead ends")
    say(f"When the computer sleeps while the Deep is open, {shown} takes its place. "
        f"Enter {'brings the Deep back' if back else 'does not bring the Deep back'}")


def named(kind, start):
    """Each beginning has a run of its own, so that none starts over another."""
    return kind if start == "fresh" else f"{kind}-{start}"


def opened(args, kind):
    """The run to play: the one from last time, or a new one."""
    run = deep_run.folder(args.name or named(kind, args.start))
    if run.exists() and not args.replace:
        begun = json.loads((deep_run.confined(run) / deep_run.MARK).read_text())["from"]
        if begun != args.start:
            raise SystemExit(f"{run.name} began at {begun}. Choose another --name, or start over with --replace")
        print(f"Going on with {run.name}. Add --replace to start over from {begun}", flush=True)
        return run
    return deep_run.prepare(args.start, run.name[5:], args.checkpoints, args.replace)


def play(args):
    run = opened(args, "play")
    print("Press D to open the Deep, and ] to skip to the next event. Nothing here touches your own heroes",
          flush=True)
    game = deep_window.launch(run, person=True)
    try:
        code = game.wait()
    except KeyboardInterrupt:
        game.terminate()
        code = game.wait()
    (run / "game.json").unlink(missing_ok=True)
    if code:
        raise SystemExit(deep_window.failure(run))
    print(f"Saved in {run}. The same command goes on from here")


ORDERS = """\
commands:
  start [--from PLACE]    open the game, about half a minute
  state                   what the panel of the Deep says, as text
  shot PATH.png           the picture, 1600 x 900, with the interface
  click X Y               press the left button at that place of the picture
  doubleclick X Y, rightclick X Y
  move X Y                only point there, for whatever reacts to the pointer
  wheel STEPS             scroll where the pointer is, -1 for one step down
  key NAME [NAME...]      Enter, Escape, Up, Down, Left, Right, Tab, space, or a character such as d, g, p or ?
                          Several names fall into one picture, as they do when the computer is slow
  wait SECONDS            let the game run, for example through a scene
  skip [HOURS]            let hours pass, up to the next event unless a number is given
  stop                    save and close the game

Each command returns once the game has applied it and drawn the result. click and
key print what the press became, or that it met nothing. A game that hears nothing
for an hour closes by itself."""


def agent(args):
    if args.order == "start":
        if args.words:
            raise SystemExit("Usage: agent start [--from PLACE]")
        run = opened(args, "agent")
        took = deep_window.start(run)
        print(f"{run.name} is open after {took:.0f} s")
        print(deep_window.describe(deep_window.frame(run)))
        return
    if args.name:
        run = deep_run.confined(deep_run.folder(args.name))
        if not deep_window.alive(run):
            raise SystemExit(f"{run.name} is not open. Use agent start --name {args.name}")
    else:
        runs = deep_window.running()
        if len(runs) != 1:
            raise SystemExit("Name one with --name: " + ", ".join(r.name[5:] for r in runs) if runs else
                             "No game is open. Use agent start")
        run = runs[0]
    answer = deep_window.send(run, args.order, args.words)
    if args.order in ("click", "doubleclick", "rightclick", "key"):
        answer = f"Pressed {answer}" if answer else "The press met nothing"
    if args.order in ("state", "skip"):
        answer = deep_window.describe(deep_window.frame(run))
    if answer:
        print(answer)


def parser():
    top = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = top.add_subparsers(dest="command", required=True)

    def add(name, run, text, start, title):
        command = commands.add_parser(name, help=text, description=text)
        command.add_argument("--from", dest="start", default=start, metavar="PLACE",
                             help="L11 begins with the seal of layer 11 just broken, so the core of layer 12 is next. "
                                  f"Also gateway, fresh or the tick of a checkpoint (default {start})")
        command.add_argument("--name", default=title, help="the run is kept in Saved/Playtests/deep-NAME")
        command.add_argument("--checkpoints", type=Path, action="append", metavar="FOLDER",
                             help="a folder with run-* folders from ascent.py")
        command.set_defaults(run=run)
        return command

    command = add("prepare", prepare, "make an isolated account from a checkpoint", "fresh", None)
    command.add_argument("--replace", action="store_true", help="start over if the run exists")

    command = add("bot", bot, "let a program play it with real keys, without Unreal", "fresh", "bot")
    command.add_argument("--style", choices=("careful", "single", "reckless"), default="careful")
    command.add_argument("--until", type=int, default=deep_bot.LAST, metavar="LAYER")
    command.add_argument("--days", type=int, default=1000, help="give up after this many days in the game")
    command.add_argument("--mouse", action="store_true", help="click the tabs and rows instead of walking to them")
    command.add_argument("--window", action="store_true",
                         help="play the real game in Unreal instead of the library alone, and photograph it")
    command.add_argument("--frames", type=Path, default=FRAMES, metavar="FOLDER")
    command.add_argument("--no-frames", action="store_true")
    command.add_argument("--replace", action="store_true", help="start over a run that somebody else has played")

    command = add("play", play, "play it yourself, in a window", "fresh", None)
    command.add_argument("--replace", action="store_true", help="start over instead of going on")

    command = add("agent", agent, "let an agent play the real game without a window", "fresh", None)
    command.add_argument("--replace", action="store_true", help="start over instead of going on")
    command.add_argument("order", metavar="COMMAND", choices=("start", "state", "shot", "click", "doubleclick",
                                                              "rightclick", "move", "wheel", "key", "wait", "skip",
                                                              "stop"))
    command.add_argument("words", nargs="*")
    command.formatter_class = argparse.RawDescriptionHelpFormatter
    command.epilog = ORDERS
    return top


def main():
    args = parser().parse_args()
    try:
        args.run(args)
    except subprocess.CalledProcessError as error:
        raise SystemExit(f"{error.cmd[0]} failed. See above")


if __name__ == "__main__":
    main()
