#!/usr/bin/env python3
"""Make a game that opens without Unreal, this repository or play.sh, and check it.

  release.py build [--edition release]   package for this computer, then check it
             [--steam-app ID]            and use that Steam app's players and Steam Cloud
  release.py check FOLDER                check a finished release again
  release.py bridge                      build and test only the Rust library that players get
  release.py save-art FILE               pack the generated art, for a Windows PC to load
  release.py load-art FILE               install that pack
  release.py steam FOLDER... --app ID    write the SteamPipe scripts, and upload nothing
  release.py installed FOLDER INSTALLED  compare what Steam installed with the release it came from

Run it when you choose to make a release. No hook, push or pull request does.
Read Unreal/RELEASING.md first. Each release gets its own folder in
Unreal/Saved/Releases: game is what Steam installs, and nothing else may be shipped.
"""
from __future__ import annotations

import argparse
import configparser
import json
import os
from pathlib import Path
import platform
import plistlib
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
import time
from typing import NamedTuple
import zipfile

import bridge
import build_art
import gameplay_audio
from build_art import digest
import host
import icon
import notices
from verify import REPO, child_environment, clean_environment, git

ROOT = REPO / "Unreal"
RELEASES = ROOT / "Saved/Releases"
STAGED = ROOT / "Saved/StagedBuilds"
ART_PACK = ROOT / "Saved/SourceBuild/pack.json"
ENTITLEMENTS = ROOT / "Build/Mac/Resources/Quest.entitlements"
# The oldest macOS that Unreal 5.9 supports. The library must not ask for a newer one.
MACOS = "14.0"
# The first run takes four minutes, most of it the start of every scene. On a computer that has never run the game,
# Unreal then waits for the graphics driver to finish compiling shaders before it closes.
PLAY_LIMIT = 600
# A made-up Steam player for the check, in the shape of a real one.
PLAYER = "76561190000000000"


class Machine(NamedTuple):
    name: str       # Unreal's name for the staged folder
    platform: str   # Unreal's name for the target
    triple: str     # Rust's
    library: str


MAC = Machine("Mac", "Mac", "aarch64-apple-darwin", "libquest_bridge.dylib")
WINDOWS = Machine("Windows", "Win64", "x86_64-pc-windows-msvc", "quest_bridge.dll")


class Edition(NamedTuple):
    name: str       # Also the save folder. Standalone.cpp has the same two names.
    bundle: str


# Two games, so that a release never opens a playtest's saves by accident.
EDITIONS = {"playtest": Edition("Quest Playtest", "io.github.stphung.quest.playtest"),
            "release": Edition("Quest", "io.github.stphung.quest")}


class Problem(Exception):
    pass


def machine():
    here = platform.system(), platform.machine().lower()
    found = {("Darwin", "arm64"): MAC, ("Windows", "amd64"): WINDOWS}.get(here)
    if not found:
        raise Problem(f"Releases are made on an Apple silicon Mac or 64-bit Windows, not {' '.join(here)}")
    return found


def engine():
    if not host.ENGINE.is_dir():
        raise Problem("Install Unreal Engine 5.9, or set UE_ROOT to the folder containing Engine")
    return host.ENGINE


def run(title, command, log, **env):
    """Keep the whole output in a file, and show the lines that matter only if it fails."""
    print(title, flush=True)
    start = time.monotonic()
    with log.open("w", encoding="utf-8") as stream:
        status = subprocess.run([str(part) for part in command], cwd=REPO, stdout=stream, stderr=subprocess.STDOUT,
                                stdin=subprocess.DEVNULL, env={**clean_environment(), **env}).returncode
    if status:
        lines = log.read_text(encoding="utf-8", errors="replace").splitlines()
        faults = [line for line in lines if "error" in line.lower()]
        raise Problem(f"exit status {status}. Read {log}\n" + "\n".join((faults or lines)[-12:]))
    print(f"  done in {time.monotonic() - start:.0f} s", flush=True)


# The source

def version():
    config = configparser.ConfigParser(strict=False, comment_prefixes=(";",), interpolation=None)
    config.read_string((ROOT / "Config/DefaultGame.ini").read_text())
    return config["/Script/EngineSettings.GeneralProjectSettings"]["ProjectVersion"]


def source():
    """Name the exact rules and game being shipped. An edited tree can be tested, not uploaded."""
    # Git on Windows rewrites line endings by default. The bridge hashes and copies these files.
    for path in (bridge.CRATE / "frame.contract", REPO / "QuestCore/src/lib.rs"):
        if not path.is_file():
            raise Problem("QuestCore is missing. Run python3 -B Unreal/Tools/verify.py setup")
        if b"\r\n" in path.read_bytes():
            raise Problem(f"{path} has Windows line endings. "
                          "Run python3 -B Unreal/Tools/verify.py setup")
    pin, rules = git("rev-parse", "HEAD:QuestCore"), git("-C", "QuestCore", "rev-parse", "HEAD")
    return dict(version=version(), revision=git("rev-parse", "HEAD"), questcore=rules,
                edited=bool(git("status", "--porcelain")) or rules != pin)


