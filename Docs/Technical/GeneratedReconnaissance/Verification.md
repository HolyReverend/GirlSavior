# Step 32 · Verification matrix

> This page describes the earlier playable design and its checks. The current design removes regional unlocks and uses four shared Camp paths. [Current design](../../GameDesign/Mechanics/Expeditions/SeamlessTravel.md).

[Plan](ImplementationPlan.md) · [Roadmap acceptance](../Roadmap/ExpeditionGeneration.md#shared-acceptance) · [Reconnaissance scenarios](../RegionsAndReconnaissance/Verification.md#scenario-matrix) · [Execution](Execution.md)

## Candidate checks

Build the UE 5.9 Release Editor target. Add focused Automation for the saved shell and catalog, boundary lengths, normal trusted preparation, invalid order or gate and exact generated record restore. Keep the authored Reconnaissance and settlement fixtures running. Extend the saved Camp catalog test so each production card has its expected launch policy and the one Development card remains identifiable. Run the full `GirlSavior.` suite and compare discovered cases with the expected selection.

Use fresh isolated profiles for rendered PIE and Win64 Development. Cook a matching Development binary and assets with `GirlSavior/Build/PackageGirlSaviorWin64.ps1`. Inventory both Reconnaissance worlds, catalog, room modules, wave and type profiles, and verify load through the normal Table. Record input profile and campaign prerequisites, actual route and mode, seed, length, shape, room and threat sequence, gate path checks, checkpoint and run IDs, result receipt and process status. Keep evidence outside the cleanup targets.

## Ordinary Table coverage

| Campaign card | Normal eligible route and control |
| --- | --- |
| Liora rescue | Authored lesson when introductions are missing, then generated at verified lesson completion. Traverse both branches and check rescue gate, retreat and settlement. |
| Start Gathering | Generated start region, both paths and required caches, early withdrawal and final exit. |
| Borderland Gathering | Hidden before delivery, generated through the Borderland Table after delivery. |
| Shotgun and assault rifle | Generated on first search at each location, with required clearance and one unlock on extraction. Acquired-state Gathering is the authored control in Step 32. |
| Stonebreaker Hunt | Locked before rescue, then generated with one marked target, accessible refuge and elite gate. |
| Borderland Reconnaissance | Locked before Table II, then generated from the start region. Successful delivery hides the completed survey and enables Borderland Gathering. |

Use several comparable-progress ordinary starts to record typical and boundary geometry and actual launch modes. Label intentional authored launches, true generation and fallback separately. Old step evidence provides authored controls and starting fixtures. Run candidate checks on the assembled build to verify shared integration. Replay pinned boundaries only as separate diagnostics.

## Focused Reconnaissance and shared failure paths

1. Purchase Table II, launch from the Table, and physically walk to the first point. Attempt the second point first in a separate run. Check the real interact prompts, retreat at `1/2`, the closed final gate and camp access after withdrawal.
2. Record `1/2` and `2/2` checkpoint copies. Reopen through Main Menu and from the Table and compare the exact room ordering, route type snapshot, room and landmark IDs, gate, bag and save generation. At `2/2`, defeat one profile and verify the lost map and no region unlock. Start again with a fresh run ID. Deliver on a separate successful attempt and cold-reopen the region and its Gathering card. Include delivery via early exit and final exit at `2/2`.
3. Use the existing Development Reconnaissance probe for ordered interaction, defeat, report and cold phases. Update assertions for current generated and older authored worlds. Mark any repositioned-pawn check separately from physical traversal. Test early/final path clearance in rendered play with the base Torch and live waves.
4. Compare a pre-rollout authored Reconnaissance Continue and a generated checkpoint with a previous profile revision. Exercise launch policy rollback with a retained active run. Force unavailable generation at its dependency boundary, verify same-mission authored fallback, then fail both paths and verify intact selections, no new run or campaign progress and recovered Camp control.
5. Record the player's uncoached teaching and survey result separately. Use the [test build cleanup rule](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance) after acceptance, retaining evidence and fixture banks.

## Required skills

- `ue-run-tests` and `ue-testing-debugging` for fresh Automation and fault fixtures.
- `girlsavior-expedition-content-validation`, `ue-pie-python` and `ue5-performance-packaging` for saved readback, rendered gameplay and the matching cooked build.
