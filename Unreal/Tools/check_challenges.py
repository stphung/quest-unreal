"""Check 30 fps challenge tapes as Unreal receives them. No profiles or live game.

From the Unreal folder, produce tapes with
    QUEST_CAPTURE_FIXTURES=1 cargo test --release --offline --locked \
        --manifest-path Bridge/Cargo.toml playtests:: -- --include-ignored
Then run
    python3 Tools/check_challenges.py
An optional list, e.g. Sky Fusion Surge, limits the check to those matches.
"""
import argparse
import json
from pathlib import Path

import host  # Text is UTF-8 on Windows too.

ART = Path(__file__).resolve().parents[1] / "Saved" / "ArtReview"
GAMES = {
    "Chess": "Chess", "Go": "Go", "Gomoku": "Gomoku", "Morris": "Morris",
    "Sky": "FlappyBird", "Snake": "Snake", "Containment": "Jezzball",
    "Surge": "RunicShift", "Fusion": "ShardFusion", "Lights": "RunicLights",
    "Traps": "Minesweeper", "Vault": "VaultWarden", "Tablet": "Rune",
    "Matrix": "Sudoku",
}


TIMED = {"FlappyBird", "Snake", "Jezzball", "RunicShift"}


def check_controls():
    """Build a contact sheet source using real inputs, never synthetic actions."""
    shots = {}
    for label, recording, status in [
        ("Ready", "Screens", (True, False, False)),
        ("Paused", "TrialPauses", (False, True, False)),
        ("Alert", "TrialWake", (False, False, True)),
    ]:
        found = set()
        for frame in json.loads((ART / f"{recording}.json").read_text()).values():
            board = (frame.get("panel") or {}).get("board") or {}
            kind = board.get("kind")
            if kind not in TIMED:
                continue
            assert frame["realtime"] and not board["outcome"], (label, kind)
            assert (board["waiting"], board["forfeit"], bool(board.get("alert"))) == status, (label, kind)
            shots[f"{kind}{label}"] = frame
            found.add(kind)
        assert found == TIMED, (recording, TIMED - found)
    for name, kind in GAMES.items():
        if kind in TIMED:
            frames = json.loads((ART / f"Match{name}.json").read_text()).values()
            for frame in frames:
                board = frame["panel"]["board"]
                if not any(board.get(k) for k in ("waiting", "forfeit", "outcome", "alert")):
                    assert board["kind"] == kind and frame["realtime"]
                    shots[f"{kind}Playing"] = frame
                    break
            else:
                raise AssertionError(f"Missing live controls for {kind}")
    assert len(shots) == 4 * len(TIMED)
    path = ART / "TrialControls.json"
    path.write_text(json.dumps(shots, ensure_ascii=False, separators=(",", ":")))
    print(f"Checked launch, play, pause and alert controls for {len(TIMED)} games. Review {path.name}")


def flattened(rows):
    return [cell for row in rows for cell in row]


def check_result(tape):
    head, end = tape[0], tape[-1]
    kind = end["kind"]
    # The HUD uses the presence of the launch state to distinguish
    # a pause prompt from a turn-based concession.
    assert all(("waiting" in b) == (kind in TIMED) for b in tape), kind
    if kind in ("FlappyBird", "Snake", "Jezzball", "VaultWarden"):
        assert head["score"] < end["target"] <= end["score"]
    if kind == "FlappyBird":
        assert any(b["flap"] for b in tape)
        assert head["scroll"] != end["scroll"]
    elif kind == "Snake":
        assert len(end["body"]) == len(head["body"]) + end["score"] - head["score"]
    elif kind == "Jezzball":
        assert any(b["wall"] for b in tape)
        assert sum(flattened(head["blocked"])) < sum(flattened(end["blocked"]))
    elif kind == "VaultWarden":
        assert sorted(end["boxes"]) == sorted(end["goals"])
    elif kind == "ShardFusion":
        assert any(b["sliding"] and b["paths"] for b in tape)
        assert any(b["flash"] and b["merges"] for b in tape)
        assert max(flattened(end["grid"])) == end["highest"] >= end["target"]
    elif kind == "RunicShift":
        assert any(b["paths"] for b in tape)
        assert any(any(flattened(b["clearing"])) for b in tape)
        assert end["above"] == 0 and end["cleared"] > head["cleared"]
    elif kind == "RunicLights":
        assert not any(flattened(end["grid"]))
        assert end["lit"] == 0 and end["moves"] <= end["limit"]
    elif kind == "Rune":
        assert all(b["answer"] is None for b in tape), "tablet answer was exposed"
        assert end["guesses"][-1][1] == [2] * end["slots"]
    elif kind == "Minesweeper":
        cells = flattened(end["grid"])
        assert -3 not in cells and cells.count(-2) == end["flags"]
        assert cells.count(-1) + cells.count(-2) == end["total"]
    elif kind == "Sudoku":
        assert end["open"] == 0 and not any(flattened(end["conflicts"]))
        assert all(set(row) == set(range(1, 10)) for row in end["grid"])
        assert all(set(col) == set(range(1, 10)) for col in zip(*end["grid"]))
    elif kind == "Chess":
        assert any(b["selected"] and b["legal"] for b in tape)
        assert end["count"] > head["count"] and end["last"] and end["moves"]
        start, stop = end["last"]
        assert not end["pieces"][start[0] * 8 + start[1]]
        assert end["pieces"][stop[0] * 8 + stop[1]] != 0, "final chess move missing"
    elif kind == "Gomoku":
        assert len(end["line"]) >= 5
        assert all(end["pieces"][r * end["w"] + c] == 1 for r, c in end["line"])
    elif kind == "Morris":
        pieces = end["pieces"]
        assert end["played"] == [pieces.count(1), pieces.count(2)]
        assert end["hand"] == [0, 0]
    elif kind == "Go":
        assert end["passes"] == 2 and end["final"][0] > end["final"][1]


def check(name):
    frames = json.loads((ART / f"Match{name}.json").read_text())
    assert list(frames) == [f"{n:05}" for n in range(len(frames))]
    tape = [frame["panel"]["board"] for frame in frames.values()]
    assert all(b["kind"] == GAMES[name] for b in tape)
    assert all(b["difficulty"] == tape[0]["difficulty"] and b["reward"] for b in tape)
    assert not tape[0]["outcome"] and tape[-1]["outcome"] == "Win"
    victory = next(i for i, b in enumerate(tape) if b["outcome"] == "Win")
    assert all(b["outcome"] == "Win" for b in tape[victory:])
    check_result(tape)
    final = tape[-1]
    print(f"Match{name:<12} {len(tape):3} frames   win at {victory:05}   "
          f"{final['difficulty']:<10}  {final['reward']}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("names", nargs="*", metavar="GAME")
    parser.add_argument("--controls", action="store_true", help="also prepare the timed control screens")
    args = parser.parse_args()
    if args.controls:
        check_controls()
    for game in args.names or GAMES:
        if game not in GAMES:
            parser.error(f"unknown match {game}, choose from {', '.join(GAMES)}")
        try:
            check(game)
        except (AssertionError, KeyError, TypeError, IndexError) as problem:
            raise SystemExit(f"Invalid Match{game} tape ({problem!r})") from problem
