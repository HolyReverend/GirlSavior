# Step 29 · Verification and player acceptance

[Delivery plan](ImplementationPlan.md) · [Runtime contract](RuntimeAndReplay.md) · [Catalog contract](CatalogAndShell.md)

Use isolated user directories for every cold process series. Keep matched checkpoints from comparable progress. Record the mission, catalog, seed, RunId, sources, resolved locations, enemy variants, requested and actual lengths, fallback reason and package fingerprint.

| Case | Expected result |
| --- | --- |
| Shape and profile regression | Each accepted seed has a single early hub before the fork, distinct merge and shared-cache rooms and one gate on the shared-cache/final-exit join. Reject a relocated, swapped or duplicated cache, a missing branch, a bypass, a foreign catalog or a missing required package. Verify world-space variety for at least one seed pair at matched progress. |
| Standard Table | Launch ordinarily on a fresh starter profile and through a repeat departure after returning. Each run has a fresh identity. Verify both branches, their return under live pressure with the base Torch and the optional final room after goal completion. Run pinned typical and boundary cases separately from ordinary departures. |
| Incomplete and full payout | With zero enemy loot, early retreat at `1/2` delivers 2 shards and 4 building materials. The completed goal without optional chest delivers 6 shards, 2 cores, 10 building materials and 1 assembly. The saved optional chest adds 4 shards, 1 core, 4 EchoThread, 1 ResonancePrism and one unique. Verify both exit points, one verified objective XP award and one settlement per run. |
| Cold Continue | From Main Menu and the Table, reopen `1/2` and `2/2` with the same RunId, placed rooms, checkpoint marker, reward draw, claims and gate. At `1/2` use a later qualifying checkpoint. At `2/2` reject repeated award interaction. A policy rollback after capture leaves the recorded run available. Compare with a pre-rollout authored Gathering checkpoint and the existing Liora regression. |
| Liora's request | Compare identical eligible runs with request selected or clear. The selected run has one safe merge pickup. Save after pickup, reopen with one ring and a depleted source, and deliver it through extraction. Defeat loses the ring and permits retry. Verify one warehouse credit and one debit at confirmed handover. |
| Fallback and recovery | An impossible shape uses the same card's verified authored map when available. With both unavailable, preparation keeps its selections and no run or reward is recorded. Keep the playable inputs held if live materialization fails and verify cleanup and retry. |
| Borderland | After the starting-region acceptance, use the usual region switch after verified delivery. Confirm the separate catalog, authored fallback, both cache totals and cold restore through that card. |

Build the editor with the installed UE 5.9 `Build.bat`. Run existing `GirlSavior` Automation and check the machine-readable report for failures and unfinished cases. Use a rendered editor process for route, live interaction and checkpoint cases. Run the existing `GirlSavior/Build/PackageGirlSaviorWin64.ps1` for a new Development package. Keep build, cook, stage, test profile and archive paths in `GirlSavior/Saved/GeneratedResourceGathering/29/`. Compare packaged contents and repeat the cold-flow checks in the staged executable. Assign exclusive QA resources to the `unreal-qa` agent after the candidate is stable.

Give the player isolated launchers and the minimum routes for the starting-region and then Borderland verdicts. Record both decisions in [Execution.md](Execution.md). After the Borderland verdict, retain evidence and fixtures and apply the [test build cleanup rule](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance) to Step 29.

## Required skills

- `ue-run-tests`, `ue-testing-debugging` and `ue-pie-python` for native and rendered live verification.
- `girlsavior-expedition-content-validation` and `girlsavior-expedition-pacing` for representative routes and retreats.
- `ue5-performance-packaging` and `verification-before-completion` for the packaged evidence and acceptance report.
