# Quest • Departure V

Act I exit, animatic 05. Open Review.html beside Quest-Departure-05.mp4 to review the film or loop a chapter. Click a thumbnail or use 1–8. The launch button starts at 0:55. Departure-Takeoff.mp4 is the last 29 seconds on their own. Space pauses, the arrow keys step frames, and the readout gives the current time in minutes, seconds and hundredths.

Press 7 to review the revised flight from 1:06.71 to 1:16 (0:11.71–0:21 in the short clip). The side camera follows the ship along the engine line. Yggdrasil stays fixed in the scene. Its mountains and bridge drift past at their natural depths, and the stars beyond move much more slowly. Only the final cut changes the viewing direction.

## Cut notes

- 0:00–0:18. The three lines of Farewell have 4.7, 4.95 and 6.21 seconds. The opening uses the Asprika fitting as a costume study. It assumes no particular player inventory.
- 0:18–0:35. Twenty-eight persistent curves run from the Loom into fourteen courses on each side of the ship. The woven shape appears before the timbers settle.
- 0:35–0:50. Roots bind the keel, stone becomes ballast and the forge takes its place. Three forks rise beneath the woven hull as the last timbers settle.
- 0:50–0:55. The hero sees the signal.
- 0:55–1:00. The Forge spins up. The camera holds still as the three root supports raise the Vessel level. The rear hinge stops and the other two joints continue upward, aiming the entire slipway. The jaws open and the engine drives the hull off the rails.
- 1:00–1:16. The camera tracks parallel to the Vessel at a fixed distance through the cloud break. The bow and stern keep advancing in the direction of thrust while the ship clears the old branch. The gold threads spiral in opposed pairs around a straight exhaust core. The cloud deck and drifting embers pass along that same axis.
- 1:16–1:24. The orchestra drops away. Cut to a fixed, much wider view from behind. Home is still in frame. Across the darkness a distant point of jade light answers once. The living branch remains unseen throughout the film.

The five story beats preserve all twelve lines in Quest's src/vessel/transition.rs. The world-tree is literal in docs/dossiers/world-and-narrative.md. The root slipway, the shape of the landscape, the color of the signal and the fixed timing are cinematic proposals. The illustration of home gives it no new name. The cut ends before the next act.

## Rebuild on a Mac

This standalone study requires Metal, Apple command line tools, Baskerville, and FFmpeg with libx264. From this folder run

```
zsh source/render.sh
zsh source/stills.sh
```

These commands replace the fifth review film and its thumbnails. The renderer streams 2880×1440 imagery into a 1920×960, 24 fps video. It saves no raw frames. The source WAV is unchanged from cut 01. The edit time-stretches the opening and crossfades back into the original clip in time for construction. Each cut has a separate local folder. With cut 04 beside this directory, `zsh source/departure.sh` regenerates just the 223 frames in the profile reveal. It copies the lead-in, closing wide shot and audio directly from cut 04. Both rebuild paths export the short film. Run `python3 source/check_export.py` to compare the motion of the illuminated middle window and the direction of the bright wake in the encoded clip around 1:03.

- source/film.mm contains the camera tools, render pass, captions and mapping from film time to scene time. Local scene time retains cut 01 cues after the first 35 seconds.
- source/cut.hpp contains shot blocking and the departure trajectory. source/lift.hpp contains the pivot, yokes, release and recoil. Run zsh source/test-flight.sh to verify the pivot and compare the projected engine, hull, core and opposed wake samples frame by frame after ignition on both sides of the final cut. This also checks the fixed depth of the ship, the projected size and tilt of the branch, and the direction of travel during the reveal.
- source/world.hpp adapts the original game's Traveler.cpp Asprika mantle, vane construction and Stormglass ornament for the reverse angle. The hero is a stand-in.
- source/weave.hpp and source/ship.hpp model the transformation and the ship. The thread colors use QuestLandscapeLoom.cpp.
- source/bough.hpp creates the tree, the Fracture seams, mountains, waterfalls, and a canopy adapted from Realm::Pine in QuestLandscape.cpp.
- source/light.metal draws the atmosphere, stars and materials.
- source/chapters.ffmeta and Review.html share chapter boundaries.

This Git worktree is separate from the game projects and never reads or writes player data.
