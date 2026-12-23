"""Check solved Unreal movement on continuous recordings of the Rust game.

Run after building the Development editor target. Use record.py --journey
for normal travel. DryLand, VictoryRoad and MazeWalk come from the bridge
test fixtures with QUEST_CAPTURE_FIXTURES=1. No live profiles are loaded.
"""

import argparse
from dataclasses import dataclass
import json
import math
import os
from pathlib import Path
import subprocess


ROOT = Path(__file__).resolve().parents[1]
TAKES = ROOT / "Saved" / "ArtReview"
LOGS = ROOT / "Saved" / "Playtests"
DEFAULT = ("Entrance", "Escape", "Pond", "Return", "Trail", "Room", "Handoff")
TAG = "Quest route "


@dataclass(frozen=True)
class Sample:
    frame: int
    travel: float
    arrived: int
    room: int
    gallery: int
    origin: int
    target: int
    cover: float
    angle: float
    root: tuple
    lead: tuple
    rear: tuple
    drift: float
    impact: int
    retreat: int
    enemy: int
    survivor: int
    rod: int
    door: float

    @classmethod
    def read(cls, line):
        raw = line.split(TAG)[-1].split()
        n = [float(x) for x in raw]
        assert len(n) == 25 and all(math.isfinite(x) for x in n), line
        return cls(int(n[0]), n[1], *map(int, n[2:7]), *n[7:9], tuple(n[9:12]),
                   tuple(n[12:15]), tuple(n[15:18]), n[18], *map(int, n[19:24]), n[24])


def run(name, port):
    engine = Path(os.environ.get("UE_ROOT", "/Users/Shared/Epic Games/UE_5.9")) / "Engine"
    editor = engine / "Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
    env = {k: v for k, v in os.environ.items() if not k.startswith("QUEST_")}
    LOGS.mkdir(parents=True, exist_ok=True)
    log = LOGS / f"Walk-{name}.log"
    cmd = [editor, ROOT / "Quest.uproject", "-game", "-nullrhi", "-unattended",
           "-NoSplash", "-NoSound", "-NoP4", "-QuestReview", "-QuestMotion",
           f"-QuestTake={name}", "-QuestRouteAudit", "-stdout", "-FullStdOutLogOutput",
           "-ExecCmds=t.MaxFPS 0", f"-ModelContextProtocolPort={port}"]
    with log.open("w") as stream:
        subprocess.run(cmd, cwd=ROOT, stdout=stream, stderr=subprocess.STDOUT,
                       timeout=360, check=True, env=env)
    return log


