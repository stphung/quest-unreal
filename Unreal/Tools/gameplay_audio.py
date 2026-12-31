"""Build Act I Sound Waves from approved local masters. Keep alternate takes editor-only."""
import hashlib
import json
import os
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
APPROVAL = Path(__file__).with_name("gameplay_waves.json")
PRODUCTION = "ActOneAudio"
REVIEW = "QuestAudio"
MUSIC = set("Meadow Forest Citadel Thread Summit Ruins Cinders Frost Crystal Depths Sky Rift Tide Stars Forge Hall Origin".split())
AMBIENCE = set("Stream Wind Cavern Fire Rain Workshop".split())
CUES = set("""Swing Plate Hide Critical Block Spell Hurt Dodge Growl Heal Loot Rare Level Retreat Victory Cast Bite Catch
              StepGrass StepStone StepWood Dungeon Milestone UiMove UiAccept UiBack UiWarn BoardMove""".split())
ALTERNATES = {"SwingLight", "PlateLight", "HideLight"}
MASTERS = MUSIC | AMBIENCE | CUES
LIBRARY = MASTERS | ALTERNATES


def sources(folder, names=LIBRARY):
    import wave
    tracks = {}
    for name in sorted(names):
        path = folder / (name + ".wav")
        with wave.open(str(path)) as clip:
            if (clip.getframerate(), clip.getsampwidth(), clip.getnchannels()) != (48000, 2, 2):
                raise ValueError(f"Expected stereo 48 kHz PCM16 in {path}")
            frames = clip.getnframes()
            if not frames or len(clip.readframes(frames)) != frames * 4:
                raise ValueError(f"Missing audio in {path}")
        tracks[name] = str(path)
    return tracks


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def approved(folder):
    hashes = json.loads(APPROVAL.read_text())
    if set(hashes) != MASTERS:
        raise ValueError("Act I audio approval does not match the cue list")
    tracks = sources(folder, MASTERS)
    for name, path in tracks.items():
        if digest(Path(path)) != hashes[name]:
            raise ValueError(f"{name} differs from the approved Act I master")
    return tracks


def inventory(directory):
    if directory.is_symlink() or not directory.is_dir():
        return None
    files = set(directory.iterdir())
    if files != {directory / (name + ".uasset") for name in MASTERS}:
        return None
    if any(p.is_symlink() or not p.is_file() or not p.stat().st_size for p in files):
        return None
    return dict(approval=digest(APPROVAL), importer=digest(Path(__file__)),
                assets={p.name: digest(p) for p in files})


def ensure(required=False):
    # No private media in the checkout or on public CI. A configured library
    # must be complete. An unconfigured developer can still run the game.
    folder = os.environ.get("QUEST_AUDIO_WAVES")
    default = Path.home() / "Music/Quest-M24-Playable/Waves"
    destination = ROOT / "Content" / PRODUCTION
    receipt = ROOT / "Saved/Audio/ActOne.json"
    if receipt.is_file():
        current = inventory(destination)
        if current and current == json.loads(receipt.read_text()):
            return
    if not folder and not default.is_dir():
        if required or destination.exists() or destination.is_symlink():
            raise RuntimeError("Missing or stale Act I audio. Set QUEST_AUDIO_WAVES to the approved masters")
        return
    install(Path(folder or default).expanduser().resolve(), production=True)


def main():
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("waves", type=Path, help="private folder of named, mastered WAVs")
    parser.add_argument("--production", action="store_true", help="install the approved Act I set only")
    args = parser.parse_args()
    install(args.waves.resolve(), args.production)


