# Step 34 · Small transition and rest rooms

## Outcome

Give the player short breaks between encounters on Liora's generated rescue by placing empty 12 × 12 m rooms between the existing 24 × 24 m halls. Preserve Liora's opening lessons, early exit, route choice, altar, blocking puzzle where required, and evacuation-gated final exit. This plan uses the roadmap and GDD at `7d94bc9`, checked on 2026-12-12. [Roadmap scope](../Roadmap/PlayableBaseline.md#step-34) · [Room roles and comparison](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomDimensions.md#малые-комнаты-и-передышки)

The ordinary Table keeps the authored lesson until the existing teaching milestone is committed. Subsequent new departures use the full small-room layouts for this card. The 11-room East Arc is the comparison case. Baseline, two-insert and full variants have respectively 11/13, 13/15 and 17/20 rooms per complete path/overall with the same core content and no pocket. Use the existing Development fixture path for pinned comparisons. The full catalog must also launch through the Table with ordinary inputs and no test flags. The Step 35 hall size, rollout to other cards and Step 37 combat rebalance belong to their own stages. [Baseline acceptance](../../../Archive/OldDocs/Expeditions/ShapeCatalog/ExpeditionRouteVariety/Execution.md#player-acceptance) · [Ordinary launch](../StandardExpeditionLaunch/ImplementationPlan.md)

## Architecture

The assembly catalog owns the core route and the matching expanded physical route. The existing planner validates core roles, selects from the admitted length and fits the physical room modules. It records the actual rooms and seams for restoration. The shell assembles the modules and reuses the established navigation, input hold and recovery. The route checkpoint tracker records visits and uses the admitted slot's entry policy when choosing an anchor. The current catalog and map continue to serve their recorded layouts. [Selection and fitting](../../../Archive/OldDocs/Expeditions/ShapeCatalog/ExpeditionRoomSelection/LayoutAndValidation.md) · [Checkpoint contract](../ExpeditionCheckpoints/RouteAndObjectives.md)

## Delivery order

| Pass | Output | Gate before dependent work |
| --- | --- | --- |
| 34A | Separate core validation, physical route validation and recorded counts. [Route formation](RouteFormation.md) | Verify both count formulas, legal subdivision, malformed geometry and unchanged legacy records in focused tests. |
| 34B | Apply admissible room entry policies and route the saved catalog path through the existing launch and restore lifecycle. [Launch and checkpoints](LaunchAndCheckpoints.md) | Compile the Editor target. Verify that arrival tests and old catalog tests retain their existing behavior. |
| 34C | Save both small modules, comparison route, full Liora catalog and shell/Camp bindings. [Authoring](RoomAuthoring.md) | Cold-read the saved assets. Pass the count, opening, variety and cooked dependency checks for the same catalog used by Camp. |
| 34D | Run normal Table, route and cold Continue checks in rendered PIE and Win64 Development. [Verification](Verification.md) | Record exact layouts, checkpoint outcomes, timings, evidence and player verdict. Player acceptance gates roadmap closure and build cleanup. |

The user authorized planning followed by implementation, local asset authoring, builds and checks. Work uses isolated test profiles. The initial tracked tree was clean at `7d94bc9` with unrelated untracked files under `Archive/AgentInstructions/` and `Assets/Blender/`. Track results in [Execution.md](Execution.md). The existing reports and test saves are local evidence.

## Required skills

- `stage-orchestrator` for dependencies, evidence and acceptance.
- `girlsavior-expedition-world-assembly` and `girlsavior-expedition-content-validation` for route geometry, saved assets and cook admission.
- `level-design` and `girlsavior-expedition-pacing` for the room sequence, readable approaches and comparable pacing runs.
- `ue-serialization-savegames` for slot eligibility and compatible cold restoration.
- `ue-run-tests`, `ue-pie-python` and `ue5-performance-packaging` for Editor, rendered PIE and cooked Win64 evidence.
