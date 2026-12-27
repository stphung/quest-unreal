# Making a cinematic for a big moment

[Issue #33](https://github.com/stphung/quest-unreal/issues/33) lists the moments of Act I that get one. The discovery of the Haven is the first and sets the quality: [HavenFound.cpp](Source/Quest/HavenFound.cpp) for the picture, [HavenScore.cpp](Source/Quest/HavenScore.cpp) for the sound. Watch it before you start.

## What every scene keeps to

- It plays live with the player's own hero and gear. It never looks like stock footage of somebody else.
- It plays once per account, can be skipped at any time and can be watched again from Journey. [Theater.cpp](Source/Quest/Theater.cpp) and [Playbill.cpp](Source/Quest/Playbill.cpp) do all of that.
- Quest keeps running underneath. Nothing about timing, rewards or saves changes.
- One moment has one scene. The card with the numbers comes after it, over the last shot. The five fracture regions and the Gateway already have theirs below ground, where a core wakes or the ring opens. [Descent.cpp](Source/Quest/Descent.cpp) plays them, so don't add a film for the same moment.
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
- **Contact matters.** Look at the feet, the hand on the stone and the weapon through every cut. Set `Actor.Walk`, and move `Steps` by the distance over `Actor::StepLength`, the stride of the hero in play. The boots then plant, roll and lift by themselves, on a slope as well. Give `Actor.Ground` for stairs. [How heroes walk](WALKING.md) holds the study behind it. Change the walk there, never in one scene.
- **Effects follow weight.** Something heavy raises dust, throws light on its surroundings and is heard. An effect that lights nothing looks pasted on.
- **Both heroes, both ends of the gear.** Look at Rowan and Aspen, in starting clothes and in the last armor, with a helmet and without, and with a long and a short weapon.
- **Measure frame time** on the first play at Native and aim for 60 frames a second on Smooth. Keep the player’s graphics settings through every cut. Trees that don't cast shadows, fewer sides far away, a shorter shadow distance and lamps that cast shadows only when they are close paid for most of it. Check for other copies of Unreal before you trust a number.
- **The first version that works is a draft.** Go through the whole film picture by picture, write down what looks cheap, and fix the worst three. Do that again until nothing on the list would bother the player.
