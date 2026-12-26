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
