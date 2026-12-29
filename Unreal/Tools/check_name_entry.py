"""Run the viewport event checks and read back the hero name in an isolated game."""
from pathlib import Path
from uuid import uuid4

from playtest import Game


def main():
    game = Game("NameEntry-" + uuid4().hex)
    try:
        game.start(False, ["-ExecCmds=Automation RunTests Quest.Input.NameEntry"])
        log = Path(game.running()["folder"]) / "game.log"
        with log.open(errors="replace") as stream:
            for _ in range(120):
                game.send(["wait 0.5"])
                result = next((line for line in stream if "Test Completed" in line
                               and "Quest.Input.NameEntry" in line), "")
                if result:
                    break
        game.shot("NameEntry")
        name = game.frame()["panel"]["lobby"]["name"]
        print("Name after simulated keys:", repr(name))
        assert "Result={Success}" in result, f"Check viewport automation in {log}"
        assert name == "Åné", name
        for expected in ("Ån", "Å", "", ""):
            game.send(["key BackSpace"])
            assert game.frame()["panel"]["lobby"]["name"] == expected
        game.send(["key A", "key B", "key Enter", "key R", "key C"])
        lobby = game.frame()["panel"]["lobby"]
        assert lobby["page"] == "rename" and lobby["name"] == "c", lobby
        game.send(["key Escape"])
        lobby = game.frame()["panel"]["lobby"]
        assert lobby["page"] == "heroes" and lobby["heroes"][0]["name"] == "ab", lobby
        print("Name entry, erase through empty and rename cancellation passed")
    finally:
        game.stop()


if __name__ == "__main__":
    main()
