"""Exercise every encounter name, mercenary and contact phase in UE's skeletal runtime."""
from pathlib import Path
import json
import os
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

import check_hands
import host
import landmarks

root = Path(__file__).resolve().parents[1]
frames = root / "Saved" / "ArtReview"
env = dict(os.environ, QUEST_CAPTURE_FIXTURES="1")
for key in ("QUEST_UNREAL_SAVE", "QUEST_UNREAL_ROSTER"):
    env.pop(key, None)


def verify(log):
    records = json.loads((frames / "Roster.json").read_text())["zones"]
    assert sorted(z[0] for z in records) == list(range(1, 51))
    count = sum(len(z[1]) for z in records)
    models = {t.split("\t")[0] for t in (frames / "Bones.tsv").read_text().splitlines()[1:]}
    assets = {p.stem for p in (root / "Content/Figures").glob("*.uasset")
              if not p.stem.endswith("_Skeleton") and p.stem not in ("Rowan", "Aspen", "Captain")}
    assert assets == models, f"Unexercised or missing models: {sorted(models ^ assets)}"
    match = re.search(r"Quest rig audit: (\d+) records, (\d+) meshes, 0 unmapped names \(0 forms\), 0 invalid assets",
                      log.read_text(errors="replace"))
    if not match or tuple(map(int, match.groups())) != (count, len(assets)):
        raise SystemExit(f"Review Unreal's rig and strike failures in {log}")
    # Compare the compiled gear pivots to the loaded joints directly. A stale
    # skull height can otherwise rescale the whole body in ResetPose.
    reference = landmarks.imported(landmarks.read_reference(frames / "Reference.tsv"))
    with TemporaryDirectory(prefix="quest-pivots-") as folder:
        check_hands.fittings(folder, reference=reference)
    print(match.group(0))


if __name__ == "__main__":
    if len(sys.argv) == 2:
        verify(Path(sys.argv[1]))
    else:
        subprocess.run(["cargo", "test", "--locked", "--manifest-path", "Bridge/Cargo.toml",
                        "gallery::bestiary", "--", "--exact"], cwd=root, env=env, check=True)
        with host.editor_build(root, env) as (options, build_env):
            subprocess.run([*host.compile_editor(root / "Quest.uproject"), *options], cwd=root, env=build_env, check=True)
        subprocess.run([sys.executable, "-B", root / "Tools/build_art.py"], cwd=root, env=env, check=True)
        output = frames / "RigReview.log"
        with output.open("w") as log:
            subprocess.run([host.EDITOR, root / "Quest.uproject", "-game", "-nullrhi", "-unattended",
                            "-NoSplash", "-NoSound", "-NoP4", "-QuestRigAudit", "-stdout",
                            "-FullStdOutLogOutput", f"-ModelContextProtocolPort={host.free_port()}"],
                           cwd=root, env=env, check=True, stdout=log,
                           stderr=subprocess.STDOUT)
        verify(output)
