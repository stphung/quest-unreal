# Quest • Departure VI

Act I exit, animatic 06. Open Review.html beside Quest-Departure-06.mp4. Choose **Watch the launch** to start at 0:55, or watch Departure-Takeoff.mp4 for the last 47 seconds on their own. Thumbnails jump to all eleven chapters. Space pauses, the arrow keys step frames and 1–9 select the first nine chapters.

## Where to resume

Review the buildup between 0:55 and 1:18, especially the time between the lever pull and the engine firing. Once timing is approved, block the cameras in Unreal Sequencer and finish a single ignition shot to evaluate quality and cost. The character, surfaces, moving machinery and sounds in this study are temporary. The ship remains docked in the game.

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

## Rebuild on a Mac

This standalone study requires Metal, Apple command line tools, Baskerville and FFmpeg with libx264. Run these commands from this directory.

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

Keep the animation study in this separate Git worktree. Publish each milestone through Unreal/Tools/launch_report.py in quest-unreal, then check the playable media and record the next review point. No gameplay or save data is read by this project.
