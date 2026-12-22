# Act 1 in Unreal

A side camera looks across a three-dimensional combat lane. After the Sunny Fields review the player requested the rest of Act 1, including discoveries, dungeons and transitions. Only the launcher opts into saving, under Unreal/Saved/QuestProfiles. The terminal profile, cloud services, Act 2 and packaging are outside this playtest.

## Simulation handoff

The uncooked Mac build opens an in-memory Rust session and consumes snapshots. It calls the existing game tick with the standard random source, at Quest's own tick interval. The bridge observes drops and the actual seven equipment slots. The Unreal side uses this information to assemble the character. It never writes the loadout, chooses spawns, grants rewards or computes damage. An opt-in art review can replay captured frames without opening a live session.

## Art direction

Use the original Warcraft III gameplay art as the single stylistic reference. Aim for a strong contour, a dominant character color, exaggerated shoulders, boots and weapons, and painted light and dark masses that still read at small scale. Increase geometric resolution where light crosses a curve. Keep bevels and edges crisp. Keep Quest's side view, characters and UI.

Take color cues from Quest. The Meadow is blue sky, sun, green rolling grassland and wildflowers. The tall grass and teeth in the zone descriptions inform the monsters and the edges of the road. The hero's red cloth sets off the cool hills. Blue steel, brass and rarity-colored details show equipment progression. Matte carapaces and horn should stay distinct from metal through an impact flash.

## Continuity

Unreal retains the outgoing landscape while bringing in the destination. Both move against a shared boundary with depth-dependent parallax. A locally seeded stream varies the crossing props and pace. A room change raises a portcullis. Quest's revealed room data drives the dungeon map. An enemy has a separate outgoing slot so a defeated actor can finish its reaction while a new actor enters. Quest's defeat events distinguish back-to-back rolls of one species from the same ongoing encounter. Retreat leaves a survivor behind.

## Animation

The Blender skin has a wrist for each hand and weights that distinguish legs in depth. The controller samples authored poses, derives head, ribcage and hip motion and solves the two arm chains toward the grip and support targets. The same joint transforms place the armor. Use the road's distance to drive steps, opposing arm swing, toe clearance and planted soles. Weapon, pole and float are visual attachments. Pose timings are measured in animation seconds and cannot delay or trigger a game event.

## Presentation boundary

The Rust adapter compiles the existing input handlers and panels. Some integration code is extracted at build time from the terminal loop, with explicit failure on missing anchors. Validate against the original terminal modules when those boundaries change. The bridge owns persistence, realtime challenge updates, offline progression and account state. Review sessions do not open a save manager.

## Expanded milestone · The Ascent

Use docs/dossiers/act1-ascent.md and the Act 1 capability contracts in openspec/specs to audit the player's entire route. The Rust game is authoritative for availability, prices, events, timing, retention, controls and saves. No simulation changes. Compare each menu with the original, including the character and account screens. The combat lane must explain stalls, rewards and the next available action. Keep separate evidence for menu fixtures, play from a fresh character, and later checkpoint tests. A simulator which grants unlocks is insufficient evidence for the actual route.

All encounter sources including dungeon tiers and named bosses must select articulated skeletal meshes. Share rigs by anatomy. Animate at the original combat events without changing the simulation clock, attack range or damage. Test profiles and art fixtures are disposable. Keep the live Unreal profile isolated, with no writes to terminal saves and no network or Act 2 operations.
