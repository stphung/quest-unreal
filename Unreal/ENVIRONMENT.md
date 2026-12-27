# Planting a Quest scene

Start with the camera at its closest point. Keep a clear band through the faces, hands, weapon tips and feet. Look at both ends of a tracking shot and several points between them. At Haven the near trunks bookend the walk. The forks and shafts of light move behind the hero. In Sunny Fields the oak frames the keep from one side. In Forest Edge the two crowns leave a window between the fighters.

Use the [terrain brushes](Source/Quest/QuestTerrainArt.h) in the scene's existing scenery mesh. Construct the stand once on arrival. Use a local seed or stable planting index. Never draw from gameplay randomness or rebuild geometry to animate it.

## Firs

Choose a form for the **closest** view the camera will get. These are construction choices made once, with no runtime switching.

| Form | Where it works | What to check |
| --- | --- | --- |
| `FirDetail::Skyline` | A distant ridge facing the side camera | Hide the base behind the ridge. View from the front only. Use the local haze colour. |
| `FirDetail::Stand` | Midground and settlement groups | Vary lean, height and gaps together. Keep a lighter opening for a landmark. |
| `FirDetail::Specimen` | A close tree against sky or architecture | Leave room for drooping arms and raised tips. Check the shadow and the spaces between boughs. |

Pass the foot, a rising vector with positive Z, needle colour, seed and form to `Terra::FirTree`. Spread is a fraction of vertical height. Snow picks out upper surfaces on three-dimensional trees. Set wind to false for static material paths. The road's `Conifer` adapter consumes its old sample count so that later placements stay stable. Cinematic `Pine` uses the same builder. For the Deep, [camp.py](Tools/deepset/camp.py) sculpts the root and the banks. [Descent.cpp](Source/Quest/Descent.cpp) plants the two stands behind those banks, in one component that follows camp visibility.

## Broadleaf trees

1. Sink the foot into the ground. Choose a bend and a crown. Build the trunk with `Bole`. Use `BendPoint` on those same three points to attach limbs and buttresses. The bend control point can lie outside the trunk.
2. Send `Buttress` roots into different patches of ground. Bury the edges and tips. Break up the seams with low plants and stones. Keep the walking surface level.
3. Fork the leader with `Limb`. Overlap a few unequal `Canopy` masses at the forks. Turn the wide axes to follow the growth. Check for a cool underside and a legible crest at play size. Let the regional colour come through.
4. Use `Mesh::Breeze` only on the intended vertex range in a wind-capable material. Hold the attachment fixed. Keep broad trunk and ground vertices outside the range.

## Tree surfaces

Use the existing material array. Bark and Leaf are separate pairs of slices in [grain.cpp](Tools/grain.cpp). Bark has long grooves with broken edges and warmer ridges. Keep the grain aligned with the branch or root using `AlongTimber`. The same map appears on wood-bodied creatures. Include a treant and a sprout in a bark review. Keep ordinary boards on Wood.

`Canopy` uses the Leaf material. The bed has a broad highlight. Pass `true` as its last argument for a near crown. That adds 30 sprays of three folded leaves, with a narrower reflection on the exposed tips. Use the ordinary form for smaller background groups. The extra geometry is opaque and shares the existing mesh. Keep the normal and triangle facing in agreement so the sun reaches the top side. The garden uses the building's existing 1/7.5 material scale. Applying the scale twice shrinks the veins into noise.

## Review

Build following [BUILD.md](BUILD.md). Run `make check` and then `make check-engine` separately. The editor automation test `Quest.Environment.Woodland` checks the generated section, wind channel, repeatability, placement stream and vertex budgets. It does not assess the composition or frame time.

Use a disposable account from [PLAYTEST.md](PLAYTEST.md). Hold Haven at 2.0, 5.1, 11.9 and 28.2 seconds. Inspect a Forest Edge fight, the mountain pass, a snowy bank, the pond, the garden and the camp. Watch for floating trunks, clipped roots, repeated crowns and tangencies against heads and weapons. Compare Native, Smooth and Performance on each target platform before making performance claims. Check Custom separately when changing individual detail settings.
