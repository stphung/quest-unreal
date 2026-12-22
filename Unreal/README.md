# Quest in Unreal · Act 1 playtest

Run `./Unreal/play.sh` from the repository root on macOS. You need the Unreal Engine 5.9 editor, Xcode with Metal and Rust. Set `UE_ROOT` to the folder containing `Engine` if Unreal lives outside `/Users/Shared/Epic Games/UE_5.9`. The script builds the Rust library and QuestEditor, then opens a 1600 × 900 game window. The first run compiles dependencies and shaders.

Normal play saves one character named Rowan and account progress in `Unreal/Saved/QuestProfiles`. This is a separate profile with offline progress. Back up that folder before clearing Unreal's generated files. All the review commands below use temporary sessions. The editor opens an empty entry map and assembles the scene on Play.

## Controls

| Key | Action |
| --- | --- |
| C | Inspect stats, equipment and the next prestige tier |
| F2 | Toggle the HUD |
| Space | Pause or resume in the field |
| A | Achievements |
| Tab, P | Challenge selection and prestige when available |
| H, S, G | Haven, Soulforge and Stormglass after discovery |
| D, U, L | The Deep, Ascension and the Loom when available |
| Escape | Leave a panel, restore the play view or use Quest's exit prompt |

Follow the prompts inside a panel. The original Quest input handlers take over there. Combat, fishing and dungeon exploration run automatically.

## What is in this milestone

- The original game drives the run through Act 1. The 50 zones use shared environment families with subzone and palette variations. Several enemy types also share models. The hero, boar and hare have Blender armatures. Other enemies currently use procedural meshes and whole-body movement.
- The seven equipment slots drive the costume and weapon. The combat lane, character sheet, fishing view and dungeon map use Unreal graphics. Additional systems and challenges use the original colored text layouts rendered in Unreal. Some symbols have simplified fallbacks.
- The camera follows the hero between areas. Travel uses two moving sets of scenery, a matching patch of road, a pier or an arch, and a lighting blend. Dungeon doors lift between rooms. A defeated creature recoils and disperses. A surviving enemy stays behind on retreat. A new encounter can reuse the same species without reusing its predecessor's pose.
- This is an uncooked editor playtest. There is no character picker, Time Vault, cloud sync, updater, packaged distribution or Act 2.

## How it stays in sync

`Bridge/Presentation` compiles the original Rust modules, including the terminal's input and drawing code. A few routines still live inside the terminal executable. `Bridge/build.rs` extracts the relevant sections for loading, offline updates, discovery prompts, forge resolution and milestone saves. If the terminal loop moves, review those boundaries and the wrapper dependencies before rebuilding.

The Mac bridge owns the session. Unreal reads JSON from it and schedules ticks using Quest's own interval. Rust owns spawning, loot, damage, discoveries, prestige and progression. Travel duration, gait and prop placement are local to the renderer. They never advance or block the simulation or draw from the gameplay random stream.

## Reproduce a review

Run these commands at the root of the worktree. The capture commands also require Python 3.

```sh
./Unreal/play.sh --check
./Unreal/play.sh --screenshots
./Unreal/play.sh --motion
./Unreal/play.sh --journey Handoff
```

The live check opens and closes Achievements. The other commands record Rust snapshots in `Unreal/Saved/ArtReview` and replay them offscreen. For a journey, choose `Handoff`, `Trail`, `Pond`, `Return`, `Entrance`, `Room` or `Escape`. Recordings vary with the game. Each journey capture regenerates the set of recordings. Images go to `Unreal/Saved/Screenshots/MacEditor`. Motion frames are sampled at 30 fps.

```sh
cargo build --locked --manifest-path Unreal/Bridge/Cargo.toml
cargo test --locked --manifest-path Unreal/Bridge/Cargo.toml
python3 Unreal/Tools/check_session.py
```

Use `QUEST_CAPTURE_FIXTURES=1` with the bridge test command to also write `Regions.json` and `Screens.json`. These are test states for checking every zone's final boss and later panels without playing through the unlocks. Launch the editor with the project and `-game -QuestReview -QuestTake=Regions` or `-game -QuestReview -QuestTake=Screens` to render them.

## Authoring

The imported assets are checked in. To rebuild the editable model file and skeletal FBX exports in `Unreal/Saved/Sculpt`, run Blender 5.3 in a dedicated background process with `--background --factory-startup --python Unreal/Tools/sculpt.py`. This replaces the generated source. Save hand edits elsewhere first. Run `Tools/import_sculpts.py` via the Unreal Python commandlet to import the figures. To select just the hero, set `QUEST_FIGURE=Rowan`. UE's automatic reimport can lose vertex colors on a rig change. Close the editor, move the existing mesh and matching skeleton to a backup folder outside Content, import fresh and check the skin, glove and sleeve colors in a rendered frame. The FBX importer may log a bind pose warning. Verify it succeeds in rebuilding the pose.

`RowanMotion.cpp` holds the weapon keys and travel curve. `Meadow.cpp` solves both arms and both legs. The full-length greatsword uses a second grip and rotates to the belt for fishing. To review movement after an edit, compare the same recording before and after rebuilding QuestEditor. Launch the project with `-game -QuestReview -QuestMotion -QuestTake=Pond` to reuse the last recorded sequence. Reusing a recording avoids changes in enemy, weapon and encounter timing during review.

`Tools/material.py` builds the painted surface, haze and contact materials in the editor. Repeat with `QUEST_BUILD_PASSAGE=1` and then `QUEST_BUILD_DEFEAT=1` for the two animated masks. The project uses directional and contact shadows, local bounce lights and screen-space global illumination. UE 5.9 warns about future deprecation of screen-space GI.

The single visual reference is classic Warcraft III gameplay. [Samwise Didier's concept art discussion](https://gameinformer.com/2018/11/14/explore-warcraft-iiis-origins-in-this-rare-concept-art-gallery) and [the development team's retrospective](https://arstechnica.com/features/2020/01/how-warcraft-iii-birthed-a-genre-changed-a-franchise-and-earned-a-reforge-ing/) informed the silhouette and color reviews. The models, equipment, scenery and palette are original to Quest.
