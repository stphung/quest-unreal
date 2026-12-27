---
name: quest-bootstrap
description: Set up or diagnose a development machine, clone or worktree for Quest (Rust), Quest Unreal, or both. Use for first builds, missing tools, and verifying a fresh environment on Ubuntu, macOS or Windows.
---

# Bootstrap Quest development

Work in Bash or Git Bash. Resolve the guide links relative to this skill directory. Read each checkout's own `AGENTS.md` before changing it. Start with the requested project. A general setup for both uses two independent checkouts.

## Locate the right sources

Run `git rev-parse --show-toplevel`, `git status -sb` and `git worktree list` in each existing repository. Identify Quest by its root `Cargo.toml` and Quest Unreal by `Unreal/Quest.uproject`. Preserve the user's branch and changes. Look for sibling checkouts beside the main worktree as well as the current directory. When cloning, run only the missing command from a parent directory with a free destination.

```bash
git clone --depth 1 https://github.com/stphung/quest.git quest
git clone --depth 1 https://github.com/stphung/quest-unreal.git quest-unreal
```

- `quest` owns the Rust game, rules and terminal UI. Use a feature worktree for changes there.
- `quest-unreal` owns the presentation, bridge and editor tools. Its `QuestCore` submodule supplies a reviewed revision of Quest. Keep standalone Rust development and its hooks outside that submodule. A newer upstream revision can require bridge and save review.

Check Git, Make, Python 3, rustup, Cargo, a C++ toolchain, Node.js and npm where needed. Use each repository's toolchain settings from its own root. Check Git author and GitHub access only where commits or publishing are intended. Never print credentials.

## Prepare the Rust game

From the **standalone Quest root**, read the development section of `README.md` and the setup target in `Makefile`. Check for a custom `core.hooksPath` before replacing it. Run the following in order.

```bash
make setup
git config --get core.hooksPath
openspec --version
cargo check --all-targets
```

Setup configures `scripts/hooks` and can install the pinned OpenSpec CLI via npm. It can finish even if that install fails. Compare the version with `OPENSPEC_VERSION` and use `openspec/README.md` for recovery. On a Unix machine without a writable npm prefix, use `npm_config_prefix="$HOME/.local" make setup` with `$HOME/.local/bin` on `PATH`.

Use `cargo build` when an executable is needed. Follow the affected specs and targeted tests in Quest's guide, then `make check` before a push. Check its list of skips. `make check-full` installs missing check tools under `target/check-tools`. For gameplay tests use an isolated `QUEST_DIR` and Quest's fixture instructions. Leave the user's `~/.quest` alone.

## Prepare Quest Unreal

From the **Quest Unreal root**, inspect `git submodule status -- QuestCore`. If initialized, check `git -C QuestCore status -sb` and compare its HEAD with `git rev-parse :QuestCore`. Investigate a mismatch or edits before switching anything. Run `make setup` in every new worktree, including when QuestCore is present. It loads a missing pin, configures `.githooks` and checks the Windows line endings.

1. Follow `make doctor` and [the build guide](../../../Unreal/BUILD.md) for missing tools. Without Make use `python3 -B Unreal/Tools/verify.py setup` or `doctor` (`py -3` on Windows). Install the toolchain pinned in `rust-toolchain.toml` with `rustup toolchain install`. Run `make check` alone. This verifies the bridge and project inputs without needing Unreal or Blender.
2. For editor work, reuse an existing engine and Blender first. See [Ubuntu](../../../Unreal/BUILD.md#set-up-ubuntu) or [Windows](../../../Unreal/BUILD.md#set-up-a-windows-pc). On a Mac check `xcodebuild -showComponent MetalToolchain` and install it with `xcodebuild -downloadComponent MetalToolchain` if missing. Set `UE_ROOT` to the folder containing `Engine` and `BLENDER` to the executable when discovery fails. Request the matching Epic download only if needed. Keep signed URLs out of logs.
3. Close the editor before building. Run `./Unreal/play.sh --build`, then `python3 -B Unreal/Tools/check_project.py --built`, then `make check-engine`. Missing generated art on a fresh worktree is expected. Check `Unreal/Saved/SourceBuild` for progress, `Unreal/Saved/Checks` for errors and the platform's editor screenshots under `Unreal/Saved/Screenshots`. Use [offscreen playtests](../../../Unreal/PLAYTEST.md) with disposable saves. Leave `QUEST_PERSONAL_SAVE` to the launcher and preserve `Unreal/Saved/QuestProfiles`.
4. Before bridge or pin work, read [the seam guide](../../../Unreal/Bridge/AGENTS.md), run `python3 -B Unreal/Tools/upstream.py trial` and report the result. Keep any proposed pin update in its own review.

Report the checkout paths and revisions, platform, tools detected, checks run, skips and exact blockers. Distinguish Rust checks, editor compilation and a live offscreen session. Setup alone does not authorize publishing, packaging or moving the pin.
