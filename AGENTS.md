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

## Before you edit

| Task | Start with |
| --- | --- |
| Editor | [Connect and verify the worktree](Unreal/BUILD.md#use-unreal-mcp). Reserve 8000 for the user. Use a free port for your own editor. Close only that one. |
| Bridge, frame or pin | [Run the upstream trial](Unreal/Bridge/AGENTS.md) first. Report drift. Review pin changes separately. Get human agreement for balance or save changes. |
| UI, scenes, motion, effects, finale or test tools | [Task checks](Unreal/PLAYTEST.md#checks-by-task). Capture before visual migrations. |
| Assets or builds | [Edit sources and generators](Unreal/BUILD.md#where-each-asset-comes-from). Close the editor before `./Unreal/play.sh --build`. |
| Packaging or distribution | [Unreal release builds, workflows and uploads](Unreal/RELEASING.md#build-and-check-the-game) require an explicit request. Never trigger them on push, PR, hook or schedule. Terminal Quest publishes automatically on merge to main. Let that workflow run without separate approval. |

Test with isolated accounts. Never reset, overwrite or commit personal saves (`Unreal/Saved/QuestProfiles`, `~/.quest`), clear Saved or run a blanket clean. Only the ordinary launcher sets `QUEST_PERSONAL_SAVE`. Preserve [import sources](Unreal/IMPORTING.md).

## Verify and deliver

Run `make check` alone on a quiet host for every change. For C++, bridge, configuration or pin changes, close the editor, run `make check-engine` and inspect platform screenshots. Exercise the [affected path](Unreal/PLAYTEST.md#what-each-test-proves). Report platform, results, skips and limits.

Follow the [issue, regression and PR rules](Unreal/BUILD.md#deliver-a-change) through verified merge, including documentation. Keep evidence in the issue or PR. Update existing guides for lasting rules.
