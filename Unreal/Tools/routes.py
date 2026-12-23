"""Unedited travel and room references from live Act I ticks.

Run with record.py --routes. The session is disposable. No save or numbers
are injected. Keep the old snapshots until a full new clip is available.
"""
from collections import deque
import json


def chamber(dungeon):
    x, y = dungeon["player"]
    rooms = {(i, j): (state, kind, doors) for i, j, state, kind, doors in dungeon["rooms"]}
    state, kind, doors = rooms[x, y]
    boss_route = any(
        door and rooms[x + dx, y + dy][1] == "Boss"
        for door, (dx, dy) in zip(doors, ((0, -1), (1, 0), (0, 1), (-1, 0)))
    )
    return state == "Cleared", kind, boss_route


def record(quest, output):
    shots = {}
    saved = set()
    target = {"Entrance", "Combat", "Treasure", "TreasureReturn", "Elite", "EliteKey",
              "Boss", "BossRouteLocked", "BossRouteOpen"}
    bridges = {"ApproachMoonlitBay", "ApproachWhisperingFalls", "LeaveWater",
               "ArrivalDungeon", "LeaveDungeon", "EnterTreasure", "WinKey", "EnterBoss"}

    def still(name, state):
        if name in shots:
            return
        shots[name] = state
        (output / "RouteRooms.json").write_text(json.dumps(shots))
        print("Room", name, state["dungeon"]["name"], state["enemy"], flush=True)

    for _ in range(6):
        past = deque(maxlen=12)
        pending = {}
        handle = quest.quest_start()
        if not handle:
            raise RuntimeError("Could not initialize a disposable session")
        try:
            for _ in range(32000):
                now = json.loads(quest.quest_step(handle))
                if now["panel"]:
                    quest.quest_input(handle, b"Enter", 0)
                    pending.clear()
                    past.clear()
                    continue
                old = past[-1] if past else now
                was = old["dungeon"]
                dungeon = now["dungeon"]
                names = []
                if not old["fish"] and now["fish"]:
                    names.append("Approach" + now["fish"]["spot"].replace(" ", ""))
                if old["fish"] and not now["fish"]:
                    names.append("LeaveWater")
                if was and not dungeon:
                    names.append("LeaveDungeon")
                if dungeon:
                    returning, room, by_boss = chamber(dungeon)
                    if room in ("Entrance", "Treasure") or now["enemy"]:
                        still(room + ("Return" if returning else ""), now)
                    elif room == "Elite" and dungeon["key"]:
                        still("EliteKey", now)
                    if by_boss and room == "Combat":
                        still("BossRouteOpen" if dungeon["key"] else "BossRouteLocked", now)
                    if not was:
                        names.append("ArrivalDungeon")
                    elif was["player"] != dungeon["player"]:
                        if not returning:
                            names.append("Enter" + room)
                    elif dungeon["key"] and not was["key"]:
                        names.append("WinKey")
                if len(past) == past.maxlen:
                    for name in names:
                        if name not in saved and name not in pending:
                            pending[name] = list(past)
                for name, seq in list(pending.items()):
                    seq.append(now)
                    if len(seq) == 65:
                        (output / (name + ".json")).write_text(json.dumps(dict(enumerate(seq))))
                        saved.add(name)
                        print("Trip", name, seq[0]["zone"], seq[-1]["zone"], flush=True)
                        del pending[name]
                past.append(now)
                if target <= shots.keys() and bridges <= saved and sum(k.startswith("Approach") for k in saved) >= 8:
                    return
        finally:
            quest.quest_stop(handle)
    raise RuntimeError(f"Missing rooms {target - shots.keys()}, trips {bridges - saved} or fishing spots ({saved})")


def outing(quest, output):
    """Keep an entire fishing trip, including the outdoor ticks on both sides."""
    for _ in range(4):
        handle = quest.quest_start()
        if not handle:
            raise RuntimeError("Cannot start a disposable game")
        past = deque(maxlen=22)
        seq = []
        landed = None
        try:
            for _ in range(24000):
                now = json.loads(quest.quest_step(handle))
                if now['panel']:
                    # Avoid stitching a menu dismissal out of the movie.
                    quest.quest_input(handle, b'Enter', 0)
                    seq.clear()
                    landed = None
                    past.clear()
                    continue
                at_water = bool(now['fish'])
                if seq:
                    if not at_water and landed is None:
                        landed = len(seq)
                    if now['dungeon'] or (at_water and landed is not None):
                        seq.clear()
                        landed = None
                    else:
                        seq.append(now)
                        if landed is not None and len(seq) >= landed + 55:
                            water = seq[past.maxlen]['fish']
                            catches = sum(len(t.get('catches') or []) for t in seq)
                            if catches and any(t['enemy'] for t in seq[landed:]):
                                (output / 'FishingTrip.json').write_text(json.dumps(dict(enumerate(seq))))
                                print(seq[0]['place'], water['spot'], seq[-1]['place'],
                                      f"{catches} fish in {len(seq)} continuous ticks", flush=True)
                                return
                            seq.clear()
                            landed = None
                if at_water and not seq and len(past) == past.maxlen and all(
                        not t['fish'] and not t['dungeon'] for t in past):
                    seq = [*past, now]
                past.append(now)
        finally:
            quest.quest_stop(handle)
    raise SystemExit("No uninterrupted fishing trip this time")


def encounters(quest, output):
    """Capture real field replacements, including a repeated enemy name."""
    wanted = {"FieldSwitch", "SameName"}
    for _ in range(6):
        recent = deque(maxlen=90)
        handle = quest.quest_start()
        if not handle:
            raise RuntimeError("Could not initialize a disposable session")
        try:
            for _ in range(14000):
                f = json.loads(quest.quest_step(handle))
                if f["panel"]:
                    quest.quest_input(handle, b"Enter", 0)
                if f["panel"] or f["fish"] or f["dungeon"] or f["boss"]:
                    recent.clear()
                    continue
                if recent and (f["zoneId"], f["subId"]) != (recent[-1]["zoneId"], recent[-1]["subId"]):
                    recent.clear()
                recent.append(f)
                # Hold two seconds after the new spawn. Look back to a
                # real kill, keeping three seconds of the previous fight.
                if len(recent) < 53 or not recent[-21]["enemy"] or recent[-22]["enemy"]:
                    continue
                seq = list(recent)
                before = next((i for i in range(len(seq)-22, 28, -1) if seq[i]["enemy"]), None)
                if before is None or seq[before]["encounter"] + 1 != seq[-21]["encounter"]:
                    continue
                old, new = seq[before]["enemy"], seq[-21]["enemy"]
                key = "SameName" if old == new else "FieldSwitch"
                if key in wanted:
                    frames = seq[before-29:]
                    (output / f"{key}.json").write_text(json.dumps(dict(enumerate(frames))))
                    print(key, frames[0]["place"], old, new, len(frames), "ticks", flush=True)
                    wanted.remove(key)
                    if not wanted:
                        return
        finally:
            quest.quest_stop(handle)
    raise SystemExit(f"No uninterrupted recording for {sorted(wanted)}")
