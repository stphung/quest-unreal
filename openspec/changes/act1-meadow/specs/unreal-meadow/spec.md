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
- **THEN** the character carries the empty bucket onto the pier and sets it down before taking the rod
- **AND** after the final catch the character leaves the rod on its rest, lifts the bucket by the handle and carries it back past the lantern

#### Scenario: A catch while the hero is setting up

- **WHEN** one or more catches occur while the hero is still arriving or finishing another reel
- **THEN** Quest awards the original fish on the original ticks and the hero lands each one in order when the rod is available
- **AND** each fish follows its hook from the water and drops into the bucket, including both fish in a pair
- **AND** reading Character or Journey shows live information and preserves the catch and departure animations

#### Scenario: Two nearby fishing spots

- **WHEN** a kill reveals another spot during the previous return
- **THEN** the hero finishes returning, faces the intervening opponent and carries an empty bucket onto the next pier before landing any new fish

#### Scenario: Combat readouts during movement

- **WHEN** a visible enemy is defeated and a second enemy arrives, even with the same name
- **THEN** the first health bar empties before the next bar appears with its owner
- **AND** combat estimates and next-hit clocks follow the terminal display
- **AND** an attack or catch in progress cannot reopen a menu the player has closed

#### Scenario: Dungeon

- **WHEN** the player enters, changes rooms or exits
- **THEN** the character walks through stationary scenery and a brief fade conceals each change of set. The map shows only rooms revealed by Quest. Boss victory opens the exit and retreat leaves the surviving creature behind.

#### Scenario: Return along cleared rooms

- **WHEN** the explorer retraces a path through multiple cleared rooms
- **THEN** the hero leads the camera along a continuous gallery until the next unexplored destination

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
- **THEN** the bridge restores the selected hero and account and uses the original offline progression

#### Scenario: Bring a terminal account into Unreal

- **WHEN** the player confirms a compatible Act I folder or single character export
- **THEN** Unreal creates an independent account with the selected hero data and available shared progress. Opening it uses Quest’s load path. The source files stay unchanged.

#### Scenario: Resume an account after the last hero was deleted

- **WHEN** the terminal account contains compatible shared progress and no characters
- **THEN** the player can review and import the account, create a hero, and keep that progress on relaunch without changing the source account
