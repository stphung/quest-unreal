# Quest in Unreal

QuestCore owns gameplay rules, timing, progression, rewards and saves. Unreal Engine 5.9 owns presentation, input, focus and spoiler-safe wording. Act I ends at Vessel docking. Leave Time Vault and in-game Git out.

## Start here

- From the root, run `git status -sb` and `git submodule status -- QuestCore`. Investigate unexpected changes before switching revisions. Preserve existing work and archives.
- For a new worktree, machine or missing tool, follow [quest-bootstrap](.agents/skills/quest-bootstrap/SKILL.md) through dependency, build and editor checks. Run `make setup` in Bash or Git Bash even if QuestCore is present.
- Read the issue and trace the behavior in code. Search existing implementations, assets, generators, tests, open and closed issues, and [completed audits](https://github.com/stphung/quest-unreal/issues/254). Respect holds and approvals.

## Design for Unreal from the start

Start with what the player should see, hear and control. Before choosing an implementation, use [Unreal MCP Tool Search](Unreal/BUILD.md#use-unreal-mcp) and check [Epic’s documentation](https://dev.epicgames.com/documentation/en-us/unreal-engine/) by capability. Verify support on each target against [Quest.uproject](Unreal/Quest.uproject), the [API](https://dev.epicgames.com/documentation/en-us/unreal-engine/API), installed engine or bundled plugins. A missing MCP tool alone cannot establish an engine gap.

Prefer native systems, configuration and reusable assets for every feature, fix and tool. Trace what drives the final result in play. Never override or duplicate it. Limit custom code to Quest integration or demonstrated gaps. Record the native alternative and evidence in the issue or PR.

When uncertain, test the smallest playable case and real failures. Track remaining work and migrate every applicable use unless it is on hold. Remove replaced code and state after migrating callers. Preserve regression coverage, accessibility and gameplay contracts.

## Choose and record motion

- Start with existing Quest and Unreal animations, including the Game Animation Sample. Try Unreal's IK Retargeter, blending, placement and weapon or prop constraints on both heroes in play. Use Kimodo only for a missing performance. Record which clips you checked and the gap in the issue or PR. Fix a bad fit in the shared setup instead of generating another performance for each body or outfit.
- Keep one editable source per action. Aspen on Quinn and Rowan on Manny use the same `SK_Mannequin`. Play compatible clips directly. Retarget a different source skeleton once at build time to that shared skeleton. Use the visible animation graph and Unreal IK for contacts. Do not transfer poses from a hidden rig or generate per-hero animation sets. Remove hand-authored calculations that the animation or Unreal now supplies. Preserve QuestCore timing and outcomes.
- For **every Kimodo take**, including private trials and rejected variations, [save the exact prompt and generation settings](Unreal/BUILD.md#record-kimodo-takes) beside the source tracks at export. Keep each round separate. Record an intentionally empty prompt for constraint-only runs. Never reconstruct a missing prompt. Commit only reviewed original tracks with their matching records. Keep models, credentials, Epic assets, generated Unreal packages and previews out of Git.

## Art standard for every scene

Use the [Antechamber of Echoes](Unreal/MATERIALS.md#match-the-hollow-throne) (zone 23, part 1) as the detail benchmark and the weapons as the reference for metal. Preserve each location's character, palette and symbols.

- Review the whole scene. Player feedback points to examples. Check the surrounding props, supports, fittings, buildings, terrain, foliage, water and background as carefully as the focal object. Follow shared assets through every affected scene and variant.
- Give every physical surface a [shared Unreal PBR finish](Unreal/MATERIALS.md#select-a-surface). Fix recurring problems in the library or generator. Check that grain follows the object and that roughness, normals and reflections distinguish materials under moving light. Keep intentional sky, glow and effects separate. Document exceptions.
- Model depth where light or silhouette reveals it. Round curved edges until unintended facets disappear. Recess inlays, fit bands to columns and carry trim across cloth folds. Check that metal catches light, fabric drapes, and water moves and reflects at the right scale.
- Compare matched Unreal shots at gameplay distance and close up, then inspect motion on Smooth. Check readability and frame cost. Use Unreal Data Validation for assets and automated tests plus [`survey`](Unreal/MATERIALS.md#find-surfaces-that-are-still-plain-paint) for live assignments. Inspect the rendered result even when all checks pass.

## Before you edit

| Task | Start with |
| --- | --- |
| Editor | [Connect and verify the worktree](Unreal/BUILD.md#use-unreal-mcp). Reserve 8000 for the user. Use a free port for your own editor. [Quit it](Unreal/BUILD.md#quit-your-editor) before you end your turn, even if the task failed. Leave other people’s editors open. |
| Bridge, frame or pin | [Run the upstream trial](Unreal/Bridge/AGENTS.md) first. Report drift. Review pin changes separately. Get human agreement for balance or save changes. |
| UI, scenes, motion, effects, finale or test tools | [Task checks](Unreal/PLAYTEST.md#checks-by-task). Capture before visual migrations. |
| Assets or builds | [Edit sources and generators](Unreal/BUILD.md#where-each-asset-comes-from). Close the editor before `./Unreal/play.sh --build`. |
| Packaging or distribution | [Unreal release builds, workflows and uploads](Unreal/RELEASING.md#build-and-check-the-game) require an explicit request. Never trigger them on push, PR, hook or schedule. Terminal Quest publishes automatically on merge to main. Let that workflow run without separate approval. |

Test with isolated accounts. Never reset, overwrite or commit personal saves (`Unreal/Saved/QuestProfiles`, `~/.quest`), clear Saved or run a blanket clean. Only the ordinary launcher sets `QUEST_PERSONAL_SAVE`. Preserve [import sources](Unreal/IMPORTING.md).

## Build, test and release

Everything that needs Unreal runs on our own computers. GitHub Actions has no Unreal and runs only the core checks. Never register a self-hosted runner while the repository is public. A fork’s pull request could run code on it.

Close the editor first, and run one of these at a time from the root.

| When | Run |
| --- | --- |
| First build in a worktree, or after art or C++ changes | `./Unreal/play.sh --build` |
| After each engine edit, and before pushing one | `make smoke` |
| Before a pull request that changes the engine, and before a release | `make check-engine` |
| Only when the user asks for a release | `make release`, on a Mac for Mac and on a Windows PC for Windows |

- **Smoke** compiles the game and plays a disposable hero offscreen. It needs the art from the first build. Inspect both `Live-Field.png` and `Live-Panel.png` in `Unreal/Saved/Screenshots` after a pass. On failure, preserve the run folder named in the log and diagnose the binding, render fallback or image region before retrying.
- **Blocked push.** Pre-push needs a passing smoke test for the exact engine files being pushed. Run `make smoke` and push again. Never use `--no-verify`.
- **Incremental art.** Use `python3 -B Unreal/Tools/build_art.py --plan` to investigate unexpected work. Let `./Unreal/play.sh --build` select affected models. For a targeted retry after compilation, use [a named rebuild](Unreal/BUILD.md#local-files) and check the resulting packages. Reserve a full rebuild for a deliberate clean comparison.
- **Long builds.** A cold art build can take tens of minutes. Run one build in the background and read its real exit status. Let the build [choose workers for this host](Unreal/BUILD.md#choose-art-workers). Check `python3 -B Unreal/Tools/build_art.py --workers` in the same environment before tuning. If memory is tight, lower `QUEST_BLENDER_JOBS` for generation or `QUEST_IMPORTERS` for Unreal import. Check the active stage before retrying.
- **Releases.** Follow [the release steps](Unreal/RELEASING.md#release-to-steam-step-by-step) in order. The user signs in to Steam and runs every upload.

## Verify and deliver

Run `make check` alone on a quiet host for every change. For C++, bridge, configuration or pin changes, close the editor, run `make check-engine` and inspect platform screenshots. Exercise the [affected path](Unreal/PLAYTEST.md#what-each-test-proves). Report platform, results, skips and limits.

Follow the [issue, regression and PR rules](Unreal/BUILD.md#deliver-a-change) through verified merge, including documentation. Keep evidence in the issue or PR. Update existing guides for lasting rules.
