"""Render two contiguous parts of one replay in private Unreal project directories."""
from contextlib import ExitStack
import json
import os
from pathlib import Path
import re
import struct
import subprocess
from tempfile import TemporaryDirectory
import time

from editor_log import has_presentation_error
import frame_check
import host
import targets


def enabled():
    workers = os.environ.get("QUEST_REPLAY_WORKERS", "1")
    if workers == "1":
        return False
    if workers != "2":
        raise SystemExit("QUEST_REPLAY_WORKERS must be 1 or 2")
    machine = host.capacity()
    if machine.cpus < 8 or machine.available < 12:
        print("Using one replay worker. Two need eight logical CPUs and 12 GiB available.", flush=True)
        return False
    return True


def parts(shots):
    # Measured at Smooth, boards take about 0.5 s, fields 0.75 s and Deep
    # 2.2 s. These relative costs only choose where to split the ordered take.
    deep_cost = 9

    def weight(frame):
        panel = frame.get("panel") or {}
        return deep_cost if panel.get("deep") else 2 if panel.get("board") else 3

    # FDeepPage::Card and Ledger retain heights and scroll positions even
    # across unrelated screens. Both reset on a switch between the two
    # ledger pages. Other pages and modals can skip one or both functions.
    items = list(shots.items())
    history = {}
    previous = None
    total = sum(map(weight, shots.values()))
    cost = 0
    for index in range(1, len(items)):
        name, frame = items[index - 1]
        cost += weight(frame)
        deep = (frame.get("panel") or {}).get("deep")
        if deep:
            page = None if deep.get("modal") else deep.get("mode")
            if {previous, page} == {"Active", "Deploy"}:
                history.clear()
            history[name] = frame
            previous = page
        if cost >= total - cost + deep_cost * len(history):
            break
    # Repeat the immediate predecessor too, to exercise the real transition.
    return dict(items[:index]), {**history, **dict(items[index - 1:])}


def render(jobs, timeout):
    """Inherit the checker's process group. Stop and reap both games on any failure."""
    end = time.monotonic() + timeout
    processes = []
    try:
        for cmd, env, log in jobs:
            with log.open("w") as stream:
                proc = subprocess.Popen(cmd, cwd=frame_check.ROOT, env=env, stdin=subprocess.DEVNULL,
                                        stdout=stream, stderr=subprocess.STDOUT)
                processes.append((proc, log))
        while True:
            waiting = []
            for proc, log in processes:
                status = proc.poll()
                if status is None:
                    waiting.append(log)
                elif status:
                    raise SystemExit(f"Replay worker exited with {status}. Read {log}")
            if not waiting:
                return
            if time.monotonic() >= end:
                raise SystemExit(f"Replay timed out after {timeout} s. Read {waiting[0]}")
            time.sleep(.1)
    finally:
        for proc, _ in processes:
            if proc.poll() is None:
                if host.WINDOWS:
                    host.end(proc.pid)
                else:
                    proc.kill()
            proc.wait()


def combine(logs, groups):
    """Validate both raw logs before removing duplicate reports from the second."""
    reads = []
    for log, group in zip(logs, groups):
        if has_presentation_error(log):
            raise SystemExit("Unreal presentation error. Review both Preview-Contract worker logs")
        frame_check.check_writes(log, group)
        reads.append(targets.reports(log, group))
    repeated = groups[0].keys() & groups[1].keys()
    for name in repeated:
        if reads[0].get(name, []) != reads[1].get(name, []):
            raise SystemExit(f"Replay workers disagree about the controls on {name}")
    marker = re.compile(r"QuestTarget(?:Count)? (\S+)\t|Quest saved still Melee-(\S+)\.png")

    def keep(line):
        match = marker.search(line)
        return not match or (match[1] or match[2]) not in repeated

    return logs[0] + "\n" + "".join(line for line in logs[1].splitlines(keepends=True) if keep(line))


def check_png(path):
    # Only accept files from this worker's new directory, never a past run.
    with path.open("rb") as stream:
        header = stream.read(24)
        stream.seek(-12, 2)
        footer = stream.read()
    if (header[:8] != b"\x89PNG\r\n\x1a\n" or header[16:] != struct.pack(">II", 1600, 900)
            or footer != b"\0\0\0\0IEND\xaeB\x60\x82"):
        raise SystemExit(f"Incomplete or wrong-sized replay image {path.name}")


def capture(shots, *, preset, scratch=None):
    groups = parts(shots)
    results = frame_check.RESULTS
    results.mkdir(parents=True, exist_ok=True)
    destination = frame_check.ROOT / "Saved/Screenshots" / host.EDITOR_FOLDER
    jobs, images = [], {}
    base = {k: v for k, v in os.environ.items() if not k.startswith("QUEST_")}
    # Direct contract.py calls need the same cache and trace options as verify.py.
    base.update(host.apart(results.parent / "Zen"))
    port = host.free_port()
    with ExitStack() as stack:
        for index, group in enumerate(groups):
            if index:
                other = host.free_port()
                if other == port:
                    raise SystemExit("Could not allocate distinct Unreal ports")
                port = other
            folder = TemporaryDirectory(dir=scratch or results, prefix="render-")
            stack.callback(host.remove_check_home, folder, True)
            root = Path(folder.name).resolve()
            saved = root / "Saved"
            cmd = frame_check.command(saved / "ArtReview/TimingContract.json", group, port, [],
                                      capture=True, queue_writes=True, preset=preset)
            cmd += host.game_worker(frame_check.ROOT, root)
            env = dict(base, **host.home(root), TMPDIR=str(root), TEMP=str(root), TMP=str(root))
            log = results / f"Preview-Contract-{index + 1}.log"
            jobs.append((cmd, env, log))
            for name in group:
                path = saved / "Screenshots" / host.EDITOR_FOLDER / f"Melee-{name}.png"
                images.setdefault(name, []).append(path)
        extra = sum(map(len, groups)) - len(shots)
        print(f"Rendering {len(shots)} shots in two isolated workers with {extra} repeated for context", flush=True)
        render(jobs, frame_check.frame_timeout(len(shots)))
        for _, env, log in jobs:
            if (Path(env["HOME"]) / ".quest").exists():
                raise SystemExit(f"A replay worker wrote to ~/.quest. Read {log}")
        lines = combine([log.read_text(errors="replace") for _, _, log in jobs], groups)
        frame_check.check_writes(lines, shots)
        for paths in images.values():
            for path in paths:
                check_png(path)
        destination.mkdir(parents=True, exist_ok=True)
        for paths in images.values():
            paths[0].replace(destination / paths[0].name)
        frame_check.DATA.mkdir(parents=True, exist_ok=True)
        (frame_check.DATA / "TimingContract.json").write_text(json.dumps(shots))
        (results / "Preview-Contract.log").write_text(lines, encoding="utf-8")
        return lines
