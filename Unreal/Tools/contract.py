"""Hold the C++ readers to Unreal/Bridge/frame.contract, the list of every field Rust sends.

check    Fast. Each field C++ reads exists where it looks, with a type its accessor accepts.
         Each word C++ compares is one that Rust can send.
accept   Relearn the contract from the bridge tests after an intended change to a frame.
replay   Draw a real frame of each shape and state in Unreal. Needs a built game.
residency   Stress camera changes from the Deep on a ray-tracing GPU.
unread   List the fields that no C++ names.

The bridge tests check the other half, that Rust sends nothing outside the contract.
"""
from __future__ import annotations

import argparse
import copy
from collections import defaultdict
import json
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory
from typing import NamedTuple

import bridge
import frame_check
import host
import parallel_replay
import targets

ROOT = Path(__file__).resolve().parents[1]
BRIDGE = ROOT / "Bridge"
SOURCE = ROOT / "Source/Quest"
RULES = ROOT.parent / "QuestCore/src"
CONTRACT = BRIDGE / "frame.contract"
HEADER = SOURCE / "QuestContract.h"

# Where each file looks. The same name often exists in several panels, so a
# read outside these branches is an error even if another panel has the field.
BOARD = "panel.board<%s>"
DUELS = tuple(BOARD % kind for kind in ("Chess", "Go", "Gomoku", "Morris"))
SCOPES: dict[str, tuple[str, ...]] = {
    "Accounts.cpp": ("panel.accounts", "panel.lobby"),
    "QuestSession.cpp": ("panel", "panel.accounts"),
    "Aerodrome.cpp": (BOARD % "FlappyBird",),
    "Arcade.cpp": (BOARD % "Snake", BOARD % "Jezzball"),
    "Carvings.cpp": (BOARD % "Minesweeper", BOARD % "Sudoku"),
    "Chamber.cpp": (BOARD % "VaultWarden",),
    "Challenges.cpp": ("panel.board", "receipt"),
    "Chronicle.cpp": ("journal", "panel.board", "fish", "dungeon"),
    "CombatReadout.cpp": ("panel", "hits", "fish", "dungeon", "journal.enrage", "journal.ascension", "journal.ready"),
    "Debug.cpp": ("debug",),
    "Decisions.cpp": ("panel.decision",),
    "Descent.cpp": ("panel.deep",),
    "Exchange.cpp": ("panel.exchange",),
    "Foundry.cpp": (BOARD % "ShardFusion",),
    "Haven.cpp": ("panel.haven",),
    "Honors.cpp": ("panel.achievements",),
    "InterfaceAudio.cpp": ("panel",),
    "Invitations.cpp": (BOARD % "Menu",),
    "Lanterns.cpp": (BOARD % "RunicLights",),
    "Leviathan.cpp": ("panel.decision",),
    "Loom.cpp": ("panel.loom",),
    "Sigils.cpp": (BOARD % "RunicShift",),
    "Skyward.cpp": (BOARD % "FlappyBird",),
    "Smithy.cpp": ("panel.forge",),
    "Soulforge.cpp": ("panel.forge",),
    "Tablet.cpp": (BOARD % "Rune",),
    "Tactics.cpp": DUELS,
    "Warband.cpp": ("panel.deep",),
}

# Fields that review and capture tools add to a frame. Rust never sends them.
STAGED = {"studyHeight", "studyReply", "armView", "portraitDegrees", "fitting", "hoodDown",
          "reviewName", "reviewMenu", "reviewPoint", "reviewPad", "deepScene"}

