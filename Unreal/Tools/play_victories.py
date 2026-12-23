"""Verify a challenge from the shop through the live viewport to the claimed result.

Uses the opt-in viewport-tests bridge and a fresh copy of an Ascent checkpoint.
The controller may request presses only. The Rust simulation runs normally.
"""
from __future__ import annotations

import argparse
from dataclasses import dataclass
from itertools import count
from pathlib import Path
import re
import shutil

import live_check
import progress
import viewport_movie

# Match the difficulties exercised by the original bridge players.
TIERS = {
    "Rune": 3, "Sudoku": 1, "VaultWarden": 1, "Minesweeper": 0, "ShardFusion": 0,
    "Gomoku": 0, "Morris": 0, "Chess": 0, "Go": 0, "RunicShift": 0, "Snake": 3,
    "Jezzball": 0, "FlappyBird": 0, "RunicLights": 3,
}


def post(kind, tier, commands, attempt, file, length):
    """Publish only a verified, played and collected win."""
    report = progress.load()
    title = next(item["name"] for item in report["trials"] if item["id"] == kind)
    key = "victory-" + kind
    report["victories"][kind] = {"tier": tier, "proof": key}
    detail = (f"{tier} · A test player sent {commands} key presses through Unreal. "
              f"The game counted the win after the reward was claimed.")
    if attempt > 1:
        detail += f" This was attempt {attempt} in the batch."
    viewport_movie.attach(report, key, title, "Challenges", detail, file, length, max(.6, (length / 30 - 4.) * .65))
    total = len(report["trials"])
    won = len(report["victories"])
    live = next(item for item in report["items"] if item["id"] == "live")
    live["summary"] = f"{won} of {total} games have verified wins in the running Unreal build."
    live["evidence"] = ("Each win went through Unreal’s keyboard controls, the result screen and a reward check. "
                        "Open Playtests for each game’s evidence. These are scripted input runs on isolated saves.")
    live["media"] = key
    if won == total:
        live["state"] = "done"
        live.pop("next", None)
    else:
        live["next"] = f"Complete live wins in the remaining {total-won} games."
    for card in report["checks"]:
        if card[3] == "live":
            card[2] = (f"All {total} games passed an action check. Recorded Rust wins cover all {total}. "
                       f"Live viewport wins have been verified in {won} games.")
    report["focus"] = dict(id="live", label="Live Unreal playtest", media=key, title=title,
                           body=detail, next=live.get("next", ""))
    update = f"Live win in {title}"
    progress.publish(report, "live", update, detail)


@dataclass
class Match:
    kind: str
    tier: int
    log: Path
    attempt: int
    publish: bool

    def save(self, views):
        output = self.log.read_text(errors="replace")
        played = re.search(r"Quest match result (\w+) ([^\n]+?) Win with (\d+) viewport commands", output)
        if (not played or played[1] != self.kind or not int(played[3]) or
                f"Quest probe passed Victories {self.kind}, claimed win" not in output):
            raise RuntimeError(f"No verified victory in {self.log}")
        file, frames = viewport_movie.movie(views, "Live-" + self.kind)
        if self.publish:
            post(self.kind, played[2], int(played[3]), self.attempt, file, frames)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("games", nargs="+", choices=TIERS)
    parser.add_argument("--port", type=int, default=8070)
    parser.add_argument("--checkpoint", type=Path)
    parser.add_argument("--attempts", type=int, default=1, help="retry settled losses on fresh copies")
    parser.add_argument("--publish", action="store_true", help="add verified victories to Progress.html")
    args = parser.parse_args()
    if args.attempts < 1:
        parser.error("Use one or more attempts")
    if not all(shutil.which(t) for t in ["ffmpeg", "ffprobe"]):
        parser.error("Install FFmpeg with ffprobe")
    if not (live_check.ROOT / "Bridge/target/viewport/release/libquest_bridge.dylib").is_file():
        parser.error("Build the viewport-tests feature in its own target directory first")
    progress.CLIPS.mkdir(parents=True, exist_ok=True)
    live_check.DECK.mkdir(parents=True, exist_ok=True)
    lost = []
    for kind in args.games:
        for attempt in range(1, args.attempts + 1):
            for number in count(1):
                log = live_check.DECK / f"Victory-{kind}-{args.port}-{number}.log"
                if not log.exists():
                    break
            print(f"{kind} · attempt {attempt} · {log}", flush=True)
            match = Match(kind, TIERS[kind], log, attempt, args.publish)
            if live_check.test("Victories", args.checkpoint, args.port, match=match):
                break
        else:
            lost.append(kind)
    if lost:
        raise SystemExit(f"Played without a win: {', '.join(lost)}")


if __name__ == "__main__":
    main()
