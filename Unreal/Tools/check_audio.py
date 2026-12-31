"""Exercise a private listener's actual Unreal master mix on a fresh account."""
from array import array
from pathlib import Path
import sys
import time
from uuid import uuid4
import wave

from gameplay_audio import LIBRARY, MASTERS, MUSIC, PRODUCTION, REVIEW
from playtest import Game, ROOT


def peak(path):
    # Unreal finishes writing on a worker after the command has returned.
    deadline = time.monotonic() + 15
    while time.monotonic() < deadline:
        try:
            with wave.open(str(path)) as clip:
                count = clip.getnframes()
                if clip.getsampwidth() != 2 or count < clip.getframerate() // 2:
                    raise ValueError("Expected at least half a second of PCM16")
                data = clip.readframes(count)
                if len(data) == count * clip.getnchannels() * 2:
                    samples = array("h", data)
                    return max(map(abs, samples))
        except (OSError, EOFError, wave.Error):
            pass
        time.sleep(.1)
    raise RuntimeError(f"Unfinished recording {path}")


def check(game):
    log = Path(game.running()["folder"]) / "game.log"
    errors = []

    def record(name, seconds=2, silent=False):
        label = f"{game.account}-{name}"
        game.send(["mix start", f"wait {seconds}", f"mix stop {label}", "wait 0.4"])
        value = peak(ROOT / "Saved/BouncedWavFiles" / (label + ".wav"))
        print(f"{name} peak {value}/32768", flush=True)
        if (silent and value > 1) or (not silent and not 10 < value < 32767):
            errors.append(f"{name} unexpected peak {value}")

    def levels(**settings):
        game.send([f"send Menu:Set:{key}Volume:{value}" for key, value in settings.items()] + ["wait 1.6"])

    game.send(["wait 2"])
    record("Roster")
    game.send(["type Nia", "key Right", "key Enter", "wait 0.4", "key Enter"])
    game.skip_opening()
    record("Combat", 9)
    game.send(["send Menu:Open", "press Menu:Row:1", "press Menu:Tab:2"])
    levels(Music=0)
    record("Environment")
    levels(Effects=0)
    record("BothMuted", silent=True)
    levels(Music=100)
    record("Music")
    levels(Master=0, Effects=100)
    record("MainMuted", silent=True)
    levels(Master=100, Music=80)
    game.send(["key Escape", "key Escape", "wait 1"])
    record("Restored")
    game.send(["send Debug:Do:jump.zone:2", "wait 5"])
    record("Forest")
    game.send(["film Haven", "wait 3"])
    record("Haven")
    game.send(["key Escape", "wait 3"])
    record("Return")
    trace = log.read_text(errors="replace")
    for token in ("Quest gameplay audio ready", "Quest bed Meadow", "Quest bed Forest", "Quest cue Swing",
                  "Quest mix Music 0.0000", "Quest mix Effects 0.0000", "Quest scene Haven set up"):
        if token not in trace:
            errors.append("Missing " + token)
    scenes = trace.split("Quest cinematic handoff 1")[1:]
    if len(scenes) < 2:
        errors.append("Expected both the opening and Haven")
    for scene in scenes:
        during, end, after = scene.partition("Quest cinematic handoff 0")
        if "Quest cue " in during or "Quest bed " in during:
            errors.append("Gameplay started audio during a scene")
        if not end or "Quest bed " not in after:
            errors.append("No return to gameplay after a scene")
    # Freeze the simulation on the road. A retreat to zone 28 or a dungeon
    # discovered within zone 29 legitimately starts a different score.
    offset = log.stat().st_size
    game.send(["send Debug:Do:speed:0", "send Debug:Do:jump.zone:29", "wait 4"])
    frame = game.frame()
    if (frame["zoneId"] != 29 or frame["debug"]["speed"] != "Paused" or frame["dungeon"] or
            frame["fish"] or frame["panel"]):
        raise SystemExit(f"Expected the paused Threshold road. See {log}")
    record("Threshold")
    game.send(["send Menu:Open", "press Menu:Row:1", "press Menu:Tab:2"])
    levels(Effects=0)
    record("ThresholdMusic", silent=True)
    quiet = log.read_bytes()[offset:].decode(errors="replace")
    if "Quest bed Cavern " not in quiet or any("Quest bed " + theme + " " in quiet for theme in MUSIC):
        errors.append("Music broke the Threshold's quiet")
    levels(Effects=100)
    game.send(["key Escape", "key Escape", "wait 0.5"])
    # Exercise rapid criticals separately, with the combat clock running.
    game.send(["send Debug:Do:jump.zone:50", "send Debug:Do:speed:1", "wait 3"])
    offset = log.stat().st_size
    record("Contacts", 6)
    late = log.read_bytes()[offset:].decode(errors="replace")
    if late.count("Quest cue Critical") > 3 or not any("Quest cue " + cue in late for cue in ("Plate", "Hide")):
        errors.append("Critical accents crowded out ordinary contacts")
    game.send(["send Debug:Do:play.0", "wait 2"])
    if "board" not in (game.frame().get("panel") or {}):
        errors.append("The challenge did not open")
    offset = log.stat().st_size
    game.send(["key Right", "key Enter", "wait 1", "send Debug:Do:game.win", "wait 2"])
    board = log.read_bytes()[offset:].decode(errors="replace")
    if "Quest cue Milestone" not in board or "Quest cue Victory" in board or "Quest cue Retreat" in board:
        errors.append("Expected the board result without a field result")
    # The lobby frame arrives before the camera leaves the road. Never
    # restart the road mix under the transition, even for a single frame.
    game.send(["send Debug:Do:jump.vessel", "send Debug:Do:speed:0", "wait 4"])
    offset = log.stat().st_size
    game.send(["press Menu:Open", "press Menu:Row:3", "wait 2"])
    passage = log.read_bytes()[offset:].decode(errors="replace")
    starts = [line.partition("Quest bed ")[2].split()[0] for line in passage.splitlines() if "Quest bed " in line]
    if "lobby" not in (game.frame().get("panel") or {}) or sorted(starts) != ["Meadow", "Stream"]:
        errors.append(f"Expected one return to roster, heard {starts}")
    if errors:
        raise SystemExit(f"{', '.join(errors)}. See {log}")
    print("Gameplay, independent category mutes, master mute, travel, scene return, board priority and roster passed.")


def main():
    bank, waves = (REVIEW, LIBRARY) if "-QuestLightBlade" in sys.argv else (PRODUCTION, MASTERS)
    missing = sorted(name for name in waves if not (ROOT / "Content" / bank / (name + ".uasset")).is_file())
    if missing:
        raise SystemExit(f"Install {bank} with gameplay_audio.py first. Missing {', '.join(missing)}")
    game = Game("Audio" + uuid4().hex[:10])
    try:
        game.start(False, ["-QuestAudioTrace", *sys.argv[1:]], audio=True)
        check(game)
    finally:
        game.stop()


if __name__ == "__main__":
    main()
