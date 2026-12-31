"""Install a private listening library in one built editor checkout. Never stage it for release."""
import json
from pathlib import Path

MUSIC = set("Meadow Forest Citadel Thread Summit Ruins Cinders Frost Crystal Depths Sky Rift Tide Stars Forge Hall Origin".split())
AMBIENCE = set("Stream Wind Cavern Fire Rain Workshop".split())
CUES = set("""Swing Plate Hide Critical Block Spell Hurt Dodge Growl Heal Loot Rare Level Retreat Victory Cast Bite Catch
              StepGrass StepStone StepWood Dungeon Milestone UiMove UiAccept UiBack UiWarn BoardMove""".split())
ALTERNATES = {"SwingLight", "PlateLight", "HideLight"}
LIBRARY = MUSIC | AMBIENCE | CUES | ALTERNATES
DESTINATION = "/Game/QuestAudio"


def sources(folder):
    import wave
    tracks = {}
    for name in sorted(LIBRARY):
        path = folder / (name + ".wav")
        with wave.open(str(path)) as clip:
            if (clip.getframerate(), clip.getsampwidth(), clip.getnchannels()) != (48000, 2, 2):
                raise ValueError(f"Expected stereo 48 kHz PCM16 in {path}")
            frames = clip.getnframes()
            if not frames or len(clip.readframes(frames)) != frames * 4:
                raise ValueError(f"Missing audio in {path}")
        tracks[name] = str(path)
    return tracks


def install():
    import argparse
    import shutil
    import tempfile
    import build_art
    import host
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("waves", type=Path, help="private folder of named, mastered WAVs")
    folder = parser.parse_args().waves.resolve()
    tracks = sources(folder)
    root = Path(__file__).resolve().parents[1]
    saved = root / "Saved/Audio"
    saved.mkdir(exist_ok=True, parents=True)
    destination = root / "Content/QuestAudio"
    if destination.is_symlink():
        raise RuntimeError(f"Refusing redirected audio folder {destination}")
    with tempfile.TemporaryDirectory(dir=saved) as temp:
        project = Path(temp)
        build_art.staging_project(project)
        script = project / "Tools/gameplay_audio.py"
        shutil.copyfile(__file__, script)
        (project / "waves.json").write_text(json.dumps(tracks), encoding="utf8")
        build_art.editor(project, saved / "import.log", "-run=pythonscript", "-script=" + script.as_posix(),
                         f"-ModelContextProtocolPort={host.free_port()}")
        built = project / "Content/QuestAudio"
        if not (project / "validated").is_file() or {p.stem for p in built.glob("*.uasset")} != LIBRARY:
            raise RuntimeError(f"Incomplete library. Check {saved / 'import.log'}")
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
    print(f"Installed {len(MUSIC)} themes, {len(AMBIENCE)} loops and {len(CUES | ALTERNATES)} effects in {destination}")


def import_waves():
    import validate_scenery

    @ue.uclass()
    class QuestWaveValidator(ue.EditorValidatorBase):
        @ue.ufunction(override=True)
        def can_validate_asset(self, asset):
            return isinstance(asset, ue.SoundWave) and asset.get_path_name().startswith(DESTINATION + "/")

        @ue.ufunction(override=True)
        def validate_loaded_asset(self, asset):
            errors = []
            name = asset.get_name()
            if name not in LIBRARY or asset.get_editor_property("duration") <= 0:
                errors.append("is not a playable member of the listening library")
            if asset.get_editor_property("looping") != (name in AMBIENCE):
                errors.append("has the wrong loop setting")
            if name in MUSIC | AMBIENCE and asset.get_editor_property("virtualization_mode") != ue.VirtualizationMode.PLAY_WHEN_SILENT:
                errors.append("will lose its place when muted")
            return validate_scenery.settle(self, asset, errors)

    validator = QuestWaveValidator()
    ue.get_editor_subsystem(ue.EditorValidatorSubsystem).add_validator(validator)
    project = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
    tracks = json.loads((project / "waves.json").read_text(encoding="utf8"))
    tools = ue.AssetToolsHelpers.get_asset_tools()
    for name, path in tracks.items():
        task = ue.AssetImportTask()
        for prop, value in dict(filename=path, destination_path=DESTINATION, automated=True,
                                save=False, replace_existing=False).items():
            task.set_editor_property(prop, value)
        tools.import_asset_tasks([task])
        package = f"{DESTINATION}/{name}"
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
    results = validate_scenery.validate([f"{DESTINATION}/{name}" for name in LIBRARY], DESTINATION, batch=12)
    failures = [name for name, result in results.items() if not result["valid"]]
    if failures:
        raise RuntimeError(f"Audio failed validation {failures}")
    (project / "validated").touch()


if __name__ == "__main__":
    try:
        import unreal as ue
    except ModuleNotFoundError:
        install()
    else:
        import_waves()
