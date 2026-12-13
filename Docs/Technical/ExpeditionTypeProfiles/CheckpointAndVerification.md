# 26C and 26D · Checkpoints, replay and acceptance

## Persist the launch snapshot

- Put `TypeSnapshot` on `FGirlSaviorExpeditionLaunch` and on the common `FGirlSaviorExpeditionCheckpoint`. The latter gets a bounded version 8 tail. Preserve readers for versions 1–7 and the existing campaign envelope form that contains a versioned checkpoint payload. A legacy active run has the empty snapshot and continues using its original defaults. Checkpoint advancement validates that the copied snapshot stays equal for the run, including retry paths.
- At a new departure copy ID, type, revision and complete effective type tuning. Fixed routes keep their existing map, stage wave references and progress in the route and combat records. Generated and authored fallback records retain their existing room, variant, wave numerics, tier, connections, puzzle and source fields. Changes to stage assets and geometry remain subject to existing content compatibility checks. A type profile edit gains no control over either existing sort order or previously admitted content.
- At Continue from Camp or Main Menu validate the campaign and record as today. Match the saved type to the trusted mission, then copy the stored snapshot before destination admission. Teach `ReadCheckpointLayout` and `MatchesRecordedBudget` to use that snapshot. Re-resolve the layout's admission against its recorded tuning and current compatible catalog/package sources, without re-drawing rooms. Use original behavior for earlier records. Keep active-source, party, objective, reward, join and fallback checks in place.
- Version the Development layout JSON to carry the snapshot, keeping schema 1 and 2 readable. Match budget, path and candidate settings against the stored tuning. A Development replay adopts the recorded settings for its new replay run. Validate the checkpoint byte codec and JSON against corruption and invalid bounds.

## Acceptance matrix

| Starting state | Action and evidence | Expected result |
| --- | --- | --- |
| Five saved profiles, level 1 and boundary campaigns | Run the profile/selection tests against default and capped input values, including equivalent exact progression scores, quarter difficulty group ties and tier boundaries | Baseline lengths, tiers, weights and wave profiles match. A malformed profile or absent hard reference is caught before departure. |
| Baseline and edited Liora profiles with identical inputs | Keep seed, mission and catalog revision fixed. Compare recorded rooms, links, wave numerics and authored fallback. | Baseline reproduces the pre-change record. The edit changes the targeted policy on a fresh departure. Replaying a prior record preserves former tuning and admitted layout. |
| Rescue and Reconnaissance authored runs | Start at the Table, verify actual profile and phase, return or checkpoint, edit the type's wave gap and depart again. | Only new departures use the edit, and teaching, objective and map bindings keep their saved setup. |
| Both Gathering cards, both Weapon Search cards and Hunt | Compare admission, map, objective and placed threats against saved map controls, including resource replay. | The original type and map are used and placed-only routes remain placed-only. |
| Fixed, generated and fallback checkpoints written before and after the edit | Cold Continue from Main Menu and Table. Compare run, record, room, gate, wave and reservation identifiers and time settings, then advance a checkpoint and extract. | Earlier schemas remain readable. The active run uses its recorded settings and an available compatible destination, preserves progress and settles once. |
| Cooked Win64 Development | Inspect staged references and exercise Table and at least one real Continue. | Five saved references load in the packaged game. Normal policy stays authored and Liora generation still follows its current Development switch. |

Build `GirlSaviorEditor Win64 Development` against UE 5.9 Preview. Run `GirlSavior.ExpeditionRoomSelection`, `GirlSavior.ExpeditionTypeProfiles`, `GirlSavior.ExpeditionCheckpoints`, `GirlSavior.Save.Campaign.Checkpoints`, `GirlSavior.Combat.Waves` and the full `GirlSavior.` filter. Keep evidence under `GirlSavior/Saved/ExpeditionTypeProfiles/26/`. Pass means a nonempty report with zero failing or unfinished tests. [Commands and interpretation](../../../Archive/OldDocs/Expeditions/ShapeCatalog/ExpeditionRoomSelection/Acceptance.md#execution-and-evidence) · [Cold restart fixtures](../ExpeditionCheckpoints/Acceptance.md#packaged-cold-restart)

## Required skills

- `ue-serialization-savegames` for the checkpoint version, validation and retries.
- `girlsavior-expedition-content-validation` for generated and cooked admission.
- `ue-run-tests`, `ue-pie-python`, `ue5-performance-packaging` and `verification-before-completion` for evidence.
