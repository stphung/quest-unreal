"""Import only the packages requested in a disposable QuestEditor project."""
import json
from pathlib import Path
import runpy
import shutil

tools = Path(__file__).resolve().parent
request = json.loads((tools / "request.json").read_text())
stage = Path(request["stage"])
chosen = []
(stage / "Claims").mkdir(exist_ok=True)


def sources():
    """Claim each FBX once and import it from this editor's own project."""
    folder = tools.parent / "Art/Sculpt"
    folder.mkdir(parents=True, exist_ok=True)
    for name in request["models"]:
        try:
            (stage / "Claims" / name).mkdir()
        except FileExistsError:
            continue
        source = stage / "Art/Sculpt" / (name + ".fbx")
        target = folder / source.name
        if source != target:
            shutil.copyfile(source, target)
        yield target
        chosen.append(name)


if request["surfaces"]:
    runpy.run_path(str(tools / "import_surfaces.py"))
if request["models"]:
    runpy.run_path(str(tools / "import_sculpts.py"), init_globals={"sources": sources()})
# Import does not ask for validation by itself. The build installs nothing if this fails.
if chosen or request["surfaces"]:
    import validate_scenery
    validate_scenery.require(models=chosen, batch=request["batch"])
(tools / "complete").write_text(json.dumps(chosen))
