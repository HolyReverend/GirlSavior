# Verification and handoff

[Plan](ImplementationPlan.md) · [Player checks](../../GameDesign/Mechanics/Expeditions/Traps/StickySlime.md#что-проверить)

1. Automation checks opposite sides of every edge, rotations, direction, nearest dry recovery and repeated construction. Reject missing openings, wrong tier, bad roster and family or cache collisions. Check departure catalogs, both families, fallback and old saves. Run the full GirlSavior suite with fresh logs.
2. Measure straight dry and wet travel at steady speed (500 and 325 cm/s for base hero, 65% of current Pursuer cap). Check steering, release, falling and landing, dash through, ending inside and blocked inside, held fire and rapid re-entry. Compare the doubled crossing and the dry route from local X=−620 cm to X=620 cm with common endpoints, including acceleration. Verify a two-way dry path without dash and first inspection before pursuit.
3. From MainMenu and Camp use a real doorway and galleries in rendered PIE and Win64 Development with isolated profiles. Record card, tier, seed and approach. Exercise bypass, reverse, interrupted and successful trial, manual claim and cold Continue before finish, finished closed and opened. Compare bag and reject duplicates. Exercise a turn and mixed pursuit. Cap routine packaged runs at 120 FPS and confirm the limit.
4. Inspect normal camera, two Torch positions, at least two seeds, contact and recovery, muted and legible without color. Check section counts and instance chains after cook. Record missing performance or listening evidence. Hand off uncoached choices, timing and player acceptance via [GS-041](../../OpenItems/GS-041-ExpeditionTrapsPlaytest.md). Retain evidence separately and [clean builds on acceptance](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance).

## Required skills

Use `ue-run-tests` for automation, `ue5-performance-packaging` for cooked checks and `girlsavior-visual-review` for frame inspection.
