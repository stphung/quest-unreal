#!/usr/bin/env python3
"""Run live viewport tests against a disposable Quest profile in UE5."""
import argparse
from contextlib import nullcontext
import json
import os
from pathlib import Path
from shutil import copyfile
import subprocess
from tempfile import TemporaryDirectory
from unittest.mock import patch

import bridge
from editor_log import has_presentation_error
import host
import viewport_movie

ROOT = Path(__file__).resolve().parents[1]
SAVED = ROOT / "Saved"
EDITOR = host.EDITOR
DECK = SAVED / "Playtests"


def copy_profile(checkpoint, target):
    for filename in ("rowan", "loom", "deep", "haven", "enhancement", "achievements"):
        src = checkpoint / f"{filename}.json"
        if src.is_symlink():
            raise SystemExit("Choose a self-contained Ascent save")
        if src.exists():
            copyfile(src, target / src.name)


def departure_checkpoint(candidates, env, ready):
    # Recorded tick data can predate the current launch gates. Ask the same
    # release bridge as UE, on fresh copies because opening a session saves it.
    library = bridge.load(release=True)
    root = (SAVED / "Ascent").resolve()
    paths = [p for p in candidates if root in p.parent.resolve().parents and not p.is_symlink()]

    # Prefer a late, post-signal test. A run can meet every gate on the
    # signal itself, in which case use the preceding save for the locked test.
    def priority(p):
        return bool(json.loads(p.read_bytes()).get("vessel_signal_discovered")), p.stat().st_mtime_ns

    for path in sorted(paths, key=priority, reverse=True):
        with TemporaryDirectory() as tmp:
            save = Path(tmp) / "Saved/QuestProfiles"
            save.mkdir(parents=True)
            copy_profile(path.parent, save)
            with patch.dict(os.environ, dict(env, QUEST_DIR=str(save)), clear=True):
                session = library.quest_start()
                if not session:
                    continue
                try:
                    if json.loads(library.quest_step(session))["journal"]["ready"] is ready:
                        return path.parent
                finally:
                    library.quest_stop(session)
    raise SystemExit("Run ascent.py through LaunchReady to generate both locked and eligible saves")


