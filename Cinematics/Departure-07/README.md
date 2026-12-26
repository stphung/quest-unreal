# The Vessel’s departure

[Watch in the local report](../../Unreal/Progress/Departure.html) · [Playtest](../../Unreal/PLAYTEST.md) · [Review and decisions](https://github.com/stphung/quest-unreal/issues/3)

Act I ends with a 102-second film. Rowan watches the Loom turn into a hull, unlocks the Forge and leaves the dying branch of Yggdrasil. The last shot holds on the signal across the void. The destination remains unseen.

## Watch

A Mac and a Windows PC build the film from the same sources with the same commands. [Prepare the game](../../Unreal/BUILD.md) and install FFmpeg with FFprobe, libx264 and Opus support. `python3 -B Unreal/Tools/verify.py doctor` shows whether it is ready. The film needs nothing else that the game doesn’t. Close the editor before the first build, then run these from the repository root.

```sh
bash Cinematics/Departure-07/render.sh --master
./Unreal/play.sh --departure
```

The second command opens the film in Unreal without loading a character. During play, open **Journey** with **J**. When the Rust session reports that the Vessel is ready, a short live scene leads to the film and offers it once. Afterwards, press **F** in Journey to watch it whenever you like. A build without the film plays an ending of its own there. **Esc** and natural completion return to Journey. The simulation and autosaves continue. Playing the film leaves the Vessel docked and spends no prestige. A playable Act II handoff is a separate decision.

The movie uses a fixed performance of Rowan in the remastered Asprika set. An offline 3D render keeps the camera, effects, typography and music in sync across viewings. Unreal plays the MP4 through its media player. Changes to a save’s appearance do not change the actor. There is no editable Sequencer track in the game.

## Build options

| Command after `bash Cinematics/Departure-07/render.sh` | Result |
| --- | --- |
| No arguments | Render the 1920 × 960 game movie with four samples per frame. Use a current master when available. |
| `--master` | Render the 3840 × 1920 master with eight samples per frame and derive the game edition. Both are 24 fps with stereo sound and eleven chapters. |
| `--prepare` | Fit the hero, test contact and flight, build the mix and compile the renderer. |
| `--stage` | Also copy the verified game edition to `Unreal/Content/Movies` for staging. The editor can play it from this directory. |
| `--force` | Explicitly rebuild and replace existing outputs. Back up hand edits first. |

Outputs sit beside this file as **Quest-Departure-07-4K.mp4** and **Quest-Departure-07.mp4**. For just the last 47 seconds run `bash Cinematics/Departure-07/takeoff.sh` after building the film. Ordinary game builds and push checks skip rendering. A matching source recipe and movie checksum allow a repeat build to reuse the film. If a movie was changed outside the build, move it aside before rebuilding.

## How the shots work

| Film time | Direction | Source |
| --- | --- | --- |
| 0:00–0:18 | Hold on Haven and its bridge. Give the Origin Thread three quiet shots. | `haven.hpp`, `haven_hall.hpp`, `bough.hpp` |
| 0:18–0:35 | Follow 28 individual strands off the Loom. Slow down as they bind into the two sides of the hull. | `weave.hpp`, `hull.hpp`, `timeline.hpp` |
| 0:35–0:50 | Seat the keel and ballast. Slide the Forge onto its spindle and lock it in place. | `workshop.hpp`, `ship.hpp`, `engine.hpp` |
| 0:50–1:00 | The distant jade signal catches Rowan’s eye. He looks back at home before pulling the lever. | `hero.hpp`, `controls.hpp`, `launch.hpp` |
| 1:00–1:14 | Withdraw the locks, send power down the keel and turn the two rings against each other. Let the iris open, then return to Rowan. | `launch.hpp`, `forge.hpp`, `effects.hpp` |
| 1:14–1:34 | The roots lift the hull from level. Pivot about the rear support and release along the engine axis. Track parallel through the clouds. | `launch.hpp`, `cut.hpp`, `../Departure-06/source/lift.hpp` |
| 1:34–1:42 | Cut behind the ship. Keep home in view as the signal answers. | `cut.hpp`, `sky.shader` |

The [original film](../Departure-06/README.md) remains available for comparison. In the full local report, compare Rowan at 0:56.75, the Forge at 1:09 and home at 1:32. Step frame by frame to inspect the release.

## How both computers draw it

Only four files belong to one computer. [metal.mm](metal.mm) and [metal.shader](metal.shader) draw on a Mac. [direct3d.cpp](direct3d.cpp) and [direct3d.shader](direct3d.shader) draw on Windows with Direct3D 11, which comes with Windows. Each one answers the same few calls in [draw.hpp](draw.hpp).

Everything that decides how the film looks is shared: the scene, cameras, shot clock, frame loop, captions and the four shaders `common`, `sky`, `surface` and `optics`. Change those files and both computers follow. The shared shaders use words such as `READ` and `TAP` that the two platform files define, so give a new word to both.

The captions use [Libre Baskerville](type/LibreBaskerville.ttf), a free font with [its license](type/OFL.txt), drawn by [stb_truetype](type/stb_truetype.h). No font has to be installed.

`python3 -B Unreal/Tools/check_film.py` compiles all of this for the computer it runs on, down to its graphics card, in under a minute. `make check` includes it.

## Source and checks

- The editor exports fifteen fitted pieces with `./Unreal/play.sh --departure-parts`. Blender builds the Meadow sculpt in isolation. [The binding script](rowan.py) combines them and retains Rowan’s blink, focus and jaw controls. Edit the shared sculpt and equipment generators for permanent changes. Treat `Unreal/Saved/DepartureParts` and `cache/` as local build products.
- [The renderer](film.cpp) streams frames directly into FFmpeg. The shaders handle shadows, material response, atmospheric depth, contact shading and light from the engine. [The shot clock](timeline.hpp) preserves the twelve lines from [Quest](../../QuestCore/src/vessel/transition.rs) and the original launch cue. Keep chapter boundaries and the keyframe list in `render.py` aligned with camera edits.
- [The mix](mix.py) runs the FFmpeg commands inside cut 06’s own scripts, so it keeps that cut’s score and control and engine recordings intact. `Ridge.opus` is a separate original effects recording for wind, clothing, fibres and timber. Both movie encodes start from the same uncompressed mix. Keep this input in Git along with the original audio sources. Keep the generated mix, films, stills and review archives local.
- `python3 -B Cinematics/Departure-07/verify.py --source` checks dialogue, chapter coverage and required inputs without building the movie. Omit `--source` to decode the game film or use `--master` to check the large edition. These checks inspect frame count, picture, audio and the direction of travel against the wake. Run the [Unreal tests](../../Unreal/PLAYTEST.md) against disposable checkpoints before publishing a new cut.
