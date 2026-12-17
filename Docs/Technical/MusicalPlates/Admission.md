# Definition and admission

[Step 52](ImplementationPlan.md) · [Selection rules](../../GameDesign/Mechanics/Expeditions/Puzzles/ExpeditionPuzzles.md#как-сборка-выбирает-головоломку) · [Table catalogs](../Architecture/EntryPoints.md#table-catalogs)

## Definition

Extend UGirlSaviorMusicalPlatesDefinition::IsValidDefinition in Source/GirlSavior/Expeditions/Puzzles. Accept these three shapes. Keep content editable, reject unknown signs, adjacent repeats including the phrase boundary, invalid timing and partial note arrays. Keep the existing enum order for floor contacts and notes.

| Tier | Authored sequence | First phrase | Pause after step three |
| --- | --- | --- | --- |
| I | Circle, Star | 2 | none |
| II | Triangle, Square, Circle | 3 | end of show |
| III | Square, Star, Triangle, Square, Star, Circle | 3 | 0.50 s |

A note lasts 0.65 s. The ordinary gap is 0.25 s. Sample the grounded bypass before advancing playback so a held step cannot submit. Use the existing attempt and post-physics tick. Test II with a miss at slot two, a held contact across the two-second recovery, a fresh first entry, a second miss, then replay and pin at the instrument. Preserve III's repeated fourth sign and changed ending.

## Catalogs

In Unreal Editor Python add a focused authoring and readback path under GirlSavior/Tests. Duplicate the first definition in /Game/Data/DataAssets/Expeditions/Puzzles as DA_Puzzle_MusicalPlates_II. Set the three values above and keep the four notes, sigh, knock and chord. Verify timing and all sound references after reopening. Do not rerun historical map generation.

Use LaunchPolicy.Generation on the seven mission assets returned by AuthorRuntimeExpeditionReturns.load_generated_missions(). Copy Runtime.Compact.MusicalPlatesI into Runtime.Compact.ChoirI, Runtime.Compact.MusicalPlatesII and Runtime.Compact.ChoirIII. Assign tier and matching definition for each. Use these three IDs for fresh departures. Preserve family, source, reward, rotations and role. Check the original row prefix digest, uniqueness, complete validation and idempotence. Keep the historical large rooms and the previous compact I/III assignments for Continue. No map or Blueprint resave is expected.

The [first render](Execution.md#first-rendered-pass) required a dedicated II arrangement. Use the central bypass and 235 cm spoke spacing in [AuthorMusicalPlates52.py](../../../GirlSavior/Tests/AuthorMusicalPlates52.py). Reserve 146 cm on either side for a single bank. The double bank extends from (−183, −168) to (216, 216) cm in plan view, including the side button. Set its floor centre to (355, 340) cm. The I niche sits near Star on the right. II and III end on Circle beside the left niche. Leave the niche in the corner clear of every landing. Keep each plate outside the listening point's reach box and route all six pairs through the central bypass.

The [quarter-turn comparison](Execution.md#camera-and-room-rotation) adds the opt-in bKeepWorldOrientation property to FGirlSaviorExpeditionPuzzleAnchors. It defaults off for existing rows and is not allowed on blockers. For all three new choir rows, centre the offsets on the room and retain the authored world directions as the entry rotates. FitsMediumPuzzleRoom and the materializer both use ResolveAnchorRotation. The opening, landing, navigation and room identity continue to use the physical room transform. Check the same case at 0°, 90°, 180° and 270° from the listening, hint and final plate positions.

GirlSaviorMissionRouteGenerator.cpp must admit the new ID in the same SpurPuzzle, using the highest compatible tier within the budget for this family. Check the actual module pool before randomization. An absent II falls back to I. No valid candidate must follow the existing rejection or alternate-layout path. Keep historical Continue on its recorded variant, independent of today's maximum. Compare optional workload and TryResolveSidePuzzleReward at each tier, keeping scarcity, quotas, branch spacing and guaranteed objectives unchanged.

GirlSaviorExpeditionLayoutMaterializer creates BP_Puzzle_MusicalPlates, four native plates, two distinct PuzzleAction points, a display, a preview and DA_LootCache_MusicalPlates. BindPuzzle validates room, anchors and distinct contacts, then [aligns the hint](Presentation.md#timing-and-binding) with the right end of the keyboard. The primary action snaps to the keyboard face at bind. Retained catalogue coordinates and prior maps are source identities, while the actual actions follow the instrument. Compare all allowed quarter turns against the 18 m room and verify each pair has an unobstructed bypass. Keep the existing fixed Liora side map and add isolated Development SideII selection and a matching probe sequence alongside SideI and SideIII. A fixture budget must never grant player progress.

## Required skills

- `ue-data-assets-tables` for editable definitions and saved soft references.
- `ue-cpp-foundations` and `ue-testing-debugging` for validation, selection and regression cases.
- `girlsavior-puzzle-design` for tier, bypass and replay checks.
