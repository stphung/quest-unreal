# Working on Quest in Unreal

## Start here

1. Work from the repository root. Check `git status -sb` and `git submodule status -- QuestCore`. Inspect unexpected changes before switching revisions. Preserve existing work, saves and local archives.
2. On a new machine or worktree, follow [quest-bootstrap](.agents/skills/quest-bootstrap/SKILL.md). Run `make setup` even with QuestCore present. It installs hooks and fixes Windows line endings. Use Bash or Git Bash.
3. Read the relevant [GitHub issue](https://github.com/stphung/quest-unreal/issues) and trace the behavior in code. Open only the guide section for the task. Keep current decisions and evidence in the issue or PR. Update an existing guide when a lasting rule changes. Avoid duplicating instructions or adding a document for each investigation.

## Prefer Unreal for presentation

Start with the outcome you need. Search [Epic’s documentation](https://dev.epicgames.com/documentation/en-us/unreal-engine/) by capability, including areas outside the [previous audit](https://github.com/stphung/quest-unreal/issues/252). Match [Quest.uproject](Unreal/Quest.uproject) and verify support in the [API reference](https://dev.epicgames.com/documentation/en-us/unreal-engine/API), installed engine or bundled plugins on the target platforms.

Use the built-in solution when it fits. If uncertain, test the smallest representative case. Before adding or extending custom code, record the native option, evidence and specific gap in the issue or PR. Keep custom work limited to that gap.

- **Particles.** Use Niagara for all new and existing particle effects. Keep gameplay timing and deterministic cues in Quest, simulate in Niagara and rebuild assets from source.
- **Visual changes.** Preserve original painterly art, readability and gameplay. For [migrations](https://github.com/stphung/quest-unreal/issues/254), capture before editing. Compare private clips at gameplay scale with matching state, camera, lighting, preset and timing. Inspect transitions and close-ups. Fix regressions, get approval for intentional changes and document rollback. Claim savings only from comparable measurements.
- **Motion.** Start with Unreal animation and reusable clips. Share one action across Aspen and Rowan. Judge balance, weight transfer, foot plants, grip, impact timing, gear clearance and recovery on both. Legacy poses are diagnostic. A more natural motion can differ. Verify custom Blender rigs, rest pose, scale, weights and attachments after re-export and reimport. Change [walking](Unreal/WALKING.md) at its shared source.

## Ownership and scope

- Rust Quest owns rules, progression, combat timing, rewards and saves. [Trace gameplay facts](Unreal/Bridge/AGENTS.md#trace-a-gameplay-fact) to the pin. Unreal owns presentation, input, focus and spoiler-safe wording. Keep the clock running during transitions.
- Before bridge, frame or pin changes, run the [upstream trial](Unreal/Bridge/AGENTS.md) and report drift. Update QuestCore in a separate reviewed PR. Require human agreement for balance or save changes.
- Use GitHub Issues for scope and status. Search open and closed issues first. Keep one status label per open task (`Not started`, `In progress` or `Set aside`). Respect holds. Record blockers, next steps and tested revisions. Close only after verification and requested review.

## Save and asset safety

- Test with isolated accounts. Keep credentials, profiles, logs and preferences out of Git. Never reset, copy over or commit personal saves (`Unreal/Saved/QuestProfiles`, `~/.quest`). Only the ordinary launcher sets `QUEST_PERSONAL_SAVE`. Preserve [import sources](Unreal/IMPORTING.md). Never clear Saved or run a blanket clean.
- For [art and builds](Unreal/BUILD.md#where-each-asset-comes-from), edit generators and original inputs. Back up generated work before hand edits. Track intentional source assets with a tested rebuild recipe. Keep generated assets, caches, recordings, signed URLs and review archives private. Close the editor before `./Unreal/play.sh --build`.
- Use [platform setup](Unreal/BUILD.md) and `make doctor` for tool failures. Keep host differences in `host.py` and launch behavior in `play.py`. Without Make use `python3 -B Unreal/Tools/verify.py` with the relevant command.

## Open only for the task

| Task | Check |
| --- | --- |
| UI and controls | Follow the [player guide](Unreal/README.md). Give each action a `Board::Touch` or `Board::Pick` target. Register lists in `Unreal/Bridge/src/pointer.rs`. Check long text at maximum size, focus, accessible text, keyboard, controller and one command per action. Keep [settings](Unreal/SETTINGS.md) local. |
| Scenes | Verify ray-traced Lumen in each scene. Use actual scene lights. Reuse [shared materials](Unreal/MATERIALS.md). Preserve [cinematic](Unreal/CINEMATICS.md) holds, the player’s hero, event order, skips and replay. Act I ends at Vessel docking. Leave Time Vault and in-game Git out. |
| Finale | Preserve Departure 06 and its score inputs. Keep 07’s standalone film and optional replay separate from progression. Use Rust readiness. Never charge or edit saves for playback. Update both shader backends together. Run `python3 -B Cinematics/Departure-07/verify.py --source` and the [finale checks](Unreal/PLAYTEST.md#verify-the-act-i-finale). |
| Playtest tools | Register content in `Unreal/Bridge/src/debug/rows.rs`. Drive Quest functions through [playtest.py](Unreal/PLAYTEST.md#jump-to-any-point-in-act-i). Keep tools behind Rust’s `playtest` feature and the editor guard. Never weaken `playtest-guard`. |
| Packaging | Follow [release checks](Unreal/RELEASING.md#build-and-check-the-game) for changes to Standalone.cpp, build rules, targets, Unreal/Build or packaging settings. Close the editor and test the actual package with `python3 -B Unreal/Tools/release.py build` on the target host. Preserve save paths and sandbox behavior. [Steam Cloud](Unreal/RELEASING.md#set-up-steam-cloud) syncs only `Cloud/heroes.json`. |
| Distribution | Release builds, release workflows and uploads require an explicit user request. Never automate them on push, PR, hook or schedule. Recheck both platforms for [Steam](https://github.com/stphung/quest-unreal/issues/22). |

## Verify and record each milestone

Required CI is the only verification gate for ordinary features, fixes and retirement of old paths. Keep hooks, required reviews and functional acceptance. The user and Majula own [release verification](https://github.com/stphung/quest-unreal/issues/210).

- Run `make check` for every change, alone on a quiet host. For C++, bridge, configuration or pin changes also close the editor, run `make check-engine` and inspect platform screenshots. GitHub has no Unreal. For models or animation run `python3 -B Unreal/Tools/check_rigs.py`. Exercise the affected path with [targeted playtests](Unreal/PLAYTEST.md#what-each-test-proves).
- When a defect escaped coverage, demonstrate a failing regression test and fix it. Keep the check list in `Unreal/Tools/verify.py`. Report platform, results, skips and limitations. For milestones, preserve [local evidence](Unreal/PLAYTEST.md#keep-the-progress-report-current) and distinguish simulations from live captures.
- Review `git diff --check`, `git diff --cached --stat` and `git status -sb`. Commit only intended sources on the authorized branch.

## Monitor every push

Assign a separate CI agent before every push, including docs and retries. Give it the repository, branch and exact SHA. Open a PR and confirm Actions started on that SHA. Verify required jobs, review feedback, logs and annotations. Missing, skipped, cancelled or superseded checks cannot prove success. Fix causes locally and recheck the latest commit. Report blocked checks explicitly.

Use squash PRs to main. Keep the required “Game logic and project assets” check enabled and in sync with the branch rule. Pin Actions to full commit SHAs. Fix failures before merging. Verify the merge on main.
