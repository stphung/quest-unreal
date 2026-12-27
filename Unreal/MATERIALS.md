# Materials on the road and in the Haven

## Reading the first pictures

The starting point for [issue 76](https://github.com/stphung/quest-unreal/issues/76) is `7f656e2`. These observations come from offscreen Mac playtests and the recorded Remaster fittings, at Smooth, 1600 × 900.

| Object | What the original pictures show | What to look for |
| --- | --- | --- |
| Plate and blade | Coarse ridges cross both the blue steel and its edges. | A moving strip of reflected sky, fine grind marks, clean edges. |
| Crown and ferrules | A yellow wash over that same grain. | Tight warm highlights with shallow hammer marks. |
| Leather cuirass and sword grip | Colour and silhouette distinguish them from plate. | Rounded pores, creases and burnished high spots. |
| Cloak and sleeves | Soft painted folds, with no visible construction. | Woven threads crossing at different heights and a soft highlight. |
| Chain | Rings have a clear silhouette. Inside them the same grain covers the wire. | Separate bright and dark arcs, with deep shadow between links. |
| Haven armory and watchtower | The timber frame, shield, stone courses and roof share a fine ripple. | Growth rings and splits on wood, irregular mineral colour and pits on dressed blocks. |
| Meadow, pass and caves | The wheel track, boulders and crystal differ mainly in hue. | Soil aggregates, fractured surfaces and glassy facets. |
| Meadow Beetle and Stone Goat | Painted rims separate plates and thick locks. | Hard shell highlights distinct from directional fur, softer skin and horn. |

## Author a finish

Use `Finish(Grain::Steel, 0x7191ac)` for a named finish. Optional roughness, metal fraction and emission override its defaults. `Shade` preserves the material. `As` changes the substrate of an existing dye while retaining emission. Plain `Finish(RGB, ...)` keeps older film sources working.

[Grain.h](Source/Quest/Grain.h) sets the repeat width in centimetres and the mean roughness and metallic values. Each role occupies two consecutive slices of the linear BC7 array `/Game/T_Grain`. Slice `2 * role` stores signed U and V height gradients in alpha and green, and temperature in red. The next slice stores a dye multiplier divided by two, roughness offset plus one half, metal coverage and cavity. The generator differentiates across wrapped edges before Unreal filters the mips. Add roles at the end so existing indices keep their meanings.

Vertex alpha selects the role. UV1.y holds the negative repeat width. Positive values keep the original specular channel on older meshes. UV2 and UV3.x hold rest coordinates, and UV3.y remains available for wind and motion. Keep the role constant across a triangle. A shared patch splits the minority corner at a material seam. Animated cloth keeps a single weave across its painted embroidery so the vertex order matches the solver.

## Review under the same light

Run these commands after building. The camera is only available to the editor playtest. The samples use the game's own road, material, sun and sky.

```sh
python3 -B Unreal/Tools/playtest.py --account materials start
python3 -B Unreal/Tools/playtest.py --account materials shot samples jump.zone:1 speed:0 "send Debug:Close" "look materials 0" "wait 3"
python3 -B Unreal/Tools/playtest.py --account materials shot neutral "look materials 1" "wait 2"
python3 -B Unreal/Tools/playtest.py --account materials do "look away"
python3 -B Unreal/Tools/playtest.py --account materials stop
```

Try the second picture first. All eight patches use the same neutral albedo and curvature. The upper row shows steel, mail, leather and linen. Below are fur, skin, wood and cut stone. For a blind review, separate the crops and shuffle them before revealing this key. Check the real gear too. `look 22 146 -5 30 -39` frames the breastplate and `look 24 96 12 23 23` frames the crown.

### Compare all 32 surfaces

Start another playtest after the commands above. Pages 2, 4 and 6 show the remaining materials in colour. Pages 3, 5 and 7 show them with the same grey dye. For a blind review, use these commands with the default 1600 × 900 playtest window. Stay on the same road with the same sun. The study crops the interiors of the 32 curved faces and removes colour without changing contrast or brightness. Write down a name for each square row by row before checking the separate answer key. Use a new output folder for each review.

```sh
python3 -B Unreal/Tools/playtest.py --account materials start
python3 -B Unreal/Tools/playtest.py --account materials shot neutral2 jump.zone:1 speed:0 "send Debug:Close" "look materials 3" "wait 3"
python3 -B Unreal/Tools/playtest.py --account materials shot neutral3 "look materials 5" "wait 2"
python3 -B Unreal/Tools/playtest.py --account materials shot neutral4 "look materials 7" "wait 2"
python3 -B Unreal/Tools/playtest.py --account materials stop
python3 -B Unreal/Tools/material_study.py Unreal/Saved/Playtests/materials/Shots/neutral.png Unreal/Saved/Playtests/materials/Shots/neutral2.png Unreal/Saved/Playtests/materials/Shots/neutral3.png Unreal/Saved/Playtests/materials/Shots/neutral4.png Unreal/Saved/Study
```

Keep the art review separate from the source checks. The latter compare the layer names, parameters, dimensions, channel ranges and deterministic output bytes. They cannot tell whether someone will recognise polished gold without its colour.

### Use the library in another material

The same array supplies the mesh, scenery and defeat shaders. For a separately authored graph, bind a linear texture array named `GrainMap` to `/Game/T_Grain`. Copy the inputs and outputs of the coating expression from [material.py](Tools/material.py) and load [coating.ush](Tools/coating.ush) directly. Use the mesh's unanimated position in centimetres for projection. The physical repeat width is per vertex so a miniature can use the same material at a smaller scale. Expose a scalar layer selector for geometry without a vertex colour channel, substituting it for the decoded alpha in that expression.

The hero sculpts carry one layer per authored patch. Cloth and seams can differ, even where their dyes are identical. Hair and eyes keep their previous highlights. The staging area for Blender only contains Python, so [the Blender table](Tools/bestiary/__init__.py) mirrors the profiles in [Grain.h](Source/Quest/Grain.h). The source tests compare every entry. The array has 64 linear BC7 slices, 512 × 512 each. Including the lowest block-sized mips, its resident texture data is 22,371,328 bytes before platform alignment and streaming.
