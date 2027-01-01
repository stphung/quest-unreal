#!/usr/bin/env python3
"""Compare the rendered roster and destination with the live session across hero switches."""

import math

import host
from check_controller import resume_hero, targets
from check_handoffs import sample
from playtest import ROOT, disposable, written


def idle_motion(poses):
    """Measure the rendered torso and both soles while the same kit stays equipped."""
    if any(p.gear != poses[0].gear for p in poses):
        raise ValueError("Equipment changed during the idle loop")

    def span(bone):
        return max(math.dist(a.joints[bone], b.joints[bone]) for a in poses for b in poses)

    chest, feet = span("Chest"), max(span("LeadFoot"), span("RearFoot"))
    if chest < .02 or feet > .25:
        raise ValueError(f"Idle needs a moving chest and planted boots, saw {chest:.3f} and {feet:.3f} cm")
    return chest, feet


def check(game):
    pictures = ROOT / "Saved/Screenshots" / host.EDITOR_FOLDER
    pictures.mkdir(parents=True, exist_ok=True)
    errors = []

    def picture(label, *expected):
        path = game.home / f"{label}.txt"
        game.send(["wait 0.7", f"scene {path}", f"shot {pictures / f'Roster-{label}.png'}"])
        actual = written(path).decode().splitlines()
        if actual[:len(expected)] != list(expected):
            errors.append(f"{label} expected {expected}, saw {actual}")

    def standing(label, hero="Aspen"):
        # The longest source loops after 10 seconds. Keep the original
        # field check separate from the planted roster check.
        roster = label != "Road"
        paths = [game.home / f"{label}{i}.txt" for i in range(25 if roster else 9)]
        game.send([order for path in paths for order in ("wait 0.45", f"scene {path}")])
        samples, poses = [], []
        for path in paths:
            lines = written(path).decode().splitlines()
            if lines[1:3] != [hero, "clear"] or not lines[-1].startswith("posture "):
                errors.append(f"{path.stem} lost {hero}'s standing pose, saw {lines}")
                return
            if roster:
                poses.append(sample(lines, hero, "-", 0))
            neck, head = map(float, lines[-1].split()[1:])
            samples.append((neck, head))
        if roster:
            chest, feet = idle_motion(poses)
            print(f"{label} {hero} chest travel {chest:.3f} cm, boot drift {feet:.3f} cm")
        if hero != "Aspen":
            return
        for joint, values, limit in zip(("neck", "head"), zip(*samples), (2.5, 3.)):
            span = f"{label} Aspen's {joint} offset from her hips ranges from {min(values):.2f} to {max(values):.2f} cm"
            print(span)
            if not all(abs(value) < limit for value in values):
                errors.append(f"{span}, expected within {limit:g} cm")

    def roster():
        lobby = game.frame()["panel"]["lobby"]
        assert lobby["page"] == "heroes", lobby
        return lobby

    def select(name):
        # Saves can reorder the two rows even though the cursor stays put.
        lobby = roster()
        row = [h["name"] for h in lobby["heroes"]].index(name)
        if row != lobby["cursor"]:
            game.send(["key Up" if row < lobby["cursor"] else "key Down"])
        assert roster()["cursor"] == row

    def change():
        game.send(["press Menu:Open", "press Menu:Row:3"])
        roster()

    def play(name, new=False):
        select(name)
        game.send(["key Enter"])
        if new:
            game.skip_opening()
        frame = game.frame()
        if not new:
            frame = resume_hero(game, name, frame)
        assert frame["hero"] == name and not frame["panel"], frame["panel"]

    def dungeon(size, title, mesh):
        assert not game.frame()["panel"]
        game.send([f"send Debug:Do:dungeon:{size}", "wait 2"])
        assert game.frame()["dungeon"]["name"] == title
        picture(title.split()[0], "1 1 2", mesh, "clear", title)

    def journey(label, step):
        entry = game.frame()["journal"]["objective"]
        assert entry["goal"] == "Reach the Dark Forest" and entry["step"] == step, entry
        assert entry["automatic"] and not entry["playerStep"], entry
        # Journey remains reachable from the shortcut after a prompt fades.
        assert "Text:j" in targets(game)
        game.send(["press Text:j", "wait 0.6"])
        assert "JourneyNote:1" in targets(game)
        game.send([f"shot {pictures / f'Roster-Journey{label}.png'}", "key Up"])
        history = targets(game)
        assert "JourneyNote:0" in history and "JourneyNote:1" not in history, history
        game.send(["key Down", "press JourneyNote:1", "key Escape", "wait 0.6"])
        assert "JourneyNote:" not in targets(game)

    game.send(["type Nia", "key Right", "wait 0.7"])
    standing("Create")
    game.send(["key Enter"])
    play("Nia", new=True)
    # Let the ordinary clock bring an opponent, then hold both saves steady.
    game.send(["wait 1"])
    assert not game.frame()["panel"] and game.frame()["enemy"]
    game.send(["send Debug:Do:speed:0"])
    assert game.frame()["debug"]["speed"] == "Paused"
    picture("Field", "1 1 0", "Aspen", "enemy")
    journey("Field", "Exploring Sunny Fields")
    change()
    picture("AfterFight", "1 1 0", "Aspen", "clear")
    standing("Roster")
    play("Nia")
    # Clearing the encounter while paused lets her settle without
    # starting another fight or changing the hero's weapon.
    game.send(["send Debug:Do:speed:0", "send Debug:Do:foe", "wait 2"])
    standing("Road")
    dungeon(0, "Small Dungeon", "Aspen")
    journey("Dungeon", "Exploring the Small Dungeon")
    change()
    game.send(["key N", "type Orin", "wait 0.7"])
    standing("New", "Rowan")
    game.send(["key Enter"])
    select("Orin")
    preview = ("1 1 0", "Rowan", "clear")
    picture("Selected", *preview)
    standing("Selected", "Rowan")
    for key, name in (("key W", "Wiki"), ("send Text:!", "Report")):
        game.send([key])
        assert game.frame()["panel"]["decision"]["mode"] == "BrowserLink"
        picture(name, *preview)
        game.send(["key Escape"])
        lobby = roster()
        assert lobby["heroes"][lobby["cursor"]]["name"] == "Orin"
        picture("After" + name, *preview)

    game.send(["key A"])
    assert game.frame()["panel"]["achievements"]["lobby"]
    picture("Achievements", *preview)
    game.send(["key Escape"])
    play("Orin", new=True)
    dungeon(4, "Legendary Dungeon", "Rowan")
    # Both saves are in the same subzone. Only the dungeon sizes differ.
    for hero, mesh, title in (("Nia", "Aspen", "Small Dungeon"), ("Orin", "Rowan", "Legendary Dungeon")):
        change()
        play(hero)
        assert game.frame()["dungeon"]["name"] == title
        picture(hero, "1 1 2", mesh, "clear", title)
    game.send(["key W"])
    assert game.frame()["panel"]["decision"]["mode"] == "BrowserLink"
    picture("FieldWiki", "1 1 2", "Rowan", "clear", "Legendary Dungeon")
    game.send(["key Escape"])
    # Leaving the pier through the menu must also skip the journey home.
    assert not game.frame()["panel"]
    game.send(["send Debug:Do:fish", "wait 5"])
    assert game.frame()["fish"]
    picture("Fishing", "1 1 1", "Rowan", "clear")
    journey("Fishing", "Fishing at " + game.frame()["fish"]["spot"])
    change()
    select("Nia")
    picture("AfterFishing", "1 1 0", "Aspen", "clear")
    assert not errors, "\n".join(errors)


if __name__ == "__main__":
    with disposable("Roster-") as game:
        game.start(False, ["-QuestSceneAudit"])
        check(game)
    print("Roster, overlays and both dungeon titles passed")
