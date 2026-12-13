# Floor acceptance

[Plan](ImplementationPlan.md) · [Execution](Execution.md) · [Attack feedback](../../OpenItems/GS-028-EnemyAttackFeedbackPlaytest.md)

1. Build GirlSaviorEditor Win64 Development. Cold-load all seven catalogs and the floor graph. Check the real 12, 18 and 24 m slabs, slot, surface height and wall inset. Run focused Automation for side rotation, a capped opening, full seed reconstruction, mixed sizes and stable replay. Run existing room and expedition regression tests. Inspect actual test names, failures and incomplete cases.
2. Use an isolated profile. Compare with the fixed test expedition and the previous Liora seed 0 start (`GirlSavior/Saved/RuntimeExpeditionGeneration/42/MazePIE/Explore03/FirstBaseTorch.png`). Launch a generated mission at the Camp Table, record seed, resolved route, viewport and direction. In rendered PIE and cooked Win64 Development inspect the same approach with the base Torch and HUD. Compare another seed and Continue. The same floor should retain its wear on return. Check traps keep their own presentation.
3. Walk and dash across equal and mixed joins. Inspect both approaches, a turn, a capped side and a gate. Look for an uninterrupted floor plane, a single broad sill, fine edge stones and no false passage. Confirm movement, collision and retreat. During an enemy warning verify the boundary and escape direction remain readable by value and shape. Record input evidence separately from stills.
4. Package with `GirlSavior/Build/PackageGirlSaviorWin64.ps1 -Configuration Development` under `GirlSavior/Saved/AbyssFloor43`. Check shader compilation, cooked references and rendered output for fallback. Retain the candidate for player review. On acceptance apply [cleanup](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance) and update the roadmap and [GS-009](../../OpenItems/GS-009-ArtDirection.md).

## Required skills

Use `ue-testing-debugging` and `ue-run-tests` for Automation, `ue-pie-python` and `girlsavior-visual-review` for rendered comparisons, `girlsavior-expedition-content-validation` for cold assets and `ue5-performance-packaging` for Win64.
