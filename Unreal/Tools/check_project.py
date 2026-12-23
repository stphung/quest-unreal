"""Check the game asset inventory and report even in a pointer-only Git LFS checkout."""
from pathlib import Path
import json
import subprocess

import progress

ROOT = progress.ROOT
REPO = ROOT.parent


def git(*args):
    return subprocess.check_output(["git", *args], cwd=REPO, text=True).strip()


def require(condition, message):
    if not condition:
        raise SystemExit(message)


def main():
    pin = git("rev-parse", "HEAD:QuestCore")
    require(git("-C", "QuestCore", "rev-parse", "HEAD") == pin,
            "Run git submodule update --init QuestCore to load the pinned rules.")
    print(f"Quest revision {pin}")

    project = json.loads((ROOT / "Quest.uproject").read_text())
    require(any(m["Name"] == "Quest" and m["Type"] == "Runtime" for m in project["Modules"]),
            "Missing Quest runtime module")
    assets = set()
    status = progress.check(progress.load(), assets=assets)
    assets.add(progress.CLIPS / "Quest-Act-I.html")
    assets.add(progress.CLIPS / "MoonlitBay-CarpAndPerch.png")
    art = ROOT / "Art/Sculpt"
    for name in ("Meadow", "Bestiary", "StormLeviathan", "Study"):
        assets.add(art / (name + ".blend"))
    meshes = set()
    for folder in ("Figures", "Legends"):
        for package in (ROOT / "Content" / folder).glob("*.uasset"):
            if package.stem.endswith("_Skeleton"):
                continue
            meshes.add(package.stem)
            assets.update((package, package.with_name(package.stem + "_Skeleton.uasset")))
    exports = {f.stem for f in art.glob("*.fbx")}
    require({"Rowan", "StormLeviathan"} <= meshes, "Missing hero or Leviathan mesh")
    require(exports == meshes, f"Missing FBX exports {sorted(meshes - exports)}, "
            f"missing Unreal meshes {sorted(exports - meshes)}")
    assets.update(art / (name + ".fbx") for name in exports)
    tracked = set(git("ls-files", "-z").split("\0"))
    for path in sorted(assets):
        name = path.relative_to(REPO).as_posix()
        require(name in tracked and path.is_file() and path.stat().st_size > 0,
                f"Missing, empty or untracked project file {name}")
        if path.suffix == ".uasset":
            with path.open("rb") as package:
                require(package.read(4) == bytes.fromhex("c1832a9e"), f"Bad Unreal package {name}")
    print(f"{len(exports)} model exports with matching Unreal meshes and skeletons")
    print(f"Report inventory verified. {status}")


if __name__ == "__main__":
    main()
