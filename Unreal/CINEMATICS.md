# Making a cinematic for a big moment

[Issue #33](https://github.com/stphung/quest-unreal/issues/33) lists the moments of Act I that get one. The discovery of the Haven is the first and sets the quality: [HavenFound.cpp](Source/Quest/HavenFound.cpp) for the picture, [HavenScore.cpp](Source/Quest/HavenScore.cpp) for the sound. Watch it before you start.

## What every scene keeps to

- It plays live with the player's own hero and gear. It never looks like stock footage of somebody else.
- It plays once and can be watched again from Journey. Once is once per account, except where Quest saves the moment with the hero, as for the last boss. Then every hero who gets there has a scene of their own. The opening introduces a new hero, so each of them gets one, and it isn’t in that list. The player can pause it, skip it and change its volume at any time. [Theater.cpp](Source/Quest/Theater.cpp) and [Playbill.cpp](Source/Quest/Playbill.cpp) do all of that. Moments that come again, such as a later prestige, play each time and aren’t in that list.
- It works for any hero, because players will shape their own. Take the body from `Cast` and ask `Measure` how tall and broad it is and how long the arms are, instead of asking which of the two heroes it is.
- Quest keeps running underneath. Nothing about timing, rewards or saves changes.
- One moment has one scene. The card with the numbers comes after it, over the last shot. The five fracture regions and the Gateway already have theirs below ground, where a core wakes or the ring opens. [Descent.cpp](Source/Quest/Descent.cpp) plays them, so don't add a film for the same moment. They and the guild's new rank take their time and camera from `S_DeepCore`, `S_DeepOrigin`, `S_DeepGate` and `S_DeepRank`, through [DeepReel.h](Source/Quest/DeepReel.h). All five regions share the first. Zero in those sequences is the shaft on the floor where the scene begins, and the code moves that floor along with the hoist or the fire. The lens stays at 34 degrees. Players see these again from the Deep's own list of layers, not from Journey.
- Two moments stay in the ordinary view of the road: the last guardian of a zone arrives, and the hero sets foot in a new land. [Arrivals.cpp](Source/Quest/Arrivals.cpp) plays them, with the time and camera from `S_ZoneBoss` and `S_NewRegion`. The guardian comes while the hero rests, and the sequence runs faster or slower so that it ends as the first blow falls. The fight never waits for it. Both sequences end at the road's own camera, so any key can send the picture home at once.
- The opening is a film on the real first road, [OpeningRoad.cpp](Source/Quest/OpeningRoad.cpp). It takes nine seconds, because the first fight is over after about ten and Quest doesn’t wait. It ends in the middle of that fight, in the ordinary picture.
- It has sound from its first draft.
- It takes 10 to 30 seconds, and longer where it needs room to breathe. The Gateway and the last boss may take up to a minute.
- It gives nothing away about what follows Act I.

## How it fits together

Unreal’s Sequencer has the time, cameras, cuts, fade, light and hero of a scene. C++ makes the set and the effects, and poses the player’s own hero.

1. **Quest names the moment.** [moments.rs](Bridge/src/moments.rs) already has all of them. It tells Unreal once, on the frame where one happens, and lists those that can be watched again. The test `Quest.Scenes.Owners` fails for a moment that nobody shows.
2. **A scene is one file of code and one Level Sequence.** The code has a `Cinema::Film` and a `Cinema::Billing` with the same name as the moment. The sequence is in `Content/Scenes`. Nothing else needs to change, so several scenes can be made side by side. Give the billing a name of its own, such as `HavenBilling`.
3. **`Sequence`** names the Level Sequence. **`Cue`** gets its marks, such as `Touch`, and the way that the hero walks. Take every time for sound and effects from a mark, so that they follow when somebody moves it.
4. **`Draft`** builds meshes and sound on another thread. It touches only the film's own data. Use `ParallelFor` for the heavy parts.
5. **`Raise`** puts the finished meshes and lamps on the set behind a dark picture.
6. **`Dress(T, Shot)`** adds hand contact and effects to what the sequence shows at second `T`. It must give the same picture for the same `T`, whatever came before, because a review holds single moments.
7. **`Set::Skin`** gives the material of a vision, trail or flame, so that `Dress` can drive it. A vision grows out of gold light, and `Tint` gives it another color.

[Theater.cpp](Source/Quest/Theater.cpp) runs the evening: the dark, the pause, the skip, the card and the way back to the game. [Reel.cpp](Source/Quest/Reel.cpp) plays the sequence. If it is missing or lacks a mark, the card comes without a scene and the log has an error.

Some scenes need more than that:

- **A creature.** `Set::Creature` puts one from the road on the set, to pose in `Dress`. A camera in `Play` may aim at it, and the import then sees it move. [LastBoss.cpp](Source/Quest/LastBoss.cpp) fights one.
- **Somebody else who plays along.** Give `Shot::Guest` a place in `Play` and the import adds a second performer to the sequence, with the same dials as the hero. The scene poses the figure from them in `Dress`. `Player` in [Depths.h](Source/Quest/Depths.h) does that for the captain in [DeepFound.cpp](Source/Quest/DeepFound.cpp), and `Trek::Guest` knows their steps.
- **A model of the Deep.** `Set::Carving` puts one from `Content/Deep` on the set, so that a scene shows the place that the player goes to next.
- **A fight or a fall.** Whoever moves without `Walk` is thrown, dragged or in the air, and takes no steps. `Aloft` takes both boots off the ground, `Dive` tips the whole body forward, `Lead` and `Rear` move one boot, and `LeadToe` and `RearToe` point its toes down. Effects that hold on to a hand or the weapon start in `Posed`, when the hero is in place. The trail of a blade needs the hero a moment ago as well: `Trek::Hero` reads the whole performance at any second. See [StormsEnd.cpp](Source/Quest/StormsEnd.cpp).
- **A floor that moves.** Give the hero's place and heading on the boards in the sequence and carry them in `Dress`, with `Deck` for how the floor lies and `Aloft` at one so that the boots go along. The body then gives with every wave. [LeviathanLanded.cpp](Source/Quest/LeviathanLanded.cpp) has a skiff at sea.
- **The open sea.** [OpenSea.h](Source/Quest/OpenSea.h) has the swell, the sheet of water, the spray and the rain. Paint them as `Water`, `Spume` and `Glow`. A dome painted as `Heaven` is the sky over it. Set `Horizon` to where the haze ends, or it covers the sky.
- **Many times in the code.** Keep them as they were written and give a `Script` the ones that are marks. It moves the rest along, for the sound as well.
- **Other clothes.** `Cast` comes before `Cue` and `Draft`. It says what the hero wore when the moment came and what they wear now. Point `Actor::Gear` at the outfit for each shot in `Dress`. Until the scene begins, the hero on the road stays in the old one.
- **Hands and knees.** Key `Kneel` to put the right knee down. In `Dress`, `Give`, `Hilt` and `Steel` carry the weapon to a place in the scene, and `Bare` leaves it there. `Clasp` turns the hand around the grip. Start the game with `-QuestHands` to see how far each hand misses its place and how much its wrist is eased. Both should be near zero.
- **A tool in the hand.** `Stow` with `Give`, `Bare` and a closed `Right.Grip` lets the right hand hold something other than the weapon. Move its mesh to `Steel` and `Hilt` in `Dress`. The hammer in [Stormbreaker.cpp](Source/Quest/Stormbreaker.cpp) works this way.
- **A body that feels it.** `Sway`, `Twist`, `Bank`, `Breath`, `Shrug`, `Tip`, `Lids`, `Glance` and `Raise` move the weight, the chest, the shoulders and the face while the feet stay. Key them in the sequence. Start with the breath and the weight, and let the head and the hands follow a moment later. S_FirstPrestige is a whole scene done this way.
- **Far country.** `Mountains` and `Firmament` paint worn mountains and a sky in the light of one hour, from [Highland.h](Source/Quest/Highland.h). Give each range its own seed and look at several before you choose. Keep the bottom of the nearest one behind a hill or trees.
- **Something that changes hands.** A thing that has never been drawn is gray for one picture. Draw it once behind the black first picture. Then it can take the place of what the hand held within one picture.
- **Another time of day.** Give each sky its own `Shot::Sky` number, so that its light reaches the set.
- **On the road.** A film with `OnRoad` plays on the road instead of a set, with zero in its middle. It begins in the dark. From `Live` on, the hero of the running game is in the picture, with whoever they fight. Its last picture has to be the ordinary one, so that the game can go on without a cut, and `Mood::Sun` and `Mood::Sky` are a share of the light that is there. The road is made for one camera. Look for the edges of the ground and the sky before you put yours anywhere else.
- **A long scene.** Only make the beginning in `Draft`, and the rest while that plays. `Ready` says up to which second it is done, `More` hands over the next samples and `Settle` waits for all of it. The picture and sound wait together if a part is late. A scene that somebody skips finishes its work out of sight. [VesselDeparts.cpp](Source/Quest/VesselDeparts.cpp) runs for more than two minutes this way.
- **A question at the end.** `Ask` keeps the last picture until the player has chosen, and **Yes** leads to the scene that it names. Skipping leads to the question too. [ActOneEnds.cpp](Source/Quest/ActOneEnds.cpp) offers the departure.
- **A moment that comes again.** A film that is `Passing` is a short transition. It has no bars, never waits, any key ends it, and it stays away with reduced motion. If Quest has a card for it, such as the report after hours away, the card comes up over its last picture. [FirstPrestige.cpp](Source/Quest/FirstPrestige.cpp) makes the film of the first prestige and the few seconds of every later one from the same set.

[Cinema.h](Source/Quest/Cinema.h) describes each part. [Scenery.h](Source/Quest/Scenery.h) has trees, stones, marks and mountains. [QuestTerrainArt.h](Source/Quest/QuestTerrainArt.h) has the rocks and plants of the zones, and [Score.h](Source/Quest/Score.h) the instruments. Move a part there when a second scene wants it, and don't copy it.

## What the player gives a scene

You don’t write any of this for a new scene. Every way out, from the last picture to an error, takes down the set and sound and gives back the camera, light and keys.

| | What happens |
| --- | --- |
| **What starts it** | A row in `moments.told`: a number, the name, whether Quest shows a card, whether the player pressed a key for it, and one fact, such as the new rank or the seconds away |
| **When it starts** | With its card, or at once after a key press. A moment on the road waits for menus, challenges and other pages to close. The game menu holds back every scene |
| **Several at once** | One after another. News that is on the screen now goes before a moment on the road |
| **The game closes first** | The scene is noted in the player’s settings file until somebody has seen or skipped it. It plays at the next start, without its card |
| **Hero, gear and stride** | Whoever is playing when the scene starts, also when it is watched again |
| **Pause and volume** | Space or Menu pauses the picture, cloth and sound. Quest goes on. Left and right change the volume |
| **Reduce motion** | The card comes without the scene. When the player asks for the scene, it plays with the camera held still, and `Film::Gentle` is set. Leave out flashes and shocks in `Dress` then. A scene that must always play, such as the ending, returns true from `Calm` |

`Cinema::Owner` tells whether a moment has a scene here, is shown elsewhere, or by nobody yet. Add a moment that another part of the game shows to the list in [Playbill.cpp](Source/Quest/Playbill.cpp).

## Edit the sequence

Build the game once with `./Unreal/play.sh --build`, open `Unreal/Quest.uproject` and open `Content/Scenes/S_Haven`. The set, light and effects go up by themselves, with a hero to stand in. Turn on the camera button of the Camera Cuts track to look through the scene’s cameras. Nothing that goes up is saved. Hands, gear and the turn of the head only show in the game.

- **Cameras:** each shot has a cine camera of its own. Its first transform section is the move, with a few keys. The second one is the shake of the hand and lies on top, so leave it alone or turn down its weight.
- **Hero:** move the `Hero` along the ground and key `Walk`, `Look`, `Nod`, `Lean`, `Stow` and the rest. Don’t key steps. They follow from the distance and the stride of whoever is playing, and a walk that stops ends on a whole step.
- **Light:** the `Light` has the sun, sky, air, bloom and the lights on the hero.
- **Marks:** drag one to move its moment. Close the sequence and open it again to see the effects follow.
- **Before zero** is the picture while nobody is there. The story starts at zero.

Save, then look at it in the game. A sequence is a source file and Git can’t merge it, so only one person changes a scene at a time.

## Start a new one

Write the camera, hero and light in `Play` and the marks in `Times`, both only for now. Name the new asset in `Sequence`. In the editor’s console, run `Quest.ImportScene` with the name of the moment, which writes the Level Sequence. Then delete `Play` and `Times`: from here on, the sequence is the source. The command refuses to write over a sequence that exists.

A copy of another sequence works too, but Unreal signs it with the name of your computer account. Set **Author** to `Quest` in its metadata. A test checks this, because the repository is public.

## Look at it

```bash
python3 -B Unreal/Tools/playtest.py start
python3 -B Unreal/Tools/scene.py stills Haven 1.5 8 12.4 20
python3 -B Unreal/Tools/scene.py film Haven /tmp/haven.mp4
python3 -B Unreal/Tools/scene.py pace Haven
```

The film is only for a review. The game plays the scene live, so never add the video to the game or the repository.

`make check-engine` plays every sequence without a picture. It checks the marks, the cameras, the steps at two strides, the way back to the game and the preview in the editor. In the real game, it pauses the Haven, changes its volume and closes the game halfway through.

Then trigger it as a player would, from [the jump](PLAYTEST.md#jump-to-any-point-in-act-i) just before its moment. Skip it, watch it again from Journey, and let it play while nobody is there.

## What the Haven taught

- **Tell it with pictures.** Give the scene a beginning, a turn and an end. Let every shot show one thing that the shot before didn't. A caption may name what is felt, never explain what is seen.
- **Build the real thing.** If the game already has a place, a creature or a weapon, show that one and improve it for both. Never make a second version.
- **Depth sells it.** Put something dark and close at the edge of the frame, the hero in the middle, and pale layers far behind. A flat backdrop is the first thing that looks cheap.
- **Light has one source.** Choose where the sun is, then keep it there through every shot. Add lamps only where something glows. The bounced light does the rest. [RegionLight.cpp](Source/Quest/RegionLight.cpp) sets it up.
- **Nothing stands still.** Grass, smoke, dust, flags, birds, embers and the cloak all move. So does the camera, slowly, with an ease at both ends.
- **Contact matters.** Look at the feet, the hand on the stone and the weapon through every cut. Key `Walk` and the way of the hero. The boots then plant, roll and lift by themselves, on a slope as well. Give `Actor.Ground` for stairs. [How heroes walk](WALKING.md) holds the study behind it. Change the walk there, never in one scene.
- **Effects follow weight.** Something heavy raises dust, throws light on its surroundings and is heard. An effect that lights nothing looks pasted on.
- **Both heroes, both ends of the gear.** Look at Rowan and Aspen, in starting clothes and in the last armor, with a helmet and without, and with a long and a short weapon.
- **Measure frame time** on the first play at Native and aim for 60 frames a second on Smooth. Keep the player’s graphics settings through every cut. Trees that don't cast shadows, fewer sides far away, a shorter shadow distance and lamps that cast shadows only when they are close paid for most of it. Check for other copies of Unreal before you trust a number.
- **Nobody just stands there.** In a quiet scene too, the hero breathes, shifts their weight and looks at what happens, and hard work looks hard. Judge it on the film, one picture at a time, never on stills.
- **Let it breathe.** Give a beat after a line of text, before something big, after an effect has landed and before a cut to a new place. The hero lives through it: a breath, a look, the weight on the other foot. The music ends its phrase in the same beat, and the next place is heard before it is seen. Give each beat a mark and take the light and the score from it, so that a scene can be timed again in Sequencer.
- **Nobody speaks.** There are no voices yet, so the lips stay shut in every film, and a caption has no quotation marks.
- **The first version that works is a draft.** Go through the whole film picture by picture, write down what looks cheap, and fix the worst three. Do that again until nothing on the list would bother the player.
