"""Build the Act I finale on this computer with Unreal, Blender, a C++ compiler and FFmpeg."""
from __future__ import annotations

import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory

import verify
from verify import FPS, FRAMES, GAME, HERE, MASTER, REPO

UE = REPO / "Unreal"
TOOLS = UE / "Tools"
sys.path.insert(0, str(TOOLS))
import build_figures
import build_art
import host
import mix

CACHE = HERE / "cache"
ORIGINAL = HERE.parent / "Departure-06/source"
ROWAN = CACHE / "Rowan.bin"
# Time of the first visible frame at each camera cut, including reel start.
EDITS = (0, 6, 11.33333, 18, 35.125, 39.85, 42.21, 45.72, 50, 55, 58, 60.54,
         63.33, 66.66, 70.54, 72.21, 74.46, 77.25, 78.13, 94)


def run(*args, **kwargs):
    subprocess.run(args, cwd=HERE, check=True, **kwargs)


def key(files, *dependencies):
    value = sha256()
    for path in sorted(set(files)):
        value.update(path.relative_to(REPO).as_posix().encode())
        value.update(build_art.digest(path).encode())
    for dependency in dependencies:
        value.update(dependency.encode())
    return value.hexdigest()


def receipt(path):
    return CACHE / (path.name + ".json")


def stamp(path):
    try:
        result = json.loads(receipt(path).read_text())
        if not isinstance(result, dict):
            raise ValueError("Unexpected receipt")
        return result
    except (ValueError, FileNotFoundError):
        return {}


def digest_matches(path, record):
    return (path.is_file() and not path.is_symlink() and
            record.get("sha256") == build_art.digest(path))


def current(path, recipe):
    record = stamp(path)
    return recipe == record.get("source") and digest_matches(path, record)


def remember(path, recipe):
    part = receipt(path).with_suffix(".part")
    part.write_text(json.dumps(dict(source=recipe, sha256=build_art.digest(path))) + "\n")
    part.replace(receipt(path))


def preserve(path, force):
    if path.is_symlink() or (path.exists() and not path.is_file()):
        raise SystemExit(f"Refusing to replace a link or directory at {path}.")
    if path.exists() and not force and not digest_matches(path, stamp(path)):
        raise SystemExit(f"Preserving {path}. Move it aside first, or use --force to replace it.")


def bind_hero(force):
    blender = host.BLENDER
    if not blender.is_file():
        raise SystemExit("Install Blender or set BLENDER to its executable.")
    version = subprocess.check_output([blender, "--version"], text=True).splitlines()[0]
    engine = build_art.ENGINE / "Build/Build.version"
    inputs = [HERE / "rowan.py", TOOLS / "build_figures.py",
              *build_figures.sources(TOOLS, "Meadow"),
              *(UE / "Source/Quest" / name for name in build_art.ARMORY)]
    recipe = key(inputs, version, build_art.digest(engine))
    if not force and current(ROWAN, recipe):
        print("Reusing the verified Rowan costume.", flush=True)
        return recipe
    print("Exporting the remastered outfit from the editor without opening a player profile.", flush=True)
    run(sys.executable, "-B", TOOLS / "play.py", "--departure-parts")
    with TemporaryDirectory(dir=CACHE) as temp:
        # An isolated Meadow build needs four sculpts, no bestiary or content import.
        sculpt = Path(temp) / "Sculpt"
        build_figures.build(TOOLS, sculpt, blender, "Meadow", log=CACHE / "meadow.log")
        if host.blender(HERE / "rowan.py", sculpt / "Meadow.blend", UE / "Saved/DepartureParts", ROWAN):
            raise SystemExit("Blender could not fit Rowan's outfit. Read its message above.")
    remember(ROWAN, recipe)
    return recipe


def compiled(source, *drawing, folder=CACHE):
    """Compile the check or the renderer, with the arithmetic that the film began with."""
    drawing = [str(HERE / part) if (HERE / part).is_file() else part for part in drawing]
    return host.compile_cpp(HERE / source, folder / Path(source).stem, "-std=c++20", "-O3", "-fno-math-errno", *drawing)


