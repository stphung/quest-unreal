# How a hero moves

A study for everyone who poses a hero in this game: the arms, the body, a fight, and how far to exaggerate. Everything here is a target or an angle over time, because heroes move in C++ and have no animation files.

**How to read a number.** Each one says where it comes from.

- **[M]** was measured on people. The source is linked.
- **[T]** is taught by animators or was said by developers. The source is linked.
- **[C]** is worked out here from a measured rule and our own limb lengths.
- **[G]** is a guess to start from. Nothing solid was found. Change it when the picture says so.

**Units that fit any body.** `H` is body height, and `La` is upper arm plus forearm. On the body that the poses were first set on, `H` is 238 cm, `La` is 94 cm and the collarbone is 27 cm. Write `La * .4`, never `38`. Angles need no scaling.

Line numbers are those of `main` at 7f656e2, unless a branch is named.

## A. Arms, shoulders and hands

### A1. What goes wrong today, in one picture

`PlaceArm` was copied line by line into a small script and given some ordinary places for the right hand, with the chest upright and square. "Behind" means that the upper arm points behind the body.

| The hand goes | Upper arm raised, today | Points, today | With the rule in A3 |
| --- | --- | --- | --- |
| to the belt, in front | 20° | 9° ahead | 19°, 8° ahead |
| straight ahead at shoulder height | 67° | 72° ahead | 67°, 76° ahead |
| **to the brow** | **160°, elbow above the head** | **34° behind** | 88°, 77° ahead |
| **high above the shoulder** | 145° | **27° behind** | 142°, 33° ahead |
| **hilt above the head, to strike** | 124° | **50° behind** | 119°, 20° ahead |

For comparison, combing one's hair takes 119° ± 10 [M: [Rundquist 2009](https://pubmed.ncbi.nlm.nih.gov/19620827/)]. Of 4,000 random places within reach, 18% bend today's arm in a way that I count as impossible, and 5% with the new rule [C]. "Impossible" here is raised over 160°, or over 70° while pointing more than 30° behind or 140° across.

**Why.** The elbow is pulled toward one fixed direction: out, back and down (Meadow.cpp:90). A hand at the brow lies up, ahead and inward, almost exactly the opposite way (167° apart). What is left of the direction after the projection is nearly nothing and points **up**. So the elbow flies over the head.

### A2. What the shoulder does

