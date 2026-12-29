"""Headless Act 1 playtest. Run the real session with a private clock and save.

Build in an isolated copy so neither the playable dylib nor QuestCore/src/ ever contains
a clock override. Only clock reads in the private build are redirected.
"""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

import host  # Makes Windows read these files as UTF-8.
import playclock

root = Path(__file__).resolve().parents[2]
base = root / "Unreal/Saved/Ascent"
base.mkdir(parents=True, exist_ok=True)
args = argparse.ArgumentParser(description=__doc__)
args.add_argument("--ticks", type=int, default=180_000_000)
args.add_argument("--resume", type=Path)
args.add_argument("--until", default="LaunchReady", choices=["Deep","Loom","Fracture","Signal","LaunchReady"])
args.add_argument("--build", action="store_true", help="build the private copy and stop, to see that it still compiles")
opts = args.parse_args()
work = base / "test-build"
work.mkdir(exist_ok=True)
cargo = ["cargo","test","--offline","--locked","--release","--manifest-path","Unreal/Bridge/Cargo.toml"]
run = None if opts.build else opts.resume.resolve() if opts.resume else Path(tempfile.mkdtemp(dir=base, prefix="run-"))
if run:
    assert run.parent == base and run.name.startswith("run-") and run.is_dir()
    print("Ascent playtest", run, flush=True)
playclock.mirror(work, playclock.MANUAL, playclock.driven, root)
env = {k: v for k, v in os.environ.items() if not k.startswith("QUEST_")}
# A shared target folder would put this private clock where Unreal and play.sh
# load the real library, and Cargo would not notice.
env["CARGO_BUILD_BUILD_DIR"] = env["CARGO_TARGET_DIR"] = str(work / "Unreal/Bridge/target")
if opts.build:
    subprocess.run([*cargo, "--no-run"], check=True, cwd=work, env=env)
    print("The bridge builds with a private clock")
    raise SystemExit
env.update(QUEST_DIR=str(run / "Saved/QuestProfiles"), QUEST_UNREAL_SAVE="1",
           QUEST_ASCENT=str(run), QUEST_TICKS=str(opts.ticks), QUEST_UNTIL=opts.until)
subprocess.run([*cargo, "ascent::play", "--","--ignored","--exact","--nocapture"],
               check=True, cwd=work, env=env)
