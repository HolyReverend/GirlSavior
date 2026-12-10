# Step 30 · Verification and player acceptance

[Plan](ImplementationPlan.md) · [Launch and checkpoints](LaunchAndCheckpoint.md) · [Room payload](RoomsAndContent.md)

Use separate `-UserDir` profiles, output folders and logs under `GirlSavior/Saved/GeneratedWeaponSearches/30/`. Record command, map, mission, run ID and seed with each result. Keep the pre-rollout authored checkpoint fixture and both cold-restore banks outside cook, stage and archive output.

| Case | Expected result |
| --- | --- |
| Catalog, graph and readback | Each catalog opens its own shell, fallback and weapon. Reject a crossed identity, missing find, swapped clear and find, closed gate on the wrong side, and invalid payload source. Seed samples cover the card's path lengths and both layouts if selected. |
| First search and retreat | Through Camp Table, start with the target locked. Verify the introduction and door, return early with no weapon credit, and retry. Defeat after pickup loses the weapon and permits reacquisition. |
| Extract and unlock | Clear the required hall, collect the weapon once and verify it is carried and unavailable in Camp until return. Extract and verify one receipt and the exact unlock. Cover early and final extraction across isolated runs for each card. |
| Cold Continue | Restart once at the entry to the pickup room before collecting the weapon, and once after entering the final room with the weapon. Verify the same run, shell, layout, active marker, gate, enemies and carried weapon state. Before pickup the point works once. After pickup it stays depleted. Repeat with a saved authored run and with generated policy rolled back. |
| Owned weapon Gathering | Launch the same card through the Table after unlock. Verify the original map, required clear, fresh ordinary chest, resource settlement and zero duplicate weapons. |
| Fallback and recovery | An inadmissible shape selects the verified original map. When both routes fail, the draft stays in Camp. An invalid materialized shell clears the partial layout and permits a safe return without credit. |

Build `GirlSaviorEditor Win64 Development` with UE 5.9 `Build.bat`. Run `GirlSavior.ExpeditionRoomSelection`, expedition route and checkpoint filters, then the full `GirlSavior` suite and inspect the machine-readable report. Use rendered PIE through the ordinary Table and a fresh Win64 Development archive from `GirlSavior/Build/PackageGirlSaviorWin64.ps1 -Configuration Development -OutputRoot GirlSavior/Saved/GeneratedWeaponSearches/30/Packages01`. Check both shell, fallback and catalog paths in the staged container inventory and again during launch. Assign the stable candidate to `unreal-qa` with exclusive gameplay resources and isolated profiles. Compare Liora and both resource regions in Automation.

Record technical results and separate shotgun and rifle player verdicts in `Execution.md`. After acceptance on both, update the roadmap and apply the [cleanup and retention rule](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance).

## Required skills

- `ue-run-tests`, `ue-testing-debugging` and `ue-pie-python` for scripted and rendered verification.
- `girlsavior-expedition-content-validation` and `ue5-performance-packaging` for saved and cooked validation.
- `verification-before-completion` for evidence before completion claims.
