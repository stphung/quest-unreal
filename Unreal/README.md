# Quest in Unreal · Act I playtest

This editor playtest for Mac and Windows covers Act I. [The release guide](RELEASING.md) makes a game that opens without the editor.

Visit [GitHub Issues](https://github.com/stphung/quest-unreal/issues) for current work and decisions. Open [Act I progress](Progress.html) locally for the milestone archive. With the optional full archive, select Videos for recordings, or expand a feature for its evidence. Playtests separates recorded victories from wins played through the Unreal viewport. The report rereads published updates every 30 seconds while visible. Open movies stay put until closed. A chapter menu jumps to specific enemies, weapons and catches. Full challenge recordings include shortcuts to the last moves and reward after the payout has been checked. For an [offline copy with the videos](PLAYTEST.md#keep-the-progress-report-current), use the report export command.

[Act I before and after](Progress/Reforged.html) compares the same encounter in both builds. Drag the divider or switch versions during the replay. Inspect the [equipment fittings](Progress/Reforged.html#armory), four attacks from two angles, the zone gallery, challenge boards and frame times. The [original proposal](Progress/Remaster.html) keeps the reference research and earlier footage. The four visual milestones are ready for review.

[The Vessel’s departure](Progress/Departure.html) shows the reference film and previous animatics in the full archive. They stay outside the game. See the [film guide](../Cinematics/Departure-07) to build them.

Act I ends with a scene of its own. Once Quest confirms that every launch requirement has been met, the threads of the Loom gather over the Haven and the game asks whether to watch the departure. Choose **Later** and it waits in **Journey**, under **F**. It plays in the engine with your hero and their gear, and the simulation keeps running. Move the mouse to show pause, volume and skip. Both ways out leave the Vessel docked, and watching spends nothing.

[Continuing a terminal hero](Progress/Continuing.html) shows the current test and compares the choices for future terminal support. The proposal is open for discussion. In this build the two accounts progress independently.

## Start playing

Use Unreal Engine 5.9, Blender 5.3.1, Python 3.9 or newer and Rust with Cargo. A Mac also needs Xcode with Metal. On Windows, follow [the setup steps](BUILD.md#set-up-a-windows-pc) first. If Unreal lives outside `/Users/Shared/Epic Games/UE_5.9` or `C:\Program Files\Epic Games\UE_5.9`, set `UE_ROOT` to the folder containing `Engine`. Run all commands from the repository root. After cloning or pulling changes to the Quest pin, run `git submodule update --init QuestCore`. See the [repository guide](../README.md) for the two-project workflow.

```sh
./Unreal/play.sh
```

In PowerShell, run `Unreal\play.cmd` with the same options. You can also double-click **Play Quest.command** in Finder or **play.cmd** in File Explorer. The launcher builds the Rust library, QuestEditor and the local art. Use `./Unreal/play.sh --build` to prepare the project without starting a session. The first launch also compiles shaders. Type a hero name, click **Male** or **Female**, click **Create hero**, then click **Play**. You can change the look later with the **←** and **→** buttons on the hero list. The choice is only about looks. It never changes stats, timing or rewards.

On first launch Quest fits a 1600 × 900 window to the display and checks the computer once. **Menu > Settings > Graphics** shows the recommended preset. Choose **Low** for speed, **Medium** for a balance of speed and detail or **High** for richer lighting. **Check my system again** offers a fresh recommendation. Press **R** to use the last recommendation.

Changing a detail selects **Custom**. Try a preset and choose **Custom** again to restore your mix, even after a restart. Graphics apply to gameplay and live cinematics. **Comfort** keeps color vision, text size, contrast, sword size, motion, blur and combat numbers separate. All these settings stay on this computer.

`./Unreal/play.sh --native` and `--smooth` select full capture quality or Medium for one launch. Stills and recorded motion default to Native.

**Looking for your original hero?** Press **L**, then **Enter** on an imported roster to open **Local heroes**. **Tab** lists all accounts with their heroes and levels.

To [import terminal saves](IMPORTING.md), press **Tab** then **I** on the first name screen or roster, or run `./Unreal/play.sh --import-cli`. After a copy is created, **Enter** opens it and **Esc** stays on the current roster. Quest offers to show an existing match before creating another copy. Back up `Unreal/Saved/QuestProfiles` before clearing generated files.

**If a save fails**, a warning stays at the top of the screen and Quest tries again every five seconds until one succeeds. Keep the game open, free some disk space and check that you can write to `Unreal/Saved/QuestProfiles`. **Change hero** keeps you with your hero until the save succeeds, because the roster would drop unsaved progress. If the warning says that files changed, another session has saved this account since. Choose **Menu > Change hero**, then reopen the account with **Tab**.

To test a later part of the game without playing up to it, use [the playtest tools](PLAYTEST.md#jump-to-any-point-in-act-i).

## Controls

Combat, fishing and dungeon exploration run automatically. Press **J** or select **Journey** to see the main quest, your next step and why it matters. A turquoise clock on Journey means progress continues automatically. The clock stays visible during fishing and dungeon trips. Your hero returns on their own. A gold arrow marks a step for you, including a Loom pattern that needs more resources. Journey uses the same symbols beside the current step and a check mark when Act I is complete. When the clock changes to an arrow, a brief prompt shows the goal and step. Select it to open Journey. The chime follows your sound effects volume. Reduced motion keeps the clock and arrow still. Select a note to see why it matters. Move up from the first note to read **Journey history**, then down to return. Press **Esc** to close.

**Play with the mouse.** Aim with the tip of the sword. Its blade turns turquoise and the guard widens over a button. Each prompt on the screen is also a button. Click a row, tab or square to select it, then click the main button. Double-click a hero or an invitation to open it. The wheel moves through lists. Right-click marks a mine, turns a wall or clears a digit. On a timed board, click where you want to go. The bar along the bottom of the road opens each place that you have discovered.

**Open the menu** with **Esc** on the road or the roster, or with its button. It has settings, **Change hero** and **Quit**. The game clock keeps running behind it. [Settings and controls](SETTINGS.md) lists each option and the research behind it.

**Play with a controller.** Move with the D-pad or left stick. When switching to a controller, press once to show its prompts, then release and press again to act. If you wake it with the stick, let the stick return to center first. The first keyboard press after using a controller also switches prompts. Use Confirm on a highlighted item. Where the prompt says **Actions**, press Confirm to open the list, move the highlight and press Confirm again to choose. Back closes the list without acting. When available actions change, the list closes so a different action cannot take the place of the one you chose. On timed boards the buttons act immediately.

On the name grid, move down past the numbers to erase, change the hero’s look, import when available or submit a valid name. On the road, move along the bottom bar to open any destination, including the menu. Additional shortcuts appear where there is room.

| Where | Xbox | PlayStation | Action |
| --- | --- | --- | --- |
| Lists and menus | A / B | Cross / Circle | Confirm / back |
| Name entry | A, X, Y | Cross, Square, Triangle | Type the highlighted character, erase, submit a valid name |
| Creating a hero | LB / RB | L1 / R1 | Change the hero’s look. On the roster use left or right |
| Road, fishing or dungeon | X, View, Y | Square, touchpad button, Triangle | Character, Journey, available challenges |
| Road | Left / right, then A | Left / right, then Cross | Open a place on the bottom bar |
| Equipment and Journey | Left / right | Left / right | Turn the page |
| Journey | Up / down | Up / down | Read main quest notes and Journey history |
| The Deep and settings | LB / RB | L1 / R1 | Change tabs |
| Sudoku on an editable square | A, directions, A | Cross, directions, Cross | Select a digit or Clear. The shoulders preselect a digit |
| Running timed board | Menu or B | Options or Circle | Pause. While paused, Menu or Options opens the game menu |
| Forfeit question | B, Y | Circle, Triangle | Back always resumes. Select Forfeit and confirm, or use the top button to forfeit |
| Journey with the Vessel ready | X | Square | Play Departure |
| Departure | A or Menu, left / right, B | Cross or Options, left / right, Circle | Pause or resume, adjust film volume, skip |

These are the defaults. **Settings > Controls** lets you choose the button symbols, swap confirm and back, and adjust the stick dead zone. The name grid covers English letters in both cases, digits, space, hyphen and underscore. Use a keyboard for other alphabets. [Issue #23](https://github.com/stphung/quest-unreal/issues/23) tracks physical controller testing.

The keyboard still does everything. You can move each shortcut under **Menu > Settings > Controls**.

During a fight the small gauges above the health bars track the next strikes. The damage per second estimates and attack times come from the same calculations as the terminal display. On a killing blow the defeated creature’s bar empties. Its successor’s bar appears as the new creature enters the frame.

At the water, the hero carries a bucket onto the pier, puts it down and takes the rod. Watch for a second line when a cast lands two fish. The hero returns the rod to its rest and carries the catch back along the pier. You can read Character or Journey throughout the trip. The bucket is part of the animation. It uses no inventory space and adds no actions or costs.

| Where | Keys | Action |
| --- | --- | --- |
| Roster | ↑ ↓, Enter | Choose and play a hero |
| Roster | N, R, D | Create, rename or delete a hero |
| Roster | ← → | Switch the selected hero between male and female |
| Create a hero | ← →, Enter | Choose a male or female hero, then create them |
| Roster | Tab, Esc | View all accounts or open the menu |
| Imported roster | L, then Enter | Open Local heroes |
| Accounts | ↑ ↓, Enter | Select and open a roster |
| Accounts | I, L | Highlight Import or Local heroes |
| Repeat import | E, C | View existing progress, or create another copy with C at confirmation |
| Field | C, J | Open Character or Journey |
| Journey with a ready Vessel | F | Watch the installed Act I finale |
| During the film | Space, ← →, Esc | Pause, change the volume or end the screening early |
| Character sheet | ← → | Browse equipment, journey, battle log and The Deep when available |
| Field | A, P | View achievements or review prestige |
| Field | Tab | Inspect available challenges |
| Field | H, S, G | Open Haven, Soulforge or Stormglass after discovery |
| Field | D, U, L | Open The Deep, Ascension or the Loom when unlocked |
| The Deep | 1 to 5 | Open layers, active squads, orders, the roster or recruits. ← → also change the page, except among people |
| The Deep | ← ↑ ↓ → on the roster or the recruits | Choose a person. A click on the person does the same |
| The Deep | Enter twice on a recruit | Hire that person |
| The Deep | N | Go to what comes next: the next seal, or an order that earns or trains towards it |
| The Deep | F | Send the suggested squad, or fill the squad you are choosing. The game asks once before a squad that is too weak goes down, or before an order takes most of the marks |
| The Deep | R, on a report | Collect, and send the same people on the same order again |
| The Deep | N, on a report | Collect, and go to the seal when the company is strong enough for it |
| The Deep | V, B on the layers | See a seal break or a core wake again, or the Gateway open again. After the last seal, V ends at the fire with the story of the whole company |
| The Deep | Page Up, Page Down | Jump to another layer of the orders |
| The Deep | ? | Read about the open page. 1 to 5 turn to the guide of another page |
| Field | F2, Esc | Toggle the HUD or open the menu |
| Roster or field | W, ! | Open the wiki prompt or report an issue |

**Prestige warning.** If a Power Core raises your rank while you’re confirming prestige or choosing equipment to keep, press **Esc** to back out and check the new requirement. Quest rechecks eligibility before confirming, so a stale confirmation cannot start a new generation in The Deep.

**Quit game** asks before closing. Press **Enter** or click **Quit game** to confirm, or press **Esc** to return to the menu. If the final local save fails, Quest stays open. Resolve the warning and confirm again.

Quitting or returning to the roster forfeits pending challenges. In Challenges, use **Enter** to inspect an invitation, **↑ ↓** to choose difficulty and **Enter** to accept. Acknowledge results with **Enter**, then press it again after the countdown.

Before starting Containment Breach, use the **arrow keys** to aim and **X** to rotate the wall. In Sigil Surge, use the **arrow keys** to choose a pair. **Space** starts either round and keeps your aim. Press **Space** again to build or swap. In Sigil Surge, **R** raises a row once play begins.

In Skyward Gauntlet, Serpent’s Path, Containment Breach and Sigil Surge, **Esc** pauses play and asks whether to forfeit. Press **Space** to resume without making a move or **Esc** again to forfeit. You can also forfeit before starting. In that case **Space** dismisses the question and leaves the round waiting.

## What drives the game

[The bridge](Bridge/Presentation/lib.rs) compiles Quest’s Rust modules and [extracts rules from the terminal loop](Bridge/build.rs). Rust resolves ticks, encounters, rewards and unlocks. Unreal presents the results in 2.5D with rigged characters, seven visible equipment slots and original designs inspired by Warcraft III: Reforged.

The hero walks past a lantern to the pond, leaves the rod on its rest after the last catch and follows the light back to the road. In a dungeon, the hero walks through cleared rooms without a stop at each doorway. Victory raises the portcullis. A wounded hero turns and retreats past the entrance. A brief fade covers scene changes while Quest’s clock keeps running.

## Verify a change

`make check` runs the [core checks](../README.md#what-a-green-check-means). `make smoke` compiles the game and plays a throwaway hero offscreen. `make check-engine` runs that and every other engine check, and builds the release library and the editor that the live viewport tests use.

```sh
make check
make check-engine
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

Use `./Unreal/play.sh --screenshots` for stills, `--motion` for combat or `--journey Pond` for travel. Other journey names are `Return`, `Entrance`, `Escape`, `Trail`, `Room` and `Handoff`. These commands regenerate recordings in `Unreal/Saved/ArtReview` and render PNGs in `Unreal/Saved/Screenshots/MacEditor`, or `WindowsEditor` on a PC. Motion uses 30 frames per second.

To watch a whole fishing trip, [record a fresh journey and export the movie](PLAYTEST.md#record-a-trip). The exporter keeps a small MP4 and removes its temporary frames. Regular screenshot and motion runs keep every PNG, which can use several gigabytes per sequence.

The [art build](BUILD.md) runs the [hero](Tools/sculpt.py), [bestiary](Tools/bestiary.py), [mercenary](Tools/warband.py) and [Leviathan](Tools/storm_leviathan.py) generators in a fresh Blender process. Edit their source and run `./Unreal/play.sh --build`. Check colors and poses after reimport. The [rig and motion checks](PLAYTEST.md#review-travel-and-attacks) compare the starting pose of every imported joint to the Blender projects. The [armory guide](PLAYTEST.md#review-the-armory) covers the wearable items and their inventory illustrations.
