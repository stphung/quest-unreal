# Making a cinematic for a big moment

[Issue #33](https://github.com/stphung/quest-unreal/issues/33) lists the moments of Act I that get one. The discovery of the Haven is the first and sets the quality: [HavenFound.cpp](Source/Quest/HavenFound.cpp) for the picture, [HavenScore.cpp](Source/Quest/HavenScore.cpp) for the sound. Watch it before you start.

## What every scene keeps to

- It plays live with the player's own hero and gear. It never looks like stock footage of somebody else.
- It works for any hero, also one that doesn't exist yet, because players will shape their own. A scene never asks whether it has Rowan or Aspen, never carries a number that fits only one of them, and is never recorded in advance. Take the body from `Cast` and ask `Measure` how tall, broad and long in the arm it is. A test refuses the names in a scene's file.
- It plays once per account, can be skipped at any time and can be watched again from Journey. [Theater.cpp](Source/Quest/Theater.cpp) and [Playbill.cpp](Source/Quest/Playbill.cpp) do all of that.
- Quest keeps running underneath. Nothing about timing, rewards or saves changes.
- One moment has one scene. The card with the numbers comes after it, over the last shot.
- It has sound from its first draft.
- It takes 10 to 30 seconds. The Gateway and the last boss may take up to a minute.
- It gives nothing away about Act II.

## How it fits together

1. **Quest names the moment.** [moments.rs](Bridge/src/moments.rs) already has all of them. It tells Unreal once, on the frame where one happens, and lists those that can be watched again.
2. **A scene is one file.** It has a `Cinema::Film` and a `Cinema::Billing` with the same name as the moment. Nothing else needs to change, so several scenes can be made side by side. Give the billing a name of its own, such as `HavenBilling`.
3. **`Draft`** builds meshes and sound on another thread. It touches only the film's own data. Use `ParallelFor` for the heavy parts.
4. **`Raise`** puts the finished meshes and lamps on the set behind a dark picture.
5. **`Play(T, Shot)`** says where the hero, the camera and the light are at second `T`. It must give the same picture for the same `T`, whatever came before, because a review holds single moments. A new `Cut` number is a new camera angle.
6. **`Set::Skin`** gives the material of a vision, trail or flame, so that `Play` can drive it.

Some scenes need more than that:

- **A fight.** `Actor::Fight` draws the weapon. `Move`, `Blow` and `Aim` play one of the game's own blows, `BlowReach` says how far in front of the feet it lands, and `Hurt` is a hit that the hero takes. All of it works for bare hands and for every weapon.
- **The hero twice.** `Set::Double` gives a second body for the player's own hero, with the same clothes, and `Shot::Image` moves it. `Mirrored` puts it where a mirror would show it. Its surface, [image.ush](Tools/image.ush), can hide it behind a pane, crack it and burst it.
- **Other clothes.** `Cast` comes before `Draft` and says what the hero wore when the moment came and what they wear now. Point `Actor::Gear` at the outfit for each shot. Until the scene begins, the hero on the road stays in the old one.
- **Hands and knees.** `Actor::Kneel` puts the right knee down. `Give`, `Hilt` and `Steel` carry the weapon to a place in the scene, and `Bare` leaves it there.
- **A body that feels it.** `Sway`, `Twist`, `Bank`, `Breath`, `Shrug`, `Tip`, `Lids` and `Eyes` move the weight, the chest, the shoulders and the face while the feet stay. Start with the breath and the weight, and let the head and the hands follow a moment later. `Move` in [FirstPrestige.cpp](Source/Quest/FirstPrestige.cpp) does a whole scene this way.
- **Far country.** `Mountains` and `Firmament` paint worn mountains and a sky in the light of one hour, from [Highland.h](Source/Quest/Highland.h). Give each range its own seed and look at several before you choose. Keep the bottom of the nearest one behind a hill or trees.
- **Something that changes hands.** A thing that has just appeared is dark for one picture. Show it under the ground first, and lay it just below the old one before that goes.
- **Another time of day.** Give each sky its own `Shot::Sky` number, so that its light reaches the set.
- **A moment that comes again.** A film that is `Passing` is a short transition. It has no bars, never waits, any key ends it, and it stays away with reduced motion. [FirstPrestige.cpp](Source/Quest/FirstPrestige.cpp) makes the film of the first prestige and the few seconds of every later one from the same set.

- **A question at the end.** `Ask` returns what the scene offers and the words for yes and no. The picture stays until the player answers, and skipping the film leads to the question, too. A second look from Journey asks nothing.
- **Numbers under the title.** `Tally` counts what the player has done. It belongs to the end of an act; every other moment has its card.
- **A moment that waits.** [ActOneEnds.cpp](Source/Quest/ActOneEnds.cpp) comes whenever the Vessel is ready and the player is there, also hours after it became ready. `Preferences::Note` remembers that this computer has shown it. It leads to the departure: a scene by the name `Cinema::Voyage` if there is one, or else the rendered film. In a build with neither, it ends Act I by itself (`Role::Sequel`). Its words name neither the Vessel nor what comes after.

[Cinema.h](Source/Quest/Cinema.h) describes each part. [Scenery.h](Source/Quest/Scenery.h) has trees, stones, marks and mountains. [QuestTerrainArt.h](Source/Quest/QuestTerrainArt.h) has the rocks and plants of the zones, and [Score.h](Source/Quest/Score.h) the instruments. [Depths.h](Source/Quest/Depths.h) has broken rock, cut stone, chains, lanterns, and people other than the hero. [HavenLand.h](Source/Quest/HavenLand.h) has the valley of the Haven with a place for every room. [Expanse.h](Source/Quest/Expanse.h) has the sky and crystals of Zone 11, [ShardFields.h](Source/Quest/ShardFields.h) the mirrors, islands and stairs of Zones 15 to 17, and [HungryDark.h](Source/Quest/HungryDark.h) the burnt walkers and the teeth of Zones 18 to 20. The road builds with the same parts. Move a part there when a second scene wants it, and don't copy it.

## Look at it

```bash
python3 -B Unreal/Tools/playtest.py start
python3 -B Unreal/Tools/scene.py stills Haven 1.5 8 12.4 20
python3 -B Unreal/Tools/scene.py film Haven /tmp/haven.mp4
python3 -B Unreal/Tools/scene.py pace Haven
```

Then trigger it as a player would, from [the jump](PLAYTEST.md#jump-to-any-point-in-act-i) just before its moment. Skip it, watch it again from Journey, and let it play while nobody is there.

## Add the opening of another region

Five regions open the same way: hired mercenaries break a layer of the Deep, a Power Core wakes below, its light climbs, and the land opens above. [RegionOpens.cpp](Source/Quest/RegionOpens.cpp) plays all of it up to the land. [RedFault.cpp](Source/Quest/RedFault.cpp) adds what belongs to the Red Fault and keeps to that order. [MirrorScar.cpp](Source/Quest/MirrorScar.cpp) and [BlackMouth.cpp](Source/Quest/BlackMouth.cpp) each tell it in an order of their own.

| Moment | Deep layer | Zones | Jump |
| --- | --- | --- | --- |
| `RedFault` | 3 | 12 to 14 | `jump.fault` |
| `MirrorScar` | 7 | 15 to 17 | `jump.mirror` |
| `BlackMouth` | 12 | 18 to 20 | `jump.mouth` |
| `HollowThrone` | 18 | 21 to 23 | `jump.throne` |
| `WailingReach` | 25 | 24 to 26 | `jump.reach` |

1. **Make one file**, such as `MirrorScar.cpp`, with a class made from `RegionOpens` and a `Billing` with the name of the moment. Nothing else needs to change.
2. **`About`** gives the title, three captions, the colour of the core and of its fire, the rock around it, the stone of the wall and the lowest note of the music. Take the words from the region's own card. Leave the alpha of `Heat` at zero for the colours of real heat, or set it to one for a fire of another colour, such as a cold blue.
3. **`Heart`** builds the core, about a meter to each side of its middle. The cage, the chains and the light are there already. Give each region a core of its own shape.
4. **`DraftLand`, `RaiseLand` and `PlayLand`** are the second half, from second `Land` on. The hero stands on 0, 0 and faces +X. The ground gives way at `Split`, the camera moves along it from `Along`, and the last wide shot starts at `Wide`. Keep the hero in its left third, because the card covers the right half. `PlayLand` also has the view for a player who is away. Use the scenery of the region's zones.
5. **Show the cause.** The land may only open where the light arrives. In the Red Fault, `Breaks(X)` gives the second for each place, and the ground, the lava, the lamps and the dust all follow it.
6. **Show only what the player has reached.** The later regions don't appear in an earlier scene, not even far away.

No region may feel like the one before it. The parts are the same, so change what the film is about, and with it the order of the shots, the light, the music and what the hero does. These hooks of `RegionOpens` are there for that:

- **`Below(T)`** says which second of the way below is on the screen, or less than zero on the land. A film can open above ground, go below for a few seconds and come back. `Ends`, `Named` and `Spoken` give the length, the second of the title and the captions.
- **`See`** looks at the way below with another camera, `Lit` dims each lantern, `Hunger` pulls every flame toward the core, and `Stir` adds what else is in the air there.
- **`Leave`** is for ground that crumbles away: say when each spot goes, and `Clear` puts every piece away once nothing is left of it.
- **`Compose`** writes the film's own music. Without it, the region gets the score of the Red Fault in its own key.

| Film | What it is about | Below ground | What the hero does |
| --- | --- | --- | --- |
| `RedFault` | Fire and force | 0 to 17.5 s of 27.6 | Leaps over the ground as it breaks |
| `MirrorScar` | An image that no longer copies | 10.1 to 15.3 s of 32.4 | Wipes a mirror clean, and fights what steps out of it |
| `BlackMouth` | A dark that breathes in | 0 to 7.2 s of 30.2 | Takes a burnt hand, is dragged off, and holds on to the weapon in the ground |

### Where the scenery of the Deep plugs in

What these films show below the ground is a stand-in until the Deep itself is built. It is kept apart from the plain and the land, far away from them, and nothing above ground reads it. Only one of the two is on the set at a time.

| Film | Built in | Put on the set in | Played in | What to replace |
| --- | --- | --- | --- | --- |
| `Deep` | `BuildRing` and `BuildLanding` in [DeepFound.cpp](Source/Quest/DeepFound.cpp) | `RaiseShaft` | `PlayShaft`, from `Drop` on | The shaft, its floors and lanterns, and the landing where the hero and the captain stand |
| `RedFault` and the later regions | `BuildHall`, `BuildSeal`, `BuildAbyss` and `BuildCore` in [RegionOpens.cpp](Source/Quest/RegionOpens.cpp) | `Raise`, up to the call of `RaiseLand` | `PlayDeep`, for the seconds that `Below` gives | The hall with its sealed wall, the shaft with its pool, and the cage that holds the core |
| Each region | `Heart` in the region’s own file | `BuildCore` | `PlayDeep` | The core. Every region has its own, so they all plug in at the same place |

The camera, the people and the times can stay. `Down` is where the place stands, `Middle` and `CoreAt` say where the core hangs, and `WallAt` and `Brink` where the wall and the edge are. `RegionOpens` needs four things from any other scenery: a wall that can break, an edge to look over, a core that can light up, and a way up for the light. The land needs only `Below`.

## Parts for rock, fire and people

- **`Cliff`** turns any smooth surface into broken rock. `Rough` keeps it level under boots, and `Heat` says where it glows and when. `Rubble` is a loose stone, `Ashlar` a cut one, and `Breaks` the broken sides of a slab that comes apart.
- **`EPaint::Magma`** is the material for all of them, from cold stone to running lava. Mark hot stone with `Heated(Stone, Heat, Second)`. `Set::Skin` gives its settings: `Reach` is the present second, `Power` the brightness, and `Flow` the way that lava runs. The look is in [magma.ush](Tools/magma.ush). `EPaint::Passing` is the same rock for things that go: at its `Heated` second it crumbles away with a bright edge.
- **`EPaint::Mirror`** gives back a painted sky, [mirror.ush](Tools/mirror.ush), so that crystals, slabs and the sky itself always agree. `EPaint::Glass` is a clear floor that does the same. Neither costs another view of the scene.
- **`Alive`, `Tremble` and `HalfStep`** are for the hero and for others. `Alive` shifts the weight, breathes and lets the eyes wander, and belongs on everybody who stands. `Tremble` is for ground that shakes. `HalfStep` moves the body and the feet together. Add them after the pose of the scene.
- **`Set::Figure`** and `Player` put someone else on the set. `Stance` says where they stand, look and hold their hands. The captain and the hooded mercenary come from [captain.py](Tools/captain.py).
- **`Mesh::Tiles`** cuts a large piece of ground into squares. The game then draws only those in view, and shadows cost much less. Use it for anything wider than the picture.
- **Lamps** get weaker with the square of the distance in centimeters. An intensity of 10,000 is bright at one meter and gone at five. Give shadows only to lamps close to the camera.

## What the Haven taught

- **Tell it with pictures.** Give the scene a beginning, a turn and an end. Let every shot show one thing that the shot before didn't. A caption may name what is felt, never explain what is seen.
- **Build the real thing.** If the game already has a place, a creature or a weapon, show that one and improve it for both. Never make a second version.
- **Depth sells it.** Put something dark and close at the edge of the frame, the hero in the middle, and pale layers far behind. A flat backdrop is the first thing that looks cheap.
- **Light has one source.** Choose where the sun is, then keep it there through every shot. Add lamps only where something glows. The bounced light does the rest. [RegionLight.cpp](Source/Quest/RegionLight.cpp) sets it up.
- **Nothing stands still.** Grass, smoke, dust, flags, birds, embers and the cloak all move. So does the camera, slowly, with an ease at both ends.
- **Contact matters.** Look at the feet, the hand on the stone and the weapon through every cut. `Actor.Walk` and `Steps` drive the feet by distance, so that a boot never slides. For a leap, a stagger or a foot that is driven back, put each foot down yourself with `Actor::Left` and `Right`: `Stride` takes one step, and `Track` leads the body through its marks. `Walk` alone would leave the body floating there.
- **Nobody just stands there.** The user called an early hero “very still and non-dynamic”. In a quiet scene too, the hero breathes, shifts their weight and looks at what happens, and hard work looks hard. Let the body answer: `Crouch`, `Sway`, `Twist` and `Spread` for the balance, `Lids` and a raised `Palm` against heat or light, and `Gust` for wind that pulls at the cloak and the hair. Judge it on the film, one picture after the other, not on stills.
- **Effects follow weight.** Something heavy raises dust, throws light on its surroundings and is heard. An effect that lights nothing looks pasted on.
- **Both heroes, both ends of the gear.** They stand for every body that players will make. Look at Rowan and Aspen, in starting clothes and in the last armor, with a helmet and without, and with a long and a short weapon.
- **60 frames a second** at the default Smooth, on the first play too. Trees that don't cast shadows, fewer sides far away, a shorter shadow distance and lamps that cast shadows only when they are close paid for most of it. Something that has crumbled, sunk or burnt away still costs its full price until you hide it. Ground that is flat needs no shadow, and scenery that never moves is cheaper with `SetMobility(EComponentMobility::Stationary)`, because lamps then draw its shadow only once. Detailed ground that only has to hold light back can leave that to a plain shape that casts a hidden shadow, as the hole in [BlackMouth.cpp](Source/Quest/BlackMouth.cpp) does. A lamp at zero intensity leaves the set by itself. Check for other copies of Unreal before you trust a number.
- **The first version that works is a draft.** Go through the whole film picture by picture, write down what looks cheap, and fix the worst three. Do that again until nothing on the list would bother the player.
