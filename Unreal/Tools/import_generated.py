"""Import only the packages requested in a disposable QuestEditor project."""
import json
from pathlib import Path
import runpy

tools = Path(__file__).resolve().parent
request = json.loads((tools / "request.json").read_text())
if request["surfaces"]:
    runpy.run_path(str(tools / "import_surfaces.py"))
if request["models"]:
    # A library may have been regenerated in full even if only one import is missing.
    import os
    os.environ["QUEST_FIGURE"] = ",".join(request["models"])
    runpy.run_path(str(tools / "import_sculpts.py"))
(tools / "complete").write_text("ok\n")
