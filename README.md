# Quest in Unreal

[![Act I checks](https://github.com/stphung/quest-unreal/actions/workflows/act-i.yml/badge.svg?branch=main)](https://github.com/stphung/quest-unreal/actions/workflows/act-i.yml)
[![Unreal Engine 5.9](https://img.shields.io/badge/Unreal%20Engine-5.9-242933?logo=unrealengine&logoColor=white)](Unreal/Quest.uproject)
[![C++](https://img.shields.io/badge/C%2B%2B-00599C?logo=cplusplus&logoColor=white)](Unreal/Source/Quest)
[![Rust](https://img.shields.io/badge/Rust-292524?logo=rust&logoColor=white)](Unreal/Bridge)
[![Blender](https://img.shields.io/badge/Blender-E87D0D?logo=blender&logoColor=white)](Unreal/Tools/build_figures.py)
[![macOS](https://img.shields.io/badge/macOS-171717?logo=apple&logoColor=white)](Unreal/README.md#start-playing)

A 2.5D incremental RPG built in Unreal Engine 5.9. Your hero, a man or a woman, fights automatically while you choose when to prestige, build up Haven, send expeditions into the Deep and weave the patterns that unlock the Vessel. [Quest](https://github.com/stphung/quest) supplies the original Rust rules and progression.

| Sunny Fields | Fishing | Dungeon |
| --- | --- | --- |
| ![An early battle](https://raw.githubusercontent.com/stphung/quest-unreal/6183a83cbe5f25bd6319a76516f551cd69cb5987/Unreal/Progress/Images/Baseline-Scene1_1.jpg) | ![Fishing at the pond](https://raw.githubusercontent.com/stphung/quest-unreal/6183a83cbe5f25bd6319a76516f551cd69cb5987/Unreal/Progress/Images/Baseline-Fishing.jpg) | ![Exploring a dungeon](https://raw.githubusercontent.com/stphung/quest-unreal/6183a83cbe5f25bd6319a76516f551cd69cb5987/Unreal/Progress/Images/Baseline-Dungeon.jpg) |

*These are pre-remaster captures from the [earlier release](https://github.com/stphung/quest-unreal/tree/6183a83cbe5f25bd6319a76516f551cd69cb5987). For the current art, [render a repeatable scene](Unreal/PLAYTEST.md#recreate-the-remaster-review) or open the full local review.*

**Current milestone** · Act I is playable on macOS through the dock. The [Act I remaster](https://github.com/stphung/quest-unreal/issues/2) is ready for art review. The [departure film](Cinematics/Departure-07) plays in Unreal from Journey when Quest confirms launch readiness. The Act II design and ongoing terminal support beyond Act I are open questions.

[GitHub Issues](https://github.com/stphung/quest-unreal/issues) is the source of truth for current work. Browse [In progress](https://github.com/stphung/quest-unreal/issues?q=is%3Aissue%20is%3Aopen%20label%3A%22In%20progress%22), [Not started](https://github.com/stphung/quest-unreal/issues?q=is%3Aissue%20is%3Aopen%20label%3A%22Not%20started%22) or [Set aside](https://github.com/stphung/quest-unreal/issues?q=is%3Aissue%20is%3Aopen%20label%3A%22Set%20aside%22). The local report collects screenshots, videos and playtest results.

[Controls](Unreal/README.md#controls) · [Import a terminal hero](Unreal/IMPORTING.md) · [Playtest guide](Unreal/PLAYTEST.md) · [Working with agents](AGENTS.md)

## Get the project

Use a Mac with Unreal Engine 5.9, Xcode and Metal, Rust through [rustup](https://rustup.rs), Python 3.9 or newer, and Blender 5.3.1. The Python that comes with Xcode is enough, and rustup installs the compiler version pinned in [rust-toolchain.toml](rust-toolchain.toml). The first run compiles the game, runs Blender in the background and imports the results into Unreal. Allow time for shader compilation. Open the project through the launcher so that the assets exist before the game starts.

```sh
git clone --depth 1 https://github.com/stphung/quest-unreal.git
cd quest-unreal
git submodule update --init --depth 1 QuestCore
./Unreal/play.sh --build
./Unreal/play.sh
```

`--build` stops before opening the game. You can skip that line to build and launch together. For custom installations, set `UE_ROOT` to the folder containing `Engine` and `BLENDER` to the Blender executable. The defaults are `/Users/Shared/Epic Games/UE_5.9` and `/Applications/Blender.app/Contents/MacOS/Blender`.

Keep the checkout shallow to skip the old binary history. The current source tree needs no Git LFS downloads. For updates run `git pull --ff-only`, then `git submodule update --init --depth 1 QuestCore`. The optional wiki is unnecessary. When moving from the older binary checkout, **keep a separate copy of any hand edits, films, stills and profiles before switching**. A new clone in a different folder keeps existing files safe.

### What the build creates

| Input kept in Git | Created locally |
| --- | --- |
| QuestCore pin, Rust bridge, lockfile and Unreal C++ | Mac library and QuestEditor module |
| [Blender model generators](Unreal/Tools/build_figures.py) | Three editable Blender scenes and 285 FBX files, then 285 Unreal meshes with skeletons |
| [Armor and weapon geometry](Unreal/Source/Quest/Traveler.cpp) and [portrait renderer](Unreal/Tools/equipment_atlas.py) | Inventory illustrations for 33 items |
| Paint generators, material scripts and shaders | Terrain, sunlight and armory maps plus six Unreal materials |
| [Film renderer, staging and effects](Cinematics/Departure-07) with the [original recordings](Cinematics/Departure-06/source) | On request, a 1920 × 960 game movie and optional 3840 × 1920 master |
| Font and license, replay inputs and storyboard | Optional captures and review exports |

See [the build guide](Unreal/BUILD.md) for cache locations, repairs and adding hand-authored art. Older reports and videos remain separate from the build. A source checkout opens the review notes and test results. The full archive adds playback.

- [Play and controls](Unreal/README.md) covers launching, equipment, travel and menus.
- Open [Progress.html](Unreal/Progress.html) locally to review recordings and test results for each milestone. [Playtesting](Unreal/PLAYTEST.md) explains verification and how to record a milestone.
- [Making a release](Unreal/RELEASING.md) covers the packaged Mac and Windows games and the Steam scripts.
- [Continuing a terminal save](Unreal/IMPORTING.md) explains how to copy a roster. Back up `Unreal/Saved/QuestProfiles` separately. These private files stay on the player's machine. The terminal and Unreal rosters progress independently.

## What a green check means

One command holds the list of checks. You, the git hooks and GitHub all run it, so a pass means the same thing everywhere. Run `make setup` once per clone. It loads the pinned Quest rules, turns on the hooks and lists any missing tool with its fix.

```sh
make check
```

On Windows, use Git for Windows, Python 3.9 or newer, Node.js, rustup and Visual Studio with the C++ Clang tools. The file safety tests need permission to create symbolic links. The checker finds Git Bash and Visual Studio's Clang automatically. Set `CXX` to select a different C++ compiler. From PowerShell you can run the same checks without Make.

```powershell
py -3 -B Unreal/Tools/verify.py setup
py -3 -B Unreal/Tools/verify.py --strict core
```

If an older Windows checkout reports a contract or golden file mismatch, check `git ls-files --eol Unreal/Bridge/frame.contract Unreal/Bridge/upstream.lock "Unreal/Bridge/*.golden" .githooks`. Files marked `i/lf w/crlf` should be saved with LF line endings. Preserve any local edits and rerun the checks before considering changes to the expected values.

| Command | Runs | What it proves |
| --- | --- | --- |
| `make check-fast` | Before every commit, in seconds | Scripts parse. Equipment, models, film inputs and the report agree with Quest. Every frame field that C++ reads is one that Rust sends. The Quest code that the bridge compiles or copies is the code that was reviewed. The cloaks move like cloth and stay off the hero. The launcher, cache recovery and the checker itself work. |
| `make check` | Before every push and on GitHub | All of the above, plus Rust formatting, clippy, the bridge tests, the debug library, proof that [the playtest tools](Unreal/PLAYTEST.md#jump-to-any-point-in-act-i) cannot ship and an isolated session that plays, saves, resumes and imports a terminal roster. |
| `make check-engine` | On a Mac with Unreal, editor closed | The C++ compiles, the release library passes the same session, the Act I playtest still builds, the editor plays a disposable hero offscreen, and Unreal draws a real frame of every shape and state the bridge tests render, without a presentation error. |

`python3 -B Unreal/Tools/verify.py --list` describes each check. Add `--only NAME` to repeat one, `--json` for a machine-readable result or `--strict` to fail when a check is skipped. A skipped check is reported as not verified, never as a pass. Full output is under `Unreal/Saved/Checks`. Every check runs with a temporary home folder, so none can open a personal save.

[Act I checks](https://github.com/stphung/quest-unreal/actions/workflows/act-i.yml) runs `make check` in strict mode on Linux for every pull request and every push to main. The checks don’t need a Mac, and GitHub often has none free. The pre-push hook runs the same list on your Mac. To repeat it on one of GitHub’s, add `-f architecture=arm64` or `intel` when you start the workflow by hand. To check a branch that has no pull request, start the workflow by hand with `gh workflow run act-i.yml --ref BRANCH`. GitHub has no Unreal, so **a green check does not mean the C++ compiles**. `make check-engine` records what passed for the exact files it tested. When a push changes the C++, configuration, bridge or Quest pin, the pre-push hook requires that record for the compile and warns if the rest is missing. `python3 -B Unreal/Tools/verify.py receipt HEAD` shows what is covered. The hook tests the files on disk, so commit your work and push from a checkout of the same commit.

**A green check does not make a release either.** [Make one](#make-a-release-build) when you need it.

Blender, the film render and longer playtests stay local. Run `python3 -B Unreal/Tools/check_rigs.py` on an Unreal-equipped Mac to check the imported rigs. Run `python3 -B Unreal/Tools/progress.py check --media` with FFmpeg installed to verify playback metadata. Full progression runs and longer randomized matches have [separate commands](Unreal/PLAYTEST.md).

## Make a release build

A release build is a game that opens without Unreal or `play.sh`. Close the editor, commit your work and run this on the platform you are building for:

```sh
python3 -B Unreal/Tools/release.py build                     # Quest Playtest
python3 -B Unreal/Tools/release.py build --edition release   # Quest
```

The finished game is in a new folder under `Unreal/Saved/Releases`. The command checks it and says whether it passed. To test the rules, saves and players' library on Mac and Windows without packaging, run `gh workflow run release.yml`. Nothing makes a release on its own.

The Mac game works on the Mac that built it. **The packaged Windows game has never been built**, and nothing has been through Steam. [Steam integration](https://github.com/stphung/quest-unreal/issues/22) must prove both platforms again. [The release guide](Unreal/RELEASING.md) covers Windows setup, signing and the Steam upload.

## Working across the two repositories

`QuestCore` is a Git submodule pinned to the tested Quest commit. [The bridge](Unreal/Bridge/Presentation/lib.rs) reads those Rust modules directly. [Its build script](Unreal/Bridge/build.rs) also draws rules and display data from the terminal code. An upstream change only enters this build when the pin moves.

To see how far the pin is behind, run `python3 -B Unreal/Tools/upstream.py trial`. It builds and tests this game with Quest's latest main in a temporary copy, then lists what the new revision changes, what it breaks and what needs a person to agree. Nothing runs it on a schedule.

Make shared rules changes in Quest first and push the revision there. Then follow [the seam guide](Unreal/Bridge/AGENTS.md#move-the-questcore-pin), which starts with a trial in a temporary copy and shows what the new revision changes in balance and saves. Commit the new pin with any matching presentation changes here. Keep Unreal code, original inputs and review notes in this repository.

The original Unreal work was developed on Quest's `codex/act1-meadow` branch at `2a364cbb21928eef664cc6b9b71e4ca09e351b3e`. This repository keeps the 137 commits affecting the Unreal project and its [design notes](openspec/changes/act1-meadow) with independent commit IDs. The initial Quest pin is [0096791](https://github.com/stphung/quest/commit/00967914f460da50d9c580a322d49aab9e436bb3).

## Art and film

![Animatic 06 showing the Vessel leaving the cradle](https://raw.githubusercontent.com/stphung/quest-unreal/6183a83cbe5f25bd6319a76516f551cd69cb5987/Unreal/Progress/Images/Quest-Departure-06-7.jpg)

*The original ignition study in Animatic 06. The finished film uses the remastered Rowan, armor, scenery and Forge.*

### Watch the Act I finale

Install FFmpeg with libx264 and AAC alongside the Mac build tools. From the repository root, close the editor and run the following commands.

```sh
bash Cinematics/Departure-07/render.sh
./Unreal/play.sh --departure
```

The first command creates the movie locally. The second plays all 1 minute 42 seconds in Unreal without opening a character. During a normal game, press **J** for Journey and **F** to watch once Quest marks the Vessel ready. **Esc** or the end of the film returns to Journey. The simulation continues, the Vessel stays docked and no launch cost is charged. The film is a separate local build so that regular launches stay fast.

See the [cinematic guide](Cinematics/Departure-07) for the 4K master, the [visual comparison](Unreal/Progress/Departure.html) in the full report and [issue #3](https://github.com/stphung/quest-unreal/issues/3) for review decisions.

- [Art review](https://github.com/stphung/quest-unreal/issues/2) covers Rowan, gear, enemies, zones and challenge boards. The [replay inputs](Unreal/Review/Remaster) let you reproduce the staged stills and footage.
- [Model and equipment workflow](Unreal/BUILD.md) describes how the scripts generate the current artwork. [Earlier studies](Unreal/Art/History/README.md) document the previous passes.
- [Storyboard](Unreal/Progress/Storyboard.html) and [Animatic 06](Cinematics/Departure-06) contain the staging, renderer, score and resume notes. The [draft tag](https://github.com/stphung/quest-unreal/tree/departure-06-draft) preserves the historical sources. [Issue #3](https://github.com/stphung/quest-unreal/issues/3) tracks the cinematic.
