"""Register Quest's asset checks when the editor starts Python."""
from pathlib import Path
import sys

import unreal as ue

# The offscreen game loads Python too, without an editor subsystem.
subsystem = ue.get_editor_subsystem(ue.EditorValidatorSubsystem)
if subsystem is not None:
    # Importers share this one module. Loading it again would register its classes twice.
    sys.path.append(str(Path(__file__).resolve().parents[2] / "Tools"))
    import validate_scenery
    validate_scenery.register(subsystem)
