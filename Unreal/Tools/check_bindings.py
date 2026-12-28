"""Compare Unreal's loaded reference skeletons directly with the Blender files.

Run check_rigs.py first, then python3 -B Unreal/Tools/check_bindings.py, which
starts Blender by itself. The files stay read only.
"""
import csv
import math
from pathlib import Path
import sys

try:
    import bpy
except ModuleNotFoundError:
    import host
    sys.exit(host.blender(__file__))

if not bpy.app.background:
    raise RuntimeError("Use a dedicated background Blender process.")
root = Path(__file__).resolve().parents[1]
sculpts = root / "Saved/SourceBuild/Art/Sculpt"
source = root / "Saved/ArtReview/Reference.tsv"
reference = {}
with source.open(encoding="utf-8") as rows:
    for row in csv.DictReader(rows, delimiter="\t"):
        joints = reference.setdefault(row["mesh"], {})
        name = row["bone"].casefold()
        if name in joints:
            raise ValueError(f"Duplicate bone {name} in {row['mesh']}")
        joints[name] = row["parent"].casefold(), tuple(float(row[k]) for k in "xyz")
sys.path.insert(0, str(root / "Tools"))
import build_figures  # noqa: E402
import landmarks  # noqa: E402

# Scenery has no skeleton to compare.
scenery = {name for group in build_figures.SCENERY for name in build_figures.names(root / "Tools", group)}
exports = {path.stem for path in sculpts.glob("*.fbx")} - scenery
if set(reference) != exports:
    raise ValueError(f"Missing or stale imports {sorted(exports ^ set(reference))}")


# A rig can be absent from all three inputs. Check the source roster too.
libraries = [group for group in build_figures.GROUPS if group not in build_figures.SCENERY]
registered = {name for group in libraries for name in build_figures.names(root / "Tools", group)}
if missing := registered - exports:
    raise ValueError(f"Missing rig exports {sorted(missing)}")

landmarks.source()
landmarks.imported(reference)
print("Checked provisional landmarks on Rowan, Aspen and both Common Vanguard bases.")

# Each exported mesh has one armature. Compare in armature space to exclude
# the gallery offsets in the .blend. Unreal and Blender have opposite Y axes
# under this project's FBX settings. Neither scale nor origin is inferred.
measured = {}
for library in libraries:
    bpy.ops.wm.open_mainfile(filepath=str(sculpts / (library + ".blend")),
                             load_ui=False, use_scripts=False)
    for obj in bpy.data.objects:
        if obj.type != "MESH" or not obj.parent or obj.parent.type != "ARMATURE":
            continue
        if obj.name in measured or obj.name not in reference:
            raise ValueError(f"Duplicate or unpaired rig {library}/{obj.name}")
        expected = reference[obj.name]
        bones = obj.parent.data.bones
        names = {b.name.casefold() for b in bones}
        if names != set(expected) or len(names) != len(bones):
            raise ValueError(f"Check {obj.name} joint names {names ^ set(expected)}")
        errors = []
        for bone in bones:
            parent, position = expected[bone.name.casefold()]
            wanted = bone.parent.name if bone.parent else ""
            if parent != wanted.casefold():
                raise ValueError(f"{obj.name}/{bone.name} expected parent {wanted}, observed {parent}")
            x, y, z = bone.head_local
            distance = math.dist((x, -y, z), position)
            if not math.isfinite(distance) or distance > .01:  # one tenth of a millimeter
                raise ValueError(f"{obj.name}/{bone.name} expected {(x, -y, z)} cm, observed {position} cm")
            errors.append(distance)
        measured[obj.name] = max(errors)
if set(measured) != exports:
    raise ValueError(f"Missing Blender skeletons {sorted(exports - set(measured))}")
print(f"Checked {len(measured)} imported rigs and {sum(map(len, reference.values()))} joints. "
      f"All parents match. Maximum positional error {max(measured.values()):.6f} cm.")
