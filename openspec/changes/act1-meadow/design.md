Use a fixed side view of a 3D meadow with a hand-crafted miniature look. Stage the fight in the middle distance, keep the bottom and top edges available for HUD elements and use depth to separate the combat plane. Drive the presentation from an in-memory Rust session. Only expose the opening encounter sequence. No save migration, Act 2, packaging or content rollout in this milestone.

## Simulation handoff

The game tick now also accepts a separate overworld spawn RNG, so the preview can replay both the stat variation and the order of enemies. Existing callers continue to use the thread RNG for spawns. The preview supplies the two seeded streams, overrides just the first cosmetic name and stops when the Rust subzone changes. The frame includes damage, reward and equipment data. The HUD is a read-only view of that frame.
