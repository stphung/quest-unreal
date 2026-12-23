"""Check the equipped hero's two attack motions in Unreal's skeletal runtime.

The isolated wardrobe fittings use one recorded encounter, adjusting only the
visual item names. No inventory, character state, save, or game clock is used.
Run record.py first, then this after building QuestEditor.
"""
from dataclasses import dataclass
from pathlib import Path
from copy import deepcopy
import argparse
import json
import math
import os
import subprocess

ROOT = Path(__file__).resolve().parents[1]
TAKES = ROOT / "Saved/ArtReview"
LOGS = ROOT / "Saved/Playtests"
ENGINE = Path(os.environ.get("UE_ROOT", "/Users/Shared/Epic Games/UE_5.9"))
EDITOR = ENGINE / "Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
TAG = "Quest gesture "
WARDROBE = {
    "Bare": [],
    "Common": ["Dagger", "Leather Armor", "Cap", "Handwraps", "Shoes", "Pendant", "Loop"],
    "Magic": ["Sword", "Chain Mail", "Coif", "Gloves", "Boots", "Necklace", "Ring"],
    "Rare": ["Axe", "Scale Mail", "Helm", "Mitts", "Greaves", "Talisman", "Circle"],
    "Epic": ["Mace", "Plate Mail", "Crown", "Gauntlets", "Sabatons", "Amulet", "Band"],
    "Legendary": ["Greatsword", "Plate Mail", "Helm", "Gauntlets", "Sabatons", "Amulet", "Ring"],
    "Mythic": ["Spear", "Scale Mail", "Crown", "Gauntlets", "Greaves", "Amulet", "Loop"],
    "God": ["Greatsword", "Asprika", "Helm", "Gauntlets", "Sleipnir", "Amulet", "Megingjord"],
}


def prepare():
    src = json.loads((TAKES / "Act.json").read_text())["Scene1_1"]
    suits = {}
    for tier, models in WARDROBE.items():
        shot = deepcopy(src)
        for row, item in zip(shot["equipment"], models or [""] * 7, strict=True):
            rarity = tier if tier != "God" or item in {"Asprika", "Sleipnir", "Megingjord"} else "Legendary"
            row[1:] = [item, item, rarity] if item else ["Empty", "", ""]
        suits["Fit" + tier] = shot
    (TAKES / "Armory.json").write_text(json.dumps(suits))


@dataclass
class Pose:
    frame: int
    time: float
    y: float
    z: float
    chest: float
    hips: float
    step: float
    heel: float
    hand: float
    height: float
    wrist: float
    support: float
    tip: tuple
    contact: tuple
    spark: int
    glint: int


def record(second, port, reuse):
    path = LOGS / ("ReturnCut.log" if second else "FirstCut.log")
    if not reuse:
        cmd = [EDITOR, ROOT / "Quest.uproject", "-game", "-nullrhi", "-unattended",
               "-NoSplash", "-NoSound", "-NoP4", "-stdout", "-FullStdOutLogOutput",
               "-QuestReview", "-QuestStudy", "-QuestForms", "-QuestTake=Armory",
               "-QuestStrikeAudit", f"-ModelContextProtocolPort={port}", "-ExecCmds=t.MaxFPS 0"]
        if second:
            cmd.append("-QuestReply")
        with path.open("w") as stream:
            env = {k: v for k, v in os.environ.items() if not k.startswith("QUEST_")}
            subprocess.run(cmd, cwd=ROOT, env=env, stdout=stream, stderr=subprocess.STDOUT,
                           check=True, timeout=200)
    rows, gaps = {}, {}
    for line in path.read_text(errors="replace").splitlines():
        if "Quest mace gap " in line:
            index, pixels = line.split("Quest mace gap ")[-1].split()
            gaps[int(index)] = float(pixels)
        if TAG not in line:
            continue
        label, index, *values = line.split(TAG)[-1].split()
        n = list(map(float, values))
        assert len(n) == 19 and all(math.isfinite(v) for v in n), line
        samples = rows.setdefault(label[3:], [])
        assert int(index) == len(samples)
        samples.append(Pose(int(index), *n[:11], tuple(n[11:14]), tuple(n[14:17]), *map(int, n[17:])))
    assert set(rows) == set(WARDROBE), (path, rows.keys())
    if second:
        mace = next(rows[k] for k, parts in WARDROBE.items() if parts and parts[0] == "Mace")
        contact = next(p for p in mace if p.spark)
        expected = {p.frame for p in mace if 0 <= p.time <= contact.time}
        assert set(gaps) == expected and gaps, ("missing mace draw measurements", path)
        assert all(0 < n < 1600 for n in gaps.values()), ("mace overlaps front boot", gaps)
        print(f"Mace draw clears the forward boot by at least {min(gaps.values()):.1f} px at 1600 × 900")
    return rows


def check(first, second, verbose):
    def span(seq):
        return max(seq) - min(seq)
    problems = []
    for key, parts in WARDROBE.items():
        label = parts[0] if parts else "Starter"
        a, b = first[key], second[key]
        paths = []
        for reply, poses in enumerate((a, b)):
            assert len(poses) == 90
            # The first spark, not an approximate timer in the test, marks
            # the hit. Everything after recovery belongs to the enemy turn.
            contacts = [p for p in poses if p.spark]
            assert contacts and contacts[0].glint
            contact = contacts[0]
            paths.append(contact)
            swing = poses[10:47]
            stats = dict(chest=span([p.chest for p in swing]), hips=span([p.hips for p in swing]),
                         shift=span([p.y for p in swing]), height=span([p.z for p in swing]),
                         step=span([p.step for p in swing]), wrist=max(p.wrist for p in swing),
                         support=max(p.support for p in swing), clearance=min(p.tip[2] for p in swing) + 3,
                         heel=contact.heel + 3)
            if verbose:
                print(key, reply, " ".join(f"{k}={v:.2f}" for k, v in stats.items()))
            for k in ("chest", "hips", "shift", "height", "step"):
                if stats[k] < 5:
                    problems.append((key, reply, "insufficient whole-body movement", k, stats[k]))
            if (stats["wrist"] > .15 or stats["support"] > 1.5 or stats["clearance"] < 0
                    or abs(stats["heel"]) > 1.5):
                problems.append((key, reply, "lost physical contact", stats))
            if any(p.glint for p in poses if p.time > .6):
                problems.append((key, reply, "lingering trail"))
        offset = math.dist(paths[0].contact, paths[1].contact)
        change = max(math.dist(x.tip, y.tip) for x, y in zip(a, b))
        print(f"{key:10} {label:13} hit at {paths[0].time:.3f}s  "
              f"{offset:.2f} cm apart  {change:.1f} cm maximum separation")
        if paths[0].time != paths[1].time or offset > 3 or change < 15:
            problems.append((key, "gesture mismatch", offset, change))
    assert not problems, problems


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--logs", action="store_true", help="inspect previous captures")
    parser.add_argument("--port", type=int, default=8054)
    parser.add_argument("--verbose", action="store_true")
    args = parser.parse_args()
    if not args.logs:
        LOGS.mkdir(parents=True, exist_ok=True)
        prepare()
    check(record(False, args.port, args.logs), record(True, args.port, args.logs), args.verbose)
