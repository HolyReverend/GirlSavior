# Verification matrix

[Plan](ImplementationPlan.md) · [Player checks](../../GameDesign/Mechanics/Expeditions/Puzzles/RunawayKey.md#что-проверить)

1. Build GirlSaviorEditor Win64 Development with UE 5.9. Run Automation across the puzzle and runtime route suites. Inspect counts, failures and unfinished cases. Generate Hunt seeds at representative levels. Record variant, role, tier, yaw and seed. Include an absent key candidate, a vase control, fixed rescue, terminal side puzzle and old checkpoint regression.
2. Trace the walk cut, late miss, dash endpoint and fly-by. Wait longer than the target. Leave uncaught, caught and solved. Interrupt with a real threat and compare a target behind the gate. Try repeated and out-of-reach input, fire and support. Check collision and both walking lines. Rebind and unload. Measure mesh counts and compare fixed and changed seeds.
3. Use isolated profiles from Camp → Expedition Table → Hunt in rendered PIE and cooked Win64 Development. Inspect the base Torch, muted gameplay, hints and all poses, including camera overlap and passage with the reward still closed. Confirm each sound once on an audible run. Verify no progression past the mission gate. Compare ordinary and controlled checks explicitly.
4. Restore the exact room before capture, held, inserted with chest closed, and claimed. Check the recorded bag and no extra reward after return. Compare header, layout and live state, including silent restore. Record command lines, captures, failures and coverage in [Execution](Execution.md).
5. Ask for the uncoached player's verdict and timings. Keep [GS-037](../../OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md) open for missing observations. Only after acceptance apply [test build cleanup](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance) and advance the roadmap.

## Required skills

`ue-testing-debugging` and `ue-run-tests` for Automation, `ue-pie-python` and `girlsavior-visual-review` for rendered play, `ue5-performance-packaging` for Development and `girlsavior-puzzle-design` for player checks.
