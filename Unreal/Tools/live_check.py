#!/usr/bin/env python3
"""Run live viewport tests against a disposable Quest profile in UE5."""
import argparse
import json
import os
from pathlib import Path
from shutil import copyfile
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
SAVED = ROOT / "Saved"
ENGINE = Path(os.environ.get("UE_ROOT", "/Users/Shared/Epic Games/UE_5.9"))
EDITOR = ENGINE / "Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
DECK = SAVED / "Playtests"


def test(mode, checkpoint, port):
    DECK.mkdir(parents=True, exist_ok=True)
    log = DECK / f"{mode}.log"
    with TemporaryDirectory(prefix="probe-", dir=DECK) as folder:
        profiles = Path(folder) / "Saved/QuestProfiles"
        profiles.mkdir(parents=True)
        env = os.environ.copy()
        env.update(QUEST_UNREAL_SAVE="1", QUEST_DIR=str(profiles))
        for option in ("QUEST_UNREAL_ROSTER", "QUEST_ACT2", "QUEST_DEBUG"):
            env.pop(option, None)
        if mode == "New":
            env["QUEST_UNREAL_ROSTER"] = "1"
        else:
            # Only import checkpoints from the isolated original-clock run.
            if checkpoint is None:
                candidates = list((SAVED / "Ascent").glob("run-*/save-*/rowan.json"))
                if not candidates:
                    raise SystemExit("Run ascent.py first for the late-game tests")
                checkpoint = max(candidates, key=lambda path: int(path.parent.name[5:])).parent
            checkpoint = checkpoint.resolve()
            if (SAVED / "Ascent").resolve() not in checkpoint.parents:
                raise SystemExit("Choose an isolated Ascent save")
            for filename in ("rowan", "loom", "deep", "haven", "enhancement", "achievements"):
                src = checkpoint / f"{filename}.json"
                if src.exists():
                    copyfile(src, profiles / src.name)
            print(f"{mode} from {checkpoint.name}", flush=True)
        with log.open("w") as stream:
            result = subprocess.run([
                str(EDITOR), str(ROOT / "Quest.uproject"), "-game", "-RenderOffscreen",
                "-unattended", "-NoSplash", "-NoSound", "-NoP4", "-windowed",
                "-ResX=1600", "-ResY=900", "-ForceRes", "-stdout", "-FullStdOutLogOutput",
                "-QuestRelease", "-Messaging", f"-port={port}", f"-QuestProbe={mode}",
            ], env=env, stdout=stream, stderr=subprocess.STDOUT, timeout=240)
        output = log.read_text(errors="replace")
        errors = False
        for line in output.splitlines():
            if any(part in line for part in ["Error:", "Fatal error", "Ensure condition failed"]):
                print(line)
                errors = True
            elif "Quest probe" in line:
                print(line)
        if result.returncode or "Quest probe passed" not in output or errors:
            raise SystemExit(f"Check {log}")
        if mode == "New":
            hero = json.loads((profiles / "nia.json").read_text())
            assert hero["character_name"] == "Nia", "Incorrect saved character"
        print(f"Passed {mode}, log at {log}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=["Go", "New", "Panels"], nargs="+")
    parser.add_argument("--checkpoint", type=Path)
    parser.add_argument("--port", type=int, default=8031)
    args = parser.parse_args()
    for mode in args.mode:
        test(mode, args.checkpoint, args.port)
