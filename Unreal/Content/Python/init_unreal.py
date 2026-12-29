"""Register Quest's asset checks when the editor starts Python."""
from pathlib import Path
import runpy

import unreal as ue

script = Path(__file__).resolve().parents[2] / "Tools/validate_scenery.py"
validator = runpy.run_path(str(script))["QuestSceneryValidator"]
ue.get_editor_subsystem(ue.EditorValidatorSubsystem).add_validator(validator())
