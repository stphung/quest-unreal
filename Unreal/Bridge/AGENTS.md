# The seam between Quest and Unreal

Rust returns a JSON frame. C++ presents it. Run `python3 -B Unreal/Tools/upstream.py trial` before bridge work and report drift. Read only the relevant section below.

## Trace a gameplay fact

Find the deciding QuestCore function and inspect the pinned frame.

- **Already present.** Read the structured value. For display and interaction, [check Unreal first](../../AGENTS.md#design-for-unreal-from-the-start). Keep skeletons, sockets and IK targets in Unreal.
- **Missing from the frame.** Call Quest’s query in the Rust view and [change the frame](#change-the-frame). Never parse display text, duplicate a rule or mutate a save to predict an outcome.
- **Missing from Quest.** Link a [Quest issue](https://github.com/stphung/quest/issues), implement and test there first, then [move the pin](#move-the-questcore-pin) separately. Register unavoidable legacy copies in `MIRRORS`.

Name the source function in review. Compare the snapshot with Quest below, at and above thresholds. Test missing data, detours and resets. For [Journey](src/journey_tests.rs), show the immediate blocker even during a detour. If unknown, show the location without guessing.

## Change the frame

Generated files are reviewed diffs. Never edit them by hand. `frame.contract` describes fields, types and compared words. `upstream.lock` tracks compiled and mirrored Quest code. Changes to `rules.golden` or `saves.golden` require human agreement.

1. Change the Rust view. Exercise new states with a real session in [stages.rs](src/contract/stages.rs). Register compared words in [words.rs](src/contract/words.rs).
2. Investigate unexpected shapes before accepting. Run `python3 -B Unreal/Tools/contract.py accept`. Review the contract and [header](../Source/Quest/QuestContract.h). Update affected readers until `contract.py check` passes.
3. Ship both sides together. Run the [engine checks](../../AGENTS.md#verify-and-record-each-milestone), stage new cases for replay and inspect screenshots.

## Read the frame in C++

Use literal field names or register computed names in `COMPUTED`. Add panel readers to `SCOPES`. Use `Try` for optional or nullable values and double for `long` or `number` to avoid truncation. Find unused fields with `python3 -B Unreal/Tools/contract.py unread`.

## Change an export

Expose only [supported types](../Tools/bridge.py) in `src/lib.rs`. Regenerate C++ declarations with `contract.py accept`. Python uses `bridge.load()`. Wrap every session call in `guarded` to contain panics before they reach saves or the editor.

## Move the QuestCore pin

1. Review the trial against Quest main. Report changes to compiled blocks, copies, modules and dependencies. Rerun after a failed build to include tests.
2. Show everything under NEEDS A PERSON and wait for explicit agreement on balance and saves.
3. Inspect `git -C QuestCore log -p OLD..NEW` for [coverage gaps](#what-no-check-sees-in-a-new-quest).
4. Check out the target revision in QuestCore. Avoid `git submodule update` during a bump. Adapt the bridge until only lock and golden tests fail under `cargo test --locked`.
5. Run `QUEST_BLESS=1 cargo test --locked --manifest-path Unreal/Bridge/Cargo.toml upstream`. Review the lock, [update the frame](#change-the-frame) and commit QuestCore with the bridge changes.
6. Only after approval, use `QUEST_BLESS=rules,saves` with the `golden` filter. Commit those diffs separately.
7. Run `make check` and the [long playtests](../PLAYTEST.md#run-the-long-playtests-alone) separately.

### What no check sees in a new Quest

Match every enum case explicitly and render new cases in C++. Test older heroes that violate new limits without locking out their account. Check [MIRRORS](src/upstream.rs) for unregistered copies the lock would miss.
