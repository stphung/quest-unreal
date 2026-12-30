# Working on Quest in Unreal

## Start here

1. Work from the repository root. Check `git status -sb` and `git submodule status -- QuestCore`. Inspect unexpected changes before switching revisions. Preserve existing work, saves and local archives.
2. On a new machine or worktree, follow [quest-bootstrap](.agents/skills/quest-bootstrap/SKILL.md). Run `make setup` even with QuestCore present. It installs hooks and fixes Windows line endings. Use Bash or Git Bash.
3. Read the relevant [GitHub issue](https://github.com/stphung/quest-unreal/issues) and trace the behavior in code. Open only the guide section for the task. Keep current decisions and evidence in the issue or PR. Update an existing guide when a lasting rule changes. Avoid duplicating instructions or adding a document for each investigation.

## Work in the editor through Unreal MCP

Prefer [Epic’s Unreal MCP](https://dev.epicgames.com/documentation/unreal-engine/unreal-mcp-in-unreal-editor) for live editor inspection, edits and verification. Keep reproducible changes in the source assets and generators. Run the required checks and playtests below.

1. Give every editor [its own port](Unreal/BUILD.md#run-more-than-one-editor). Port 8000 belongs to the person at the computer. An agent that opens an editor picks a free port, connects to that one and closes only that one.
2. Open this worktree’s `Unreal/Quest.uproject` in UE 5.9. In **Edit > Plugins**, verify **Unreal MCP** (`ModelContextProtocol`) and **All Toolsets** (`AllToolsets`) are enabled. Enable any missing selection and restart the editor if prompted.
3. Under **Editor Preferences > Agentic Workflows > Model Context Protocol**, turn on **Auto Start Server** and **Enable Tool Search**. Use **Generate Client Config** for Claude Code (`.mcp.json`) and Codex (`.codex/config.toml`). Merge only the Unreal entry into the config each client reads from the repository root. Preserve existing settings, use the editor’s actual loopback URL and keep local configs out of Git.
4. After opening or restarting Quest, reconnect the active client, list tools and make a read-only call to confirm the project path matches this worktree before editing. Verify the result in the editor. If MCP is unavailable or lacks a tool, report the gap and use the existing project scripts or native editor tools.

## Design for Unreal from the start

**Reuse first, for every feature, fix, asset and tool.** Use as much supported, native Unreal Engine 5.9 functionality as possible and keep custom infrastructure to a minimum. Ask **How would we build this today in a new Unreal project?** Start with what the player should see, hear and control, the facts QuestCore supplies, and the behavior that must remain correct. Treat existing code, poses and screenshots as evidence. They do not dictate the architecture or require an exact copy.

1. **Search the project.** Before creating anything, look for an existing implementation, asset, generator, test or decision to reuse. Do not extend a custom path that Unreal should replace. Check open and closed issues and the [roadmap](https://github.com/stphung/quest-unreal/issues/254), which holds the finished audits. Build on them instead of repeating them, and research what they did not cover.
2. **Search Unreal.** Before choosing an implementation, use Unreal MCP Tool Search to find how Unreal handles the capability. Use `list_toolsets` to find relevant systems, `describe_toolsets` to see what they can do and `describe_tools` to inspect promising tools. Use `call_tool` for read-only inspection of existing assets or settings when helpful.

   A missing MCP tool does not prove an engine gap. Research the capability in [Epic’s documentation](https://dev.epicgames.com/documentation/en-us/unreal-engine/). Match [Quest.uproject](Unreal/Quest.uproject) and verify support in the [API reference](https://dev.epicgames.com/documentation/en-us/unreal-engine/API), installed engine or bundled plugins on every target platform.
3. **Prefer native parts.** Choose engine systems, configuration, composition, reusable assets, material instances and parameters over bespoke code.
4. **Give one system the final behavior.** Let the engine own it from input to the visible or audible result, and trace what drives that result in normal play. Never override or duplicate an Unreal system. For example, replacing knee math with an engine call still leaves a custom animation system if game code writes the final pose over the animation graph.
5. **Justify custom code.** Limit it to necessary Quest integration and demonstrated engine gaps. In the issue or PR, name the native alternative and the evidence that it was insufficient.
6. **Finish the rollout.** When uncertain, try the smallest playable case with the native path in control. Verify the player outcome and real failure cases. A working prototype is only the first step. Continue in working steps through every applicable use across the game that is not on hold, and track what remains.
7. **Remove what was replaced.** Once its callers have moved, delete the superseded code and duplicate state. Preserve regression coverage, saves, original art, accessibility, gameplay contracts, existing approvals and creative holds.

QuestCore keeps [gameplay rules, timing, progression, rewards and saves](#ownership-and-scope). Reuse never moves them into Unreal.

- **Particles.** Use Niagara for all new and existing particle effects. Keep gameplay timing and deterministic cues in Quest, simulate in Niagara and rebuild assets from source.
- **Visual changes.** Preserve original painterly art, readability and gameplay. For [migrations](https://github.com/stphung/quest-unreal/issues/254), capture before editing. Compare private clips at gameplay scale with matching state, camera, lighting, preset and timing. Inspect transitions and close-ups. Fix regressions, get approval for intentional changes and document rollback. Claim savings only from comparable measurements.
- **Motion.** Let the animation graph drive the visible character. Use native playback, retargeting, blending and foot placement where applicable. Share one action across Aspen and Rowan. Judge balance, weight transfer, foot plants, grip, impact timing, gear clearance and recovery on both. Legacy poses are diagnostic. A more natural motion can differ. Verify custom Blender rigs, rest pose, scale, weights and attachments after re-export and reimport. Use the [walking guide](Unreal/WALKING.md) to find existing constraints and checks.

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

The PR author owns CI through verified merge, including documentation and retries. Push the scoped branch and open or update the linked PR without waiting for a coordinator or a separate monitor. Confirm Actions started on the pushed commit. Watch checks and reviews in the owning thread where supported. If only the parent can receive events, send it the PR URL and commit after pushing. The parent relays pending events to the author. The author verifies required jobs, reviews, logs and annotations on the latest revision, fixes failures and resolves conflicts. Missing, skipped, cancelled or superseded checks cannot prove success. Recheck after each push and report actual blockers.

Use squash PRs to main. Keep the required “Game logic and project assets” check enabled and in sync with the branch rule. Pin Actions to full commit SHAs. Once acceptance criteria, required checks and reviews pass, merge and verify the tested change on remote main. Record the tested commit, PR and merge commit.
