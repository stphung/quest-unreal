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

### Match the Hollow Throne

Use the Antechamber of Echoes (zone 23, part 1) as the detail reference. Check the full gameplay camera first. The silhouette, changes in depth and light on the edges should explain how the object is built. At close range, check that the grain follows the surface and that seams, joints and fasteners have a reason to be there. Keep each location's own palette and symbols.

Reuse [CarvedArch](Source/Quest/CarvedArch.cpp) for fitted blocks with real returns, recessed faces and rounded mouldings. Set the stone, bed, groove and metal finishes at the call site. Keep the opening clear on ruined spans. The [court](Source/Quest/QuestLandscape.cpp) separates stair treads from risers and wraps the carpet over each edge. Both royal seats use [TuftedBack](Source/Quest/QuestLandscapeBrush.h) for the fabric relief and brass tacks. Check side light and a grayscale view at normal scale before adding small ornaments.

Use the shared [finish function](Tools/finish_graph.py) and the [grain catalogue](Source/Quest/Grain.h) for these surfaces. When two finishes meet on a patch, keep each triangle on one array layer. At a metal or woven cloth seam, or where Leather meets Rawhide, copy roughness and metal fraction from the corner that supplies the layer. This keeps local polish intact even if both sides share a dye. `Quest.Environment.Fabrics` checks cloth, hide and stone borders. `Quest.Environment.SharedSteel` checks mail, scales, Plate Mail and the Soulforge anvil, including its ground face.

For curved objects, check the silhouette and the highlight separately. Use [Forging::Turn](Source/Quest/Forging.h) for a stepped profile or smooth normals on a stem with a fixed side count. Place cloth trim on the same folds as the cloth. Use the rest coordinates to set the weave direction. The Loom wraps three repeats across and two back on the shared cord tile to follow the bobbin without a separate cylinder for each strand.

Run `Quest.Environment.TombSurfaces` with the other surface checks. It checks the built arch profile, the broken opening and the materials and triangle budget of all 18 tomb-road views. Use matched Smooth captures, motion and frame timings for visual review.

### Road flurries

On the roots in Spindle Hollow 32.2 and 32.4 the red seams follow the bark. Keep them on Bark and reserve plain paint for the luminous strokes. `Quest.Environment.LoomSurfaces` checks all five parts of the zone.

`NS_Earth` throws solid soil from heavy impacts. Both `SM_Clod0` and its hot variant `SM_Clod1` use Soil on `M_Meadow`. Their local grain turns with the lump. The dust card uses `M_Smoke`. Check both solids with Unreal Data Validation and use `make smoke` to replay a strike at the same age on burning and cold ground. The second strike should have no glowing clods.

`NS_Drift` uses `SM_Drift4` for snow, ash and other flurry diamonds. Its opaque `M_Flurry` takes linear dye from Niagara particle RGB and emission strength from alpha. Keep wind off this material. Niagara moves each particle once at its center. The furnace and the Verge use two consecutive layers with independent foreground clearance. Run `Quest.Environment.FlurryStream` to check that later scenery draws stay in sync with the cinematic sets.

The Loom adds long glints (`SM_Drift5`) after the diamonds. Dynamic material parameter 1 shifts the tips sideways by opposite amounts using the mesh's local Z in UV3.x. The waterfall streaks use the same tip offset. Leave the parameter at zero on the other meshes. At Thread Impact, Last Shuttle fragments (`SM_Drift6`) draw from the same random stream before the diamonds. Run `Quest.Environment.LoomSurfaces` for all 100 locations and `make smoke` to compare Niagara samples with the sequential scenery stream.

In the Wailing Reach, `SM_Drift7` carries the stone finish and `SM_Drift8` the bright seam. `User.ReachSlots` contains original candidate numbers, so a gap in the corridor still counts toward the every-third seam pattern. Read it from the Niagara parameter map at spawn and update. A baked array input misses the current route. Niagara sends the wind slope along each block in dynamic channels 2–4. UV2.y tilts the two ends in opposite directions. Run `Quest.Environment.ReachStream` for the five routes, including The Last Light where only edge crystals remain.

### Floating crystals

`NS_Crystals` shares the crystal generator and mineral pairs in `QuestLandscapeBrush.h` with the fixed scenery. The seven reusable meshes cover four shattered edges, the mirrored banks and two sizes of the root ring. Keep their local axis along +Z. Niagara samples the breeze at both ends and uses the resulting axis for mesh orientation and scale. Leave material wind off these meshes.

Each pair in `User.CrystalSources` carries one group's origin and height, then the two halves of its seed and the bank side. Splitting the seed keeps all 32 bits in the float array. Advance the shared scene stream for the whole group so later scenery stays in place. Run `make smoke` to check the resulting mesh indices and endpoints against sequential draws. The Loom cinematic set still uses its own baked stones.

### Birds, reef shoals and Archive pages

`NS_Flock` draws one group alongside `NS_Drift`. Mesh 0 carries both wings. Meshes 1 and 2 are the two directions of the reef fish. Each bank starts at its own seed because the scenery between banks consumes random draws. Meshes 3?7 reuse five page curls three times around the ring. Keep the paper, ink and seal together. `Quest.Environment.TombSurfaces` checks the shared generator and counts all fifteen pages against the triangle budget.

Niagara uses the slope of the current along each mesh to turn and scale the silhouette. `make smoke` checks centers, orientation, mesh selection, both motion settings and the transition to the empty reef. Leave `breeze.ush` for rooted vegetation. The fishing overlay carries the water highlights and boat. Clear it at the travel cut.

