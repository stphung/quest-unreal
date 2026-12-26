# Quest • Departure VI

Act I exit, animatic 06. Open Review.html beside Quest-Departure-06.mp4. Choose **Watch the launch** to start at 0:55, or watch Departure-Takeoff.mp4 for the last 47 seconds on their own. Thumbnails jump to all eleven chapters. Space pauses, the arrow keys step frames and 1–9 select the first nine chapters.

## Paused for the Act I remaster

The player likes the draft as it stands. Save cut 06 as the reference for rhythm, staging and music. The current character, armor, palette, world, materials and machinery are provisional. Remastering Act I comes first. No level sequence has been integrated and the Vessel still stays docked in the Mac playtest.

**First session back.** Watch 06 with sound. Compare three frames with the remastered game at gameplay scale and in close-up. Use the hero at 0:56, the Forge at 1:09 and the home branch at 1:32. Identify what can be reused, what needs adapting and which camera angles need reframing. If proportions or silhouettes change, test those three shots in a new draft before committing to final assets. Keep 06 intact.

Then check the 0:55–1:18 buildup with the new look. After review, block the cameras in Unreal Sequencer. Finish one representative ignition shot to judge quality and cost before producing the rest. Leave Act II design and game-wide audio for separate work.

## Decisions to carry forward

- Give the opening text time to read. Show the Loom's threads actually becoming the hull. Keep the celebration of the player's progress through the Deep, Haven and the Forge.
- Let the lever visibly drive the locks, the threads and the engine. Keep the pause before ignition and the original musical crest at 1:18.
- Establish a level hull before the roots raise it. Let the forward supports set the angle while the aft support pivots. Release the clamps, then accelerate along the engine axis. In profile, move the camera parallel to the ship. Keep the branch fixed in 3D and avoid a background zoom.
- Use the cut at 1:34 for the new viewing direction. Leave home visible. A distant answer signals the start of a journey. Do not show arrival, name the world Earth or introduce a fixed Act II premise.

## Reference edit · 1:42 · 24 fps

| Film time | Shot |
| --- | --- |
| 0:00–0:18 | Farewell. The hero wears an Asprika study, independent of player inventory. |
| 0:18–0:35 | Twenty-eight continuous threads run from the Loom into fourteen courses on each side of the ship. |
| 0:35–0:50 | The roots bind the keel. Stone becomes ballast and the Forge takes its place. Three supports rise beneath the hull. |
| 0:50–0:55 | The hero sees the signal. |
| 0:55–1:00 | A look back at home. The gauntlet closes around the lever and pulls it into the stop. |
| 1:00–1:06.67 | The lock releases and the threads carry light aft. |
| 1:06.67–1:12.21 | The Forge spins up, its iris opens and the hero lifts their head. |
| 1:12.21–1:18 | The three supports lift together. The aft pivot stops and the bow rises. Cut into the engine for ignition. |
| 1:18–1:34 | The launch cuts back to the wide angle. The camera tracks parallel to the Vessel. Yggdrasil stays fixed in the scene. |
| 1:34–1:42 | A wide view from behind. Home remains visible and a distant jade signal answers once. |

The twelve original lines come from Quest’s src/vessel/transition.rs. The world tree follows docs/dossiers/world-and-narrative.md. The lever, root slipway, signal color and shot timing are cinematic proposals. The cut ends before arrival.

## Sound

The original 72-second instrumental from OpenAI Sound remains the only music source. score.sh reprises the Farewell cello, Forge percussion and Loom harp in the added 18 seconds. At 1:10 the original music resumes at the point formerly heard at 0:52. mix.sh layers two separate temporary Sound recordings for the controls and engine. There are no game-wide audio changes.

## Recover this draft

The original renderer and audio inputs are in `source/`. Open `Review.html` beside its locally rendered film and stills. The full offline report compares cuts 05 and 06 in `Unreal/Progress/Departure.html`. The `departure-06-draft` tag preserves the original renderer and the reference stills. See [the playtest guide](../../Unreal/PLAYTEST.md#keep-the-progress-report-current) to rebuild the original portable source ZIP. Work in a new directory for revisions.

The launch text and state contract are in `QuestCore/src/vessel/transition.rs`. Check `Unreal/Bridge/src/ascent.rs` and `Unreal/Bridge/src/journey_tests.rs` for the docked save baseline. At integration, keep eligibility, costs and save behavior under Rust control. Revisit how a timed film maps to the five Enter-advanced beats, including interruption and replay. The original transition has no cancel after confirmation. Skipping remains a design decision. Test on disposable saves.

## Rebuild on a Mac

This standalone study requires Metal, Apple command line tools, Baskerville and FFmpeg with libx264. It stays exactly as it was reviewed, so it was not moved to Windows. Nothing else needs it rebuilt. [Cut 07](../Departure-07/README.md) replaces it, renders on both computers and builds its soundtrack from the scripts and recordings here. From a Windows PC, watch the saved cut in the full local report, or run these commands on a Mac that you can reach.

Run them from this directory.

```
zsh source/render.sh
zsh source/stills.sh
zsh source/test-flight.sh
python3 source/check_export.py
```

The renderer streams 2880×1440 frames into a 1920×960, 24 fps film and saves no raw frames. With Departure-05 beside this folder, `zsh source/departure.sh` recreates the review edit by rendering 0:55–1:21 and copying the opening and final 21 seconds from 05 without recompressing them. Both build paths export the short clip. The checks cover the cradle pivot, projected wake, course and fixed branch scale, then compare a lit cabin window and plume in the decoded clip.

- film.mm contains projection, render passes, captions and the edit timeline. launch.hpp places the new cameras. cut.hpp handles the other shots.
- controls.hpp shares a grip position between the gauntlet and the lever. world.hpp stages the traveler, based on the Asprika modeling in Traveler.cpp.
- engine.hpp models the gears, moving light, opposite spinning races and iris. lift.hpp contains the cradle.
- weave.hpp and ship.hpp handle construction. bough.hpp builds the old world. light.metal handles materials, depth of field and atmosphere.

Keep the animation study under `Cinematics`, separate from the playable build. Publish each milestone through Unreal/Tools/launch_report.py in quest-unreal, then check the playable media and record the next review point. No gameplay or save data is read by this project.
