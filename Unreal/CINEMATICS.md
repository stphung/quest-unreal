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
- **Hands and knees.** `Actor::Kneel` puts the right knee down. `Give`, `Hilt` and `Steel` carry the weapon to a place in the scene, and `Bare` leaves it there. A long weapon rides on the back, but a sword or dagger hangs on the right hip. Set `LeftHip` when the camera only sees the left side, and film the scene with both kinds.
- **A body that feels it.** `Sway`, `Twist`, `Bank`, `Breath`, `Shrug`, `Tip`, `Lids` and `Eyes` move the weight, the chest, the shoulders and the face while the feet stay. Start with the breath and the weight, and let the head and the hands follow a moment later. `Move` in [FirstPrestige.cpp](Source/Quest/FirstPrestige.cpp) does a whole scene this way.
- **Far country.** `Mountains` and `Firmament` paint worn mountains and a sky in the light of one hour, from [Highland.h](Source/Quest/Highland.h). Give each range its own seed and look at several before you choose. Keep the bottom of the nearest one behind a hill or trees.
- **Something that changes hands.** A thing that has just appeared is dark for one picture. Show it under the ground first, and lay it just below the old one before that goes.
- **Another time of day.** Give each sky its own `Shot::Sky` number, so that its light reaches the set.
- **A moment that comes again.** A film that is `Passing` is a short transition. It has no bars, never waits, any key ends it, and it stays away with reduced motion. [FirstPrestige.cpp](Source/Quest/FirstPrestige.cpp) makes the film of the first prestige and the few seconds of every later one from the same set. [Campfire.cpp](Source/Quest/Campfire.cpp) is one that has a card. The card waits until the film is over, and shows at once when the film stays away.
- **A small discovery.** A film that is `Brisk` keeps its bars and its card, and any key goes straight to the card.
- **A hero who kneels.** Lower `Actor::Open`, or a long gust fills the cloak like a sail. The wind follows the clock of the game, so film the scene more than once.
- **How long the player was gone.** `Role::Away` has it in seconds, for the scene of a return.
- **The ordinary view.** Not every moment needs a set. [Arrivals.cpp](Source/Quest/Arrivals.cpp) brings the last boss of a zone and the first steps into a new land with the road's own lens, light and dust. It only ever runs toward the first blow that Quest has set, so nothing waits for it. The card of an achievement appears a few seconds after a new land does, or at the first key. The body of a boss decides how it comes, and a new one needs no entry there.
- **Another colour.** The `Tint` of a vision and the `Burn` of a creature that forms or falls apart are gold and ember unless a scene sets them.

[Cinema.h](Source/Quest/Cinema.h) describes each part. [Scenery.h](Source/Quest/Scenery.h) has trees, stones, marks and mountains. [QuestTerrainArt.h](Source/Quest/QuestTerrainArt.h) has the rocks and plants of the zones, and [Score.h](Source/Quest/Score.h) the instruments. Move a part there when a second scene wants it, and don't copy it.

## Look at it

```bash
python3 -B Unreal/Tools/playtest.py start
python3 -B Unreal/Tools/scene.py stills Haven 1.5 8 12.4 20
python3 -B Unreal/Tools/scene.py film Haven /tmp/haven.mp4
python3 -B Unreal/Tools/scene.py road 8 /tmp/boss.mp4 win
python3 -B Unreal/Tools/scene.py pace Haven
```

`road` films the ordinary view with its sound, from the moment that its orders are given. Quest then follows the clock of the film, so each blow stays in its place.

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
- **60 frames a second** at the default Smooth, on the first play too. Trees that don't cast shadows, fewer sides far away, a shorter shadow distance and lamps that cast shadows only when they are close paid for most of it. Check for other copies of Unreal before you trust a number.
- **The first version that works is a draft.** Go through the whole film picture by picture, write down what looks cheap, and fix the worst three. Do that again until nothing on the list would bother the player.
