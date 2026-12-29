"""Register Quest's asset checks when the editor starts Python."""
from pathlib import Path
import runpy

import unreal as ue

# The offscreen game loads Python too, without an editor subsystem.
subsystem = ue.get_editor_subsystem(ue.EditorValidatorSubsystem)
if subsystem is not None:
    script = Path(__file__).resolve().parents[2] / "Tools/validate_scenery.py"
    validator = runpy.run_path(str(script))["QuestSceneryValidator"]
    subsystem.add_validator(validator())
