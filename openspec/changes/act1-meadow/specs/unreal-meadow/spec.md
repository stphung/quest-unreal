## ADDED Requirements

### Requirement: Act 1 progression

Unreal SHALL show the original automatically progressing Quest run with visible health, XP and progress toward the subzone boss.

#### Scenario: Fresh playtest

- **WHEN** a fresh game begins
- **THEN** a level 1 hero fights in the Meadow and the HUD reflects the Rust tick

#### Scenario: Boss cleared

- **WHEN** a boss falls and Quest advances the subzone
- **THEN** the hero continues through a visible transition to the new location

### Requirement: Visual and movement review

The foreground and landscape SHALL use original Quest art, with classic Warcraft III gameplay as the style reference. The view SHALL use directional shadows, indirect light, legible silhouettes and visible equipment changes.

#### Scenario: Equipment changes

- **WHEN** Rust equips, replaces or clears an item
- **THEN** the matching part updates while the remaining slots stay visible

#### Scenario: Movement

- **WHEN** the player walks or fights
- **THEN** the gloves, armor, weapon and foot placements follow the same rig and each strike visibly returns to guard

### Requirement: Continuous journeys

The renderer SHALL connect locations and encounters with animation that runs alongside the simulation.

#### Scenario: Fishing

- **WHEN** the player discovers a fishing spot or finishes fishing
- **THEN** a shoreline and pier connect to the trail and the character switches between weapon and fishing rod

#### Scenario: Dungeon

- **WHEN** the player enters, changes rooms or exits
- **THEN** the gate or arch animates and the map shows only rooms revealed by Quest

#### Scenario: Monsters

- **WHEN** a monster falls or remains behind on retreat
- **THEN** the outgoing model completes the appropriate reaction and the next enemy enters separately even for two consecutive encounters of one species

### Requirement: Preserve the simulation

The project SHALL use the original tick, balance, random spawns, items, unlocks and input handlers. It SHALL isolate playtest saves from the player's terminal account.

#### Scenario: Review replay

- **WHEN** a recording is viewed
- **THEN** the renderer samples the recorded states without running the game or writing a profile

#### Scenario: Relaunch

- **WHEN** a normal play session resumes
- **THEN** the bridge restores the separate Rowan profile and uses the original offline progression