def install(folder, production):
    import shutil
    import tempfile
    import build_art
    import host
    tracks = approved(folder) if production else sources(folder)
    bank = PRODUCTION if production else REVIEW
    root = ROOT
    saved = root / "Saved/Audio"
    saved.mkdir(exist_ok=True, parents=True)
    destination = root / "Content" / bank
    if destination.is_symlink():
        raise RuntimeError(f"Refusing redirected audio folder {destination}")
    with tempfile.TemporaryDirectory(dir=saved) as temp:
        project = Path(temp)
        build_art.staging_project(project)
        script = project / "Tools/gameplay_audio.py"
        shutil.copyfile(__file__, script)
        (project / "waves.json").write_text(json.dumps([bank, tracks]), encoding="utf8")
        build_art.editor(project, saved / "import.log", "-run=pythonscript", "-script=" + script.as_posix(),
                         f"-ModelContextProtocolPort={host.free_port()}")
        built = project / "Content" / bank
        if not (project / "validated").is_file() or {p.stem for p in built.glob("*.uasset")} != set(tracks):
            raise RuntimeError(f"Incomplete library. Check {saved / 'import.log'}")
        if production:
            receipt = inventory(built)
            if not receipt:
                raise RuntimeError("Unexpected output in Act I audio")
        previous = None
        if destination.exists():
            previous = saved / ("Previous-" + project.name)
            destination.rename(previous)
        try:
            built.rename(destination)
        except OSError:
            if previous:
                previous.rename(destination)
            raise
        if production:
            (saved / "ActOne.json").write_text(json.dumps(receipt, sort_keys=True))
    print(f"Installed {len(MUSIC)} themes, {len(AMBIENCE)} loops and {len(set(tracks) - MUSIC - AMBIENCE)} effects in {destination}")


def import_waves():
    import validate_scenery
    project = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
    bank, tracks = json.loads((project / "waves.json").read_text(encoding="utf8"))
    destination = f"/Game/{bank}"

    @ue.uclass()
    class QuestWaveValidator(ue.EditorValidatorBase):
        @ue.ufunction(override=True)
        def can_validate_asset(self, asset):
            return isinstance(asset, ue.SoundWave) and asset.get_path_name().startswith(destination + "/")

        @ue.ufunction(override=True)
        def validate_loaded_asset(self, asset):
            errors = []
            name = asset.get_name()
            if name not in tracks or asset.get_editor_property("duration") <= 0:
                errors.append("is not a playable member of the listening library")
            if asset.get_editor_property("looping") != (name in AMBIENCE):
                errors.append("has the wrong loop setting")
            if name in MUSIC | AMBIENCE and asset.get_editor_property("virtualization_mode") != ue.VirtualizationMode.PLAY_WHEN_SILENT:
                errors.append("will lose its place when muted")
            return validate_scenery.settle(self, asset, errors)

    validator = QuestWaveValidator()
    ue.get_editor_subsystem(ue.EditorValidatorSubsystem).add_validator(validator)
    tools = ue.AssetToolsHelpers.get_asset_tools()
    for name, path in tracks.items():
        task = ue.AssetImportTask()
        for prop, value in dict(filename=path, destination_path=destination, automated=True,
                                save=False, replace_existing=False).items():
            task.set_editor_property(prop, value)
        tools.import_asset_tasks([task])
        package = f"{destination}/{name}"
        if f"{package}.{name}" not in task.imported_object_paths:
            raise RuntimeError(f"Missing import for {name}")
        wave = ue.load_asset(package)
        if not isinstance(wave, ue.SoundWave):
            raise RuntimeError(f"Invalid Sound Wave for {name}")
        wave.set_editor_property("looping", name in AMBIENCE)
        if name in MUSIC | AMBIENCE:
            wave.set_editor_property("virtualization_mode", ue.VirtualizationMode.PLAY_WHEN_SILENT)
        if not ue.EditorAssetLibrary.save_loaded_asset(wave, only_if_is_dirty=False):
            raise RuntimeError(f"Could not save {name}")
    results = validate_scenery.validate([f"{destination}/{name}" for name in tracks], destination, batch=12)
    failures = [name for name, result in results.items() if not result["valid"]]
    if failures:
        raise RuntimeError(f"Audio failed validation {failures}")
    (project / "validated").touch()


if __name__ == "__main__":
    try:
        import unreal as ue
    except ModuleNotFoundError:
        main()
    else:
        import_waves()