### Check the playable Haven

On the map, `NS_Vents` draws chimney smoke, alchemy steam and sparks from the Hearthstone fire and Storm Forge. Keep the fixed halo and fuel flames on the building. Give Niagara the transformed mouth, camera orientation, tier fade and deterministic random stream. Reduce Motion holds the sparks at time zero while smoke and steam rise. The discovery and ending scenes retain their own cards.

Check the empty plan, a tier change, a fully built map and a return to the field. Use `visit` for the Hearthstone, Armory, Alchemy Lab, Bedroom, Workshop and Storm Forge. Run `make smoke` to compare the Niagara cards against the scene geometry, including time jumps and replay.

Unreal Data Validation follows the shared finish function through both `M_Meadow` and `M_Vision`. The [HavenSurfaces test](Source/Quest/Settlement.cpp) in `make check-engine` also builds the landscape and every supported room tier, including the plans. It checks the actual procedural sections for missing finishes, mixed triangle IDs, incorrect metal classification and non-finite geometry. Include any new room or tier in this test. Use `survey` with the map open to check the live bindings and `visit` to inspect the joints, hardware and cloth from several angles.

Use the shared [Haven palette](Source/Quest/HavenKit.h) for the village. Keep the discovery sequence on its approved finishes. The ground uses `M_Meadow` and the buildings use `M_Vision`. Align wooden beams, posts and seats along the full length of the piece, including the cut faces. The test checks UV3.x against the beam axis on tilted examples.

Treat a palette colour as a dye. Crimson, cream and teal start as linen for banners. Give the same colours a wood profile on doors, shutter braces, gates and fences. Use Feather on arrow vanes and Bronze on the Vault’s teal copper dome. Follow the roof finish through the backing and each course, including the stone cap on the Armory turret. The Bedroom uses the fibrous Bark profile for thatch. Check the plans as well as the built tiers.

Keep the firs on the village ground section with Bark and Needles. Within two and a half tree heights of a room, use the narrower, forked boughs from [Woodland](Source/Quest/Woodland.cpp). Choose the shape when planting so it stays fixed through a camera turn. Check the flag above the Training Yard and the left edge of the Hearthstone doorway from the side. Distant stands keep the simpler silhouette.

The built dock uses a separate section of the same component for `M_Sea`. Its vertex colour holds foam, underwater light, shadow and thinness. Its UVs carry the wave displacement at miniature scale. The gray plan keeps still water on `M_Vision`. Compare the two states and check the camera in motion on Smooth. The automated checks cannot judge the look of the water or whether a silhouette reads well.

### Check the air in the Deep

`NS_DeepAir` shares the two Haven cards. The smoke renderer uses its own material clock so a held view can freeze the camp draft. The additive renderer draws the floating dust, embers and motes at a strained seal. Keep the fixed halos, fuel flames and lamps on the set. The system follows the camera target down the shaft. Reduce Motion and leaving the Deep clear it.

`NS_DeepEvents` reuses the additive card for dust and splinters when a seal slams shut, dust when a building lands and gold sparks around promoted crew. Supply the landing first, then each promoted hand with its own position, age and strength. Keep the fixed gold column and lamp in the scene. Reduce Motion preserves both dust cues and suppresses splinters and sparks. Leaving the Deep clears the burst.

`NS_DeepBreak` draws the guardian’s returning light, embers and seal dust. Use the report beat for these particles. Keep the nine anchored rays, impact flash and shaft lighting in the scene. `NS_DeepRise` follows the root on the scene clock and adds the six answering cores on their individual report beats. Source zero is the moving fire. Keep its slot dark on Reduce Motion so the cores still answer in order. Both systems reuse the additive Haven card and clear on interruption.

The playable Storm Leviathan uses `NS_Whitecaps` for the spray and `NS_GaleRain` for the rain. Keep both on the water clock as the creature slows. Compare the submerged first encounter, the sixth breach, the miss and the calm at dawn. The landing film still feeds vertex data to `M_Spume`. The encounter feeds Niagara data to `M_Whitecaps`. Both use `spume.ush` and the same depth fade.

`NS_DeepGateway` draws the inward lights and the leader’s two threads on the opening report beat. The stone streams, stars and wind follow the scene clock. Check an active expedition and a failed attempt as well as a successful crossing. Reduce Motion removes the wind streaks and keeps the central glow. Leave the anchored halos, crossing flash and lights with the ring.

Compare the campfire in the roster, a moving descent, a breakthrough in progress and the return to the field. Dust falls in the Reach and rises elsewhere. Check an interruption, a late replay and re-entry on Smooth. The smoke check reads particle state directly because the mesh survey covers the set rather than Niagara slots.

### Check the Meadow and Dark Forest

Run `Quest.Environment.Woodland` and `Quest.Environment.GroveSurfaces` in `make check-engine`. Check both the ground and vista in all six locations. Keep the sky, sun and cloud banks separate from physical surfaces. Check Sunny Fields in the opening film too. Its close camera reveals the flag stitching, lantern fittings, roots and road shoulder.

Use Bark for branches, Leaf for foliage and fleshy mushroom caps, Satin for web silk and Water for dew. Apply the surface before a dye blend, which keeps the first finish. On moving branches, retain the same resting coordinates as the leaves for wind. Use local grain orientation on stationary timber. Check the fork stays still and the leaf tips move when the wind rises.

### Check the Floating Isles and Storm Citadel

