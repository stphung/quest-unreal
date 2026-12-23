# Quest in Unreal · Act I playtest

This macOS editor playtest focuses on Act I. Act II, Time Vault and packaging are outside its scope.

Open [Act I progress](Progress.html) in a browser to see what is playable, what is in progress and what has been set aside. Select Videos for recordings, or expand a feature for its evidence. Playtests separates recorded victories from wins played through the Unreal viewport. The report rereads published updates every 30 seconds while visible. Open movies stay put until closed. A chapter menu jumps to specific enemies, weapons and catches. Full challenge recordings include shortcuts to the last moves and reward after the payout has been checked. For an [offline copy with the videos](PLAYTEST.md#keep-the-progress-report-current), use the report export command.

[Act I remaster plan](Progress/Remaster.html) compares Rowan’s current Blender model, two recorded strikes and three Unreal scenes. It includes the reference research, movement diagrams and proposed review milestones. Production is paused for direction review.

[The Vessel’s departure](Progress/Departure.html) collects the Act I storyboard, scored animatics and remaining production stages. The playable game still stops at the dock.

[Continuing a terminal hero](Progress/Continuing.html) shows the current test and compares the choices for future terminal support. The proposal is open for discussion. In this build the two accounts progress independently.

## Start playing

Use Unreal Engine 5.9, Xcode with Metal and Rust with Cargo. If Unreal lives outside `/Users/Shared/Epic Games/UE_5.9`, set `UE_ROOT` to the folder containing `Engine`. Run all commands from the repository root. After cloning or pulling changes to the Quest pin, run `git submodule update --init QuestCore`. See the [repository guide](../README.md) for the two-project workflow.

```sh
./Unreal/play.sh
```

You can also double-click **Play Quest.command** in Finder. The launcher builds the Rust library and QuestEditor. The first run also compiles shaders. Type a hero name, press **Enter** to create the hero and **Enter** again to play.

Local play renders the 3D scene at 83% resolution, uses Unreal’s temporal upsampling and keeps the HUD at full resolution. Lumen remains on. Use `./Unreal/play.sh --native` for full-resolution rendering with denser indirect lighting samples. Both modes take the same inputs and use the same Quest clock. Stills and recorded motion default to native quality. Put `--smooth` first to review the local play settings instead.

**Looking for your original hero?** Press **L**, then **Enter** on an imported roster to open **Local heroes**. **Tab** lists all accounts with their heroes and levels.

To [import terminal saves](IMPORTING.md), press **Tab** then **I** on the first name screen or roster, or run `./Unreal/play.sh --import-cli`. After a copy is created, **Enter** opens it and **Esc** stays on the current roster. Quest offers to show an existing match before creating another copy. Back up `Unreal/Saved/QuestProfiles` before clearing generated files.

## Controls

Combat, fishing and dungeon exploration run automatically. Press **J** to check the requirements for your next destination.

During a fight the small gauges above the health bars track the next strikes. The damage per second estimates and attack times come from the same calculations as the terminal display. On a killing blow the defeated creature’s bar empties. Its successor’s bar appears as the new creature enters the frame.

At the water, the hero carries a bucket onto the pier, puts it down and takes the rod. Watch for a second line when a cast lands two fish. The hero returns the rod to its rest and carries the catch back along the pier. You can read Character or Journey throughout the trip. The bucket is part of the animation. It uses no inventory space and adds no actions or costs.

| Where | Keys | Action |
| --- | --- | --- |
| Roster | ↑ ↓, Enter | Choose and play a hero |
| Roster | N, R, D | Create, rename or delete a hero |
| Roster | Tab, Esc | View all accounts or quit |
| Imported roster | L, then Enter | Open Local heroes |
| Accounts | ↑ ↓, Enter | Select and open a roster |
| Accounts | I, L | Highlight Import or Local heroes |
| Repeat import | E, C | View existing progress, or create another copy with C at confirmation |
| Field | C, J | Open Character or Journey |
| Character sheet | ← → | Browse equipment, journey, battle log and The Deep when available |
| Field | A, P | View achievements or review prestige |
| Field | Tab | Inspect available challenges |
| Field | H, S, G | Open Haven, Soulforge or Stormglass after discovery |
| Field | D, U, L | Open The Deep, Ascension or the Loom when unlocked |
| Field | F2, Esc | Toggle the HUD or return to the roster |
| Roster or field | W, ! | Open the wiki prompt or report an issue |

**Prestige warning.** If a Power Core raises your rank while you’re confirming prestige or choosing equipment to keep, press **Esc** to back out and check the new requirement. Confirming while ineligible can record an extra generation in The Deep without granting a rank. This behavior comes from the original game.

Confirming a return to the roster forfeits pending challenges. In Challenges, use **Enter** to inspect an invitation, **↑ ↓** to choose difficulty and **Enter** to accept. Acknowledge results with **Enter**, then press it again after the countdown.

During Skyward Gauntlet, Serpent’s Path, Containment Breach or Sigil Surge, press **Esc** once to pause. **Space** resumes without making a move. A second **Esc** forfeits the match. These controls become available after you start the round.

## What drives the game

[The bridge](Bridge/Presentation/lib.rs) compiles Quest’s Rust modules and [extracts rules from the terminal loop](Bridge/build.rs). Rust resolves ticks, encounters, rewards and unlocks. Unreal presents the results in 2.5D with rigged characters, seven visible equipment slots and original art inspired by classic Warcraft III.

The hero walks past a lantern to the pond, leaves the rod on its rest after the last catch and follows the light back to the road. In a dungeon, the hero walks through cleared rooms without a stop at each doorway. Victory raises the portcullis. A wounded hero turns and retreats past the entrance. A brief fade covers scene changes while Quest’s clock keeps running.

## Verify a change

Run these checks in order with Python 3. The session test loads the debug library. The live viewport tests need the release library and editor built by `play.sh --check`.

```sh
cargo build --locked --manifest-path Unreal/Bridge/Cargo.toml
cargo test --locked --manifest-path Unreal/Bridge/Cargo.toml
python3 Unreal/Tools/check_session.py
./Unreal/play.sh --check
python3 Unreal/Tools/live_check.py New Cadence
python3 Unreal/Tools/check_rigs.py
```

These checks cover saves, imports, live input, timing and enemy rigs. For [longer playtests](PLAYTEST.md), [Ascent](Tools/ascent.py) uses an isolated build and clock. [Replay](Tools/replay_ascent.py) loads checkpoint copies with the normal clock.

To record and check a win in each of the 14 challenges, use this longer test. It skips the panel test that requires Ascent checkpoints.

```sh
QUEST_CAPTURE_FIXTURES=1 cargo test --release --locked \
  --manifest-path Unreal/Bridge/Cargo.toml playtests:: -- --include-ignored --skip late_panels
python3 Unreal/Tools/check_challenges.py
```

## Review the visuals

Use `./Unreal/play.sh --screenshots` for stills, `--motion` for combat or `--journey Pond` for travel. Other journey names are `Return`, `Entrance`, `Escape`, `Trail`, `Room` and `Handoff`. These commands regenerate recordings in `Unreal/Saved/ArtReview` and render PNGs in `Unreal/Saved/Screenshots/MacEditor`. Motion uses 30 frames per second.

To watch a whole fishing trip, [record a fresh journey and export the movie](PLAYTEST.md#record-a-trip). The exporter keeps a small MP4 and removes its temporary frames. Regular screenshot and motion runs keep every PNG, which can use several gigabytes per sequence.

The imported assets are included. For model changes, back up hand edits in `Unreal/Art/Sculpt` before running the [hero](Tools/sculpt.py), [bestiary](Tools/bestiary.py) or [Leviathan](Tools/storm_leviathan.py) scripts in a fresh Blender background session. Set `QUEST_FIGURE` to a comma-separated list of mesh names to limit replacements by [Unreal’s importer](Tools/import_sculpts.py). Check colors and poses after reimport.
