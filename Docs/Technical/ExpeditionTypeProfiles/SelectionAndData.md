# 26A · Selection and type profile data

## Asset and snapshot

Add `UGirlSaviorExpeditionTypeProfile` in `Expeditions/Rooms/GirlSaviorExpeditionTypeProfile.h/.cpp`. A stable `ProfileId`, positive `Revision` and a reflected `FGirlSaviorExpeditionTypeTuning` make one `FGirlSaviorExpeditionTypeSnapshot`. Tuning includes `Type`, the existing `EGirlSaviorExpeditionSelectionProfile` enum. Add one Russian parameter comment for every editable property. Give the profile an editor validator and use the same value validation at departure and record read. A default snapshot has revision zero and no ID. It represents the legacy path.

| Type and asset suffix | ID | Base path before progress and variation | Difficulty multiplier |
| --- | --- | --- | --- |
| ResourceGathering | ResourceGathering | 9 | 1.00 |
| Reconnaissance | Reconnaissance | 9.5 | 1.25 |
| Hunt | Hunt | 10 | 1.50 |
| WeaponSearch | WeaponSearch | 10.5 | 1.75 |
| Rescue | Rescue | 11 | 2.00 |

Store the base in half-room units and multiplier in quarters. Retain the six existing integer progress weights. The type owns progress difficulty gain (35 percent), progress length gain (1 room), min/max path (9/12), length draw cutoffs (20/80 percent, coding −1/0/+1), risk bonus (0.10), pocket base/gain (0.20/0.30) and repeat weight (0.25). A path counts one entry-to-final route. The selected shape owns other branch and pocket geometry. Keep path validation within supported shapes. The current Rescue catalogs cover 11 and 12, so clamp a short draw to their actual minimum.

Preserve the fixed room-type order Quiet, Ordinary, Elite, Puzzle, Trap, Mixed, Resource/Event. For each type asset, seed editable base and progress weights from the existing formulas at that type's starting difficulty. Keep optional caps for extra elite/puzzle/trap/mixed at 1 each. Counts include mandatory selections where applicable. Keep mandatory slot roles, threat admissions, puzzle placement and physical eligibility in the catalog and solver. Preserve rank cutoff and half-up logic. [Baseline calculations](../../../Archive/OldDocs/Expeditions/ShapeCatalog/ExpeditionRoomSelection/BudgetAndSelection.md) · [Rounding lesson](../Lessons/PresentationAndSelection.md#discrete-thresholds-and-room-eligibility)

## Selector interfaces

- Add `ResolveExpeditionLaunchBudget(const FGirlSaviorExpeditionTypeSnapshot&, const FGirlSaviorExpeditionProgressInputs&)`. Keep the enum overload for legacy and synthetic records. Both use the same calculation, with `MakeLegacyExpeditionTypeTuning(Type)` supplying the old data for callers without a snapshot. Carry `TypeSnapshot` on `FGirlSaviorExpeditionLaunchBudget`.
- Use the budget settings in length/branch/pocket, room weighting and repeat draws, caps, slot tier and ordinary wave resolution. Keep pre-existing public test entry points usable. Compare effective half-second interval, tier, population and group outputs at exact boundaries.
- Tunable values must be finite and bounded. Enforce increasing length draw cutoffs and tier thresholds, nonnegative weights over the full progression range and at least one usable ordinary/quiet type, valid nonnegative caps, supported tier scales, permitted roles, and coherent target, refill, group and time ranges. Check every reachable Rescue length and mandatory puzzle/wave requirement against each admitted catalog configuration. Retain rejection and same-mission fallback semantics for stochastic fit failures.

## Required skills

- `ue-data-assets-tables` and `ue-cpp-foundations` for reflected authored data and exact native math.
- `girlsavior-progression-balance` and `girlsavior-expedition-content-validation` for parity and candidate compatibility.
- `test-driven-development` and `ue-run-tests` for the focused selection regression.
