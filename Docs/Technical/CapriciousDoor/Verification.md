# Acceptance matrix

[Plan](ImplementationPlan.md) · [Player checks](../../GameDesign/Mechanics/Expeditions/Puzzles/CapriciousDoor.md#что-проверить) · [Evidence](Execution.md)

1. Build GirlSaviorEditor Win64 Development using UE 5.9.0. Run the puzzle and Table tests and wider Automation suite with fresh reports. Inspect failures, skipped and incomplete results. Reopen saved Hunt data. Record seed, level, layout, orientation, role and tier. Find both requests, compare the ordinary key, fixed vase, absent blocker and low budget controls. Check the original weights and recorded rewards.
2. Test all 12 starts in both assigned directions. Try the wrong second step, a later reversal and an off-track step. Sample progress during the red pulse, full 2.5-second absence and fade-in. Confirm that the retry and a cold restart preserve the original direction. Exercise short and long frames, standing, aiming, partial backtracking, reversal, departure, restart, pursuit, unavailable loot and false action IDs. Verify every print is walkable with base speed and no dash. Try shooting, dashing and support at the vase before tipping it. Test blocked passage and retreat, solve once, walk forward before claiming, return and open once. Keep the mission gate independent.
3. Compare repeated seeds and changed seeds. Inspect normal direction, bounds, triangle and section counts, build time, component cleanup and transformed placement. Capture the base Torch approach, clue, next print, reset and both results with sound muted and without hue dependence. Check gate occlusion and listen for one cough separately.
4. Use isolated UserDir copies through Camp → Table → Hunt in rendered PIE and cooked Win64 Development. Reopen before solving, after a subsequent room checkpoint with closed reward and after another with an emptied chest. Match layout, pair, loot, prop and silent gate. Distinguish scripted staging, runtime checks and player observations.
5. Record an uncoached player's timing, mistakes, hint use and verdict in [GS-037](../../OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md). After acceptance apply [cleanup](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance) to step-specific package, staging and intermediate paths. Keep evidence and save fixtures.

## Required skills

Use `ue-testing-debugging` and `ue-run-tests` for Automation, `ue-pie-python` for rendered Editor checks, `ue5-performance-packaging` for the cook, `girlsavior-visual-review` for captures and `girlsavior-puzzle-design` for first contact.
