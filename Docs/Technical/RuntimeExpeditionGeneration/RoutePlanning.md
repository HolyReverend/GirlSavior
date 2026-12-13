# Route planning and admission

**Current Table policy, 13 December 2026.** [Revision 4 and its evidence](Execution.md#table-generation-revision) supersede the compact rollout and fixture-only size restrictions in this stage plan. All generated cards use level-scaled maps and one to four detours that the player may skip on fresh departure. Saved layouts keep their original profile.

[Step 38](ImplementationPlan.md#step-38) · [Step 41 extension](ImplementationPlan.md#step-41) · [GDD generation rules](../../GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md)

## Native ownership and interface

The planner uses `FGirlSaviorRuntimeExpeditionRequest`, `FGirlSaviorRuntimeExpeditionContent` and `FGirlSaviorRuntimeExpeditionPlan` in [GirlSaviorRuntimeExpeditionPlanner.h](../../../GirlSavior/Source/GirlSavior/Expeditions/Rooms/GirlSaviorRuntimeExpeditionPlanner.h). The request owns the native versioned profile. The content snapshot owns the compatible catalog and insert identities, shell bounds, opening rules and approved room payloads. The plan carries the original request's budget and seed, two explicit itineraries, visit and source bindings, final gate, and concrete room, link and wall cap records. `TryBuildRuntimeExpeditionPlan` composes and fits a private candidate. `ValidateRuntimeExpeditionPlan` checks that value independently against compatible content. [Step 38 delivery](Step38.md)

## Source responsibilities

Use the existing `GirlSavior/Source/GirlSavior/Expeditions/Rooms/` module for the following files. Existing room descriptors, `FGirlSaviorExpeditionAssemblyRequest`, `FGirlSaviorResolvedExpeditionLayout`, connection fit and layout diagnostics are the starting point. The old shape-based planner selected `Shapes` before fitting and validated the resolved record against that choice. Historical readers still use the recorded shape dependencies. The runtime Table path fits a newly composed route. [Existing planner API](../../../GirlSavior/Source/GirlSavior/Expeditions/Rooms/GirlSaviorExpeditionLayoutPlanner.h) · [Legacy replay validation](../../../GirlSavior/Source/GirlSavior/Expeditions/Rooms/GirlSaviorExpeditionLayoutPlanner.cpp#L989)

| File in `Expeditions/Rooms/` | Responsibility |
| --- | --- |
| `GirlSaviorGeneratedExpeditionLaunch.*` | Resolve the trusted mission, Table profile, room-size envelope and compatible catalog before passing the immutable request to native planning. |
| `GirlSaviorRuntimeExpeditionPlanner.*`, `GirlSaviorRuntimeExpeditionFit.*`, `GirlSaviorRuntimeExpeditionAdmission.*` | Compose a linear or split itinerary, fit concrete modules and admit a runtime plan. Extend the itinerary with separately enumerated returnable branches for the long profile. Keep the topology and world materialization in separate layers. |
| Existing `GirlSaviorExpeditionLayoutPlanner.*`, `GirlSaviorExpeditionAssemblyGraph.*`, `GirlSaviorRoomConnectionValidation.*`, `GirlSaviorExpeditionRouteGeometry.*` | Reuse the resolved module/connection structures, extract shared checks where both formats need them and preserve the legacy Shape validator. Geometry comparison reads the common itinerary projection. |
| `GirlSavior/Source/GirlSavior/Tests/RuntimeExpeditionPlannerTests.cpp` and `RuntimeExpeditionRouteSizeTests.cpp` | Check pure input, topology, fit, admission and seeded determinism under `GirlSavior.ExpeditionRuntimeGeneration`. Reuse the earlier legacy tests as controls. |

The runtime plan crosses the next two boundaries as a resolved value. The bank reader owns format and historical compatibility. The launch adapter resolves trusted authored assets and policy, builds the snapshot and owns admission to the destination world. [Record boundary](CheckpointAndContinue.md) · [Content bindings](ContentProfiles.md)

## Fix the target before placing the map

1. Use the verified launch request for region, mission, objective, weapon ownership, committed introductions, requested personal objective and equipment facts. Get the first and maximal hero level from progression settings. Consume the campaign inputs already held by the session. Avoid using player-visible or mutable late world state to decide size.
2. Select the budget using the normalized permanent hero level squared, type rank and room ceilings. Use exact rational or checked bounded integer arithmetic until each half-up rounding boundary. Handle a single level, a single feasible size, a gap in supported sizes, and the maximum-only last size explicitly. The combat budget stays on the `FGirlSaviorExpeditionLaunchBudget` path. [Rounding lesson](../Lessons/PresentationAndSelection.md#discrete-thresholds-and-room-eligibility)
3. Use the selected physical size `T` to choose 1/2/3/4 dead ends at 20/21, 30/31 and 40/41 in the Table profile. Reserve the minimum branch depth from the owning GDD and all mandatory main roles before distributing spare rooms. A qualified profile can skip a size with insufficient main-route space. Compute campfire and challenge budgets against the accepted total, which must equal the selected total for a runtime-generated candidate. At 36/37 the second campfire changes; the future 51/52 tier remains a design calculator test, while current layout admission rejects 51 physical rooms.
4. Build the route as a canonical list of shared prefix, quiet leg, risk leg and shared suffix with fork and merge each represented once. A linear route uses a single ordered list. Dead ends each have a tagged host and an ordered chain, with exactly one end. Attach them after early extraction at eligible forward nodes before the protected goal approach. Reserve no shared objectives, locks or exits behind their optional content. Store room and source identities distinct from template identities so two placements of one Blueprint remain distinct.
5. On the large witness admit meaningful asymmetry. The two legs in a 44–50-room asymmetric profile depart the same fork, contain disjoint room IDs and meet at the same merge. Reserve two to four additional physical rooms on the risk leg when this profile requires it. Count any risk-leg dead ends in the total side budget. The merge retains a quiet common approach. Preserve each legit teaching sequence and the GDD's quiet-route rules. [Asymmetric routes and worked witness](../../GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md#asymmetric-routes)

## Fit and resolve

1. Sort descriptors and candidate anchors by stable IDs before draws. Allocate separate deterministic streams for geometry, payload, optional branch type, combat subtype and future dressing. The generator and profile revisions plus the immutable input identify a reproduction attempt. Store the chosen concrete result for replay. Select side payload roles using [the eligibility and odds policy](ContentProfiles.md#role-assignment) before final fitting. Geometry retry carries the chosen role allocation forward on the same departure candidate.
2. Reserve footprint and connections for the fixed goal, start, exits, fork, merge, rare end rooms and protected egress. Fit through the shared room standard using actual bounds, rotations and compatible centered threshold data. Grow both legs within disjoint free space with their other ends aligned to the intended merge. Fit each dead-end chain into a region freed for its whole length. The 50-room diagram is a slot/connection witness. Mixed dimensions, permitted turns and unlinked wall treatment come from saved descriptors and the accepted Step 34–36 standard.
3. Fit the restrictive slots first with stable tie breaks. Keep one occupied-footprint model and restore every placement, seam and constraint on backtracking. Compare full transformed footprints and every shared active-opening pair. Require an authored wall cap or permitted insert for every declared opening. Do not treat adjacent footprints as a doorway unless a connection is in the resolved topology. Filter payloads against the actual entrance, egress, exclusion areas and encounter approaches.
4. Keep deterministic attempt and placement limits. Use the current 8-attempt and 256-placement values as the compact control. Measure long-profile search and set its finite counters from the accepted witness in Step 41. Keep an independent session watchdog for setup and log when it fires. The accepted result is determined by deterministic limits; a watchdog cancellation is a failed attempt to start the session. A simpler generated candidate may allocate straighter compatible legs and keep the mission, selected counts and requirements. Fall back or return to preparation through the session instead of publishing a partial plan.
5. Compare valid candidates to the last admitted course on the same card and region. Align the start and first passage and compare actual full courses and the opening through the early rooms. Prefer a different course with an early change, then a different course, then a valid repeat. Preserve the existing history transaction and skip history updates in Continue, authored lesson and failed departure. Record each comparison, stale data and budget rejection distinctly. [Catalog-era comparison baseline](../../../Archive/OldDocs/Expeditions/ShapeCatalog/ExpeditionRouteVariety/SelectionAndPersistence.md#geometry-comparison)

<a id="route-admission"></a>

## Route admission

Have the validator walk the resolved value graph through the following checks after search and again when restoring a runtime record. Reject the first hard violation with its phase, room ID and connection when applicable.

| Check | Expected result |
| --- | --- |
| Counts and identity | One start and one of each extraction, actual physical count equals the target and is at most 50, each full path matches policy, IDs and opening endpoints are unique in their scopes. Every room and connection belongs to exactly the required itinerary. Reject any unknown or self-connected endpoint. |
| Physical constraints | Compatible opposite thresholds, actual transforms and bounds inside the accepted shell envelope, no overlaps, one shared insert per connection and the required wall caps. All required markers and payloads exist in metadata, with matching region, role and available cooked dependencies. |
| Progression | Both full routes preserve the same objective and required order. Remove each protected milestone in turn and check that later stages cannot be reached by bypassing it. Use both authored opening directions when computing traversability. |
| Pre-objective retreat | Every reachable leg and returnable dead end, including an active goal when allowed, has a path from the actual side back to the early exit while final access is closed. The final exit is unreachable. At a blocking puzzle phase the puzzle and retreat remain available, with no route around the lock to the protected goal. |
| Post-objective exit | Only the intended transition makes the final path reachable. Completing the objective still works after deleting all optional dead-end rooms from the graph. Every side chain attaches exactly once, is acyclic and has an endpoint of degree one. |
| Content eligibility | Validate protected starts, campfires, mandatory IDs, independent puzzle and mission gates, uniqueness, spacing, side budgets and wave approach eligibility. Fix the gate transition roles in the plan with a distinct ID for each gate and each master source. |

Retain a minimal malformed witness for each rejection. Report the first failing layer in this order: invalid profile, invalid route graph, geometry or dependency mismatch, gameplay-state reachability, then destination world readiness. The graph proof is independent of Recast and pawn sweep checks. [Destination proof](RuntimeLaunch.md#destination-readiness) · [Checks and scenarios](Verification.md#native-and-catalog-gates)

## Required skills

- `ue-procedural-generation` for deterministic planning and bounded draws.
- `ue-data-assets-tables` for profiles, stable IDs and compatible content references.
- `girlsavior-expedition-world-assembly`, `girlsavior-expedition-content-validation` and `level-design` for fitting, branch contracts and saved content evidence.
- `ue-run-tests` for focused native controls and regressions.
