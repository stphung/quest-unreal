# Quest • Departure III

Act I exit, animatic 03. Open Review.html beside Quest-Departure-03.mp4 to review the film or loop a chapter. Click a thumbnail or use 1–8. The departure button starts at 1:00. Departure-Flight.mp4 is the last 24 seconds on their own. Space pauses, the arrow keys step frames, and the readout gives the current time in minutes, seconds and hundredths.

## Cut notes

- 0:00–0:18. The three lines of Farewell have 4.7, 4.95 and 6.21 seconds. The opening uses the Asprika fitting as a costume study. It assumes no particular player inventory.
- 0:18–0:35. Twenty-eight persistent curves run from the Loom into fourteen courses on each side of the ship. The woven shape appears before the timbers settle.
- 0:35–0:50. Roots bind the keel, stone becomes ballast and the forge takes its place.
- 0:50–1:00. The hero sees the signal. The score holds its breath.
- 1:00–1:16. The camera tracks parallel to the Vessel at a fixed distance through the cloud break. The bow and stern keep advancing in the direction of thrust while the old branch recedes. There is no camera reset at 1:06.
- 1:16–1:24. The orchestra drops away. Cut to a fixed, much wider view from behind. Home is still in frame. Across the darkness a distant point of jade light answers once. The living branch remains unseen throughout the film.

The five story beats preserve all twelve lines in Quest's src/vessel/transition.rs. The world-tree is literal in docs/dossiers/world-and-narrative.md. The shape of the landscape, the color of the signal and the fixed timing are cinematic proposals. The illustration of home gives it no new name. The cut ends before the next act.

## Rebuild on a Mac

This standalone study requires Metal, Apple command line tools, Baskerville, and FFmpeg with libx264. From this folder run

```
zsh source/render.sh
zsh source/stills.sh
```

These commands replace the third review film and its thumbnails. The renderer streams 2880×1440 imagery into a 1920×960, 24 fps video. It saves no raw frames. The source WAV is unchanged from cut 01. The edit time-stretches the opening and crossfades back into the original clip in time for construction. Each cut has a separate local folder. With cut 02 beside this directory, zsh source/departure.sh can instead reuse the first minute and original audio while regenerating only the new flight. This also exports the short film.

- source/film.mm contains the camera tools, render pass, captions and mapping from film time to scene time. Local scene time retains cut 01 cues after the first 35 seconds.
- source/cut.hpp contains shot blocking and the departure trajectory. Run zsh source/test-flight.sh to check the projected motion on both sides of the cut.
- source/world.hpp adapts the original game's Traveler.cpp Asprika mantle, vane construction and Stormglass ornament for the reverse angle. The hero is a stand-in.
- source/weave.hpp and source/ship.hpp model the transformation and the ship. The thread colors use QuestLandscapeLoom.cpp.
- source/bough.hpp creates the tree, the Fracture seams, mountains, waterfalls, and a canopy adapted from Realm::Pine in QuestLandscape.cpp.
- source/light.metal draws the atmosphere, stars and materials.
- source/chapters.ffmeta and Review.html share chapter boundaries.

This Git worktree is separate from the game projects and never reads or writes player data.
