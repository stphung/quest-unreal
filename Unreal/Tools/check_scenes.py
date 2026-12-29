#!/usr/bin/env python3
"""Prove that a review can hold any second of every cinematic, however long its set takes to make.

A set takes a second on one computer and most of a minute on another. An order that did not wait
for it once took a picture of the road, and the next order stopped the game.
"""
from pathlib import Path
import re

from playtest import Game, ROOT


def check_palm(lines):
    """Distance to the scene's palm target while the hero holds the reach."""
    misses = [float(d) for d in re.findall(r"Quest hands left eased [-0-9.]+ missed ([0-9.]+)", lines)]
    assert misses, "No left hand readings in Haven"
    assert max(misses) <= .5, f"Haven at 12.4 s missed the left palm target by {max(misses):.1f} cm"
    print(f"Haven at 12.4 s: {len(misses)} left palm readings within {max(misses):.1f} cm")


names = [name for path in sorted((ROOT / "Source/Quest").glob("*.cpp"))
         for name in re.findall(r'^static const Billing \w+\(TEXT\("(\w+)"\)', path.read_text(encoding="utf-8"), re.M)]
assert names, "No file has a Cinema::Billing"
game = Game("SceneCheck")
if game.running():
    game.stop()
game.start(False, ["-QuestHands"])
try:
    log = Path(game.running()["folder"]) / "game.log"
    for name in names:
        # Two moments with nothing between them, so that the second finds the first still being made.
        game.send([f"film {name} 1"])
        game.send([f"film {name} 2"], timeout=300)
        game.send(["wait 0.5"], timeout=300)
        assert f"Quest scene {name} set up" in log.read_text(errors="replace"), f"{name} was not up when its moment was"
        if name == "Haven":
            # The taller shoulder and shorter arm must still put the hand on its mark.
            game.send(["film Haven 12.4", "wait 1"], timeout=300)
            start = log.stat().st_size
            game.send(["wait 1"])
            with log.open("rb") as stream:
                stream.seek(start)
                check_palm(stream.read().decode(errors="replace"))
        game.send(["key Escape", "wait 2"])
finally:
    game.stop()
print(f"Held a moment of {len(names)} scenes: {', '.join(names)}")