Run `Quest.Environment.SkySurfaces` in `make check-engine`. It builds all eight locations through `Country::Build`. Use `survey` on both sections of `M_Verge`. Keep the sky, sun and clouds before the first landmark. Lightning, the generator disc and light arcs, and the two conductor discharges use painted light. The glowing bands and tower windows are physical Crystal.

Check the mooring ropes at Cloud Docks and Sky Bridges, then follow the chain below the bridge and the grass at the island rim in motion on Smooth. At Lightning Fields check the window reveals and the gold stitches across the folds. At Generator Core look for a highlight rolling over the brass rings beside the light arcs. Compare base draws and GPU time separately. The extra geometry shares existing sections.

### Check the Sunken Kingdom and the Stillborn Sea

Run `Quest.Environment.ReefSurfaces` in `make check-engine` and check both `M_Verge` sections with `survey` in all nine locations. Only the two triangles of the distant wash use paint. Keep shafts in Mist and keep the Niagara shoal dye separate from the rock finish on the reef.

Use the Bone profile for calcified coral, Crystal for the buds and salt highlights, and Leaf for living waterweed. Attach forks at points on the parent curve. Check that the tips move while the roots stay planted in Coral Gardens. The Stillborn Sea has no current, shoals or bubbles. Check the carved arches behind the fish, the collars against the narrowed piers and the steps below the Throne of Tides on Smooth.

### Check volcanic roads and the broken bridge

Run `Quest.Environment.FurnaceSurfaces` in `make check-engine`. Use `survey` to inspect both `M_Verge` sections in zones 5, 12, 13 and 14. Check all 19 locations. Keep the ash tracks on Soil, the smelter paving on Stone and the cooling crust on Rock. The sky, smoke and luminous effects retain their own paint. Preserve the Niagara seed and both particle counts when adding detail.

On Smooth, check the brickwork and window reveals at Obsidian Fortress. Follow the survey bridge cable from the timber post to its outer anchor and look for a broken line on the gap side. Check the iron feet and bronze rims of the hanging smelters against the lava in Ember Ravine. Compare the silhouette of the broken rings at Heart of the Fault with the original.

### Check the crystal roads and Refraction Steps

Run `Quest.Environment.PrismSurfaces` in `make check-engine`. Check both `M_Verge` sections with `survey` in all 19 parts of zones 7 and 15–17. Only the sky wash and sun discs keep plain paint. The ridge behind the crystals uses Rock. The track changes from Soil to Stone where the paving begins.

Compare the floating shards at Split Horizon with the fixed crystals. Both take the Mirror pair from `Minerals`. Rebuild the materials after editing that pair and check `SM_Crystal4` with `library`. Preserve the random stream for the 30 shards and 132 glints.

On Smooth, follow the outside edge of each flight through the crossing at Bent Causeway. Look from the side for gaps between treads, the rails and their sockets. Check that the metal rings stay distinct from both glowing discs in the Hall of Second Suns.

### Check the fractured roads

Run `Quest.Environment.FractureSurfaces` in `make check-engine`. Check the 49 locations in zones 11, 18–20 and 25–30. Both road sections use `M_Verge`. Ground should have no plain paint. The sky, cloudbank, stars, rift silhouettes and luminous effects in the vista keep their own shading. Keep the original weather seeds and shard counts when changing the architecture.

Check Mawgate Steps and Mouth Chapel from the lane and the side. The throat compresses depth, so steps can disappear beneath the lane and arches can sit behind the folds. Keep the broken bays open in the Wailing Reach. Check the crystal sockets against the Echoing Abyss rings in motion on Smooth.

Use `library` to inspect `SM_Crystal0` through `SM_Crystal6` on `M_Meadow` and both solid Reach meshes on `M_Flurry`. Unreal Data Validation checks their triangle finishes at every LOD. Keep the light cards separate. When changing the shared mineral pairs, also check zone 42 with `Quest.Environment.LoomSurfaces`.

### Check Mountain Pass and Frozen Tundra

Run `Quest.Environment.WinterSurfaces` in `make check-engine`. It checks the ground and vista in all seven parts of zones 3 and 6. The ridge cap takes Snow only where snow collects. Its exposed flank stays Rock. Keep Ice on the frozen lake and glacier faces. Use `survey` to check both sections on the live `M_Verge` instances. The sun, sky wash and clouds retain their painted lighting.

Check the rock pattern at gameplay distance, especially on the far range. Inspect the flag stitching, ice edges and snowbanks in motion. Keep the roots of the grass fixed while the tips move. The automated check reads wind weights and material assignments. Use the grayscale review to judge whether snow and ice still look different.

### Check the fishing pier and tackle

Use the same boards, moorings and lantern on the fishing trip and the trail back. Run `Quest.Environment.FishingPier` in `make check-engine` to check the pier and return at all eight sites, the bucket and hinged handle, and the tackle at rest and under load. Inspect the plank edges, ropes, lantern and reel in both daylight and Moonlit Bay. Keep the deck at boot height, the bucket hinge on its pivot and the fishing line on the moving rod tip.

At fishing spots, keep the pier and banks in section 0 and use the shared `M_Sea` in section 1 of the ground mesh. Its vertex alpha controls thinness, so `survey` labels it `Water` with no grain decoder. Put the wake, eddies, falls and glints on `Grain::Water`. Keep the float clear of bright reflections. Check `Quest.Environment.FishingWater`, then watch the line, the reflection below the boat, the waterline under the rocks and the return to dry land on Smooth. With screen-space reflections off, check that the surface and the float still read clearly.

