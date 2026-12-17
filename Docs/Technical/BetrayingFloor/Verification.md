# Verification matrix

1. Run GirlSavior Automation including BetrayingFloor and route generation. Trace ready, warning at 0.15 s remaining, collapse and restored states. Check invalid rows, rotated seams, deterministic variants, pause, re-entry and teardown.
2. From MainMenu use an isolated campaign and walk through the mission door and both galleries in rendered PIE and cooked Win64 Development. Log seed, mission, level, room, tier, heading and roster. Compare fixed controls where applicable, a fresh long route and Continue. Check an empty candidate pool, early return, final return and unchanged objectives.
3. From both sides with base Torch, muted audio and dash cooling down, walk around, retreat, cross and fall. Measure full capsule clearance. Dash across, collapse during dash and stop at an open edge. Shoot without triggering. Approach 0.85 s after enemy contact. Follow a group down and back up, check repathing and a free exit. Compare quiet and mixed runs.
4. Check the same chest transform at initialization, warning, impact and claim. Try to claim before impact, then open it on the bottom before climbing. Check consecutive rim views in motion. Reload before completion, with closed chest and after claim. Verify one delivery including failed commit retry. Compare same-seed gameplay views, two light positions and another seed. Check sound separately and repeat after fixes.
5. Cap routine packaged runs at 120 FPS. For comparative cost use matched uncapped runs with smoothing and VSync off. Record sections, triangles and timing separately. Keep [player checks](../../OpenItems/GS-041-ExpeditionTrapsPlaytest.md) open until observed. Follow [cleanup after acceptance](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance).

## Required skills

Use ue-run-tests for native tests, ue5-performance-packaging for cooked checks and girlsavior-visual-review for rendered evidence.
