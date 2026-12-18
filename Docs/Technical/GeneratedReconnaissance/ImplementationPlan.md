# Step 32 · Generated Reconnaissance and full rollout verification

> This page describes the earlier playable design and its checks. The current design removes regional unlocks and uses four shared Camp paths. [Current design](../../GameDesign/Mechanics/Expeditions/SeamlessTravel.md).

[Playable baseline](../Roadmap/PlayableBaseline.md#step-32) · [Reconnaissance rules](../RegionsAndReconnaissance/ImplementationPlan.md) · [Route design](../../../Archive/OldDocs/Expeditions/ShapeCatalog/ExpeditionRouteAssembly.md) · [Execution](Execution.md)

New ordinary Table departures for `Reconnaissance.Borderland` use the shared generated launch pipeline. The linear route places refuge before both ordered landmarks and a single closed forward gate after the second. Surveying both landmarks earns a carried region map. Only verified extraction with that map opens Borderland and its Gathering card. Continue rebuilds the exact route before restoring the survey, map and gate. The original Reconnaissance world stays available for older checkpoints and verified same-mission fallback.

The rollout verifies all seven campaign cards, the existing Liora teaching override and acquired-weapon Gathering behavior. Route variety across the catalog and generated Gathering after acquiring either weapon belong to [Step 33](../Roadmap/PlayableBaseline.md#step-33). The Development fixed-card fixture keeps its existing policy. This step uses the existing checkpoint and campaign schemas, type profile, authored rule set and base 24 m room kit.

## Delivery order

| Pass | Work | Gate |
| --- | --- | --- |
| A | Add trusted catalog, generated spec, fallback and checkpoint preparation. Bind the live generated route to the existing survey transaction. [Launch and persistence](LaunchAndCheckpoint.md) | Build Editor, and check ordering, identities and replay invariants before activation. |
| B | Materialize the route and place the saved Reconnaissance payload. Author and reread the generated shell and catalog, then activate the Table policy. [Rooms and authoring](RoomsAndAuthoring.md) | Validate saved wiring, both shapes at every supported length, and the same-mission authored control. |
| C | Run the suite and the catalog matrix in rendered PIE and cooked Win64 Development using isolated profiles. [Verification](Verification.md) | Record what actually ran, technical results and outstanding player checks in [Execution](Execution.md). |
| D | Provide a repeatable player profile with funds for Table II and record the player's verdict. | After acceptance, move Step 32 to the playable baseline and follow [test build cleanup](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance). |

## Integrated acceptance

- The saved Camp catalog has a normal generated policy for every current campaign card in its eligible state. The same access rules govern the Table, destination admission and region unlock after cold restart.
- A fresh Reconnaissance starts at `0/2`. The second landmark cannot be activated first. Continue at `1/2` gives a safe retreat, no map and a closed gate. Continue at `2/2` gives the same one map, award state and open final gate. Repeated interactions cannot duplicate map or XP.
- Map loss on defeat leaves Borderland locked. Early withdrawal before the survey is complete also leaves it locked. A new run can survey and deliver the map. Early and final delivery at `2/2` use the same verified settlement. Borderland Gathering becomes available only after delivery and persists through restart.
- Report rendered and packaged coverage for ordinary departures, both Continue entry points, older saves and previous profile snapshots, same-mission fallback and failed-admission recovery. Keep the uncoached lesson and first survey player verdict pending until observed.

## Required skills

- `stage-orchestrator` for dependency order and execution evidence.
- `girlsavior-expedition-world-assembly` and `girlsavior-expedition-content-validation` for generated and saved route integration.
- `ue-run-tests`, `ue-pie-python` and `ue5-performance-packaging` for Automation, rendered PIE and Win64 Development.