def test(mode, checkpoint, port, native=False, opponent_fps=None, match=None, film=False, publish=False,
         departure_file=None):
    """A match optionally selects a separate test build. The regular launcher is unchanged."""
    if (mode == "Victories") != (match is not None):
        raise ValueError("Use play_victories.py for a complete challenge")
    if (film or publish) and mode not in viewport_movie.GUIDES and not (mode == "Departure" and not publish):
        raise ValueError("Choose a menu guide, or use Departure --film for a short proof without publishing")
    DECK.mkdir(parents=True, exist_ok=True)
    log = DECK / f"{mode}-{port}.log" if not match else match.log
    importing = mode in ("Import", "MixedImport")
    preview = mode == "DeparturePreview"
    departure = mode.startswith("Departure") and not preview
    if departure_file and not (preview or departure):
        raise ValueError("Use --departure-file with a Departure test")
    # The import picker displays the folder path. In a public recording
    # keep the real user name and checkout path out of the picture.
    source = (TemporaryDirectory(prefix="quest-import-", dir=host.PLAIN)
              if importing and (film or publish) else nullcontext())
    with TemporaryDirectory(prefix="probe-", dir=DECK) as folder, source as sample:
        skipped = {"Faded.json", "Split.json", "Torn.json"} if mode == "MixedImport" else set()
        profiles = Path(folder) / "Saved/QuestProfiles"
        profiles.mkdir(parents=True)
        env = os.environ.copy()
        terminal = Path(sample or folder) / "Terminal"
        for option in ("QUEST_IMPORT_REVIEW", "QUEST_IMPORT_SOURCE", "QUEST_TERMINAL_ROOT"):
            env.pop(option, None)
        env.update(QUEST_UNREAL_SAVE="1", QUEST_DIR=str(profiles), QUEST_CLI_DIR=str(terminal))
        for option in ("QUEST_UNREAL_ROSTER", "QUEST_DEBUG"):
            env.pop(option, None)
        if match:
            env["QUEST_VIEWPORT_GAME"] = match.kind
            env["QUEST_VIEWPORT_TIER"] = str(match.tier)
        if match or film or publish:
            views = profiles.parent / "Frames"
            views.mkdir()
        if mode == "Cadence" or preview:
            pass  # Disposable single hero, no roster or checkpoint.
        elif mode in ("New", "Mouse"):
            env["QUEST_UNREAL_ROSTER"] = "1"
        else:
            # Only import checkpoints from the isolated original-clock run.
            if checkpoint is None:
                candidates = list((SAVED / "Ascent").glob("run-*/save-*/rowan.json"))
                if not candidates:
                    raise SystemExit("Run ascent.py first for the late-game tests")
                if departure:
                    checkpoint = departure_checkpoint(candidates, env, mode != "DepartureLocked")
                else:
                    checkpoint = max(candidates, key=lambda path: int(path.parent.name[5:])).parent
            checkpoint = checkpoint.resolve()
            if (SAVED / "Ascent").resolve() not in checkpoint.parents:
                raise SystemExit("Choose an isolated Ascent save")
            target = profiles
            if importing:
                env["QUEST_UNREAL_ROSTER"] = "1"
                terminal.mkdir()
                target = terminal
                for name in skipped:
                    (terminal / name).write_text("{")
            copy_profile(checkpoint, target)
            print(f"{mode} from {checkpoint.name}", flush=True)
        def play(scenario):
            log = DECK / f"{scenario}-{port}.log" if not match else match.log
            commands = [] if native else [(ROOT / "Config/Smooth.txt").read_text().strip()]
            if scenario == "Cadence":
                commands.append("t.MaxFPS 24")
            if scenario == "Go" and opponent_fps:
                commands.append(f"t.MaxFPS {opponent_fps}")
            options = ["-ExecCmds=" + ",".join(commands)] if commands else []
            if native:
                options.append("-QuestQuality=Native")
            if mode == "Mouse":
                # A settings file of its own, so that the restart can read it.
                options = [f"-GameUserSettingsINI={Path(folder).as_posix()}/Settings.ini"]
            if scenario == "DepartureMissing":
                options.append(f"-QuestDepartureFile={Path(folder).as_posix()}/missing.mp4")
            elif departure_file:
                options.append(f"-QuestDepartureFile={departure_file.resolve().as_posix()}")
            if preview:
                options.append("-QuestDeparture")
            elif scenario not in ("Departure", "DepartureMouse"):
                options.append("-NoSound")
            if (match or film or publish) and scenario == mode:
                options.append("-QuestFilm")
            with log.open("w") as stream:
                result = subprocess.run([
                    str(EDITOR), str(ROOT / "Quest.uproject"), "-game", "-RenderOffscreen",
                    "-unattended", "-NoSplash", "-NoP4", "-windowed",
                    "-ResX=1600", "-ResY=900", "-ForceRes", "-stdout", "-FullStdOutLogOutput",
                    "-QuestRelease", "-Messaging", f"-port={port}", f"-ModelContextProtocolPort={host.free_port()}",
                    f"-QuestProbe={scenario}", *options,
                ], env=env, stdout=stream, stderr=subprocess.STDOUT,
                   timeout=1800 if scenario in ("Trials", "Victories") else 240)
            output = log.read_text(errors="replace")
            errors = False
            for line in output.splitlines():
                if has_presentation_error(line):
                    print(line)
                    errors = True
                elif "Quest probe" in line or (match and "Quest match" in line):
                    print(line)
            if (match and not errors and result.returncode in (0, 4)
                    and f"Quest match settled without a win {match.kind}" in output):
                return False
            if (scenario in ("Departure", "DeparturePreview") and not departure_file
                    and "Quest probe Departure Signal " not in output):
                raise SystemExit(f"Missing the final Departure shot. Check {log}")
            if result.returncode or f"Quest probe passed {scenario}" not in output or errors:
                raise SystemExit(f"Check {log}")
            return True

        def contents(path):
            return {f.name: (f.stat().st_mtime_ns, f.read_bytes()) for f in path.iterdir() if f.is_file()}

        if importing:
            before = contents(terminal)
            original = json.loads(before["rowan.json"][1])
        if departure:
            before = contents(checkpoint)
            original = json.loads(before["rowan.json"][1])
        passed = play(mode)
        if preview:
            assert not list(profiles.iterdir()) and not terminal.exists(), "unexpected preview save"
            print("Verified standalone playback created no profiles")
        if departure:
            current = json.loads((profiles / "rowan.json").read_bytes())
            assert contents(checkpoint) == before, "Ascent source changed"
            for field in ("character_id", "vessel_signal_discovered", "ascension_level", "total_prestige_count"):
                assert current.get(field) == original.get(field), field
            # Only the terminal's own departure marks it as watched. An older checkpoint lacks the field.
            assert not current.get("vessel_departure_seen"), "vessel_departure_seen"
            assert current["prestige_rank"] >= original["prestige_rank"], "lost prestige"
            if mode == "Departure":
                assert current["play_time_seconds"] > original["play_time_seconds"], "stopped clock"
            print("Verified source checkpoint, docked hero and prestige")
        if match:
            if passed:
                match.save(views)
            return passed
        if importing:
            copies = list(profiles.glob("import-*"))
            assert len(copies) == 1
            account = copies[0]
            assert (profiles / ".active-account").read_text() == account.name
            assert json.loads((profiles / "nia.json").read_text())["character_name"] == "Nia"
            assert not (profiles / "rowan.json").exists() and not (account / "nia.json").exists()
            assert all((account / name).is_file() for name in before if name not in skipped)
            assert all(not (account / name).exists() for name in skipped)
            current = json.loads((account / "rowan.json").read_text())
            for field in ("character_id", "character_name", "total_prestige_count", "ascension_level"):
                assert original[field] == current[field], field
            assert current["play_time_seconds"] > original["play_time_seconds"], "hero stayed paused"
            assert contents(terminal) == before, "CLI directory changed"
            local = contents(profiles)
            after_play = contents(account)
            play("Reload")
            assert contents(terminal) == before and contents(account) == after_play and contents(profiles) == local
            print(f"Verified {len(before)-len(skipped)} copied files, {len(skipped)} skipped, "
                  "unchanged CLI contents and timestamps")
        if mode == "Mouse":
            settings = Path(folder) / "Settings.ini"
            assert settings.is_file(), "settings were not saved"
            assert "MusicVolume=25" in settings.read_text(), "the music level was not saved"
            heroes = "".join(f.read_text(errors="replace") for f in profiles.iterdir() if f.is_file())
            assert "MusicVolume" not in heroes, "a setting reached a hero"
            play("MouseAgain")
        if mode in ("New", "Mouse"):
            hero = json.loads((profiles / "nia.json").read_text())
            assert hero["character_name"] == "Nia", "Incorrect saved character"
        print(f"Passed {mode}, log at {log}")
        if mode == "Departure" and film:
            viewport_movie.movie(views, "Live-Departure")
        elif film or publish:
            viewport_movie.guide(mode, views, publish)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=["Mouse", "MouseBoards", "Go", "Skyward", "Trials", "New", "Panels", "Import", "MixedImport",
                                        "Cadence", "Departure", "DepartureLocked", "DepartureMissing", "DepartureMouse",
                                        "DeparturePreview"], nargs="+")
    parser.add_argument("--departure-file", type=Path, help="local film or excerpt for the Departure tests")
    parser.add_argument("--native", action="store_true", help="use native rendering quality")
    parser.add_argument("--opponent-fps", type=int, choices=range(1, 241), metavar="FPS",
                        help="cap Go rendering to exercise input around slow opponent turns")
    parser.add_argument("--checkpoint", type=Path)
    parser.add_argument("--port", type=int, default=8031)
    parser.add_argument("--film", action="store_true", help="record a menu guide or the ends of Departure")
    parser.add_argument("--publish", action="store_true", help="record and add verified menu videos to Progress.html")
    args = parser.parse_args()
    if args.publish and any(m not in viewport_movie.GUIDES for m in args.mode):
        parser.error("Choose New, Panels, Import or MixedImport to publish")
    if args.film and any(m not in viewport_movie.GUIDES and m != "Departure" for m in args.mode):
        parser.error("Choose New, Panels, Import, MixedImport or Departure to record")
    bridge.build(release=True)
    for mode in args.mode:
        test(mode, args.checkpoint, args.port, args.native, args.opponent_fps,
             film=args.film, publish=args.publish, departure_file=args.departure_file)