# Reads of JSON that is not a frame.
ELSEWHERE = {
    ("BestiaryAudit.cpp", "zones"): "Roster.json, written by the art tools",
    ("TrialTour.cpp", "testInput"): "added by the viewport-tests build of the bridge",
    ("TrialTour.cpp", "error"): "inside testInput",
}
# Get accessors on a field that some frames leave out or send as null. Each of
# these reads runs only in a mode that always sends it. Prefer a Try accessor.
GUARDED = {
    "Haven.cpp": {"stormbreaker"},
    "Loom.cpp": {"highlightColor", "output"},
    "Rehearsal.cpp": {"account", "otherAccounts"},
    "Soulforge.cpp": {"failureLevel", "nextBonus", "penalty", "result"},
    "TrialTour.cpp": {"trialKind"},
    "Warband.cpp": {"affordable", "automatic", "callsign", "event", "gained", "promotable", "remaining"},
}
# Accessors given a computed name. Either every name it can be, or why it needs no check.
WRAPPER, SCENE = "the caller's literal is checked", "names a recorded scene"
COMPUTED: dict[tuple[str, str], str | tuple[str, ...]] = {
    ("Challenges.cpp", "K"): WRAPPER,
    ("CombatReadout.cpp", "Name"): WRAPPER,
    ("Exchange.cpp", "Pair.Key"): ("kills", "levels", "equipped", "missions"),
    ("InterfaceAudio.cpp", "Field"): WRAPPER,
    ("Meadow.cpp", "Shots[0]"): SCENE,
    ("Meadow.cpp", "Shots[Index]"): SCENE,
    ("Meadow.cpp", "Shots[Tick]"): SCENE,
    ("Meadow.cpp", "Shot"): SCENE,
    ("MeadowHUD.cpp", "K"): WRAPPER,
    ("QuestSession.h", "Key"): WRAPPER,
    ("Rehearsal.cpp", "Shots[ShotIndex]"): SCENE,
    ("Rehearsal.cpp", "Field"): WRAPPER,
    ("TrialTour.cpp", "Key"): WRAPPER,
    ("TrialTour.cpp", "Field"): WRAPPER,
}
# Text that Unreal itself chooses, on the left of a comparison.
OWN_WORDS = re.compile(r"ProbeMode|KeyName|Commands|GetFName|Mesh->GetName|EnvironmentVariable|\bMesh$|\bDetail$|\bVerb$")
# Commands of the game's own menu. They never reach Rust.
OWN_COMMAND = "Menu:"
# The list that a click stands on, in C++ and in the Rust that moves there.
PICKED = re.compile(r'\bPick\(TEXT\("(\w+)"\)')
PICKABLE = re.compile(r'\b(?:list|tabs|square)\("(\w+)"|\barea: "(\w+)"')
# Variables named after one field that hold another, or nothing from Rust.
ALIASES = {("Invitations.cpp", "id"): "kind", ("QuestSession.cpp", "mode"): None}

MENUS = ("Game", "Display", "Graphics", "Audio", "Controls", "Comfort", "Keyboard", "Quit")

# Each accessor, with the type it needs and the position of the field name.
STRING, BOOL, NUMBER, INT, LIST, OBJECT, ANY = "string", "bool", "number", "int", "list", "object", "any"
READERS = {
    "GetStringField": (STRING, 0), "TryGetStringField": (STRING, 0), "S": (STRING, 0), "Text": (STRING, 0),
    "GetBoolField": (BOOL, 0), "TryGetBoolField": (BOOL, 0), "B": (BOOL, 0), "Flag": (BOOL, 0),
    "GetNumberField": (NUMBER, 0), "TryGetNumberField": (NUMBER, 0), "N": (NUMBER, 0), "Amount": (NUMBER, 0),
    "Percent": (NUMBER, 0), "Estimate": (NUMBER, 1), "Value": (NUMBER, 1),
    "GetIntegerField": (INT, 0), "Number": (INT, 0), "Num": (INT, 0),
    "GetArrayField": (LIST, 0), "TryGetArrayField": (LIST, 0), "L": (LIST, 0), "Pair": (LIST, 0),
    "TrialPosition": (LIST, 1),
    "GetObjectField": (OBJECT, 0), "TryGetObjectField": (OBJECT, 0), "Object": (OBJECT, 0), "Read": (OBJECT, 0),
    "HasField": (ANY, 0), "HasTypedField": (ANY, 0), "TryGetField": (ANY, 0),
    "Changed": (ANY, 0), "Increased": (NUMBER, 0),
}
# Helpers in one file that share a name with a reader above but take two fields.
PAIRED = {("Warband.cpp", "Pair"): (NUMBER, 2)}
ACCEPTS = {STRING: {"string"}, BOOL: {"bool"}, NUMBER: {"int", "long", "number"}, INT: {"int"}, OBJECT: {"object"}}
# Names that only ever hold a whole frame, so the field is at the top.
FRAMES_HELD = re.compile(r"(?:\bRun\.|\b(?:Run\.)?\w*Frame->)$")
# Names that only ever hold an object from STAGED, so Rust sends nothing in it.
STAGED_HELD = re.compile(r"\b(?:Staged|Posed)\)?->$")


class Field(NamedTuple):
    path: str
    types: frozenset
    optional: bool

    @property
    def name(self):
        return re.split(r"[.>]", self.path)[-1]