# The library

def library_path(target):
    # Quest.Build.cs reads the same path.
    return bridge.CRATE / "target/package" / target.triple / "release" / target.library


def build_library(target, log):
    cargo = Path(os.environ.get("CARGO_HOME") or Path.home() / ".cargo")
    # Rust records source paths for its error messages. Players need not see this computer's.
    flags = [f"--remap-path-prefix={cargo}=cargo", f"--remap-path-prefix={REPO}=quest"]
    compiler = {}
    if target is MAC:
        flags.append(f"-Clink-arg=-Wl,-install_name,@rpath/{target.library}")
    else:
        # Unreal ships its own copy of the C runtime. Leave this library independent of it.
        flags.append("-Ctarget-feature=+crt-static")
        # Some of Quest's crates hold C, which records its paths too. Visual Studio's compiler reads CL.
        compiler["CL"] = f'"/d1trimfile:{cargo}"'
    run("Building the Rust library", [
        "cargo", "build", "--release", "--locked", "--manifest-path", bridge.CRATE / "Cargo.toml",
        "--target-dir", bridge.CRATE / "target/package", "--target", target.triple], log,
        CARGO_ENCODED_RUSTFLAGS="\x1f".join(flags), MACOSX_DEPLOYMENT_TARGET=MACOS, **compiler)
    return library_path(target)


