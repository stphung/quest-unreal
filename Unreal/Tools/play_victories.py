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


def post(kind, tier, commands, attempt, file, length, payout, finish, claim):
    """Publish only a verified, played and collected win."""
    report = progress.load()
    title = next(item["name"] for item in report["trials"] if item["id"] == kind)
    # A fresh take gets a separate key. The previous result and its
    # timings remain available to its original development log entry.
    key = "victory-" + file.stem.removeprefix("Live-")
    old = report["victories"].get(kind, {}).get("proof")
    report["videos"] = [v for v in report["videos"] if v[0] != old]
    report["victories"][kind] = {
        "tier": tier, "proof": key, "reward": payout, "finish": finish, "claim": claim,
    }
    detail = (f"{tier} · {payout}. The reward shown after {commands} scripted board commands "
              f"matched the result screen.")
    if attempt > 1:
        detail += f" This was attempt {attempt} in the batch."
    viewport_movie.attach(report, key, title, "Challenges", detail, file, length, max(.6, (length / 30 - 4.) * .65))
    total = len(report["trials"])
    won = len(report["victories"])
    verified = sum("reward" in row for row in report["victories"].values())
    live = next(item for item in report["items"] if item["id"] == "live")
    live["summary"] = f"{won} of {total} games have verified wins in the running Unreal build."
    live["evidence"] = ("Each win went through Unreal’s keyboard controls, the result screen and a reward check. "
                        "Open Playtests for each game’s evidence. These are scripted input runs on isolated saves.")
    live["media"] = key
    if verified == total:
        live["state"] = "done"
        live.pop("next", None)
        live["evidence"] = ("All fourteen recordings use scripted keys in Unreal on isolated saves. "
                            "For every victory we checked the win counter and compared the displayed receipt "
                            "with the final offer, including any level caps. Open Playtests to jump to a win.")
    else:
        live["state"] = "doing"
        live["next"] = ("Check the last visible reward." if total - verified == 1 else
                        f"Check the visible reward in the remaining {total-verified} games.")
    for card in report["checks"]:
        if card[3] == "live":
            card[0] = f"{verified} / {total}"
            card[1] = "Rewards verified on screen"
            card[2] = (f"Every challenge passed a live input check. {won} have a live win. "
                       f"In {verified} games the final offer also matched the reward displayed back in the field.")
    report["focus"] = dict(id="live", label="Live Unreal playtest", media=key, title=title,
                           body=detail, next=live.get("next", ""))
    update = f"Win and reward verified in {title}"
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
        reward = re.search(r"Quest match displayed reward (\w+) / (.+)", output)
        marks = {label: float(seconds) for label, seconds in
                 re.findall(r"Quest film marker (\w+) (\d+\.\d+)", output)}
        if not reward or reward[1] != self.kind or not {"result", "receipt"} <= marks.keys():
            raise RuntimeError(f"Incomplete reward proof in {self.log}")
        start = int(min(views.glob("view-*.jpg")).stem.split("-")[-1]) / 1_000_000
        file, frames = viewport_movie.movie(views, "Live-" + self.kind)
        finish = round(max(0., marks["result"] - start - 3.), 2)
        claim = round(marks["receipt"] - start - .55, 2)
        if not 0 <= finish < claim < frames / 30:
            raise RuntimeError(f"Incorrect film markers {marks}")
        if self.publish:
            post(self.kind, played[2], int(played[3]), self.attempt, file, frames,
                 reward[2].strip(), finish, claim)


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
