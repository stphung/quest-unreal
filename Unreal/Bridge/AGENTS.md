# The seam between Quest and Unreal

Quest's rules run in Rust. Each call into the bridge returns one JSON frame, and C++ draws it. The seam has three written parts, and `make check` holds the code to each of them.

| Part | Holds | A person must agree to a change |
| --- | --- | --- |
| [frame.contract](frame.contract) | Every field of the frame, its type, and each word that C++ compares | No |
| [upstream.lock](upstream.lock) | Every Quest block that `build.rs` compiles or the bridge copies by hand, at the reviewed pin | No |
| [rules.golden](rules.golden), [saves.golden](saves.golden) | Quest's balance figures and save fields | Yes |

Commands write all four files and [QuestContract.h](../Source/Quest/QuestContract.h). Review their diffs. Never edit them by hand.

## Keep presentation in Unreal

When the frame already supplies the gameplay fact, follow [the presentation guide](../../AGENTS.md#prefer-unreal-for-presentation) before adding bridge fields. For example, Rust determines which helmet is equipped. The Unreal client chooses how it looks and where it attaches. Keep bone names, socket offsets and IK targets out of the gameplay contract.

## Trace a gameplay fact

Before coding, find the QuestCore function that decides each result. Check what the pin already answers and what the frame carries. [Issue #150](https://github.com/stphung/quest-unreal/issues/150) tracks answers duplicated in the bridge.

- **Only the screen lacks the answer.** Read the structured field if it exists. Otherwise call Quest's query in the Rust view and [change the frame](#change-the-frame) to pass the values. Never parse display text, copy constants or rebuild a gate in C++. Never spend, reset or otherwise change the game to find out what would happen.
- **Quest needs a new rule, a rule change or a reusable query.** Link an issue in [Quest](https://github.com/stphung/quest/issues) and implement and test the change there first. Then [move the pin](#move-the-questcore-pin) in its own reviewed pull request before using the answer here. Keep unavoidable legacy copies in [`MIRRORS`](src/upstream.rs).

In [Journey](src/journal.rs), `zone_gate_hint` can describe a distant prestige requirement while `Session::frontier` finds the road ahead open. For the [Journal proposal](https://github.com/stphung/quest-unreal/issues/180), keep the immediate objective visible even during a fishing detour. Lead with the requirement only when it blocks progress. If the objective is unknown, show the current location without guessing what comes next.

### Review a pull request that displays gameplay facts

- Name the source function and the layer that changed. Check for duplicated rules.
- Compare the snapshot with Quest for the same state just below, at and above a threshold. Test missing data and relevant detours or resets. See the [Journey tests](src/journey_tests.rs).
- Review the contract diff for frame changes and the [engine checks and screenshots](../../AGENTS.md#verify-and-record-each-milestone) for bridge, pin or C++ changes.

## Change the frame

1. Change the view in `src`. For a screen or state that the tests don't already reach, stage it in [stages.rs](src/contract/stages.rs) by driving a real session. Add any new word that C++ will compare to [words.rs](src/contract/words.rs).
2. Run `python3 -B Unreal/Tools/contract.py accept`. It describes the frames of the whole test suite from nothing, so a renamed field disappears. It then lists every C++ read that no longer works.
3. Update each C++ read it names until `contract.py check` passes. The diff of `frame.contract` must show only the change you meant.
4. Run `make check-engine`. Unreal refuses a library with another contract, so the two sides ship together. The `replay` check draws a real frame of every shape, and of every word in `words.rs` that a test renders. So give a new Quest state a quick test, then look at its screenshot.

A test that fails with “This frame breaks frame.contract” found a shape that nobody wrote down. Find out why it appeared before accepting it.

## Read the frame in C++

- Name each field with a literal, so that `contract.py` can see it. A computed name needs an entry in `COMPUTED`.
- Use a `Try` accessor for a field marked `?` or `null`. A plain `Get` returns an empty value and only logs a warning.
- A new source file that reads one panel needs an entry in `SCOPES`. Without it, a field of any panel passes.
- Read a `long` or `number` as a double. `GetIntegerField` cuts it off without a warning.
- `python3 -B Unreal/Tools/contract.py unread` lists what Rust sends and C++ ignores.

## Change an export

Exports in `src/lib.rs` pass only the types listed in [bridge.py](../Tools/bridge.py). `contract.py accept` writes their C++ types. Python tools get theirs from `bridge.load()`, which also builds the library first. Run every session call through `guarded`, so that a panic reports a reason and never reaches a save or the editor.

## Move the QuestCore pin

1. Run `python3 -B Unreal/Tools/upstream.py trial`. It builds the bridge against Quest's latest main in a temporary copy and lists every compiled block, copy, dependency and module that changed, with the changed lines.
2. Show a person everything under NEEDS A PERSON, which covers balance and save files. Wait for their agreement.
3. Read each commit with `git -C QuestCore log -p OLD..NEW`. Look for [what no check sees](#what-no-check-sees-in-a-new-quest).
4. Check out the revision in QuestCore. Adapt the bridge until `cargo test --locked` reports only the lock and the golden files. During a bump, `git submodule update` would restore the old pin. If the trial's build failed, run the trial again, because it had to leave the tests out.
5. Accept the lock with `QUEST_BLESS=1 cargo test --locked --manifest-path Unreal/Bridge/Cargo.toml upstream`. Accept the frame as above. Stage QuestCore with the bridge changes and commit them together.
6. After the agreement in step 2, accept the figures with `QUEST_BLESS=rules,saves` and the `golden` filter. Give them a commit of their own, so that its diff is the list of what changes for players.
7. Run `make check`, then the [long playtests](../PLAYTEST.md#run-the-long-playtests-alone), which no check includes.

### What no check sees in a new Quest

- **Text for whatever is left over.** An `else` or a `_` in a view keeps its old words when Quest adds a case. Match Quest's enum in full, so that a new case stops the build. Then draw that case in C++, where an unknown word falls through without an error.
- **A new rule for old saves.** Quest checks a name or a limit when something is created. Try a hero that already breaks the new rule. It must not lock the other heroes in the account.
- **A copy that nobody listed.** Every copy of Quest logic in the bridge must be in `MIRRORS` in [upstream.rs](src/upstream.rs), or the lock cannot see it change. Add each new copy, and any that you find missing.
