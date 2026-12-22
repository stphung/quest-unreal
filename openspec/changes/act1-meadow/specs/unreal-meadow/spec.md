## ADDED Requirements

### Requirement: Sunny Fields review
The Unreal project SHALL show an automatically progressing Sunny Fields fight with visible health, XP, and progress to the Field Guardian.

#### Scenario: Fresh preview
- **WHEN** the preview starts
- **THEN** a level 1 hero fights in Meadow without input and the HUD reflects the Rust tick results

#### Scenario: Boss cleared
- **WHEN** the Field Guardian falls
- **THEN** the preview stops at the next subzone boundary and offers a fresh run
