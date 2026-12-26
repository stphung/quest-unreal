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

- **Other clothes.** `Cast` comes before `Draft` and says what the hero wore when the moment came and what they wear now. Point `Actor::Gear` at the outfit for each shot. Until the scene begins, the hero on the road stays in the old one.
- **Hands and knees.** `Actor::Kneel` puts the right knee down. `Give`, `Hilt` and `Steel` carry the weapon to a place in the scene, and `Bare` leaves it there.
- **A body that feels it.** `Sway`, `Twist`, `Bank`, `Breath`, `Shrug`, `Tip`, `Lids` and `Eyes` move the weight, the chest, the shoulders and the face while the feet stay. Start with the breath and the weight, and let the head and the hands follow a moment later. `Move` in [FirstPrestige.cpp](Source/Quest/FirstPrestige.cpp) does a whole scene this way.
- **Hard work.** `Lead` and `Rear` move each boot, and `Crouch` bends the knees, so that a whole body can throw its weight into something. `Deck` tips the ground under the feet, and `Rod` puts a fishing rod in both hands. [LeviathanLanded.cpp](Source/Quest/LeviathanLanded.cpp) uses all of them.
- **Sea and storm.** [OpenSea.h](Source/Quest/OpenSea.h) has waves that carry things, and thrown water in sheets, strands and drops. `Heaven` is a sky with clouds that lightning lights from inside, and `Fork` is the stroke. A `Beast` is a creature of the game with wet skin.
- **A fight.** `Guard` takes the weapon in both hands, and `Stance` is the pose. `Rowan::Flow` finds it from a row of keys, so that one blow runs into the next. `Toes` lifts the heels of a run, and `Aloft` takes the shadow of the boots away while nothing is under them. In the air, tip the whole body with `Deck` and move `Feet` so that it turns about its middle. Hold still for half a second before the great blow, and let `Score::Hush` hold the sound with it. Watch a blow at 20 frames a second. [StormsEnd.cpp](Source/Quest/StormsEnd.cpp) runs, climbs, falls and kneels this way.
- **A giant.** `Bestiary::Loom` poses a spirit at any size from one `Whirl`: chest, head, hands and claws. A giant is slow, and its hands arrive after its body. It needs its own surface, or it looks like a toy. `M_Squall` is cloud with lightning in it, and `Beast` takes the name of a surface. For `M_Smoke`, `Detail` and `Soft` are the grain and the edge of the puffs around it. From close by a shape with cloud painted on it looks like rock. `Bare` leaves only its lights, and puffs along its bones make the body. Let each puff draw its lots before anything is left out, or all of them flicker.
- **Stormbreaker.** Ask `Stormbreaker()` in [Scenery.h](Source/Quest/Scenery.h) for the weapon. No scene names a model for it.
- **Far country.** `Mountains` and `Firmament` paint worn mountains and a sky in the light of one hour, from [Highland.h](Source/Quest/Highland.h). Give each range its own seed and look at several before you choose. Keep the bottom of the nearest one behind a hill or trees.
- **Something that changes hands.** A thing that has just appeared is dark for one picture. Show it under the ground first, and lay it just below the old one before that goes.
- **Another time of day.** Give each sky its own `Shot::Sky` number, so that its light reaches the set.
- **A moment that comes again.** A film that is `Passing` is a short transition. It has no bars, never waits, any key ends it, and it stays away with reduced motion. [FirstPrestige.cpp](Source/Quest/FirstPrestige.cpp) makes the film of the first prestige and the few seconds of every later one from the same set.

[Cinema.h](Source/Quest/Cinema.h) describes each part. [Scenery.h](Source/Quest/Scenery.h) has trees, stones, marks and mountains. [QuestTerrainArt.h](Source/Quest/QuestTerrainArt.h) has the rocks and plants of the zones, and [Score.h](Source/Quest/Score.h) the instruments. Move a part there when a second scene wants it, and don't copy it.

## Look at it

```bash
python3 -B Unreal/Tools/playtest.py start
python3 -B Unreal/Tools/scene.py stills Haven 1.5 8 12.4 20
python3 -B Unreal/Tools/scene.py film Haven /tmp/haven.mp4
python3 -B Unreal/Tools/scene.py pace Haven
```

Then trigger it as a player would, from [the jump](PLAYTEST.md#jump-to-any-point-in-act-i) just before its moment. Skip it, watch it again from Journey, and let it play while nobody is there.

## What the Haven taught

- **Tell it with pictures.** Give the scene a beginning, a turn and an end. Let every shot show one thing that the shot before didn't. A caption may name what is felt, never explain what is seen.
- **Build the real thing.** If the game already has a place, a creature or a weapon, show that one and improve it for both. Never make a second version.
- **Depth sells it.** Put something dark and close at the edge of the frame, the hero in the middle, and pale layers far behind. A flat backdrop is the first thing that looks cheap.
- **Light has one source.** Choose where the sun is, then keep it there through every shot. Add lamps only where something glows. The bounced light does the rest. [RegionLight.cpp](Source/Quest/RegionLight.cpp) sets it up.
- **Nothing stands still.** Grass, smoke, dust, flags, birds, embers and the cloak all move. So does the camera, slowly, with an ease at both ends.
- **Nobody just stands there.** In a quiet scene too, the hero breathes, shifts their weight and looks at what happens, and hard work looks hard. Judge it on the film, one picture at a time, never on stills.
- **Contact matters.** Look at the feet, the hand on the stone and the weapon through every cut. `Actor.Walk` and `Steps` drive the feet by distance, so that a boot never slides.
- **Effects follow weight.** Something heavy raises dust, throws light on its surroundings and is heard. An effect that lights nothing looks pasted on.
- **Both heroes, both ends of the gear.** They stand for every body that players will make. Look at Rowan and Aspen, in starting clothes and in the last armor, with a helmet and without, and with a long and a short weapon.
- **60 frames a second** at the default Smooth, on the first play too. Trees that don't cast shadows, fewer sides far away, a shorter shadow distance and lamps that cast shadows only when they are close paid for most of it. The shadow of a large moving thing costs more than all the smoke around it. Check for other copies of Unreal before you trust a number.
- **The first version that works is a draft.** Go through the whole film picture by picture, write down what looks cheap, and fix the worst three. Do that again until nothing on the list would bother the player.