def parse(text):
    fields = []
    for number, line in enumerate(text.splitlines(), 1):
        if not line or line.startswith("#"):
            continue
        path, _, types = line.partition("  ")
        if not types:
            raise SystemExit(f"{CONTRACT.name}:{number}: expected 'path  type'")
        fields.append(Field(path.rstrip("?"), frozenset(types.split("|")), path.endswith("?")))
    return fields


class Read(NamedTuple):
    file: str
    line: int
    accessor: str
    kind: str
    top: bool
    name: str


def uncommented(text):
    """Blank out comments, keeping every offset and line number."""
    pattern = r'"(?:[^"\\\n]|\\.)*"|//[^\n]*|/\*.*?\*/'
    return re.sub(pattern, lambda m: m[0] if m[0][0] == '"' else re.sub(r"[^\n]", " ", m[0]),
                  text, flags=re.S)


def arguments(text, start):
    """Split a call's arguments, given the offset just after its bracket."""
    found, depth, i, begin = [], 0, start, start
    quoted = re.compile(r'"(?:[^"\\\n]|\\.)*"')
    while i < len(text):
        c = text[i]
        if c == '"':
            i = quoted.match(text, i).end()
            continue
        if c in "([{":
            depth += 1
        elif c in ")]}" and depth:
            depth -= 1
        elif c in ")," and not depth:
            found.append(text[begin:i].strip())
            begin = i + 1
            if c == ")":
                break
        i += 1
    return found


LITERAL = re.compile(r'TEXT\("([^"]*)"\)')


def reads(file, text):
    """Find each field name given to an accessor, and accessors given a computed name."""
    text = uncommented(text)
    found, computed = [], []
    for match in re.finditer(r"([\w>.\])-]*?)\b(%s)(?:<[^<>()]*>)?\(" % "|".join(READERS), text):
        owner, accessor = match[1], match[2]
        if STAGED_HELD.search(owner):
            continue
        kind, position = READERS[accessor]
        count = 1
        if (file, accessor) in PAIRED:
            kind, count = PAIRED[file, accessor]
        # On a board Text() draws a label, and Number() formats one.
        if accessor in ("Text", "Number") and not owner.endswith("Run."):
            if accessor == "Text":
                continue
            kind = NUMBER
        given = arguments(text, match.end())
        if len(given) <= position:
            continue
        given = ", ".join(given[position:position + count])
        line = text.count("\n", 0, match.start()) + 1
        top = bool(FRAMES_HELD.search(owner))
        names = LITERAL.findall(given)
        if not names and re.fullmatch(r"\w+", given):
            # A loop over names, as in `for (const TCHAR *Key : {TEXT("a"), ...})`.
            loops = re.findall(r"for \([^;{}]*\b%s : \{([^}]*)\}\)" % given, text[:match.start()])
            names = LITERAL.findall(loops[-1]) if loops else []
        # FParse::Value(Line, TEXT("Name="), ...) reads the command line.
        found += [Read(file, line, accessor, kind, top, name) for name in names if not name.endswith("=")]
        if not names and "Field" in accessor and "TCHAR" not in given:
            computed.append(Read(file, line, accessor, kind, top, given))
    return found, computed


def accepts(kind, types):
    if kind == ANY:
        return True
    if kind == LIST:
        return any(t == "list" or t.startswith("[") for t in types)
    if kind == STRING and any(t.startswith('"') for t in types):
        return True
    return bool(ACCEPTS[kind] & types)


def within(field, file):
    """Whether this file looks here, or on the way to where it looks."""
    return file not in SCOPES or any(
        field.path == scope or field.path.startswith((scope + ".", scope + "[", scope + "<"))
        or scope.startswith((field.path + ".", field.path + "<"))
        for scope in SCOPES[file])


def wrong(read, named):
    """Explain why this read cannot work, or return nothing. `named` has every field of its name."""
    if read.name in STAGED or (read.file, read.name) in ELSEWHERE:
        return None
    if not named:
        return "Rust sends no such field"
    # A few helpers see both the frame and one panel, so the top level is always in reach.
    near = [f for f in named if f.path == read.name or not read.top and within(f, read.file)]
    if not near:
        where = "the top of the frame" if read.top else " or ".join(SCOPES[read.file])
        return f"not in {where}. Rust sends it as {', '.join(f.path for f in named[:4])}"
    if not any(accepts(read.kind, f.types) for f in near):
        return f"{read.accessor} cannot read " + " or ".join(sorted({"|".join(sorted(f.types)) for f in near}))
    absent = all(f.optional or "null" in f.types for f in near)
    if absent and read.accessor.startswith("Get") and read.name not in GUARDED.get(read.file, ()):
        return f"some frames have no {near[0].path}. Use Try{read.accessor}, or list a guarded read in GUARDED"
    return None


