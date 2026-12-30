# The ten Ascensions: the hero lifts the night

Shot lists for the films of Ascension I to X. In I a feather lifts the hero. In X the hero lifts the sun. Every film between moves something heavier than the one before.

It is one night over one lake. The opening picture of I already holds everything the hero will later move. From I to VI they learn to carry, and they mend the world below. From VII to X they end the night.

| | Picture in five words | What is lifted | How | How high | The hour |
|---|---|---|---|---|---|
| I | A feather lifts the hero | Their own body | Push off | A tree | Midnight, blue |
| II | Wings hauled from the lake | Wings full of water | Haul from the knees | Above the fog | Black and silver |
| III | The stone giant stands up | A giant | Shoulder and legs | 60 m | Blue, first warm windows |
| IV | A mountainside, stopped by hand | Snow and rock | Hold with the back | High on the slope | White and grey |
| V | Rain hangs still in midair | A storm | Stop the fall | 2 km | Slate and silver |
| VI | The hero shuts the sky | The crack in the sky | Pull shut across the chest | Above the clouds | Ember red |
| VII | A rope of northern lights | The northern lights | Wring and twist | Among the lights | Green and violet |
| VIII | The moon touches the lake | The moon | Tow down, hand over hand | The rope reaches the moon | White |
| IX | A giant of stars kneels | The night | Hold overhead, turn aside | As tall as the sky | Lit from below |
| X | The hero hauls the sun | The sun | Tow on foot | Up the open sky | Darkness, then morning |

## In the engine

All ten play live in Unreal with the player's own hero and gear. Each is a Level Sequence, `S_AscensionI` to `S_AscensionX` in `Unreal/Content/Scenes`, with a C++ file of the same name for its set and effects. `AscensionSet` holds what they share: the lake, the sky, the giant, the wings and the feathers.

The lists below are the plan. The story, the lines of text and the last pictures are as planned. The cameras were set again in the engine so that both heroes and tall helmets fit, so the sequence is right wherever a camera or a time differs. II now lasts 23 seconds and IX 30.

## Rules for all ten

