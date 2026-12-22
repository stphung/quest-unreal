"""Open copies of real ascent checkpoints in the playable bridge.

This runner uses the shipped game clock, no debug features, no save edits
and only the four public calls the editor uses. A copy per checkpoint keeps
the long-run evidence immutable. Also records menu frames for -QuestReview.
"""
import argparse
import ctypes as c
import json
import os
import time
from pathlib import Path
from shutil import copyfile
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
arg = argparse.ArgumentParser(description=__doc__)
arg.add_argument("run", type=Path)
args = arg.parse_args()
run = args.run.resolve()
q = c.CDLL(str(root / "Bridge/target/debug/libquest_bridge.dylib"))
q.quest_start.restype = c.c_void_p
q.quest_step.argtypes = [c.c_void_p]
q.quest_step.restype = c.c_char_p
q.quest_input.argtypes = [c.c_void_p, c.c_char_p, c.c_uint64]
q.quest_input.restype = c.c_char_p
q.quest_stop.argtypes = [c.c_void_p]
q.quest_stop.restype = None

os.environ.pop("QUEST_ACT2", None)
os.environ.update(QUEST_UNREAL_SAVE="1", QUEST_UNREAL_ROSTER="1")
captures = {}
seen = set()
stops = sorted(run.glob("save-*"), key=lambda p: int(p.name.split("-")[1]))
assert stops, "Supply a run-* directory from ascent.py with checkpoint saves"
for src in stops:
    prior = json.loads((src / "rowan.json").read_text())
    original = prior["zone_progression"]
    area = original["current_zone_id"]
    with TemporaryDirectory() as tmp:
        save = Path(tmp) / "Saved/QuestProfiles"
        save.mkdir(parents=True)
        for file in src.glob("*.json"):
            copyfile(file, save / file.name)
        os.environ["QUEST_DIR"] = str(save)
        session = q.quest_start()
        assert session, src

        def press(*keys):
            for key in keys:
                frame = json.loads(q.quest_input(session, key.encode(), 0))
            return frame

        try:
            lobby = json.loads(q.quest_step(session))
            assert lobby["panel"]["lobby"]["heroes"][0]["name"] == prior["character_name"]
            if src == stops[-1]:
                hero_before = (save / "rowan.json").read_bytes()
                press("A", "T", "Enter", "Escape")
                chosen = json.loads((save / "achievements.json").read_text())["selected_title"]
                assert chosen, "a pre-game title choice must persist"
                q.quest_stop(session)
                session = q.quest_start()
                assert session
                assert json.loads(q.quest_step(session))["journal"]["title"]
                assert (save / "rowan.json").read_bytes() == hero_before
                press("A", "T", "BackSpace", "Escape")
                assert not json.loads((save / "achievements.json").read_text())["selected_title"]
                print("Title selection and clearing persisted at the roster without editing the hero.")
            loaded = press("Enter")
            credit = bool(loaded["panel"])
            if credit:
                loaded = press("Enter")
            assert loaded["zoneId"] == area, src
            assert loaded["subId"] == original["current_subzone_id"]
            for k, name in [("level","character_level"),("prestige","prestige_rank"),("xp","character_xp")]:
                if not credit:
                    assert loaded[k] == prior[name], (src,k,loaded[k],prior[name])
            if credit:
                assert loaded["level"]>=prior["character_level"]
            assert loaded["journal"]["ready"] == prior.get("vessel_signal_discovered", False)
            label = f"Passed{area:02}"
            if area not in seen:
                captures[label] = loaded
            seen.add(area)
            current = json.loads(q.quest_step(session))
            if current["panel"]:
                current = press("Enter")
            if current["panel"]:
                continue
            if "Deep" in current["actions"] and "Running" not in captures:
                captures["Running"] = press("D")
                press("Escape")
            if area >= 12 and "Zone 12" not in captures and "Haven" in current["actions"]:
                captures["Zone 12"] = current
                captures["BuiltHaven"] = press("H")
                press("Escape")
                captures["Ascension"] = press("U")
                press("Escape")
            if area >= 22 and area < 30:
                captures["Network"] = press("L")
                press("Escape")
            if src == stops[-1]:
                for key,tag in [("A","Awards"), ("G","Exchange"),("S","Forge"),("H","Halls"),("L","Patterns"),("D","Warband")]:
                    menu = press(key)
                    if key == "G":
                        # Wait for the original Exchange entrance animation.
                        time.sleep(.23)
                        menu = press("")
                    assert menu["panel"] and menu["panel"]["runs"],tag
                    captures[tag] = menu
                    if key == "A":
                        title = press("T")
                        captures["Honours"] = title
                        assert title["panel"] != menu["panel"]
                        press("Enter")
                        if press("")["panel"]:
                            press("Escape")
                        if press("")["panel"]:
                            press("Escape")
                    else:
                        press("Escape")
                    assert not press("")["panel"],tag
                assert press("T")["panel"] is None
                assert press("V")["panel"] is None
                for _ in range(450):
                    current = json.loads(q.quest_step(session))
                    if current["panel"]:
                        press("Enter")
                    elif current["enemy"] and not current["dungeon"] and not current["fish"]:
                        break
                for name in ["Signal","SheetHero","SheetGear","SheetLog","SheetPath"]:
                    captures[name] = current
                print("Last checkpoint",src.name, current["journal"]["path"])
        finally:
            q.quest_stop(session)
        assert not (save / ".git").exists()
out = root / "Saved/ArtReview"
out.mkdir(parents=True,exist_ok=True)
(out / "Ascent.json").write_text(json.dumps({k:v for k,v in captures.items() if not k.startswith("Passed")}))
(out / "Route.json").write_text(json.dumps({k:v for k,v in captures.items() if k.startswith("Passed")}))
print(len(stops),"save checkpoints reloaded and stepped through UE bridge in",len(seen),"zones")