def vocabulary(fields):
    """Collect the words of every field that has a fixed list, by its name."""
    words = defaultdict(set)
    for field in fields:
        words[field.name] |= {t.strip('"') for t in field.types if t.startswith('"')}
    # The panel that is open and the board that is played are words as well.
    words["kind"] |= set(re.findall(r"^panel\.board<(\w+)>", "\n".join(f.path for f in fields), re.M))
    words["kind"] |= {f.name for f in fields if re.fullmatch(r"panel\.\w+", f.path)}
    return {name: found for name, found in words.items() if found}


def compared(file, text):
    """Find each comparison with a literal, and the field on its left when that is known."""
    text = uncommented(text)
    field = r'(?:Get\w*Field|\bS|\bText)\(TEXT\("(\w+)"\)\)'
    assigned = [(m.start(), m[1], m[2]) for m in re.finditer(r"\b(\w+) = [^;,=]*?%s(?=\s*[;,])" % field, text)]
    for match in re.finditer(r"([^\s!&|?:,;{}]*)\s*(?:==|!=)\s*TEXT\(\"([^\"]*)\"\)", text):
        left, word = match[1], match[2]
        if direct := re.search(field + r"\)*$", left):
            name = direct[1]
        else:
            variable = re.search(r"\w*$", left)[0]
            earlier = [source for start, target, source in assigned if target == variable and start < match.start()]
            name = earlier[-1] if earlier else variable.lower()
        yield text.count("\n", 0, match.start()) + 1, left, name, word


def rust_words():
    """Every quoted string and name in the rules and the bridge, such as a boss or a rarity."""
    found = set()
    for folder in (RULES, BRIDGE / "src"):
        for path in folder.rglob("*.rs"):
            text = path.read_text(encoding="utf-8")
            found |= set(re.findall(r'"((?:[^"\\\n]|\\.)*)"', text)) | set(re.findall(r"\b[A-Z]\w+\b", text))
    return found


def sources():
    paths = sorted(SOURCE.glob("*.cpp")) + sorted(SOURCE.glob("*.h"))
    return {path.name: path.read_text(encoding="utf-8") for path in paths if path != HEADER}


def problems(fields, files, known):
    words, named = vocabulary(fields), defaultdict(list)
    for field in fields:
        named[field.name].append(field)
        if field.types in ({"null"}, {"unseen"}):
            yield (f"{CONTRACT.name}: no test ever renders {field.path}, so its shape is unknown. "
                   "Stage it in Bridge/src/contract/stages.rs")
    for file, text in files.items():
        found, computed = reads(file, text)
        for read in found:
            if reason := wrong(read, named[read.name]):
                yield f"{file}:{read.line}: \"{read.name}\": {reason}"
        for read in computed:
            names = COMPUTED.get((file, read.name), ())
            for name in names if isinstance(names, tuple) else ():
                if reason := wrong(read._replace(name=name), named[name]):
                    yield f"{file}:{read.line}: \"{name}\": {reason}"
            if not names:
                yield (f"{file}:{read.line}: {read.accessor}({read.name}) hides which field it reads. "
                       "Use a literal, or explain it in COMPUTED in Tools/contract.py")
        for line, left, name, word in compared(file, text):
            if not word or word.startswith(OWN_COMMAND) or OWN_WORDS.search(left) or ALIASES.get((file, name), name) is None:
                continue
            name = ALIASES.get((file, name), name)
            if name in words:
                if word not in words[name]:
                    yield f"{file}:{line}: no `{name}` is \"{word}\". Rust sends {', '.join(sorted(words[name]))}"
            elif word not in known:
                yield f"{file}:{line}: \"{word}\" is not a name in QuestCore or the bridge"


def strays(files, pointer):
    """Lists that C++ lets a mouse pick from, but that Rust would ignore."""
    known = {a or b for a, b in PICKABLE.findall(pointer)}
    for file, text in files.items():
        for match in PICKED.finditer(text):
            if match[1] not in known:
                line = text.count("\n", 0, match.start()) + 1
                yield f"{file}:{line}: Bridge/src/pointer.rs has no list named \"{match[1]}\", so a click does nothing"


