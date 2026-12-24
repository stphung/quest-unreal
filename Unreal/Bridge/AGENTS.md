# The seam between Quest and Unreal

Quest's rules run in Rust. Each call into the bridge returns one JSON frame, and C++ draws it. The seam has three written parts, and `make check` holds the code to each of them.

| Part | Holds | A person must agree to a change |
| --- | --- | --- |
| [frame.contract](frame.contract) | Every field of the frame, its type, and each word that C++ compares | No |
| [upstream.lock](upstream.lock) | Every Quest block that `build.rs` compiles or the bridge copies by hand, at the reviewed pin | No |
| [rules.golden](rules.golden), [saves.golden](saves.golden) | Quest's balance figures and save fields | Yes |

Commands write all four files and [QuestContract.h](../Source/Quest/QuestContract.h). Review their diffs. Never edit them by hand.

## Change the frame

1. Change the view in `src`. For a screen or state that the tests don't already reach, stage it in [stages.rs](src/contract/stages.rs) by driving a real session. Add any new word that C++ will compare to [words.rs](src/contract/words.rs).
2. Run `python3 -B Unreal/Tools/contract.py accept`. It describes the frames of the whole test suite from nothing, so a renamed field disappears. It then lists every C++ read that no longer works.
3. Update each C++ read it names until `contract.py check` passes. The diff of `frame.contract` must show only the change you meant.
4. Run `make check-engine`. Unreal refuses a library with another contract, so the two sides ship together. The `replay` check draws one real frame of every shape.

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

GitHub opens an issue called “Bring in the latest Quest” when the pin falls behind, and closes it when the pin catches up.

1. Run `python3 -B Unreal/Tools/upstream.py trial`. It builds the bridge against Quest's latest main in a temporary copy and lists every compiled block, copy, dependency and module that changed.
2. Show a person everything under NEEDS A PERSON, which covers balance and save files. Wait for their agreement.
3. Check out the revision in QuestCore. Adapt the bridge until `cargo test --locked` reports only the lock and the golden files. During a bump, `git submodule update` would restore the old pin.
4. Accept the lock with `QUEST_BLESS=1 cargo test --locked --manifest-path Unreal/Bridge/Cargo.toml upstream`. After the agreement in step 2, accept the figures with `QUEST_BLESS=rules` or `QUEST_BLESS=saves` and the `golden` filter.
5. Accept the frame as above. Stage QuestCore with the bridge changes, run `make check`, and commit them together.

A new copy of Quest logic in the bridge must join `MIRRORS` in [upstream.rs](src/upstream.rs). The lock cannot see a copy that nobody listed.
