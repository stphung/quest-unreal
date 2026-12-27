"""Verify Quest's equipment coverage and optionally render the same fits at six angles.

Run without arguments for the source check. --capture needs the isolated field
recording made by record.py and a built editor. No live character is loaded.
"""
import argparse
import json
from pathlib import Path
import re

from check_strikes import WARDROBE, pairs, wardrobe
import frame_check
import host

CORE = Path(__file__).resolve().parents[2] / "QuestCore/src"
SLOTS = ("Weapon", "Armor", "Helmet", "Gloves", "Boots", "Amulet", "Ring")
ANGLES = {"suit": 13., "blade": -3., "plate": 35., "boots": 11., "grip": -9., "head": 27.}


def check_names():
    # Read the names from the pinned rules. New types should require
    # a corresponding fit, even in CI without an Unreal installation.
    items = (CORE / "items/names.rs").read_text()
    base = items.split("pub fn get_base_name(", 1)[1].split("\n}", 1)[0]
    definitions = re.findall(r"EquipmentSlot::(\w+)\s*=>\s*&\[(.*?)\]", base, re.S)
    if {slot for slot, _ in definitions} != set(SLOTS):
        raise ValueError("Check the base item table against the seven equipment slots")
    normal = {(slot, name) for slot, values in definitions for name in re.findall(r'"([^"]+)"', values)}
    gods = (CORE / "god_items/types.rs").read_text()
    named = {(slot, name) for name, slot in re.findall(
        r'id:\s*GodItemId::\w+,\s*name:\s*"([^"]+)",\s*title:\s*"[^"]+",\s*slot:\s*EquipmentSlot::(\w+)',
        gods)}
    if not named or len(named) != len(re.findall(r"id:\s*GodItemId::\w+,", gods)):
        raise ValueError("Check the named equipment definitions in QuestCore")
    fits = {(slot, item) for suit in WARDROBE.values() if suit
            for slot, item in pairs(SLOTS, suit)}
    if normal | named != fits:
        raise ValueError(f"Equipment fittings changed. Missing {sorted((normal | named) - fits)}, "
                         f"unrecognized {sorted(fits - normal - named)}")
    # A review can exercise mixed rarities, but its labels must be
    # possible on the live equipment screen. Mythic is displayed as God.
    types = (CORE / "items/types.rs").read_text().split("impl Rarity {", 1)[1].split("\n}", 1)[0]
    labels = set(re.findall(r'Rarity::\w+\s*=>\s*"([^"]+)"', types))
    empty = {"equipment": [[slot, "Empty", "", ""] for slot in SLOTS]}
    for outfit, shot in wardrobe(empty).items():
        for slot, _, base_name, rarity in shot["equipment"]:
            if not base_name and not rarity:
                continue
            if rarity not in labels or (rarity == "God") != ((slot, base_name) in named):
                raise ValueError(f"Invalid fitting {outfit}, {base_name} ({rarity})")
    armory = (frame_check.ROOT / "Source/Quest/Armory.h").read_text()
    grid = armory.split("Models[][Grid] = {", 1)[1].split("};", 1)[0]
    rows = [re.findall(r'TEXT\("([^"]+)"\)', group) for group in re.findall(r"\{([^}]+)\}", grid)]
    icons = [(slot, key) for slot, row in pairs(SLOTS, rows) for key in row]
    if set(icons) != fits or len(icons) != len(fits) or max(map(len, rows)) > 8:
        raise ValueError("The item miniatures and fitted equipment must agree")
    print(f"{len(normal)} base items and {len(named)} god items covered in {len(WARDROBE)} outfits")


def capture(label, port, figure, hands=False):
    source = json.loads((frame_check.DATA / "Act.json").read_text())["Scene1_1"]
    if tuple(row[0] for row in source["equipment"]) != SLOTS:
        raise ValueError("The recording uses a different equipment order")
    outfits = wardrobe(source, figure)
    shots = {f"{label}_{view.title()}{name[3:]}": dict(shot, portraitDegrees=angle, fitting=view)
             for view, angle in ANGLES.items() for name, shot in outfits.items()}
    if hands:
        for name, shot in outfits.items():
            # The inside of the rear grip is visible from the sword side. For
            # the empty hand, look across the chest, clear of the pauldron.
            weapon = shot["equipment"][0][2]
            angle = 47. if weapon == "Greatsword" else 72. if weapon == "Spear" else 112.
            shots[f"{label}_Left{name[3:]}"] = dict(shot, portraitDegrees=angle, fitting="left")
            shots[f"{label}_Right{name[3:]}"] = dict(shot, portraitDegrees=20., fitting="right")
        for view, angle in (("Front", 86.), ("Quarter", 42.), ("Side", 10.), ("Elbow", 162.), ("Back", -68.)):
            shots[f"{label}_Body{view}"] = dict(outfits["FitBare"], portraitDegrees=angle,
                                               fitting="body", hoodDown=True)
    settings = (frame_check.ROOT / "Config/Smooth.txt").read_text().strip().split(",")
    frame_check.run(label, shots, port, settings, True)
    report = (frame_check.RESULTS / f"Preview-{label}.log").read_text(errors="replace")
    rows = re.findall(r"Quest fitting (\w+) (\d+) triangles (\d+) weapon (\d+) invalid", report)
    counted = [name for name, shot in shots.items() if shot["fitting"] in ("suit", "body")]
    if [row[0] for row in rows] != counted:
        raise ValueError("Missing or repeated equipment counts")
    for name, total, weapon, invalid in rows:
        if int(invalid) or not 0 < int(weapon) < int(total):
            raise ValueError(f"Invalid mesh in {name}")
        print(f"{name}   {total} triangles including {weapon} on the weapon")
    pictures = frame_check.ROOT / "Saved/Screenshots" / host.EDITOR_FOLDER
    missing = [shot for shot in shots if not (pictures / f"Melee-{shot}.png").is_file()]
    if missing:
        raise ValueError(f"Missing fitting images {missing}")
    print(f"{len(shots)} fitting views in {pictures}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--capture", metavar="NAME", help="write stills under a new label")
    parser.add_argument("--hands", action="store_true", help="include both hands and five views without starter gear")
    parser.add_argument("--port", type=int, default=host.free_port())
    parser.add_argument("--figure", choices=("male", "female"), default="male", help="which hero to fit")
    args = parser.parse_args()
    if args.hands and not args.capture:
        parser.error("--hands needs --capture NAME")
    check_names()
    if args.capture:
        if not args.capture.isidentifier():
            parser.error("Use a short identifier for the capture name")
        capture(args.capture, args.port, args.figure, args.hands)
