#!/usr/bin/env python3
"""Exercise keyboard shortcuts and Quit in the live viewport with a disposable hero."""
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import time

import host
from check_controller import bindings, pad
from playtest import Game, ROOT, written


def targets(game):
    path = game.home / "targets.txt"
    game.send([f"targets {path}"])
    return written(path).decode().splitlines()


def shot(game, name):
    folder = ROOT / "Saved/Screenshots" / host.EDITOR_FOLDER
    folder.mkdir(parents=True, exist_ok=True)
    game.send([f"shot {folder / f'Quit-{name}.png'}"])


def award(game):
    # Wait for Quest to award the first boss or the last boss of the zone.
    until = time.monotonic() + 150
    while time.monotonic() < until:
        panel = game.frame()["panel"]
        if panel:
            assert panel["decision"]["mode"] == "AchievementUnlocked", panel
            game.send(["wait 0.2"])
            return
        time.sleep(.2)
    raise AssertionError("No boss achievement")


def confirm(game, order):
    game.send([order])
    assert game.process.wait(timeout=30) == 0, "Quest did not exit cleanly"


def check_shortcuts(game):
    def prompts(*orders, listening=False):
        game.send(list(orders))
        buttons = [t.split()[-1] for t in targets(game) if "Menu:Row:" not in t]
        assert buttons == (["Escape"] if listening else ["Enter", "Text:r", "Escape"]), (orders, buttons)

    prompts("send Menu:Open", "press Menu:Row:1", "press Menu:Tab:3", "press Menu:Row:3")
    prompts("key Enter", listening=True)
    shot(game, "Listening")
    prompts("key Escape")
    shot(game, "Shortcuts")

    # Refusing F1 must leave Confirm on Enter and allow another change.
    prompts("press Menu:Row:12", "key F1")
    shot(game, "Refused")
    prompts("key Enter", listening=True)
    prompts("key Escape")

    # Give Hero the Enter key. Its old key must now start a change.
    prompts("press Menu:Row:0", "key Enter")
    prompts("key C", listening=True)
    prompts("press Escape")
    prompts("key R")  # Restore the standard keys.
    prompts("key Enter", listening=True)
    prompts("key Escape")

    # R can itself become Confirm. The reset button still restores Enter.
    prompts("press Menu:Row:12", "key R")
    prompts("key R", listening=True)
    prompts("key Escape", "press Text:r")
    prompts("key Enter", listening=True)
    prompts("key Escape")
    game.send(["key Escape"])
    assert any(t.endswith("Menu:Tab:0") for t in targets(game))
    game.send(["key Escape", "key Escape"])


def check(game):
    game.start(False, [])
    check_shortcuts(game)
    game.send(["type Nia", "key Enter", "key Enter", "send Debug:Do:immortal",
               "send Debug:Do:onehit", "send Debug:Do:boss", "key Escape",
               "key Up", "key Up", "point 1100 603"])
    before = targets(game)
    assert any(t.endswith("Menu:Row:5") for t in before), before
    shot(game, "Menu")
    award(game)
    shot(game, "Award")
    after = targets(game)
    assert before == after, (before, after)
    # The selection and pointer were both on Report an issue. One step down should still reach Quit.
    game.send(["key Down", "key Enter"])
    prompt = targets(game)
    assert [t.split()[-1] for t in prompt] == ["Enter", "Escape"], prompt
    game.send(["press Escape"])
    assert targets(game) == before
    # Clicking the same spot again or pressing Space must not confirm.
    game.send(["press Menu:Row:5", "click 1215 687", "key SpaceBar", "send Quit"])
    assert targets(game) == prompt
    # Picking up a controller on the question only changes the prompts.
    game.send(pad("A"))
    assert bindings(game)["Gamepad_FaceButton_Right"] == "Escape"
    game.send(pad("B"))
    assert any(t.endswith("Menu:Row:5") for t in targets(game))
    # A single held Confirm opens the question and cannot also accept it.
    game.send([f"input 0 Xbox Gamepad_FaceButton_Bottom {event}"
               for event in ("press", "repeat", "press", "release")])
    assert bindings(game)["Gamepad_FaceButton_Bottom"] == "Enter"
    game.send(["key Enter"])
    assert targets(game) == prompt
    game.send(["key Escape", "key Escape"])
    assert game.frame()["panel"]["decision"]["mode"] == "AchievementUnlocked"
    # Reopening over the award should now use the shorter panel menu.
    award_targets = targets(game)
    game.send(["send Menu:Open", "send Menu:Row:5"])
    rows = [t.split()[-1] for t in targets(game) if "Menu:Row:" in t]
    assert rows == [f"Menu:Row:{i}" for i in range(5)], rows
    game.send(["key Enter"])
    assert targets(game) == award_targets
    assert game.frame()["panel"]["decision"]["mode"] == "AchievementUnlocked"
    game.send(["key Enter", "send Debug:Do:invite", "send Debug:Do:boss.last",
               "press Menu:Open", "press Menu:Row:5"])
    invitations = game.frame()["journal"]["challenges"]
    assert invitations > 0
    award(game)
    assert targets(game) == prompt
    shot(game, "Challenges")
    # Simulate a second writer before the final save. Keep both the live
    # hero and the other file intact until the conflict is resolved.
    save = game.home / "Saved/QuestProfiles/nia.json"
    conflict = save.with_name("other.json")
    conflict.write_bytes(b"{}")
    game.send(pad("A", "A"))
    assert game.frame()["saveWarning"]
    shot(game, "Controller")
    game.send(["key Enter", "key Enter"])
    assert game.frame()["saveWarning"] and targets(game) == prompt
    assert conflict.read_bytes() == b"{}"
    shot(game, "Failed")
    conflict.unlink()
    played = game.frame()["journal"]["time"]
    confirm(game, "press Enter")

    hero = json.loads(save.read_bytes())
    assert hero["play_time_seconds"] >= played > 0
    game.start(False, [])
    game.send(["key Enter"])
    frame = game.frame()
    assert frame["hero"] == "Nia" and frame["journal"]["time"] >= played
    assert frame["journal"]["challenges"] < invitations
    # A cold editor launch can take long enough to earn offline XP.
    if frame["panel"]:
        assert frame["panel"]["decision"]["mode"] == "OfflineWelcome", frame["panel"]
        print("Acknowledging time away after restart")
        game.send(["key Enter"])
    game.send(["key Escape", "key Up", "key Enter"])
    reopened = targets(game)
    assert reopened == prompt, reopened
    confirm(game, "key Enter")
    assert json.loads(save.read_bytes())["character_id"] == hero["character_id"]


deck = ROOT / "Saved/Playtests"
deck.mkdir(parents=True, exist_ok=True)
with TemporaryDirectory(prefix="Quit-", dir=deck) as account:
    game = Game(Path(account).name)
    try:
        check(game)
    finally:
        if game.running():
            game.stop()
print("Quit kept the menu stable, cancelled, saved and reopened the hero")