- **One lift each, with its own technique.** The thing resists first. The hero slips, changes something, and tries again. Feet sink in, knees bend, the back works, the breath is heard. After it moves, the hero needs a moment to recover.
- **The wings stay the same size.** Remove the later pairs of wings, the tail and the rings of light. The wings change only in what they have been through: wet, dusty, frosted, burnt, full of stars. In X they are gone.
- **What changed stays.** Each film opens with one wide look at the lake, 2 to 3 seconds, no text. The mark of the last film stands in the middle of that picture. The older ones stand further back.
- **People are only lights.** One window in I, a village by IV, boats in VI. Never a person up close. This tells the player that somebody sees it.
- **The hero walks east in the first nine films.** In X they turn round, because the sun is behind them on the rope.
- **Every film is a full film**, 21 to 32 seconds. Each has its own last picture, and the title appears there.
- **Nothing shrinks away and nothing just fades.** What leaves the picture goes somewhere: it falls, flies off, is worn, or runs into something else. The next section names every case.
- **The times are a minimum.** Give a scene more when it needs air, up to about four seconds. After every big blow, hold until its sound has finished. Leave a beat after a line of text, before a big action and before a cut.
- **Hands and shoulders come last.** III to IX live from the grip and the shoulders. Build them in rough now. Record films for the user only when the new hands (#63) and the natural motion (#78) are in.
- Captions are one or two short lines, without quotation marks. The world tells the rest. No lips move.

### Where things go

| Film | What leaves | How it leaves |
|---|---|---|
| I to VIII | The wings, if a film ends without them | Today they are scaled down. Instead they fold against the back and break into drops from the tips inward. The drops fall and make rings on the lake |
| I | The light in the feather | It runs down the quill into the back. The feather stays |
| II | Skin of water, fog | The skin tears and falls as rain. The fog rolls over the shore and away between the trees |
| III | Water and mud on the giant | They run off and fall. The foam drifts to the shore |
| V | Rain, storm cloud | The rain goes back up. The cloud is pushed outward from the hole |
| VI | The light of the crack | The two edges cover it. Its last line becomes the gold seam. Burnt feather tips fall as ash |
| VII | The curtains | Gathered from the hem up, and pulled into the line |
| VIII | The moon | It goes under at full size, and the water closes over it. Its light goes on below the surface. The hill of water sinks back as one wide wave |
| IX | The stars | Every one of them moves: into the giant, and then into the wings. None is dimmed where it stands |
| X | The wings | Feather by feather, torn off and carried away by the wind, each at full size |
| X | The rope | Its strands spring apart and fly outward as the first rays |
| X | The glow of the lake | Sunlight outshines it from the shore inward, along the edge of the morning |
| X | The last feather | It lies on the black water, alight, until the cut |

### What stays, and where it is seen again

| Made in | What stays | Opening that shows it first | Later use |
|---|---|---|---|
| I | One feather at each temple | II, close on the hero | The game already shows one more on each side per Ascension, so the row grows by itself |
| II | The fog is gone and the far shore can be seen | III, houses with lit windows | IV plays above that village |
| III | The giant stands in the lake to its waist | IV, over its shoulder to the slope | The hero stands on its crown in VIII. It faces east, so the sun hits its face in X |
| IV | A wave of snow and rock, 30 m high, hangs over the highest house | V, the hero starts from its crest | Seen from above in VI and X |
| V | Clean air, a round hole in the clouds, waterfalls on every cliff | VI, looking down through the hole | The falls light up in X |
| VI | A gold seam across the whole sky | VII, mirrored in the lake | Runs through every sky up to X |
| VII | No northern lights. The hero has the rope | VIII, the rope over the shoulder | VIII, IX and X |
| VIII | No moon. It lies in the lake, which shines from below | IX, everything is lit from under the water | Goes out in X as the day comes |
| IX | No stars. They are in the wings | X, black sky, and wings that glitter | The stars leave with the feathers in X |

If somebody plays with a second hero, the level of that hero decides what the set shows.

## I. A feather lifts the hero (26 s)

The user likes this film. Flight, landing and music stay. Three things change: the opening picture, the feather, and the last seconds. From the unfurling on, everything runs 1.7 s later than today.

| Time | Camera | What we see, what moves | Sound | Text |
|---|---|---|---|---|
| 0–3.3 | Today's cut 1, wider by a third | The hero wades east over the shallow water. The picture holds all of it: five stone tips in the lake, an overhang of snow, a tower of cloud, a thin red line high in the sky, the northern lights, the moon, the stars, a faint warm edge in the east. One lit window on the far shore, small | Steps, small rings of water, one low horn | |
| 3.3–5.0 | Cut 2, close from the front left | The feather rises off the water by itself and lies down in the left palm (`Cradle`). A small warm light sits in its quill. The hero bends to it, and it lights the face from below | Harp, then the choir, very soft | You have walked this road before. (2.3–5.7) |
| 5.0–7.6 | Same shot, moves round to the left side of the head | Thumb and finger close on the quill (`Pinch`). The hero looks at it a moment longer. Then the arm goes up and pushes the quill in at the left temple, under the hair or the edge of the helmet. The hand lets go and sinks. **The feather stays there** | Cloth, a breath | |
| 7.6–9.35 | New cut, from behind the left shoulder, close on neck and back | The feather answers. See the next paragraph | One bell. A low hum climbs | |
| 9.35–11.8 | Today's cuts 3 and 4 | Wings unfold. The hero sinks into the knees and gathers. The water dents under the boots | As today | |
| 11.8–18.2 | Today's cuts 4 to 6 | Push off, two strokes, the still moment under the lights, the fall, the landing on one knee and one hand. In the first stroke the hero barely gets off the water and one boot drags a line through it. The second stroke carries | As today | This time, you rise. (13.1–16.8) |
| 18.2–20.2 | Cut 7 | The wings fold against the back and break into drops, tips first. The drops fall and ring on the lake. The hero gets up slowly, on the breath | As today | ASCENSION I (from 18.8) |
| 20.2–24.0 | Same shot, drifting in | A second feather comes down, rocking. The hero follows it with the head, takes a half step and lets it settle in the **right** palm | The horn phrase once more, alone | |
| 24.0–26.0 | Same shot, holds | They push it in at the right temple. The hand comes down. One feather on each side. The hero looks east and breathes out | A bell and the water | |

**Why the wings come.** The player has to see this path without a cut:

1. The light leaves the vane of the feather. It turns from gold to calm blue-green, but keeps its place and size.
2. The light runs down the quill as a bright thread, behind the ear, down the side of the neck, under the collar.
3. It goes on under cloth and armor. Seams and edges glow as it passes. A real lamp travels with it.
4. Between the shoulder blades it splits in two. Both points flare. The back arches, the breath goes in, the shoulders open.
5. At each point one feather pushes out. It has the same shape and size as the one at the temple.
6. The next ones follow it outward, one after the other, until the wing is there. One feather has called the others.

Around the boots the drops lift at the same time, as they do today.

**Build notes.** The loose feather and the first feather of the crest must share one place: take the end point from `AscensionCrest`. Keep the loose mesh there until the crest is on, then swap in the same frame. Delete `Alive`, which scales the feather to nothing. The weapon is stowed, so both hands are free. With a closed helmet the quill goes under the rim beside the cheek guard.

**Goes wrong:** the first stroke isn't enough. **New:** wide opening, the light under the clothes, the second tuck. **Size: small.**

## II. Wings hauled from the lake (21 s)

**First glance:** black water, thick fog, no far shore. The hero with one feather at each temple. No wings.

| Time | Camera | What we see, what moves | Sound | Text |
|---|---|---|---|---|
| 0–3.6 | Low and wide, then in to the hero | The hero walks three steps over the still water and stops. Something pale moves under the boots. They look down | Fog-quiet. Three steps, each with a long ring | |
| 3.6–7.0 | Straight down from above | The hero is a small dark mark. **Under the water lie two great wings, spread, pale, asleep.** They meet where the boots are. They stir once, slowly, like weed. The surface swells and settles | A deep slow beat, as if under water | They were always yours. (4.0–6.8) |
| 7.0–11.4 | From the side, just above the water | Down on the right knee, both arms in up to the elbows. Fists close on the front edge of each wing. **First haul:** back straight, legs push. The water bends up like a skin and doesn't break. It pulls back. The arms go under to the shoulder, the left boot breaks through the surface to the knee | Water creaks like leather. A gasp | |
| 11.4–14.6 | Three-quarter from the front, close | The boot comes out and finds hold. Hips low, elbows on the thighs, chin up. **Second haul,** slow, all legs. The skin tears. The wings come up streaming, heavy as wet sails, and hang from the shoulders into the lake. The hero staggers two steps under them | A long tear, then pouring water | |
| 14.6–17.6 | From behind, rises with the hero | Knees bend under the load. One wingbeat throws a wall of water up. The wind of it runs outward and pushes the fog off the lake in a ring. The hero goes straight up, out of the fog and above the pines. **The far shore appears, with a row of houses** | A drum, then a wide open chord | |
| 17.6–21.0 | Medium, front left | Down on both feet in their own rain. A half step to catch the weight. They shake the wings once, like a bird. A second window lights up over there. The hero looks at it, breathing hard | Drops on the lake, slower and slower | ASCENSION II (18.2) |

**Technique:** a dead lift from the knees. **Goes wrong:** the lake pulls the hero in.
**New:** wings under water, water skin, fog that opens, far shore with houses. **Size: medium.**
**60 frames:** the skin is one tent-shaped mesh that grows in height and is swapped for spray when it tears. The fog is about 60 large puffs that move outward.

## III. The stone giant stands up (26 s)

**First glance:** clear air, houses with four lit windows, and in the middle the five stone tips from I. Now we see that they stand in a circle.

| Time | Camera | What we see, what moves | Sound | Text |
|---|---|---|---|---|
| 0–3.4 | Wide over the water, then sinks to the tips | The hero walks between the stones. They are taller than a person. They lay a palm on one. A tremble runs through the water | Stone hums, very low | |
| 3.4–6.2 | From above | The hero wipes the water with a boot, and the ripples clear. Between the tips lies a brow, a nose, a closed mouth, ten metres across. **They are standing on a crown** | The hum becomes one long note | Something old was waiting. (3.8–6.4) |
| 6.2–10.6 | Side, at the water | The hero stands on the lake beside the crown, sets the right shoulder under its rim, both forearms against the stone. **First push,** from the legs. The stone grinds up by a hand's breadth. Then the water gives way: both feet sink, to the knee, to the hip. The rim presses the hero down | Grinding. Breath in short pushes | |
| 10.6–13.2 | Close | Pinned under the rim, water to the hip. The wings beat once, flat on the water, and give the feet hold again. The hero climbs out one leg at a time and gets the back under it, not only the shoulder. One full breath. The jaw sets | Water runs off. The breath. Nothing else | |
| 13.2–17.4 | Same shot, then drops back fast | **Second push,** and the wings push with it. For a long second only the legs shake. Mud lets go with a jolt, and the hero nearly falls into the gap. **Hold:** stone, water and hero stand still until the sound has rolled away over the lake. Then the rim goes up past the head. The hero follows it with straight arms until it leaves the hands | A deep crack from below. It rolls out to the shore and comes back. Then the whole orchestra from the bottom up | |
| 17.4–21.8 | Very low, looking up, wide | It rises by itself now. Face, shoulders, a cloak of stone, arms hidden under it. Water runs from the eyes, moss hangs from the crown. It stands, up to the waist in the lake, 60 m high, and rocks once. The wave it makes lifts the hero. They fly up along its chest | Falling water, one bell as large as a hill | |
| 21.8–26.0 | High, beside the head | The hero lands on its shoulder and has to lean on the stone cheek to stay up. Chest heaving. Then they look where the giant looks: east. Far below, more windows go on | Wind. The last drops | ASCENSION III (22.6) |

**Technique:** a press, first with the shoulder, then with back and legs. **Goes wrong:** the water gives way.
**New:** the giant, water running off it, houses. **Size: large.** IV, VIII and X need it too.
**60 frames:** it is one stiff mesh and only moves as a whole. No arms or hands to make, no face that moves. Twelve ribbons of water and about 80 puffs of spray are fixed to it. Later films use a small copy. Its light is the moon. Don't give it glowing eyes.

## IV. A mountainside, stopped by hand (28 s)

**First glance:** over the giant's shoulder to the slope. The village climbs it. Right above the highest house hangs the overhang of snow from I.

| Time | Camera | What we see, what moves | Sound | Text |
|---|---|---|---|---|
| 0–4.0 | From the giant's shoulder, slow push to the slope | The hero stands there and turns the head. A black line runs through the snow above the house. **Hold.** Nothing moves for more than a second. A little snow slides off a branch | One dry crack. Its echo goes round the lake. Silence | |
| 4.0–8.2 | From below, long lens | The whole slope lets go. It starts slowly. Windows light up, one after the other, down the village | A rumble that never stops growing | |
| 8.2–11.8 | Beside the hero in flight, then ahead of them | The hero falls off the shoulder, wings half closed, straight across the lake. Trees snap in the distance. They pass over the roofs, low enough to pull the smoke along, and turn in front of the highest house | Wind, snapping wood | |
| 11.8–16.0 | From the house, at the height of the fence. The hero faces us, the wave comes behind them | They land hard, knees deep, and set **their back and both wings** against it. The feet dig in, one ahead of the other. The chest fills. For one breath there is only the hero, and the white behind them getting taller. At 13.4 the wave hits. It pushes them toward us, ten metres, two deep furrows in the snow. The body gets lower and lower | The roar drops away for that breath. The blow, then a roar that swallows the music | Not one step more. (12.2–14.8) |
| 16.0–19.6 | Same axis, close | The left wing bends in and gives. Snow breaks past on that side and buries half the fence. The hero throws the left forearm up against it, turns the hip in, and sets the sole of the front boot against the doorstep. The leg goes straight. **There it stops** | The roar breaks off. Snow trickles | |
| 19.6–23.0 | Goes round slowly, wide | A wave of snow, ice and whole trees, thirty metres high, curls over the hero and the house and stands still. The hero doesn't trust it. They take one shoulder away. It holds. They take the other away, step out from under it and nearly fall | Ice ticks. One slow breath after another | |
| 23.0–28.0 | Wide, from the lake side | A door opens. Warm light falls over the snow to the hero's boots, with a long thin shadow in it. The hero looks at it, then up at the wave, frost on the wings, hands on the knees | A small melody on one harp | ASCENSION IV (24.0) |

**Technique:** a hold with the back, face to the camera. The only film in which the hero gives ground. **Goes wrong:** a wing gives way.
**New:** slope with village, the wave, furrows, frost. **Size: large.**
**60 frames:** the wave is one finished mesh, 60 m wide, from the start. It slides down the slope behind a front of about 120 puffs and 150 rolling blocks, and stops. Only the outer edge is rough geometry. No snow is simulated. The slope behind it is never seen while it moves, because the dust covers it.

## V. Rain hangs still in midair (26 s)

**First glance:** from the crest of the frozen wave. Rain in sheets. A tower of cloud turns over the lake. The giant is a grey shape in it, and the lamps of the village go out.

| Time | Camera | What we see, what moves | Sound | Text |
|---|---|---|---|---|
| 0–3.2 | Behind the hero, low | They stand against the wind, cloak flat. A lamp goes out, then the next. They look up, run three steps and jump off the crest | Rain, wind, no music | |
| 3.2–8.0 | Follows close, unsteady | Up into the cloud. Every wingbeat gains less. A gust from the left turns them on their side. They set the wings again. Rain hits like gravel. It gets dark | Wind from changing sides. Low strings push | |
| 8.0–9.6 | Wide, small figure in a turning wall of cloud | The full gust folds the right wing back. The hero stops rising. For a moment they hang there. Then they fall | A blow, then only air | |
| 9.6–14.0 | Falls with the hero, face up at first | They tumble, turn head down, and try to open the wings. The storm blows straight down now and tears them shut. Tries again. The wind carries hero and rain down at the same speed, so the drops beside them seem to stand. The lake comes up fast. **The hero sees the drops.** They stop fighting, pull in, close the eyes, one breath | Air rushes higher and higher. The breath is louder than the storm | |
| 14.0–14.8 | Side, 30 m above the lake | They open everything at once: arms, back, wings. The wings bend almost to breaking. The body is pulled straight. They stop. **And the rain stops with them** | The sound is cut off | |
| 14.8–19.6 | Slow half circle around the hero | Silence. Thousands of drops hang in the air. Below, every splash on the lake stands like a small crown. The hero opens one eye, then both. The arms shake with the load: the whole storm lies on the wings. They touch one drop with a knuckle. It rings and stays | One clear note. Nothing else | Even the storm holds its breath. (15.6–18.8) |
| 19.6–22.6 | From below | They pull the wings up slowly, as if lifting a roof, then beat down once. The rain goes back up. It hits the cloud from below and tears a round hole into it, wider and wider | The note swells into a full chord | |
| 22.6–26.0 | Above the clouds, wide | The hero comes up through the hole under open stars, dripping, and glides. Below, through the hole: the lake, and white falls on every cliff | Water far away. Calm | ASCENSION V (23.4) |

**Technique:** stop a fall with back, chest and arms. There is nothing to stand on. **Goes wrong:** the hero loses, and falls.
**New:** storm cloud, rain that stops, waterfalls, whole-body tilt. **Size: medium.**
**60 frames:** hanging rain is cheaper than falling rain. It is one block of about 6,000 drops around the camera, which stands still. During the fall it moves along with the hero. Farther out use streaked sheets. About 150 splash crowns stand in one instanced mesh.

## VI. The hero shuts the sky (28 s)

**First glance:** above the clouds, down through the round hole to the lake, the giant and the wave. Then the camera tips up. The thin red line from I is a crack from one horizon to the other.

| Time | Camera | What we see, what moves | Sound | Text |
|---|---|---|---|---|
| 0–3.6 | Down, then slowly up | Clouds, embers and loose feathers are drawn up into the crack. A new piece of its edge breaks off without a sound and falls | A deep breath that only goes in | |
| 3.6–7.0 | Behind the hero | They fly toward it and hold a forearm before the face. The heat bends the air. The crack gets taller than the picture | Fire behind a wall | |
| 7.0–11.0 | From inside the light, front | They reach it. The edges are black glass, as thick as a door. The left hand takes one, the right hand the other. Arms wide. **First pull.** The arms shake, the edges come in by a hand's breadth | Glass groans | Hold on. (8.6–11.0) |
| 11.0–14.6 | Same axis, closer | The right hand slips off. The crack springs open and jerks the hero sideways. They hang by the left hand over the light. The tips of the wings catch fire | A scream of glass, music falls away | |
| 14.6–20.0 | Close: face, forearms, chest | They swing back, get the right hand on, then the elbow over the edge. The wings reach round and press from outside. **Second pull,** across the chest. Elbows bend. The light on the face gets narrower: whole face, half, one eye, a line. The forearms cross. **Shut** | The choir is squeezed to one voice, then nothing | |
| 20.0–21.6 | Wide, dark | One second of darkness. Then a gold seam runs out from the hero's hands, both ways, to the horizons | Far away, thunder that takes its time | |
| 21.6–24.0 | From above | The hands let go. The hero sinks backward, wings smoking, through the hole in the clouds, turning slowly like a leaf | Air, soft strings | |
| 24.0–28.0 | From above, close to the water | They lie on their back on the lake. Steam comes off the wings. The chest goes up and down. The eyes are open. The gold seam is mirrored around them. From the edge of the picture come small lanterns: boats | Water, a slow oar | ASCENSION VI (25.0) |

**Technique:** pull shut, from wide arms to crossed arms. **Goes wrong:** a hand slips and the crack opens again.
**New:** crack with two edges, gold seam, burnt wings, lying on the water, boats as lanterns. **Size: medium.**
**60 frames:** only 60 m of edge are real, as two stiff meshes that move together. The rest is a painted line on the sky. Behind it is one plain sheet of light, with two lamps. Never show a place behind it.

## VII. A rope of northern lights (28 s)

This is the first one after eight Woven Patterns. The player knows the Loom now. From here on the hero ends the night.

**First glance:** the hero gets up from the water. The gold seam above and in the lake. Boats on their way home. Over all of it stand eight curtains of northern light, taller than ever.

| Time | Camera | What we see, what moves | Sound | Text |
|---|---|---|---|---|
| 0–3.4 | Wide, low over the water | They stand up slowly, still stiff, and roll the burnt shoulder. They look up. The curtains wave. They take off | Eight soft voices, not in tune | |
| 3.4–7.2 | Among the curtains, wide | The hero is tiny between walls of green light. They hang there a moment and look. They reach into the first one. It is thread, very fine. The left fist closes on its hem and pulls. **The cloth folds from the hem up,** fold on fold, and runs through the fist into one bright line, until the last edge comes down from high above and slips in too | One voice slides about and finds its note | |
| 7.2–14.0 | Behind the hero, fast | They fly in curves from curtain to curtain and pull each hem along. Each cloth is gathered in folds and runs into a line behind them. Give the second and the third one time to be seen whole. The next ones come faster. Each one makes the flight heavier: the seventh nearly stops them, and it takes four beats to reach the eighth | One more voice each time. Eight | |
| 14.0–19.0 | Side | Eight lines meet in the fists. A beat: the hero looks at what they are holding. Then the lines come alive: they whip, lift the hero, throw them round like a kite. **First twist.** It holds for one breath, and springs open again. **Hold** until the sound is gone. One line cuts across the chest and tears loose | The voices break apart | |
| 19.0–23.0 | Close: fists, forearms, shoulders | They catch the loose one with the right hand, clamp all eight under the left arm, and put the whole body into it. Fists turn against each other. Shoulders and hips follow, one full turn of the body, then another. **Eight lines become one rope.** The twist runs away along it into the distance. A last hard pull between both fists. It holds | A deep string is tuned up, up, and stands | The night can be carried. (19.6–22.6) |
| 23.0–28.0 | Medium, on the lake | The sky is darker now, only moon, stars and seam. The rope lies on the water in wide shining rings. The hero takes it up in loops, puts it over the shoulder, sags under the weight, straightens, and walks | The rope hums quietly at each step | ASCENSION VII (24.2) |

**Technique:** wring and twist with fists, shoulders and hips. **Goes wrong:** the lines throw the hero around and one gets away.
**New:** curtains you can fly between, lines that run out of them, the real rope. **Size: medium.**
**60 frames:** each curtain is one waving strip of light, about 24 rows high. Never scale it down. Give each row a place on the way from the curtain to the fist, and let the rows run in one after the other, hem first. The folds bunch up in front of the fist, and the line behind it gets brighter and longer by as much cloth as went in. The rope is one tube with a twisted pattern. Use two lamps on the hero, not eight.

## VIII. The moon touches the lake (26 s)

**First glance:** no more northern lights. The moon stands alone over the giant. On its crown, very small, somebody with a shining rope. The rope is thicker now. A close look shows sixteen strands.

| Time | Camera | What we see, what moves | Sound | Text |
|---|---|---|---|---|
| 0–3.4 | Wide, then up the giant's back | The hero stands between the points of the crown, looks at the moon, and lets out rope | Wind, one low note | |
| 3.4–7.0 | Side, then along the rope | They swing the loop: once, twice, with hip and shoulder, the third time with the whole body. The throw. The rope runs out over the edge of the crown, coil after coil. It climbs and gets thin | The rope sings, higher and higher | |
| 7.0–9.2 | Over the shoulder, still | They wait. The end is too far away to see. The hero shifts the feet. Then a tiny flash at the edge of the moon. The rope snaps tight | Nothing. Then one tick | |
| 9.2–13.0 | Low, on the crown | **First pull,** hand over hand. The rope runs back through the fists, sparks between the fingers. It lifts the hero off their feet and drags them over the stone. **They hook the right boot behind a point of the crown.** Stretched out between moon and giant, they stop it | Rope burns. Stone cracks a little | |
| 13.0–19.0 | Behind the hero, long lens | They get the second boot behind the stone, sit back into the rope, and bring it down, hand over hand, one pull to one breath. **With every pull the moon is larger.** The light gets whiter and the shadows shorter. The lake rises toward it in a round hill, with the boats on it. Drops fall upward | One drum to each pull. The strings climb slowly | Nothing is out of reach. (14.0–17.4) |
| 19.0–22.4 | Very wide, from the shore | The moon fills half the picture, with valleys and craters. The hero is a black dot on the giant's head. It touches the water. No splash, only one ring, over the whole lake. It sinks | Everything stops. One very deep bell | |
| 22.4–26.0 | Medium, on the crown | The moon is gone. The lake shines white from below, and the giant and the hero are lit from under the chin. The hero drops the rope and looks at both palms, held low, then at the empty place in the sky | Quiet water. Two notes, a question | ASCENSION VIII (23.0) |

**Technique:** hand over hand with the feet braced. **Goes wrong:** the moon pulls the hero off the giant.
**New:** near moon, hill of water, throw, lake lit from below. **Size: medium,** once giant and rope exist.
**60 frames:** the moon is a shallow shell with a painted surface, about 90 m wide on the set. It never comes closer than 60 m to the camera. The directional light keeps its direction. The hill is a finished mound that grows out of the lake in height. After the moon has gone, the lake surface glows, with four large lamps under it. Move from one light to the other over a full second, under the ring.

## IX. A giant of stars kneels (27 s)

**First glance:** everything is lit from below by the white lake. The sky has no moon and no colour, only stars and the seam. The rope around the hero's shoulder has 22 strands.

| Time | Camera | What we see, what moves | Sound | Text |
|---|---|---|---|---|
| 0–3.6 | Wide from behind the hero | They walk out on the shining water. They stop, because one star moved. Then another | Single high notes, far apart | |
| 3.6–7.6 | Low behind the hero, tips up and up | The stars slide together, first a shoulder, then a head, then an arm. **A figure of stars stands behind the mountains, as tall as the sky.** It carries the same weapon as the hero. The hero draws theirs. So does it, half a second later | The notes become a chord | |
| 7.6–10.0 | Side, the hero small in the front | They step left. It steps left, over a whole mountain range. They swing, only a test. So does it, and this swing doesn't stop: it comes down | Air is pushed away. Pines bend | |
| 10.0–15.0 | Low, three-quarter front | The blade of stars, as long as the valley, lands on the raised weapon. The water under the boots caves in like a bowl. **Knees bend, one knee goes down, the elbows fold.** The blade comes to a hand's breadth over the head. The feathers at the temple bend | One enormous blow, then a tone that presses | |
| 15.0–19.0 | Close: hands, neck, back | The rope slides off the shoulder and winds itself round both fists and the grip. 22 strands pull tight. One foot under the body. The back gets straight. They push up and turn the blade over their head to the side. It cuts the lake open down to the ground beside them, and the water falls shut | Tone rises until it breaks open | |
| 19.0–23.0 | Very wide | Both stand still, the small one bent over and breathing. Then the giant does something that the hero doesn't. **It lowers its weapon and kneels.** The mountains reach to its knee. Its head comes down until it is just above the hero | Everything goes quiet, step by step | Now the sky knows you. (19.8–22.8) |
| 23.0–27.0 | Medium, from the front, moves in | It falls apart into its stars. They pour down into the hero's wings and stay there. The sky goes black, from the top to the edge. The hero stands in the dark with glittering wings, puts the weapon away, and looks to where the east is | A thousand small bells, fading out | ASCENSION IX (23.8) |

**Technique:** hold overhead, then turn the load aside. **Goes wrong:** the knee goes down and the blade nearly gets there.
**New:** giant of stars, blow and bowl in the water, stars in the wings. **Size: medium.**
**60 frames:** the giant is about 900 points and thin lines on the joints of the hero's own pose, shown half a second late and 400 times as large. So it always has the player's body and weapon, and costs no model. From 19.0 it gets its own pose for kneeling. The hero's weapon is out here. Hold it with both hands: the left hand on the grip, the shaft or the back of the head, never on an edge.
**Not a second Mirror Scar:** there the reflection fights like a person. Here there is one blow, and then respect.

## X. The hero hauls the sun (32 s)

Two seconds over the usual limit. It is the last one, and it needs three quiet moments. It can be cut to 30 s by shortening the first shot and the feather's fall by a second each.

| Time | Camera | What we see, what moves | Sound | Text |
|---|---|---|---|---|
| 0–3.6 | High and wide, looking east, slow push in | A black sky: no northern lights, no moon, no stars, only the gold seam. Far below, the lake glows dim white and the giant stands in it as a black shape. On the highest summit stands the hero, small. The wings glitter with stars. The rope lies over the right shoulder and runs down the east side of the mountain, over the edge of the land, into the dark | Wind. The low horn from I, alone | You have walked this road before. (0.8–3.6) |
| 3.6–7.6 | Low from the front right, at the height of the boots | **First pull.** The hero turns their back to the east, both fists on the rope at the chest (left above, right below). They lean until the body is at 45 degrees. The rope lifts out of the snow and hums. Boots press in, snow up to the shin. Nothing moves. The rear boot slips, the right knee hits the ground, the rope drags them back a full step. A furrow stays in the snow | Rope creaks. Boots. A hard breath out | |
| 7.6–12.0 | Side, wide enough for wings and rope | **Second pull, with the wings.** Up from the knee. One step per wingbeat, three beats, each slower and heavier. With every beat feathers tear off and fly back over the rope, each with a star in it. The stars climb and go out of the picture. The wings get thin. Far behind, on the horizon, one hair of red light appears | Three drums, further apart each time. Feathers rip like cloth | |
| 12.0–14.4 | Close, front | On the fourth beat the last of the wings tears away. The hero falls forward on one knee and the left hand, at the edge of the summit. Snow breaks off under the hand and drops out of sight. Silence. The red hair behind them sinks a little. The hero looks over the shoulder: no wings. Looks at the rope, still in the right fist. Two breaths | All music stops. Wind, breath | |
| 14.4–20.0 | Long lens, from the front and a little below. The great shot | They lay the rope over the shoulder again and stand up under it. The boot goes over the edge **and comes down on the air.** A ring of light spreads under it, like the ring on the water in I. A test of the weight. Then the next step. They climb the open sky, bent under the rope. Behind them the edge of the sun comes up. It rises exactly as they climb: a line, a third, a half. It fills the picture from side to side, and the hero is a dark figure in front of it | One note, then the whole orchestra builds, one voice per step. Every step rings | This time, you bring the morning. (15.6–19.2) |
| 20.0–24.0 | From behind the hero, high, looking west over the whole land | Morning runs down the world: first the summits, then the wave of snow over the highest house, then the giant's face, then the waterfalls, last the lake. Its white glow goes out as the sun reaches it. Smoke from the chimneys, doors as warm dots. The hero lets the rope go. Its 28 strands spring apart and become the first rays | The melody of I, complete, all voices | |
| 24.0–28.4 | Close on the hero's shoulder, then the camera falls with the feather | One last feather hangs on the cloak. It comes loose. The camera falls with it, through blue, then dusk, then night. It lands on black water. We are back in the first shot of I, same angle, same single window. One ring spreads. From the edge of the picture a second ring comes in, and a third: footsteps | The music drops away layer by layer. Then only the harp note from I and a step in water | |
| 28.4–32.0 | Medium, from the front left, sun behind | Back up in the light. The hero stands on the air with ten feathers at each temple and no wings. Chest going hard, one hand on the knee, then upright. They look down at the land, then back at the sun, and walk on | A long, warm chord | ASCENSION X (from 28.9) |

**Technique:** towing on foot. The force goes from the rear foot through a straight back into the rope. The head stays low. Never swing the arms.
**Goes wrong:** they are dragged back, then the wings are gone and the sun starts to sink again.
**What only X does:** no wings, no way down needed, the only daylight in the ten films, and it gives something away.

**The climb moves the sun (14.4–20.0).** This has to be clear in the first second of the great shot.

- The camera cuts in on the boot over the edge. The boot comes down at 14.9. In the same frame a thin edge of sun jumps up over the horizon and throws the first light along the rope.
- 14.9 to 15.9: the hero stops to test the weight. **The sun stops too.** Not a slow drift, a full stop. The rope hums. The knee gives a hand's breadth, and the sun sinks by the same amount.
- 15.9: the second step. The sun moves again, only while the body moves.
- After that every step lifts it by one notch and it rests between steps. From the fifth step on the rests get shorter, until climb and sunrise are one movement.
- Compute the height of the sun from the height of the hero's hips, not from time. The light follows from the same number. Ease each notch over at least half a second so that Lumen keeps up. Only the first edge may come at once, because it is thin and weak.

### Light in X

Every light is real, and the whole set has to believe it. There is one directional light, one sky light, the fog and a few lamps.

| Time | Directional light | Sky light and air | Lamps |
|---|---|---|---|
| 0–11 | Off. There is no moon any more | Very low, blue-black. The lake shines from below as an emissive surface | Two on the rope, one near each wing. They light the hero and the snow |
| 11–14.4 | On at 0.3, deep red, at the height of the horizon, exactly in the east. Only the summit catches it | A narrow red band in the east | Wings go out with the feathers. The rope stays |
| 14.4–20 | Climbs from 0 to 6 degrees. Red to orange. Strength 0.3 to 4 | Air turns from blue-black to violet to rose. New `Sky` number at the cut | The rope keeps its strength. The sun outshines it |
| 20–24 | Climbs from 6 to 14 degrees. Orange to warm white. Strength 4 to 9 | Blue sky with a warm east. New `Sky` number at the cut | None once the rope has sprung apart. The lake glow goes out behind the edge of the morning, from 22 to 23.5 |
| 24–28.4 | The camera leaves the lit set. The night set of I with its own moonlight | As I. New `Sky` number, hidden in the dark blue middle of the fall | As I |
| 28.4–32 | As at 24 | As at 24 | None |

- The painted sun disc and the directional light share one direction at all times. Compute both from one angle. Then the shadow of the hero always points the right way.
- The morning line must be the real shadow edge moving down real slopes. Give the land model in this film real light, not painted light.
- Far mountains and the sky are painted, so the sun can't reach them. Paint each range twice, for night and for morning. Fade from one to the other from the top down, at the same height as the real shadow edge.
- Relight the sky only at cuts, with a new `Sky` number. Inside a shot change only its strength, or the picture jumps.
- Lumen needs a moment after a jump in brightness. Keep every change slower than half a second, and hold the exposure fixed so that the picture really gets brighter.

**New parts:** summit, land model with all marks, rope, steps of light, sun and morning, tearing wings. **Size: large.** It sets up most of what the other films share.
**Keep it at 60 frames:** the land is a small model (1:20) that is never seen closer than a few metres. The sun is one flat disc with a soft edge, plus the directional light. At most 200 feathers fly, as one instanced mesh. The rope is one tube with a twisted surface, not 28 tubes. Only its frayed end has 28 strands.

## Parts, and who shares them

| Part | First needed in | Also in |
|---|---|---|
| Lake at night, shore, wide opening picture | I | all |
| Feather, crest at the temple, wing in one size | I | all |
| Rings on water and on air | I | II, VIII, X |
| Whole-body tilt around the hips, for falling, flying and lying | V | VI, IV and the Origin duel. Build it once as a control of the hero |
| Each foot placed by the scene, crouch | II | all lifts. `feat/cinematic-deep` already has `Left`, `Right` and `Crouch`. The feet are being renamed `LeftFoot` and `RightFoot`, because the new hands use the old names |
| Hands: `Open`, `Pinch`, `Cradle` and closed fist | I | all |
| Houses and lanterns as lights | II | III to X |
| Giant, near and small | III | IV, V, VI, VIII, X |
| Wave of snow, near and small | IV | V, VI, X |
| Clouds from above with a round hole | V | VI, X |
| Gold seam | VI | VII to X |
| Rope with 8, 16, 22 and 28 strands | VII | VIII, IX, X |
| Lake lit from below | VIII | IX, X |
| Stars in the wings | IX | X |
| Land seen from above, 1:20 | X | V, VI |
| Snow puffs, spray, dust | exists | all |

## Order of building

Sizes assume that the parts from the row above already exist.

| Step | Film | Size | Why now |
|---|---|---|---|
| 1 | I | Small | Exists. Settles feather, wings and opening picture |
| 2 | X, rough | Large | Shows the user the other end of the climb. Simple stand-ins for giant, wave and seam are enough |
| 3 | III | Large | The giant stands in five other films |
| 4 | VII | Medium | The real rope, for VIII, IX and X |
| 5 | VIII | Medium | Uses giant and rope |
| 6 | IX | Medium | Stars in the wings, for X |
| 7 | IV | Large | Slope, village and wave |
| 8 | V | Medium | Whole-body tilt, clouds |
| 9 | VI | Medium | Uses tilt and clouds. The seam |
| 10 | II | Medium | Stands almost alone |
| 11 | X, finished | Medium | All stand-ins become the real parts |

**First show for the user:** I, the rough X and III together. If the climb is clear from those three, the idea works.

## What has to change around the films

- **Names.** Keep `FirstAscension` for I and replace `NextAscension` with one moment for each of II to X in `moments.rs`. Each counts as earned through its own honor, `AscensionII` to `AscensionX`, as I does today. Then all ten can be watched again from Journey.
- **When a film starts.** Go by the level of the hero, not by the honor. The honors belong to the account, so a second hero wouldn't get any film. Tell the moment of the new level each time the level rises, and make sure that I isn't told twice when honor and level arrive together.
- **A second hero.** Their first Ascension plays film I in full, not the short form.
- **Full films.** II to X are no longer `Passing`. They wait for the player and can be skipped like I.
- **Watching again.** Each film brings its own level with it. Today the film for the later Ascensions reads the level from what the hero wears, so a hero at X who watches III again would see ten feathers. Set the crest and the marks on the set from the film.
- **Saves.** From reading `moments.rs` and `Playbill.cpp`: the list of films to watch again is worked out from the honors in the save, and which films were already told is kept only while the game runs. So no save has to change. Prove it with tests: an old account at V gets I to V in the list and no film on loading, a second hero gets film I, and the frame has no `NextAscension` left in any tool or test.
- **One set, many short files.** Put lake, sky, marks, wings and rope in one shared file. Each film is then a file of its own, as the guide asks. Let the shared file take the level and set up everything that stays.
- **Sound.** One tune for all ten, the horn phrase from I. Each film adds one voice. X has all of them, then ends on the single one.
- **The label in Journey** can be the picture: *The wings in the lake*, *The stone giant*, *The falling mountain*, *The still rain*, *The crack in the sky*, *The rope of lights*, *The fallen moon*, *The giant of stars*, *The sun*.
