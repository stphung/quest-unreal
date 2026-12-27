# Quest in Unreal

Quest in Unreal brings [Quest](https://github.com/stphung/quest), a terminal-based incremental RPG, to a 2.5D world. Your hero fights automatically. You choose their gear, decide when to prestige, and send expeditions into the Deep. Along the way, you'll build up Haven and weave the patterns that unlock the Vessel.

**Act I is playable from source on macOS and Windows.** It ends with the Vessel docked. You can also [build and watch the optional finale](Cinematics/Departure-07).

For development on Ubuntu, see [terminal setup and experimental editor checks](Unreal/BUILD.md#set-up-ubuntu). To set up Quest and Quest Unreal together, use the [bootstrap skill](.agents/skills/quest-bootstrap/SKILL.md) with `$quest-bootstrap` in Codex or `/quest-bootstrap` in Claude Code.

| Sunny Fields | Fishing | Dungeon |
| --- | --- | --- |
| ![An early battle](https://raw.githubusercontent.com/stphung/quest-unreal/6183a83cbe5f25bd6319a76516f551cd69cb5987/Unreal/Progress/Images/Baseline-Scene1_1.jpg) | ![Fishing at the pond](https://raw.githubusercontent.com/stphung/quest-unreal/6183a83cbe5f25bd6319a76516f551cd69cb5987/Unreal/Progress/Images/Baseline-Fishing.jpg) | ![Exploring a dungeon](https://raw.githubusercontent.com/stphung/quest-unreal/6183a83cbe5f25bd6319a76516f551cd69cb5987/Unreal/Progress/Images/Baseline-Dungeon.jpg) |

*Screenshots from before the art remaster.*

## Get the project

You'll need Unreal Engine 5.9, Blender 5.3.1, Python 3.9 or newer, and Rust via [rustup](https://rustup.rs). On macOS, install Xcode with Metal. On Windows, follow the [PC setup guide](Unreal/BUILD.md#set-up-a-windows-pc).

```sh
git clone --depth 1 https://github.com/stphung/quest-unreal.git
cd quest-unreal
```

**macOS**

```sh
git submodule update --init --depth 1 QuestCore
./Unreal/play.sh
```

**Windows (PowerShell)**

```powershell
python -B Unreal/Tools/verify.py setup
Unreal\play.cmd
```

The first launch builds the game, generates the artwork, and compiles shaders. This can take a while. See the [build guide](Unreal/BUILD.md) for troubleshooting.

Create a hero and select **Play**. If you already play Quest in the terminal, you can [import a copy of your roster](Unreal/IMPORTING.md). The two copies progress independently.

[Player guide](Unreal/README.md) · [Controls](Unreal/README.md#controls) · [Report a bug](https://github.com/stphung/quest-unreal/issues)

## What a green check means

[GitHub Actions](https://github.com/stphung/quest-unreal/actions/workflows/act-i.yml) tests the Rust bridge, saves, and project scripts. To compile the Unreal C++ code and test the game in the editor, close the editor and run `python3 -B Unreal/Tools/verify.py engine`.

[Playtesting](Unreal/PLAYTEST.md) · [Release builds](Unreal/RELEASING.md) · [Updating QuestCore](Unreal/Bridge/AGENTS.md#move-the-questcore-pin)
