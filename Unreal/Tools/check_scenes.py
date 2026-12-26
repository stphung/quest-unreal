#!/usr/bin/env python3
"""Prove that a review can hold any second of every cinematic, however long its set takes to make.

A set takes a second on one computer and most of a minute on another. An order that did not wait
for it once took a picture of the road, and the next order stopped the game.
"""
from pathlib import Path
import re

from playtest import Game, ROOT

names = [name for path in sorted((ROOT / "Source/Quest").glob("*.cpp"))
         for name in re.findall(r'^static const Billing \w+\(TEXT\("(\w+)"\)', path.read_text(encoding="utf-8"), re.M)]
assert names, "No file has a Cinema::Billing"
game = Game("SceneCheck")
if game.running():
    game.stop()
game.start(False, [])
try:
    log = Path(game.running()["folder"]) / "game.log"
    for name in names:
        # Two moments with nothing between them, so that the second finds the first still being made.
        game.send([f"film {name} 1"])
        game.send([f"film {name} 2"], timeout=300)
        game.send(["wait 0.5"], timeout=300)
        assert f"Quest scene {name} set up" in log.read_text(errors="replace"), f"{name} was not up when its moment was"
        game.send(["key Escape", "wait 2"])
finally:
    game.stop()
print(f"Held a moment of {len(names)} scenes: {', '.join(names)}")
