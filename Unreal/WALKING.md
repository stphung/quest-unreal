# How heroes walk

People see a wrong walk before they can say what is wrong with it. This study compares the old and new walks with measured human motion. [Gait.h](Source/Quest/Gait.h) holds the walk and [Paces.cpp](Source/Quest/Paces.cpp) gives it to the hero. The road, rooms and every scene get it from there. Never fix a walk inside one scene.

## The walk of a person

One **stride** is two steps. It starts when a heel comes down and ends when the same heel comes down again. `L` is the leg, from hip to ground. Multiply it to fit any body.

| | A person | Source |
|---|---|---|
| Stride, at 1.3 m a second | about 1.5 L | [12] |
| Steps a minute, at the same pace | 118 ± 9, and fewer on longer legs | [12] |
| Between the lines of both feet | .13 L, close to the width of a shoe | [2] |
| Each foot on the ground | 61% of a stride | [12] |
| Both feet on the ground | so 22%, in two parts | [12] |
| Center of mass from side to side | 7 cm slow, 4 cm fast | [3] |
| Center of mass up and down | 3 cm slow, 5 cm fast, highest as the feet pass | [3] |
| Hips roll | 11° ± 4, down on the side of the free leg | [1] |
| Hips turn | 13° ± 4, forward with the leg that swings | [1] |
| Knee | 1° at heel strike, 15° as the weight arrives, 4° in the middle, 62° in the swing | [1] |
| Foot | heel strikes with the toes 23° up, flat by 10%, heel rises from 40%, toes leave near 60° down | [1] |
| Chest | turns **against** the hips at this pace, and stays level | [4] |
| Arms | against the legs, 30 to 40° in all, elbow bent 20 to 35° and a little late | [4] [8] |
| Head | stable in space. We aim for less than 5° of turn | [5] |
| Toes over the ground in the swing | 1 to 2 cm minimum | [7] |

Soldiers under load lean forward and flex the knee more at contact [6]. In the game, a heavy load also damps the arms and chest and extends the time on two feet. These are choices for the animation. A bigger body moves slower, by the square root of its size. A person who sets off first moves the weight over the leg that stays, for about half a second ([9]). A stop takes two steps, and the body runs on a little before it settles ([10]). In a turn the eyes go first, then head, chest, hips and feet ([11]).

Animators build the stride around four poses. They are **contact**, **down** (just after, lowest, knee soft), **passing** (one leg nearly straight, hips highest, free hip lower) and **up** (heel off, about to fall into the next contact) ([8]).

### The curve, for anybody who has to walk

Every 10% of a stride from one heel strike, in degrees. The other leg is half a stride later. This is the mean of all 42 adults in [1].

| Share of the stride | 0 | 10 | 20 | 30 | 40 | 50 | 60 | 70 | 80 | 90 |
|---|---|---|---|---|---|---|---|---|---|---|
| Thigh ahead of the hip | 31 | 29 | 19 | 8 | -1 | -8 | -6 | 13 | 28 | 32 |
| Knee bent | 1 | 14 | 13 | 7 | 4 | 7 | 28 | 60 | 55 | 21 |
| Toes above the heel | 23 | 2 | 0 | 0 | -3 | -11 | -45 | -62 | -31 | 7 |
| Hip on this side up | 1 | 4 | 5 | 1 | 0 | -1 | -4 | -5 | -1 | 0 |
| Hip on this side forward | 6 | 5 | 4 | 1 | -2 | -6 | -5 | -4 | -1 | 3 |

`Gait::Person`, `Gait::Carriage`, `Gait::Arm` and `Gait::Walker` need no Unreal and know no hero. Fill in a `Gait::Body` from the skeleton of a mercenary or a monster with two legs and call `Step` once a frame.

## What ours did

We recorded 599 level frames per study at 30 fps and 132 cm/s in light gear, from the side, front, back, three-quarter and at boot height. The old walk is 7f656e2 and the new walk here is 87f911d. Distances and rotations are peak to peak unless marked otherwise. The human column includes approximate animation targets. Whole-body center of mass (COM) gives a rough guide to pelvis travel. Thigh and foot angles on the rig are relative to the world. Joint definitions, shoes and proportions differ from the study.

