# Runtime expedition generation implementation plan

This plan records the current Table-based generation flow. For the planned physical entrance, reuse of generation and materialization, and checkpoint handoff in the same world, see [Seamless expedition transitions](../SeamlessExpeditions/ImplementationPlan.md).

**Goal** — Generate an eligible expedition's complete route when the player leaves Camp, then reopen that exact route and state through Continue, including a 50-room layout.

**Architecture** — The Table and session retain ownership of mission access, equipment, campaign and travel. A deterministic planner produces a graph and resolves compatible modules into a value record before travel. The destination materializes that record, verifies actual traversal and commits the initial checkpoint before releasing the player. Continue takes the layout and state from the checkpoint through the same admission and world readiness boundaries.

**Stack** — GirlSavior native C++ and saved Unreal Engine 5.9 Release Data Assets and Blueprints, existing expedition shells and dynamic navigation, verified campaign banks, Automation, rendered PIE and cooked Win64 Development.

**Design reviewed** — 2026-12-12. [Generation and branches](../../GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md) · [Relative level and type weights](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomSelection.md#progression-room-count) · [Puzzle and trap pacing](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomSelection.md#puzzle-and-trap-pacing) · [Campfire count](../../GameDesign/Mechanics/Expeditions/SafeRooms.md#campfire-room-count) · [Optional combat rewards](../../GameDesign/Mechanics/Progression/UpgradeLoot.md#dead-end-combat-rewards)

[Roadmap block](../Roadmap/RuntimeExpeditionGeneration.md) · [Current architecture](../Architecture/CampaignAndExpeditions.md) · [Implementation rules](../ImplementationRules.md) · [GS-036](../../OpenItems/GS-036-ExpeditionRoomSelection.md)

## Current scope

Table profile revision 4 builds routes at departure on all seven procedural cards and both owned-weapon Gathering variants. The same policy handles short and long maps. The 50-room GDD layout is a reference for topology, fitting and storage checks. The recorded Win64 Table run used a separate generated 50-room layout. [Current behavior and verification, 13 December 2026](Execution.md#table-generation-revision) · [GDD example](../../GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md#expedition-map-50)

| Policy | New departure | Continue |
| --- | --- | --- |
| Separate fixed mission | The card selects its authored map. | Restore the authored checkpoint. |
| Procedural card | Select the physical budget by hero level and mission type. Generate the route, fit modules and bind mission roles. Both returns use 12 × 12 m rooms. If the route cannot be admitted, preserve the draft at the Table. | Restore the recorded graph, concrete layout and mutable state. Only procedural assembly records are supported for Table missions. |

Liora starts on the procedural route from the first outing. Her ordered lessons teach enemy roles. [Active catalog list](../Architecture/EntryPoints.md#table-catalogs) · [Cleanup and retirement of prebuilt routes](Execution.md#catalog-consolidation-13-december-2026)

The delivery order below records the original native, compact, long-route and packaged validation gates. Historical JSON, prebuilt save and fallback checks were retired after acceptance. [Initial rollout policy](../../../Archive/OldDocs/Expeditions/ShapeCatalog/InitialRuntimeRollout.md) · [Checkpoint contract](CheckpointAndContinue.md) · [Authored policy](../StandardExpeditionLaunch/LaunchPolicy.md)

## Delivery order

<a id="step-38"></a>

### Step 38 · Deterministic plan and admission

Use the [Step 38 delivery plan](Step38.md) for the frozen input, implementation passes and acceptance matrix. This gate delivers a native producer and a fixture-backed fit and admission proof for the format and launch consumers in steps 39–42.

- [x] Define the value input boundary for the verified mission and progression. Add the route planning profile and choose an admitted total and per-path constraints. Pin the relative-level examples and type order in Automation.
- [x] Produce a linear plan and a fork/merge plan from compatible modules. Emit a complete value result with stable identities and dependency bindings. Use compact Reconnaissance and Liora controls at their accepted stage lengths.
- [x] Prove independent structural, decision-state reachability and fitting checks. Exercise incompatible seams, wrong target, no retreat, ordering, gate bypass, candidate search exhaustion and stable repeatability with reordered source data.

**Gate** — Both compact profiles produce repeatable valid plans without a complete shape row. Every injected invalidity fails before world travel. Read [Route planning and admission](RoutePlanning.md) and [Verification](Verification.md#native-and-catalog-gates).

**Result** — Native gate verified. [Execution and evidence](Execution.md#step-38--2026-12-12)

<a id="step-39"></a>

### Step 39 · Versioned records and Continue capacity

Use the [Step 39 delivery plan](Step39.md) for wire versions, file ownership, test fixtures and the handoff to the two live Continue entry points.

- [x] Make a runtime layout record round-trip on the existing bank path. Bound the counted collections, topology and encoded bank size. Keep legacy authored and generated readers and fixtures.
- [x] Restore a self-contained layout against its compatible module and payload descriptors after profile or planner changes. Reject missing or incompatible dependencies with no change to the verified checkpoint.
- [x] Exercise full 50-room route, identity and state snapshots before player integration. Test excessive counts and malformed input and a cold load of existing records.

**Gate** — A 50-room candidate round-trips with exact identities, doors, transforms, binding and runtime state. A 51st room is refused and legacy records continue to decode. Read [Checkpoint and Continue](CheckpointAndContinue.md).

**Result** — Native checkpoint and bank gate verified. [Execution and evidence](Execution.md#step-39--2026-12-12)

<a id="step-40"></a>

### Step 40 · Ordinary Table launch on compact routes

Use the [Step 40 delivery plan](Step40.md) for compact pilot authoring, launch/replay dispatch, shared world assembly and evidence.

- [x] Connect the new preparation policy to ordinary new departures. Materialize in the verified shells using the runtime plan projection. Keep the start held until collision, navigable paths, mission actors and the initial checkpoint are ready.
- [x] Launch Borderland Reconnaissance and post-lesson Liora on the actual Table using Stage 36–37 sizes. Verify both visible policies for Liora, exact Continue from both menus, both retreat paths and objective-state gates. Exercise the same-card fallback and retained preparation choices.

**Gate** — Rendered PIE and cooked Win64 complete the compact pilot. The gameplay and save flows retain the prior final objective and retreat contract. A failed launch or resume has a verified recovery. Read [Launch and readiness](RuntimeLaunch.md) and [Verification](Verification.md#table-and-world-witnesses).

**Result** — Compact launch and exact Continue verified in rendered PIE and Win64 Development. The Liora rescue lifecycle used a controlled arena witness. Player acceptance and rescue balance remain open. [Execution and evidence](Execution.md#step-40--2026-12-12)

<a id="step-41"></a>

### Step 41 · Long routes and content integration

Use the [Step 41 delivery plan](Step41.md) for composition, content qualification, physical validation and the Step 42 handoff.

- [ ] Apply the scalable size, mixed-size fitting, variable fork legs and 1–4 returnable dead ends. Build small and 44–50-room witnesses and verify the accepted thresholds.
- [ ] Resolve mutually compatible side roles before drawing. Support campfire arrays, multiple puzzle instances, a first playable trap slice, and a distinct eligible elite and mini-boss recipe. Prove withdrawal, exact victory state and one-time rewards. Steps 64 and 65 delivered the first two traps. Three families remain in steps 66–68.
- [ ] Qualify the 50-room shell envelope and cooked dependencies. Compare generation cost, spawn cost, navigation readiness, playability and save cost separately.

**Gate** — A 50-room candidate is playable with the minimum approved content library, including both campfires and representative live puzzle, trap, elite and mini-boss states. A data-only candidate may use additional fixture families to exercise limits. The compact pilot retained its earlier default sizes before the Table-policy rollout. Read [Content profiles](ContentProfiles.md), [Route planning and admission](RoutePlanning.md) and [Verification](Verification.md#long-route-matrix).

**Result to date** — Native fit and side allocation, the first trap mechanism, indexed hearth and cache support, and staged optional battle rewards are implemented. The saved-module 50-room geometry and standalone trap collision are verified in Win64 Development. A playable long launch and its side-payload matrix remain open. [Execution and evidence](Execution.md#step-41--2026-12-12)

<a id="step-42"></a>

### Step 42 · Packaged acceptance and rollout

Use the [Step 42 delivery plan](Step42.md) for the cooked checkpoint boundary, card-by-card verification and the 50-room launch and Continue checks.

- [ ] Exercise every current Table card and replay mode at its eligible sizes. Start a 50-room rescue through a regular departure and compare its restored plan and state. Admit only profiles whose actual cooked content passes the required checks.
- [ ] Run the complete Automation suite and the documented rendered PIE, packaged cold-Continue, recovery, extraction, defeat and one-time award matrix. Confirm the player can find the fork, merge, two campfires, retreat and finish under the base Torch.
- [ ] Record the enabled profile set, oldest supported witnesses, observed performance and the player's verdict. Retain the legacy compatibility assets and fixtures. Follow step-specific package cleanup after acceptance.

**Gate** — Both Continue buttons restore the exact 50-room route and checkpoint in a fresh packaged process. Check scaled sizes and access, authored lessons and legacy saves. Track technical verification and player acceptance separately. Read [Verification](Verification.md#rollout-and-closeout).

**Result to date** — Revision 4 is enabled on all seven procedural cards and both weapon-location repeats. Win64 Development verified starts and exact cold Continue through both menus, including the 50-room rescue and a saved checkpoint inside its dead end. Historical readers and forced rejection were checked separately. Player pacing, readability and reward checks remain open. [Current execution and evidence](Execution.md#table-generation-revision)

## Review focus

| Failure likely to affect a player | Required proof |
| --- | --- |
| Objective looks reachable on paper but a physical gate, navigation bound or wall cap blocks retreat | [Per-state graph checks](RoutePlanning.md#route-admission), then [destination checks](RuntimeLaunch.md#destination-readiness) and the [long witness](Verification.md#long-route-matrix). |
| A new catalog or level cap silently changes a resumed run | [Compatibility and exact-state tests](CheckpointAndContinue.md) plus a cold 50-room resume with different current inputs. |
| A repeat visit or uncertain bank write pays a side reward twice | [One-time encounter and reward handling](ContentProfiles.md#side-encounters-and-rewards) and failure-injection tests against verified campaign banks. |
| A short profile grows or the former weapon location still grants the owned weapon | [Compact Table matrix](Verification.md#table-and-world-witnesses), counting all rooms and each full route before and after the planner policy change. |
| Content shortages skew the dead-end draw or generate a missing cooked actor | [Content readiness and odds](ContentProfiles.md#role-assignment) plus inventory and ordinary packaged arrival checks. |

## Required skills

- `stage-orchestrator` and `executing-plans` for implementation of an entire numbered step and its staged gates.
- `ue-project-context`, `ue-procedural-generation` and `ue-data-assets-tables` for profiles, deterministic planning and saved asset setup.
- `girlsavior-expedition-world-assembly`, `girlsavior-expedition-content-validation`, `ue-ai-navigation` and `ue-physics-collision` for fitting, cooked content and world readiness.
- `ue-serialization-savegames` and `ue-testing-debugging` for bounded records, legacy restore and recovery.
- `girlsavior-expedition-pacing`, `girlsavior-encounter-design`, `ue-run-tests` and `ue5-performance-packaging` for rendered path choice, gameplay, Automation and packaged acceptance.
