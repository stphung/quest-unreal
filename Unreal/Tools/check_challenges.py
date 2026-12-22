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

ART = Path(__file__).resolve().parents[1] / "Saved" / "ArtReview"
GAMES = {
    "Chess": "Chess", "Go": "Go", "Gomoku": "Gomoku", "Morris": "Morris",
    "Sky": "FlappyBird", "Snake": "Snake", "Containment": "Jezzball",
    "Surge": "RunicShift", "Fusion": "ShardFusion", "Lights": "RunicLights",
    "Traps": "Minesweeper", "Vault": "VaultWarden", "Tablet": "Rune",
    "Matrix": "Sudoku",
}


def flattened(rows):
    return [cell for row in rows for cell in row]


def check_result(tape):
    head, end = tape[0], tape[-1]
    kind = end["kind"]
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
    for game in parser.parse_args().names or GAMES:
        if game not in GAMES:
            parser.error(f"unknown match {game}, choose from {', '.join(GAMES)}")
        try:
            check(game)
        except (AssertionError, KeyError, TypeError, IndexError) as problem:
            raise SystemExit(f"Invalid Match{game} tape ({problem!r})") from problem