def check_library(path):
    with TemporaryDirectory(prefix="quest-session-") as home:
        env = child_environment(Path(home))
        result = subprocess.run([sys.executable, "-B", str(ROOT / "Tools/check_session.py"), "--library", str(path)],
                                env=env, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if result.returncode:
        raise Problem("the shipped library failed an isolated session\n" + result.stdout[-2000:])
    return "saves, resumes and imports through its C interface"


# The art. A computer without Blender can load a pack from one that generated it.

def art_steps(tools):
    """The recipes whose results go into the game. The others only feed these."""
    return [step for step in build_art.recipes(*tools) if all(path.parts[0] == "Content" for path in step.outputs)]


def art_tools():
    """What made the art here: the tools installed, or those named in a loaded pack."""
    if ART_PACK.is_file():
        return json.loads(ART_PACK.read_text())["tools"]
    return build_art.tools()


def check_art():
    steps = art_steps(art_tools())
    stale, _ = build_art.plan(steps, build_art.load_manifest(), full=True)
    if stale:
        fix = "load a new pack" if ART_PACK.is_file() else "run ./Unreal/play.sh --build"
        raise Problem(f"The art does not match this source ({', '.join(stale)}). To update it, {fix}")
    return steps


def save_art(file):
    if ART_PACK.is_file():
        raise Problem("This art came from a pack. Save one where the art was generated")
    if file.exists():
        raise Problem(f"{file} already exists")
    steps = check_art()
    paths = [path for step in steps for path in step.outputs]
    index = dict(tools=art_tools(), steps={step.name: dict(key=step.key, files={
        path.as_posix(): digest(ROOT / path) for path in step.outputs}) for step in steps})
    with zipfile.ZipFile(file, "w", zipfile.ZIP_DEFLATED, compresslevel=1) as pack:
        pack.writestr("pack.json", json.dumps(index, indent=1))
        for path in paths:
            pack.write(ROOT / path, path.as_posix())
    print(f"Saved {len(paths)} art files in {file}")


def load_art(file):
    with zipfile.ZipFile(file) as pack:
        index = json.loads(pack.read("pack.json"))
        steps = art_steps(index["tools"])
        # This source decides what may be written. The pack only supplies the bytes.
        for step in steps:
            found = index["steps"].get(step.name, {})
            if found.get("key") != step.key or set(found["files"]) != {p.as_posix() for p in step.outputs}:
                raise Problem(f"{file} was saved from other art sources ({step.name}). Save a new pack from this revision")
        installed = build_art.load_manifest()
        known = {name: info["sha256"] for step in installed.values() for name, info in step["files"].items()}
        state = {}
        with TemporaryDirectory(prefix="Art-", dir=ROOT / "Saved") as folder:
            ready = []
            for step in steps:
                expected = index["steps"][step.name]["files"]
                for path in step.outputs:
                    part, target = Path(folder) / str(len(ready)), ROOT / path
                    with pack.open(path.as_posix()) as data, part.open("wb") as out:
                        shutil.copyfileobj(data, out, 1 << 20)
                    if digest(part) != expected[path.as_posix()]:
                        raise Problem(f"{path} is damaged in {file}")
                    if target.exists() and digest(target) not in (known.get(str(path)), expected[path.as_posix()]):
                        raise Problem(f"{target} has other work in it. Move it aside first")
                    ready.append((part, target))
            for part, target in ready:
                target.parent.mkdir(parents=True, exist_ok=True)
                os.replace(part, target)
        for step in steps:
            state[step.name] = dict(key=step.key, files={str(p): build_art.inventory(ROOT / p) for p in step.outputs})
    build_art.CACHE.mkdir(parents=True, exist_ok=True)
    build_art.MANIFEST.write_text(json.dumps(dict(format=build_art.FORMAT, steps=state), indent=1) + "\n")
    ART_PACK.write_text(json.dumps(dict(tools=index["tools"], file=digest(file)), indent=1) + "\n")
    print(f"Installed {len(ready)} art files")


# The package

def package(target, edition, app, folder):
    """Run Unreal's own packager. Return the folder that holds what it made."""
    logs = folder / "logs"
    unreal, project = engine(), ROOT / "Quest.uproject"
    run("Compiling the editor", host.compile_editor(project), logs / "editor.log")
    check_art()
    try:
        gameplay_audio.ensure(required=True)
    except (ValueError, OSError, RuntimeError) as exc:
        raise Problem(str(exc)) from exc
    command = [host.PACKAGER, "BuildCookRun", f"-project={project}",
               "-target=Quest", f"-platform={target.platform}", "-clientconfig=Shipping",
               f"-ubtargs=-QuestEdition={edition.capitalize()} -QuestSteamApp={app}", "-build", "-skipbuildeditor", "-cook", "-stage",
               "-pak", "-package", "-archive", f"-archivedirectory={folder / 'made'}", "-nodebuginfo",
               "-unattended", "-nop4", "-utf8output"]
    if target is WINDOWS:
        # Put Microsoft's runtime beside the game, so that a new PC needs no installer.
        command.append(f"-applocaldirectory={unreal / 'Binaries/ThirdParty/AppLocalDependencies'}")
    run("Packaging the game. A first build can take an hour", command, logs / "package.log")
    for manifest in (STAGED / target.name).glob("Manifest_*.txt"):
        shutil.copy2(manifest, logs)
    return folder / "made" / target.name


def finish_windows(made, folder):
    game, symbols = folder / "game", folder / "symbols"
    made.rename(game)
    symbols.mkdir()
    for manifest in game.glob("Manifest_*.txt"):
        manifest.unlink()
    for file in (ROOT / "Binaries/Win64").glob("Quest-Win64-Shipping.pdb"):
        shutil.copy2(file, symbols)
    return "unsigned"


def tool(*command):
    result = subprocess.run([str(part) for part in command], text=True, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT)
    if result.returncode:
        raise Problem(f"{Path(str(command[0])).name} failed: {result.stdout.strip()[-1500:]}")
    return result.stdout


def signing(target):
    """Find a missing certificate or Apple login now, and not after an hour of packaging."""
    identity, account = os.environ.get("QUEST_SIGN_IDENTITY"), os.environ.get("QUEST_NOTARY_PROFILE")
    if target is not MAC or not (identity or account):
        return
    if not identity:
        raise Problem("QUEST_NOTARY_PROFILE needs QUEST_SIGN_IDENTITY too. Apple notarizes only a signed app")
    if identity != "-" and identity not in tool("security", "find-identity", "-v", "-p", "codesigning"):
        raise Problem(f"This Mac's keychain has no valid certificate named {identity}")
    if account:
        tool("xcrun", "notarytool", "history", "--keychain-profile", account)


def notarize(app, account, logs):
    """Send the app to Apple. A refusal still ends without an error, so read the answer."""
    with TemporaryDirectory() as temporary:
        upload = Path(temporary) / "Quest.zip"
        tool("ditto", "-c", "-k", "--keepParent", app, upload)
        # Progress goes to the other stream. This one holds only the answer.
        result = subprocess.run(["xcrun", "notarytool", "submit", str(upload), "--keychain-profile", account, "--wait",
                                 "--output-format", "json"], text=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    try:
        answer = json.loads(result.stdout)
    except ValueError:
        raise Problem(f"notarytool failed: {(result.stderr or result.stdout).strip()[-1500:]}") from None
    if answer.get("status") != "Accepted":
        reasons = logs / "notarization.json"
        if answer.get("id"):
            tool("xcrun", "notarytool", "log", answer["id"], "--keychain-profile", account, reasons)
        raise Problem(f"Apple did not notarize the app: {answer.get('status') or answer.get('message')}. "
                      + (f"Read {reasons}" if reasons.is_file() else "Apple gave no log"))
    tool("xcrun", "stapler", "staple", app)


def finish_mac(made, folder, edition, facts):
    """Name, strip and sign the app. Unreal signs it only to run on the Mac that built it."""
    game, symbols = folder / "game", folder / "symbols"
    apps = list(made.glob("*.app"))
    if len(apps) != 1:
        raise Problem(f"Expected one app in {made}")
    game.mkdir()
    symbols.mkdir()
    app = game / (edition.name + ".app")
    apps[0].rename(app)
    shutil.rmtree(folder / "made")

    plist = app / "Contents/Info.plist"
    info = plistlib.loads(plist.read_bytes())
    info.update(CFBundleName=edition.name, CFBundleDisplayName=edition.name, CFBundleIdentifier=edition.bundle,
                CFBundleShortVersionString=facts["version"], CFBundleVersion=facts["version"],
                QuestRevision=facts["revision"])
    plist.write_bytes(plistlib.dumps(info))
    program = app / "Contents/MacOS" / info["CFBundleExecutable"]
    # Keep the names that explain a crash report. They also list this computer's folders.
    shutil.copy2(program, symbols)
    tool("strip", "-S", program)
    # Steam's library asks to be beside the program, but Unreal puts it with the
    # others. Look for it there, or a game for a Steam app cannot start.
    tool("install_name_tool", "-change", "@loader_path/libsteam_api.dylib", "@rpath/libsteam_api.dylib", program)

    identity = os.environ.get("QUEST_SIGN_IDENTITY", "-")
    sign = ["codesign", "--force", "--options", "runtime", "--sign", identity,
            "--timestamp" if identity != "-" else "--timestamp=none"]
    for file in sorted(app.rglob("*.dylib")):
        if not file.is_symlink():
            tool(*sign, file)
    tool(*sign, "--entitlements", ENTITLEMENTS, app)
    if identity == "-":
        return "ad hoc"
    account = os.environ.get("QUEST_NOTARY_PROFILE")
    if not account:
        return "Developer ID"
    print("Waiting for Apple to notarize the app", flush=True)
    notarize(app, account, folder / "logs")
    return "notarized"


# Checking what was made

# Player data, editable art, debug files and credentials.
FORBIDDEN = (".blend", ".fbx", ".uasset", ".umap", ".uproject", ".pdb", ".dsym", ".log", ".json", ".key", ".p8",
             ".p12", ".pem", ".env", ".rs", ".cpp", ".cs", ".py", ".sh")
# Every scene plays in the engine, so a player's game has no film.
MOVIES = (".mp4", ".m4v", ".mov", ".avi", ".webm", ".mkv", ".wmv", ".bk2")
# What Steam carries between computers. cli_save/cloud.rs writes it.
CLOUD_FILE = "heroes.json"
PRIVATE = ("questaudio", "questprofiles", ".quest", ".active-account", ".ds_store", "saved", "developers", "progress")


def files(game):
    return sorted(path for path in game.rglob("*") if path.is_file() or path.is_symlink())


def inner(game, target):
    """The folder that Unreal treats as its root. A Mac app keeps it inside."""
    return next(game.glob("*.app")) / "Contents/UE" if target is MAC else game


def check_contents(game, logs, target, app=0):
    found = files(game)
    names = {path.relative_to(inner(game, target)).as_posix() for path in found
             if path.is_relative_to(inner(game, target))}
    needed = {f"Quest/Binaries/{target.platform}/{target.library}"}
    needed |= {f"Quest/Content/Paks/Quest-{target.name}.{kind}" for kind in ("pak", "ucas", "utoc")}
    if target is WINDOWS:
        needed |= {"Quest.exe", "Quest/Binaries/Win64/Quest-Win64-Shipping.exe"}
        needed |= {f"Quest/Binaries/Win64/{name}.dll" for name in ("msvcp140", "vcruntime140", "vcruntime140_1")}
    # Steam's library must be there only if the game was built to use it.
    steam = {name for name in names if name.endswith(("/libsteam_api.dylib", "/steam_api64.dll"))}
    if bool(steam) != bool(app):
        raise Problem("Steam's library is missing" if app else f"{sorted(steam)[0]} must not ship without a Steam app")
    missing = needed - names
    if not (game / notices.NAME).is_file():
        missing.add(notices.NAME)
    if missing:
        raise Problem("missing " + ", ".join(sorted(missing)))
    for path in found:
        parts = [part.lower() for part in path.relative_to(game).parts]
        if parts[-1].endswith(FORBIDDEN + MOVIES) or set(parts) & set(PRIVATE):
            raise Problem(f"{path.relative_to(game)} must not ship")
    # Unreal lists what it put in its archive, which can't be searched directly.
    archived = {line.split("\t")[0] for line in
                (logs / f"Manifest_UFSFiles_{target.platform}.txt").read_text(encoding="utf-8-sig").splitlines()}
    for name in archived:
        if name.startswith("Quest/") and set(name.lower().split("/")) & set(PRIVATE) or name.lower().endswith(MOVIES):
            raise Problem(f"{name} must not ship")
        # Unreal adds a few plain media plugins to every game by itself. This one was only for the film.
        if "/electraplayer/" in name.lower():
            raise Problem(f"{name} belongs to a movie player, and no scene needs one")
    models = build_art.figures.names(build_art.TOOLS)
    art = {f"Quest/{path.as_posix()}" for name in models for path in build_art.packages(name)}
    art |= {f"Quest/Content/{name}.uasset" for name in build_art.SURFACES}
    art |= {f"Quest/{path.as_posix()}" for path in build_art.MOTION}
    bank = f"Quest/Content/{gameplay_audio.PRODUCTION}/"
    approved = {bank + name + ".uasset" for name in gameplay_audio.MASTERS}
    extra = {name for name in archived if name.startswith(bank) and name.endswith(".uasset")} - approved
    if extra:
        raise Problem(f"Unapproved audio {sorted(extra)[0]} must not ship")
    art |= approved
    art |= {"Quest/Config/Smooth.txt", "Quest/Config/Performance.txt"}
    if art - archived:
        raise Problem(f"{len(art - archived)} files were not cooked, such as {sorted(art - archived)[0]}")
    return f"{len(found)} files with all {len(models)} models"


def check_icon(game, logs, target):
    """Unreal falls back to its own icon without a word."""
    if target is WINDOWS:
        # Windows keeps an icon inside each program, exactly as it was in the file.
        picture = icon.unpack_ico(icon.WINDOWS.read_bytes())[256]
        for name in ("Quest.exe", "Quest/Binaries/Win64/Quest-Win64-Shipping.exe"):
            if picture not in (game / name).read_bytes():
                raise Problem(f"{name} does not have Quest's icon")
        return "Quest's own on both programs"
    app = next(game.glob("*.app")) / "Contents"
    name = plistlib.loads((app / "Info.plist").read_bytes()).get("CFBundleIconFile")
    file = app / "Resources" / f"{(name or '').removesuffix('.icns')}.icns"
    if not name or not file.is_file():
        raise Problem("the app has no icon")
    # Xcode compresses the pictures again, so only a person can recognize them.
    tool("sips", "-s", "format", "png", file, "--out", logs / "icon.png")
    return f"look at {logs / 'icon.png'}. It must show the sunrise crest"


def check_privacy(game, found=None):
    """No file may name the person or the folders that built it, or hold the playtest tools."""
    secrets = {str(folder) for folder in (Path.home(), REPO)}
    secrets |= {folder.replace("\\", "/") for folder in secrets}
    codes = ("utf-8", "utf-16-le")
    patterns = {text.encode(code): "a folder name from this computer" for text in secrets for code in codes}
    # What ./Unreal/play.sh --debug adds, in Rust and then in C++.
    tools = (bridge.PLAYTEST_MARK, "Debug:Toggle", "QuestDrive=")
    patterns.update({text.encode(code): "the playtest tools" for text in tools for code in codes})
    longest = max(map(len, patterns))
    for path in found or files(game):
        with path.open("rb") as stream:
            tail = b""
            for block in iter(lambda: stream.read(1 << 24), b""):
                for pattern, what in patterns.items():
                    if pattern in tail + block:
                        raise Problem(f"{path.relative_to(game)} contains {what}")
                tail = block[-longest:]
    return "no folder names from this computer and no playtest tools"


def check_signature(game, signed=""):
    app = next(game.glob("*.app"))
    tool("codesign", "--verify", "--deep", "--strict", app)
    described = tool("codesign", "--display", "--verbose=2", app)
    given = plistlib.loads(subprocess.run(["codesign", "--display", "--entitlements", "-", "--xml", str(app)],
                                          stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, check=True).stdout)
    if given != plistlib.loads(ENTITLEMENTS.read_bytes()):
        raise Problem(f"the app has other entitlements than {ENTITLEMENTS.name}: {sorted(given)}")
    if "runtime" not in described:
        raise Problem("the app does not use Apple's hardened runtime, which notarization needs")
    if signed == "notarized":
        # What a player's Mac asks before it opens the app for the first time.
        tool("xcrun", "stapler", "validate", app)
        tool("spctl", "--assess", "--type", "execute", app)
        return "sealed, notarized, without a sandbox, and ready for the Steam overlay"
    return "sealed, without a sandbox, and ready for the Steam overlay"


def settings_folder():
    if machine() is MAC:
        return Path.home() / "Library/Application Support"
    return Path(os.environ["LOCALAPPDATA"])


def listing(folder):
    return {str(path): (path.stat().st_size, path.stat().st_mtime_ns) for path in folder.rglob("*") if path.is_file()}


def play(game, user, terminal, log, player=None):
    """Open the finished game as a player would, and return what it saw."""
    report = user / "Package.json"
    program = next((next(game.glob("*.app")) / "Contents/MacOS").iterdir()) if machine() is MAC else game / "Quest.exe"
    env = {**clean_environment(), "QUEST_DIR": str(terminal)}
    with log.open("w") as stream:
        process = subprocess.Popen([str(program), f"-UserDir={user}", "-QuestPackageCheck", "-windowed",
                                    "-ResX=1280", "-ResY=720", "-NoSound",
                                    *([f"-QuestPlayer={player}"] if player else [])], env=env, cwd=user,
                                   stdout=stream, stderr=subprocess.STDOUT)
        try:
            process.wait(PLAY_LIMIT)
        except subprocess.TimeoutExpired:
            if machine() is WINDOWS:  # Quest.exe starts the game as a child.
                subprocess.run(["taskkill", "/F", "/T", "/PID", str(process.pid)], stdout=subprocess.DEVNULL)
            process.kill()
            process.wait()
            shots = sorted(user.rglob("Package-*.png"), key=lambda shot: shot.stat().st_mtime)
            raise Problem(f"the game did not {'close' if report.is_file() else 'finish playing'} within {PLAY_LIMIT} s. "
                          + (f"Its last picture was {shots[-1].name}" if shots else "It needs a desktop to draw on")) from None
    closed = time.time()
    if not report.is_file():
        raise Problem(f"the game closed without a report. Its exit status was {process.returncode}")
    seen = json.loads(report.read_text(encoding="utf-8-sig"))
    seen["closing"] = round(closed - report.stat().st_mtime)
    report.unlink()
    if "refused" in seen:
        raise Problem(f"the game refused to start: {seen['refused']}")
    return seen


def judge(first, second):
    """A later run must open the hero that an earlier one saved."""
    if not first["created"] or second["created"] or (first["heroes"], second["heroes"]) != (1, 1):
        raise Problem(f"the hero was not found again: {first}, then {second}")
    saved, opened = first["finish"], second["start"]
    if opened["hero"] != saved["hero"] or (opened["level"], opened["xp"]) < (saved["level"], saved["xp"]):
        raise Problem(f"progress was lost: saved {saved}, opened {opened}")
    if (saved["level"], saved["xp"]) <= (first["start"]["level"], first["start"]["xp"]):
        raise Problem("the hero gained nothing in the first run")
    return (f"created {saved['hero']}, reached level {saved['level']}, quit and resumed. "
            f"Closing took {first['closing']} s, then {second['closing']} s")


def judge_scenes(seen):
    still = [name for name, reached in seen.items() if reached <= 0]
    if still or not seen:
        raise Problem(f"a cinematic did not play: {', '.join(still) or 'the package has none'}")
    return f"Played {', '.join(seen)}"


def check_play(game, logs):
    own = [settings_folder() / edition.name for edition in EDITIONS.values()]
    before = [listing(folder) for folder in own]
    with TemporaryDirectory(prefix="quest-play-") as folder:
        user, terminal = Path(folder).resolve() / "player", Path(folder).resolve() / "terminal"
        user.mkdir()
        terminal.mkdir()
        (terminal / "keep.txt").write_text("The terminal game's folder")
        kept = listing(terminal)
        # Play, quit and resume. Then give another computer only the file that
        # Steam would carry there.
        other = Path(folder).resolve() / "other computer"
        carried = Path(PLAYER, "Cloud", CLOUD_FILE)
        runs = []
        for number, computer in enumerate((user, user, other), 1):
            if computer is other:
                (other / carried).parent.mkdir(parents=True)
                shutil.copyfile(user / carried, other / carried)
            runs.append(play(game, computer, terminal, logs / f"play-{number}.log", PLAYER))
            (logs / f"play-{number}.json").write_text(json.dumps(runs[-1], indent=1) + "\n")
            for shot in computer.rglob("Package-*.png"):
                shutil.move(str(shot), str(logs / f"{number}-{shot.name}"))
        saves = list((user / PLAYER / "Saved/QuestProfiles").glob("*.json"))
        if not saves:
            raise Problem("the game saved nothing in its player's folder")
        if listing(terminal) != kept:
            raise Problem("the game changed the terminal's folder")
    if [listing(folder) for folder in own] != before:
        raise Problem("the check reached this computer's own saves")
    # The second run made no hero either, so this compares only the progress.
    judge(dict(runs[1], created=True), runs[2])
    return f"{judge(*runs[:2])}. The hero then opened on another computer. {judge_scenes(runs[0]['scenes'])}"


def check(folder):
    """Judge the finished files, never the ones they were made from."""
    record = folder / "release.json"
    facts = json.loads(record.read_text())
    target = machine()
    if facts["platform"] != target.name:
        raise Problem(f"Check a {facts['platform']} release on {facts['platform']}")
    game, logs = folder / "game", folder / "logs"
    library = inner(game, target) / f"Quest/Binaries/{target.platform}/{target.library}"
    steps = [("contents", lambda: check_contents(game, logs, target, facts.get("steam", 0))),
             ("icon", lambda: check_icon(game, logs, target)), ("privacy", lambda: check_privacy(game)),
             ("library", lambda: check_library(library))]
    if target is MAC:
        steps.append(("signature", lambda: check_signature(game, facts["signed"])))
    steps.append(("play", lambda: check_play(game, logs)))
    results = {}
    for name, step in steps:
        try:
            results[name] = dict(passed=True, detail=step())
        except (Problem, OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
            results[name] = dict(passed=False, detail=str(error) or type(error).__name__)
        print(f"{'PASS' if results[name]['passed'] else 'FAIL'}  {name:<10} {results[name]['detail']}", flush=True)
    facts["checks"] = results
    facts["files"] = {path.relative_to(game).as_posix(): dict(size=path.stat().st_size, sha256=digest(path))
                      for path in files(game) if not path.is_symlink()}
    record.write_text(json.dumps(facts, indent=1) + "\n")
    for problem in obstacles(facts):
        print(f"NOT READY TO UPLOAD  {problem}")
    print(f"{'PASSED' if passed(facts) else 'FAILED'}  {folder}")
    return 0 if passed(facts) else 1


def passed(facts):
    return bool(facts.get("checks")) and all(result["passed"] for result in facts["checks"].values())


def build(name, app=0):
    if app < 0:
        raise Problem("A Steam app ID is a positive number")
    target, edition, facts = machine(), EDITIONS[name], source()
    signing(target)
    label = "-".join([time.strftime("%Y%m%d-%H%M%S"), edition.name.replace(" ", ""), target.name,
                      facts["revision"][:8]] + ["edited"] * facts["edited"])
    folder = RELEASES / label
    (folder / "logs").mkdir(parents=True)
    build_library(target, folder / "logs/library.log")
    made = package(target, name, app, folder)
    signed = finish_mac(made, folder, edition, facts) if target is MAC else finish_windows(made, folder)
    notices.write(folder / "game", target.triple, time.strftime("%Y"))
    if source() != facts:
        raise Problem("The source changed while the game was building. Build it again")
    facts.update(edition=name, steam=app, platform=target.name, signed=signed, built=time.strftime("%Y-%m-%d %H:%M:%S %z"),
                 unreal=json.loads((engine() / "Build/Build.version").read_text())["Changelist"],
                 rust=subprocess.check_output(["rustc", "--version"], cwd=REPO, text=True).strip())
    (folder / "release.json").write_text(json.dumps(facts, indent=1) + "\n")
    return check(folder)


# Steam

def obstacles(facts):
    """Why a release is good enough to test here and not good enough to send."""
    found = [] if passed(facts) else ["Its checks did not all pass"]
    if facts["edited"]:
        found.append("It was built from uncommitted edits, so nobody could build it again")
    if facts["platform"] == "Mac" and facts["signed"] != "notarized":
        found.append(f"Steam needs a notarized Mac app, and this one is signed {facts['signed']}")
    if not facts.get("steam"):
        found.append("It was built without --steam-app, so it has no Steam Cloud or folder for each player")
    return found


def differences(game, facts):
    """Files that are not the ones that passed the checks."""
    return [name for name, info in facts.get("files", {}).items() if not (game / name).is_file()
            or (game / name).stat().st_size != info["size"] or digest(game / name) != info["sha256"]]


def intact(folder, facts):
    """One of the two games was copied from another computer, where its checks ran. Every file must have arrived."""
    lost = differences(folder / "game", facts)
    if lost:
        raise Problem(f"{len(lost)} files in {folder / 'game'} are missing or changed. "
                      f"Copy the folder again. The first is {lost[0]}")


def installed(folder, game):
    """Steam sends files through its own servers and keeps old ones between updates. Compare what arrived."""
    facts = json.loads((folder / "release.json").read_text())
    if not facts.get("files"):
        raise Problem(f"{folder} has no list of files. Run release.py check on it first")
    if not game.is_dir():
        raise Problem(f"{game} is not a folder. In Steam, choose Manage, then Browse local files")
    lost = differences(game, facts)
    extra = sorted({path.relative_to(game).as_posix() for path in files(game) if not path.is_symlink()} - set(facts["files"]))
    if lost or extra:
        raise Problem("\n".join([f"{game} is not {folder.name}"] + [f"  missing or changed  {name}" for name in lost[:10]]
                                + [f"  not in the release  {name}" for name in extra[:10]]
                                + [f"  {len(lost)} missing or changed, {len(extra)} extra"]))
    if facts["platform"] == "Mac":
        # Links and permissions can be lost too. Either one breaks the seal.
        check_signature(game, facts["signed"])
    print(f"PASS  {len(facts['files'])} files match {folder.name}, from {facts['revision'][:10]}")
    return 0


def quote(value):
    text = str(value)
    if '"' in text or "\n" in text:
        raise Problem(f"SteamPipe can't read {text!r}")
    return f'"{text}"'


def vdf(name, fields, depth=0):
    tab = "\t" * depth
    lines = [f"{tab}{quote(name)}", tab + "{"]
    for key, value in fields.items():
        lines.append(vdf(key, value, depth + 1) if isinstance(value, dict)
                     else f"{tab}\t{quote(key)} {quote(value)}")
    return "\n".join(lines + [tab + "}"])


def steam(folders, app, depots, branch, upload, out=None):
    """Write the scripts that steamcmd reads. Only a person running steamcmd can send them."""
    if branch and branch.lower() == "default":
        raise Problem("Steam sets the default branch only from its website. Name a private branch")
    releases = [(folder.resolve(), json.loads((folder / "release.json").read_text())) for folder in folders]
    platforms = [facts["platform"] for _, facts in releases]
    if len(set(platforms)) != len(platforms):
        raise Problem("Give one release for each platform")
    if len({tuple(facts[k] for k in ("revision", "questcore", "edition", "version")) for _, facts in releases}) != 1:
        raise Problem("The releases must come from the same revision and edition")
    if any(platform not in depots for platform in platforms):
        raise Problem("Give each release a depot: " + ", ".join(f"--{p.lower()}-depot" for p in platforms))
    numbers = [app, *(depots[platform] for platform in platforms)]
    if any(number <= 0 for number in numbers) or len(set(numbers)) != len(numbers):
        raise Problem("The app and each depot need their own Steam ID")
    if any(facts.get("steam", 0) not in (0, app) for _, facts in releases):
        raise Problem(f"A release was built for another Steam app. Build with --steam-app {app}")
    for folder, facts in releases:
        intact(folder, facts)
    problems = [f"{facts['platform']}: {why}" for _, facts in releases for why in obstacles(facts)]
    if upload and problems:
        raise Problem("Not ready to upload\n" + "\n".join(problems))
    facts = releases[0][1]
    out = out or RELEASES / f"Steam-{app}"
    out.mkdir(parents=True, exist_ok=True)
    for folder, one in releases:
        depot = depots[one["platform"]]
        (out / f"depot_build_{depot}.vdf").write_text(vdf("DepotBuild", {
            "DepotID": depot, "ContentRoot": (folder / "game").as_posix(),
            "FileMapping": {"LocalPath": "*", "DepotPath": ".", "Recursive": 1}, "FileExclusion": "*.DS_Store"}) + "\n")
    script = out / f"app_build_{app}.vdf"
    script.write_text(vdf("AppBuild", {
        "AppID": app, "Desc": f"{EDITIONS[facts['edition']].name} {facts['version']} {facts['revision'][:10]}",
        "Preview": 0 if upload else 1, "SetLive": branch if upload and branch else "", "ContentRoot": releases[0][0].as_posix(),
        "BuildOutput": (out / "output").as_posix(),
        "Depots": {depots[one["platform"]]: f"depot_build_{depots[one['platform']]}.vdf" for _, one in releases}}) + "\n")
    for problem in problems:
        print(f"NOT READY TO UPLOAD  {problem}")
    print(f"Wrote {script} for {' and '.join(platforms)}\n"
          f"{'This uploads the build' if upload else 'This only previews the build and uploads nothing'}. "
          f"Run it yourself:\n  steamcmd +login ACCOUNT +run_app_build {quote(script)} +quit")
    return 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    actions = parser.add_subparsers(dest="action", required=True)
    one = actions.add_parser("build")
    one.add_argument("--edition", choices=EDITIONS, default="playtest")
    one.add_argument("--steam-app", type=int, default=0, metavar="ID", help="the app's number in Steamworks")
    actions.add_parser("check").add_argument("folder", type=Path)
    actions.add_parser("bridge")
    for name in ("save-art", "load-art"):
        actions.add_parser(name).add_argument("file", type=Path)
    one = actions.add_parser("steam")
    one.add_argument("folders", type=Path, nargs="+")
    one.add_argument("--app", type=int, required=True)
    one.add_argument("--mac-depot", type=int)
    one.add_argument("--windows-depot", type=int)
    one.add_argument("--branch", help="a private branch to set live after the upload")
    one.add_argument("--upload", action="store_true", help="write a real build instead of a preview")
    one = actions.add_parser("installed")
    one.add_argument("folder", type=Path, help="the release that was uploaded")
    one.add_argument("game", type=Path, help="the folder that Steam installed")
    args = parser.parse_args(argv)
    try:
        if args.action == "build":
            return build(args.edition, args.steam_app)
        if args.action == "check":
            return check(args.folder.resolve())
        if args.action == "installed":
            return installed(args.folder.resolve(), args.game.resolve())
        if args.action == "bridge":
            source()
            RELEASES.mkdir(parents=True, exist_ok=True)
            path = build_library(machine(), RELEASES / "library.log")
            print(f"PASS  {check_library(path)}\nPASS  {check_privacy(path.parent, [path])}\n{path}")
        elif args.action == "steam":
            depots = {"Mac": args.mac_depot, "Windows": args.windows_depot}
            return steam(args.folders, args.app, {k: v for k, v in depots.items() if v is not None},
                         args.branch, args.upload)
        else:
            (save_art if args.action == "save-art" else load_art)(args.file.resolve())
    except (Problem, RuntimeError) as error:
        print(f"FAILED  {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