| Joint, from arm down to arm fully up | Moves by | Source |
| --- | --- | --- |
| Collarbone lifts | 6° (11 to 17) | [M] [Ludewig 2009](https://pmc.ncbi.nlm.nih.gov/articles/PMC2657311/), pins in the bone, 12 people |
| Collarbone goes **back** | 16° (23 to 39) | same |
| Collarbone rolls back about its length | 31° | same |
| Shoulder blade turns up | 39° (50° in [McClure 2001](https://pubmed.ncbi.nlm.nih.gov/11408911/)) | [M] |
| Shoulder blade tips back | 21° (30° in McClure) | [M] |
| Upper arm in its socket | 85° | [M] Ludewig |
| Upper arm rolls outward about its length | 10° to 51°, by the direction of the raise | [M] Ludewig |

- **The share is one third.** For 2.1 to 2.4 degrees in the socket, the blade turns 1 [M: Ludewig]. An arm at 90° is 60° of arm and 30° of shoulder blade.
- **A raise straight ahead** pulls the collarbone back less than a raise to the side, by up to 15° in the middle of the way [M: Ludewig].
- **Lowering** runs the same way back, within a few degrees [M: Ludewig].
- **To reach the top at all**, the upper arm has to roll outward [M: [An 1991](https://pubmed.ncbi.nlm.nih.gov/1984044/)]. An arm that goes up without rolling looks screwed on.

No source was found that measures how far the shoulder goes forward in a long reach. The two values for it below are guesses.

### A3. Where the elbow points

People keep the elbow in the plane through **shoulder, wrist and face**, on the side away from the face, as if the hand were always ready to come to the mouth. This rule alone predicted the elbow of five people within about 1.4° to 6° on average, while they reached for things in front of them [M: [Kim and others 2012](https://users.wpi.edu/~zli11/papers/C2012_ICRA_Rosen_KinematicRedundancy.pdf), table II]. The study didn't cover raised or fighting arms. For those I add gravity and a pull forward, both [G], and checked the result against A1.

```cpp
// Out is -1 for the right arm and 1 for the left. Face is a point at the mouth:
// the Head bone plus Look.RotateVector({0, .063 * H, .034 * H}).
const double Arm = L1 + L2, High = FMath::SmoothStep(-.1, .6, Delta.Z / Arm);
const FVector Away = FVector::VectorPlaneProject(A.GetLocation() - Face, Axis) / (Face - A.GetLocation()).Size();
const FVector Hang = FVector::VectorPlaneProject(Chest.RotateVector({Out * .35, .8 * High, -1.}), Axis);
const FVector BendDir = (Away + .5 * Hang).GetSafeNormal();
```

`ElbowOut` can stay as an extra push on `Hang.X`. A few places still have no good answer, mostly with the hand close to the face. There the elbow moves up to 6.5 cm for 1 cm of hand (8.8 today), so look at those poses.

**The bend must sit on the inside of the elbow.** Today the upper arm and the forearm each turn the shortest way (Meadow.cpp:95). The crease of the sleeve ends up 15° to 70° away from where the arm really bends in a sword cut, and over 90° away with a raised hand [C]. Turn both by the same hinge:

```cpp
const FVector RestHinge = U ^ V, Hinge = BendDir ^ Axis;  // also right for a straight arm
auto Frame = [](FVector Along, FVector Pin) { return FRotationMatrix::MakeFromXZ(Along, Pin).ToQuat(); };
const FQuat UpperTurn = Frame(Joint - A.GetLocation(), Hinge) * Frame(U, RestHinge).Inverse();
const FQuat LowerTurn = Frame(Hand - Joint, Hinge) * Frame(V, RestHinge).Inverse();
```

This gives the outward roll of A2 for free. The roll belongs to the elbow end of the upper arm. At the shoulder end the skin should hardly turn, so spread it with a twist bone or by weights from 0 at the shoulder to 1 at the elbow. On people, 20% to 48% of this roll never reaches the skin of the upper arm [M: [Cutti 2005](https://pubmed.ncbi.nlm.nih.gov/15760751/)].

### A4. The moves, over time

`t` runs from 0 to 1 over the move. "Up" is how far the upper arm is from hanging. "Ahead" is where it points: 0° to the side, 90° straight ahead, over 90° across the chest. Poses are [C] from A3 with the hand in the given place, collarbone values follow A2, and times are [G] unless marked.

| Move, and how long | t | Hand, from the shoulder in `La` (out, ahead, up) | Up | Ahead | Elbow bent | Collarbone up / back | Who leads |
| --- | --- | --- | --- | --- | --- | --- | --- |
| **Raise the arm** 0.9 s | 0 | .07, .18, -.94 | 16° | side | 35° | 0 / 0 | eyes |
| | .3 | .05, .67, -.62 | 29° | 55° | 51° | 0 / 0 | shoulder and elbow together |
| | .6 | .02, .93, 0 | 71° | 75° | 44° | 3 / 0 | |
| | .8 | .02, .67, .61 | 110° | 68° | 48° | 8 / 11 | shoulder blade ends the raise |
| | 1 | .02, .29, .98 | 155° | 57° | 20° | 9 / 12 | hand and fingers arrive last |
| **Reach ahead** 0.7 s | 1 | .03, .88, 0 | 67° | 76° | 53° | 3 / 0 | eyes, then hand |
| past the arm's length | 1 | over .95 | 80° | 80° | 15° | 3 / **-14 forward** [G] | chest turns 10° to 20° [G] |
| **Hand to brow** 0.7 s | 0 | .10, .14, -.91 | 22° | side | 43° | 0 / 0 | |
| | .5 | -.03, .51, -.14 | 31° | 37° | 117° | 0 / 0 | **the elbow folds first** |
| | 1 | -.18, .34, .37 | 88° | 73° | 118° | 5 / 0 | then the upper arm lifts, head dips 5° to meet it |
| **Across the body** 0.7 s | .5 | -.05, .54, -.62 | 19° | 34° | 70° | 0 / 0 | |
| to the other shoulder | 1 | -.48, .29, -.06 | 25° to 46° | 160° | 113° | 0 / **-12 forward** [G] | chest turns 10° toward it [G] |

Reaching for the armpit of the other side takes 46° ± 12 of raise [M: Rundquist], so let the elbow come up a little there. Reaching the back of the head takes about 140° of bend at the elbow [M: [Morrey 1981](https://pubmed.ncbi.nlm.nih.gov/7240327/)].

**The overhead swing**, one hand. Times count back from the contact. They come from pitching a ball, the best measured overhead blow of one arm, as shares of the whole time from start to release [M: [Nissen 2007](https://pubmed.ncbi.nlm.nih.gov/17762368/), 24 pitchers]. Part C has the rest of the body.

| Share of the time to contact | In our 0.38 s | What happens | Up | Ahead | Elbow bent |
| --- | --- | --- | --- | --- | --- |
| .5 | -.19 s | Hilt passes the ear, collarbone back | 56° | 19° | 146° |
| .65 [M] | -.13 s | **Hips face the target** | 112° | side | 122° |
| .76 [M] | -.09 s | **Chest faces it.** The hand is still behind | 112° | side | 122° |
| .83 [M] | -.06 s | Arm laid back the furthest, elbow already going forward | 98° | 65° | 70° |
| 1 | 0 | **Contact.** The arm is not quite straight | 73° | 82° | 49° to 25° |
| after | +.05 to +.15 s | Forearm rolls palm down, hand crosses to the other knee | 29° | 115° | 20° |

At release a pitcher's upper arm is 93° to 96° from the body [M: [Marsh 2018](https://pubmed.ncbi.nlm.nih.gov/30505636/)]. For a strong blow, contact is **at chest to shoulder height with the elbow at shoulder height**. Reach lower with the knees and the hips, not by dropping the arm.

### A5. Which joint starts, and by how much

- **A calm reach: shoulder and elbow start together.** Their angles stay locked to each other at any speed. Only the wrist is on its own, and it is shorter and varies from one time to the next [M: [Lacquaniti 1982](https://pubmed.ncbi.nlm.nih.gov/7069463/)]. A visible chain of delays in a calm reach looks like rubber.
- **A blow or a throw: one after another, from the hips out.** Use the shares in A4.
- **The hand slows early.** The last 25% of the time is a slow arrival, however long the way [M: [Jeannerod 1984](https://pubmed.ncbi.nlm.nih.gov/15151851/)]. `SmoothStep` is the same forward and backward. `SmoothStep(0, 1, Pow(t, .85))` starts at rest too, is fastest at t = .39 and arrives more slowly [G].
- **Fingers open on the way and begin to close when the hand slows**, at t = .75 [M: Jeannerod].
- **A relaxed hand arrives late.** When the arm stops, a loose wrist takes .41 to .48 s to settle and the fingers .38 s [M, one person: [Neff and Seidel 2006](https://www.cs.ucdavis.edu/~neff/papers/amdo_06_NeffSeidel.pdf)]. So run the wrist and fingers on the same curve about .1 s behind the forearm [G] and let them drift on for .4 s.
- Animators teach the same for free arms: the move begins at the shoulder, the elbow bends, and the wrist trails until last [T: [Lemay](https://www.brianlemay.com/Pages/animationschool/animation/1stsemesteranimation/successivebreaking.html)].

### A6. The wrist and the forearm

- **The wrist can't twist.** Palm up and palm down is the forearm, spread along its length: nothing at the elbow, all of it at the wrist. Daily life uses 50° each way [M: Morrey].
- **Limits of the wrist:** 54° toward the palm, 60° toward the back, 40° toward the little finger, 17° toward the thumb. Most tasks stay within 40° [M: [Ryu 1991](https://pubmed.ncbi.nlm.nih.gov/1861019/)].
- **A hanging wrist is bent back by about 16°**, not straight [M: [Lee and Jung 2014](https://pubmed.ncbi.nlm.nih.gov/24629871/)].

Get the hand's turn relative to the forearm, split it, and limit it:

1. `Local = (LowerTurn * Chest)^-1 * Wrist`. On the left arm, first turn the rest forearm onto the hand's forward axis, because it doesn't rest straight ahead.
2. The part of `Local` around the forearm goes to `ForearmTwist`, at most 80° [G]. The rest is the wrist, within the limits above.
3. What the wrist can't give, take back in this order: turn the grip on the shaft by up to 30° [G], swing the elbow, then give up on the angle of the blade.

### A7. How the armour is worn

What museums record about real plate [M, of surviving pieces]:

- A shoulder plate **hangs from the collar** by a strap at its top. Its lowest strip is **strapped around the inside of the upper arm**, and its lower edge catches a pin on the arm plate ([Fitzwilliam HEN.M.8D-1933](https://data.fitzmuseum.cam.ac.uk/id/object/17760)). Those straps are modern replacements of old ones.
- The strips between are held by leathers and by rivets that slide in slots (same piece). So each strip takes a little more of the arm's swing than the one above it.
- The arm plate has a turning ring that lets the lower part roll with the arm (the "turner", same piece).

What follows for us. The shares are [C] from A2 where a joint is named, otherwise [G].

| Piece | Sits on | Swing of the upper arm it takes | Roll it takes | Moves away from the body |
| --- | --- | --- | --- | --- |
| Breastplate, collar | chest | 0 | 0 | |
| Shoulder plate, one piece | end of the collarbone | **1/3, the same at every height** | **0** | from 60° up: .008 `H` out and up, so that it clears the neck [G] |
| Shoulder plate with N strips | collarbone | strip i takes 1/3 + (i/N) × 1/2 | 0 | |
| Upper arm sleeve and strap | upper arm | all | .5 to .8 (from Cutti) | |
| Elbow plate | hinge of the elbow | upper arm plus **half of the bend** | all of the upper arm | |
| Bracer, vambrace | forearm | all | .5, its strap is near the middle | |
| Cuff of the gauntlet | wrist | all | .9 | takes a third of the wrist's bend |
| Back of the gauntlet | hand | hand | hand | |
| Finger plates | each finger bone | | | |

- **Weight shows as delay.** Let loose shoulder plates and hanging straps run .03 to .05 s behind the shoulder and overshoot once by 2° to 4° when it stops [G]. Never more, or they look like cardboard.
- **If a plate meets the helmet**, it tips outward and slides, as real ones do on their leathers. It never sinks in.

### A8. Hands

Bend of each joint in degrees: knuckle / middle / tip. The thumb is root / knuckle / tip.

| Pose | Thumb | Index | Middle | Ring | Little | Spread between fingers | Wrist |
| --- | --- | --- | --- | --- | --- | --- | --- |
| **Relaxed** [M: [Lee and Jung 2010](https://www.koreascience.kr/article/JAKO201030859417237.pdf), 40 people, rounded] | 47 / 43 / 9 | 27 / 26 / 10 | 32 / 27 / 10 | 24 / 32 / 8 | 29 / 34 / 12 | little finger 12° away, others 0 to 3° | 16° back |
| **Relaxed, softer look** [M, one person: Neff] | 28 / 36 / 24 | 40 / 50 / 35 | 42 / 50 / 38 | 42 / 50 / 38 | 29 / 42 / 40 | 0, little 6° | straight |
| **Hanging, arm down** [M, one person: Neff] | 34 / 38 / 26 | 19 / 20 / 1 | 21 / 25 / 3 | 21 / 25 / 3 | 15 / 18 / 12 | 0 | |
| **Open, offering or catching light** [G] | 15 / 10 / 5 | 5 / 12 / 5 | 10 / 16 / 6 | 15 / 20 / 8 | 12 / 22 / 10 | 8°, 4°, 8° | 20° back |
| **Flat on stone** [G] | 25 / 10 / 5 | 0 / 5 / 2 | 0 / 5 / 2 | 0 / 6 / 2 | 0 / 8 / 3 | 10°, 5°, 12° | as the surface asks, up to 60° |
| **Pointing** [G] | 35 / 40 / 20 | 5 / 8 / 3 | 60 / 75 / 40 | 68 / 85 / 45 | 70 / 85 / 45 | 0 | 5° back |
| **Something thin**, thumb against two fingers [G] | 40 / 20 / 15 | 50 / 45 / 15 | 55 / 50 / 20 | 45 / 45 / 20 | 35 / 40 / 20 | 4° | 20° back |
| **Around a shaft** [M average: [Hume 1990](https://pubmed.ncbi.nlm.nih.gov/2324451/); per finger G] | 40 / 21 / 18 | 55 / 65 / 39 | 60 / 62 / 39 | 64 / 58 / 39 | 68 / 52 / 39 | 0 | tilt of the shaft in the palm 20° to 30° |
| **Fist** [M limits: [2024, 390 hands](https://pubmed.ncbi.nlm.nih.gov/39345665/)] | 45 / 50 / 60 [G], over the index and middle finger | 86 / 97 / 82 | 87 / 96 / 82 | 84 / 96 / 83 | 85 / 92 / 85 | 0 | 15° back |

- **A thinner shaft bends the knuckles and middle joints more. The tip joint stays the same** [M: [Lee and Rim 1991](https://pubmed.ncbi.nlm.nih.gov/2033951/)]. In a grip the index finger bends most in the middle, the little finger at the knuckle [M: [Thomine 1985](https://pubmed.ncbi.nlm.nih.gov/4026431/)]. The rows for the shaft follow that.
- **Two controls are enough.** Two patterns that move all the joints together explain over 80% of how hands shape themselves for many familiar objects [M: [Santello 1998](https://pubmed.ncbi.nlm.nih.gov/9822764/)]. Blend between the rows above, then vary one finger.
- **No flat hands.** The knuckles form an arc, the fingers curl across the palm, one finger leaves the group, and the little finger closes first and opens last [T: [AnimSchool](https://blog.animschool.edu/tag/hand-posing/)]. Between fingers use .02 to .04 s [G].

### Wrong today

1. **There is only a fist.** `Fist` builds fingers closed around a grip (Traveler.cpp:2576), both gloves are that mesh (2763 and 2866), and the skeleton ends at `Grip` and `GuardGrip` (rowan.py). Every raised, laid down, offered or pointing hand in every film is this fist without a sword. No branch has another hand. Better wrist angles can't fix it.
2. **The elbow has no good direction when the hand goes up**, and flies over or behind the head (Meadow.cpp:90 to 92, see A1).
3. **Upper arm and forearm turn separately**, so the elbow bends out of its side (Meadow.cpp:95 and 96).
4. **The shoulder goes the wrong way.** It slides 9 cm **forward** and 10 cm up (Meadow.cpp:60). Measured, it goes back and up a little. Ten centimeters is about 21° of the collarbone, over three times the measured 6°. The slide also ignores where the chest faces.
5. **It goes too late.** It depends on the height of the hand in centimeters, from -12 to 43 (Meadow.cpp:58). With the hand at shoulder height only 12% of it has happened, then the rest comes at once. That is the jerk in the shoulder. It isn't scaled to the arm either.
6. **Nothing limits the wrist**, and the forearm doesn't know where the hand is turned (Meadow.cpp:100, 106 and 116). At the contact of the sword cut the hand is bent about 96° sideways from the forearm, toward the little finger. A wrist can do about 40° [C from RowanMotion.cpp:211].
7. **The shoulder plate lets go as the arm rises.** It follows the arm by 36% when low and by 23% when high (Meadow.cpp:1294), takes the arm's roll with it, and its strap offset points along the world, not the chest (1295 and 1296).
8. **The bracer takes the whole roll at the elbow already** (Meadow.cpp:115), so it spins like a sleeve on a stick.

### Do this instead

In this order. Each step can be seen alone.

1. **Build the hand from joint angles.** Give `Fist` the table in A8: a palm, four fingers and a thumb, each bone turned by its angle, with `Digit` drawn along it. Make the meshes for relaxed, open, flat, pointing, pinch, shaft and fist at dressing time and show the one needed. A change hides well while the arm moves fast. Add `HandPose` for left and right to `Cinema::Actor`. An empty hand is **relaxed** by default, never a fist.
2. Use the new elbow direction and the shared hinge (A3).
3. Turn the collarbone by angles, from the raise `E` of the upper arm after the first solve, then solve again. Two rounds are enough: `Lift = 9° * SmoothStep(30, 130, E)` and `Back = 16° * SmoothStep(30, 130, E) - 14° * Far - 12° * Across`. `Far` rises from 0 to 1 while the target goes from .85 to 1.02 `La`, straight ahead only. `Across` rises while the hand crosses the body. The lift is 1.5 times the measured one, for armour that has to be read from far away [G]. A shrug by feeling comes on top, up to .015 `H`.
4. Split and limit the wrist (A6).
5. Hang the armour by the table in A7. For the shoulder plate take only the swing: `Swing = FindBetweenVectors(rest upper arm, upper arm now)` in the chest's space, a third of it, then the chest.
6. Give the wrist and the fingers their own later clock (A5).

**Check it** by laying out the five hands of A1 side by side, from the front and from the side, on every body. The crease must lie on the inside, the upper arm never points behind the back above 70°, and no wrist bends past its limit.

## B. Body and weight

### B1. Four rules that everything below follows

1. **The body moves before the foot does.** Weight goes over the leg that stays, and only then can the other leg leave the ground. People do this for .48 s ± .12 before a first step [M, 34 young adults: [Shaham 2025](https://pmc.ncbi.nlm.nih.gov/articles/PMC12394281/)].
2. **Where the push comes from decides who leads.** A body that moves itself starts at the hips and ends at the hands. A body that is moved by something starts at the place that was touched, and everything else trails.
3. **The middle of the weight stays over the feet, or the body is falling, pushing or pulling.** If it carries something, the body goes the other way by `load / body weight * distance of the load` [C]. A pose where nothing went the other way shows no weight. Animators teach the same: a balanced body makes a heavy object look light [T: [AnimSchool, Anthea Kerou](https://blog.animschool.edu/?p=1031)].
4. **Big bodies take longer.** Under the same gravity, time grows with the square root of size [C]. A body of 238 cm needs 1.17 times as long as a person of 175 cm for the same step, fall or swing. A creature five times the hero's height needs 2.2 times as long as the hero. Times marked [M] below are people's. Multiply them by `sqrt(H / 175)`.

### B2. Who starts, and how much later the next one

Seconds after the first part. Use them as a delay on the same track, and not as a new move.

| Movement | First | Then | Source |
| --- | --- | --- | --- |
| Turn on the spot, calm | eyes, then head 0 | chest .04, hips .06, first foot .28, second foot .59 | [M, 21 young adults turning 180°: [Khobkhun 2021](https://pmc.ncbi.nlm.nih.gov/articles/PMC8074235/)]; eyes first [M: [Hollands 2004](https://research.birmingham.ac.uk/en/publications/a-new-paradigm-to-investigate-the-roles-of-head-and-eye-movements/)] |
| Turn on the spot, fast | head 0 | chest .03, hips .05, first foot .17, second foot .37 | [M, same] |
| Change direction while walking | head | the rest of the body | [M, order only: [Hollands 2001](https://pubmed.ncbi.nlm.nih.gov/11521154/)] |
| First step | weight to one side and back 0 | foot leaves .48 | [M, Shaham] |
| Standing effort: heave, shove, lift | hips 0 | ribs .07, arms .12 | [G], already used in `LeviathanLanded.cpp` on `feat/cinematic-leviathan` and it is right in kind |
| Pulled by the hands | hands 0 | ribs .05, hips .10, head .12 | [G], same file for the first three |
| Struck on the chest | ribs 0 | shoulders .03, head .06, hands .10, knees .10, foot .25 | [G], order from rule 2 |
| Settling after any stop | hips 0 | chest .06, head .10, hands .15, cloth .2 | [G] |

In a turn, the feet do about 75° per step, and the head peaks at 180°/s when calm and 270°/s when fast [M, Khobkhun]. The head is ahead of the chest by only a few hundredths of a second at the start. What reads as "looking first" is mostly that the *feet* are so late.

### B3. Standing with life

- **Breathing.** 15.8 breaths a minute at rest, so 3.8 s each, and half of all people lie between about 14 and 17.5 [M, 2,224 adults of 39 to 88: [KORA 2025](https://pmc.ncbi.nlm.nih.gov/articles/PMC11896064/)]. Breathe in for .4 of it, out for .45, and rest for .15 [G]. It lifts the ribs first, then the collarbones .1 s later, and tips the head back 1° [G]. After a fight: 1.6 s a breath, three times as large, slowing over 20 s [G].
- **Weight shifts.** People left alone move their weight to another place about every 200 s sideways and 316 s forward and back, and make a quick shift and return every 49 to 59 s [M, 10 people: [Duarte 1999](https://pubmed.ncbi.nlm.nih.gov/9924098/)]. The size is about 2 cm under the feet. That is far too rare and small for a game, so exaggerate it knowingly: a real shift onto the other leg every 8 to 15 s, never at a fixed interval, .9 s long, hips .02 to .03 `H` sideways [G].
- **One leg carries.** The hip over the standing leg is higher by 4°, the shoulders tilt the other way by 3°, and the free knee is loose by 15° [G]. This is what makes a standing figure look relaxed. Two straight, equal legs look like a toy.
- **One thing at a time.** Breath, weight, look and hands need different lengths that never line up: 3.8 s, 8 to 15 s, 4 to 7 s, 11 to 20 s [G]. Draw the next moment from a seed instead of a sine.

### B4. Phase tables

Angles are away from upright. "Sink" is how far the hips drop. Every row without a mark is [G], with its order from B2.

| Movement | Phase | Time | What the body does | Leads |
| --- | --- | --- | --- | --- |
| **Start walking** 1.0 s | shift | 0 to .48 s [M] | the foot that will step presses the ground, and that sends the hips .04 `H` over the *other* foot. Ankles let the body fall forward 3°. No foot has moved yet | hips |
| | first step | .48 to .9 | short, .7 of a full one; arms begin with the foot and not before | thigh |
| | speed | by step 3 | lean 5° while gaining speed, back to 1 or 2° when steady | |
| **Stop** 2 steps [M: [Ryckewaert 2014](https://pubmed.ncbi.nlm.nih.gov/24930945/), 30 people] | brake | step 1 | foot lands further ahead, chest leans back 3°, knee takes .02 `H` | foot |
| | close | step 2 | second foot comes level, hips overshoot .01 `H` forward | |
| | settle | .4 s | hips return, chest .06 later, head .10, hands .15 | hips |
| **Crouch** .5 s | drop | 0 to .35 | hips go back .06 `H` and down .15 `H`, chest forward 30°, knees out over the toes | hips |
| | settle | .15 | one overshoot of .01 `H` | |
| **Pick something up** 1.7 s | look | −.3 to 0 | eyes, head 20° down | eyes |
| | down | 0 to .6 | step next to it first; knees and hips together, chest 40°, free hand on the thigh or out | hips |
| | take | .6 to .85 | fingers close before the hand lifts. The hips have already started up at .75 | fingers |
| | up | .75 to 1.5 | hips, chest .1 s later, object last, close to the body | hips |
| **Kneel** 1.3 s | step back | 0 to .4 | weight onto the front leg first, rear foot .25 `H` back on its toes | hips |
| | down | .4 to 1.0 | hips straight down, chest upright within 10°, slowest just before the knee touches | front thigh |
| | touch | 1.0 | knee, then .01 `H` of give, then head bows .15 s later | knee |
| **Stand up from it** 1.4 s | load | 0 to .35 | chest forward 25° until the weight is over the front foot; hand on the knee or the sword | head |
| | push | .35 to 1.0 | hips rise, chest comes upright last | front thigh |
| **Lean into wind** | steady | | the whole body from the ankles, see below; knees bent 10°, chin down, one shoulder forward | ankles |
| | gust | .25 s late | pushed back 3° first, then leans in; when it drops the body falls forward and catches with a step | chest |

**The wind's own angle** [C]: drag against a person's weight, 80 kg, .6 m² with loose clothes. A cloak and a shield may double the drag [G].

| Wind | 10 m/s | 15 | 20 | 25 | 30 |
| --- | --- | --- | --- | --- | --- |
| Lean from the ankles | 3° | 6° | 10° | 16° | 22° |

### B5. Carrying a heavy weapon, and wearing plate

- **Held out at the side**, a weapon of 10% of the body's weight moves the balance only 1.4° [C]. A real sword is 1 or 2%, so it would show nothing. Decide on a *played* weight for each weapon and pose that: one-handed 8%, two-handed 15% [G]. The chest then leans away from it by 1.5° and 3°, the carrying shoulder drops 2°, and that arm swings half as far.
- **Held in front**, 20% at .25 `H` ahead tips the body 5° back, and 40% tips it 10° [C]. The hips go forward and the chest back. Never the head alone.
- **Resting beats holding.** Someone who waits with a heavy weapon puts it on the ground, on a shoulder or in both hands. Do so after 3 s [G].
- **Under a great load, steps get short and quick, not slow and stamping.** Athletes who carry 85% of their maximum on a yoke, 145 to 230 kg on average, still walk 1.7 m/s, with strides of only 1.14 m, 1.6 a second, and each foot down for .42 s [M, 19 athletes: [Hindle 2021](https://pmc.ncbi.nlm.nih.gov/articles/PMC8107362/)].
- Full plate weighs 30 to 50 kg and makes walking cost 2.1 to 2.3 times the energy, largely because of the weight on the limbs and because it hinders breathing [M: [Askew 2012](https://pubmed.ncbi.nlm.nih.gov/21775328/)]. So: a deeper breath after effort, and lower feet.

### B6. For the walk: what it has to connect to

- Start: the phase begins at the *end* of the .48 s shift. Offer the walk a hip offset toward the standing leg that fades over the first step.
- Stop: end only with a foot on the ground. Pick the step at which to begin braking two steps ahead, and never fade the walk out in the middle of a swing.
- Hips and chest: they turn against each other and tilt against each other. Today they tilt together, see below.
- Armor and size: soft feet, arms held away from the body. D explains why, and it is the strongest single source in this study for big characters.

### Wrong today

1. **Everything breathes on the same two waves.** While standing, hilt, lean, twist, shift and sink all come from `sin(Clock * 1.77)` and `cos(Clock * .86)` with no delay between them (`Meadow.cpp:883-901`). The breath itself is right, 3.55 s against 3.8 s measured. What makes the hero look still is that nothing else ever happens: no weight goes onto one leg, and no part is late.
2. **The walk fades in and out instead of starting and stopping.** `Road` in `RowanMotion.cpp` runs at a constant pace between two short ramps, and `Walk` is a weight that blends poses. There is no shift before the first step and no braking step.
3. **Chest and hips tilt to the same side** in the walk: chest `3 * Walk * sin(Cycle)` (1125) and hips `2 * Walk * sin(Cycle)` (1126), and the whole base sways with the same sine (1112). The body tips from side to side as one block. This is the waddle. The shoulders should level out what the hips do. The walk study has the measured sizes.
4. **The spine has two places to bend**: `Spine`, 47% of the way from hips to chest (1138), and `Chest`. No part of it can be late.
5. **Being hit is one curve for everything** (1017): hips, chest and head all rise and fall with `Flinch`, on the same frames, whichever side the blow came from.

### Do this instead

1. **Give every track a clock of its own.** One small helper, used everywhere: evaluate the same track at `T - Late`, with the delays of B2. This costs nothing, and it is the largest gain for "still and non-dynamic".
2. **Add a standing leg** to the pose: −1 to 1, with the hip, shoulders and free knee of B3. Let the idle change it from a seed. Let scenes set it.
3. **Put a shift in front of each first step** and brake two steps ahead of each stop.
4. **Turn the sign of the chest's tilt in the walk**, at about half the hips' angle, and halve the base's sway. Leave the exact sizes to the walk study.
5. **Bend the spine in three places**: a third each at `Spine`, at `Chest` and at `Neck`, each .03 s after the last [G].
6. **Let a hit have a direction and a place**: B2 for the order, C for the frames.

**How to check.** Turn on only the outline of the hero and stop on any frame. You should be able to say which leg carries the weight. Then watch the head, the chest and the hands as three dots. If they turn around on the same frame, a delay is missing.

## C. Fighting, leaping and hauling

Frames are at 60 a second. Sizes are shares of `H`, for a body of 238 cm where a time depends on size.

### C1. What makes a blow land

A real blade does not stop. In a slash at a dummy, the swing took 1.0 to 1.2 s, the knife arrived at 10 to 12 m/s, and it touched for 21 to 30 ms, so **one or two frames** [M, 24 people: [Li 2024](https://pmc.ncbi.nlm.nih.gov/articles/PMC11405234/)]. Nobody can see that. Every game and film with weight therefore *invents* the moment of contact. It has six parts, and a hero who "floats through" a boss is missing all six:

1. **A place.** The blade meets the surface at one point that stays put.
2. **A hold.** Both bodies stop there.
3. **A slower way through**, and a faster way out.
4. **An answer** from the body that was hit, starting on the frame of contact.
5. **A mark** that stays: the cut, the spray, the light.
6. **A payment.** The attacker's own body is stopped, turned or thrown by it.

### C2. The hold, in frames

| Where | Frames | Source |
| --- | --- | --- |
| Fighting games, light / medium / heavy | about 9 / 11 / 13 | [T, a player's estimate for "most games": [Sonic Hurricane](https://sonichurricane.com/?p=1043)] |
| Street Fighter II, all strengths | about 14 | [T, same] |
| Smash Bros. Ultimate, by damage | `floor(.65 * damage + 6)`: 3% gives 7, 8% gives 11, 15% gives 15, at most 30 | [T, taken from the game by players: [SmashWiki](https://www.ssbwiki.com/Hitlag)] |
| God of War (2018) | not published. Both the hero and the target are held on the first frame of the hit | [T: [PlayStation Blog](https://blog.playstation.com/2022/10/04/game-developers-explain-what-makes-god-of-war-2018s-combat-tick/)] |

How the maker of Smash Bros. does it [T: [Sakurai's column, fan translation](https://sourcegaming.info/2015/11/11/thoughts-on-hitstop-sakurais-famitsu-column-vol-490-1/), [summary of the video](https://nintendowire.com/news/2022/12/12/this-week-in-sakurai-12-5-12-11-fine-tuning-hit-stop-and-cheating-the-system/)]: attacker and victim freeze for equally long. More damage, longer hold. The victim shakes, the attacker only slightly. It shakes sideways on the ground and up and down in the air, large at first and fading. The attacker creeps on, too slowly to notice. The victim takes 4 frames to blend from the first flinch into the hurt pose.

**Values to start from** [G, a little under the fighting games, because our blows repeat for hours]:

| Blow | Hold | Shake of the victim | Camera |
| --- | --- | --- | --- |
| Ordinary, every few seconds | 4 | .004 `H`, 6 frames | none |
| Critical, two-handed | 7 | .008 `H`, 10 frames | .003 `H`, 8 frames |
| The one that ends a fight | 10 | .012 `H`, 14 frames | .006 `H`, 14 frames |
| A film's great blow | 10 to 14, then slow through | by C5 | one kick along the blow, then fades in 20 |
| Blocked, steel on steel | 5 | both, .004 `H` | none |

**The hold belongs to the pose and never to the game.** Quest's clock keeps running. Warp the time that you hand to the pose:

```cpp
// Stops at the blow, creeps on, then catches up. Never runs backward, and is
// back on Quest's clock Back seconds after the hold.
double Held(double T, double At, double Hold, double Back, double Creep = .06)
{
    const double X = T - At, From = At + Creep * Hold;
    if (X <= 0. || X >= Hold + Back) return T;
    return X < Hold ? At + Creep * X : FMath::Lerp(From, At + Hold + Back, (X - Hold) / Back);
}
```

With a hold of .1 s and .2 s to catch up, the pose runs at 1.47 times its speed after the hold, which looks like the blade breaking free [C, run in a script]. Use the same `At` for hero, victim, cloth, spray and trail. Sound and damage stay on the real clock, at `At`.

### C3. The blow itself

| | One-handed cut | Two-handed cut | Thrust, spear |
| --- | --- | --- | --- |
| Whole, start to contact | .75 s [M: kendo wrist strike .745 ± .10, [Murase 2026](https://pubmed.ncbi.nlm.nih.gov/41741324/)] | .82 s [M: head strike .818 ± .09, same, 19 athletes] | .61 s with a lunge of 1.15 leg lengths [M, 7 skilled fencers: [Mulloy](https://pmc.ncbi.nlm.nih.gov/articles/PMC7857475/)] |
| Wind-up | .45, slows to a near stop at the end | .55 | .2, small: the point must not leave the target |
| Swing | .15 to .2 | .2 to .25 | .3, legs do it |
| Order | front foot lands, hips, chest, elbow, wrist | the same, but both hands together. The upper hand pushes, the lower one pulls back | hand starts, then hip, knee, ankle of the rear leg peak at 80, 88 and 94% of the push [M, Mulloy] |
| Fastest | just before contact | just before contact | at the point's arrival |
| After | 1.2 to 1.5 s in all | 1.6 to 2 s | pull back .3 s, faster than a cut |

Times without a source are [G]. Speeds rise outward: hip .7, shoulder 1.6, elbow 3.8, wrist 5.0, blade 12.1 m/s [M, Li, men, standing]. **From wrist to blade the speed more than doubles.** So the last of the swing is the wrist, and a blade that turns at the pace of the forearm looks like a stick.

- **Wind-up says how strong, swing says how fast.** Keep it at 2 to 3 times the swing [G]. Warcraft III keeps separate settings for the time until a blow lands and the time after it, but I found no reliable values to quote.
- **Follow-through** ends across the far knee, with the chest turned 30 to 45° past the target and the rear heel up. Hold that end for 6 to 10 frames before the way back [G]. It is the pose that people remember.
- **Recovery** starts at the feet and the blade comes last.

### C4. A run, a leap and a landing

**The air belongs to gravity.** Height decides time and nothing else does [C]:

| Rise of the hips | .13 `H` (30 cm) | .25 (60) | .42 (100) | .63 (150) | 1.26 (300) |
| --- | --- | --- | --- | --- | --- |
| Up, or down again | 15 frames | 21 | 27 | 33 | 47 |
| Speed on landing | 2.4 m/s | 3.4 | 4.4 | 5.4 | 7.7 |

Height is `V * t - 490 * t * t` in cm. Forward speed stays constant. Viewers notice a wrong *forward* speed sooner than a wrong upward one, and added speed sooner than lost speed [M: [Reitsma and Pollard 2003](https://history.siggraph.org/?p=115897)]. So never ease a leap in or out, and never push it in the air. For a longer moment, jump higher or slow *everything*, hair and dust too.

| Phase | Frames | What the body does |
| --- | --- | --- |
| **Run** | 13 to 15 a step [G] | foot down 7 frames at a sprint and 11 to 14 on the first steps [M, .12 to .24 s: [Osterwald 2021](https://pmc.ncbi.nlm.nih.gov/articles/PMC8538495/)]. Trunk 45° forward at the first step, 10° at full speed [M, same] |
| **Last step but one** | 14 | longer. The hips sink .03 `H` [G; jumpers do .015 to .02, M: [Nolan 2007](https://pubmed.ncbi.nlm.nih.gov/17365526/), amputee athletes] |
| **Last step** | 8 | short and flat, foot ahead of the hips, body leans *back* 5 to 10°. Leg almost straight. The free knee and both arms go up: this is the lift |
| **Up** | by height | free knee stays high, rear leg trails, chest opens, weapon goes back. Fill the time with the wind-up |
| **Top** | 4 to 6 near still | the largest pose. Everything that hangs floats up |
| **Down** | by height | legs come forward under the body, eyes on the place, and the swing begins |
| **Touch** | 0 | balls of the feet, knees already bent 20° and never straight |
| **Give** | 10 to 16 | hips sink .15 to .25 `H`. Soft and stiff landings from 59 cm bend the knee 117° and 77° [M: [DeVita 1992](https://read.qxmd.com/read/1548984/effect-of-landing-stiffness-on-joint-kinetics-and-energetics-in-the-lower-extremity)]. Chest folds .05 s after the hips, head nods .1 s after, weapon and hands last |
| **Stay** | 10 to 20 | the hero's own hold. Dust and cloak go on |
| **Rise** | 30 to 50 | slowly. Fast up from a deep landing takes all its weight away |

The give lasts `2 * depth / speed` [C]: from 150 cm with a depth of .25 `H`, 13 frames. A higher fall must be *deeper*, or it must roll or put a hand down.

**Through something** (a wave, a window, a curtain of fire): the body is smallest at the surface. Knees and chin in and forearms crossed 6 frames before, 3 to 4 frames of hold at `Creep = .3` as the first hand touches, pieces and spray take the hero's speed and direction, then open up over 10 frames on the far side [G]. It must cost something: take 15 to 25% of the forward speed on that frame, which is the one change of speed in the air that the picture explains.

### C5. The leaping downward cut that enters, drags and lands

For a rise of .6 `H`, contact when the hips are .25 `H` below the top, a cut of .6 `H` down the hide and a last drop of .4 `H`. Frames count from contact. Gravity and lengths [C], the shares of the swing [M] from A, holds and drag [G].

| Frame | Hero | The great body | Camera and effects |
| --- | --- | --- | --- |
| −61 to −53 | last step, take-off | does not know, or turns its head | |
| −53 to −21 | up. Hilt over and behind the head, chest arched 15°, one knee high | sees it: eyes, then head | rises with the hero, a little late |
| −21 | **the top.** Largest shape, blade behind, 4 frames nearly still | begins to raise an arm, too late | hold the framing |
| −8 | hips face the target | | |
| −5 | chest faces it, hands still behind | | |
| −4 | arms laid back furthest | | trail of the blade starts |
| **0** | **blade enters.** Elbows bent 25 to 50°, hands at the height of the brow, hips *behind* the hands, feet forward | skin dents toward the blow at the point only | flash of 2 frames, spray starts along the blade |
| 0 to 10 | hold. Hands hardly move. **The body does not stop: hips swing in under the hands by .08 `H`, knees come up** | hold and shake, fading | one kick downward |
| 10 | **both feet hit the hide**, knees 90° | the blow arrives in the mass: chest sinks, then shoulders | second, lower kick |
| 10 to 43 | the drag. The hero *hangs* on the hilt: arms nearly straight, body back 30°, boots scraping. The blade starts at about a third of the speed it came in with and gains, because the hide carries half the weight. The hands jerk 3 or 4 times, at uneven gaps | opens behind the blade, 2 to 4 frames late. The body curls around the cut and its head comes *down toward* it | travels with the hands, shakes at each jerk |
| 43 | **out.** The blade whips free, a half turn in 5 frames | loses the support, sways after the hero | trail is widest |
| 43 to 55 | falls the last .4 `H`, body turns to land | | |
| **55** | **lands**, faces away or sideways, hips sink .25 `H` in 12 frames, one hand down | | dust, low kick |
| 55 to 75 | stays down. Blade still out to the side | the great answer begins only now: knees, then the fall | quiet |

Free fall over the same stretch of hide takes 18 frames and the drag takes 33 [C]. That difference *is* the resistance. The film's hold of 10 frames is on top.

**To pin the blade**, drive the scene from the point of the cut and not from the feet: put `Cut(t)` on the creature's surface, in the bone it belongs to. The hilt is `Cut(t)` minus the blade. The body hangs from the hilt by the length of the arms. The feet are solved last, onto the surface. That is the reverse of today, where the feet are set and the hands reach. A blade that must show inside the body needs a wound that opens along the path already cut, never ahead of it.

### C6. What the body that was hit does

| Frames after contact | A body of the hero's size | A great one, five times the size |
| --- | --- | --- |
| 0 | the struck part moves *with* the blow, .01 `H`; full hurt pose is reached in 2 to 4 frames | a dent and a ripple at the place only |
| hold | shakes across the blow, fades | shakes at the place, and the rest is still |
| +2 | shoulders follow, arms trail | +4 the nearest joint |
| +4 | head stays behind, so it tips *toward* the blow first, then follows | +9 the limb |
| +6 | hips, one knee gives | +13 the chest |
| +15 | a foot steps back to catch it | +35 weight moves onto another leg |
| +25 | furthest point, eyes return to the attacker | +55 |
| +25 to +60 | back into guard, feet first | to +130 |

All [G]. The order follows from B2, and the times of the great body are 2.2 times the hero's [C]. Someone who sees the blow coming tightens .3 s before it [M, 15 tacklers: [Seminati 2017](https://pubmed.ncbi.nlm.nih.gov/27398838/)]: chin down, shoulder up, weight forward. That alone tells a brave opponent from a surprised one.

**Blocked:** both blades stop dead and hold 5 frames, the *attacker's* wrists and elbows fold, the shoulders run on by .02 `H`, the blade bounces back 15 to 25° in 4 frames, the front foot slides [G].

### C7. Lifting, hauling and towing

**What tells a viewer how heavy it is:** people judge a weight from the lifter's movement alone, without seeing the object, to within 3 to 4 kg on average [M: [Runeson 1981](https://pubmed.ncbi.nlm.nih.gov/6457088/)]. They rely most on **how long the lift takes** [M: [Hamilton 2007](https://pubmed.ncbi.nlm.nih.gov/16311765/)], and they see effort better than weight [M: [Shim 2004](https://pubmed.ncbi.nlm.nih.gov/15176613/)]. So timing comes before faces and trembling.

**A lift near the limit** (stone from the ground, angles [M, 20 athletes: [Hindle 2021](https://pmc.ncbi.nlm.nih.gov/articles/PMC8418215/)], the rest [G]):

| Phase | Time | Body |
| --- | --- | --- |
| Set | .6 s | feet beside it, hands find the grip twice |
| **Take the slack** | .3 | arms go straight, shoulders are drawn down, heels press, a breath is held. *The object does not move.* The most important phase and the one most often left out |
| First pull | 1.04 s [M] | hip 73° and knee 46° bent. Hips and knees open together, arms stay straight |
| On the thighs | 1.2 | hip 24°, knee 45°, sits back, the object rests, the arms change grip |
| Second pull | 1.5, the longest [M, order only] | from hip 40°, knee 70°. Slow, then quick in the last fifth |
| Up | | hip 6°, knee 8°. Body stays 5 to 10° *back*, one foot corrects |

Something light: .7 s, no slack, no second grip. For ordinary weight in between, change the time and the slack before the pose.

**Leaning into a pull** [C]. `F` is the pull as a share of the body's own weight. The angle is from the feet to the middle of the body, and the line of pull is at the given height:

| Pull | at the hip, .45 `H` | at the shoulder, .6 `H` |
| --- | --- | --- |
| .1, a loaded cart that rolls | 5° | 6° |
| .3, a sledge on snow | 14° | 18° |
| .5, a boat up a beach | 22° | 29° |
| 1.0, all one has | 39° | 47° |
| 1.5, tug-of-war | 51° | 59° |

Trained pullers reach 1.5 times their weight in motion and 2.0 standing [M, 20 men: [review, Cayero 2022](https://pmc.ncbi.nlm.nih.gov/articles/PMC8751099/)]. **If the angle and the pull don't match, the rope looks like string.** When pulling backward the body leans back by the same angles, feet ahead.

- **One heave,** hand over hand, 1.6 s: hands reach and close 0 to .35, slack .35 to .5, hips go back .5 to 1.0, ribs .07 later, arms .12 later and only at the end. Rest 1.0 to 1.6, in which it slips back by a fifth. Make every third heave a failed one [G].
- **Towing while walking:** lean by the table. Steps get slower and shorter, each foot stays down longer, .16 against .12 s at a sprint, and the trunk leans 23° against 11° at the heaviest load measured [M, Osterwald]. The rear leg is straight as the front foot lands, and the arms don't swing. The load moves in jerks: fastest .15 s after each push [G].
- **The rope speaks first.** It goes straight 2 or 3 frames before the body feels it, trembles while loaded, and sags at once when the load is gone. When it breaks, the body falls away from the load within 4 frames and needs two steps [G].

### C8. Dragged and bound

**Dragged:** order from the place that is held (B2, "pulled"), .03 to .05 s for each joint on the way. The body becomes a line that points to the pull.

| What holds | Shape |
| --- | --- |
| Wrists, on the feet | arms straight, body back by the table, heels dig in and slip 4 to 6 times a second. Lower hips are a stronger refusal |
| Wrists, on the ground | arms straight past the ears, head *between* the arms and lifted by effort, chest scrapes, legs trail and roll from side to side at each bump |
| One ankle | that hip first, body turns to the back or the belly, both arms trail and clutch at things. One hand catches, 6 to 10 frames of stop, slips |
| The waist, through air or water | a fold: hands and feet trail together, head last |

The speed rises in steps and not smoothly. Pulls come like heaves. At each start the head goes back, and at each stop the body runs on and folds [G].

**Bound:** arms can't help, so everything else must. Knees and hips take over the balance: crouch 10° more, feet wider. The struggle starts in the *chest and shoulders*, and the ropes stop it, 3 frames hold with a tremor. Work in bursts: three efforts of .6, .5 and .8 s, each larger than the last, 1 to 1.5 s of breathing between them with the head low, and the last begins with a *smaller* body, drawn in and still for .4 s. When the bond breaks, the arms fly .12 s after the chest and overshoot, the head goes back, and one step catches the fall. Rub the wrists or roll the shoulders afterwards [all G. No useful measurements were found for people who are dragged or bound].

### C9. Thrown, falling, bracing

**Thrown:** the place that was struck leaves first, and head, arms and legs stay behind for 4 to 8 frames, so the body folds *around* the blow. In the air it follows a parabola and nothing can be changed. Thrown at 5 m/s and 30° upward, a body flies 50 frames and 1.5 `H` far, then slides for 44 frames and .7 `H` on stone [C, friction .6]. At 7 m/s it is 59 frames and 2.5 `H`, then 62 frames and 1.3 `H`. It lands in an order: hip or shoulder, back, head last and held up, then one bounce of .03 `H`, and the arms slap down 3 frames later [G]. Getting up: 6 to 20 frames of nothing, then breath, head, one elbow, one knee [G].

**Toppling** starts slowly and ends fast: from 10° to 60° takes 1.0 s for a stiff body of this size [C]. The arms go out first and a foot tries to catch it. A fall that begins at full speed looks like a push.

**A long fall:** the body lies on the air, chest first, arms and legs drawn *up* and back, cloth and hair above. It turns slowly and never at an even pace. **Being stopped in a fall** starts at whatever holds (wings, hand, rope): that point is still, the chest comes to it in 6 to 10 frames, and the hips, legs and head go on downward and swing under it, one overshoot of 15 to 20° and one of 5° [G].

**Braced against something that pushes:** feet .3 to .4 `H` apart along the push, front knee bent 40 to 60°, rear leg nearly straight, the shoulder or the back against it, head down behind the shoulder. The lean follows the table in C7. The force arrives in steps, and each step costs the feet .01 to .03 `H`. Something gives way in the order elbows, waist, knees, feet [G].

**A load held overhead:** the hands stand over the feet, whatever else happens. The body sinks in jerks: knees 20°, stop, 45°, stop, then one knee goes down, and only then do the elbows fold. The way back up is legs, back, and elbows last [G].

**Standing in something that accelerates** (a ship, a cart, a giant that stands up): sideways, lean *into* it by `atan(a / g)`, which is 6° at .1 g, 17° at .3 g and 27° at .5 g [C]. The feet move with the floor at once, the hips .1 s later, the head .2 s later and too far [G]. Upward, the weight grows: at .5 g the knees sink .04 `H`, arms and chin get heavy [G]. When the push ends, everything floats up a little and the lean falls the other way for one step.

### C10. Which film needs what

| Film | Lines that matter most |
| --- | --- |
| The Origin | threads catch, the hero is dragged, pulls back (C7, C8); the leap *through* the wheel (C4) ends in a **thrust** and not in a cut (C3); a hold of 9 frames (C2) |
| Ascension II, III | the lift with its slack (C7), shoulder and back under a load (C9) |
| Ascension IV, V, IX | bracing, the fall and its stop, the load overhead (C9) |
| Ascension VI, VIII, X | pull and heave (C7). In X a lean of 45° means a pull of .9 of the body's weight |
| Ascension I | leap and landing (C4) |
| Storm's End | haul, heave, the rope (C7); sway of a floor (C9) |
| The departure | the slack before a lever moves (C7), standing in something that accelerates (C9), the turn that starts with the eyes (B2) |
| Any cut into a great body | C5 and C6 |

### C11. Trail, shake and light

- The trail follows the *edge*, from the last 4 to 6 frames of the real blade path including the hold, so it bunches up at contact. It is there only while the blade is fast, over a third of its top speed [G]. In the drag it lies on the hide, as the wound.
- Shake along the blow and not in circles. Largest on the first frame, halved every 4 frames [G]. God of War (2018) turned the camera's shake well down [T, PlayStation Blog]. Shake the victim and leave the picture readable.
- Smears belong to other styles: in Overwatch's first-person view a sword stretches "like rubber" [T: [Inven Global on Matt Boehm's talk](https://www.invenglobal.com/articles/1187/how-overwatchs-first-person-animation-breathed-life-into-heroes)], and in Arcane one character has smear frames [T: [RedShark](https://www.redsharknews.com/why-netflixs-arcane-looks-so-good-how-fortiche-ramped-up-the-animation-pipeline)]. For a blade, 1.15 times its length for the 2 frames before contact is enough [G]. Leave the armor alone.

### Wrong today

1. **Nothing stops at contact, on purpose.** `Contact = .38` in `RowanMotion.cpp`, and its opening comment says that speed is carried through contact. That gives a graceful swing at air. A *blocked* blow is the only one that bounces.
2. **The whole great blow shares one window.** In the last boss's film (`feat/cinematic-last-boss`, `LastBoss.cpp`, `Move`), one `Drive` moves sway, lean, twist, bank and shrug together, from .46 s before the blow to .04 s after it. Hips, chest and arms therefore arrive on the same frame, and nothing is thrown by anything. It arrives 2 frames after contact and then rests for .34 s, while the hilt runs on without a stop. So the body holds and the blade doesn't, which is the wrong way round. A shake of the camera can't repair that.
3. **The feet are the root of every pose.** `Hero.Feet` is set and the hands reach. During a cut that hangs from a hilt, the hands must be the root. This is why a hero passes *through* a great body: no point of the blade or the boots is tied to its surface.
4. **`Cinema::Ease` starts and ends at rest.** For a leap or a fall this is wrong at both ends: a body in the air has its full speed on the first frame and on the last. `Leap` in `DeepFound.cpp` (`feat/cinematic-regions`) does it better: constant forward speed, separate tracks for crouch, lean and twist. But its height is a sine and not a parabola.
5. **A victim's answer is one curve** in the game (`Meadow.cpp:1017`): five frames in, sixteen out, always the same direction.
6. **What is already good, and worth copying:** `LeviathanLanded.cpp` lets hips, ribs and arms start at 0, .07 and .12 s when the hero wins, and in the reverse order when the sea wins.

The leaping cut itself is on no pushed branch, so I judged it from its description.

### Do this instead

1. Add `Held` and use one `At` for everything in the picture. 4 frames for ordinary blows, 10 for a film.
2. Split each `Drive` into hips, chest, arm and wrist at .65, .76, .83 and 1 of the time to contact.
3. Give `Cinema::Actor` a **pin**: a point in a bone of another body to which the blade's edge or both hands are tied, with a weight from 0 to 1. While it is 1, solve hilt, then body, then feet.
4. Add `Fly(From, Speed, T)`, a parabola with constant forward speed, for everything in the air, and take the landing's depth and time from its last speed.
5. For every pull, write the force down as a share of the body's weight, and take the lean from the table.
6. Give the victim a place, a direction and a size, and let C6 do the rest.

**How to check.** Stop on the frame of contact: the edge touches a surface, and the hips are behind the hands. Then go through the next ten frames: the point does not slide. Then play the scene without effects, camera shake and sound. If the blow still lands, it is right.

## D. Heavy, stylized heroes

### D1. What the makers of such characters say

- **Big does not mean stamping.** The animation supervisor of the film Warcraft (2016), whose orcs are written of as up to 3.7 m tall: "you might think they need to stomp around to look bigger and heavier but it is the exact opposite. Soft foot falls were key to making them feel really big" [T: [Hal Hickel, fxguide](https://www.fxguide.com/?p=186429)].
- **Bulk changes the poses themselves.** The same article says that thick bodies leave "limited general movement" and that the arms must be "further out from their bodies at all times". The actors' captured hands ended up in the wrong place, and two actors had to be moved further from each other to make room. The big fight threw the capture away because it lacked ferocity and strength [T: [Hal Hickel, Art of VFX](https://www.artofvfx.com/?p=15192)].
- **Arcane** used no motion capture, so that motion could be exaggerated. The characters run at 24 frames a second, and only magic and explosions at 12. The one who boxes was kept closer to real boxing, and the wild one gets the distortions [T: [RedShark](https://www.redsharknews.com/why-netflixs-arcane-looks-so-good-how-fortiche-ramped-up-the-animation-pipeline), a journalist's account]. So the style is in the *drawing*, and a film where the hero ticks at 12 frames is not what Arcane does.
- **Blizzard, small figures seen from above:** "clear silhouettes, exaggerated poses, and broad movements", so that one glance tells who it is and what they do [T: [Carin Huurnink, Warcraft Rumble](https://news.blizzard.com/en-us/article/23923489/developer-interview-sit-down-with-senior-animator-carin-huurnink)]. That is our camera in the field, and not in a film.
- **Weight is in what happens after the blow.** For Overwatch, the light staff bounces off the ground, where the great hammer stays [T: [the animation team](https://news.blizzard.com/en-us/article/24239492/weekly-recall-animation-station)].

I found no talk or interview in which the makers of Warcraft III explain how its heroes move. What this part says about that game is my reading and not theirs.

### D2. What viewers forgive, and what they don't

- The *movement* tells them how hard someone works, and the *size* of the object tells them what it weighs. When the two disagree, small errors pass and large ones look unnatural [M: [Yamac, O'Sullivan, Neff 2024](https://www.cs.ucdavis.edu/~neff/papers/PerceptionOfPhysicalityErrors_TAP_2024.pdf)]. A huge sword that moves like a stick is exactly that error.
- The more human a figure looks, the sooner viewers notice some errors in its jumps [M: [Reitsma 2008](https://diglib.eg.org/handle/10.2312/CGF.v27i2pp201-210)]. A painted hero with a face is on the human side.
- So: **exaggerate poses and times. Never exaggerate gravity, contact or balance.**

### D3. How far to go

The first column of numbers is a real person. All factors are [G], chosen with D1 in mind.

| What | Person | Field camera | Film, body | Film, face or hands close |
| --- | --- | --- | --- | --- |
| Size of a pose (lean, twist, reach) | 1 | 1.5 | 1.25 | 1 |
| Wind-up, time | 1 | 1.3 | 1.5 | 1.2 |
| Swing, time | 1 | .8 | .8 | .9 |
| Hold at contact | 1 to 2 frames [M] | 4 to 7 | 10 to 14 | 6 |
| Follow-through held | 0 | 6 | 10 | 10 |
| Sideways sway of the walk | 1 | .8 | .8 | .8 |
| Up and down of the walk | 1 | .8 | .9 | .9 |
| Sound and shake of a footfall | 1 | soft | soft, deep | soft, deep |
| Overshoot after a stop | small | 1.5 | 1.25 | 1 |
| Air time | by height | by height | by height | by height |

**Slow, fast, slow.** Weight is in the difference and not in slowness: a long wind-up, a swing in very few frames, a long end. A heavy hero whose every phase is slow is only underwater. A light one whose every phase is fast is a toy.

### D4. A body in big armor

| Part | Do | Value |
| --- | --- | --- |
| Arms at rest | hang *beside* the armor and never through it | upper arm 12 to 18° out, elbow bent 20 to 25°, palms to the thigh |
| Feet | wider than hips | .13 to .16 `H` apart, toes 10 to 15° out |
| Footfall | place the foot, then load it | heel down 2 frames before the hips begin to sink. No bounce of the whole body |
| Hips and chest | armor moves as one shell | chest turns at most 35° against the hips, then the feet must step |
| Shoulder plates | ride on the shoulder (part A) | a third of the arm's swing, no roll |
| Head | turns early and more, because the shoulders are wide | up to 60° before the chest joins |
| Belt, plates, cloak | late | plates .03 to .05 s, belt .08, cloak .2 and more |
| Changing direction | the mass runs on | hips .02 `H` past the point, .12 s |
| Hands | larger, and therefore posed with more care than on a real person | tables in part A, bends 10% larger |

All [G] except the shoulder plate and the direction of the first three rows, which follow D1.

### D5. Neither a real person nor a toy

| | Too real | **Ours** | Toy |
| --- | --- | --- | --- |
| Poses | small, all alike | clear in outline, one line through the body from the rear foot to the hand | bent everywhere |
| Parts | all tiny delays, noisy | hips, chest, head, hands: four clear delays | all on one frame |
| Contact | a blade passes in one frame | it bites, holds, drags | it passes through |
| Weight | true and unseen | seen before the move, in the shift | none, or stamping |
| At rest | trembling, busy | one leg, breath, a slow look | still, or a bobbing sine |
| Face and hands | | true to life | fist and stare |

### Wrong today

1. **Nothing knows how far away the camera is.** Films and the choice of heroes share one idle (`Meadow.cpp:883-901`), and no pose anywhere grows for the far camera of the field or shrinks for a close one.
2. **Weight is played by dropping the body, on every step and hit.** In the walk the bounce, the sway and both tilts add up on one sine (1045, 1112, 1125, 1126). For a big body, D1 asks for the opposite.
3. **Delays are missing where style needs them most**: only the hair runs on a later clock during a blow (1373). Armor, belt and hands are on the frame of the arm.
4. **Empty hands are fists** (part A). At film distance this breaks the character sooner than any proportion.

### Do this instead

1. One number `Boldness`, 1 to 1.5, by camera distance: 1.5 in the field, 1.25 in a film, 1 close by. Multiply offsets from the rest pose by it, and never contacts, feet or air time.
2. Reshape time and not only size: wind-up times 1.5, swing times .8, then the end pose held.
3. Quiet the walk: less sway, less bounce, softer feet, arms out by the armor's width.
4. Four delays for everyone: hips, chest, head, hands. Then armor and cloth behind them.
5. Before a scene is called done, look at five stills: before, wind-up, contact, end, rest. Each must be readable as a black shape, and in each one can say where the weight is.

## Limits of this study

The study was written without Unreal, so nothing here was seen in the running game. The elbow rule and `Held` were run in small scripts. Most measurements come from people of ordinary size without armor, often athletes, and often from few of them. A number marked [G] has no evidence behind it beyond reasoning, however exact it looks. For being dragged, being bound, kneeling in armor, and leaning into wind I found no measurements that could be used.