| | Rowan before | Rowan now | Aspen before | Aspen now | A person |
|---|---|---|---|---|---|
| Steps a minute | 127.7 | 99.1 | 127.7 | 100.7 | 118 ± 9 |
| Stride in leg lengths | 0.99 | 1.28 | 1.01 | 1.28 | ~1.5 |
| Step width in leg lengths | 0.34 | 0.20 | 0.23 | 0.13 | 0.13 |
| Step width, cm | 42.0 | 25.3 | 28.0 | 16.0 | — |
| Step width / hip joint spacing | 1.62 | 0.97 | 1.27 | 0.73 | — |
| Hips from side to side, cm | 5.2 | 6.8 | 5.2 | 4.3 | 4–7 (COM) |
| Hips up and down, cm | 5.2 | 6.2 | 5.2 | 6.1 | 3–5 (COM) |
| Head from side to side, cm | 2.8 | 6.2 | 2.5 | 3.8 | — |
| Head up and down, cm | 5.5 | 6.4 | 5.4 | 6.4 | — |
| Hips turn, degrees | 12.0 | 10.2 | 12.0 | 12.1 | 13 |
| Hips roll, degrees | 4.0 | 6.2 | 4.0 | 7.4 | 11 |
| Chest turn, degrees | 20.0 | 6.7 | 20.0 | 6.2 | opposes hips |
| Chest roll, degrees | 6.0 | 1.4 | 6.0 | 1.6 | small |
| Shoulder line turn, degrees | 35.0 | 11.2 | 41.8 | 12.9 | — |
| Shoulder line roll, degrees | 12.9 | 2.4 | 16.2 | 3.3 | — |
| Chest usually turned, degrees | 6.9 | 0.0 | 6.9 | 0.0 | 0 |
| Head turn, degrees | 4.0 | 1.3 | 4.0 | 1.2 | under 5 |
| Lean ahead, degrees | 3.2 | 3.0 | 3.2 | 3.0 | 2 to 5 |
| Sword arm swing, degrees | 11.9 | 22.8 | 13.0 | 22.3 | 30 to 40 |
| Guard arm swing, degrees | 19.9 | 35.4 | 20.5 | 35.3 | 30 to 40 |
| Sword elbow bend, usual | 64.4 | 33.4 | 66.1 | 33.7 | 20 to 35 |
| Guard elbow bend, usual | 70.1 | 29.0 | 70.3 | 30.3 | 20 to 35 |
| Both feet down, share | 0.5% | 27.4% | 0.5% | 27.9% | 22% |
| One knee against the other, degrees | 16.6 | 0.8 | 15.8 | 0.9 | 0 |
| Thigh at 0 / 10 / 30 / 75%, ° | 36 / 31 / 13 / 32 | 32 / 24 / 2 / 23 | 35 / 29 / 11 / 31 | 28 / 23 / 2 / 16 | 31 / 29 / 8 / 22 |
| Knee at 0 / 10 / 30 / 75%, ° | 48 / 51 / 41 / 75 | 30 / 26 / 11 / 83 | 44 / 47 / 35 / 73 | 21 / 24 / 11 / 65 | 1 / 14 / 7 / 62 |
| Foot at 0 / 10 / 30 / 75%, ° | 1 / 0 / 0 / -7 | 20 / 3 / 0 / -53 | 1 / 0 / 0 / -7 | 20 / 3 / 0 / -53 | 23 / 2 / 0 / -49 |

At the same speed, cadence equals 120 times speed divided by stride length. These rigs have 125 and 123 cm legs. Their boots also set a lower bound on step width. The broader rig still bends its knee more at contact and in swing than the barefoot reference. Its pelvis travels further sideways than before even though the shoulder line rocks far less. The comparison changes several things at once and cannot rank their effects.

On level ground, the largest frame-to-frame displacement of a bearing sole point was under 0.002 cm across the four new light and heavy takes. Contact allows 0.01 cm for rounded boot measurements. The old recordings have no sole dimensions, so their contact share is an estimate. Check the road separately with `check_travel.py`. On seven live journeys its largest reported heel slip fell from 0.36 to 0.15 cm.

### What made the walk read as a waddle

1. **The body tipped as one block.** Hips and chest leaned to the same side at the same moment, and the shoulders swung by 35 to 42° on top. A person's shoulders stay level while the hips work under them.
2. **The feet were too far apart.** The boots kept to the width of the fighting stance, so each step reached sideways as well as forward.
3. **The knees never straightened.** They stayed bent by 35 to 51° through stance, as in a crouch.
4. **The feet barely rolled.** The toes were only 1° up at contact, and there was hardly a moment with both feet down.
5. **The chest always looked 7° to one side**, and one leg bent up to 17° more than the other. Both came from the fighting pose, and the second one looked like a limp.
6. **The steps were short and quick**, because one length served every body.

## What the walk does now

Regular road travel feeds distance into [the native animation graph](Source/Quest/HeroMotion.cpp). Quinn's shared mannequin loop covers two strides. The graph blends it with guard. Both heroes play the same cleave, rise, crosscut and thrust in the montage slot for the starter blade and greatsword. The starter uses the source grip line to orient the blade, then blends the idle arm from the left clavicle through the fingers. The bare hand and fitted glove follow the animated palm. Contact comes from the queued game cue, including a held impact frame. The animation never sends an attack or changes its result.

