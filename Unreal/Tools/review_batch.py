"""Run numeric Unreal rehearsals, with a new world and a separate log for each take."""
import os
import re
import subprocess

from editor_log import has_presentation_error
import host


def split(text, names):
    """Require every pass to start and finish in order, even for a repeated take."""
    markers = list(re.finditer(r"^.*?Quest audit (start|end) (\d+) (\S+)$", text, re.MULTILINE))
    expected = [(event, str(i), name) for i, name in enumerate(names) for event in ("start", "end")]
    if [marker.groups() for marker in markers] != expected:
        raise ValueError("Missing, repeated or out-of-order Unreal rehearsal")
    # Keep startup, travel and shutdown diagnostics in the individual logs too.
    cuts = [0, *(m.start() for m in markers[2::2]), len(text)]
    return [text[a:b] for a, b in zip(cuts, cuts[1:])]


def run(project, records, flags, port, timeout):
    """Launch identical checks together. Each record is a (take path, log path) pair."""
    takes, logs = zip(*records)
    names = [path.stem for path in takes]
    batch = len(records) > 1
    output = logs[0].with_suffix(".batch.log") if batch else logs[0]
    cmd = [host.EDITOR, project / "Quest.uproject", "-game", "-unattended", "-NoSplash", "-NoSound", "-NoP4",
           "-stdout", "-FullStdOutLogOutput", "-QuestReview", "-QuestTake=" + "+".join(names),
           f"-ModelContextProtocolPort={port}", *flags]
    if batch:
        cmd.append("-QuestReviewBatch")
    cmd += host.review_worker(project, *dict.fromkeys(takes))
    env = {k: v for k, v in os.environ.items() if not k.startswith("QUEST_")}
    with output.open("w") as stream:
        try:
            subprocess.run(cmd, cwd=project, env=env, stdin=subprocess.DEVNULL, stdout=stream, stderr=subprocess.STDOUT,
                           check=True, timeout=timeout * len(records))
        except subprocess.TimeoutExpired as error:
            raise SystemExit(f"Unreal timed out after {error.timeout} seconds. Read {output}") from None
        except subprocess.CalledProcessError as error:
            raise SystemExit(f"Unreal exited with {error.returncode}. Read {output}") from None
    text = output.read_text(errors="replace")
    if has_presentation_error(text):
        raise SystemExit(f"Review Unreal's errors in {output}")
    if batch:
        try:
            parts = split(text, names)
        except ValueError as error:
            raise SystemExit(f"{error}. Read {output}") from None
        for log, part in zip(logs, parts):
            log.write_text(part, encoding="utf-8")
