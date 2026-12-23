# Quest in Unreal

[![Act I checks](https://github.com/stphung/quest-unreal/actions/workflows/act-i.yml/badge.svg?branch=main)](https://github.com/stphung/quest-unreal/actions/workflows/act-i.yml)
[![Unreal Engine 5.9](https://img.shields.io/badge/Unreal%20Engine-5.9-242933?logo=unrealengine&logoColor=white)](Unreal/Quest.uproject)
[![C++](https://img.shields.io/badge/C%2B%2B-00599C?logo=cplusplus&logoColor=white)](Unreal/Source/Quest)
[![Rust](https://img.shields.io/badge/Rust-292524?logo=rust&logoColor=white)](Unreal/Bridge)
[![Blender](https://img.shields.io/badge/Blender-E87D0D?logo=blender&logoColor=white)](Unreal/Art/Sculpt)
[![macOS](https://img.shields.io/badge/macOS-171717?logo=apple&logoColor=white)](Unreal/README.md#start-playing)

A 2.5D incremental RPG built in Unreal Engine 5.9. Rowan fights automatically while you choose when to prestige, build up Haven, send expeditions into the Deep and weave the patterns that unlock the Vessel. [Quest](https://github.com/stphung/quest) supplies the original Rust rules and progression.

![Rowan faces a Flower Serpent under the castle in Sunny Fields](Unreal/Progress/Images/Standalone-Field.jpg)

| Fishing at Moonlit Bay | Exploring a dungeon |
| --- | --- |
| ![Rowan at Moonlit Bay](Unreal/Progress/Images/moon.jpg) | ![An Act I dungeon room](Unreal/Progress/Images/pit.jpg) |
| **Combat at Storm Citadel** | **Nine Men’s Morris** |
| ![Battle at Storm Citadel](Unreal/Progress/Images/duel.jpg) | ![The Millkeeper challenge in the Unreal playtest](Unreal/Progress/Images/victory-Morris-2.jpg) |

**Current milestone** · Act I is playable on macOS through the dock. The departure film is paused at Animatic 06 while the art is remastered. The Act II design and ongoing terminal support beyond Act I are open questions.

[Controls](Unreal/README.md#controls) · [Import a terminal hero](Unreal/IMPORTING.md) · [Playtest guide](Unreal/PLAYTEST.md) · [Working with agents](AGENTS.md)

## Get the project

For a Mac playtest, install Git LFS, Unreal Engine 5.9, Xcode with Metal, and Rust with Cargo. Set `UE_ROOT` if the engine is outside `/Users/Shared/Epic Games/UE_5.9`.

The first option downloads the imported Unreal assets needed to play and skips about 3 GiB of editable art and video. The screenshots and progress report remain available.

```sh
git lfs install
GIT_LFS_SKIP_SMUDGE=1 git clone https://github.com/stphung/quest-unreal.git
cd quest-unreal
git submodule update --init QuestCore
./Unreal/play.sh
```

To update this lightweight checkout, use `GIT_LFS_SKIP_SMUDGE=1 git pull --ff-only`, then `git submodule update --init QuestCore`. The optional Quest wiki is unnecessary for play.

### Download art and video as needed

Choose the relevant command in the checkout. Git LFS reuses objects that are already present.

```sh
# Editable Blender projects and current FBX exports
git lfs pull --include="Unreal/Art/Sculpt/**"

# Movies for the local progress report
git lfs pull --include="Unreal/Progress/Clips/**"

# Everything in the current revision, including the six cinematic drafts
git lfs pull
```

[GitHub counts LFS downloads against the repository owner’s allowance](https://docs.github.com/en/billing/concepts/product-billing/git-lfs). Each new version of a binary uses its full size in storage. Commit the sources and final evidence for a milestone. Keep scratch renders and generated report ZIPs local.

- [Play and controls](Unreal/README.md) covers launching, equipment, travel and menus.
- Open [Progress.html](Unreal/Progress.html) locally to watch recordings and see which features need work. [Playtesting](Unreal/PLAYTEST.md) explains verification and how to record a milestone.
- [Continuing a terminal save](Unreal/IMPORTING.md) explains how to copy a roster. Back up `Unreal/Saved/QuestProfiles` separately. These private files stay on the player's machine. The terminal and Unreal rosters progress independently.

## What a green check means

[Act I checks](https://github.com/stphung/quest-unreal/actions/workflows/act-i.yml) runs on a Mac for every branch push and pull request. It matches Blender exports to Unreal meshes and skeletons, checks the report and Git LFS pointers, runs the Rust bridge tests, and loads the built library. A disposable hero opens Achievements through Unreal’s input interface, advances through combat, saves, resumes and tests terminal roster imports.

Run the same core checks from the project root with Python 3.10 or newer, Node.js and Rust installed.

```sh
git lfs fsck --pointers
python3 -B Unreal/Tools/check_project.py
node --check Unreal/Progress/report.js
node --check Unreal/Progress/status.js
bash -n Unreal/play.sh
cargo test --locked --manifest-path Unreal/Bridge/Cargo.toml
cargo build --locked --manifest-path Unreal/Bridge/Cargo.toml
python3 -B Unreal/Tools/check_session.py
```

The hosted check skips multi-gigabyte downloads of source art and footage. Run `./Unreal/play.sh --check` and `python3 -B Unreal/Tools/check_rigs.py` on an Unreal-equipped Mac to exercise the actual editor and imported rigs. Run `python3 -B Unreal/Tools/progress.py check --media` with FFmpeg installed to verify playback metadata. Full progression runs and longer randomized matches have [separate commands](Unreal/PLAYTEST.md).

## Working across the two repositories

`QuestCore` is a Git submodule pinned to the tested Quest commit. [The bridge](Unreal/Bridge/Presentation/lib.rs) reads those Rust modules directly. [Its build script](Unreal/Bridge/build.rs) also draws rules and display data from the terminal code. An upstream change only enters this build when the pin moves.

Make shared rules changes in Quest first. Push the revision there, check it out in `QuestCore`, then run the [bridge and Unreal checks](Unreal/README.md#verify-a-change). Review the change with `git diff --submodule=log`, stage `QuestCore` and commit the new pin with any matching presentation changes here. Keep Unreal code, assets and report updates in this repository.

The original Unreal work was developed on Quest's `codex/act1-meadow` branch at `2a364cbb21928eef664cc6b9b71e4ca09e351b3e`. This repository keeps the 137 commits affecting the Unreal project and its [design notes](openspec/changes/act1-meadow) with independent commit IDs. The initial Quest pin is [0096791](https://github.com/stphung/quest/commit/00967914f460da50d9c580a322d49aab9e436bb3).

## Art and film

![Animatic 06 showing the Vessel leaving the cradle](Unreal/Progress/Images/Quest-Departure-06-7.jpg)

*The Vessel clears the cradle in Animatic 06. This shot is from the cinematic study. The in-game launch is still in preproduction.*

| Work | Where to start |
| --- | --- |
| Act I visual direction | Open the [remaster plan](Unreal/Progress/Remaster.html) locally for Rowan’s model inspection, paired attack frames and proposed milestones. |
| Editable Blender projects and 284 FBX exports | [Art/Sculpt](Unreal/Art/Sculpt) contains Meadow, Bestiary, StormLeviathan and Study. Commit hand edits before running a generator. |
| Imported game assets and art tools | [Content](Unreal/Content) and [Tools](Unreal/Tools). Use the [import instructions](Unreal/README.md#review-the-visuals) to reimport a specific figure. |
| Original art passes | [History](Unreal/Art/History) keeps reference screenshots, the previous Rowan export and older mesh revisions outside the playable assets. |
| Animation studies and gameplay footage | [Art/Studies](Unreal/Art/Studies) and [Progress/Clips](Unreal/Progress/Clips). The progress report links the selected takes. |
| Act I finale | [Storyboard](Unreal/Progress/Storyboard.html), [early staging](Cinematics/Quest-Ignition.html), [all six cuts](Cinematics) and [editable draft, score and resume notes](Cinematics/Departure-06). |

Git LFS stores the Blender, FBX and MP4 files alongside the code. Open the HTML pages from a checkout with the media downloaded. The draft renderer has its own history, preserved through the `departure-06-draft` tag. The report also includes a self-contained [source archive](Unreal/Progress/Sources/Quest-Departure-06.zip) for offline reviews.
