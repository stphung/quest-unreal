# Quest in Unreal

The Act I macOS playtest pairs a 2.5D Unreal Engine presentation with the Rust rules from [Quest](https://github.com/stphung/quest). The playable build stops at the dock. Work on the departure cinematic is paused for the Act I art pass. Support for terminal play beyond Act I remains open.

## Get the project

Install Git LFS, Unreal Engine 5.9, Xcode with Metal, and Rust with Cargo. On macOS, set `UE_ROOT` if the engine is outside `/Users/Shared/Epic Games/UE_5.9`.

```sh
git lfs install
git clone https://github.com/stphung/quest-unreal.git
cd quest-unreal
git submodule update --init QuestCore
./Unreal/play.sh
```

To update an existing checkout, run `git pull --ff-only`, then `git submodule update --init QuestCore`. Use `git lfs pull` if an earlier download skipped the large files. The optional Quest wiki is unnecessary for play.

- [Play and controls](Unreal/README.md) covers launching, equipment, travel and menus.
- Open [Progress.html](Unreal/Progress.html) locally to watch recordings and see which features need work. [Playtesting](Unreal/PLAYTEST.md) explains verification and how to record a milestone.
- [Continuing a terminal save](Unreal/IMPORTING.md) explains how to copy a roster. Back up `Unreal/Saved/QuestProfiles` separately. These private files stay on the player's machine. The terminal and Unreal rosters progress independently.

## Working across the two repositories

`QuestCore` is a Git submodule pinned to the tested Quest commit. [The bridge](Unreal/Bridge/Presentation/lib.rs) reads those Rust modules directly. [Its build script](Unreal/Bridge/build.rs) also draws rules and display data from the terminal code. An upstream change only enters this build when the pin moves.

Make shared rules changes in Quest first. Push the revision there, check it out in `QuestCore`, then run the [bridge and Unreal checks](Unreal/README.md#verify-a-change). Review the change with `git diff --submodule=log`, stage `QuestCore` and commit the new pin with any matching presentation changes here. Keep Unreal code, assets and report updates in this repository.

The original Unreal work was developed on Quest's `codex/act1-meadow` branch at `2a364cbb21928eef664cc6b9b71e4ca09e351b3e`. This repository keeps the 137 commits affecting the Unreal project and its [design notes](openspec/changes/act1-meadow) with independent commit IDs. The initial Quest pin is [0096791](https://github.com/stphung/quest/commit/00967914f460da50d9c580a322d49aab9e436bb3).

## Art and film

| Work | Where to start |
| --- | --- |
| Editable Blender projects and 284 FBX exports | [Art/Sculpt](Unreal/Art/Sculpt) contains Meadow, Bestiary, StormLeviathan and Study. Commit hand edits before running a generator. |
| Imported game assets and art tools | [Content](Unreal/Content) and [Tools](Unreal/Tools). Use the [import instructions](Unreal/README.md#review-the-visuals) to reimport a specific figure. |
| Original art passes | [History](Unreal/Art/History) keeps reference screenshots, the previous Rowan export and older mesh revisions outside the playable assets. |
| Animation studies and gameplay footage | [Art/Studies](Unreal/Art/Studies) and [Progress/Clips](Unreal/Progress/Clips). The progress report links the selected takes. |
| Act I finale | [Storyboard](Unreal/Progress/Storyboard.html), [early staging](Cinematics/Quest-Ignition.html), [all six cuts](Cinematics) and [editable draft, score and resume notes](Cinematics/Departure-06). |

Git LFS stores the Blender, FBX and MP4 files alongside the code. Open the HTML pages from a checkout with the media downloaded. The draft renderer has its own history, preserved through the `departure-06-draft` tag. The report also includes a self-contained [source archive](Unreal/Progress/Sources/Quest-Departure-06.zip) for offline reviews.
