"""Check solved Unreal movement on continuous recordings of the Rust game.

Run after building the Development editor target. Use record.py --journey
for normal travel. DryLand, VictoryRoad and MazeWalk come from the bridge
test fixtures with QUEST_CAPTURE_FIXTURES=1. No live profiles are loaded.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from itertools import groupby
import json
import math
import os
from pathlib import Path
import subprocess

import host
import review_batch


ROOT = Path(__file__).resolve().parents[1]
TAKES = ROOT / "Saved" / "ArtReview"
LOGS = ROOT / "Saved" / "Playtests"
DEFAULT = ("Entrance", "Escape", "Pond", "Return", "Trail", "Room", "Handoff")
RESETS = ("PrestigePier", "PrestigeSetup")
MENUS = ("AnglerBook", *RESETS)
TRIPS = ("FishingTrip", "SwiftPond", "SwiftReels", "TwoPonds", *MENUS)
DEPARTURES = ("BossDeath", "BossEnrage", "MeadowDeath", "BossVictory", "DungeonDeath")
TAG = "Quest route "
VISOR_GAP = 24.  # Reference pixels at 1600 wide.


def fishing_runs():
    """Only count species present in the actual recorded pairs."""
    runs = []
    species = set()
    for path in sorted(TAKES.glob("Reel*.json")):
        tape = json.loads(path.read_text())
        pairs = [s["catches"] for s in tape.values() if s.get("catches")]
        assert len(pairs) == 1 and len(pairs[0]) == 2, (path, pairs)
        names = [name for name, _ in pairs[0]]
        assert path.stem[4:] in {"".join(c for c in n if c.isalpha()) for n in names}, path
        species.update(names)
        runs.append(path.stem)
    assert len(runs) == len(species) == 25, "regenerate the complete set of double catches"
    return [*TRIPS, "DryLand", *runs]


def check_book(name, plain, book):
    """Toggling the character sheet or journal must not consume a catch."""
    def records(path):
        return [line.split("Quest ")[-1] for line in path.read_text(errors="replace").splitlines()
                if any(k in line for k in (TAG, "Quest pail ", "Quest clearance ", "Quest immersion "))]
    pages = [tuple(map(int, line.split("Quest read book ")[-1].split()))
             for line in book.read_text(errors="replace").splitlines() if "Quest read book " in line]
    assert {p for _, p, _ in pages} == {0, 2}, (name, "overlay not exercised")
    if name == "SwiftPond":
        assert any(n >= 2 for _, _, n in pages), (name, "both queued pairs must overlap a page")
    a, b = records(plain), records(book)
    assert len(a) == len(b) > 0, (name, "different trace lengths", len(a), len(b))
    for before, after in zip(a, b):
        assert before == after, (name, "book changed motion", before, after)
    print(f"  {len(pages)} frames reading Character or Journey   identical motion", flush=True)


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


def trace(name, figure, read_book=False):
    return LOGS / f"{'Book' if read_book else 'Walk'}-{name}-{figure}.log"


def prepare(name, figure, read_book, project):
    log = project / "Saved/Playtests" / trace(name, figure, read_book).name
    log.parent.mkdir(parents=True, exist_ok=True)
    folder = project / "Saved/ArtReview"
    folder.mkdir(parents=True, exist_ok=True)
    # The recordings hold the male hero. Dress the other in the same journey.
    # The same walk with the book open can run beside it, so each has its own copy.
    take = f"{'Book' if read_book else 'Walk'}_{name}_{figure}"
    states = json.loads((TAKES / f"{name}.json").read_text())
    recording = folder / f"{take}.json"
    recording.write_text(json.dumps({k: dict(v, figure=figure) for k, v in states.items()}))
    return recording, log


ROUTE = ["-nullrhi", "-QuestMotion", "-QuestRouteAudit", "-ExecCmds=t.MaxFPS 0"]


def run(name, port, figure, read_book=False, *, project=ROOT):
    record = prepare(name, figure, read_book, project)
    flags = ROUTE.copy()
    if name == "BossEnrage":
        flags.append("-QuestLateReview")
    if read_book:
        flags.append("-QuestReadBook")
    review_batch.run(project, [record], flags, port, 360)
    return record[1]


def departures(figure, port, verbose):
    # MeadowDeath streams in a new opponent during the first few frames.
    # Start it in a fresh process. The two-week clock needs a separate launch.
    ordinary = ["MeadowDeath", *(n for n in DEPARTURES if n not in ("MeadowDeath", "BossEnrage"))]
    records = [prepare(name, figure, False, ROOT) for name in ordinary]
    review_batch.run(ROOT, records, ROUTE, port or host.free_port(), 360)
    run("BossEnrage", port or host.free_port(), figure)
    for name in DEPARTURES:
        check(name, trace(name, figure), verbose)


def check_pail(name, lines, samples, states):
    """Check solved wrist/prop positions, including a catch on the last fishing tick."""
    records, clearance, submerged, belt = {}, {}, {}, {}
    for line in lines:
        if "Quest immersion " in line:
            t, index, low, gap, fish = line.split("Quest immersion ")[-1].split(maxsplit=4)
            assert float(gap) > 0., (name, t, fish, "fish intersects rim", gap)
            if float(low) < 0.:
                submerged[float(t), int(index)] = fish
        if "Quest belt " in line:
            frame, glove, cuff = line.split("Quest belt ")[-1].split()
            belt[int(frame)] = (float(glove), float(cuff))
        if "Quest clearance " in line:
            frame, mesh, knee = line.split("Quest clearance ")[-1].split()
            clearance[int(frame)] = (float(mesh), float(knee))
        if "Quest pail " not in line:
            continue
        row = [float(n) for n in line.split("Quest pail ")[-1].split()]
        assert len(row) == 15 and all(math.isfinite(v) for v in row), line
        records[int(row[0])] = row[1:]
    assert set(records) == {s.frame for s in samples if s.rod}, (name, "pail missing or stale trace")
    if not records:
        return

    assert set(clearance) == set(records), (name, "missing pail clearance checks")
    worst = min((min(values), frame) for frame, values in clearance.items())
    assert worst[0] >= 0., (name, "bucket intersects armor or leg", worst)
    # Use the actual component positions on the middle resting frame as
    # a reference rather than baking world coordinates into this check.
    resting = [row[:3] for row in records.values() if abs(row[2] + 3) < .01]
    assert resting, (name, "pail never touched down")
    dock = resting[len(resting) // 2]
    carried, moving, shared = [], [], []
    seen, previous = 0, -1.
    for i, row in records.items():
        p = row[:3]
        hinge, grip, rack, rod, count, age, line, landing, share, assist, contents = row[3:]
        sample = samples[i]
        assert hinge < .02, (name, i, "detached handle", hinge)
        assert p[2] >= -3.1, (name, i, "pail through deck", p)
        if p[2] > -2.9:
            carried.append((grip, i))
        if share >= .999:
            shared.append((assist, i))
        if age >= 0:
            assert count and landing, (name, i, "missing catch")
            if age <= .6:
                assert line, (name, i, "line missing during reel")
            if age < 1.6:
                moving.append((math.dist(p, dock), i))
            if previous < 0 or age < previous:
                seen += int(count)
        previous = age
        if sample.arrived and sample.travel >= 1:
            assert rod < .1, (name, i, "lost pole", rod)
            assert math.dist(p, dock) < .1, (name, i, "bucket drift", p)
        if not sample.arrived and abs(sample.angle) > 0:
            assert i in belt, (name, i, "missing belt check in turn")
            assert all(0 <= gap < 1000 for gap in belt[i]), (name, i, "support hand inside belt", belt[i])
        if not sample.arrived and abs(sample.angle) >= 175:
            assert p[2] > 1. and rack < .1 and share >= .99, (name, i, "not carrying bucket away")
            if seen:
                assert contents, (name, i, "walking off without the catch")
        if i - 1 in records:
            step = math.dist(p, records[i-1][:3])
            assert step < 38., (name, i, "bucket jump", step)
    assert max(carried, default=(0,))[0] < .2, (name, "lost handle", max(carried))
    assert max(shared, default=(0,))[0] < 2., (name, "lost second grip", max(shared))
    assert max(moving, default=(0,))[0] < .1, (name, "bucket moved during catch", max(moving))
    if name in TRIPS:
        # Separate contiguous walks. No pail should wait on the second
        # pier or carry the first spot's contents into the next session.
        visits = [[s.frame for s in group] for present, group in groupby(samples, lambda s: s.rod) if present]
        assert len(visits) == (2 if name == "TwoPonds" else 1), (name, "missing trip", len(visits))
        for span in visits:
            first, last = min(span), max(span)
            # At the first fraction of lift, vertical displacement can be
            # smaller than a millimeter. Use the exact resting height.
            grounded = [i for i in span if records[i][2] == dock[2]]
            assert grounded, (name, first, "no set-down")
            put, lift = min(grounded), max(grounded)
            assert first < put < lift < last and any(i in span for _, i in shared), (
                name, first, "missing lift or set-down")
            kept = name != "PrestigeSetup"
            assert not records[first][-1] and bool(records[last][-1]) == kept, (name, first, "wrong arrival or exit contents")
            if not kept:
                assert all(not records[i][-1] for i in span), (name, "unearned fish in bucket")
            assert all(records[i][5] < .1 for i in span if i < put or i > lift), (
                name, "pole taken before set-down or held on departure")
            assert all(math.dist(records[i][:3], dock) < .1 for i in range(put, lift + 1)), (
                name, "bucket moved while fishing")
            assert all(put < i < lift for i in span if records[i][7]), (name, first, "fish before pail")
    if name in TRIPS or name.startswith("Reel"):
        expected = [fish for v in states for fish, _ in v.get("catches", [])]
        entered = [fish for _, fish in sorted(submerged.items())]
        assert seen == len(expected) and bool(seen) == (name != "PrestigeSetup"), (name, seen, expected)
        assert entered == expected, (name, "catch order entering bucket", entered, expected)
    print(f"  {len(records)} pail frames   {len(carried)} carried   {len(shared)} two hands   "
          f"{seen} fish   {worst[0]:.2f} cm minimum clearance", flush=True)


def check_coffer(name, lines, samples):
    """Track the actual hinge and lid through the hidden room change."""
    visits = {}
    for line in lines:
        if "Quest coffer " in line:
            i, *pose = line.split("Quest coffer ")[1].split()
            visits[int(i)] = tuple(map(float, pose))
    if name in ("HiddenGold", "ThroughTwelveRooms"):
        assert visits, (name, "treasure never appeared")
    if not visits:
        return
    for i, (x, y, z, angle, look, shine) in visits.items():
        assert not samples[i].gallery, (name, i, "chest leaked into corridor")
        assert 0 <= angle < 112 and 0 <= look <= 1, (name, i, angle, look)
        if shine:
            assert angle > 40, (name, i, "sparkle through a closed lid")
        if i - 1 in visits:
            old = visits[i-1]
            assert math.dist(old[:3], (x, y, z)) < .01, (name, "moved hinge", i)
            a, b = samples[i-1], samples[i]
            if not a.arrived and b.arrived and b.room:
                # Adjacent treasure rooms have distinct chests. The
                # old one leaves open, the next arrives closed.
                assert min(a.cover, b.cover) > .98 and angle == 0., (name, i, "exposed chest change")
            else:
                assert abs(angle - old[3]) < 15, (name, i, "lid snap")
    if name in ("HiddenGold", "ThroughTwelveRooms"):
        start, end = min(visits), max(visits)
        assert samples[start].cover > .98 and visits[start][3] == 0., (name, "open on entry")
        assert any(samples[i].cover < .05 and p[3] == 0. for i, p in visits.items()), (name, "no closed view")
        assert visits[end][3] > 90 and max(p[4] for p in visits.values()) > .99, (name, "missing reveal")
        assert any(p[5] for p in visits.values()), (name, "no reflected light")
        print(f"  chest visible {start}–{end}, opens to {max(p[3] for p in visits.values()):.1f} degrees")


def check_messages(name, lines, samples, states):
    """Inspect the physical lock and outgoing captions, including a reset between bites."""
    chained = []
    catches = {s["notice"] for s in states if s.get("catches") and s.get("notice")}
    seen = []
    for line in lines:
        if "Quest chain " in line:
            i, lift = line.split("Quest chain ")[-1].split()
            chained.append(int(i))
            assert abs(float(lift)) < .01, (name, i, "portcullis lifted through chains", lift)
        if "Quest banner " in line:
            i, kind, label = line.split("Quest banner ")[-1].split(maxsplit=2)
            s = samples[int(i)]
            if kind in ("1", "2"):
                assert s.origin == int(kind) and not s.arrived, (name, i, "stale banner", label)
            if any(label.endswith(c) for c in catches):
                assert kind == "1" and s.origin == 1 and not s.arrived, (name, i, "late catch", label)
                seen.append(int(i))
    if name == "ThroughTwelveRooms":
        assert any(not samples[i].arrived and samples[i].travel > .15 for i in chained), (
            name, "missing departure from the locked gate")
    if name == "PrestigePier":
        assert seen and max(seen) - min(seen) > 15, (name, "missing catch on departure", seen)
        print(f"  catch notice on the pier at {min(seen)}–{max(seen)}")


def check_opponents(name, lines, samples):
    """A rapid kill must not give the dying creature its successor's health."""
    bars = {}
    pending = {int(line.split("Quest pending opponent ")[-1]) for line in lines if "Quest pending opponent " in line}
    for line in lines:
        if "Quest bar " not in line:
            continue
        parts = line.split("Quest bar ")[-1].split(maxsplit=8)
        i, encounter, down = map(int, parts[:3])
        hp, cap, life, maximum, opacity = map(float, parts[3:8])
        shown, actor = parts[8].split("|")
        assert 0 <= opacity <= 1 and shown, (name, i, "invalid health bar")
        prev = bars.get(i - 1)
        if i in pending and i > 0:
            assert prev and (shown, cap, encounter, down, actor, hp) == prev, (name, i, "bar changed before the new mesh arrived")
        elif down:
            assert samples[i].survivor and hp == 0 and cap > 0 and opacity > 0, (name, i, "invalid defeat")
            assert prev and (shown, cap) == prev[:2], (name, i, "switched bar before collapse")
        else:
            assert (shown, hp, cap) == (actor, life, maximum), (name, i, "wrong opponent health")
        if prev and prev[4] and prev[2] != encounter and samples[i].travel >= 1:
            assert down, (name, i, "immediate refill on a killing blow")
        bars[i] = shown, cap, encounter, down, actor, hp
    if name in ("Handoff", "SwiftPond", "SwiftReels", "FieldSwitch", "SameName"):
        holds = [i for i, bar in bars.items() if bar[3]]
        assert holds, (name, "missing final reactions, refresh this trace")
        if name.startswith("Swift"):
            assert any(bars[i][4] for i in holds), (name, "no overlapping arrivals")
        print(f"  {len(holds)} frames of defeated opponents with empty health bars", flush=True)


