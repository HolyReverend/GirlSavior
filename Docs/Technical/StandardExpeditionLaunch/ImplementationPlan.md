# Step 28 · Standard expedition launch and teaching routes

This plan records the Step 28 Table rollout. For the later procedural baseline, see [current catalogs](../Architecture/EntryPoints.md#table-catalogs). For the replacement player flow, see [Seamless expedition transitions](../SeamlessExpeditions/ImplementationPlan.md).

Implement the normal Expedition Table rollout for Liora in UE 5.9.0. The Camp data selects a route for each new departure. The first teaching run uses the accepted authored route. A later departure can use the existing puzzle-capable generator once the campaign has a verified lesson checkpoint and Liora still needs rescuing. The Camp Table and Main Menu Continue reconstruct the active run from its checkpoint.

[Roadmap](../Roadmap/PlayableBaseline.md#step-28) · [Design](../../GameDesign/Mechanics/Expeditions/ExpeditionDifficulty.md#первая-встреча-с-врагом) · [Existing admission and recovery](../../../Archive/OldDocs/Expeditions/ShapeCatalog/ExpeditionRoomSelection/LaunchAndReplay.md) · [Execution record](Execution.md)

## Delivery order

| Pass | Work | Gate |
| --- | --- | --- |
| 28A | Add mission policy and verify all current cards against the saved catalog. [Policy and content](LaunchPolicy.md) | The saved card resolves the selected policy and ordered teaching rooms. Legacy and other authored cards resolve their original routes. |
| 28B | Record lesson completion in the verified checkpoint transaction. [Campaign state](TeachingCheckpoint.md) | Interrupted attempts stay authored. A complete capture persists on restart and admits a new generated departure. |
| 28C | Route eligible departures into the runtime generator and preserve prior checkpoints and Development tools. [Policy and content](LaunchPolicy.md#runtime-admission) · [Campaign state](TeachingCheckpoint.md#continue) | Standard generated and authored starts, valid fallback, rejection and Continue pass targeted Automation. |
| 28D | Verify the rollout through the Table and packaged gameplay. [Verification matrix](Verification.md) | Rendered PIE, packaged builds and retained evidence satisfy the matrix. Player acceptance closes the roadmap step. |

The design uses an existing authored lesson and a campaign fact checked only on departure. Rescue completion is a separate objective and closes the card. The generator retains its required teaching slots before mixed threats. Steps 29–32 own generation for the remaining campaign cards.

## Route variety follow-up

Two player runs in Shipping generated the same 11-room geometry with different seeds. For each of the 11- and 12-room lengths, add a second geometry to the standard puzzle catalog. Preserve the shared teaching prefix, move both branch routes and their merge, and add the compatible quarter-turn for the optional puzzle pocket. Keep the saved original IDs, positions, bindings and catalog revision for Continue.

1. Cover the standard catalog with a seed sweep that compares both the selected ID and actual branch directions at each length. Prove a fixed seed survives catalog order changes.
2. Select the first compatible same-length shape from a separate seed stream. Keep bounded attempts and try other compatible shapes before fallback.
3. Use `AuthorGeneratedPuzzles15D.py` to save and independently read back the expanded puzzle catalog. Check the original and new geometry, unchanged shell references, eligible pocket and quest gates.
4. Verify at least one pair of materially different layouts of the same length, including live admission and cold Continue of an earlier Shipping checkpoint. Package the new Shipping build and keep resettable Camp and known-layout comparison profiles with the evidence. [Execution record](Execution.md)

## Required skills

- `stage-orchestrator`, `writing-plans`, `executing-plans` for staged delivery and evidence.
- `girlsavior-onboarding`, `girlsavior-expedition-world-assembly`, `girlsavior-expedition-content-validation` for the teaching route, route admission and saved package validation.
- `ue-cpp-foundations`, `ue-data-assets-tables`, `ue-serialization-savegames`, `ue-gameplay-framework` for the native policy, data, checkpoint and travel paths.
- `test-driven-development`, `ue-testing-debugging`, `ue-run-tests`, `ue-pie-python`, `ue5-performance-packaging`, `verification-before-completion` for technical and runtime acceptance.
