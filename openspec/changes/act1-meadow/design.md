# Act 1 in Unreal

A side camera looks across a three-dimensional combat lane. After the Sunny Fields review the player requested the rest of Act 1, including discoveries, dungeons and transitions. Normal play saves under Unreal/Saved/QuestProfiles. An optional import only reads the chosen terminal files and creates a separate copy. Time Vault, cloud services, Act 2 and packaging are outside this playtest.

## Simulation handoff

The uncooked Mac build opens an in-memory Rust session and consumes snapshots. It calls the existing game tick with the standard random source, at Quest's own tick interval. The bridge observes drops and the actual seven equipment slots. The Unreal side uses this information to assemble the character. It never writes the loadout, chooses spawns, grants rewards or computes damage. An opt-in art review can replay captured frames without opening a live session.

## Art direction

Use the original Warcraft III gameplay art as the single stylistic reference. Aim for a strong contour, a dominant character color, exaggerated shoulders, boots and weapons, and painted light and dark masses that still read at small scale. Increase geometric resolution where light crosses a curve. Keep bevels and edges crisp. Keep Quest's side view, characters and UI.

Take color cues from Quest. The Meadow is blue sky, sun, green rolling grassland and wildflowers. The tall grass and teeth in the zone descriptions inform the monsters and the edges of the road. The hero's red cloth sets off the cool hills. Blue steel, brass and rarity-colored details show equipment progression. Matte carapaces and horn should stay distinct from metal through an impact flash.

## Continuity

Keep the floor, silhouette of the skyline and camera still while the character walks off the current stage. A short fade conceals the swap of geometry, lights and shadows. Fade the local information panel with its location. Keep health, controls and simulation time live. Select slight variations in bearing and stride timing from a local stream independent of game randomness.

At the shore the character slings the weapon, carries the bucket, bends to lower it by its handle and takes the rod after letting go. Attach the handle to the solved glove while moving and leave the bucket on the planks during a cast. Each real catch follows a leader from the flexing tip. A double catch uses two hooks. Release each fish above the opening and settle the last visible fin in the water. Rack the rod before lifting the full bucket, turning with both hands and walking back toward the lantern.

A spot can empty while the hero is still arriving. Queue the recorded catches for the first available cast. Use the active fishing speed bonus from the game to pace the gesture. Keep each award, save and input on the original tick. Character and Journey read the live state, even during a delayed reel. Discard presentation state on a change of character. There is no new persistent item or currency.

On dungeon victory the doors open behind the defeated boss. A retreat leaves the living enemy in the chamber and turns the hero away. Follow the hero along a continuous gallery for consecutive cleared cells. End the walk at the next unexplored room. Use the revealed map state and active speed bonus supplied by Quest. Keep the outgoing creature in its own rig while its reaction finishes, including encounters with another member of the same species.

## Animation

The Blender skin has a wrist for each hand and weights that distinguish legs in depth. The controller samples authored poses, derives head, ribcage and hip motion and solves the two arm chains toward the grip and support targets. The same joint transforms place the armor. Use the road's distance to drive steps, opposing arm swing, toe clearance and planted soles. Alternate full-body cuts with matched contact timing. The wrist sets the blade path and a short glint keeps contact readable during overlapping strikes. The weapon, pole and float are visual attachments. Pose timings are measured in animation seconds and cannot delay or trigger a game event.

## Presentation boundary

The Rust adapter compiles the existing input handlers and panels. Some integration code is extracted at build time from the terminal loop, with explicit failure on missing anchors. Validate against the original terminal modules when those boundaries change. The bridge owns persistence, realtime challenge updates, offline progression and account state. Review sessions do not open a save manager.

## Expanded milestone · The Ascent

Use docs/dossiers/act1-ascent.md and the Act 1 capability contracts in openspec/specs to audit the player's entire route. The Rust game is authoritative for availability, prices, events, timing, retention, controls and saves. No simulation changes. Compare each menu with the original, including the character and account screens. The combat lane must explain stalls, rewards and the next available action. Keep separate evidence for menu fixtures, play from a fresh character, and later checkpoint tests. A simulator which grants unlocks is insufficient evidence for the actual route.

All encounter sources including dungeon tiers and named bosses must select articulated skeletal meshes. Share rigs by anatomy. Animate at the original combat events without changing the simulation clock, attack range or damage. Test profiles and art fixtures are disposable. Keep the live Unreal profile isolated, with no writes to terminal saves and no network or Act 2 operations.
