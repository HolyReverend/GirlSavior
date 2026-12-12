# Runtime expedition generation implementation plan

**Goal** — Generate an eligible expedition's complete route when the player leaves Camp, then reopen that exact route and state through Continue, including a 50-room layout.

**Architecture** — The Table and session retain ownership of mission access, equipment, campaign and travel. A deterministic planner produces a graph and resolves compatible modules into a value record before travel. The destination materializes that record, verifies actual traversal and commits the initial checkpoint before releasing the player. Continue takes the layout and state from the checkpoint through the same admission and world readiness boundaries.

**Stack** — GirlSavior native C++ and saved Unreal Engine 5.9 Release Data Assets and Blueprints, existing expedition shells and dynamic navigation, verified campaign banks, Automation, rendered PIE and cooked Win64 Development.

**Design reviewed** — 2026-12-12. [Generation and branches](../../GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md) · [Relative level and type weights](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomSelection.md#progression-room-count) · [Puzzle and trap pacing](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomSelection.md#puzzle-and-trap-pacing) · [Campfire count](../../GameDesign/Mechanics/Expeditions/SafeRooms.md#campfire-room-count) · [Optional combat rewards](../../GameDesign/Mechanics/Progression/UpgradeLoot.md#dead-end-combat-rewards)

[Roadmap block](../Roadmap/RuntimeExpeditionGeneration.md) · [Current architecture](../Architecture/CampaignAndExpeditions.md) · [Implementation rules](../ImplementationRules.md) · [GS-036](../../OpenItems/GS-036-ExpeditionRoomSelection.md)

## Baseline and scope

Step 33 admitted catalog `Shapes` for new runs and retained old shapes for Continue. It verified a real navigation failure after an otherwise valid layout reached the destination. Steps 34–37 are prerequisites for the accepted mixed-size module library, stage roles and encounter workload. Recheck their evidence and exact accepted lengths before enabling Step 40 or 42. Stage 38 and the save format work can use private fixtures while studying a known baseline. The 50-room GDD example supplies a topology and test witness. Its physical joins, content integration and timings require the checks in this plan. [Step 33 run evidence](../ExpeditionRouteVariety/Execution.md#cooked-gameplay) · [Steps 34–37](../Roadmap/ExpeditionGeneration.md)

| Policy | New departure | Continue |
| --- | --- | --- |
| Authored lesson or story | The existing card rules select the fixed map. Liora's saved introduction condition still controls when generated departures become eligible. | Read the existing authored checkpoint. |
| Existing generated card | Steps 40 and 42 replace the selection of complete `Shapes` with generation only for cards that pass the gate. Preserve each accepted full-path count, total count and compact pocket policy, mission facts, progression, encounter tiers and verified same-card fallback. Table access and repeat modes keep their existing conditions. | Old active `Shape` records still resolve against their recorded compatible catalogs. New records use the runtime itinerary and concrete layout. |
| Opt-in scalable card | Step 41 supplies the long-route rule and content slice. Step 42 enables the dedicated profile after acceptance. Relative hero level and independently ordered type weights set the physical size. Branch, campfire and content counts use that size. The long profile is configured separately from the active short cards. | Load the original route record with all rooms, both branches and their side states. The current level, profile weights and seed are irrelevant to replaying the recorded layout. |

Use the project release and Development gating for fixtures. Engineering switches may force candidates and inject faults. Player acceptance begins from the ordinary Table and both normal Continue buttons. The fixed Liora lesson, legacy active records and fixed test expedition retain their own paths. The current save-bank limits and adapter dependencies must be verified before any 33–50-room candidate can start a playable session. [Authored policy](../StandardExpeditionLaunch/LaunchPolicy.md) · [Legacy replay](../ExpeditionRoomSelection/LaunchAndReplay.md#resolved-layout-record)

## Delivery order

<a id="step-38"></a>

### Step 38 · Deterministic plan and admission

- [ ] Snapshot revisioned input from the verified mission and progression. Add the route planning profile and choose an admitted total and per-path constraints. Pin the relative-level examples and type order in Automation.
- [ ] Produce a linear plan and a fork/merge plan from compatible modules. Emit a complete value result with stable identities and dependency bindings. Use compact Reconnaissance and Liora controls at their accepted stage lengths.
- [ ] Prove independent structural, decision-state reachability and fitting checks. Exercise incompatible seams, wrong target, no retreat, ordering, gate bypass, candidate search exhaustion and stable repeatability with reordered source data.

**Gate** — Both compact profiles produce repeatable valid plans without a complete shape row. Every injected invalidity fails before world travel. Read [Route planning and admission](RoutePlanning.md) and [Verification](Verification.md#native-and-catalog-gates).

<a id="step-39"></a>

### Step 39 · Versioned records and Continue capacity

- [ ] Make a runtime layout record round-trip on the existing bank path. Add named bounds for all coupled collections, topology and encoded size. Keep legacy authored and generated readers and fixtures.
- [ ] Restore a self-contained layout using its existing compatible module assets after profile or planner changes. Reject missing or incompatible dependencies with no change to the verified checkpoint.
- [ ] Exercise full 50-room route, identity and state snapshots before player integration. Test excessive counts and malformed input and a cold load of existing records.

**Gate** — A 50-room candidate round-trips with exact identities, doors, transforms, binding and runtime state. A 51st room is refused and legacy records continue to decode. Read [Checkpoint and Continue](CheckpointAndContinue.md).

<a id="step-40"></a>

### Step 40 · Ordinary Table launch on compact routes

- [ ] Connect the new preparation policy to ordinary new departures. Materialize in the verified shells using the runtime plan projection. Keep the start held until collision, navigable paths, mission actors and the initial checkpoint are ready.
- [ ] Launch Borderland Reconnaissance and post-lesson Liora on the actual Table using Stage 36–37 sizes. Verify both visible policies for Liora, exact Continue from both menus, both retreat paths and objective-state gates. Exercise the same-card fallback and retained preparation choices.

**Gate** — Rendered PIE and cooked Win64 complete the compact pilot. The gameplay and save flows retain the prior final objective and retreat contract. A failed launch or resume has a verified recovery. Read [Launch and readiness](RuntimeLaunch.md) and [Verification](Verification.md#table-and-world-witnesses).

<a id="step-41"></a>

### Step 41 · Long routes and content integration

- [ ] Apply the scalable size, mixed-size fitting, variable fork legs and 1–4 returnable dead ends. Build small and 44–50-room witnesses and verify the accepted thresholds.
- [ ] Resolve mutually compatible side roles before drawing. Support campfire arrays, multiple puzzle instances, a first playable trap slice, and a distinct eligible elite and mini-boss recipe. Prove withdrawal, exact victory state and one-time rewards. Keep remaining trap production in Step 48.
- [ ] Qualify the 50-room shell envelope and cooked dependencies. Compare generation cost, spawn cost, navigation readiness, playability and save cost separately.

**Gate** — A 50-room candidate is playable with the minimum approved content library, including both campfires and representative live puzzle, trap, elite and mini-boss states. A data-only candidate may use additional fixture families to exercise limits. The active catalog retains its existing default sizes. Read [Content profiles](ContentProfiles.md), [Route planning and admission](RoutePlanning.md) and [Verification](Verification.md#long-route-matrix).

<a id="step-42"></a>

### Step 42 · Packaged acceptance and rollout

- [ ] Exercise every current Table card and replay mode with the new planner in its already accepted size policy. Exercise an explicit scalable 50-room profile with a regular departure. Admit only profiles whose actual shipped content passes all checks.
- [ ] Run the complete Automation suite and the documented rendered PIE, packaged cold-Continue, recovery, extraction, defeat and one-time award matrix. Confirm the player can find the fork, merge, two campfires, retreat and finish under the base Torch.
- [ ] Record the enabled profile set, oldest supported witnesses, observed performance and the player's verdict. Retain the legacy compatibility assets and fixtures. Follow step-specific package cleanup after acceptance.

**Gate** — Both Continue buttons restore the exact 50-room route and checkpoint in a fresh packaged process. Current card sizes, access, authored lessons and legacy saves still pass. The long opt-in profile and the ordinary current-card rollout are accepted independently. Read [Verification](Verification.md#rollout-and-closeout).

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
