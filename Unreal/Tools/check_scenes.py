#!/usr/bin/env python3
"""Prove that a review can hold any second of every cinematic, however long its set takes to make,
and that a player can pause one, change its volume, and still get it after the game was closed.

A set takes a second on one computer and most of a minute on another. An order that did not wait
for it once took a picture of the road, and the next order stopped the game.
"""
from pathlib import Path
import re
from tempfile import TemporaryDirectory
import time

import host
from playtest import Game, ROOT, disposable, written


# A second of a scene in which one hand has to be where the scene needs it.
CONTACTS = {"Haven": (12.4, "left"), "FirstPrestige": (9.3, "right"), "LastBoss": (9.5, "right"),
            "Leviathan": (7., "left"), "Stormbreaker": (7.3, "left")}


def check_palm(lines, name, second, hand):
    """Distance to the scene's palm target while the hero holds the reach."""
    misses = [float(d) for d in re.findall(rf"Quest hands {hand} eased [-0-9.]+ missed ([0-9.]+)", lines)]
    assert misses, f"No {hand} hand readings in {name}"
    assert max(misses) <= .5, f"{name} at {second} s missed the {hand} palm target by {max(misses):.1f} cm"
    print(f"{name} at {second} s: {len(misses)} {hand} palm readings within {max(misses):.1f} cm")


def hold_contact(game, name, duration=1):
    # Read only the current hold, after the actor has reached the mark.
    second, hand = CONTACTS[name]
    game.send([f"film {name} {second}", "wait 1"], timeout=300)
    log = Path(game.running()["folder"]) / "game.log"
    start = log.stat().st_size
    game.send([f"wait {duration}"])
    with log.open("rb") as stream:
        stream.seek(start)
        check_palm(stream.read().decode(errors="replace"), name, second, hand)


def check_sword():
    """The narrower shoulders put the right hand farther from the hilt.
    Hold the kneeling reach through both ends of the breathing cycle."""
    with disposable("Sword-") as game:
        game.start(False, ["-QuestHands"])
        game.send(["type Nia", "key Right", "key Enter", "key Enter"])
        game.skip_opening()
        pose = game.home / "kneeling.txt"
        game.send(["send Debug:Do:speed:0", "film FirstPrestige 1", "wait 0.5", f"scene {pose}"], timeout=300)
        assert written(pose).decode().splitlines()[1] == "Aspen", "Wrong hero kneeling"
        hold_contact(game, "FirstPrestige", duration=7)


def said(game, text, limit=120):
    """Wait until this run of the game has written a line."""
    log, end = Path(game.running()["folder"]) / "game.log", time.monotonic() + limit
    while text not in log.read_text(errors="replace"):
        assert game.running() and time.monotonic() < end, f"The game never wrote: {text}"
        time.sleep(.2)


def check_player(settings):
    """The Haven as a player meets it. Settings of its own, because the game must remember."""
    def owed():
        found = re.search(r"^Scenes [^=\n]*=(.*)$", settings.read_text(encoding="utf-8"), re.M)
        return found and found[1]

    game = Game("ScenePlayer")
    game.start(False, [], settings)
    try:
        if game.frame()["panel"]["lobby"]["page"] == "create":
            game.send(["type Nia", "key Enter"])
        game.send(["key Enter", "wait 1"])
        game.do(["jump.haven", "wait 1", "skip.find"])
        said(game, "Quest scene Haven set up")
        # Pause. The scene stands still and Quest goes on.
        game.send(["wait 1", "key SpaceBar", "key Left", "wait 0.2"])
        said(game, "Quest scene Haven paused at", 5)
        before = game.frame()["journal"]["time"]
        game.send(["wait 2.5"])
        assert game.frame()["journal"]["time"] > before, "Quest stopped with the scene"
        game.send(["key SpaceBar", "wait 0.5"])
        text = (Path(game.running()["folder"]) / "game.log").read_text(errors="replace")
        paused, resumed = (float(re.search(rf"Haven {word} at ([0-9.]+) s", text)[1]) for word in ("paused", "went on"))
        assert paused == resumed, f"The scene moved from {paused} to {resumed} s in a pause"
        assert "FilmVolume=95" in settings.read_text(encoding="utf-8"), "The volume did not change during the scene"
        # The game goes away in the middle of the scene.
        assert owed() == "Haven", "The scene was not noted before it was seen"
        host.end(game.running()["pid"])
        while game.running():
            time.sleep(.1)
        game.start(False, [], settings)
        game.send(["key Enter"])
        said(game, "Quest scene Haven set up")
        game.send(["wait 1", "key Escape", "wait 1"])
        assert owed() == "", "The scene would play again although it was skipped"
    finally:
        game.stop()
    print(f"Haven paused at {paused} s, went on, and came back after the game was closed")


def scene_names(source):
    """Review every theater billing, plus the debug-only Walk study."""
    # FirstAscension registers inside an anonymous namespace without 'static'.
    billing = re.compile(r'^\s*(?:static\s+)?const\s+Billing\s+\w+\s*\(\s*TEXT\("(\w+)"\)\s*,', re.M)
    names = []
    for path in sorted(source.glob("*.cpp")):
        code = re.sub(r'/\*.*?\*/', ' ', path.read_text(encoding="utf-8"), flags=re.S)
        names.extend(billing.findall(code))
    return names


def check_scene(name, lines):
    assert f"Quest scene {name} set up" in lines, f"{name} was not up when its moment was"
    # The offscreen game still makes the full score (or first streaming
    # block) even though the silent editor preview only needs the set.
    samples = re.search(rf"Quest scene {re.escape(name)} made in [\d.]+ s with (\d+) audio samples", lines)
    assert samples and int(samples[1]) > 0 and int(samples[1]) % 2 == 0, f"{name} has no complete stereo audio"


def main():
    names = scene_names(ROOT / "Source/Quest")
    assert names, "No file has a Cinema::Billing"
    game = Game("SceneCheck")
    if game.running():
        game.stop()
    game.start(False, ["-QuestHands"])
    try:
        log = Path(game.running()["folder"]) / "game.log"
        for name in names:
            # Two moments with nothing between them, so that the second finds the first still being made.
            start = log.stat().st_size
            game.send([f"film {name} 1"])
            game.send([f"film {name} 2"], timeout=300)
            game.send(["wait 0.5"], timeout=300)
            with log.open("rb") as stream:
                stream.seek(start)
                check_scene(name, stream.read().decode(errors="replace"))
            if name in CONTACTS:
                hold_contact(game, name)
            game.send(["key Escape", "wait-scene"])
    finally:
        game.stop()
    print(f"Held a moment of {len(names)} scenes: {', '.join(names)}")
    check_sword()
    with TemporaryDirectory(prefix="quest-scenes-") as folder:
        settings = Path(folder) / "Settings.ini"
        settings.touch()
        check_player(settings)


if __name__ == "__main__":
    main()
