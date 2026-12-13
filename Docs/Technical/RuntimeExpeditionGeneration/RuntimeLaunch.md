# Launch, world assembly and readiness

**Current Table policy, 13 December 2026.** [Revision 4 and its evidence](Execution.md#table-generation-revision) supersede the compact rollout and fixture-only size restrictions in this stage plan. All generated cards use level-scaled maps and one to four detours that the player may skip on fresh departure. Saved layouts keep their original profile.

[Step 40](ImplementationPlan.md#step-40) · [Step 41](ImplementationPlan.md#step-41) · [Checkpoint contract](CheckpointAndContinue.md)

## Table and session ownership

| Existing owner | Proposed change |
| --- | --- |
| `GirlSavior/Source/GirlSavior/Camp/GirlSaviorExpeditionTable.cpp` and the Camp controller | Keep the current preparation, eligibility and loadout snapshot. Display normal setup feedback while the session owns the request. Reuse the current localized failure and recovery flow. No new player choice is needed just to select the algorithm. |
| `Expeditions/GirlSaviorExpeditionDefinition.*`, `GirlSaviorExpeditionSessionSubsystem.*` | Add an optional runtime profile reference and an explicit launch policy for eligible cards. The session accepts one trusted request, owns its world, campaign, run and generation, and is the only service that arms travel. |
| `Expeditions/Rooms/GirlSaviorGeneratedExpeditionLaunch.*` | Prepare the runtime plan for each ordinary generated departure. Pass the card profile to the planner, preflight the concrete plan's module and mission bindings, and prepare the actual `FGirlSaviorExpeditionLaunch`. Resume dispatches by saved record version. |
| `Expeditions/Rooms/GirlSaviorExpeditionLayoutMaterializer.*`, `Encounters/GirlSaviorCombatEncounter.*`, `Expeditions/GirlSaviorExpeditionRoute.*` | Build from the common resolved view, register actors and markers, poll readiness and apply mutable state. Reuse the existing spawn, route claim, wave scheduler, Continue and recovery lifecycle. |

### New departure

1. In `UGirlSaviorExpeditionSessionSubsystem::RequestLaunch`, resolve campaign and card identity and validate region, objective availability, lesson, hero/support equipment and current save state using the existing path. Settle stale or uncertain campaign writes as that path requires. Liora's committed teaching conditions still precede the generated choice. Resolve the weapon-location mode before picking a profile. No mode or reward change occurs while travel is pending. [Current Table call chain](../../../GirlSavior/Source/GirlSavior/Expeditions/GirlSaviorExpeditionSessionSubsystem.cpp#L871)
2. Call `TryPrepareRuntimeTableDeparture` for eligible cards. Validate the catalog and profile, construct the immutable request, check module references and readiness metadata, and run exact mission binding preflight. Use the existing `CanOpenMap` destination check before arming travel. Candidate search can use a runtime placement reserve with the same room budget. If all runtime placements fail, keep the same card and preparation selections open, display the error and preserve campaign saves. The authored lesson and fixed missions are resolved by their own policy before runtime preparation.
3. Keep the resolved route owned by the session across travel. Match the destination map, current world, RunId, trusted player and campaign again at claim. Do not retain actor references across worlds. If planning is moved off the game thread after profiling, submit immutable copied values, cancel on world/campaign invalidation, and post exactly one result through the same admission checks. Game-thread loading, spawning, actor access and bank publication remain with their current owners.

### Continue

Main Menu and Table both enter `UGirlSaviorExpeditionSessionSubsystem::RequestResume`. They pass the selected active checkpoint identity through the existing read path. `TryPrepareGeneratedCheckpointLaunch` dispatches from the saved representation and runs exact verification of the record, current compatible references and destination. Use the frozen route even if new departures now use a different profile or another policy. Resume never selects new geometry or an authored rescue map. Continue is unavailable with a localized reason where a required historical dependency is unavailable. Its verified save remains intact. [Resume call chain](../../../GirlSavior/Source/GirlSavior/Expeditions/GirlSaviorExpeditionSessionSubsystem.cpp#L974) · [Checkpoint contract](CheckpointAndContinue.md#publication-and-recovery)

## Materialize the admitted world

1. Use the existing resident shell and hold area. Compact pilots start from `/Game/Maps/TestMaps/ReconnaissanceBorderlandGenerated` and `/Game/Maps/TestMaps/RescueLioraGenerated`, provided the accepted Step 36–37 catalog still points to them. Pin the saved catalog, shell and module dependencies before work. Preserve the existing shell-to-catalog identity checks or extend the binding to explicitly accept a matching trusted runtime profile sharing that catalog. Avoid broad acceptance of any catalog path. Keep historical shells and archived active save dependencies available. [Reconnaissance shell](../GeneratedReconnaissance/RoomsAndAuthoring.md) · [Current shell guard](../../../GirlSavior/Source/GirlSavior/Encounters/GirlSaviorCombatEncounter.cpp#L128)
2. Drive `FGirlSaviorExpeditionLayoutMaterializer::Begin`, `Build` and `Poll` from the exact layout. Replace active runtime dependence on shape-based fork/merge and weapon supply discovery with a common projection of recorded room roles and IDs. Keep legacy projection equivalent. Spawn uniquely identified module instances, insert actors and caps, bind destination mission actors once, then bind navigation cues and camera data. The materializer has several current Shape lookups and a singular puzzle placement path. Add the multi-instance variant with incremental fail-cleanup in Step 41. [Existing materializer](../../../GirlSavior/Source/GirlSavior/Expeditions/Rooms/GirlSaviorExpeditionLayoutMaterializer.cpp#L245)
3. On the first long pilot author a bounded compatible shell for the selected module envelopes. Document its walkable bounds and every permitted rotation/placement. Cover the occupied footprints and all active seams and required entry/goal/retreat markers with dynamic navigation. Read back the saved shell and cook inventory. Keep the existing single resident world for the witness. Measure actual memory, nav readiness and frame timings before considering streaming or placement batching in the same project.

<a id="destination-readiness"></a>

## Destination readiness

Keep input, encounter start and wave scheduling held through setup. The current encounter polls generated readiness and has a 10-second destination watchdog. Measure current and new pilots separately before changing any timeout. An explicit rejected invariant exits through recovery. Only dependent navigation readiness and world registration can remain pending within the approved watchdog.

| Check in destination | Required witness |
| --- | --- |
| Actor and source bindings | Exact room/tag IDs, compatible actor classes, source and payload registrations, two-way openings, gates, exits, spawn points, camera bounds and campfire slots. Required sources appear once. Rebuild the saved defender set before activation. |
| Geometry | Sweep the hero capsule at the real first or restored marker and both sides of each applicable threshold. Probe floor continuity and wall caps. Check the gate sweep and clearance. Navigation queries alone are insufficient to establish physical passage. |
| Navigation and doors | Wait for dynamic tile updates and validate the door state the player will actually enter. With objective access closed, assert the physical retreat routes from both legs, accessible dead ends and relevant objective space, and verify that the final gate blocks its path. On a completed Continue, verify the recorded open route and marker access. Check approved reinforcement approaches for the admitted phase. Exercise door transitions and both physical states in gameplay after releasing input. [Played door-state matrix](Verification.md#long-route-matrix) |
| Resume | Validate both initial entry and the saved checkpoint arrival marker. Stage saved gates, visits, objective, enemy, trap, campfire and reward state and check the resulting loaded-world paths before unholding play. Do not reset a decided puzzle, enemy or reward merely to match the initial map. |

Reject a stale acknowledgement by checking RunId, world and pending state. Once the live world is ready, use the existing `AcknowledgeGeneratedLayout` and initial checkpoint commit gates. Fresh departures publish and release only after successful verification of the initial bank write. Continue reapplies the verified checkpoint and releases after verified arrival without a new departure write. [Existing pending readiness](../../../GirlSavior/Source/GirlSavior/Encounters/GirlSaviorCombatEncounter.cpp#L151) · [Legacy recovery](../Architecture/CampaignAndExpeditions.md#camp-launch-and-travel-recovery)

On setup failure or watchdog expiry, remove partial room and payload actors, nav registrations and callback/timer ownership. Restore input through the existing safe recovery path. Blocking travel from the destination does not authorize an automatic reload with changed layout. Diagnostic phase, stable room/link, RunId, map and reason go to the log. Return player-visible errors through the current localized UI. A missing map or preflight rejection leaves the player at the Table or menu. A post-travel failure offers the existing route back to Camp, with the old save preserved.

When a generated layout crosses into the live checkpoint flow, use its admitted entry marker identifier in the runtime marker registry. The fixed route's `Start` slot and the generated `Start.SafePocket` marker have separate identities. Use the same class defaults for the bank's room geometry signature and dependency readback. Route capture owns the checkpoint version. Subsequent capture passes for combat, equipment and upgrades preserve it. Check the first bank write on a rendered departure and immediately run cold Continue on a copied bank to exercise these boundaries before room-entry progression.

## Verification handoff

Hold an ordinary compact ready success and two controlled failures in the same packaged matrix. Inject a missing door/nav witness after a successful preflight, and a failed initial save after geometry is ready. Both retain held gameplay and no new active run until verified success. Show a fresh retry yields one valid checkpoint and geometry history update. For Continue, compare reconstructed room/edge IDs and transforms against the bank before allowing input. [Scenario matrix](Verification.md#table-and-world-witnesses)

## Required skills

- `ue-gameplay-framework` and `ue-data-assets-tables` for session ownership, launch policy and saved shell wiring.
- `girlsavior-expedition-world-assembly`, `ue-ai-navigation` and `ue-physics-collision` for fitting, gate states and real traversability.
- `girlsavior-expedition-content-validation`, `ue-pie-python`, `ue-run-tests` and `ue5-performance-packaging` for rendered witnesses, cooked dependencies and regressions.
