# Quest · Act I remaster, 01–04

Use these repeatable Unreal review scenes to check a change in armor, weapons, animation or lighting. They contain display snapshots of disposable characters. The game never loads a profile to play them.

The reviewed game code is `617f47810ade00fa28dff118bce5b54f7f662a12` in quest-unreal, with QuestCore at `00967914f460da50d9c580a322d49aab9e436bb3`. The earlier game is at `6183a83cbe5f25bd6319a76516f551cd69cb5987`. Use separate checkouts if you need both. The earlier code predates the additional camera angles and fitting tests.

## Prepare the recordings

Build QuestEditor on a Mac with Unreal 5.9 and FFmpeg, then close other instances of this project. From the root of the checkout, extract only the JSON files. Use a fresh checkout or verify that previously extracted files match. The command preserves existing files.

```sh
mkdir -p Unreal/Saved/ArtReview
unzip -n Unreal/Progress/Sources/Quest-Remaster-01-04.zip '*.json' -d Unreal/Saved/ArtReview
```

If you are working from the portable report, copy the ten JSON files beside this guide into that same ArtReview folder. The game code, editor and models are in the separate checkout. Keep their existing folder layout.

## Render the films

```sh
python3 -B Unreal/Tools/clip.py ReforgeField ReforgePond --smooth
python3 -B Unreal/Tools/clip.py ReforgeWardrobe ReforgeSword --study solo --smooth
python3 -B Unreal/Tools/clip.py ReforgeCast --study enemies --smooth
python3 -B Unreal/Tools/clip.py ReforgeSword --study solo --quartet --no-trails --smooth
python3 -B Unreal/Tools/clip.py ReforgeSword --study solo --quartet --no-trails --high --smooth
```

Each command writes separate 30 fps movies to Unreal/Progress/Clips. The first two films replay an encounter and a fishing trip. Wardrobe shows eight posed outfits. Sword isolates the mail and sword combination. Cast stages five enemy attacks. The last two commands recreate the two synchronized camera views for the sword comparison. Its edit shows all 168 frames and repeats the side cut at quarter speed. The report uses selected files with shorter names.

## Inspect stills and measure rendering time

Choose fresh output labels each time. Use the same hardware and environment for both quality settings.

```sh
python3 -B Unreal/Tools/frame_check.py Fits01 --take ReforgePortraits --capture --smooth
python3 -B Unreal/Tools/frame_check.py SheetInventory01 --take ReforgeSockets --capture --smooth
python3 -B Unreal/Tools/frame_check.py Heavy01 --take ReforgeGiants --capture --smooth
python3 -B Unreal/Tools/frame_check.py Guard01 --take ReforgeCrossguard --capture --smooth
python3 -B Unreal/Tools/frame_check.py Smooth01 --take ReforgeScenes --smooth
python3 -B Unreal/Tools/frame_check.py Native01 --take ReforgeScenes
```

Portraits contains six angles of each outfit. Sockets shows those outfits in the equipment menu when the label starts with Sheet. Remove that prefix to view them on the battlefield. Giants includes giant weapons and five hero variations. Crossguard covers the smaller blades through the idle breath. For a single portrait, add `--scene PlateGod` to the Portraits command.

The timing shots are the Beetle, pier, dungeon and serpent in that order. The table in the review uses the first three. Run each preset three times, alternating presets. Take the median of the three medians and the median of the three 95th percentiles for each location. Timing data goes into Unreal/Saved/Playtests. Still images go into Unreal/Saved/Screenshots/MacEditor.

Keep the test outfits separate from gameplay. Changing these scenes has no effect on the items, progression or rewards in Quest.

## Recreate the side-by-side cut

In a fresh folder, put the two title strips from this kit next to Then-Sword.mp4, HD-Sword.mp4, Then-Field.mp4 and HD-Field.mp4 from Progress/Clips. This command crops each pair identically, preserves all 378 frames and writes a silent comparison.

```sh
ffmpeg -loglevel error -filter_complex_threads 2 \
  -i Then-Sword.mp4 -i HD-Sword.mp4 -i Then-Field.mp4 -i HD-Field.mp4 \
  -i SwordTitle.png -i FieldTitle.png \
  -filter_complex "
    [0:v]crop=1256:760:164:4,scale=960:580:flags=lanczos,setsar=1[s0];
    [1:v]crop=1256:760:164:4,scale=960:580:flags=lanczos,setsar=1[s1];
    [2:v]crop=900:544:340:126,scale=960:580:flags=lanczos,setsar=1[f0];
    [3:v]crop=900:544:340:126,scale=960:580:flags=lanczos,setsar=1[f1];
    [s0][s1]hstack,pad=1920:664:0:84:color=0x0a131c,drawbox=958:84:4:580:color=0x0a131c:t=fill[sw];
    [f0][f1]hstack,pad=1920:664:0:84:color=0x0a131c,drawbox=958:84:4:580:color=0x0a131c:t=fill[fl];
    [sw][4:v]overlay=0:0[mail]; [fl][5:v]overlay=0:0[meadow];
    [mail][meadow]concat=n=2:v=1:a=0,fps=30[v]" \
  -map "[v]" -an -c:v libx264 -threads 3 -crf 16 -preset veryfast -pix_fmt yuv420p -movflags +faststart Review-Pair.mp4
```
