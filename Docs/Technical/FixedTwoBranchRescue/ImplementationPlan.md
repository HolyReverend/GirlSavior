# Step 13 · Fixed two-branch rescue implementation plan

**Goal** — Make the normal Rescue Liora card launch the hand-authored route from the design, with an optional risky branch, reliable retreat during active rescue and a separate final exit after evacuation.

**Architecture** — The authored rescue map owns one resident assembly of room modules. Its saved Step 12 manifest owns openings and physical joins. The trusted rescue topology lets the route bind reciprocal links and resolve the objective gate by connection ID. The encounter, rescue and settlement paths own live combat, objectives, loot and campaign results.

**Baseline** — Unreal Engine 5.9 Preview, project build 5.9.0 CL 60738873 at planning time. The checkout inspected on 2026-12-02 was `0cfc7ed`. Step 12's accepted fixture is the join baseline. The catalog currently resolves `Rescue.Liora` to `/Game/Maps/TestMaps/RescueLiora`, a three-room chain. `AGirlSaviorExpeditionRoute::BindRoute` requires each link to match the next array element, which a branch cannot satisfy. [Roadmap Step 13](../Roadmap/PlayableBaseline.md#b-decisions-during-an-expedition) · [Current architecture](../Architecture.md) · [12D acceptance](../ExpeditionRoomConnections/Acceptance.md#12d-execution-record--2026-12-02)

## Design and scope

- Implement the worked example with 13 room instances. A full outing through either branch visits 12 rooms. The loop can visit all 13 before extraction. Introduce Pursuer, Shooter and Charger in that order. Repeat the latter two separately with Pursuers on the shared route before the fork. Show both destinations' pressure and reward from the fork. Both branches share one difficulty stage and one quiet approach to Liora. [Worked rescue route](../../GameDesign/Mechanics/Expeditions/ExpeditionRouteVision.md#пример-спасательной-вылазки) · [Difficulty](../../GameDesign/Mechanics/Expeditions/ExpeditionDifficulty.md) · [Room layouts](../../GameDesign/Mechanics/Expeditions/ExpeditionLevelDesign.md)
- Keep the quiet early exit available from first visit and reachable from either branch and the active arena. Keep the final point behind the sole objective gate. Verify evacuation through the current campaign receipt before the gate opens. Preserve Liora's charge, retreat, retry and rewards, both exits' settlement, and the optional hearth and upgrade choice. [Rescue rules](../../GameDesign/Mechanics/Expeditions/HeroineRescue.md) · [Exit rules](../../GameDesign/Mechanics/Expeditions/ExpeditionReturn.md) · [Rescue persistence](../HeroineRescue/PersistenceAndLoot.md)
- The plan selects a resident graybox on the existing map and a fixed diamond with one room per branch. Initial dimensions, local caches, cues and pressure values are specified as proposals for playtest. Steps 14, 15, 17 and 33 own variable assembly, puzzles, durable mid-run resume and procedural interiors. Give those steps stable instance, opening, connection, content and source IDs to build on. [Roadmap](../DevelopmentRoadmap.md) · [Step 17 capture](../SaveSystem/GameplayIntegration.md#expedition-checkpoint-capture-in-step-17)
- Step 13 supplies fixed-route evidence for [GS-006](../../OpenItems/GS-006-ExpeditionPacing.md), [GS-013](../../OpenItems/GS-013-EnemyWavePressure.md), [GS-014](../../OpenItems/GS-014-RescueTrialPlaytest.md) and [GS-015](../../OpenItems/GS-015-ExpeditionReturnPlaytest.md). The hearth regression also informs [GS-026](../../OpenItems/GS-026-TorchAndCampfires.md). GS-006 still needs Step 14's short and long generated comparison. [Accepted join standard](../../OpenItems/GS-035-ExpeditionRoomConnections.md)

## Delivery order

| Pass | Deliverable | Check before the next pass |
| --- | --- | --- |
| **13A · Validate and bind the topology · verified** | Admit one explicit fixed rescue topology through the normal catalog and session. Validate geometry, role bindings and gameplay reachability before activating the encounter. Keep existing linear mission admission available. [Bindings and focused tests](RouteBinding.md) | Native tests accept an unordered valid diamond and reject invalid links, blocked retreat and a final bypass. Existing linear, rescue and wave tests pass. [13A results](RouteBinding.md#13a-execution-record--2026-12-02) |
| **13B · Build the saved graybox · verified** | Assemble the prefix, two-way loop, quiet merge, arena and separate exit. Wire interactions, the gate, camera bounds, navigation and provisional wave entrances. [Layout and assets](RoomLayout.md) | The staged map reopened and passed the manifest, capsule, Recast and standalone PIE movement checks. [13B results](RoomLayout.md#13b-saved-blockout) |
| **13C · Wire pressure and publish through the Table · verified** | Author the first-encounter and repeat profiles, optional branch cache and fork cues. Apply the fixed topology and exact roster to the existing rescue definition when the saved room payload is ready. [Profiles and cues](EncountersAndRewards.md) | The actual catalog loads the saved map and native route admission succeeds. The first group and revisits passed, and normal Table launch reached both branches and the arena with the final gate shut in rendered PIE. [13C results](EncountersAndRewards.md#13c-verification) |
| **13D · Accept the integrated outing · accepted** | Focused and full Automation, rendered play and Win64 Development covered both branches, their loop, retreat, evacuation, final extraction, durable results and earlier mission regressions. [13D execution record](Acceptance.md#13d-execution-record--2026-12-02) | On 2026-12-02, the player confirmed that all three manual steps passed in the final Win64 Development build. [Manual check](Acceptance.md#manual-player-check) |

Use the [implementation rules](../ImplementationRules.md) when executing a pass. Promote the staged 13B map with the matching 13C mission definition. Update current architecture, roadmap and affected playtest cards with observed results when the corresponding work is complete.

## Review focus

| Failure to catch | Owning check |
| --- | --- |
| The encounter array is reordered or the fork passes layout validation but the mission still binds as a chain. | [Fixed route fixture](RouteBinding.md#focused-regression-tests) |
| A closed gate intersects a retreat path or a physical gap creates a final bypass. | [Saved-world capsule and navigation checks](Acceptance.md#automation-and-saved-world-checks) |
| A fast pass or a stale wave reservation shifts a first encounter into the next room. | [Wave admission and phase checks](EncountersAndRewards.md#wave-content) |
| A player approaches from the other branch and misses the return marker under the base Torch. | [Rendered PIE and manual checks](Acceptance.md#rendered-pie-and-packaged-checks) |
| An exit or verification retry credits the optional cache or rescue award twice. | [Settlement cases](Acceptance.md#integrated-scenario-matrix) |

## Required skills

Use `stage-orchestrator` for whole-stage execution, `girlsavior-expedition-world-assembly` and `level-design` for the fixed route and playable joins, `girlsavior-encounter-design` for teaching and pacing, and `girlsavior-expedition-content-validation` for saved and cooked mission admission. Use `ue-testing-debugging`, `ue-run-tests`, `ue-pie-python`, `girlsavior-visual-review` and `ue5-performance-packaging` for integrated verification. Assign the stable revision to `unreal-qa` under the [project verification rules](../../../AGENTS.md#unreal-gameplay-verification).