On the road, Stride Warping fits the loop to the crossing. Foot Placement receives the component travel removed from the in-place clip. It locks and releases the foot goals and adjusts the pelvis. Unreal Leg IK uses the separate mannequin IK feet to solve the visible legs. The graph runs on the equipped body. Measure its real ankles and palms after fitting the weapon and clothes.

The staged hill and stairs supply heights through a function. They have no walkable collision for Foot Placement to trace. These scenes, the pier, room passages and actions outside the montage set still supply their own contacts to Two Bone IK. Revert the scoped motion change and rebuild the editor and generated art to roll back. The following measurements describe the staged walker.

- **A boot that is down stays where it is.** The walker plans each landing on the real ground, then the hips, knees and chest follow. Slopes, stairs, bends and a stop in the fighting stance come out of the same plan.
- **The body moves before the foot.** The weight goes over the leg that stays for about .4 s before the other one lifts. In a stop the hips run on by 2 cm and come back.
- **The rig supplies the measurements** of legs, hips, shoulders and boots. A new hero needs no numbers.
- **Weight shows without stomping.** Armor and a heavy weapon shorten the stride, keep both feet down for longer, lean the trunk ahead and still the arms. The body bounces less.

A scene sets `Actor.Walk` to 1 and moves `Actor.Steps` by the distance over `Actor::StepLength`. Give a start and a stop about .9 s each, and end `Steps` on a whole number.

### Weight and timing in scenes

Leave `Hero.Bear` at zero for the usual stance. Move it smoothly to +1 for weight on the lead leg or −1 for the rear. The loaded hip rises and the chest tilts the other way. With `Hero.Gather` near 1, the free heel can rise and the free leg steps first. From the wide fighting stance the rear leg has to go first to clear the other leg.

To stand at ease in a scene use `Hero.Bear = Gait::Legs(T, Seed)`. The weight changes sides over 0.9 s every 8.2 to 14.8 s, reproducibly even when the film jumps to a later shot. Choose a fixed seed per actor. The road uses this automatically while at rest. A strike, a fishing action or a deliberate roster pose has its own balance.

Use `Gait::After(track, T, Gait::Part::Hands)` to evaluate a track at the time felt by the hands. Hips lead, then chest at 0.06 s, head at 0.10 s and hands at 0.15 s. Pass the part that was touched as a fourth argument for motion imposed from outside. These are animation timings. Clamp the track at its start if negative times are meaningless. For values only known as they happen, record them with `Gait::Trail::Note` and reset the trail at each cut.

## Check it

`check_gait.py` proves the walk without Unreal and is part of `make check`. The old walk is still in its study and has to fail. `walk.py` films and measures a hero in the running game. [The playtest guide](PLAYTEST.md#check-the-walk) has the commands.

## Sources

1. Fukuchi, Fukuchi and Duarte (2018), 42 adults over ground and on a treadmill, with [all of their data](https://doi.org/10.6084/m9.figshare.5722711). [PeerJ 6:e4640](https://doi.org/10.7717/peerj.4640)
2. Donelan, Kram and Kuo (2001), the width of a step and what it costs. [Proc. R. Soc. B 268](https://doi.org/10.1098/rspb.2001.1761)
3. Orendurff and others (2004), how the body's weight moves at each speed. [JRRD 41(6A)](https://doi.org/10.1682/jrrd.2003.10.0150)
4. Huang and others (2010), chest against hips and arms against legs. [PMC3048239](https://pmc.ncbi.nlm.nih.gov/articles/PMC3048239/)
5. Hirasaki and others (1999), [head motion during walking](https://doi.org/10.1007/s002210050781).
6. Majumdar and others (2010), soldiers with loads. [Ergonomics 53](https://pubmed.ncbi.nlm.nih.gov/20496244/)
7. [Minimum toe clearance during walking](https://pmc.ncbi.nlm.nih.gov/articles/PMC4021142/)
8. Monmouth University, [Walk cycle](https://animation.monmouth.edu/instruct/animation/walk-cycle/), following Richard Williams.
9. The shift before a first step, 34 young adults. [PMC12394281](https://pmc.ncbi.nlm.nih.gov/articles/PMC12394281/)
10. Stopping in two steps, 30 people. [PubMed 24930945](https://pubmed.ncbi.nlm.nih.gov/24930945/)
11. Turning by 180°, 21 people. [PMC8074235](https://pmc.ncbi.nlm.nih.gov/articles/PMC8074235/)
12. Pace, stride and stance over ground. [Table in PMC1866234](https://pmc.ncbi.nlm.nih.gov/articles/PMC1866234/table/T1/)

The wider motion study supplied references 9 to 11. The arm and elbow ranges are animation targets for a free arm. Weapons reduce that swing.
