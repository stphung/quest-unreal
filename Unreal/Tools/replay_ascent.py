"""Replay Ascent checkpoints against the normal-clock public bridge.

Open a disposable copy of each generated account. Run with --check-only
to verify the controls without refreshing any visual-review captures.
"""
import argparse
import ctypes as c
import json
import os
import time
from pathlib import Path
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
arg = argparse.ArgumentParser(description=__doc__)
arg.add_argument("run", type=Path)
arg.add_argument("--check-only", action="store_true")
arg.add_argument("--import-cli", action="store_true",
                 help="Import copies from a terminal folder through the roster before every resume")
arg.add_argument("--release", action="store_true", help="test the same build loaded by the Mac launcher")
args = arg.parse_args()
run = args.run.resolve()
if run.parent != (root / "Saved/Ascent").resolve() or not run.name.startswith("run-"):
    arg.error("Choose a generated run-* directory under Unreal/Saved/Ascent")

profile = "release" if args.release else "debug"
q = c.CDLL(str(root / "Bridge/target" / profile / "libquest_bridge.dylib"))
q.quest_start.restype = c.c_void_p
q.quest_step.argtypes = [c.c_void_p]
q.quest_step.restype = c.c_char_p
q.quest_input.argtypes = [c.c_void_p, c.c_char_p, c.c_uint64]
q.quest_input.restype = c.c_char_p
q.quest_stop.argtypes = [c.c_void_p]
q.quest_stop.restype = None

os.environ.pop("QUEST_ACT2", None)
os.environ.pop("QUEST_IMPORT_REVIEW", None)
os.environ.pop("QUEST_IMPORT_SOURCE", None)
os.environ.pop("QUEST_TERMINAL_ROOT", None)
os.environ.update(QUEST_UNREAL_SAVE="1", QUEST_UNREAL_ROSTER="1")
captures = {}
seen = set()
stops = sorted((p for p in run.glob("save-*") if p.name[5:].isdigit() and p.is_dir()
                and not p.is_symlink()), key=lambda p: int(p.name[5:]))
assert stops, "Supply a run-* directory from ascent.py with checkpoint saves"

# Assert the actual native menu contract. The terminal fallback text is
# optional and does not indicate that Unreal received the correct panel.
menus = {
    "A": ("Awards", "achievements", "entries"),
    "G": ("Exchange", "exchange", "items"),
    "S": ("Forge", "forge", "slots"),
    "H": ("Halls", "haven", "rooms"),
    "L": ("Patterns", "loom", "nodes"),
    "D": ("Warband", "deep", "tabs"),
    "U": ("Ascension", "decision", "AscensionConfirm"),
    "P": ("Prestige", "decision", "PrestigeConfirm"),
}
available, locked = set(), set()
reports_claimed = 0
endpoints = set()


def checkpoint(folder):
    result = {}
    for name in ("rowan", "achievements", "enhancement", "haven", "deep", "loom"):
        file = folder / (name + ".json")
        assert not file.is_symlink(), file
        if file.is_file():
            result[file.name] = (file.stat().st_mtime_ns, file.read_bytes())
    return result


def check_menu(frame, key):
    _, panel, field = menus[key]
    data = (frame["panel"] or {}).get(panel)
    assert data and data["hints"], (src, key, panel)
    if panel == "decision":
        assert data["mode"] == field, (src, key, data["mode"])
    else:
        assert data[field], (src, key, field)
    return data