def header():
    exported = "\n".join(
        f"using F{export.name.title().replace('_', '')} = "
        f"{bridge.TYPES[export.result][0]}{'' if bridge.TYPES[export.result][0].endswith('*') else ' '}"
        f"(*)({', '.join(bridge.TYPES[kind][0] for kind in export.arguments)});"
        for export in bridge.exports())
    return f"""// Written by Unreal/Tools/contract.py accept. Do not edit.
#pragma once

#include "CoreMinimal.h"

// The frame.contract that these C++ readers were checked against. The library
// carries its own, and FQuestSession refuses one that differs.
inline constexpr uint64 QuestContract = 0x{bridge.fingerprint(CONTRACT.read_bytes()):016x};

// The exports of Unreal/Bridge/src/lib.rs.
{exported}
"""


def check():
    fields = parse(CONTRACT.read_text(encoding="utf-8"))
    files = sources()
    # The replay names its own menu pages in reviewMenu. Rust never does.
    found = list(problems(fields, files, rust_words() | set(MENUS)))
    found += strays(files, (BRIDGE / "src/pointer.rs").read_text(encoding="utf-8"))
    if not HEADER.is_file() or HEADER.read_text(encoding="utf-8") != header():
        found.append(f"{HEADER.name} does not match frame.contract and Bridge/src/lib.rs. "
                     "Run python3 -B Unreal/Tools/contract.py accept")
    if found:
        raise SystemExit("\n".join([*found, f"{len(found)} C++ reads or comparisons break the frame contract"]))
    count = sum(len(reads(file, text)[0]) for file, text in files.items())
    print(f"{count} C++ reads match the {len(fields)} fields in {CONTRACT.name}")


