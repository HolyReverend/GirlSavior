# Step 36 · Expedition room formation

Extend the accepted mixed-size room kit to the remaining generated Table departures so the player gets shorter transitions and legible noncombat spaces while keeping each mission's objective, retreat and reward. The [roadmap scope](../Roadmap/ExpeditionGeneration.md#step-36), [room sizes](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomDimensions.md) and [physical counts](../../../Archive/OldDocs/Expeditions/ShapeCatalog/LegacyCatalogLength.md#длина-с-малыми-переходами) were checked on 2026-12-12. Baseline is UE 5.9 Release and project revision `79beecf`.

The deliverable covers both regional Gathering cards, both weapon cards before and after ownership, Stonebreaker Hunt and Borderland Reconnaissance. Liora's accepted routes are the regression control. The shared authoring and validation rules can also serve later cards. Encounter density and workload are Step 37. Runtime planning, 50-room saves and longer-route profiles belong to [Steps 38–42](../RuntimeExpeditionGeneration/ImplementationPlan.md).

## Architecture

The Table and session subsystem resolve card eligibility, mission mode and the catalog for a new departure. The saved assembly catalog contains the semantic routes and the fitted geometry. Native admission validates the selected length, role graph and modules before travel. The generated shell places rooms and binds the live objectives and exits. Continue reads the exact recorded catalog and layout, then restores state after binding that same route. See [current campaign architecture](../Architecture/CampaignAndExpeditions.md) and [departure and replay](LaunchAndReplay.md).

## Delivery order

| Pass | Implement | Gate before dependent work |
| --- | --- | --- |
| A | Extend the expanded graph and replay admission where the Liora-only checks block other mission profiles. Implement the safe, explicitly selected small entry checkpoint. [Departure and replay](LaunchAndReplay.md) | Build and pass focused graph checks for quiet inserts, protected seams and old Liora records. |
| B | Fit and author both linear and branched layouts against the saved metric kit. [Fitting and room roles](LayoutAuthoring.md) | Prove complete nonoverlapping layout candidates, exact counts, and per-length variety. Cold-validate the assets before activation. |
| C | Wire the six generated shells and Table definitions. Keep all previously admitted catalog and authored fallback bindings. [Departure and replay](LaunchAndReplay.md) | Reopen all shells and catalogs in a fresh Editor, validate navigation coverage and run focused launch, mission and replay regressions. |
| D | Run full Automation, rendered PIE, and cooked Win64 Development. Retain the Step 37 reference runs and prepare player acceptance. [Verification](Verification.md) | Record the result for all eight modes, legacy and current Continue, fallback and fresh retry. Player acceptance closes the roadmap step. |

Use the [execution record](Execution.md) for implemented scope, evidence, and any failed or pending checks. GS-036 owns the [room-selection checks](../../OpenItems/GS-036-ExpeditionRoomSelection.md).

## Required skills

Use `stage-orchestrator` for delivery, `level-design` for routes and retreat, `girlsavior-expedition-world-assembly` for native fitting and shell integration, `girlsavior-expedition-content-validation` for saved catalogs and cooked references, `ue-cpp-foundations` and `ue-data-assets-tables` for authored records, `ue-editor-tools` for asset authoring, `ue-testing-debugging` and `ue-run-tests` for Automation, `ue-ai-navigation` for movement checks and `ue5-performance-packaging` for cooked verification.