Use `RippleStrength` on the shared sea instance for the two shortest waves. Sheltered fishing spots use 0.25. Rushing Creek, Whispering Falls and the parent keep 1. Leave `Chop` in charge of the swell. The fishing camera requests screen-space reflection quality 60 while the pier is visible. Unreal still applies the player's reflection method and quality limit. Compare the moon and reflected windows in Moonlit Bay at rest and in motion, then check the camera on the road after leaving.

Keep fireflies and waterfall spray in `NS_Shore`, separate from the catch effect `NS_Spray`. Each trip starts 61 firefly candidates. Niagara hides those crossing the float. Whispering Falls adds 29 streaks and 33 basin drops for each of four cascades. The paired entries in `User.Cascades` come from the same lips, widths and drops used by the water sheets. `M_Flurry` shifts the streak tips sideways so they stay on the curve.

Use the water's 30 Hz sample for `User.ShoreTime`. Send seconds within the current 256-second block and the count of complete blocks separately to keep individual frames distinct on long trips. Run `make smoke` for particle positions, firefly and waterfall colours, the clock boundary, Reduce Motion and clearing on return. Run `Quest.Environment.FishingWater` for all eight palettes and counts.

For the banks, run `Quest.Environment.FishingScenery`. Draw the sky, clouds and luminous Rift in `Landing::Prepare` before adding terrain in `Landmarks`. The test checks every physical vertex from that boundary, the whole bank and the moving boat. Both ridge dyes must carry rock because the blend starts from the upper dye. Keep snow, ice and crystals distinct. Coral uses the porous bone finish. Check leaf winding in addition to the normals, since Unreal flips the normals on back faces. Check the shared span at Rushing Creek, Floating Isles parts 1–3 and Resonance Fault part 3.

Run `survey` during a cast and again after returning. The pier shares `GroundPart` and `M_Verge` with the surroundings. Check the water body and the shore separately from the pier. The rod, line, pail and handle each use `M_Meadow` on their own component. They should disappear from the visible survey after the return.

### Select a surface

Use `Finish(Grain::Steel, 0x7191ac)` for a named finish. Optional roughness, metal fraction and emission override its defaults. `Shade` preserves the material. `As` changes the substrate of an existing dye while retaining emission. Plain `Finish(RGB, ...)` keeps older film sources working.

For regular bands on fitted gear, use [Harness::Inlay](Source/Quest/Harness.h) to put the join on a row or column. Give each strip its last grid line and its own finish. Both sides keep the same position, normal and dye. On an articulated finger, copy the joint weights too. Check both triangles of the bevel in `Quest.Environment.SharedSteel` and exercise the grip in `Quest.Environment.Fabrics`.

For an edge that turns a corner, use `Harness::PanelRows` on successive ranges of the original grid. For example, the two halves of the toe cap meet at the first and last columns of the boot upper. On brushed hip guards, evaluate the local wear using each side’s own starting roughness. On wrapped linen, keep the continuous grid for `WrapGrain`.

On the 3D Loom, use [the weapon finishes](Source/Quest/Forging.h) for shared alloys. Keep luminous filaments separate from the metal that supports them. Large metal and stone stems normally turn into smooth cylinders. [Weaving](Source/Quest/QuestLandscapeLoom.cpp) preserves the authored sides on its ground and background meshes. The `Quest.Environment.LoomSurfaces` test checks the built sections across zones 31–50.

In the [dungeon](Source/Quest/QuestChamber.cpp), keep the coin faces and polished rims non-emissive. They reflect the room lamp as the lid opens. Keep glints on the separate effect mesh and map the oak along the moving staves with `AlongTimber`. `Quest.Environment.DungeonSurfaces` checks the built room sets, the moving props and the [crypt](Source/Quest/Locations.cpp). Only the distant sky quad uses plain colour on the backdrop.

[Grain.h](Source/Quest/Grain.h) sets the repeat width in centimetres and the mean roughness and metallic values. Each role occupies two consecutive slices of the linear BC7 array `/Game/T_Grain`. Slice `2 * role` stores signed U and V height gradients in alpha and green, temperature in red and textile nap in blue. The next slice stores a dye multiplier divided by two, roughness offset plus one half, metal coverage and cavity. The generator differentiates across wrapped edges before Unreal filters the mips. Add roles at the end so existing indices keep their meanings.

Vertex alpha normally selects the role. Company and Deep surfaces keep the original dye and lighting channels. They use UV3.y for the role plus 0, 64 or 128 to aim the warp along local Z, Y or X. UV1.y holds the negative repeat width. Positive values keep the original specular channel on older meshes. UV2 and UV3.x hold rest coordinates on moving meshes. Static Deep scenery uses its local position. On runtime scenery UV3.y remains available for wind and motion. Keep the role constant across a triangle. A shared patch splits the minority corner at a material seam. Animated cloth keeps a single weave across its painted embroidery so the vertex order matches the solver.

### Share a finish between a recruit and a Deep prop

Import `Finish` from [fabrics.py](Tools/fabrics.py). Give the recruit’s plate `Stuff(0x7994ae, finish=Finish('Steel'))` and a separate strap `Stuff(0x684122, finish=Finish('Leather'))`. Keep the rim and lining on their own faces. Use `Fabric('MilledWool')` in the garment map for the lining. The recruit’s dye zones remain in vertex alpha.

For an axle use `mason.Stuff(0x496076, finish=Finish('Steel', scale=.75, wear=.2))`. The scale shortens the repeat on this part and wear lowers its roughness. Deep’s `Paint` and `props.sheet` accept the same finish. The profile supplies roughness and metallic values. Set the dye and glow locally. Leave the finish unset for intentional legacy paint and use the textile helpers for cloth.