def learn(folder):
    """Describe the frames of the whole bridge suite from nothing."""
    learned = Path(folder) / "frame.contract"
    environment = bridge.cargo_environment(QUEST_LEARN_CONTRACT=str(learned))
    # The first two compare the file being replaced. The others draw no frame and
    # stay red during a QuestCore bump until a person accepts the new figures.
    skip = [f"contract::tests::{name}" for name in
            ("the_words_in_the_file_match_their_lists", "the_file_is_written_the_way_it_reads")]
    skip += ["golden::", "lock_matches_the_sources"]
    command = ["cargo", "test", "--quiet", "--locked", "--", *(f"--skip={name}" for name in skip)]
    # The suite writes thousands of saves. In memory none of them waits for the drive.
    with host.memory_folder() as memory, TemporaryDirectory(dir=memory) as scratch:
        if memory:
            environment["TMPDIR"] = scratch
        result = subprocess.run(command, cwd=BRIDGE, env=environment, text=True,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if result.returncode:
        raise SystemExit(f"{result.stdout}\nThe bridge tests failed, so the contract is unchanged")
    return learned


def accept():
    with TemporaryDirectory() as folder:
        learned = learn(folder).read_text(encoding="utf-8")
    before, after = CONTRACT.read_text(encoding="utf-8").splitlines(), learned.splitlines()
    for line in sorted(set(before) - set(after)):
        print("-", line)
    for line in sorted(set(after) - set(before)):
        print("+", line)
    # Rust embeds these exact bytes and the editor checks their fingerprint.
    CONTRACT.write_bytes(learned.encode("utf-8"))
    HEADER.write_bytes(header().encode("utf-8"))
    print("The contract is up to date" if before == after else "Review the changes above, then rebuild Unreal")
    check()


def seal(frames):
    """One floor before and after its seal breaks. Unreal logs a hall that stays rock."""
    for frame in frames:
        deep = (frame["panel"] or {}).get("deep")
        # Unreal has thirty layers, and a report or a question takes its camera away.
        if (deep and deep["mode"] == "Layers" and not deep["modal"] and 0 < len(deep["world"]["layers"]) < 30
                and deep["selected"] == len(deep["world"]["layers"]) - 1):
            break
    else:
        raise SystemExit("The bridge tests never looked at the lowest layer of the Deep")
    shots = {"SealShut": copy.deepcopy(frame), "SealBroken": copy.deepcopy(frame)}
    for name, shot in shots.items():
        layers = shot["panel"]["deep"]["world"]["layers"]
        for layer in layers:
            layer["cleared"] = layer is not layers[-1] or name == "SealBroken"
    return shots


def recorded_frames():
    with TemporaryDirectory() as folder:
        lines = learn(folder).with_suffix(".jsonl").read_text(encoding="utf-8").splitlines()
    return [json.loads(line) for line in lines]


def residency():
    """Keep the same road meshes alive across two visits, including one to a cached set."""
    frames = recorded_frames()
    deep = next(f for f in frames if ((f["panel"] or {}).get("deep") or {}).get("world"))
    road = next(f for f in frames if f["place"] == deep["place"] and not f["panel"]
                and not f.get("dungeon") and not f.get("fish"))
    flight = next(f for f in frames if ((f["panel"] or {}).get("board") or {}).get("kind") == "FlappyBird")
    shots = {"RoadStart": road, "DeepOpen": deep, "RoadReturn": road, "DeepAgain": deep, "RoadAgain": road,
             "DeepBeforeFlight": deep, "DirectFlight": flight, "RoadAfterFlight": road}
    pool = "r.RayTracing.ResidentGeometryMemoryPoolSizeInMB"
    log = frame_check.run("Residency", shots, host.free_port(), [f"{pool} 32"], capture=True)
    if "Ray tracing is enabled." not in log or f'{pool} = "32"' not in log:
        raise SystemExit("The residency check needs ray tracing enabled and a 32 MB test pool")
    print("Deep to road and Deep to flight passed with ray tracing enabled")


def replay_shots():
    """Learn fresh bridge frames and add every UI and transition case for Unreal."""
    shots = {f"Shape{i:03}": frame for i, frame in enumerate(recorded_frames())}
    # Meadow.cpp opens a page of the journal for these names. A pending
    # unlock or reward takes precedence and would hide every sheet.
    visible = (f for f in shots.values() if not f["panel"] and not f.get("receipt")
               and f["journal"].get("objective"))
    fullest = max(visible, key=lambda frame: len(json.dumps(frame["journal"])))
    shots.update({f"Sheet{page}": fullest for page in ("", "Gear", "Path", "Log", "Deep")})
    # Every page of the game's own menu, over the road.
    road = next(frame for frame in shots.values() if not frame["panel"] and not frame.get("dungeon"))
    shots.update({f"Menu{page}": dict(road, reviewMenu=page) for page in MENUS})
    shots.update(seal(shots.values()))
    # Check the return to the road, including the final capture's controls.
    shots["Last"] = road
    return {name: dict(frame, reviewName=name) for name, frame in shots.items()}


def prepare_replay(path):
    """Only verify.py splits replay across two workers. The file belongs to one run."""
    shots = replay_shots()
    with path.open("x", encoding="utf-8") as stream:
        json.dump(shots, stream)
    print(f"Prepared {len(shots)} replay shots")


def replay(path=None):
    """Run the C++ so that a read the static check can't see is logged by Unreal."""
    shots = replay_shots() if path is None else json.loads(path.read_text(encoding="utf-8"))
    # These captures check menu targets and frame data at the gameplay preset.
    print(f"Starting Quest replay with {len(shots)} shots", flush=True)
    if parallel_replay.enabled() and len(shots) >= 3:
        log = parallel_replay.capture(shots, scratch=path.parent if path else None, preset="Smooth")
    else:
        log = frame_check.run("Contract", shots, host.free_port(), [], capture=True, queue_writes=True, preset="Smooth")
    print(f"Unreal drew {len(shots)} frames without a presentation error")
    if not any(row.press == "JourneyNote:0" for row in targets.read(log).get("SheetPath", [])):
        raise SystemExit("The Journey replay did not expose its main quest")
    targets.check(log, list(shots))


def unread():
    named = set()
    for text in sources().values():
        named |= set(LITERAL.findall(text))
    for field in parse(CONTRACT.read_text(encoding="utf-8")):
        if re.fullmatch(r"\w+", field.name) and field.name not in named:
            print(field.path)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = {f.__name__: f for f in (check, accept, replay, residency, unread)}
    stages = {"prepare-replay": prepare_replay, "draw-replay": replay}
    parser.add_argument("command", choices=[*commands, *stages])
    parser.add_argument("shots", type=Path, nargs="?", help="private file for verify.py's two replay stages")
    args = parser.parse_args()
    if args.command in stages:
        if not args.shots:
            parser.error(f"{args.command} needs a shots file")
        stages[args.command](args.shots)
    elif args.shots:
        parser.error(f"{args.command} takes no shots file")
    else:
        commands[args.command]()