def encode(target, width, samples, source=None):
    # FFmpeg reads one frame at a time. If the renderer fails, an incomplete
    # movie cannot replace the previous release. Both encodes use the PCM mix.
    ffmpeg = ["ffmpeg", "-nostdin", "-hide_banner", "-v", "error", "-xerror", "-y"]
    if source is None:
        ffmpeg += ["-f", "rawvideo", "-pix_fmt", "rgba", "-s", f"{width}x{width//2}",
                   "-framerate", str(FPS), "-i", "pipe:0"]
    else:
        ffmpeg += ["-i", source]
    ffmpeg += ["-i", CACHE / "film.wav", "-f", "ffmetadata", "-i", HERE / "chapters.ffmeta",
               "-map", "0:v:0", "-map", "1:a:0", "-map_metadata", "2", "-map_chapters", "2",
               "-vf", f"scale={width}:{width//2}:flags=lanczos:out_color_matrix=bt709,format=yuv420p",
               "-colorspace", "bt709", "-color_trc", "bt709", "-color_primaries", "bt709",
               "-c:v", "libx264", "-threads", "6", "-preset", "fast", "-crf", "14" if width > 1920 else "16",
               "-g", str(FPS*2), "-force_key_frames",
               ",".join(f"{int(t*FPS+.9999)/FPS:.6f}" for t in EDITS),
               "-c:a", "aac", "-b:a", "320k", "-movflags", "+faststart", target]
    if source is not None:
        run(*ffmpeg)
        return
    print(f"Rendering {width} × {width//2}, {samples} samples per frame. Seconds of film completed",
          flush=True)
    cmd = [host.program(CACHE / "film"), str(width), "movie", str(FPS), "0", str(FRAMES)]
    with subprocess.Popen(cmd, cwd=HERE, env=dict(os.environ, QUEST_SAMPLES=str(samples)),
                          stdout=subprocess.PIPE) as renderer:
        try:
            run(*ffmpeg, stdin=renderer.stdout)
        finally:
            renderer.stdout.close()
        if renderer.wait():
            raise SystemExit("The film renderer failed. Existing movies are unchanged.")
    print(flush=True)


def produce(path, recipe, force, source=None):
    high = path == MASTER
    width = 3840 if high else 1920
    if not force and current(path, recipe):
        print(f"Reusing {path.name}. Its source and file checksums match.")
        return
    preserve(path, force)
    with TemporaryDirectory(dir=CACHE) as temp:
        generated = Path(temp) / path.name
        encode(generated, width, 8 if high else 4, source)
        try:
            verify.verify(generated, width)
        except Exception:
            saved = CACHE / ("review-" + path.name)
            generated.replace(saved)
            print(f"Checks failed. Kept {saved} for inspection.", file=sys.stderr)
            raise
        generated.replace(path)
    remember(path, recipe)


def stage_movie(force):
    target = UE / "Content/Movies" / GAME.name
    target.parent.mkdir(parents=True, exist_ok=True)
    if target.is_symlink():
        raise SystemExit(f"Preserving link at {target}.")
    if target.is_file() and build_art.digest(target) == build_art.digest(GAME):
        return
    if target.exists() and not force:
        raise SystemExit(f"Preserving {target}. Move it aside first, or use --force to replace it.")
    with TemporaryDirectory(dir=target.parent) as temp:
        fresh = Path(temp) / GAME.name
        shutil.copyfile(GAME, fresh)
        if build_art.digest(fresh) != build_art.digest(GAME):
            raise SystemExit("Staging copy failed its integrity check.")
        fresh.replace(target)
    print(f"Staged {target} for Unreal packaging.")


def build(args):
    verify.source()
    for tool in ("ffmpeg", "ffprobe"):
        if not shutil.which(tool):
            raise SystemExit(f"Missing {tool} on PATH. {host.FFMPEG}")
    avatar = bind_hero(args.force)
    inputs = [*HERE.glob("*.shader"), *HERE.glob("*.hpp"), HERE / "film.cpp", HERE / host.FILM[0],
              *(HERE / "type").iterdir(), HERE / "Ridge.opus", HERE / "mix.py", HERE / "render.py",
              HERE / "chapters.ffmeta", ORIGINAL / "lift.hpp", ORIGINAL / "mix.sh",
              ORIGINAL / "score.sh", *ORIGINAL.glob("music-*.wav")]
    recipe = key(inputs, avatar, build_art.digest(ROWAN))
    # A standard build never demotes a valid master or disables a higher quality print.
    have_master = current(MASTER, recipe)
    game_recipe = recipe + ("-master" if args.master or have_master else "-standard")
    if (not args.force and not args.prepare and (not args.master or have_master)
            and current(GAME, game_recipe)):
        print("Movie and sources match. No render needed.")
    else:
        run(compiled("check.cpp"))
        mix.build(CACHE)
        compiled("film.cpp", *host.FILM)
        if args.prepare:
            print("Verified the geometry, fitted costume, flight and mix inputs.")
            return
        if args.master:
            produce(MASTER, recipe, args.force)
        produce(GAME, game_recipe, args.force, MASTER if args.master or have_master else None)
    if args.stage:
        stage_movie(args.force)
    print(GAME)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--prepare", action="store_true", help="Bind hero, test rig and flight, build mix and renderer")
    mode.add_argument("--master", action="store_true", help="Render at 3840 and derive the 1920 game print from it")
    parser.add_argument("--stage", action="store_true", help="Also stage the game print in Unreal/Content/Movies")
    parser.add_argument("--force", action="store_true", help="Rebuild and replace existing outputs, even if edited")
    args = parser.parse_args()
    if args.prepare and args.stage:
        parser.error("--stage requires a movie build")
    CACHE.mkdir(exist_ok=True)
    with (CACHE / "render.lock").open("a") as lock:
        try:
            host.lock(lock, wait=False)
        except OSError:
            parser.error("A render is running in this folder.")
        build(args)


if __name__ == "__main__":
    main()
