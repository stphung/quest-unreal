# Quest • Departure

Act I exit, review cut 01. Open Review.html beside Quest-Departure.mp4 to review the whole film or loop any of seven chapters. The arrow keys step through individual frames. The timestamps refer to the start of this cut.

The five beats retain the original text from Quest's ignition sequence in src/vessel/transition.rs. Timing is fixed for review. The game decides when the player advances. The ending leaves the destination and future cast open. The round world beneath the branch, hero, Loom, and Vessel are visual proposals. The original instrumental score is temporary.

## Rebuild on a Mac

Requires a Metal device, Apple command line tools, Baskerville and FFmpeg with libx264. From this folder run

```
zsh source/render.sh
zsh source/stills.sh
```

The first command replaces the local review movie. It streams a 2880×1440 image sequence directly into the 1920×960 film at 24 frames per second. The second command refreshes the viewer images. Raw frames are never stored.

- source/cut.hpp controls cameras, blocking and shot timing.
- source/world.hpp models the valley, hero and unweaving.
- source/ship.hpp models and assembles the Vessel.
- source/light.metal shades the world and sky, planet, atmosphere and effects.
- source/film.mm draws the scene and original captions.
- source/chapters.ffmeta supplies the movie chapters. Review.html has matching navigation.
- The WAV under source is the original score. The renderer adjusts the mix on export.

This is an independent study. It has no dependency on the Unreal or terminal projects and loads no player data.