def check_paid_trial(press, save):
    """Exercise the original random draw, a confirmed loss and its real input gate."""
    menu = press("G")["panel"]["exchange"]
    if not menu["enabled"]:
        assert press("Escape")["panel"] is None
        return
    wins = json.loads((save / "achievements.json").read_text())["total_minigame_wins"]
    balance, paid = menu["balance"], menu["after"]
    assert paid == balance - menu["cost"] < balance
    assert press("Enter")["panel"]["exchange"]["phase"] == "InvokeTrialConfirm"
    assert press("N")["panel"]["exchange"]["balance"] == balance
    drawing = press("Enter", "Y")["panel"]["exchange"]
    assert drawing["phase"] == "InvokeTrialRolling" and drawing["balance"] == paid
    timeout = time.monotonic() + drawing["animation"]["durationMs"] / 1000 + 1
    while not drawing["animation"]["canSkip"]:
        assert time.monotonic() < timeout, "The trial draw never permitted skipping"
        time.sleep(.02)
        drawing = press("")["panel"]["exchange"]
    pick = press("Enter", "Down")["panel"]["exchange"]
    assert pick["phase"] == "InvokeTrial" and pick["cursor"] == 1
    kinds = [choice["trialKind"] for choice in pick["items"]]
    assert len(kinds) == len(set(kinds)) == 3
    chosen = kinds[pick["cursor"]]
    assert press("Escape")["panel"]["exchange"]["phase"] == "InvokeTrialForfeitConfirm"
    assert press("Escape")["panel"]["exchange"]["items"] == pick["items"]
    offers = press("Enter")["panel"]["board"]
    assert offers["kind"] == "Menu" and not offers["detail"]
    assert [o["kind"] for o in offers["offers"]] == [chosen]
    assert "[Tab]" in press("Escape")["actions"]
    assert press("Escape")["panel"]["decision"]["mode"] == "QuitConfirm"
    assert press("Escape")["panel"] is None
    assert press("Tab")["panel"]["board"]["offers"] == offers["offers"]
    detail = press("Enter")["panel"]["board"]
    assert detail["detail"]
    tier = detail["tiers"][detail["tier"]]
    before = press("Enter")
    board = before["panel"]["board"]
    assert board["kind"] == chosen and board["difficulty"] == tier["name"]
    assert board["reward"] == tier["reward"]
    if board.get("waiting"):
        assert press("Escape")["panel"]["board"]["waiting"]
        assert not press("SpaceBar")["panel"]["board"]["waiting"]
    assert press("Escape")["panel"]["board"]["forfeit"]
    assert not press("A")["panel"]["board"]["forfeit"]
    result = press("Escape", "Escape")["panel"]["board"]
    assert result["outcome"] == "Loss" and result["closeInMs"] == -1
    armed = press("Enter")["panel"]["board"]
    assert 0 < armed["closeInMs"] <= armed["closeDelayMs"]
    early = press("Escape")["panel"]["board"]
    assert early["outcome"] == "Loss" and 0 < early["closeInMs"] <= armed["closeInMs"]
    time.sleep(early["closeInMs"] / 1000 + .02)
    after = press("Enter")
    assert after["panel"] is None and "[Tab]" not in after["actions"]
    for field in ("level", "xp", "prestige", "equipment"):
        assert before[field] == after[field], (chosen, field, "changed on loss")
    assert press("G")["panel"]["exchange"]["balance"] == paid
    assert press("Escape")["panel"] is None
    assert press("Escape")["panel"].get("lobby")
    assert json.loads((save / "rowan.json").read_text())["stormglass"] == paid
    assert json.loads((save / "achievements.json").read_text())["total_minigame_wins"] == wins
    print("Verified one paid", chosen, "trial, loss cooldown and saved debit.")


