# Working on Quest in Unreal

## Start here

- For a new machine or worktree, use [quest-bootstrap](.agents/skills/quest-bootstrap/SKILL.md). Invoke it as `$quest-bootstrap` in Codex or `/quest-bootstrap` in Claude Code. It covers standalone Quest development and the pinned Unreal checkout.

- Work from the root of `quest-unreal`. Check `git status -sb` and `git submodule status -- QuestCore` before editing. Preserve existing changes. Inspect any differing QuestCore revision or local edits before switching it.
- Run `make setup` in every new clone and worktree, even when QuestCore is already there. It loads a missing QuestCore, turns on the git hooks and lists missing tools with their fixes. On Windows it also corrects QuestCore's line endings. A plain `git submodule update --init` gets them wrong there, and `release.py` then refuses to build.
- Before changing the bridge, a frame field that C++ reads, or the QuestCore pin, read [the seam guide](Unreal/Bridge/AGENTS.md).
- Read [the player guide](Unreal/README.md), [the playtest guide](Unreal/PLAYTEST.md) and the relevant [GitHub issue](https://github.com/stphung/quest-unreal/issues). The [local report](Unreal/Progress.html) holds the evidence from past milestones.

## Work on a Mac, a Windows PC or Ubuntu

- Every guide writes its commands for a Mac terminal and for Git Bash on Windows. Use Git Bash there. [The PC steps](Unreal/BUILD.md#set-up-a-windows-pc) cover a new PC and PowerShell.
- On Ubuntu, follow [the terminal setup](Unreal/BUILD.md#set-up-ubuntu) for the experimental editor build. Reuse the machine's installed engine and Blender across worktrees. Run `make setup` before requesting a download. Keep Epic's signed links out of logs and Git. Use `./Unreal/play.sh --check` for an offscreen session with disposable saves. Screenshots go to `Unreal/Saved/Screenshots/LinuxEditor`.
- On a new Mac, check for Metal’s compiler yourself, because `doctor` doesn’t. Recent Xcode versions download it separately, and Unreal needs it to compile shaders. Run `xcodebuild -showComponent MetalToolchain`. If it isn’t installed, run `xcodebuild -downloadComponent MetalToolchain`.
- The first build on a Mac can look stuck at “Importing 285 models” while the editors sit near 0% CPU. macOS is loading Unreal’s libraries for the first time. Let it finish while the logs in `Unreal/Saved/SourceBuild` still grow. One M4 Pro took 18 minutes for the first build, and later editor starts loaded the same libraries about 12 times faster.
- Never run `make check` beside a build or the engine checks. Some tests allow only two seconds of real time and fail on a busy computer. Rerun a failure on a quiet one before you investigate it.
- On Windows, suspect a stale PATH when `make`, `cargo` or `gh` is missing or `python3` prints “Python was not found”. An app keeps the PATH it started with, so it can't see tools installed since. [Load the current PATH](Unreal/BUILD.md#when-windows-cant-find-a-tool) at the start of each command, including `git commit` and `git push`, whose hooks need Python. Ask the user to restart the app.
- Run `python3 -B Unreal/Tools/verify.py doctor` to see which tools are ready. `make` only starts the same file. Without it, run `verify.py` with `setup`, `fast`, `core` or `engine`.
- Put host differences in [host.py](Unreal/Tools/host.py), and launch steps in [play.py](Unreal/Tools/play.py). `play.sh` and `play.cmd` only start it. Never name a platform, a program’s folder or a Unix-only call in another tool.

## Track work in GitHub Issues

- [GitHub Issues](https://github.com/stphung/quest-unreal/issues) is the source of truth for tasks, current status, review decisions and what to do next. Search open and closed issues before creating one. Keep Todoist and the local report out of backlog management.
- Give each open work item one status label. Use `Not started` for a proposal, `In progress` for active work or a started milestone awaiting feedback, and `Set aside` for deferred or excluded work. Keep other labels intact. A deferred issue does not authorize implementation.
- Record the stopping point, any blocker and the next decision in the issue. Link the tested revision and relevant evidence. Close completed work once it is verified and any requested review is complete. Keep personal information and saves out of public issues.
- Work on the current branch or a focused branch and keep reviewable commits. Use only the target repository and branch authorized by the user when publishing.

## Ownership and scope

- [Quest](https://github.com/stphung/quest) owns gameplay in Rust. QuestCore pins the exact revision we use. Preserve its eligibility rules, nonlinear progression, spending, yields, timing, balance, inputs, encounters, awards and save semantics.
- Before coding, [trace each gameplay fact](Unreal/Bridge/AGENTS.md#trace-a-gameplay-fact) to its source in the pin. Reuse Quest's functions. If a rule or reusable query is missing, plan the change and its tests in a linked Quest issue first. The Rust bridge exposes structured values and routes existing actions. Unreal handles input, focus, layout, spoiler-safe wording and visuals.
- This project keeps up with Quest's main. Before bridge work, run `python3 -B Unreal/Tools/upstream.py trial` to see whether the pin is behind and what the latest Quest would change. Tell the user what it finds. An update gets its own pull request and follows [the seam guide](Unreal/Bridge/AGENTS.md#move-the-questcore-pin).
- The bridge compiles the original modules in `Unreal/Bridge/Presentation/lib.rs`. `Unreal/Bridge/build.rs` reads the terminal implementation. A change to `rules.golden` or `saves.golden` is a change to balance or saves. Show it to a person and wait for their agreement before accepting it.
- `Unreal/Source/Quest/QuestSession.cpp` owns the runtime library and input queue. `Meadow.cpp` and `MeadowHUD.cpp` orchestrate presentation. Use Rust snapshots for state and rewards. Give anything a player can press a target with `Board::Touch` or `Board::Pick`, and name each new list in `Unreal/Bridge/src/pointer.rs`. [Settings](Unreal/SETTINGS.md) stay on the computer and never reach Quest. Keep the game clock running through visual transitions.
- Act I currently ends with the Vessel docked. Leave Time Vault and in-game Git out. Act II, future CLI support and game-wide audio remain open. Keep the [sixth animatic](Cinematics/Departure-06/README.md) intact. [Departure 07](Cinematics/Departure-07) is a standalone render and optional in-game replay. Journey reads the existing Rust readiness flag. Keep the clock running, never charge a launch or change a save to enable playback.
- Preserve the 06 score inputs. Run `python3 -B Cinematics/Departure-07/verify.py --source` for fast checks. Rebuild the film only for an intentional cinematic change, on either computer. Change its look in the files that both share, and give a new shader word to both `metal.shader` and `direct3d.shader`. Use [the local movie tests](Unreal/PLAYTEST.md#verify-the-act-i-finale) before publishing film work. Keep rendered movies, exported meshes, build caches and playtest recordings out of commits.

## Prefer Unreal for presentation

Before building or extending a custom system, check what the project's Unreal version already provides. Trace the current path and check the engine source or documentation. Prefer the built-in feature when it meets the requirements. The [capability audit](https://github.com/stphung/quest-unreal/issues/252) identifies candidates for comparison. It establishes no visual or performance gains.

| Area | Reuse first | Preserve and verify |
| --- | --- | --- |
| Characters | Try skeletal skinning for a sleeve, a socket for a helmet and AnimationCore's two-bone solver for a knee. Evaluate licensed clips, Unreal playback, blending and IK Retargeting before hand-authoring an action. | Keep gameplay hit timing and weapon contacts. Use one action for Aspen and Rowan. Document bones, rest pose, scale, weights and attachment points for custom Blender characters. Re-export a changed model and check fit and contacts on both rigs. See [shared motion](https://github.com/stphung/quest-unreal/issues/109). |
| Interface and input | Reuse Slate fonts and the configured Enhanced Input defaults. Compare Slate wrapping and accessible widgets on one panel before replacing custom layout or controls. | Keep the painted appearance, focus order, spoiler boundaries and one command per action. Test a long unbroken label at the largest text size and check keyboard and controller navigation. Verify spoken output separately. |
| World and effects | Keep Lumen and async loading. Try instancing only for identical props and Niagara for a single cosmetic effect. | Preserve authored geometry, lighting, deterministic cues and skip behavior. A renderer setting alone cannot prove the result in a scene. |
| Cameras and audio | Reuse Media Framework and Audio Mixer. Evaluate Sequencer on one in-game camera track when authorized. | Keep Quest's event order, live hero and gear, playback controls and standalone film pipeline. Check cuts, skips and replays. Respect cinematic holds. |
| Data, builds and checks | Keep Rust rules and saves behind the [bridge](Unreal/Bridge/AGENTS.md). Reuse Unreal import tasks and packaging. Try engine validation where it catches an additional defect. | Keep the reviewed pin, source generators, deterministic rebuilds, portable tests and contract checks. Compare a clean import and a reimport. Never change save ownership to simplify presentation. |

For an unreviewed capability, test the smallest representative case first. Record the native option, evidence, remaining custom work and reason in the issue or PR. Update this guidance when a decision changes. Keep any workaround narrow.

**Motion has its own acceptance criteria.** Start with Unreal’s native animation tools, including Control Rig and IK Retargeter where useful. Judge motion on both heroes by balance, weight transfer, planted feet, grip, impact timing and recovery. Existing poses and paths are diagnostic examples. A different, more natural stride or swing can pass without matching them. Preserve character design, equipment fit and gameplay outcomes.

For each [migration](https://github.com/stphung/quest-unreal/issues/254), capture the current game before editing. Compare the same state, action, camera, lighting, preset and timestamps in motion and at gameplay scale. Include close-ups and transitions where relevant. Keep captures private. Fix regressions and get user approval for intentional changes to the art direction or gameplay. Apply the motion criteria above when judging movement. Verify Mac and Windows parity before retiring the old path. Use a reversible PR, document rollback and claim savings only from comparable measurements.

## Save and asset safety

- Personal Unreal saves live in `Unreal/Saved/QuestProfiles`. The terminal normally uses `~/.quest`. Use only isolated test accounts. The library refuses the personal folder to everything except an ordinary `./Unreal/play.sh`, which sets `QUEST_PERSONAL_SAVE`. Leave that variable to the launcher. Never reset or delete either save tree, or commit profiles, imported accounts, local preferences, logs or raw frame sequences. [Import behavior](Unreal/IMPORTING.md) must preserve the original account and terminal files.
- Read [the build guide](Unreal/BUILD.md) before changing art. Edit the generators and source inputs. Run `./Unreal/play.sh --build` with the editor closed. Make a separate copy before hand-editing any generated file. An intentional hand-authored asset must become a tracked input with a tested build recipe. Do not overwrite or discard unknown work.
- Keep the painterly, readable Warcraft III reference direction with original Quest art. Review full-body motion, contact, grip, equipment changes and scene transitions at gameplay scale. Use representative clips for reviews.
- Every 3D scene gets its bounced light from ray-traced Lumen, set up in `RegionLight.cpp` and `DefaultEngine.ini`. Check it in each new scene. Light a scene with its own sun, lamps and glowing things, and don’t add lights that imitate a bounce.
- Before work on a big moment of Act I, read [how a cinematic is made](Unreal/CINEMATICS.md). Each scene is one file and plays with the player’s own hero.
- One walk serves the road, the rooms and every scene. Read [how heroes walk](Unreal/WALKING.md) before you change how anybody walks, and never fix a walk inside one scene.
- Commit original inputs only. Leave generated Blender, FBX, Unreal packages, clips, review ZIPs and caches local. Treat earlier checkouts and review archives as irreplaceable until verified. Use a shallow checkout and never clear Saved or run a blanket clean.

## Playtest tools

- To see a change in the game, use [playtest.py](Unreal/Tools/playtest.py). It jumps to any point in Act I, plays with keys, mouse or controller and takes pictures. `./Unreal/play.sh --debug` opens [the same tools](Unreal/PLAYTEST.md#jump-to-any-point-in-act-i) for a person.
- Add an action for new content in `Unreal/Bridge/src/debug/rows.rs`. The page, search and playtest.py pick it up from there. Change state through Quest's own functions.
- Keep the tools out of every build that players get. Rust compiles them only with the `playtest` feature and C++ only in the editor. Never turn either on elsewhere, or weaken the `playtest-guard` check.

## Releases

- To make a release, commit, close the editor and run `python3 -B Unreal/Tools/release.py build` on the target platform. Add `--edition release` for Quest instead of Quest Playtest. To test the bridge on Mac and Windows without packaging, run `gh workflow run release.yml`.
- These builds exist for Steam. When Steam work starts, open [the Steam integration issue](https://github.com/stphung/quest-unreal/issues/22) and prove the builds again on both platforms before adding to them. Earlier passes do not cover a new revision, and the packaged Windows game has only run on the PC that built it.
- Follow [the release guide](Unreal/RELEASING.md). Make a release, start [its workflow](.github/workflows/release.yml) or upload to Steam only when the user asks. Keep releases out of every push, pull request, hook and schedule.
- Run `python3 -B Unreal/Tools/release.py build` after a change to [Standalone.cpp](Unreal/Source/Quest/Standalone.cpp), `Quest.Build.cs`, `Quest.Target.cs`, `Unreal/Build` or the packaging settings in `Unreal/Config`. `make check-engine` runs only the editor, so it cannot see a broken package.
- Keep packaging settings in `Unreal/Config/Mac`, `Unreal/Config/Windows` and `DefaultGame.ini`. An edit to `DefaultEngine.ini` or `Quest.uproject` imports every model again.
- Steam Cloud moves only `Cloud/heroes.json`, which [cloud.rs](Unreal/Bridge/src/cli_save/cloud.rs) writes. Never point Steam at the live saves, because a sync can stop between two files. Its folder is also typed into Steam's website, so change [the settings](Unreal/RELEASING.md#set-up-steam-cloud) with the code. `QUEST_CLOUD` belongs to the packaged game.
- Keep the save folders and the missing Mac sandbox as they are. Changing either one after the first outside playtest hides players' heroes.

## Verify and record each milestone

1. Run `make check` for every change. For C++, bridge, configuration or pin changes, also run `make check-engine` with the editor closed and inspect the screenshots under `Unreal/Saved/Screenshots/MacEditor` or `WindowsEditor`. A pass covers only the platform it ran on, so say which one. GitHub has no Unreal, so [a green check](README.md#what-a-green-check-means) says nothing about the C++ or how it looks. A skipped check is unverified. Report it as such. Use `python3 -B Unreal/Tools/check_rigs.py` after model or animation changes. Run targeted [viewport or progression tests](Unreal/PLAYTEST.md) for the affected path.
2. When something breaks that these checks missed, add the check with the fix. [verify.py](Unreal/Tools/verify.py) holds the only list, and the hooks and GitHub follow it. Show that the new check fails without the fix.
3. For a reviewable milestone, add evidence to the local report. See `python3 -B Unreal/Tools/progress.py note --help` and use `--issue NUMBER` to link the GitHub discussion. Include what changed, the tests actually run and their limitations. Keep prior evidence and add screenshots or clips when useful. Distinguish an animatic, a simulated test and a live Unreal capture.
4. Run `python3 -B Unreal/Tools/progress.py check --media` with a full local archive. Use `check` alone for metadata-only work without media. Verify affected links. Regenerate a portable snapshot with `export` when needed. The generated ZIP stays local.
5. Review `git diff --check`, `git diff --cached --stat` and `git status -sb`. Include the corresponding sources and review notes. Verify that no generated files are staged. State which checks ran locally, which ran on GitHub and what still needs review.

## Monitor every push

- `main` takes only squash-merged pull requests with a green “Game logic and project assets”. No review is required, so auto-merge works. Rename that job only together with [the rule](https://github.com/stphung/quest-unreal/rules), or nothing can merge. Pin each action to a full commit, because GitHub refuses any other.
- Assign a separate CI subagent before every GitHub push, including documentation and follow-up fixes. Give it the repository, branch, and exact commit. Keep working on the main task while the subagent tracks the checks. Reserve a slot for this when scheduling other work.
- After pushing, confirm that GitHub Actions started for that commit. A branch without a pull request starts no checks, so open one, or start the workflow by hand. Have the CI subagent monitor each required job to completion, inspect failing logs and annotations, and report the run link, cause and verification. A missing, queued, cancelled or skipped check is not a pass. Investigate missing runs and unexpected cancellations. For a superseded run, verify the replacement covers the changes.
- Fix failures at the source and run the affected checks locally. Retry transient runner problems when safe. If the fix needs another push, repeat this process on the new commit. Keep all checks enabled. Report success only after verifying it on GitHub. If external access or service availability blocks verification, record the precise blocker and the outstanding check.
