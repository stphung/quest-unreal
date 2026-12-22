# Quest in Unreal · Sunny Fields

This first Act 1 milestone covers Meadow 1/3 from the first encounter to the Field Guardian. It pauses at the unlock for Overgrown Thicket. The current review build targets macOS with the Unreal 5.9 editor, Xcode with Metal and Rust installed.

From this worktree, run `./Unreal/play.sh`. The first build also compiles the Rust dependencies and Metal shaders. If Unreal lives elsewhere, set `UE_ROOT` to the directory containing `Engine`.

| Key | Action |
| --- | --- |
| C | Inspect character, attributes, prestige requirement and equipment while the game runs |
| Space | Pause or resume |
| H | Hide or restore the HUD |
| R | Replay after defeating the Guardian |
| Escape | Close the sheet, restore the HUD or quit |

## What carries over

The Rust library owns a fresh character and the account systems in memory. Its normal 100 ms tick controls attacks, health, regeneration, equipment, XP, deaths and boss progression. The editor runtime reads snapshots through the Mac dynamic library built in `Bridge`. The character sheet shows base attributes. Armor and weapons in the scene are the knight's default costume. They do not indicate items in the equipment slots.

For comparison between reviews the hero is named Rowan, the first creature is always a Meadow Beetle and the tick and overworld spawn RNGs start from seeds 42 and 1. The terminal uses its usual random spawns. No save data is loaded or written. This sequence stays on the main path. Dungeon and fishing scenes, challenges, prestige actions and the rest of the world are outside the preview.

## Reproduce the milestone

- `cargo test --manifest-path Unreal/Bridge/Cargo.toml` runs the opening through the actual simulation.
- `./Unreal/play.sh --screenshots` steps through the same fights offscreen, captures selected poses to `Unreal/Saved/Screenshots/MacEditor` and exits. It never cooks or packages.
- `Quest.uproject` starts with the empty engine entry map. Use Play to see the scene, which is assembled at runtime. The Mac bridge must already be built.
- The checked-in material uses vertex color for albedo, UV0 for roughness and metalness and UV1.x for emission. `Tools/material.py` regenerates the asset in the editor if the graph needs changes.

## Proposed review sequence

1. **Sunny Fields** — camera, character style and readability of idle combat.
2. **The rest of Meadow** — subzone transitions, distinct bosses, drops and character progression. Review a full zone before producing the others.
3. **First prestige** — Dark Forest, fishing, dungeons, saves, offline gains and the reset decision. Check against the terminal game's pace.
4. **The ascent** — plan subsequent reviews around the original unlocks, including Haven, challenges, the Stormbreaker gate, the Deep, Ascension and the Loom through Zone 50. Keep Act 2 separate.
