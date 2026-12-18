# Step 32 · Launch, survey and checkpoint contract

> This page describes the earlier playable design and its checks. The current design removes regional unlocks and uses four shared Camp paths. [Current design](../../GameDesign/Mechanics/Expeditions/SeamlessTravel.md).

[Plan](ImplementationPlan.md) · [Launch policy](../../../Archive/OldDocs/Expeditions/ShapeCatalog/ExpeditionRoomSelection/LaunchAndReplay.md) · [Existing Reconnaissance transaction](../RegionsAndReconnaissance/Persistence.md)

## Normal departure and fallback

The Table uses the existing catalog access evaluator and `UGirlSaviorExpeditionSessionSubsystem` to prepare a trusted launch. The survey is offered from `Abyss.Start` after verified Table II purchase while `Abyss.Borderland` is locked. The active profile retains the existing selected equipment and committed campaign statistics. Leave the existing target-region and settlement proof checks in place.

In `GirlSaviorExpeditionLaunchAssembly.cpp`, register the approved mission, main survey objective, source and target regions, generated shell, catalog and original fallback world. The editor, normal departure and saved layout reader use the same identity checks. Supply the survey objective to the planner and replace the trusted launch rooms with `PassThrough` steps in the generated primary path order. Reject unordered, repeated or missing objective roles, a branch, a puzzle, incompatible target identities and any second gate. The final gate joins the second landmark to the final quiet room. A valid layout must keep both landmark approaches connected to the early exit while this gate is closed.

Keep the saved `DA_Expedition_ReconnaissanceBorderland` destination and room list as the authored control. Any generated preparation failure that is eligible for fallback must verify the original map and Reconnaissance bindings before ordinary authored travel. Reuse shared request rejection and recovery when neither route is valid. Destination materialization failures unwind registrations and staged actors and keep input held until the session recovers. No initial campaign checkpoint is committed for an unadmitted launch.

## Live route and persistence

`FGirlSaviorExpeditionLayoutMaterializer` creates the room graph, navigation joins and objective gate, then supplies a Reconnaissance route binding with the exact two saved landmark actors and their generated room and retreat markers. Reuse `AGirlSaviorExpeditionRoute::BindRoute` validation for survey and gate bindings, allowing the materialized manifest alongside the saved fixed route. The live binding must agree with the recorded path and final gate. Preserve the existing fixed-map property and actor identities for older saves.

The existing interaction and end-of-update checkpoint arbitration own survey order, lethal precedence and write reconciliation. At `1/2`, commit the first marker with no map and a closed gate. At `2/2`, commit the second marker, exact `RegionMap` find, XP and gate in the same generation. `AGirlSaviorExpeditionRoute` publishes only the verified checkpoint. The campaign settlement subsystem owns extraction, map loss, the result receipt and region access.

Use the shared generated layout capture and restore in `GirlSaviorExpeditionLaunchAssembly.cpp` and `GirlSaviorExpeditionRouteCheckpoint.cpp`. Persist the room, connection, source and entry identities and type profile already used by the layout record. Compute expected landmark sources against the admitted layout and the trusted Reconnaissance spec. Check the `SurveyLandmarks` objective kind and target count on replay. The restored generated route reconstructs the binding before applying objective, combat, loot and marker state. Earlier authored checkpoints continue via the fixed route reader. A change to the launch policy applies to the next departure and leaves existing Continue on its recorded route.

## Required skills

- `girlsavior-expedition-world-assembly` and `girlsavior-expedition-content-validation` for admission, manifest ownership and exact bindings.
- `ue-serialization-savegames` and `ue-testing-debugging` for checkpoint compatibility and rejection cases.