def check(name, log, verbose=False):
    take = json.loads((TAKES / f"{name}.json").read_text())
    tick = next(iter(take.values()))["tickMs"]
    samples = [Sample.read(line) for line in log.read_text(errors="replace").splitlines() if TAG in line]
    assert len(samples) == math.ceil(len(take) * tick * .03), (name, len(samples), len(take), log)
    assert all(s.frame == i for i, s in enumerate(samples)), f"{name} skipped frames"
    assert max(s.drift for s in samples) < .01, f"{name} moved the ground or sky"
    states = list(take.values())
    seams = []
    jumps = []
    turns = []
    air = []
    planted = []
    through = []
    for a, b in zip(samples, samples[1:]):
        # Never swap the set or teleport the root outside an opaque cut.
        if a.gallery != b.gallery or (not a.arrived and b.arrived):
            seams.append(b.frame)
            assert min(a.cover, b.cover) > .98, (name, b.frame, a.cover, b.cover)
        if a.gallery and not b.gallery:
            # Quest's "moving" flag changes one edge before the hero
            # actually reaches a new room. Never park on that last cell.
            maze = states[b.frame * 1000 // (30 * tick)]['dungeon']
            if maze:
                cell = next(room for room in maze['rooms'] if room[:2] == maze['player'])
                assert cell[2] != 'Cleared', (name, "stopped in a cleared cell", b.frame, cell[:2])
        if max(a.cover, b.cover) > .98 or min(a.travel, b.travel) >= 1:
            continue
        jumps.append((math.dist(a.root, b.root), b.frame))
        turns.append((abs(a.angle - b.angle), b.frame))
        if .03 < b.travel < .97:
            air.append((min(b.lead[2], b.rear[2]) + 3., b.frame))
        if b.arrived and b.travel < .999:
            assert not b.impact, (name, "arrival hit before the last step", b.frame)
        # Compare the same heel only when both samples lie on the floor.
        # A departure may still be in a combat recovery at progress zero.
        if min(a.travel, b.travel) > .001 and max(a.travel, b.travel) < .99:
            for first, last in ((a.lead, b.lead), (a.rear, b.rear)):
                if max(abs(first[2] + 3), abs(last[2] + 3)) < .01:
                    planted.append((math.dist(first, last), b.frame))
        if a.gallery and b.gallery:
            through.append(b.frame)
            assert b.root[1] > a.root[1], (name, "stopped in corridor", b.frame)
    if verbose:
        print("  cuts", seams, "largest changes", sorted(jumps, reverse=True)[:4],
              "turns", sorted(turns, reverse=True)[:4], "air", sorted(air, reverse=True)[:4])
    assert max(jumps, default=(0,))[0] < 27, (name, "root snap", max(jumps))
    assert max(turns, default=(0,))[0] < 24, (name, "turn snap", max(turns))
    assert max(planted, default=(0,))[0] < 1, (name, "supporting heel slid", max(planted))
    assert max(air, default=(0,))[0] < 2, (name, "both boots off ground", max(air))
    if name in DEFAULT and name != "Handoff":
        assert seams, f"{name} never travelled"
    if name == "FishingTrip":
        # The real-time simulation caught the fish. Verify the entire
        # presentation, from an adventuring lane back to a live enemy.
        assert len(seams) == 2, (name, seams)
        into, out = seams
        assert (samples[into].origin, samples[into].target) == (0, 1)
        assert (samples[out].origin, samples[out].target) == (1, 0)
        assert any(s.angle < -175 and s.rod for s in samples[into:out])
        assert all(s.rod and not s.enemy for s in samples[into:out])
        assert all(not s.rod for s in samples[:into] + samples[out:])
        assert any(s.enemy for s in samples[out:] if s.travel >= 1)
        assert any(f.get("catches") for f in states)
    if name == "DryLand":
        assert seams and any(s.rod and s.angle < -175 for s in samples)
        assert all(not s.rod for s in samples[seams[0]:])
    if name == "VictoryRoad":
        assert any(abs(s.door) > 65 and not s.retreat for s in samples)
    if name in ('MazeWalk', 'SixReturns'):
        assert through and max(through) - min(through) >= 30
        assert all(i not in seams for i in through), "cut during a corridor stride"
    for s in samples:
        if s.retreat:
            assert abs(s.door) < .1, (name, "retreat opened the boss door", s.frame)
        if s.gallery:
            assert not s.enemy and not s.rod, (name, "visitor in empty passage", s.frame)
    print(f"{name:14} {len(samples):5d} frames  {len(seams):3d} cuts  "
          f"{len(through):4d} gallery frames  {max(jumps, default=(0,))[0]:.1f} cm max root step  "
          f"{max(planted, default=(0,))[0]:.2f} cm max heel slip", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("takes", nargs="*", default=DEFAULT)
    parser.add_argument("--port", type=int, default=8057)
    parser.add_argument("--logs", action="store_true", help="use existing Unreal route traces")
    parser.add_argument("--verbose", action="store_true")
    args = parser.parse_args()
    for key in args.takes:
        if not key.isidentifier() or not (TAKES / f"{key}.json").is_file():
            parser.error(f"Missing recording {key}")
        path = LOGS / f"Walk-{key}.log" if args.logs else run(key, args.port)
        check(key, path, args.verbose)