def check_support(name, air, planted):
    # A sideways IK root can put both feet underground for the entire
    # crossing. An empty sample must not pass as zero slip.
    if name == "Trail" or name in DEPARTURES:
        assert planted, (name, "no planted heel")
        assert air and min(air)[0] >= -1.2, (name, "boot through ground", min(air, default=None))
    assert max(planted, default=(0,))[0] < 1, (name, "supporting heel slid", max(planted))
    assert max(air, default=(0,))[0] < 2, (name, "both boots off ground", max(air))


def check(name, log, verbose=False):
    take = json.loads((TAKES / f"{name}.json").read_text())
    tick = next(iter(take.values()))["tickMs"]
    lines = log.read_text(errors="replace").splitlines()
    assert not any("Hero motion pose mismatch" in line or "Head attachment lost" in line for line in lines), (
        name, "visible pose diverged", log)
    if name == "BossEnrage":
        assert any("Quest review clock 1209600" in line for line in lines), "missing late-session replay"
    samples = [Sample.read(line) for line in lines if TAG in line]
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
    check_support(name, air, planted)
    if name in DEFAULT and name != "Handoff":
        assert seams, f"{name} never travelled"
    check_pail(name, lines, samples, states)
    check_coffer(name, lines, samples)
    check_messages(name, lines, samples, states)
    check_opponents(name, lines, samples)
    if name in TRIPS:
        # The real-time simulation caught the fish. Verify the entire
        # presentation, from an adventuring lane back to a live enemy.
        piers = [i for i in seams if samples[i].rod != samples[i-1].rod]
        assert len(piers) == (4 if name == "TwoPonds" else 2), (name, "pier cuts", piers)
        for j in range(0, len(piers), 2):
            into, out = piers[j:j+2]
            end = piers[j+2] if j+2 < len(piers) else len(samples)
            assert (samples[into].origin, samples[into].target) == (0, 1)
            assert (samples[out].origin, samples[out].target) == (1, 0)
            assert any(abs(s.angle) > 175 and s.rod for s in samples[into:out])
            assert all(s.rod and not s.enemy and not s.impact for s in samples[into:out]), (name, "fight on pier")
            assert all(not s.rod for s in samples[out:end])
            assert any(s.enemy for s in samples[out:end] if s.travel >= 1), (name, out, "no opponent between trips")
        if any(row[0] == "Weapon" and row[2] == "Spear" for row in states[0]["equipment"]):
            # Measure in reference pixels through the actual camera, including
            # its shift when the prestige panel opens.
            visor = [(float(gap), int(frame)) for frame, gap in
                     (line.split("Quest visor ")[1].split() for line in lines if "Quest visor " in line)]
            assert visor and min(visor)[0] >= VISOR_GAP, (name, "spear across face", min(visor, default=None))
            print(f"  {min(visor)[0]:.1f} px minimum eye clearance during spear transfer")
        assert all(not s.rod for s in samples[:piers[0]])
        assert any(f.get("catches") for f in states) == (name != "PrestigeSetup")
    if name in RESETS:
        outfits = [tuple(map(int, line.split("Quest outfit ")[-1].split()))
                   for line in lines if "Quest outfit " in line]
        assert len(outfits) == len(samples), (name, "missing equipment trace")
        reset = next(i for i, s in enumerate(states) if s["prestige"] != states[0]["prestige"])
        first = math.ceil(reset * tick * .03)
        assert into < first < out and states[reset]["level"] == 1
        assert not any(row[2] for row in states[reset]["equipment"])
        original = sum(bool(row[2]) for row in states[0]["equipment"])
        for i, actual, shown, level, equipped in outfits:
            assert actual == shown == states[i * 1000 // (30 * tick)]["prestige"], (name, "stale prestige", i)
            if i == first:
                assert level == 1, (name, "stale level", i)
            if i < out:
                assert equipped == original, (name, "changed outfit on the pier", i)
            if i == out:
                assert not equipped and samples[i].cover > .98, (name, "outfit change outside fade", i)
        contact = next(s for s in samples[out:] if s.impact)
        assert contact.travel >= 1, (name, "first impact during exit", contact.frame)
        heals = [tuple(map(int, line.split("Quest heal ")[-1].split()))
                 for line in lines if "Quest heal " in line]
        earned = [s["healed"] for s in states[reset:] if s["healed"]]
        assert [amount for i, amount, hp in heals] == earned, (name, "lost healing", heals, earned)
        assert all(i >= out and hp > states[reset]["hp"] for i, amount, hp in heals), (
            name, "heal appeared before the health meter changed", heals)
        print(f"  prestige at {first}, equipment changed under cover at {out}, first impact at {contact.frame}")
    if name in MENUS:
        # Live panels must follow their actual inputs, even in a queued reel.
        pages = [tuple(map(int, line.split("Quest menu ")[-1].split()))
                 for line in lines if "Quest menu " in line]
        expected = [(i, 1, 1, 1) for i in range(len(samples)) if states[i * 1000 // (30 * tick)]["panel"]]
        assert pages == expected and pages, (name, "panel outlived input", pages[-1:], expected[-1:])
        print(f"  open panel matches all {len(pages)} frames and closes on input", flush=True)
    if name == "DryLand":
        assert seams and any(s.rod and abs(s.angle) > 175 for s in samples)
        assert all(not s.rod for s in samples[seams[0]:])
    if name in DEPARTURES:
        leaving = [s for s in samples if not s.arrived and s.cover < .5]
        won = name == "BossVictory"
        assert leaving and seams, (name, "missing departure")
        assert all(bool(s.retreat) != won for s in leaving), (name, "wrong outcome")
        if won:
            assert max(s.root[1] for s in leaving) > leaving[0].root[1] + 60, name
        else:
            assert any(s.survivor and abs(s.angle) > 165 for s in leaving), (name, "no turn away")
            # Allow the impact recoil, but never a forward stride through the survivor.
            advance = [s.root[1] - leaving[0].root[1] for s in leaving]
            assert max(advance) < 30 and min(advance) < -45, (name, min(advance), max(advance))
        if name != "DungeonDeath":
            cards = {line.split("Quest boss card ")[1] for line in lines if "Quest boss card " in line}
            assert cards == ({"BOSS DEFEATED"} if won else {"RETREAT"}), (name, cards)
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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("takes", nargs="*")
    parser.add_argument("--departures", action="store_true", help="record and replay boss and dungeon exits")
    parser.add_argument("--fishing", action="store_true", help="round trips, book interruptions and all 25 species")
    parser.add_argument("--book", action="store_true", help="repeat with Character and Journey toggled")
    parser.add_argument("--figure", choices=("male", "female"), default="male", help="which hero walks")
    parser.add_argument("--port", type=int, help="for Unreal's tool server. Walks run one at a time with it")
    parser.add_argument("--logs", action="store_true", help="use existing Unreal route traces")
    parser.add_argument("--verbose", action="store_true")
    parser.add_argument("--batch", action="store_true", help="reload the map between ordinary departures")
    args = parser.parse_args()
    if args.batch and (not args.departures or args.book or args.logs):
        parser.error("--batch requires --departures without --book or --logs")
    if args.departures:
        if args.takes or args.fishing:
            parser.error("use --departures by itself")
        if not args.logs:
            env = {k: v for k, v in os.environ.items() if not k.startswith("QUEST_")}
            subprocess.run(["cargo", "test", "--locked", "--manifest-path", "Bridge/Cargo.toml",
                            "regression::boss_and_dungeon_departures", "--", "--exact"],
                           cwd=ROOT, env=dict(env, QUEST_CAPTURE_FIXTURES="1"), check=True)
        args.takes = DEPARTURES
    if args.takes and args.fishing:
        parser.error("use --fishing without individual takes")
    keys = list(fishing_runs() if args.fishing else args.takes or DEFAULT)
    for key in keys:
        if not key.isidentifier() or not (TAKES / f"{key}.json").is_file():
            parser.error(f"Missing recording {key}")

    if args.batch:
        return departures(args.figure, args.port, args.verbose)

    def walk(key, read_book=False):
        if args.logs:
            return trace(key, args.figure, read_book)
        return run(key, args.port or host.free_port(), args.figure, read_book)

    def books(key):
        return args.book or (args.fishing and key in TRIPS and key not in MENUS)

    # A walk draws no picture and keeps its own take and trace, so walks can overlap. Read the results in order.
    with ThreadPoolExecutor(1 if args.port else host.headless_games(len(keys))) as pool:
        walks = {(key, book): pool.submit(walk, key, book) for key in keys
                 for book in ((False, True) if books(key) else (False,))}
        try:
            for key in keys:
                check(key, walks[key, False].result(), args.verbose)
                if books(key):
                    check_book(key, walks[key, False].result(), walks[key, True].result())
        except BaseException:
            for waiting in walks.values():
                waiting.cancel()
            raise


if __name__ == "__main__":
    main()
