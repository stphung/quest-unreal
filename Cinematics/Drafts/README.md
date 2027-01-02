# Source of scenes that are not in the game yet

These files were written for Act I scenes and never reached a branch. They are kept here so that the scenes can be moved into the game ([#115](https://github.com/stphung/quest-unreal/issues/115), [#340](https://github.com/stphung/quest-unreal/issues/340)). Nothing here is compiled. Delete a folder once its scenes play on main.

Everything draws live in Unreal. There are no recordings here.

| Folder | Scenes | Starts from |
| --- | --- | --- |
| `departure` | The Vessel departs, live, with its score and the Vessel | The model in #86. The patches name `4d7fe76`, a commit that was never pushed |
| `ascensions` | The full flights II, III, VII, VIII and IX, with the parts they share | #74, `b8d9d50`. `shared-set.patch` moves the lake out of the first flight. III, VII and VIII also use `FirstAscension.cpp.patch` |
| `storm` | The Storm Leviathan with its boat and tackle, and Storm’s End | #84, `bc1a114`. The patch holds the sculpts, sea and storm materials |
| `ending` | The offer at the end of Act I and the pulse of a Power Core | #85, `e203fb3` |

Fetch a starting point with `git fetch origin pull/<number>/head`.

**Before you port one.** The files are older than main’s heroes, walk, hands, materials and lighting. Take the staging, timing, sets and sound, and use what main has for the rest. Ascensions II and IX were never checked in Unreal in this form.

**Not here.** No source was found for the Stormbreaker forge, Ascensions IV, V, VI and X, or Chrono Surge. They are designed again. `Ascensions.md` has the shot lists.