for src in stops:
    originals = checkpoint(src)
    prior = json.loads(originals["rowan.json"][1])
    original = prior["zone_progression"]
    area = original["current_zone_id"]
    with TemporaryDirectory() as tmp:
        save = Path(tmp) / "Saved/QuestProfiles"
        save.mkdir(parents=True)
        terminal = Path(tmp) / "terminal"
        if args.import_cli:
            terminal.mkdir()
        source = terminal if args.import_cli else save
        for filename, (_, data) in originals.items():
            (source / filename).write_bytes(data)
        untouched = checkpoint(terminal)
        os.environ.update(QUEST_DIR=str(save), QUEST_CLI_DIR=str(terminal))
        session = q.quest_start()
        assert session, src

        def press(*keys):
            for key in keys:
                frame = json.loads(q.quest_input(session, key.encode(), 0))
            return frame

        try:
            lobby = json.loads(q.quest_step(session))
            if args.import_cli:
                assert not lobby["panel"]["lobby"]["heroes"]
                review = press("Tab")["panel"]["accounts"]
                assert review["enabled"] and review["import"] and not review["confirm"], (src, review)
                assert [h["name"] for h in review["details"]["heroes"]] == [prior["character_name"]]
                assert press("Enter")["panel"]["accounts"]["confirm"]
                assert not list(save.glob("import-*"))
                assert press("Enter")["panel"]["accounts"]["copyReady"]
                assert not (save / ".active-account").exists()
                lobby = press("Enter")
                assert lobby["panel"]["lobby"]["account"].startswith("CLI copy")
                (copy,) = save.glob("import-*")
                assert (save / ".active-account").read_text() == copy.name and not checkpoint(save)
                save = copy
                imported = checkpoint(save)
                assert set(imported) == set(originals), (src, set(imported) ^ set(originals))
                for file, (_, raw) in imported.items():
                    assert raw == originals[file][1], (src, "copy changed before play", file)
            assert lobby["panel"]["lobby"]["heroes"][0]["name"] == prior["character_name"]
            if src == stops[-1]:
                hero_before = (save / "rowan.json").read_bytes()
                titles = press("A", "T")["panel"]["achievements"]
                assert titles["lobby"] and titles["titlesOpen"] and titles["titles"]
                selected = titles["titles"][titles["titleSelected"]]
                press("Enter", "Escape")
                chosen = json.loads((save / "achievements.json").read_text())["selected_title"]
                assert chosen == selected["id"], "a pre-game title choice must persist"
                q.quest_stop(session)
                session = q.quest_start()
                assert session
                restored = json.loads(q.quest_step(session))
                assert restored["panel"]["lobby"]["title"] == selected["name"]
                assert (save / "rowan.json").read_bytes() == hero_before
                press("A", "T", "BackSpace", "Escape")
                assert not json.loads((save / "achievements.json").read_text())["selected_title"]
                assert (save / "rowan.json").read_bytes() == hero_before
                print("Roster title selection and clearing persisted without editing the hero.")
            loaded = press("Enter")
            credit = bool(loaded["panel"])
            if credit:
                assert loaded["panel"]["decision"]["mode"] == "OfflineWelcome", src
                loaded = press("Enter")
            assert loaded["panel"] is None and loaded["hero"] == prior["character_name"], src
            assert loaded["zoneId"] == area, src
            assert loaded["subId"] == original["current_subzone_id"], src
            if credit:
                assert loaded["level"] >= prior["character_level"]
            else:
                for key, name in [("level", "character_level"), ("prestige", "prestige_rank"),
                                  ("xp", "character_xp")]:
                    assert loaded[key] == prior[name], (src, key, loaded[key], prior[name])
            journal = loaded["journal"]
            assert journal["lastZoneCleared"] == prior.get("vessel_signal_discovered", False)
            assert not journal["ready"] or journal["lastZoneCleared"]
            if journal["lastZoneCleared"]:
                endpoints.add((journal["hint"], loaded["prestige"]))
                captures.setdefault("GoalsMet" if journal["ready"] else "FinalClear", loaded)
            captures.setdefault(f"Passed{area:02}", loaded)
            seen.add(area)

            # Verify each shortcut against the HUD, including locked features.
            # Never Escape from the field when a locked key did nothing.
            current = json.loads(q.quest_step(session))
            if current["panel"]:
                assert current["panel"].get("decision"), (src, current["panel"].keys())
                current = press("Enter")
            assert current["panel"] is None, src
            for key, (tag, panel, field) in menus.items():
                advertised = f"[{key}]" in current["actions"]
                menu = press(key)
                if not advertised:
                    assert menu["panel"] is None, (src, key, "unadvertised shortcut opened")
                    locked.add(key)
                    continue
                data = check_menu(menu, key)
                available.add(key)
                if key == "A":
                    assert not data["lobby"] and not data["titlesOpen"]
                if key == "D" and not data["reports"]:
                    if "Running" not in captures or data["active"]:
                        captures["Running"] = menu
                if key == "H" and area >= 12 and "Zone 12" not in captures:
                    captures["Zone 12"] = current
                    captures["BuiltHaven"] = menu
                if key == "U" and area >= 12:
                    captures.setdefault("Ascension", menu)
                if key == "L" and (area < 30 or "Network" not in captures):
                    captures["Network"] = menu
                if src == stops[-1] and key not in ("U", "P"):
                    if key == "G":
                        # Wait for the original Exchange entrance animation.
                        time.sleep(.23)
                        menu = press("")
                        check_menu(menu, key)
                    captures[tag] = menu
                    if key == "A":
                        title = press("T")
                        captures["Honours"] = title
                        chooser = title["panel"]["achievements"]
                        assert chooser["titlesOpen"] and chooser["titles"]
                        equipped = press("Enter")["panel"]["achievements"]
                        assert not equipped["titlesOpen"] and equipped["activeTitle"]
                if key == "D":
                    # A completed mission blocks Escape until explicitly
                    # collected. Its XP is granted here, once per report.
                    while data["reports"]:
                        assert data["modal"]["kind"] == "Report"
                        before = press("Escape")
                        assert before["panel"]["deep"]["reports"] == data["reports"]
                        pending = json.loads((save / "deep.json").read_text())["prestige"]["pending_results"]
                        assert len(pending) == data["reports"]
                        reward = pending[0]["result"]["xp_earned"]
                        after = press("Enter")
                        data = after["panel"]["deep"]
                        assert data["reports"] == len(pending) - 1
                        assert before["xp"] + reward == after["xp"]
                        assert json.loads((save / "rowan.json").read_text())["character_xp"] == after["xp"]
                        remaining = json.loads((save / "deep.json").read_text())["prestige"]["pending_results"]
                        assert remaining == pending[1:]
                        reports_claimed += 1
                closed = press("Escape")
                assert closed["panel"] is None, (src, tag, "did not close")
            assert press("T")["panel"] is None
            assert press("V")["panel"] is None
            if src == stops[-1]:
                for _ in range(450):
                    current = json.loads(q.quest_step(session))
                    if current["panel"]:
                        press("Enter")
                    elif current["enemy"] and not current["dungeon"] and not current["fish"]:
                        break
                for name in ["Signal", "SheetHero", "SheetGear", "SheetLog", "SheetPath"]:
                    captures[name] = current
                print("Last checkpoint", src.name, current["journal"]["path"])
                if "[G]" in current["actions"]:
                    # Reload the copy to clear transient invitations. Test the
                    # paid branch after recording all unmodified screenshots.
                    q.quest_stop(session)
                    session = q.quest_start()
                    assert session
                    fresh = press("Enter")
                    if fresh["panel"]:
                        assert fresh["panel"]["decision"]["mode"] == "OfflineWelcome"
                        fresh = press("Enter")
                    assert fresh["panel"] is None and "[Tab]" not in fresh["actions"]
                    check_paid_trial(press, save)
        finally:
            if session:
                q.quest_stop(session)
        assert not (save / ".git").exists()
        assert checkpoint(terminal) == untouched, (src, "terminal source changed")
        assert {p.name for p in terminal.glob("*")} == set(untouched), (src, "unexpected terminal files")
    assert checkpoint(src) == originals, (src, "source checkpoint changed")

if endpoints:
    print("After final zone clear", sorted(endpoints))
if not args.check_only:
    out = root / "Saved/ArtReview"
    out.mkdir(parents=True, exist_ok=True)
    (out / "Ascent.json").write_text(json.dumps(
        {k: v for k, v in captures.items() if not k.startswith("Passed")}))
    (out / "Route.json").write_text(json.dumps(
        {k: v for k, v in captures.items() if k.startswith("Passed")}))
if args.import_cli:
    print(len(stops), "CLI imports confirmed byte for byte before play. All source timestamps retained.")
print(len(stops), "save checkpoints reloaded and stepped through UE bridge in", len(seen), "zones")
print("Verified", reports_claimed, "blocking mission reports and their persisted XP awards")
print("Opened and dismissed", sorted(available), "and verified locked shortcuts", sorted(locked))
