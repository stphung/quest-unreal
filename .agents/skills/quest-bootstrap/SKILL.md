---
name: quest-bootstrap
description: Install missing dependencies, build and verify Quest Unreal and its editor tools, or set up the standalone Rust game alongside it.
---

# Bootstrap Quest development

Use Bash or Git Bash. Read each checkout’s own `AGENTS.md`. Start with the requested project. Use two independent checkouts when setting up both.

## Locate the sources

Run `git rev-parse --show-toplevel`, `git status -sb` and `git worktree list`. Check beside the main checkout for siblings. Clone only missing repositories into unused paths.

```bash
git clone --depth 1 https://github.com/stphung/quest-unreal.git quest-unreal
git clone --depth 1 https://github.com/stphung/quest.git quest
```

- **Quest** contains the root `Cargo.toml`. Follow its [standalone bootstrap](https://github.com/stphung/quest/blob/main/.agents/skills/quest-bootstrap/SKILL.md) from that checkout. For older revisions use the development section of its README and Makefile. Keep Rust development and hooks out of Unreal’s pinned submodule.
- **Quest Unreal** contains `Unreal/Quest.uproject`. From its root, run `git submodule status -- QuestCore`. If initialized, check `git -C QuestCore status -sb` and compare HEAD to `git rev-parse :QuestCore`. Investigate drift or edits before switching revisions. Preserve work and saves.

## Prepare Quest Unreal

1. Reuse installed tools. Install missing prerequisites for [Mac](../../../Unreal/BUILD.md#set-up-a-mac), [Windows](../../../Unreal/BUILD.md#set-up-a-windows-pc) or [Ubuntu](../../../Unreal/BUILD.md#set-up-ubuntu). Start with Git, Make, Python 3.9+, a C++ toolchain and [rustup](https://rustup.rs/). Use Node.js where the platform lacks a JavaScript runtime.
2. Run the commands below in every new worktree. Check for custom hooks first. Setup initializes a missing pin, configures hooks, repairs Windows line endings and runs diagnostics. Fix each required gap and rerun `make doctor`. Without Make, use `python3 -B Unreal/Tools/verify.py setup` or `doctor` (`py -3` on Windows).

```bash
rustup toolchain install
make setup
make doctor
make check
```

Run checks alone. Core checks need neither Unreal nor Blender. For bridge work follow the [upstream trial](../../../Unreal/Bridge/AGENTS.md). Keep pin updates separate.

## Build and connect the editor

1. Install Unreal Engine 5.9 and Blender 5.3.1 if absent. Set `UE_ROOT` to the directory containing `Engine` and `BLENDER` to the executable if discovery fails. Check the engine section of `make doctor` even when it exits successfully. Missing art is expected before the first build.
2. With the editor closed, run the [build](../../../Unreal/BUILD.md#building-act-i-from-source), `make smoke`, then `make check-engine`. Run one at a time. Let the build [choose art workers](../../../Unreal/BUILD.md#choose-art-workers) on each host. Check `python3 -B Unreal/Tools/build_art.py --workers` before lowering a memory-limited stage. For the GPU used to bake scenery, check `Deep lighting` in `Unreal/Saved/SourceBuild/Deep.log` after generation. For when to use each command, see [the command table](../../../AGENTS.md#build-test-and-release). Inspect `Unreal/Saved/Checks` and platform images under `Unreal/Saved/Screenshots`. Use [isolated playtests](../../../Unreal/PLAYTEST.md) and leave personal profiles and `QUEST_PERSONAL_SAVE` alone.
3. [Launch on a free port](../../../Unreal/BUILD.md#run-more-than-one-editor). Follow [Unreal MCP setup](../../../Unreal/BUILD.md#use-unreal-mcp) to enable **Unreal MCP**, **All Toolsets**, **Auto Start Server** and **Enable Tool Search**. Configure Claude Code and Codex locally. After any restart reconnect, list toolsets and confirm `/Game/` resolves to this checkout before editing. [Quit the editor](../../../Unreal/BUILD.md#quit-your-editor) when setup is verified, unless the user wants it open.

Report checkout paths and revisions, platform, missing tools, checks, skips and blockers. Distinguish a build, live session and MCP verification. Check Git author and GitHub access only for publishing work. Never print credentials or signed URLs. Setup alone does not authorize releases, uploads or pin changes.
