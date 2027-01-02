# Act I playtesting

Run these commands from the separate Unreal checkout. See [the player guide](README.md) for the controls and [importing terminal saves](IMPORTING.md) for migration. Back up `Unreal/Saved/QuestProfiles` before clearing Unreal’s generated files. Tests use disposable folders. No test needs a personal save.

On a Windows PC, run them in Git Bash or [adapt them for PowerShell](BUILD.md#set-up-a-windows-pc). Screenshots go to `WindowsEditor` there instead of `MacEditor`.

## Checks by task

Exercise the affected path in normal play. Preserve [local milestone evidence](#keep-the-progress-report-current) and distinguish simulations from live captures. Keep the game clock running through transitions.

- **UI and controls.** Follow the [player guide](README.md). Give every action a `Board::Touch` or `Board::Pick` target and register lists in `Unreal/Bridge/src/pointer.rs`. Check long text at maximum size, focus, accessible text, keyboard, controller and one command per action. Keep [settings](SETTINGS.md) local.
- **Visual migrations.** Capture before editing. Preserve original painterly art, readability and gameplay. Compare private clips at gameplay scale with matched state, camera, lighting, preset and timing. Check transitions and close-ups. Fix regressions, get approval for intentional changes and document rollback. Compare equivalent measurements before claiming savings.
- **Scenes.** Verify ray-traced Lumen with actual scene lights in each scene. Reuse [shared materials](MATERIALS.md). Preserve [cinematic holds](CINEMATICS.md), the player’s hero, event order, skips and replay.
- **Particles.** Use Niagara for every effect, including existing ones. Keep timing and deterministic cues in Quest, simulate particles in Niagara and rebuild assets from source.
- **Models and motion.** Run `python3 -B Unreal/Tools/check_rigs.py`. It compares the compiled helmet and breastplate pivots with the imported Head and Chest joints before gameplay can rescale the rig. After re-export and reimport, verify Blender rigs, rest pose, scale, weights and attachments. Let the animation graph drive the final pose using native playback, retargeting, blending and foot placement where applicable. Share one action across Aspen and Rowan. Check balance, weight transfer, foot plants, grip, impacts, gear clearance and recovery on both. Use legacy poses for diagnosis. Natural motion can differ. See the [walking guide](WALKING.md).
- **The end of Act I.** It plays in the engine with the player’s hero. Use Rust readiness, and never charge or change saves for playback. [Verify it](#verify-the-end-of-act-i) after a change. Preserve Departure 06 and its score inputs, and 07’s standalone film, as references outside the game. Update both of the film’s shader backends together and run `python3 -B Cinematics/Departure-07/verify.py --source`.
- **Playtest tools.** Register content in `Unreal/Bridge/src/debug/rows.rs`. Drive Quest functions through [playtest.py](#jump-to-any-point-in-act-i). Keep Rust’s `playtest` feature and editor guard. Never weaken `playtest-guard`.

## Jump to any point in Act I

```sh
./Unreal/play.sh --debug
```

This opens the game with the playtest tools. Press **`** (the key above Tab), click **Playtest** at the top of the screen, or choose **Menu > Playtest tools**. The game keeps running beside the page. Type to search every section, and use **Undo** to take back any change along with everything played since.

| Section | What it does |
| --- | --- |
| Jump | Start in any of the 50 zones, or just before a story moment such as the first prestige, the Haven, the Storm Leviathan, a region of The Deep, the final boss or the Vessel. The hero gets the level, prestige, gear and progress that a player would have there. |
| Hero | Set the level, prestige, ascension and more. Turn on **Can't die** or **Kill with one hit**. |
| Gear | Wear any item in any rarity, item level and Soulforge level. |
| World | Travel with the same hero, call a boss, win or lose the fight, enter a dungeon of any size, start fishing. |
| Time | Play at up to 100 times the speed, pause, skip ahead, skip to the next discovery, or come back after hours away. |
| Challenges | Play any of the 14 at any difficulty, or win or lose the one in progress. |
| Haven & Forge, Deep & Loom | Set and finish everything in those buildings. |
| Popups | Show any popup without the event behind it. |
| Saves | Undo a change, or keep a moment and return to it later. |

A skip plays every moment with Quest's own rules, so what you see is what a player would get. Only the changes you ask for are made up. Use an ordinary playthrough to judge balance.

Heroes made here live in `Unreal/Saved/Playtests/Debug`, apart from your own. `QUEST_PLAYTEST=Name ./Unreal/play.sh --debug` keeps a separate set.

**Players never get these tools.** They are compiled only for `--debug`, into a library that nothing else loads. An ordinary `./Unreal/play.sh` cannot open them either. `make check` proves that a release containing them would be refused.

### Drive the game from a terminal

[playtest.py](Tools/playtest.py) starts the same game without a window, runs any of those actions by name and takes pictures. It suits an agent or a script. Its heroes live in `Unreal/Saved/Playtests/Robot`.

```sh
python3 -B Unreal/Tools/playtest.py start
python3 -B Unreal/Tools/playtest.py actions boss
python3 -B Unreal/Tools/playtest.py shot citadel jump.citadel "wait 4"
python3 -B Unreal/Tools/playtest.py state
python3 -B Unreal/Tools/playtest.py stop
```

`--help` lists every order, including clicks, keys and controller buttons. `tune r.Name 1` sets one of Unreal’s console variables, and `pace LABEL` writes the frame rate to the game’s log. `look 40 150` stands beside the hero’s head to judge a face or hair, and `look away` goes back. Use `look left 90 80` or `look right 20 110` to orbit a hand. `survey` lists the [finish on every face](MATERIALS.md#find-surfaces-that-are-still-plain-paint). Stop the game before `make check-engine`.

### Listen to gameplay

The approved [Act I gameplay mix](https://github.com/stphung/quest-unreal/milestone/24) uses 17 themes, six ambience loops and 28 effects. Keep original recordings, WAVs, comparisons and captures private. On a listening or build machine point `QUEST_AUDIO_WAVES` at the approved stereo 48 kHz PCM16 WAVs. The importer also recognizes the original local listening folder under `~/Music/Quest-M24-Playable/Waves`.

```sh
export QUEST_AUDIO_WAVES="/path/to/Waves"
./Unreal/play.sh --build
python3 -B Unreal/Tools/check_audio.py
```

[The importer](Tools/gameplay_audio.py) checks the [approved hashes](Tools/gameplay_waves.json), imports in an isolated project and runs Unreal Data Validation. It installs only the 51 approved Sound Waves under `Content/ActOneAudio`. It keeps the receipt and replaced sets under `Saved/Audio`. A checkout without a bank or source folder still runs for development. Packaging requires the approved bank on that computer. Never put source files under Content.

For the editor comparison only, close the editor and run `python3 -B Unreal/Tools/gameplay_audio.py "/path/to/Waves"` with the complete 54-file review set. That set stays in `Content/QuestAudio`, outside cooking. The editor prefers the production set except for the lighter blade comparison.

Use a fresh `QUEST_PLAYTEST` name with `./Unreal/play.sh --debug`. Compare the heavier blade with `-QuestLightBlade` at the same volume. Use `-NoQuestAudio` to hear the original game and `-QuestAudioTrace` to log cue requests, bed starts, gains and scene handoffs. Repeated hits may share one voice. Listen for contact, rapid reversals, lure and reward clarity, and the quiet interval between phrases. Zone 29 leaves the cavern audible without music. Main, Music and Effects should respond during play. The welcome on first arrival still uses Effects. Story scenes retain their own mix and Films setting.

`check_audio.py` starts a disposable account with Unreal's offline mixer, plays through the opening and a fight, changes levels in the menu, travels and skips a scene. Inspect the WAVs under `Saved/BouncedWavFiles`. For a separate take, run `playtest.py --audio start`, then `playtest.py do "mix start" "wait 8" "mix stop Roster01"` and `playtest.py stop`. Use a new recording name each time. These recordings cover only the game's master submix. Check speakers, controller use, focus changes and external movie playback separately.

### Replay controller input

The viewport feeds each gamepad event to the local player's Enhanced Input context. The actions use the same targets as the prompts. In Settings, check that one tap moves one row, a hold repeats after 0.36 seconds and then every 0.10 seconds, and releasing or changing tabs stops it. A slow frame should advance at most once. On Audio, one Left press at full volume should land at 95.

Use `input 0 Xbox Gamepad_DPad_Down press Gamepad_LeftY -1` to send both directions in one tick and `input 0 Xbox Gamepad_DPad_Down release Gamepad_LeftY 0` to release them. Expect one move. The `refocus` order exercises the viewport's focus callbacks without switching windows. Check real focus changes and hardware separately.

Run `python3 -B Unreal/Tools/check_controller.py` with the editor closed. It starts the offscreen game at 1280 × 800 with a unique account, creates a hero with the controller, and replays pad events. The playtest tools set up encounters and late unlocks. It uses Smooth with the foreground cap of 60 fps so an unfocused window does not throttle pad events. Holds and repeats still use the game clock. Only the late-game menu walk pauses the playtest clock to keep random encounters from replacing the selected page. The test checks moves on all 14 boards, including a frozen position during pause and a separate press to forfeit. It walks the unlocked bar, the roster, settings, Sudoku digits and the Deep tabs with the D-pad and Confirm. Check that the highlighted row stays visible when scrolling past the tenth action, that the roster updates when selecting New, and that Back cancels even with Forfeit highlighted. It also sends synthetic device descriptors, stick values, button repeats and disconnects. This is part of `make check-engine`.

For physical coverage, repeat the [controller guide](README.md#controls) separately with Xbox and PlayStation hardware on Mac and Windows. Start with a fresh `QUEST_PLAYTEST` name and `./Unreal/play.sh --debug`. Check automatic symbols before and after switching pads, hold a direction during a disconnect, reconnect with a face button down, then return to neutral. Confirm the board stays paused until you resume. Check the name grid, the smallest prompts and the active focus at 1280 × 800 against [Valve’s compatibility checklist](https://partner.steamgames.com/doc/steamhardware/compat?l=english). Record the driver and any manual overrides. On a ready Vessel with the movie installed, play, pause, adjust the volume, skip and replay to the end.

The replay uses the board names in the frame. On each turn-based board a held Back opens the forfeit question once. Moving to Forfeit and pressing Back must leave the board unchanged. On each timed board Menu freezes the board, Back resumes even with Forfeit selected, and a later forfeit needs a separate choice.

| Board | Move checked | Additional check |
| --- | --- | --- |
| Chess | Select and move a piece | Selection matches cursor |
| Go | Place a stone | Choose through Actions |
| Gomoku | Move up and place | Move count advances |
| Morris | Move right and place | One piece placed |
| Minesweeper | Flag, unflag, reveal | First reveal starts play |
| Sudoku | Place and clear all nine digits | Wrap both edges, hold D-pad and stick, change devices |
| Rune | Enter a rune | Clear the selected slot |
| RunicLights | Toggle a light | Exactly one move |
| VaultWarden | Walk, or push a crate if every walk is blocked | One press moves the hero one cell and only the pushed crate changes position |
| ShardFusion | Slide into a gap | Grid changes |
| Snake | Turn up | Cancel Quit over the paused board, disconnect and reconnect |
| Jezzball | Turn the wall | No wall placed |
| RunicShift | Move right | Cursor advances one column |
| FlappyBird | Flap | Play advances, Back cannot dismiss the result early |

## Verify the end of Act I

These checks use the editor on a Mac or a Windows PC, and disposable [Ascent checkpoints](#play-to-the-end-of-act-i) from before and after meeting the launch requirements. The test finds eligible and locked checkpoints by asking the current Rust bridge to open disposable copies. Never use a personal save.

```sh
python3 -B Unreal/Tools/live_check.py DepartureLocked Departure DepartureMouse
python3 -B Unreal/Tools/live_check.py Departure --film
```

`DepartureLocked` checks that the original rules gate the shortcut. `Departure` opens the scene from Journey, skips it, watches all of it, returns and compares the checkpoint with the saved game. The Vessel is still docked and no prestige is spent. `DepartureMouse` pauses, resumes and skips the scene, and changes its volume. Look at the pictures of the Loom, the Forge, the helm and the signal in `Unreal/Saved/Screenshots/MacEditor`.

`playtest.py` shows the way into it, with the question. Make a hero ready with its targets, then send `film ActOneEnds`. [Making a cinematic](CINEMATICS.md) has the rest.

`--film` preserves a short silent viewport proof under `Unreal/Progress/Clips` and removes its temporary images. The scene plays in full while the proof omits its middle.

The reference film has its own checks. `python3 -B Cinematics/Departure-07/verify.py --source` covers dialogue and timing. After a render, the same command without `--source` decodes its 2,448 frames and both audio channels.

## Keep the progress report current

[Act I progress](Progress.html) opens from disk without a server. It reads `Progress/status.js` when focused and every 30 seconds while visible. A change waits for an open player to close. The source checkout includes the notes and test results. Open the complete local archive for the recordings. The game build never downloads footage or recreates historical playthroughs.

Track work, status and next steps in [GitHub Issues](https://github.com/stphung/quest-unreal/issues). The report preserves the evidence from each milestone. Add a dated entry when there is a result to review, keep earlier captures available and distinguish a storyboard, animatic, recorded replay and live playtest. Link the matching GitHub issue with `--issue NUMBER` when recording a milestone. The report works offline. Its issue links open GitHub when clicked.

The [production renderer](../Cinematics/Departure-07) uses the remastered game hero and the [preserved 06 score and reference film](../Cinematics/Departure-06). To recreate the two portable source ZIPs locally, run `python3 -B Unreal/Tools/progress.py sources --departure`. This optional step needs the historical tag. In a shallow checkout fetch it first with `git fetch --depth 1 origin tag departure-06-draft`. The report export also accepts previously preserved ZIPs. Keep 06 as the comparison cut.

For the [reference film of the departure](Progress/Departure.html), run `python3 Unreal/Tools/launch_report.py --help` to add a numbered cut with its score, stills and chapter markers. Record later cuts against the same `departure` item and keep decisions in [issue #3](https://github.com/stphung/quest-unreal/issues/3). After changing report code, reload the page once so the new controls take effect.

Run `python3 Unreal/Tools/progress.py check --media` to verify the report and local recordings. Omit `--media` on a checkout without recordings. After a verified milestone use `python3 Unreal/Tools/progress.py note --help` for the item IDs and update fields. Descriptions, recordings, measurements and individual challenge results are in the same status file. Record the coverage and any limitations. Only mark a live win after a viewport playtest collects the reward.

To keep a portable offline copy with the videos, run `python3 Unreal/Tools/progress.py export` after the last capture. It checks the linked films and saves a dated `Quest-Act-I-Report-*.zip` beside the original report. Extract the archive and open `Quest Act I/Progress.html`. The archive contains the report, its referenced recordings and the chapter gallery when present. It excludes profiles, logs, the Unreal editor and the playable game. It is a snapshot. Use the original report to see later updates.

## What each test proves

| Layer | Evidence |
| --- | --- |
| Original game | Quest’s tests and progression simulator check the Rust rules. They cannot catch missing Unreal controls. |
| Bridge | The library compiles the Rust modules, including the input handlers. Tests step the game, press keys, claim rewards, save and load accounts. |
| Generator portability | `make check-fast` [scans tracked nested Python generators](Tools/test_host.py) for platform dependencies and fixed Cycles backends. [Device tests](Tools/test_build_art.py) simulate driver support and CPU fallback. Check the [Deep build log](BUILD.md#choose-art-workers) to see which device a real bake used. |
| Full progression | A fresh character plays to the Vessel launch requirements on an isolated test clock. The policy uses the normal actions. Only the clock is accelerated. |
| Import | A second process uses the normal bridge to copy and open those checkpoints, compare the source files, and check unlocked and locked actions. |
| Viewport | Unreal drives its actual keyboard queue. These tests catch lost or repeated presses, rendering errors, timing drift and broken panel transitions. |
| Mouse | Unreal clicks the buttons it draws. Every recorded screen is also checked for targets that are too small, covered or off the screen. |
| Assets | Unreal validates every generated asset against [Quest’s rules](BUILD.md#asset-validation). It cannot judge light, motion or fit in the running game. |
| Animation | Recorded ticks drive controlled shots. Separate wardrobe fittings test specific meshes and grips. Their loadouts are visual test cases. |
| Cloaks | The same cloth code runs without Unreal through standing, walking, turning, strikes, pauses and jumps. The smoke test measures the cape on the real hero. Neither can say whether it looks right. |

The equipment room in Haven and the Vault Warden challenge are part of Act I. Packaging is excluded.

### Measure test time

Run `make check-fast` to time the pre-commit checks and `make check` to include the bridge. Run each alone on a quiet machine. Compare the total time at the bottom across several runs with the same build cache state. Record the first build separately. The Python and Rust suites start early and overlap other checks, so adding the individual times overcounts the work.

Use `python3 -B Unreal/Tools/verify.py --strict --only tools --only tests` to isolate both suites. Their logs in `Unreal/Saved/Checks` include the case counts and skips. When both run, each starts with half the available logical CPUs, rounded down to at least one. Python uses at most 16 workers. On a Mac with at least 12 logical CPUs, 24 GiB of memory and 12 GiB available, `make check` can run four other checks alongside those two suites. Elsewhere it can run two alongside them. Set `RUST_TEST_THREADS` to change the Rust share. Running `--only tests` alone keeps Rust’s default. The boss test runs twelve independent heroes per chapter in parallel. Each hero rolls gear until it finds a suitable fight or reaches the attempt limit, so elapsed time varies even with a warm build.

[run_tests.py](Tools/run_tests.py) spreads the Python tests over several processes and lists the ten slowest. Parallel runs start the largest modules first. A class that shares a fixture still runs in ordered groups. A missing result or a dead worker fails the run. On a Mac with at least 12 logical CPUs, `make check-fast` leaves three CPUs for the other checks and uses up to 16 Python workers. To look for tests that disturb each other, compare it with `python3 -B Unreal/Tools/run_tests.py --jobs 1`. Run a single test with `python3 -B -m unittest` from `Unreal/Tools`. Write stand-in programs with [stand_in.py](Tools/stand_in.py), because macOS inspects every new executable before it starts.

On a Mac, the small C++ studies let Clang reuse compiled objects in the `Clang` folder under `QUEST_COMPILER_CACHE`. Clang scans the source and headers on each build. Every study still links a new program and runs it. Use `QUEST_CLANG_CACHE=0 make check-fast` for a comparison. Selecting a compiler with `CXX` bypasses this cache. If the installed Clang cannot use the cache, the checker retries the ordinary compile.

Cargo optimizes the pinned rules in the bridge test profile. The first test build takes longer. Repeated runs and replay preparation reuse that build with debug assertions and overflow checks enabled.

The Rust tests save thousands of times, and each save waits for the drive as it does for a player. Their temporary home is a folder in memory on a Mac or Linux, so the same calls return at once. The check says so and uses the drive if the computer has too little memory or cannot make the folder. On Linux, setting `TMPDIR` also keeps them on the drive. The replay runs the same suite to learn its frames. On a Mac it keeps those saves in memory the same way. The suite plays random heroes, so the number of frames it learns changes a little from run to run.

Close the editor before timing `make check-engine`. The four checks that open only Blender can run together, beside one Rust build or replay preparation, up to the [Blender worker limit](BUILD.md#choose-art-workers). On Macs with at least 12 logical CPUs, 24 GiB of memory and 12 GiB available, the independent Aspen and Rowan fittings can also finish during compilation, smoke or asset and editor validation. Each retains its own log, timeout and result. To measure just the Blender checks, run `python3 -B Unreal/Tools/verify.py --strict --only surface --only rowan-surface --only deep-normals --only fabrics`. For a serial comparison, set `QUEST_BLENDER_JOBS=1` for that command.

In `make check-engine`, `replay-frames` runs the bridge tests and writes the ordered shots to a private temporary file for that run. When the Mac has room for five workers, the checker starts the editor and release builds first. Frame preparation can then run with smoke and the two validators, alongside both fitting studies. It uses four Rust test threads unless you set `RUST_TEST_THREADS`. The `replay` check waits for the new file, release library and editor. The two stages share the original 1,200-second setup budget. Use `--only replay` to run both stages and their prerequisites.

To try two replay processes, use `QUEST_REPLAY_WORKERS=2 python3 -B Unreal/Tools/verify.py --strict --only replay` or set the same variable for `make check-engine`. One process is the default. Two require at least eight logical CPUs and 12 GiB available. They still share the GPU and can increase memory pressure. Keep one worker for frame timing and visual comparisons.

The two workers split the ordered take by measured drawing cost. A board gets two units, a regular frame three and Deep nine. The weights only choose where to split. Each worker uses its own Unreal user directory, settings, log, port and screenshots. The second worker repeats earlier Deep screens to restore card heights and list positions. It can start at the last switch between the unobstructed Active and Deploy pages, which resets both. It also repeats the screen before the split to exercise that transition. Both copies must report identical ordered controls. Inspect `Saved/Playtests/Preview-Contract-1.log` and `Preview-Contract-2.log` for the raw runs. The normal replay log and screenshots have one entry per original capture. The combined log contains two clocks, so use the time reported by the checker.

After smoke, Linux runs asset validation and the editor tests one at a time. Their isolated homes install separate Zen servers, and a simultaneous launch can shut down the other validator’s cache. On Mac and Windows they can run together with at least eight logical CPUs and 11 GiB of available memory. Both use NullRHI and keep separate logs and results. Validation reads the asset registry with `-NoAssetRegistryCacheWrite` so only the editor tests can replace the shared cache. Time the pair with `python3 -B Unreal/Tools/verify.py --strict --only assets --only fabric-pattern`. Set `QUEST_HEADLESS_GAMES=1` for a serial comparison. Running `--only fabric-pattern` by itself still needs just the editor build.

Arm fittings and departures run without a picture. On Linux they run one game at a time so the next game cannot execute the Zen utility while the first installs it in their temporary home. Each game needs 5 GiB available and about four processors. Set `QUEST_HEADLESS_GAMES=1` to run one at a time. Each run records fresh departures. The frame on which a new opponent finishes streaming can vary even with the same input.

On a Mac, the checker uses `--batch` for the numeric rehearsals. Unreal opens a fresh level between takes, creating a new HUD and playback clock. The four strokes still use the original time step and renderer. The normal departure group starts with MeadowDeath so its opponent streams into a fresh process. BossEnrage keeps its own two-week clock in a separate game. The two arm fittings share a process only when limited to one game.

The combined log sits beside the first take’s log with the suffix `.batch.log`. The checker requires each start and finish in order, checks the entire log for errors and runs the original measurements on the individual logs. To compare separate launches, run `check_arms.py`, `check_hero_motion.py` or `check_travel.py --departures` directly without `--batch`.

On Macs with room for five setup workers, two headless checks can share time with both validators. Each uses one game at a time, its own Unreal directory and read-only access to the registry. Setting `QUEST_HEADLESS_GAMES` keeps both checks separate from validation.

- `departures` records its own five routes and can start as soon as both validators are running. With both Blender fittings and frame preparation still active, this requires room for six workers. It checks for at least 12 GiB available and respects the Blender worker limit.
- `arms` can take a Blender fitting's place once frame preparation finishes and at least 9 GiB are still available. If either check already has a place alongside a viewport, it keeps that place.

On Macs with at least 12 logical CPUs, 24 GiB of memory and 12 GiB available, the checker can run two viewport games at a time. The isolated games have private settings, logs and temporary files. Mac test games skip the editor’s Python initialization, including in single-process replay and numeric rehearsals. Smoke and editor validation keep the normal startup. The real waits, crashes, restarts and saves still run. A failed check blocks only its dependents.

- With all seven viewport checks selected and room for five setup workers, the checker chooses two queues based on available memory. With one replay process, `window` can start early when only the two validators and `arms` are still running and at least 10 GiB are available. It checks once a second while those three jobs finish and Blender returns memory. Otherwise the checker needs 15 GiB after validation to start both games together. One queue runs `replay`, `quit` and `scenes`. The other runs `window`, `roster`, `controller` and `hero-motion`.
- With two replay processes or less memory, both queues wait for replay to finish. If at least 12 GiB are then available, one queue runs `scenes`, `roster` and `controller`. The other runs `window`, `hero-motion` and `quit`.
- For smaller selections or tighter budgets, the checker can pair `controller` with `hero-motion`, `scenes` with `window`, and `roster` with `quit`. Both members of a pair must be selected. On these Macs, `departures` can follow `controller` and `arms` can follow `quit`. Each runs one headless game at a time while sharing with a viewport. Setting `QUEST_HEADLESS_GAMES` keeps these headless checks separate from viewport tests.

A game taking a vacated place needs at least 9 GiB still available. The checker retries the memory reading once a second while its partner is still running. Use `QUEST_ENGINE_WORKERS=1 make check-engine` to run the viewport checks separately and finish Blender before launching Unreal. Use `QUEST_ENGINE_WORKERS=2 make check-engine` to request the pairs and two replay workers on hosts with at least eight logical CPUs and 12 GiB available. An explicit `QUEST_REPLAY_WORKERS` overrides the replay count. For timing or visual comparisons, run the relevant check alone with one renderer.

On a Mac the two queues can share the local derived data cache across game restarts. After smoke, the checker asks Unreal’s [ZenLaunch](https://dev.epicgames.com/documentation/unreal-engine/buildgraph-script-tasks-reference-for-unreal-engine#zenlaunch) to keep the service running for the life of the checker. It requires confirmation of its own process ID and the default local address. Each game checks readiness again before connecting. If any check fails or the cache path is customized, the game uses Unreal’s normal cache startup. See `Saved/Checks/ZenLaunch.log` or set `QUEST_SHARE_ZEN=0` for comparison.

On a Mac, a playtest started by the checker wakes when Unreal writes to its command folder. The driver still requires the answer for that batch before its deadline. It falls back to polling if the file system cannot send notifications. Holds and timeouts still use the real clock.

The hero rehearsals count ticks and read only the log. They draw at the launcher’s preset with Unreal’s fixed time step (`-UseFixedTimeStep -FPS=30`), so the animation graph gets exactly a thirtieth of a second on every tick and no frame waits for the clock. Keep that pair when adding a rehearsal. A frame cap such as `t.MaxFPS 30` plays it in real time, and the default renderer drew no faster than that on the Mac where we measured it. To compare, keep `Saved/ArtReview/MotionCut.log` from both runs and ignore the time and frame number at the start of each line.

In a single run, smoke uses the editor and release library that just built. Once smoke passes, the viewport tests reuse that editor and its prepared assets. They still build the separate playtest library. Standalone launches prepare their own builds. To check memory use while opening and closing each set in Sequencer, run `python3 -B Unreal/Tools/verify.py --strict --only fabric-pattern`. Local editor tests use `Automation Now` to start discovery without waiting for remote workers. The preview test checks that each set disappears before collecting its temporary meshes. Silent NullRHI previews skip mixing an unused audio buffer. The `scenes` check still makes the sound in the game and checks for complete stereo sample pairs for every scene, including the first block of a streamed score.

## Build and smoke test

Use Python 3.9 or newer. Cargo needs a populated cache before an offline run.

```sh
cargo build --locked --manifest-path Unreal/Bridge/Cargo.toml
python3 Unreal/Tools/check_session.py
./Unreal/play.sh --check
python3 Unreal/Tools/live_check.py New Cadence
python3 -B Unreal/Tools/check_quit.py
python3 -B Unreal/Tools/check_window.py
python3 -B Unreal/Tools/check_roster.py
```

The first command builds the debug library used by the Python session checks. The launcher builds the release library and the editor. The viewport tests run the release library in an offscreen game window.

`make smoke` uses Smooth at 1600 × 900. Before each capture the input script waits up to 120 seconds for the visible mesh materials to render without fallback and for Unreal to save the image. Check `Saved/Checks/play.log` for parent materials, feature level, request tick, screenshot trace and measured coverage. Inspect Rowan and the field in `Live-Field.png` and the Combat selection and medal in `Live-Panel.png`. A failure leaves the current run under `Saved/Screenshots/<platform>Editor/smoke-*`. Only a successful run replaces the usual pair. Opponents and poses vary, so the region checks cover the fixed starting outfit, camera and HUD. They do not validate every asset.

On a cold editor launch, `M_Verge` can render with green checkerboard placeholders while its textures compile. The game primes `T_Grain` and `T_Fieldwork` before showing the road. `Quest.Assets.Streaming` checks both at startup. Smoke measures the alternating pattern on the hill left of Rowan separately from grass color. When changing startup, compare the first visible field with the later smoke capture on both a fresh private cache and a warm launch. Never clear a shared cache for this check.

For a single editor test, run `python3 -B Unreal/Tools/verify.py --editor-test Quest.Environment.Fabrics` or substitute `Quest.Environment.Woodland`. Each retry builds the editor and leaves the full-suite receipt alone. Run `python3 -B Unreal/Tools/verify.py --strict --only fabric-pattern` for all registered editor tests. `Quest.Input.NameEntry` needs the client viewport and runs separately through `check_name_entry.py`. Compare one start and one success per exact path in `Saved/Checks/fabric-pattern.log` with that invocation’s `Saved/Checks/Automation-*/index.json`. Linux queues Automation SoftQuit for normal teardown. Check the controller exit code, process status and presentation errors even after success.

The Quit check uses the editor playtest tools and a disposable hero. Two boss awards arrive over the menu and its confirmation. The check cancels, simulates another writer, retries the save, reopens the same hero and quits by keyboard. Inspect the `Quit-*.png` screenshots for the selected row and the challenge and save warnings.

On Windows, run the DX12 display checks separately with a disposable hero. Use the nearest whole refresh rate from Windows Advanced display for `--expect-hz` (120 below). Keep the game in front through the restart.

```sh
python3 -B Unreal/Tools/check_display.py
python3 -B Unreal/Tools/check_display.py --window --expect-hz 120
python3 -B Unreal/Tools/check_display.py --load
```

The first run checks the 60 fps fallback without a display. The second checks the active output. Both exercise caps, VSync, Detailed, dynamic scaling where available, and interrupted and declined recommendations. Inspect `Saved/Screenshots/Display`. The load run needs a 2560 × 1440 window and dynamic resolution. Compare the fixed Ultra image with a 120 fps target and the restored image. Check the actual scale range before reporting a reduction.

Frame intervals include limiter waits. World scale is Unreal’s estimate. Only changing, positive input-to-flip values count. On NVIDIA, add `--reflex` to `--load` to enable the engine’s Reflex markers and verbose logging for that test process. The smoothed value runs from simulation start through GPU completion. Neither reading measures physical input through panel response.

For a live handoff, choose **Match display** and a background limit of 30. Move the same window between different refresh rates. Check the reported rate and effective cap after each move. Start a field measurement, move the window again, then repeat by switching apps. Each interruption should discard the sample and keep Custom. Confirm the background limit lifts when you return.

For #488, use a Windows DX12 desktop that fits a 1440 × 810 window. With a [local XeSS build](BUILD.md#optional-intel-xess-on-windows) and no other game or editor running, keep Quest in front. Each case creates a disposable hero. The installed case briefly minimizes the game and previews a smaller window. Both return to the original window.

```sh
python3 -B Unreal/Tools/check_xess.py --case installed
python3 -B Unreal/Tools/check_xess.py --case disabled
python3 -B Unreal/Tools/check_xess.py --case missing
```

For an offscreen DX12 run, add `--offscreen`. It requires an unknown refresh rate and tests the menu’s interruption event. Only the windowed check verifies that minimizing the game actually loses focus and that restoring it regains focus.

In **Settings → Graphics**, choosing **XeSS** under Anti-aliasing replaces World resolution with XeSS quality. Try both arrows and compare performance modes with Native AA. The manual scale and dynamic target should return when you choose TSR. Check the text, outlines, contact shadows and foliage in the saved shots and during movement. In the private `Saved/Playtests/XeSS-*` folders, compare the live GPU profile with SDK submission counts, input limits for this output and exact render rectangles. The missing case also runs on a stock build.

### Intel frame generation on Windows

For #526 use the [optional Windows build with `--frames`](BUILD.md#optional-intel-xess-on-windows). Use a high-refresh SDR desktop that already runs at 120 Hz or faster. Keep settings and profiles isolated. Run each case separately. The live test briefly minimizes the window and needs it in front at the beginning.

```sh
python3 -B Unreal/Tools/check_xefg.py --case native
python3 -B Unreal/Tools/check_xefg.py --case no-latency
python3 -B Unreal/Tools/check_xefg.py --case no-proxy
python3 -B Unreal/Tools/check_xefg.py --case reflex
python3 -B Unreal/Tools/check_xefg.py --case low-cap
python3 -B Unreal/Tools/check_xefg.py --case saved
python3 -B Unreal/Tools/check_xefg.py --case override
python3 -B Unreal/Tools/check_xefg.py --case benchmark
python3 -B Unreal/Tools/check_xefg.py --case live
```

The default choice is Off. A game launched with `-QuestXeFG` checks DX12, the SDK’s device and driver results, the game window’s actual swap chain, the supported interpolation count and Xe Low Latency. Only the 2× pair is used. Check **Settings → Graphics → Frame generation**. Keep Dynamic target off, use a frame cap of at least 120 or Match display, and verify that menus, a timed board and Haven revert to ordinary frames. Use the separate `background` case only when Quest starts and stays behind another window.

The detailed counter uses the same sample interval for the base, extra and total frames submitted. Compare the SDK totals with the independent DXGI count in `Saved/Playtests/XeFG-*`. Missing or duplicate observations cannot count as extra frames. The benchmark uses Unreal’s fixed clock and assumed focus. It can verify submission but cannot establish normal pacing, focus, scanout or physical latency. In a live window inspect the cursor, moving combat numbers, text edges and cuts. The game’s screenshots only show rendered frames. Use independent display capture to inspect interpolated output.

For #525, keep Windows and driver settings as you found them. On a Windows SDR desktop run the following checks one at a time after building. Each uses a disposable hero with 115% SDR brightness, 150 nit paper white, a 600 nit peak and a stale request for HDR.

```sh
python3 -B Unreal/Tools/check_hdr.py --case sdr
python3 -B Unreal/Tools/check_hdr.py --case nohdr --case offscreen
```

The first two use a real 1440 × 810 window. The last has no presentation surface. Check `Saved/Playtests/Output-*/Shots/SDR.png` and both game logs per run. The window trials test recovery in SDR. They do not exercise an HDR preview.

To verify HDR, use a physical display with HDR already active and a second SDR display. Keep the game in front. For a private drive from a Python prompt in `Unreal/Tools`, use a fresh name and keep its logs.

```python
from playtest import Game
game = Game("HDRPanel01")
game.home.mkdir(parents=True)
game.start(True, ["-dx12", "-LogCmds=LogD3D12RHI Verbose"], game.home / "Display.ini")
```

1. Open Display. Check SDR brightness. Start an HDR trial, cancel it, then let another trial expire. Repeat with a focus change. Confirm brightness and the SDR controls return each time.
2. Keep HDR for this session. Check the active display, scene, window, buffer format and increasing present count with `game.send(["output Before", "wait 1", "output After"])`. In the game log look for `Quest output`, `Quest swap` and D3D12’s color space selection. The linear and PQ flags report support. They cannot tell which space the driver selected or how the panel looks.
3. Inspect peak, paper white, dark detail, text and each color-vision filter in Sunny Fields and the Small Dungeon. Match the active peak override and scene paper white to the chosen values. Keep HDR evidence in scRGB EXR using `game.send([f"shot {game.home / 'Peak.exr'}"])`. Inspect the physical image as well.
4. With authorization, move the window between outputs and disconnect the HDR screen during both preview and accepted play. Check for safe return to SDR and the original brightness. Use `game.stop()` to quit. Reopen with the same `game.start` line after a trial and after accepting. Both launches must start in SDR with the chosen calibration retained.

For #524, compare the same paused view in Sunny Fields, the Small Dungeon and a fishing spot. Quest picks the spot each run. Compare shots from the same run. Run each case on Windows after building. Close other games and editors first. The DX12 case needs hardware ray tracing and virtual shadows. Use a 1440 × 810 window that fits the desktop and keep Quest in front. The test briefly minimizes the game and checks that Unreal really lost focus. Omit `--window` to run offscreen and exercise the menu’s focus-loss command.

```sh
python3 -B Unreal/Tools/check_paths.py --case dx12 --window
python3 -B Unreal/Tools/check_paths.py --case software --case maps
```

Each run keeps a unique private `Saved/Playtests/Paths-*` folder. Compare the Before, High, Ultra and Restored shots. Check the shadows near the hero and the trees, the lit floor between the torches, and reflections on the water and pier. Frame times come from consecutive game frames before each screenshot and GPU profile.

- The software case uses `-noraytracing`. The maps case disables virtual shadow support in the test process. Both use the normal Graphics controls.
- Open the `.gpu.json` captures from Epic’s runtime profiler to see the passes. Check opaque reflections separately from water, translucent and capture passes. Compare the support flags and active renderer with the menu and the saved Custom mix.
- The `.pool` files cover Unreal’s pooled render targets. Targets unused for more than two frames can remain cached. Check the repeated Ultra and restored views for new live allocations. The pool accounts for only part of GPU memory.

For MetalFX frame generation, run `python3 -B Unreal/Tools/check_frame_generation.py` separately on a supported Mac with an unlocked 60 Hz or faster display that fits both 1280 × 720 and 1440 × 810 windows. Keep Quest in front through the restart. The check uses a disposable hero and private settings. It exercises a letterboxed view, the 120 fps limit, borderless fullscreen, fixed world scales, VSync restoration, incompatibilities and restart. The offscreen test checks that generation is unavailable without display delivery.

- Add `--require-hdr` to require active HDR, a successful screenshot and continued generation. The test also tries HDR whenever the display offers it. Inspect `Graphics.png`, `Combat.png`, `Fullscreen.png` and, with HDR, `FullscreenHDR.png` in `Unreal/Saved/Screenshots/MetalFX`. Unreal 5.9 cannot read back the Apple HDR format directly. Quest converts the viewport to linear float before saving. PNG previews have limited highlight range. Check peak brightness on the actual display.
- On a physical high-refresh screen add `--high-refresh` to require a reported rate above 60 Hz and more than 30 confirmed extra images per second in a small window. Follow [#608](https://github.com/stphung/quest-unreal/issues/608) for monitor handoff and pacing. A 120 fps setting alone does not establish high-refresh delivery.
- Stills show real frames. Watch motion on screen for trails, duplicated text or a second cursor. Switch away and back, open a timed board and try a camera cut. Only the focused field should report generation.

The window check starts the game eight times with settings files of its own. On Mac it starts one more game to check the ray tracing hold after shadow fallback and restart. For each available MetalFX mode it starts two more games to check fallback without the plugin, recovery after restoring it and a held camera shot. Launches that first need a display snapshot request it as soon as the playtest driver has a live frame, including the usual 0.3-second settling time. The check steps through 60, 120, Match display and Unlimited in both directions and compares the menu with the saved limit. It changes the window and then keeps it, cancels, waits for the timeout, ends the process, quits and presses F11. After each it compares the drawn window, Unreal’s settings and the menu. It also checks offscreen SDR fallback, previews Ultra over an older Custom mix, exercises cancellation, confirmation and simulated focus loss, and checks the resolution and reflection method. It runs offscreen, so try full screen on a real display as well after changing [QuestUserSettings.cpp](Source/Quest/QuestUserSettings.cpp), and with a second display if you have one.

The roster check creates two disposable heroes and pauses the playtest clock after a normal encounter. It reads the visible scene, hero mesh, enemy visibility and title from Unreal. A clear road must also release both enemy rigs’ meshes, animation instances and material overrides. The scene probe reports `retained` if a hidden rig still holds any of these. Inspect the `Roster-*.png` screenshots for an empty meadow behind the preview, the same hero before, during and after Wiki and Report, and the correct Small or Legendary Dungeon title after switching in both directions. It dismisses each link with Escape.

The same check samples Aspen through a breath in the roster and again when she has lowered her guard on the road. It projects the neck and head onto the forward direction of her hips, so turning toward the camera does not change the reading. Inspect her profile as she settles and as she starts walking. A strike or a reach can still bring her shoulders forward. `python3 -B Unreal/Tools/check_scenes.py` holds the kneeling reach through two breaths to check that her hand stays on the hilt.

For independent compatibility checks, generate saves with the terminal game's own executable. After building with the launcher, pass `--release` to `check_session.py` and `replay_ascent.py` to test the exact Rust library used for normal play. Both default to the debug library.

```sh
cargo build --manifest-path QuestCore/Cargo.toml --bin mkstate
python3 Unreal/Tools/check_session.py --mkstate QuestCore/target/debug/mkstate
```

This test generates a full roster in a temporary folder, opens a copy of each hero, plays, saves, and reimports a single hero in another account. It checks all seven equipment names, identity, rank, XP, level and location, then verifies that every original file kept its contents and modification time. Use the actual executable path if Cargo builds into a custom target directory.

## Play to the end of Act I

```sh
python3 -u Unreal/Tools/ascent.py --until LaunchReady
```

The program prints its run folder under `Unreal/Saved/Ascent`. It builds a separate test copy, redirects time reads in that copy and plays a fresh account through the normal tick and input paths. It also logs out, advances its private clock and signs in through Quest’s offline processing. No production library, system clock or terminal save is edited. An already running build of the game never loads the test clock.

Check the final log for the first signal, all 28 Loom patterns, the highest zone, and a successful reload with the Vessel still docked. The launch check calls Quest’s own condition. A signal alone is insufficient. Random encounters, loot and invitations affect the number of resets and the length of the run.

For a shorter run, use `--until Deep`, `--until Loom`, `--until Fracture` or `--until Signal`. Resume with `--resume` and the printed folder. The optional tick budget is an absolute stopping point. Run one Ascent build at a time.

If the run stops because a frame breaks `frame.contract`, it met a value that no quick test sends. Give a quick test the same value, then accept the contract. Accepting alone changes nothing, because it only learns from the quick tests.

## Play the Deep from start to finish

Missions in the Deep take 1 to 72 real hours, and layer 30 is weeks away. [deep_play.py](Tools/deep_play.py) plays a copy of a test account in which hours can be skipped. The rules, durations and awards stay Quest’s own. Every skip stops at each mission end, recovery and new offer on its way, so each gets a tick at its own moment, as if you had waited.

The time skip exists only in a private copy of the bridge in `Bridge/target/deep`, built like the one for [Ascent](#play-to-the-end-of-act-i). The normal libraries and packages never contain it. The copy opens nothing but accounts under `Unreal/Saved/Playtests/deep-NAME`. It rebuilds itself when a source changes. Build the Unreal editor target first with `./Unreal/play.sh --build`.

The accounts come from the checkpoints of a full `ascent.py` run, which are only read. A worktree also finds those of the main checkout. Point to any others with `--checkpoints FOLDER`.

To play it yourself, from the discovery of the Deep or from a layer:

```sh
python3 -B Unreal/Tools/deep_play.py play
python3 -B Unreal/Tools/deep_play.py play --from L12
```

Press D to open the Deep. Press `]` to skip to the next report, or to new orders when no squad is out. The line in the corner says what comes next. Closing the game keeps the run, and the same command goes on from there. `--replace` starts over. `--from` takes `gateway`, `fresh` for the discovery, the tick of one checkpoint, or a layer whose seal has just been broken. `L11` therefore begins at the seal of layer 12, which holds a power core, and `L29` at the last seal.

A program can play the whole Deep without Unreal:

```sh
python3 -B Unreal/Tools/deep_play.py bot
python3 -B Unreal/Tools/deep_play.py bot --style single --name single --no-frames
python3 -B Unreal/Tools/deep_play.py bot --window --name window
```

It presses only keys that a player has, from the discovery until layer 30 is broken, the Gateway is open and all six power cores are claimed. The report lists missions, days, failures, losses, dead ends and keys for each layer, and stays in `report.txt` of the run. The first command also leaves about 190 frames for review stills in `Unreal/Saved/ArtReview/deep-frames`. `--style single` sends one squad at a time. `--window` plays the same way through the real game without showing it, clicks away the scenes and saves screenshots in `Pictures` of the run.

An agent can play the real game like a person, by looking at pictures and clicking on them:

```sh
python3 -B Unreal/Tools/deep_play.py agent start --from L12
python3 -B Unreal/Tools/deep_play.py agent key d
python3 -B Unreal/Tools/deep_play.py agent shot /tmp/deep.png
python3 -B Unreal/Tools/deep_play.py agent click 1406 370
python3 -B Unreal/Tools/deep_play.py agent state
python3 -B Unreal/Tools/deep_play.py agent skip
python3 -B Unreal/Tools/deep_play.py agent stop
```

Pictures are 1600 × 900 and include the interface. Clicks take the same path as a real mouse button, and the answer says what the press became. `agent --help` lists the other commands. With more than one game open, add `--name`. Each open game needs about 6 GB of memory. After a C++ build, stop and start the game to see the change.

These runs prove the panel, its pictures and the pacing of a full playthrough. They do not judge whether the waiting is fun, because nobody waits. A sleeping computer is a separate case. Use `agent skip sleep` for it.

## Check imports and the player controls

Set `run` to the printed folder and `checkpoint` to the last numbered save inside it.

```sh
run=Unreal/Saved/Ascent/run-EXAMPLE
checkpoint="$run/save-$(cat "$run/ticks")"
python3 Unreal/Tools/replay_ascent.py "$run" --import-cli --check-only
python3 Unreal/Tools/replay_ascent.py "$run" --check-only
python3 Unreal/Tools/live_check.py Import MixedImport Panels Go Skyward --checkpoint "$checkpoint"
```

The import pass places the available hero and shared account files in a temporary terminal folder. It opens Accounts, reviews the import and creates the copy. It verifies that this step leaves the current account unchanged, opens the copy explicitly, checks every byte before play and confirms that the originals and modification times remain untouched. The direct pass exercises the same checkpoints as local saves. Both passes check zone and subzone, offline credit, the player’s available actions, mission reports, persistence, title selection and the paid challenge path when available. Remove `--check-only` to save the visual fixtures for those checkpoints.

The viewport checks create Nia, copy Rowan and verify that Nia remains current until the player opens Rowan’s roster. They use **L** to find Nia, check **Tab** starts on the current roster and use **I** then **E** to find Rowan without duplicating him. They reopen the game, check that Nia is still listed beside Rowan, inspect the Loom and Deep, and play through Go and Skyward with actual game inputs. `MixedImport` puts three damaged exports beside the valid checkpoint. Right should reveal the last skipped file. Review should restore the first page. Only the valid files should reach the new account. **Esc** after copying keeps Nia selected, and the new account is then available through **Tab**. These viewport checks default to Smooth. Add `--native` to use full-resolution rendering. Logs are under `Unreal/Saved/Playtests`. Check the `Probe-` screenshots under `Unreal/Saved/Screenshots/MacEditor` after each run.

To check the mouse and the settings, run:

```sh
python3 Unreal/Tools/live_check.py Mouse MouseBoards --checkpoint "$checkpoint"
python3 Unreal/Tools/live_check.py DepartureMouse
```

`Mouse` types a name and then only clicks. It chooses a female hero, creates and opens them, checks Medium, switches to Low, restores the recommendation, selects High, edits Custom, tries another preset, cancels a replacement and restores Custom, checks that the clock runs behind the menu and returns to the roster. It then restarts the game and confirms that the settings came back and never reached a hero. `MouseBoards` buys trials in the Stormglass until four boards with squares have taken a click exactly under the pointer. `DepartureMouse` pauses, resumes and skips [the departure](#verify-the-end-of-act-i), and changes its volume. These tests press virtual mouse buttons inside Unreal. They can’t show how a physical mouse feels.

**Check settings sliders.** `Mouse` checks each adjustable range at five scales, including both painted endpoints, the midpoint and an off-step press. It drags Main volume outside both ends through Slate, checks capture and release, and verifies the queued values. With accessibility compiled in, it also inspects the slider role, label, limits, step and read-only behavior. `DepartureMouse` checks the film controls at 0, 100 and 50 percent.

In a private session, use the largest text size and change the window size while Settings is open. Hold a slider, then switch tabs, open Actions or leave the window. Check that the old slider stops moving. Return with the keyboard and controller and change the selected row by one step. Listen for a single preview when a volume changes. Check the focused label and value with VoiceOver on Mac or Narrator on Windows, and leave the slider still to check for repeated announcements. Record audible results separately from Slate inspection.

**Check the sword cursor.** `Mouse` checks the painted tip at four scales, adjacent targets, a slider, hiding and waking. Its log says whether Unreal could also create native cursor handles. Hardware pointers don’t appear in Unreal screenshots. On Mac and Windows, use a physical mouse in windowed and full-screen play. Check the gold blade against the sky and the turquoise hover state on a dark button. Click a small target and drag a slider by the tip. Repeat at a second display scale. Move outside the window and back, switch to a controller, then move the mouse again. Confirm only one pointer appears, the system arrow returns outside the game, and the sword rests during film playback until the mouse moves.

`python3 -B Unreal/Tools/contract.py replay` measures the targets of every recorded screen. The HUD reports the targets from the draw that requests the screenshot, including empty screens and the final return to the road. Replay uses Unreal’s image write queue to encode one PNG while the next screen settles. It requires a completed write and a target count for every shot in order. It runs with `make check-engine`.

On a machine with ray tracing, run `python3 -B Unreal/Tools/contract.py residency` to check two returns from the Deep to the same road and a direct cut from the Deep to flight. The test limits the ray-tracing geometry pool to 32 MB for that process so Unreal can evict offscreen geometry during a short visit. It checks that ray tracing ran, the limit applied and all eight stills rendered without errors. See `Unreal/Saved/Playtests/Preview-Residency.log`.

To reproduce the two-copy case, use the synthetic import test from the project root. It checks name and level hints after restart, **Esc** and **Enter** on both paths, the explicit **C** choice, and the contents of each earlier save. The recorded frames use test heroes only.

```sh
QUEST_CAPTURE_FIXTURES=1 cargo test --locked --manifest-path Unreal/Bridge/Cargo.toml import_stays_on_original
python3 Unreal/Tools/frame_check.py Roster --take AccountChoice --smooth --capture
```

To check input during a slow draw, run `python3 Unreal/Tools/live_check.py Go --opponent-fps 8 --checkpoint "$checkpoint"`. Quest keeps ticking while the opponent searches. Right and Escape during that turn should have no effect. After the reply, Left and Escape should move the cursor once and open the forfeit prompt. Holding Escape should leave that prompt open.

To play through the invitation list in Unreal, use a final Ascent checkpoint with the Library, Stormglass and enough currency for eleven draws.

```sh
python3 Unreal/Tools/live_check.py Trials --checkpoint "$checkpoint"
```

The test buys through the viewport until Quest disables Invoke Challenge. Pending games leave the draw, and the shop requires three eligible choices. Runic Lights only appears through discovery. With the list closed, the test advances regular adventure ticks on the disposable account until the remaining invitations arrive. This part can take several minutes. The time between discoveries varies.

The test opens each game from the menu. For the thirteen games in the shop it checks a specific action, a held Escape, a separate confirmation, the result timer and the unchanged win count. For Runic Lights it selects Master, solves from the visible cells and collects the reward. Look for `Probe-Trials-Discovery.png` and `Probe-Trials-Solved.png`. The separate match recordings below cover victories in every game.

### Record the menus and live challenges

The Videos page can show both fast recaps and full matches. A recap uses a Rust recording. A live match starts in Unreal, sends scripted keys into the actual viewport and waits through the real result timer. The keyboard driver has no game session. It observes a separate copy of the board, with unrevealed answers and planned opponent moves removed. Only the ordinary input handlers can change the game or award anything.

Use a disposable Ascent checkpoint from the steps above. The menu tests run against the ordinary library. The challenge player needs a separate test library, which it builds in its own folder so that the normal launcher keeps its own.

```sh
python3 Unreal/Tools/live_check.py New Panels Import MixedImport --checkpoint "$checkpoint" --publish
python3 Unreal/Tools/play_victories.py Rune Sudoku VaultWarden Minesweeper \
  ShardFusion Gomoku Morris Chess Go RunicShift Snake Jezzball FlappyBird RunicLights \
  --checkpoint "$checkpoint" --attempts 5 --publish
```

A single game name also works. The harness copies the checkpoint for each attempt, earns or purchases an invitation using Quest rules and opens the board from the pending list. It speeds up only the adventure while looking for the last invitations. The film starts at selection. The board and result screens use the game’s actual timing. Defeats and draws can retry up to the requested number of attempts. A failed assertion immediately ends a run.

A published victory must increase the journal win count by one. A separate check compares the receipt the HUD actually drew against the board at settlement. It checks game, difficulty, result, label, prestige, fishing ranks, Stormglass and XP. **Last moves** and **Reward** use markers from that take. The latter pauses on the field receipt. The temporary picture files are removed after encoding. The local MP4 follows the capture timestamps at 30 fps, holding a frame when the next one arrives late. No audio is recorded.

For an unpublished capture, use `--film` on the menu tests or omit `--publish` on the challenge runner. Review the files in `Unreal/Progress/Clips` and logs in `Unreal/Saved/Playtests`. When committing a report update, include the corresponding `Unreal/Progress/Images` stills and the reviewed movies in `Unreal/Progress/Clips`. Keep test logs and private save files local.

## Regression and challenge coverage

After a full progression run, execute the bridge suite with the longer tests included. The excluded test is the isolated Ascent driver run above. The original handlers decide the outcomes. Setting the capture flag writes fresh visual recordings, replacing any older test takes with those names.

```sh
QUEST_CAPTURE_FIXTURES=1 cargo test --release --locked \
  --manifest-path Unreal/Bridge/Cargo.toml -- \
  --include-ignored --skip ascent::play --test-threads=2
python3 Unreal/Tools/check_challenges.py --controls
python3 Unreal/Tools/frame_check.py Prompts --take TrialControls --smooth --capture
```

The challenge check reads fourteen recorded victories and inspects the decisive board state. The bridge tests also exercise losses, forfeits, retries, reward caps, cooldowns, changed shop availability, and the achievement popup that can follow a win. These matches have distinct clocks. Capturing a real-time game at 30 frames per second does not change the rules or physics.

Inspect the 16 `Melee-Prompts_` screenshots for the timed challenges. At launch the footer only offers Start or Take flight. After launch it shows Pause / forfeit. While paused, Space resumes and Esc confirms. During an alert, gameplay commands should give way to the acknowledgement. The Skyward viewport test also holds Esc, checks that the flight stops moving, resumes with Space and plays to the last gate.

### Run the long playtests alone

No check includes the tests marked `ignored`. Run them after a new Quest revision or a change to a challenge, fishing or the Soulforge. Together they take about two minutes. Run them side by side in `bash`.

```sh
cd Unreal/Bridge
long=$(cargo test --locked -- --ignored --list 2>/dev/null | sed -n 's/: test$//p' |
  grep -v -e '^ascent::play$' -e '::late_panels$')
wc -l <<< "$long"
xargs -n 1 -P 4 sh -c 'cargo test --locked -- --ignored --exact "$0" 2>&1 |
  grep "1 passed" > /dev/null || echo "Did not pass: $0"' <<< "$long"
```

The first line of the output is the number of tests. No other line means that every one ran and passed. A misspelled name would pass with 0 tests, so the command looks for the 1. The two excluded tests need the snapshots from `Unreal/Tools/ascent.py`.

### Recreate the remaster review

The [replay inputs](Review/Remaster) include ten disposable display recordings, a guide, two title strips and a note of the historical revision tested. Run these commands from a source checkout for a repeatable view of the current build.

```sh
./Unreal/play.sh --build
python3 -B Unreal/Tools/frame_check.py Inspect --take ReforgePortraits --scene PlateGod --capture --smooth
```

Look under `Unreal/Saved/Screenshots/MacEditor`. Use fresh labels. Local recordings under `Unreal/Saved/ArtReview` take precedence. To recreate the original portable replay kit, run `python3 -B Unreal/Tools/progress.py sources`. Follow the [archived instructions](Review/Remaster/README.md) for the field, pond, weapons and four timing scenes. The reviewed commit ID names the original local checkpoint. The current source includes its playable changes.

### Review the armory

The [fitting comparison](Progress/Reforged.html#armory) pairs the first equipment pass with the second. The [main comparison](Progress/Reforged.html#top) includes the earlier field build. These are posed test outfits. The runtime reads equipment and bonuses from Quest.

Run the first check on a source checkout with the QuestCore submodule. To render, first build the editor and make a recording with `python3 -B Unreal/Tools/record.py` if `Unreal/Saved/ArtReview/Act.json` is absent. Pick a fresh capture label.

```sh
python3 -B Unreal/Tools/check_fittings.py
python3 -B Unreal/Tools/check_fittings.py --capture Wardrobe
```

The source check matches the seven slots, ordinary items and god items against the names and rarity labels in Rust and the icon layout. The spear fitting uses a Legendary weapon with Rare gear. The three God items have gold wings around their turquoise rims. The renderer writes 48 views under `Unreal/Saved/Screenshots/MacEditor` and checks the fitted parts for invalid positions and normals. On each hand it also checks that neighbouring triangles run in opposite directions along shared edges. A reversed edge can leave a black mark on a nail, seam or plate. Look at each silhouette, the gap above the brow and the hand around the grip. Fitting triangle counts include both pauldrons and the cape. They exclude the separate head mesh.

The in-game models live in [Traveler.cpp](Source/Quest/Traveler.cpp). After changing them or the [slot layout](Source/Quest/Armory.h), close the editor and run `./Unreal/play.sh --build`. The build exports 33 models, renders the 8 × 8 sheet in Blender and imports the texture in a staging project. The [build guide](BUILD.md) covers the cached artwork. Open **C** and move to Equipment. Verify each occupied socket matches its item, the rim indicates rarity, and empty slots retain their original symbols.

### Check the hands

[Hand.h](Source/Quest/Hand.h) holds the bones, the poses and the skin of a hand. It needs no Unreal, so the check bends the game's own hands on any computer.

```sh
python3 -B Unreal/Tools/check_hands.py
```

It takes seconds and is part of `make check`. The check uses the same mesh spacing as the game. It bends both heroes’ bare hands and the skin under wraps, gloves, gauntlets and mitts through every pose, between poses and around the shafts they hold. Use the fitting captures above to inspect the outer layers. It fails when a finger enters another finger, the palm or the shaft, when a joint bends too far, and when the skin tears, has a hole or loses flesh. It also fails when a forearm in rowan.py or aspen.py ends somewhere else than the hand begins. Add `--all` to see every measure.

For a slower check of the thumb as the fingers curl, run `python3 -B Unreal/Tools/check_hands.py --dense`. This samples every percentage point between poses.

With the same isolated encounter as the armory check, add `--hands` for a close view of each hand in every outfit and five views of the body without the starter accessories.

```sh
python3 -B Unreal/Tools/check_fittings.py --capture HandsRowan --hands --figure male
python3 -B Unreal/Tools/check_fittings.py --capture HandsAspen --hands --figure female
python3 -B Unreal/Tools/check_strikes.py --contact --figure male
python3 -B Unreal/Tools/check_strikes.py --contact --figure female
```

Inspect the wrist on both sides, the space under the thumb, the knuckles and the sleeve when the elbow bends. The strike audit measures how much space remains between the two gloves and above the pommel along the greatsword shaft. The space along the shaft is a conservative estimate. With `--contact`, frames 10 through 46 also test the fitted triangles. Each glove must meet its own cuff and clear the other glove and cuff. Both cuffs and the rear glove must clear the pommel. The natural guard height comes from the enemy in `Scene1_1`. Check the recorded enemy before comparing two runs.

Keep the left cuff back from the turning wrist. In [Tailor.cpp](Source/Quest/Tailor.cpp), `Gather` uses 40.76 cm as the left sleeve’s fitting reference. The stem in [Traveler.cpp](Source/Quest/Traveler.cpp) extends to 47.974 cm. The gather starts 36% of the way along the reference and continues past it, leaving the cuff about 3.01 cm farther back on Rowan and 2.45 cm on Aspen than fitting to the full stem would. If you change that reference, check the cuff against the glove and sword in the two-handed poses and run `python3 -B Unreal/Tools/check_travel.py DryLand` with each `--figure` to check the turn beside the belt. A bare arm measures the skinned forearm there. Only a covered arm measures the cuff.

Each hand on `Cinema::Actor` accepts `Relax`, `Open`, `Reach`, `Spread`, `Point`, `Pinch`, `Cradle`, `Grip` and `Fist` from zero to one. Zero on every control lets an empty hand relax and a loaded hand follow the shaft. For example, `Actor.Left.Pinch = .6` takes the thumb and index finger partway towards holding a thin object.

### Check live hands and the fitted weapon

Run `python3 -B Unreal/Tools/check_offhand.py` after building. It plays disposable starter heroes on both rigs, then checks the eight outfits on a shared thrust, dive, interruption and absent cue. For the bare starter, check both wrists and the distance from the visible sword palm to the hilt. A centered hilt can still fold the wrist. Inspect the guard angle and the palm turns around frames 21 and 22. Use `--live --weapon all` for a complete thrust with each weapon, or `--controlled` to repeat the rehearsals. Run `--support` to check each attack with a bare greatsword and spear grip on each hero. The usual outfits cover those hands with gloves. Check the reported target movement on a dive. Film the measured cues with `python3 -B Unreal/Tools/clip.py --study offhand --smooth OffHandReview_female OffHandReview_male`. These private movies go to `Saved/Clips`.

Run `python3 -B Unreal/Tools/check_hero_motion.py` to check the retargeted cleave, rising cut, crosscut and thrust on both heroes. Each should reach the moving opponent at the same QuestCore cue. For the starter blade, dagger and sword, compare the equipped model, active sequence, montage weight and authored Contact position with the working blade triangles against the posed enemy. Check the actual enemy model and phase. A `studyReply` of 0.10 or 0.38 seconds at the start of the swing gives 0.50 or 0.78 seconds on the enemy clock at frame 23. These timings are exclusive to the motion audit. The engine check fits the starter, Common, Magic, Legendary and God gear against Sunny Beetle on both heroes. Compare the four blade contacts at frame 23. Their full 3D spread must stay within 3 cm even when the armory recording drew a taller opponent. Check interruptions, a skipped windup and the reversal on a block. The fitted cutting edge must continue through the hit within eight degrees of its plane. Compare the actual tip at frames 22, 23 and 24 in `Saved/ArtReview/MotionCut.log`, `MotionRise.log` and `MotionCross.log`. A stationary tip or a reversal can look correct in a single frame. Check the thrust for point contact.

Run `python3 -B Unreal/Tools/check_strikes.py --contact --figure female` and repeat with `--figure male`. The check follows the knees and pelvis while both ankles are planted. It also tests the fitted glove, cuff and pommel surfaces throughout the swing. A correct grip distance can still leave a glove inside the opposite cuff.

Use `python3 -B Unreal/Tools/check_travel_support.py` after recording Trail and the death departures. Repeat with `--study` and with `--study --light` to compare the fixed outfit and helmet swap on the same lane.

Run `python3 -B Unreal/Tools/check_clearance.py Pond Return Trail --figure female --suit Lancer` for the spear transfer and `python3 -B Unreal/Tools/check_clearance.py FirstCut --suit Legendary --height High` for both heroes' overhead cuts. The checker exits with a failure on a crossing. Keep the named take in `Saved/ArtReview`. Use `--logs` only with its matching log and unchanged take.

Follow the printed Smooth commands for rear or front and profile views. For example, `python3 -B Unreal/Tools/clip.py Clearance_male_Legendary_FirstCutHigh --study clearance --smooth --look 0,260,6,40,-30` replays Rowan's measured strike, height and contact time. Use 90 degrees for a profile. Check adjacent frames around the reported chest-local point and watch at speed. The checker sees enabled sections even when the camera cannot.

The [surface test](Source/Quest/ClearanceStudy.h) samples straight paths between frames at most 0.25 cm apart per corner and probes the middle of shorter box overlaps. It reports the depth of a piercing edge along the face normal, allowing touches up to 0.01 cm. Curved motion and contacts between samples can still escape. `Quest.Motion.Clearance` checks brief crossings, near misses, reversals and a deliberately damaged copy of each head's skin weights in the editor.

Run `python3 -B Unreal/Tools/check_handoffs.py` to follow the equipped hero through theater holds, Escape and replay. Supply scene names to check a subset.

### Measure motion in the field, in close-up and in the Deep

Use [measure_hero_motion.py](Tools/measure_hero_motion.py) for warmed timings before and after a change. Collect any Insights trace separately.

For #114 keep the resolution, driver, preset, opponent and equipment fixed. Use fresh labels for each set of runs. The default measures the field. Use `--close` for the armor camera. For a populated Deep, prepare a private panel once and reuse that file on both revisions.

```bash
python3 -B Unreal/Tools/contract.py prepare-replay Unreal/Saved/Playtests/CostPanel.json
python3 -B Unreal/Tools/measure_hero_motion.py BeforeNear --native --close
python3 -B Unreal/Tools/measure_hero_motion.py BeforeDeep --native --deep Unreal/Saved/Playtests/CostPanel.json
python3 -B Unreal/Tools/measure_hero_motion.py AfterNear --native --close --against BeforeNear
python3 -B Unreal/Tools/measure_hero_motion.py AfterDeep --native --deep Unreal/Saved/Playtests/CostPanel.json --against BeforeDeep
```

The Deep case has 12 or more mercenaries, four missions and at least 29 layers. It measures a populated panel with the same field cleave running behind it. Interpret it as a combined workload. Use separate captures for inspection. The timing passes reject screenshot readback and mismatched inputs.

On Metal, an entire capture can have no RHI draw counts. The report marks those counts unavailable and keeps the measured CPU, GPU, memory and frame costs. Compare only runs with matching draw counter availability.

### Check Aspen’s travelling coat

Run `python3 -B Unreal/Tools/check_arms.py` for the full weapon exercise. The audit follows the final off-hand bone against the equipped shaft on every frame from 252 through 312 at 30 Hz. Check the starter sword with an open hand, the spear with a forward guide and both greatsword outfits with a rear grip. Compare front and side views at 255, 279, 288 and 312. For the spear, it checks the centerline between the palms against the chest armor. The shoulder limits still apply even when the glove sits on the handle. The light and heavy film presets both equip a greatsword. Add `--still 279 --outfit Bare Lancer Legendary --view front side` to see each weapon at the same instant.

Run `python3 -B Unreal/Tools/check_arms.py --figure female` to check Aspen’s eight outfits. The probes sample both sides of the coat opening below the buckle, both sides of the chest and the outer curve behind the clasp. Compare the front and both three-quarter views as the sword arm draws back. Look for the shirt breaking through the red vent or an edge of the armor.

With Aspen in road clothes, run `python3 -B Unreal/Tools/check_cloth.py`. The [tunic study](Tools/tunic_study.cpp) uses the game’s [split hem](Source/Quest/SplitHem.h) at 30 and 60 fps. It checks the pins, seam, separate front edges, leg, forearm and pommel contact, settling, Reduced Motion and recovery after a cut or jump. Its test figure uses simple shapes. Check the imported figure too.

After a change to the hips or trousers, rebuild with `./Unreal/play.sh --build` and repeat the fitting and strike captures above with `--figure female`. Compare the front, sides and back on Smooth against Rowan’s looser cut. Watch a walk, quick turn, stop, high step, bend and swing at play size and close up. The belt and pouch should stay seated as the leading panel rides up the thigh, shows its red facing and falls closed. Check the pommel and free forearm on recovery. Equip leather and plate, then remove them and check that the folds start afresh.

[Tunic.cpp](Source/Quest/Tunic.cpp) samples the fitted mesh and the current thigh and calf joints. If a new trouser fold shows through, remeasure the seat and upper thigh over the trousers in pelvis coordinates, in centimetres. Adjust the contact radii in `SplitHem` and the ease of `RidingTunic` in [Traveler.cpp](Source/Quest/Traveler.cpp) as needed. Leave the skeleton and skin weights alone.

### Check the cloaks

[Cloth.h](Source/Quest/Cloth.h) moves the cape and scarf ends. [Cloak.cpp](Source/Quest/Cloak.cpp) cuts them to fit the outfit and draws them. The visible hair follows the head mesh on [Quinn or Manny](Source/Quest/HeroMannequin.cpp).

```sh
python3 -B Unreal/Tools/check_cloth.py
python3 -B Unreal/Tools/clip.py Motion --clean --smooth
```

The first check takes seconds and is part of `make check`. It fails when a cape stands still, buzzes, tears, goes into the body, or does not start calm after a pause or a jump. It also compares the wind on the cloaks with the wind in the grass from [breeze.ush](Tools/breeze.ush), so change both together. Then watch a clip. Check the folds and the hem against the legs. With armor on and the helmet off, watch for hair passing through the cape or the slung weapon.

Add `-QuestCloak` to any run of the game to get one line in its log, with how far the cape swayed, its distance from the body and its cost. `playtest.py start -- -QuestCloak` does so for a live game.

To check a dungeon retreat, start a fresh playtest hero and run `dungeon:0`, wait for the walk to finish, then run `dungeon.leave`. Watch the whole pivot in the room and the first half second on the road. The cape should swing through the pivot and hang below the shoulders when the road appears. Repeat with `gear.all` and with the other hero. For the scarf, try `look 112 190 7 32 -15` before equipping armor and after a first prestige. Use `look away` to return to play size.

A scene that poses the hero by hand gets the cloth for free, because `Pose` drapes it on the body wherever the body is. The cloth moves by the change in `Clock`. Call `Cape.StepBy(Seconds)` before `Pose` to give an exact step instead, and `Cape.Hang()` to start again from a calm pose. A jump beyond both 55 cm and the cloth speed limit, a pause of more than a quarter second or a clock that goes back starts again by itself. When the hips reverse by more than 154° in one picture within those limits, the cape carries its folds and motion through the cut.

### Check the walk

[Gait.h](Source/Quest/Gait.h) walks every hero, on the road and in scenes. [How heroes walk](WALKING.md) says what a good walk is and what each number means.

```sh
python3 -B Unreal/Tools/check_gait.py
python3 -B Unreal/Tools/playtest.py start
python3 -B Unreal/Tools/walk.py film Unreal/Saved/Walk.mp4
python3 -B Unreal/Tools/walk.py measure Unreal/Saved/Walk.tsv
python3 -B Unreal/Tools/walk.py check Unreal/Saved/Walk.tsv
```

The first check takes seconds and is part of `make check`. It walks four builds over flat ground, a hill, stairs and a bend. It fails when a planted boot slides or sinks, a leg can’t reach, or a hero waddles. The rest films the hero in the running game from the side, front, back and three-quarter, then on a hill, starting, stopping, in a bend and on stairs. `measure` puts the joints beside those of a person. Then step through the film. Look at the bearing knee, the heel as it lands, the shoulders against the hips and the hands at the coat.

### Compare attacks in the video player

For a solo view of Rowan, run the weapon fittings, then record the paired strikes at 30 frames per second. Each outfit gets three seconds. The first stroke starts on frame 8 and the return starts on frame 49. This review hides the opponent, the opponent’s shadow and the impact burst. The hand, weapon, hips and feet all use the gameplay rig.

```sh
python3 Unreal/Tools/check_strikes.py --verbose
python3 Unreal/Tools/check_strikes.py --verbose --figure female
python3 Unreal/Tools/clip.py Armory --study solo --smooth
python3 Unreal/Tools/clip.py Armory --study solo --quartet --no-trails --smooth
python3 Unreal/Tools/clip.py Armory --study solo --quartet --no-trails --high --smooth
```

Add `--figure female` to the fitting or strike check to dress the female hero. The clip then shows the hero from the latest strike check. The last two clips rehearse all four gestures from the play camera and above, with the trails hidden. Each outfit lasts 168 frames. The earlier two-character studies used the following commands after generating the roster and weapon fixtures.

```sh
python3 Unreal/Tools/study_reel.py --focus casters
python3 Unreal/Tools/study_reel.py --focus hero --reply
python3 Unreal/Tools/study_reel.py
```

The combined film has seven weapon grips followed by 25 enemies. The wardrobe is a fitting for comparison. Both opponents use the animation code from the game. The actors repeat the same timings for comparison, independently of any actual combat. Verify the reel in motion, then point its report covers and chapter index at the new film together.

The Bestiary in the report contains six excerpts from the spellcaster reel. Run `python3 Unreal/Tools/field_guide.py` on the recording machine to check each against the names in the Unreal log and verify the frame counts. The optional `--restore-missing` flag extracts missing excerpts from the existing recording. Additional enemy recordings are deferred.

## Review travel and attacks

```sh
python3 Unreal/Tools/record.py
python3 Unreal/Tools/record.py --journey
python3 Unreal/Tools/record.py --encounters
python3 Unreal/Tools/check_travel.py
python3 Unreal/Tools/check_travel.py FieldSwitch SameName
python3 Unreal/Tools/check_travel.py DryLand VictoryRoad MazeWalk QuickMaze
python3 Unreal/Tools/check_travel.py HiddenGold ThroughTwelveRooms
python3 Unreal/Tools/check_strikes.py --verbose
python3 Unreal/Tools/check_rigs.py
```

Add `--figure female` to any travel or strike check to repeat it with the female hero. Run both after changing an arm, a carry or a strike. Each reaches with a different arm length.

The rig audit compares the final skeletal component with the graph output through approach, strike, hit reaction, interruption, recovery and defeat. It reuses the same component across the roster at 1× and 1.13×. Compare `Saved/ArtReview/Bones.tsv` before and after a change. On the boar and hare, the clip’s `Contact` marker at frame 12 of 30 maps to 0.38 seconds on the combat clock. The audit steps from 49 ms before contact to 33 ms after and compares the result with a run through contact. In the encounter shots, check the planted feet, muzzle, impact light, spell source and the hero’s response. A frame skip must preserve the hit or miss already settled by QuestCore.

After an import, follow the Unreal rig audit with a joint-by-joint check in a separate Blender process.

```sh
python3 -B Unreal/Tools/check_bindings.py
```

The rig audit writes the positions that Unreal actually loaded to `Saved/ArtReview/Reference.tsv`. Blender checks every imported joint name, parent and position against the editable rigs in Meadow, Bestiary, StormLeviathan and Warband. Each position must be within 0.01 cm after converting the Y axis. Interchange may rebuild FBX bind poses from frame zero. These are static exports. Run both checks on the same revision before relying on that fallback. The comparison reads the files without saving. It does not test skin deformation, so inspect the grip and strike in motion as well.

### Check body landmarks and weapon anchors

With the editor closed, run these on one revision in order. The rig audit writes the imported Meadow and recruit poses to `Saved/ArtReview/Reference.tsv` for the Blender comparison.

```sh
python3 -B Unreal/Tools/test_landmarks.py
python3 -B Unreal/Tools/check_hands.py
python3 -B Unreal/Tools/check_rigs.py
python3 -B Unreal/Tools/check_bindings.py
python3 -B Unreal/Tools/check_assets.py
```

[The landmark checks](Tools/landmarks.py) use the approved Meadow rest positions from [#262](https://github.com/stphung/quest-unreal/issues/262). The Vanguard recruits retain their `26814bf` measurements. The import allowance is 0.01 cm for all four. Run `python3 -B Unreal/Tools/check_surface.py --rowan` for the fitted skin, clothing weights and forearm axes. After an anatomy change, remeasure the poses and attachments and check the gear on each body.

Run `python3 -B Unreal/Tools/check_surface.py` for Aspen. It checks the continuous fitting surface in open guard, the shirt and trouser clearances, and how the arms and legs bend. The portrait and animated hands are separate. The game exports the dressed hero and exposed skin. For the standing pose, run `python3 -B Unreal/Tools/check_roster.py` and compare the road and roster offsets with the side view.

Aspen wears `SKM_Quinn_Simple` and Rowan wears `SKM_Manny_Simple`. Each fitted head follows its body through Leader Pose. Before saving the head and again in Data Validation, [QuestFigureValidator](Tools/validate_scenery.py) compares the two meshes on `SK_Mannequin`. All 89 reference joints must match by name and parent, with unit local scale, component positions less than 0.05 cm apart and absolute quaternion dot product above 0.999999. A socket with a bone’s name can redirect an attachment. Check both the mesh and its skeleton. After replacing a body, rebuild Motion to refit the head.

[HeroMotion](Source/Quest/HeroMotion.cpp) reads the Simple mesh in Unreal component space, in centimeters. [Meadow](Source/Quest/Meadow.cpp) applies route scale once, 1.194 for Aspen or 1.245 for Rowan. The sword and rear side is right (`_r`), the guard and lead side left (`_l`). The hidden Meadow rig supplies clothing measurements.

| Meadow fitting reference | Visible joints | Final attachment or measurement |
| --- | --- | --- |
| Head and the legacy Helmet socket | `head` | The helmet and crest attach directly to the mannequin bone. The modeled skull pivot must land within 0.1 cm after IK. Final helmet scale is 0.86 for Aspen and 1 for Rowan. |
| Chest, SwordArm and GuardArm | `spine_05`, `clavicle_*`, `upperarm_*` | Chest rotation carries the breastplate and sling. ArmHarness seats each shoulder shell with its own clearance. |
| Forearm and GuardForearm, ForearmTwistR and L | `lowerarm_*`, `hand_*` | Measure the wrist at the hand bone. Compare the fitted wrist seat with the closed hand at its own grip radius within 0.1 cm. |
| Grip and GuardGrip | `hand_*`, `middle_01_*`, `index_01_*`, `pinky_01_*` | The palm frame points Y from wrist to middle knuckle and Z from pinky toward index. The grip center is 7.2 cm along Y and 2.55 cm along X on the right, −2.55 on the left. Check the held handle after IK. |
| Pelvis, RearThigh and LeadThigh | `pelvis`, `thigh_*` | Pelvis carries the leg shell. Each thigh starts at its own hip in the authored stance. |
| Rear and Lead Calf, Foot and Toe | `calf_*`, `foot_*`, `ball_*` | Shin and boot pivot at knee and ankle. Measure the rotated boot heel and toe from the ankle, 13 cm down and −10 or +33 cm forward multiplied by the sole factor (Aspen 0.575, Rowan 0.79). |
| HipTarget and BackHook | `pelvis`, `spine_05` | Short weapons use the belt relative to Base. Long weapons use the chest-rotated cloak sling relative to Origin. The greatsword takes its lateral position and height from SwordArm. |

[check_hands.py](Tools/check_hands.py) compiles Tailor’s pivots and the hook calculation with the wearer at the origin and no chest rotation. `STOWED` records the targets after reach and shoulder scaling. `HIP_EASE` adds (−2, 5, 1) cm for Aspen or (−3.8, 0.1, 4) cm in armor. Rowan uses the same belt point in both cases.

All marks use centimeters in lateral, forward, up order. Sword side is negative lateral. The two hierarchies keep their own stances.

| Landmark | Rowan and Aspen | Common Vanguard One (Aspen) and Three (Rowan) |
| --- | --- | --- |
| Shoulders | SwordArm and GuardArm under the clavicles | BicepNear and BicepFar under Chest |
| Wrists | ForearmTwistR and ForearmTwistL after Guard.hold seats the hands | HandNear and HandFar under the elbows |
| Grips | Grip and GuardGrip under the forearms | Maul and Guard at the hand tips |
| Hips | RearThigh and LeadThigh under Pelvis | LegNear and LegFar under Body |
| Knees and feet | Rear and Lead Calf, then Foot | LegNear and LegFar Shin, then Foot |

Hero generators start with forward, lateral, up. The company starts in measurement order and writes Blender coordinates as `(-forward, lateral, up)`. FBX reverses Blender Y. From Unreal reference positions `(x, y, z)`, use `(-y, x, z)` for Meadow and `(-y, -x, z)` for recruits. Keep the Simple mesh comparison in native Unreal axes. ArmHarness uses Head to orient the hero. Bestiary uses the recruit's Forward bone and faces it down the negative Y axis. The comparisons use the rest pose before world placement.

### Check the Deep

After changing how the Deep cuts or exports stone, run `python3 -B Unreal/Tools/check_deep_normals.py`. It exports three small stones to a temporary folder in Blender and reads the FBX files back to check corner normals, winding and all four material channels. It needs no art cache.

After changing a hall of the Deep or a place where people stand in one, look for ground under their feet.

```sh
python3 -B Unreal/Tools/check_ground.py
```

It reads the places from `Descent.cpp` and `Taproot.cpp` and looks down at each one in the camp and in all 30 halls. The places of the squad that has just built something are not among them. It fails when somebody would stand over a gap in the paving or inside a rock. Add `FOLDER 6 12` to look only at layers 6 and 12 (the camp is 0) in another folder of exports. It cannot see whether something hides a person from the camera.

The recording commands use the debug library. The additional travel takes come from the regression suite with recording enabled. The checks measure the root, both planted feet, scenery drift, overlap with attacks, visibility of scene changes and the gate. QuickMaze equips Sleipnir in a disposable test and uses the original auto-explorer. MazeWalk includes a reload with the key. Use `--logs` with the travel and strike checks to inspect an existing trace without opening the editor.

In `FieldSwitch` and `SameName`, check the old health bar on the killing blow and the next opponent’s bar as it enters. The second take has two creatures with the same name. The combat display tests render the terminal’s status strip to compare its damage estimates and countdowns with the Unreal data. The original attack intervals, including bonuses, continue to drive combat.

Review both walks along the pier. The hero should carry the empty bucket in, lower it onto the planks, fold the handle and reach for the rod. Follow the float as a fish comes out of the water. The fish should follow the hook, fall through the opening and disturb the water inside. On departure, watch the rod settle onto both supports and the hero lift the handle and carry the full bucket back toward the bank.

Check the floor and the horizon during a room change. The character should go through the gate on victory or turn away from the surviving foe when retreating. A long return through cleared rooms should keep the same walking cadence. The gallery camera follows the character through stationary architecture.

In `HiddenGold` and `ThroughTwelveRooms`, the chest should be closed when the hero arrives. Watch the hero lower their guard toward the clasp as the lid swings up, then settles. The travel check tracks the hinge, the hero’s glance and the first glints above the rim. Quest still awards the treasure on its original tick.

The strike check measures four gestures at three target heights for each of eight outfits. It compares hand placement, chest and hip rotation, transfer of weight, blade direction at contact, the three-frame window around the crosscut, tip and metal clearance, and contact timing. The return swing with the mace must also leave a visible gap between the mace head and the lead boot during the draw. This check projects the actual mesh vertices through the gameplay camera. Rig coverage uses the encounter names generated by Quest and loads each distinct mesh in Unreal. Inspect motion as well as the numerical results.

## Record a trip

Install FFmpeg with ffprobe for movie export. Start from a built editor and release bridge. For a continuous fishing trip use the following commands.

```sh
QUEST_BRIDGE_RELEASE=1 python3 Unreal/Tools/record.py --outing
python3 Unreal/Tools/check_travel.py FishingTrip
python3 Unreal/Tools/clip.py FishingTrip --smooth
```

The recorder plays a disposable character and retains consecutive ticks before, during and after a fishing encounter. It rejects interruptions such as a menu opening during the trip. The catch and location depend on Quest’s random draws. A second recording replaces `Unreal/Saved/ArtReview/FishingTrip.json`. The exporter writes a numbered MP4 if a movie already exists. Find the movie in `Unreal/Progress/Clips` and the render log in `Unreal/Saved/Clips`. Temporary render frames are removed after encoding.

For a closer view of the grip, line, bucket and foot placement, export the F2 view at native resolution. This leaves the arrival and exit fades in the movie. Keep the HUD visible for menu and challenge recordings.

```sh
python3 Unreal/Tools/clip.py FishingTrip --clean --height 1440
```

This writes `FishingTrip-Clean.mp4` at 2560 × 1440. The exporter verifies the decoded dimensions and frame count. The default stays at 1600 × 900 with the HUD on. The render uses a temporary PNG sequence, so longer or larger takes need more free space.

### Check quick catches and interrupted views

After recording the trip and running the regression suite with capture enabled, try the following checks. They run the editor without rendering images. To recheck existing logs in seconds, append `--logs` to either travel command.

```sh
python3 Unreal/Tools/check_travel.py SwiftPond --book
python3 Unreal/Tools/check_travel.py --fishing
python3 Unreal/Tools/clip.py SwiftPond TwoPonds --smooth
```

`SwiftPond` depletes a spot while the hero is still setting up. `SwiftReels` includes two double catches close together. Both use actual equipment, Garden and Dock bonuses in a disposable account. The Rust session awards each fish on its original tick. When both hands are busy, the animation waits for the rod.

In `AnglerBook`, the real Achievements screen opens before the last pair and closes on the next killing blow. The recording test checks the rewards against uninterrupted play. The Unreal check compares every frame of the displayed menu against the actual panel. In `TwoPonds`, the first kill on the trail uncovers a second spot. Both walks must include a set-down and a lift, with an actual field opponent in between.

In `PrestigeSetup`, accept prestige during the set-down, before the first bite. The hero should keep hold of the handle, turn around and carry an empty bucket away. In `PrestigePier`, confirm during the second reel. The earned pair goes into the bucket. The interrupted reel adds nothing. The rank and level update immediately while the armor comes off during the covered cut. Check that combat and its healing numbers wait for the return to the meadow. Both tests use the real prestige input and then keep playing for ten seconds.

The full check adds the final catch on departure and all 25 species in recorded pairs. It measures both wrists against the hinged handle, clearance from boots and legs, the resting position on deck and the order of the rod transfers. It also checks the vertices of every fish as it crosses the rim and compares the order with the awards. The trips without a recorded menu run again while opening and closing Character and Journey. Their motion traces must match.

Use the name of any continuous recording in place of `FishingTrip`. By default, the exporter renders the recorded Quest ticks at 30 fps using native resolution. Use `--smooth` for Medium graphics, `--performance` for Low, `--trim 4` to omit four frames at each end, or `--frames` for challenge recordings already sampled at 30 fps. Challenge frames and the regular Quest tick are different time units.

## Compare frame times

```sh
python3 Unreal/Tools/frame_check.py Native --capture
python3 Unreal/Tools/frame_check.py Local --smooth --capture
python3 Unreal/Tools/frame_check.py Low --performance --capture
python3 Unreal/Tools/frame_check.py Opening --scene Scene1_1 --scene Region01 --scene Boss --capture
```

For matching timings, stills and clips, use the same preset switch on both tools. Each asks the game to apply the whole preset for that launch. Pasting the contents of `Smooth.txt` into `-ExecCmds` on a Native review leaves Native's ray tracing scene active even when the lighting switches are off. Keep individual overrides for isolated comparisons. The timing report records the preset and any overrides separately.

Run one editor instance at a time. Each comparison uses the same recorded states at 1600 × 900, with 45 warmup frames and 150 measured frames per scene. Screenshots are a separate pass to keep readback out of the measurements. The tool skips missing recording groups. A named scene has to be present. The location in each row comes from the recorded state. Use `--take Act` to compare the same local recording on another machine. Compare median and 95th percentile frame times alongside the matched stills, especially weapon edges, shadows and foliage. These uncooked measurements depend on the local machine.

## Reference run on Mac

The original game files match revision `00967914`. One fresh account met the launch requirements after 23,346,001 accelerated ticks and 121 prestige resets. It caught the Leviathan, forged Stormbreaker, reached layer 30 in The Deep, activated six Power Cores, reached Ascension 10 and completed 28 Loom patterns. It saved and resumed at the end of Act I with the Vessel still docked.

The same release library loaded by the Mac game opened 107 checkpoints from that run across 50 zones twice, first as imported copies and then as local saves. The checks verified 31 mission reports and their persisted rewards. The independent terminal fixture test also used a roster generated by `mkstate`. All fourteen challenge victory recordings passed their board checks.

The release library passed 181 bridge tests in a separate run. In the live tests, scripted keys won all fourteen games in the running Unreal viewport on isolated accounts. Each trial checked the journal’s win counter and matched the offer on the result screen to the reward shown back in the field.

An earlier Unreal viewport run bought eleven invitations and found the remaining three in 513,400 accelerated adventure ticks. It exercised all fourteen games and claimed a Master Runic Lights win through keyboard input. The viewport tests also check for unreadable symbols and JSON conversion warnings in Unreal’s log.

These are results of specific playtests. Timing, loot, invitations and the number of prestige resets vary from run to run.