On Deep structures, point wood grain down each beam and cord along each run. `works.tube_grain` uses each segment’s direction, including the bends in a closed coil. Use `stuff.finished(Finish('Stone'))` to reuse a dye on a different substrate. A wet or glazed surface can set `polished=.34` to keep its chosen roughness under the grain.

For a connected sculpture, use `Model.clay(..., finishes={tag: Finish('Horn')})` to give one part its own surface. If the new tag divides an existing colour, map it back to that original part with `paint_ids` so the seeded dye stays the same. A boundary face takes its most common finish, with ties resolved inside the sculpture. The exporter writes the chosen profile at the face corners, preserving shared points, normals, room cuts, glow, wear and construction order. Leave light cards, painted shadows and other deliberate effects on their original channels.

Steel has index zero. Inside Blender, a missing selection is `-1`. The exporter checks the selection against the repeat and rejects faces that mix roles. It writes the original spare channel for paint. Unreal distinguishes steel by its negative repeat. Run `python3 -B Unreal/Tools/check_fabrics.py` to read these channels back from the FBX files.

### Choose a textile

[Issue 213](https://github.com/stphung/quest-unreal/issues/213) uses the same cloth in the world and on the characters. Pick the substrate by construction. A red pennant, a red sleeve and a red chair can keep the same dye.

| Finish | Use it for | Read at arm’s length |
| --- | --- | --- |
| WashedLinen | Hero scarves and cape tails, wraps, light shirts, bandages and headcloths | Fine plain weave with uneven lengths of flax |
| MilledWool | Tunics, trousers, hood, cowl, padding, quilts and bedding | Soft broken twill, flattened where it rubs. The main cape uses the heavier 1.12× cut |
| CutVelvet | The Architect’s Seat and selected ceremonial hangings | Short directional pile that turns with the panel |
| Canvas | Tents, sacks, sails, field standards and work clothing | Heavier crossings and a dry face |
| Satin | Dress ribbons, ceremonial flags and woven silk | Long floats, a softer glint than metal |
| Cord | Thread, rope, guy lines and fuses | Twist along the strand |
| Braid | Narrow textile bindings and stitching | Opposing strands at a bound edge |

The repeat is the width of one tile. Washed linen has 112 ends in 14 cm (about 1.25 mm apart). Canvas has 76 in 18 cm (about 2.37 mm apart). Keep the same scale on a larger model made of the same yarn. [The shared finish](Tools/finish_graph.py) reads the direction of the warp from the cut and uses the camera angle for the sheen. This approximates brushed pile without another texture fetch. Filtered colour and roughness remain as the relief fades between about 1.4 and 6 source texels per screen pixel.

Use the existing builder that owns the surface.

- **Runtime.** `Dye.Woven(Grain::Canvas, .82f, .75f)` keeps the dye and glow, scales the tile to 82% and presses the face with 75% wear. Scale defaults to one and wear to zero. Start with the warp up, or save `FirstVertex()` before a static strip and call `AlongGrain(First, Axis)` after it. Use `Pattern` with the unbent cut for a moving sail. `Mesh::Cloth` requires a textile. Use `Sheet` for a sheet of another substance.
- **Heroes.** [The shirt and trousers](Tools/figure.py) use the skeleton in its rest pose to turn the grain at the shoulder and hip. Keep each leg continuous through the knee. Use `WrapGrain` on a rolled strip with a repeated end column. Pass `true` for a closed cross-section such as the scarf. After sizing the outfit, call `FitWeave` once on the resting garment. It measures the fitted wool and velvet in centimetres and rounds the number of repeats around each band so the ends meet. Keep the two rolled facings on Aspen, the single tab on Rowan and the rawhide edge on the riding coat separate. Use the cape’s flat pattern for the moving wool and linen tails. Leave the fitted coordinates alone during animation.
- **Recruits.** [weaves.py](Tools/company/weaves.py) dresses common panels. Override a part by adding `'apron': Fabric('Canvas', scale=.82, wear=.75, axis='x')` to a class’s `FABRICS`, as on the Saboteur. Axes are local to the model. Repeated and mirrored parts share a name. Keep personal colours in `OWN` and list dyed non-cloth in `DYED_PAINT`. Use `Stuff(..., finish=Finish(...))` for solid parts. Grade trim progresses from Iron through Bronze and Steel to Gold. Keep mail separate from plate. Use Leather on broad panels and Rawhide on wraps, even in the same dye. On Scout leaves only whole border polygons take the trim. Cloth corners keep the edge colour without metallic response or glow. The exporter rejects unnamed metal. Preserve the portrait’s skin, lip and scar IDs through thinning. Hair and eyes retain their own specular channels.
- **Deep.** [props.panel](Tools/deepset/props.py) supplies plain canvas. Give a drape `fabric=Fabric('Satin', axis='y')`, or pass `Textile(0xb29a66, fabric=Fabric('Canvas', wear=.3))` to a builder which takes a [mason](Tools/deepset/mason.py) material. Keep the selector with the repeat if you emit faces yourself.
- **Encounters.** [skin.Textile](Tools/bestiary/skin.py) distinguishes a cloth patch from another part using the same palette. Use `Textile('Satin', dye)` for a vertical drop and `Textile(Fabric('Satin', axis='x'), dye)` for a horizontal ribbon. The first corner supplies the finish and direction for each face. Light can vary across corners with that finish. Where the next corner belongs to a different material, the face retains its own light. Keep the crawler’s body, bone and eye dyes distinct in the palette. Use an explicit `Coat` on an individual part that shares another material’s dye.

Keep a hanging panel’s flat cut through the folds. On the [dungeon banners](Source/Quest/QuestChamber.cpp), the warp runs down the cloth and the side piping. Measure the rounded piping by arc length across its width. `WrapGrain` fits whole repeats around the first axis, which can squeeze a wide tile into a narrow open edge. On the [fishing boat](Source/Quest/QuestShore.cpp), use the same cut for the sail and its embroidery, and the resting boat frame for the rigging and ports. Check `Quest.Environment.DungeonSurfaces` and `Quest.Environment.FishingScenery` after changing either pattern.

The dark tread of each boot uses Rawhide, including its underside. The recessed seat in a jewel takes the rim’s metal with a rougher finish and no emission. Check `Quest.Environment.Fabrics` and `Quest.Environment.SharedSteel` after changing either builder.

Legacy Linen, Wool and Velvet still serve old meshes and borrowed finishes. Keep book leaves, scrolls, the Night Moth’s wings, the Choir Below’s anatomy, the Shuttle Core’s enamel, the carved talisman, horsehair, leather laces, stone figures, luminous paths, reflected sails and plants on their own paths. A name such as “veil” or “silk” can denote a creature’s anatomy. Flat symbols and HUD art have no surface shader. Portraits use the exported equipment colours and finish values.

### Check the riding coat under armor

Equip Common Leather Armor on both heroes and use `look 0 165 0 34 -89` in the playtest. Inspect the red velvet tab, its steel binding and the join to the wool behind it. Check a stride and a sword swing, then use `look away` to review the same outfit at play size. The bare mannequin hides this assembly.

For a narrow border, give the trim and the panel their own rows of triangles in [Tassets](Source/Quest/Traveler.cpp). Evaluate the same position and normal on both sides of the join, with each side’s own dye and finish. A single row of differently coloured vertices can give half a cell to each finish. The result looks like teeth even in Unlit view. Keep the fitted coat’s solver grid intact. `Quest.Environment.Fabrics` checks the emitted sections after fitting.

### Add or test a fabric

Append a role immediately before `Count` in [Grain.h](Source/Quest/Grain.h). Supply an integer width in centimetres, roughness, zero metal and a positive nap strength. [fabrics.py](Tools/fabrics.py) reads this same file in the staged Blender build. Keep textile IDs below 64. Give the role a seamless tile in [grain.cpp](Tools/grain.cpp), update the textile range in `cloth()` of [finish_graph.py](Tools/finish_graph.py), the sample pages in [Debug.cpp](Source/Quest/Debug.cpp) and [material_study.py](Tools/material_study.py), and the coverage tests in [test_fabrics.py](Tools/test_fabrics.py). Keep the old indices stable.

Run `python3 -B Unreal/Tools/check_fabrics.py` to regenerate a work apron and a tent panel twice in a temporary folder. The check varies their shared canvas and reads the FBXs back, including independent dyes, light and selectors. Missing finishes and broken selectors must fail. Rebuild with `./Unreal/play.sh --build`. Run `make check-engine` on a quiet machine. It runs the Blender check and `Quest.Environment.Fabrics`, which inspects the actual Unreal mesh sections for a rolled scarf, binding, moving sheet and capes with one or two tails. Check the reference, a real costume and a moving prop on Smooth.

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

### Compare the original 32 surfaces and the fabrics

Start another playtest after the commands above. Pages 2, 4 and 6 show the remaining materials in colour. Pages 3, 5 and 7 show them with the same grey dye. For a blind review, use these commands with the default 1600 × 900 playtest window. Stay on the same road with the same sun. The study crops the interiors of the 32 curved faces and removes colour without changing contrast or brightness. Write down a name for each square row by row before checking the separate answer key. Use a new output folder for each review.

```sh
python3 -B Unreal/Tools/playtest.py --account materials start
python3 -B Unreal/Tools/playtest.py --account materials shot neutral2 jump.zone:1 speed:0 "send Debug:Close" "look materials 3" "wait 3"
python3 -B Unreal/Tools/playtest.py --account materials shot neutral3 "look materials 5" "wait 2"
python3 -B Unreal/Tools/playtest.py --account materials shot neutral4 "look materials 7" "wait 2"
python3 -B Unreal/Tools/playtest.py --account materials shot fabrics "look materials 8" "wait 2"
python3 -B Unreal/Tools/playtest.py --account materials shot neutral5 "look materials 9" "wait 2"
python3 -B Unreal/Tools/playtest.py --account materials stop
python3 -B Unreal/Tools/material_study.py Unreal/Saved/Playtests/materials/Shots/neutral.png Unreal/Saved/Playtests/materials/Shots/neutral2.png Unreal/Saved/Playtests/materials/Shots/neutral3.png Unreal/Saved/Playtests/materials/Shots/neutral4.png Unreal/Saved/Study --fabrics Unreal/Saved/Playtests/materials/Shots/neutral5.png
```

Pages 8 and 9 compare washed linen, milled wool, cut velvet and canvas above satin, cord, braid and the Saboteur’s cross-cut work canvas. The original 32 samples stay in `study.png`. With `--fabrics`, the eight new samples go in `fabrics/study.png`, with a separate key. Use `--seed` to repeat a shuffle. Keep all crops and keys private.

Keep the art review separate from the source checks. The latter compare the layer names, parameters, dimensions, channel ranges and deterministic output bytes. They cannot tell whether someone will recognise polished gold without its colour.

### Find surfaces that are still plain paint

A palette in the source says what a surface was meant to be. The survey reads what the finished mesh carries, which is also what the material reads.

```sh
python3 -B Unreal/Tools/playtest.py --account materials start
python3 -B Unreal/Tools/playtest.py --account materials do jump.zone:20 popups "wait 1" "send Text:s" "wait 3"
python3 -B Unreal/Tools/playtest.py --account materials do survey > soulforge.tsv
python3 -B Unreal/Tools/playtest.py --account materials do library > library.tsv
python3 -B Unreal/Tools/playtest.py --account materials stop
```

Run each report on its own. Other orders print to the same place. After travel, check that the destination is visible before sampling. The zone ID can change before the scenery does.

- `survey` reads the material on each visible mesh component drawn in the last quarter second. `binding` distinguishes an explicit slot override from the component default. `material` names the assigned material or instance and `parent` names its root. Check the actual game state for each variant. This report does not inspect individual Niagara particles.
- `bindings` adds a `draw` column. Rows marked `screen` meet the same test as `survey`. Rows marked `unconfirmed` had a recent render but no recent on-screen timestamp. This can happen with the Captain in `film Deep 14.4` on Metal or with a shadow pass. Use these rows to inspect overrides and compare with a matching shot before claiming visibility.
- `library` uses the Asset Registry to find static and skeletal meshes throughout `/Game`, including the modular heads and mannequin bodies. An imported model can legitimately save WorldGridMaterial and pick up its real material in play. `decoder` names the layout used to read the exported attributes, inferred from the family for figures and Deep models. Niagara meshes, portraits and mannequin bodies use their saved material. A single UV channel suffices to measure an ordinary slot. A projected finish without UV1 is `Unavailable`. Confirm runtime overrides separately.

The report walks **all** available LODs on a component, including sections that may be occluded. Both live reports skip disabled skeletal sections and slots hidden on each LOD after material remapping. For example, a helm hides the hair and pins while a crown leaves them visible. The saved library keeps every section. Compare the same LOD across samples. Summing LODs would count alternate versions of the same model. Area is in square centimetres before animation.

Within a part, LOD, section, slot and finish, the report groups triangles by these attributes.

- `dye` and `look` sample the first vertex for comparison with earlier reports. Dye uses one hex digit per channel. Look is `lit` above .3 glow, `metal` above .15 metal and `matt` otherwise.
- `axis` gives the packed local warp direction (`z`, `y` or `x`). A dash means there is no valid packed direction. Check fitted and hand-mapped patterns on the model.
- `metal_corners` and `lit_corners` count how many of each triangle’s three corners exceed those thresholds independently. One corner can count toward both. A dash means the survey could not decode the response. Compare `Painted` rows with three metal corners to those with one or two before assigning a finish to an entire part. Sum `faces` across the new columns to compare with older surveys.

`Missing` means no material and no decoder. `Other` means a material outside the shared finish graphs, such as a flame card. `Mixed` flags corners with different finishes or packed axes. `Invalid` flags a bad selector, including a named packed finish without UV3. The terminal marks unknown numeric IDs `INVALID`. `Unavailable` means the mesh or its buffers could not be read. `Empty` marks a section without faces and `Unused` a slot without a section in any LOD. A value of -1 means there is no corresponding index.

`Painted` is not a fault by itself. Glow, water, distant scenery and small painted marks stay plain on purpose. Start with rows that are both `Painted` and `metal`, then judge them in the game. One scene shows only what it draws, so an empty survey says nothing about the others. The numbers are for finding candidates and are not a check that must pass.

For imported figures and legends, Unreal Data Validation uses the same decoder as `library`. Each LOD needs vertex colors, UV0 through UV3 and at least one named finish. Each triangle must agree on its finish and packed axis. Only Rowan, Aspen, the Captain and Company recruits still allow whole triangles of plain paint. Fix the source mesh or exporter and reimport if a check names a bad LOD or triangle. Triangle numbers refer to Unreal’s index buffer after import. Use `survey` in play to check which material actually draws it.

### Use the library in another material

A new color, prop or garment needs no new material. Choose a finish on the mesh as above. The ten parents (Meadow, Verge, Flurry, Defeat, Company, Vision, Squall, Deep, DeepWorks and Hide) already call the same functions in `/Game/Functions`, built by [finish_graph.py](Tools/finish_graph.py).

| Function | What it does | Who calls it |
| --- | --- | --- |
| MF_VertexRole | Reads the finish from vertex alpha and the resting position from UV2 and UV3.x | Meadow, Verge, Flurry, Defeat, Vision, Squall |
| MF_PackedRole | Reads the finish and warp direction from UV3.y, where alpha holds dye or light | Company, Deep, DeepWorks, Hide |
| MF_Finish | Turns the finish, dye and wear into base color, roughness, metal, specular, normal and occlusion for Unreal’s Default Lit model. Hide asks for Two Sided Foliage, so that light comes through its fins | All ten |

A new parent is only for behavior that no parent has, such as another kind of masking. Place one role function and MF_Finish with `Graph.call`, connect all of their inputs, then add that behavior around them. Keep dye, wind, defeat, sleep, growth and emission in the parent. Add the parent to `SURFACES` in [build_art.py](Tools/build_art.py) and to `PARENTS` in [test_build_art.py](Tools/test_build_art.py), which rejects an open input or a second copy of the shared shading. Register the decoder in `FINISHES` in [validate_scenery.py](Tools/validate_scenery.py) and require the scenery validator for the parent in [check_assets.py](Tools/check_assets.py). This checks the saved graph after Unreal reloads it.

**M_Verge** and **M_Vision** move leaves and cloth in World Position Offset. Use `Graph.wind_time` for that displacement. Unreal’s Previous Frame Switch selects the last submitted `BreezeSeconds` on the velocity pass. [Breeze.h](Source/Quest/Breeze.h) tracks the presentation clock separately for the road, Haven and individual film materials. Keep lighting and growth on the current sample. After a cut, seek or rebuild, start both samples together. Test with `Quest.Environment.WindHistory` and Data Validation, then inspect motion vectors and reprojection during play and on a held frame. Pausing a battle can leave the scenery moving.

**M_Company** uses native material expressions for individual dyes. [Descent.cpp](Source/Quest/Descent.cpp) writes Hair and Cloth as four-component vectors starting at Custom Primitive Data indices 0 and 4. Vertex alpha below .45 selects cloth. From .66 to 1 the hair tint fades into undyed skin. The dyed color feeds both the shared finish and emission. Keep the finish selector in UV3.y and the resting position in UV2 and UV3.x so grain stays on the moving outfit. Hide uses the same resting coordinates.

**M_Deep** and **M_DeepWorks** use local position for the grain so it moves with the piece. Only M_Deep takes StoneRelief from Custom Primitive Data index 0, off by default. [Halls.cpp](Source/Quest/Halls.cpp) sets it on the carved wall and clears it on reuse. Unreal Data Validation checks these saved connections as well as the dye slots. The editor test `Quest.Environment.StoneRelief` loads halls 2, 3 and 2 on the same components. It checks the live slot and value on each piece, a winch and an outpost. Check the roster, a moving piece and adjacent plain props in play after changing them.

**M_Hide** is the skin of the Storm Leviathan. [wet.ush](Tools/wet.ush) lays running water, the light within and the eyes over the finish. The coat in [varnish.py](Tools/bestiary/varnish.py) keeps how thin the web of a fin is in the fraction of the finish code, so a role on this parent is a whole number plus up to .48. MF_PackedRole rounds that away.

**M_Squall** is the body of the Undying Storm. [squall.ush](Tools/squall.ush) breaks the finish into rock with lightning in its cracks and lets cloud boil over the rest. Metal above .26 is rock and a light above .45 burns, whatever the role says. [swell.ush](Tools/swell.ush) heaves the cloud and drives the halves of a body that was cut apart.

The sea, the thrown water and the storm sky ([M_Sea, M_Spume and M_Tempest](Tools/vision.py)) carry no finish. Their look is all in [sea.ush](Tools/sea.ush), [spume.ush](Tools/spume.ush) and [tempest.ush](Tools/tempest.ush), and [OpenSea.h](Source/Quest/OpenSea.h) builds what they are drawn on.

Edit MF_Finish to change a finish everywhere. Edit [Grain.h](Source/Quest/Grain.h) or [grain.cpp](Tools/grain.cpp) to change one finish. An override on the mesh, such as a wear or a repeat scale, stays with that mesh.

### Choose a projection and normal

Use the board's long axis for timber and the unbent pattern for cloth. A pre-skinned position gives the bind pose, which can already contain a folded cuff or a rotated plank. The authored rest coordinates preserve the direction and spacing of the grain through those bends.

For playable scenery, scope `Mesh::FinishCuts` to the builder so that both smooth and hewn wooden shafts include the ends. For moving parts, map from the part's own resting origin, as on the [fishing reel](Source/Quest/Locations.cpp). For a ring with mixed finishes, supply the rest coordinates to `Mesh::Patch` so both copies of a split corner keep the correct projection. The [cart wheel](Source/Quest/QuestLandscape.cpp) closes the wood grain on a whole repeat while the iron tyre keeps its original coordinates.

Check the input types with Unreal's `MaterialEditingLibrary.get_material_function_inputs` before substituting an [engine function](https://dev.epicgames.com/documentation/en-us/unreal-engine/texturing-material-functions-in-unreal-engine). The following distinctions matter in 5.9.

- WorldAlignedTexture, LocalAlignedTexture and WorldAlignedNormal take a Texture2D. Their three projections sample one map. A named surface reads two slices of a Texture2DArray selected per face, with three projections each. DetailTexturing also takes separate 2D diffuse and normal maps.
- FlattenNormal and BlendAngleCorrectedNormals take normal vectors. The green and alpha channels of the first slice hold slopes in the resting shape. MF_Finish projects them onto the deformed surface before it builds a normal. HeightLerp needs a height field. Neither slope channel stores height.
- FuzzyShading can brighten a rim. Cloth also needs the direction of the warp and the satin highlight. SimpleGrassWind takes speed, intensity, weight and an additional offset. [Verge](Tools/breeze.ush) needs the presentation clock to reproduce the same gusts during replay.

Three pieces of custom shader code remain in the shared finish and Deep relief.

- **[named.ush](Tools/named.ush) and [painted.ush](Tools/painted.ush)** read the textures behind a branch. Unreal’s If node evaluates both sides, so native nodes would read all ten textures on every pixel instead of six or four.
- **[vault.ush](Tools/vault.ush)** keeps the relief on the Deep’s flat vault faces, where the stored tangents are zero and the tangent transform loses it.

The importer has no renderer. It saves a graph whose shader cannot compile. Run `make check-engine` and look at all ten parents in the game after a change here.

The hero sculpts carry one layer per authored patch. Cloth and seams can differ, even where their dyes are identical. Hair and eyes keep their previous highlights. The array has 78 linear BC7 slices, 512 × 512 each. Including the lowest block-sized mips, the full chain takes 27,265,056 bytes before platform alignment and streaming. The seven new pairs add 4,893,728 bytes.
