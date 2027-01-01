"""Keep one editable Kimodo performance and its original generation settings together."""
import json
import math
from pathlib import Path


def _xyz(values):
    return (isinstance(values, list) and len(values) == 3
            and all(type(x) in (float, int) and math.isfinite(x) for x in values))


def check(path, tracks, record):
    """Validate the generation record against the exact track data being exported or staged."""
    if path.suffix != ".json" or path.name.endswith(".prompt.json"):
        raise ValueError(f"Expected a motion .json file, got {path}")
    if not isinstance(record, dict) or record.get("track") != path.name:
        raise ValueError(f"Generation record must name the track {path.name}")
    for field in ("generator", "model", "preset", "skeleton", "target_axes"):
        if not isinstance(record.get(field), str) or not record[field].strip():
            raise ValueError(f"Missing {field} for {path}")
    for field in ("seed", "variation_index", "variations", "steps", "frames"):
        if type(record.get(field)) is not int or (field in ("steps", "frames", "variations") and record[field] < 1):
            raise ValueError(f"Invalid {field} for {path}")
    if not 0 <= record["variation_index"] < record["variations"]:
        raise ValueError(f"Invalid variation_index for {path}")
    fps = record.get("fps")
    if type(fps) not in (float, int) or not math.isfinite(fps) or fps <= 0:
        raise ValueError(f"Invalid fps for {path}")
    if type(record.get("post_processing")) is not bool:
        raise ValueError(f"Missing post_processing setting for {path}")
    poses = record.get("pose_constraints")
    if not isinstance(poses, list):
        raise ValueError(f"Expected a pose_constraints list for {path}")
    # An explicit empty prompt records a constraint-only run. Never infer it from missing text.
    prompt = record.get("prompt")
    if not isinstance(prompt, str) or not (prompt.strip() or (prompt == "" and poses)):
        raise ValueError(f'Record the exact prompt for {path}, or "" for a constraint-only run')
    # Private studies can omit scale. The bake checks the full transform format.
    if not isinstance(tracks, dict) or not tracks:
        raise ValueError(f"Missing bone tracks for {path}")
    for bone, samples in tracks.items():
        if not isinstance(bone, str) or not bone.strip():
            raise ValueError(f"Missing bone name in {path}")
        if not isinstance(samples, list) or len(samples) != record["frames"]:
            raise ValueError(f"Expected {record['frames']} samples for {bone} in {path}")
    for pose in poses:
        if (not isinstance(pose, dict) or type(pose.get("frame")) is not int
                or not 0 <= pose["frame"] < record["frames"]):
            raise ValueError(f"Invalid constraint frame for {path}")
        targets = pose.get("targets")
        if not isinstance(targets, dict) or not targets:
            raise ValueError(f"Missing targets at frame {pose['frame']} for {path}")
        for bone, target in targets.items():
            if (bone not in tracks or not isinstance(target, dict)
                    or not _xyz(target.get("location_cm")) or not _xyz(target.get("rotation_deg"))):
                raise ValueError(f"Invalid {bone} target at frame {pose['frame']} for {path}")


def validate(path):
    """Read a saved pair and return its checked generation record."""
    path = Path(path)
    record = json.loads(path.with_suffix(".prompt.json").read_bytes())
    check(path, json.loads(path.read_bytes()), record)
    return record


def save(path, tracks, generation):
    """Export one variation to a fresh path using the settings captured at generation time."""
    path = Path(path)
    record = {"track": path.name, **generation}
    check(path, tracks, record)
    # Keep individual keys editable and diffs local to the changed frames.
    bones = []
    for bone, samples in tracks.items():
        rows = ",\n    ".join(json.dumps(row, allow_nan=False) for row in samples)
        bones.append(f"  {json.dumps(bone)}: [\n    {rows}\n  ]")
    motion = "{\n" + ",\n".join(bones) + "\n}\n"
    settings = json.dumps(record, ensure_ascii=False, indent=2, allow_nan=False) + "\n"
    path.parent.mkdir(parents=True, exist_ok=True)
    created = []
    try:
        for output, data in ((path, motion), (path.with_suffix(".prompt.json"), settings)):
            with output.open("x", encoding="utf-8", newline="\n") as stream:
                created.append(output)
                stream.write(data)
    except (OSError, UnicodeError):
        for output in created:
            output.unlink()
        raise
