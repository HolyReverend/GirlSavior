# Step 42 packaged verification and staged rollout

**Current Table policy, 13 December 2026.** [Revision 4 and its evidence](Execution.md#table-generation-revision) supersede the compact rollout and fixture-only size restrictions in this stage plan. All generated cards use level-scaled maps and one to four detours that the player may skip on fresh departure. Procedural checkpoints keep their original profile. [Active catalog ownership](../Architecture/EntryPoints.md#table-catalogs) supersedes references to prebuilt catalogs and comparison tests in the original stage plan.

[Roadmap](../Roadmap/RuntimeExpeditionGeneration.md#step-42) · [Block plan](ImplementationPlan.md) · [Rollout matrix](Verification.md#rollout-and-closeout)

## Original staged rollout criteria

Begin at `d1d86c3` with the Step 38–41 working changes and existing unrelated edits. The goal of the block is to generate a playable expedition at departure and reopen the same saved route and progress from either Continue entry, including routes with 50 physical rooms. Step 38 supplied deterministic planning and admission. Step 39 established the v11 route and campaign schema 20, including 32-, 33- and 50-room data witnesses. Step 40 proved ordinary compact Reconnaissance and post-lesson Liora. Step 41 qualified the saved-module fit at 50 and standalone collision for Betraying Floor. The complete long world, side puzzles, two placed campfires, trap reward and approved temporary Stonebreaker mini-boss still need live integration. [Step 41 evidence](Execution.md#step-41--2026-12-12) · [Reference layout](../../GameDesign/Mechanics/Expeditions/Examples/ProceduralRoutes.md#пример-на-50-комнат)

Require independent qualification of the long validation profile and of each ordinary card policy. A geometry, package, codec or fixture pass is evidence only for the boundary it exercises. Retain the current supported route for a card until its equivalent normal new departure, extraction, fallback and cold Continue pass with real mission content. Copy only test saves and retain input and output hashes and generation numbers.

## Delivery order

| Pass | Implementation and owner | Acceptance |
| --- | --- | --- |
| 1. Release inventory | Read the saved Camp mission definitions, active catalogs, Development cook settings and exact variant and shell paths. Use the existing `TryPrepareGeneratedExpeditionLaunch` and `TryPrepareGeneratedCheckpointLaunch` boundaries and the Step 40 and 41 evidence. Write the verdict by card and replay mode in `Execution.md`. | Record the current and intended planner, exact supported lengths, expedition type, entry conditions, fallback and legacy replay owner. List the blockers before exposing any additional policy. |
| 2. Cooked capacity and compatibility | Add a Development-only capacity probe at the runtime save boundary, with independent write and cold read process modes and isolated output directories. Reuse the Step 39 fixtures and the real bounded campaign codec and replay API. Exercise 32, 33 and 50, refusal at 51, and incompatible dependency recovery. Pair with a retained v10 witness. Keep the fixture witness separate from real Table and Continue verification. | Writers commit valid fixture banks and readback verifies concrete layouts, state, marker and immutable identities in a fresh packaged process. Failed reads leave bytes unchanged and a compatible retry recovers. No probe runs on an ordinary campaign. |
| 3. Current compact cards | Validate the actual active profile in Win64 Development for Liora, both Gathering regions, both weapon searches, Hunt and Recon. Include weapon-owned Gathering for both locations. Reuse the exact current saved definitions, entry points and objective probes. Add narrowly scoped wiring when both source content and the full player-flow contract are qualified. | Do not widen default sizes. Save a live checkpoint, restart, compare layout and behavior, and verify mission completion and early retreat where applicable. Keep authored lesson, fixed test mission, weapon replay and fallback state separately visible. |
| 4. Live scalable boundary | Mount the 50-room plan using the cooked room Blueprints and probe their floor support and preliminary capsule clearance at each active passage. Then connect the qualified Step 41 profile through a real Table departure in isolated Development profiles at 32, 33 and 50. Use existing travel, navigation, checkpoint and restore gates. Place both campfires and real side payloads under the same authoritative route and loot state. Measure fit, spawn, nav, first write and cold load independently. | Record the 50-room 19/23 paths and all four spurs. Traverse both branches, return from a far spur, trigger and restore representative payloads, and settle exactly once. Cold-replay each real checkpoint via both menus from equivalent copies and verify geometry, gates, sources, bag and rewards. Validate under the base Torch and exercise an unavailable cooked dependency. |
| 5. Rollout and acceptance | Restrict production dispatch to qualified catalog identities and original budgets. Preserve historical route and dependency lookup. Run full Automation, relevant rendered PIE and cooked Win64, and review normal player acceptance separately. | All required cases pass on the same nominated build. Report technical and player verdicts independently. Keep the Step 42 build until acceptance, then apply the project's normal retention policy. |

## Cards and distinct entry cases

| Saved card policy | Witnesses |
| --- | --- |
| Liora Rescue | Fresh authored lesson, short and long generated compact paths, correct fallback by puzzle requirement, cold entry and objective checkpoint. Verify two exits and a single rescue receipt. |
| Starting and Borderland Gathering | Region access, first and shared target caches, correct awards, early withdrawal and verified objective completion. Validate the existing optional ring condition where supported. |
| Shotgun and rifle search | Required clear, correct weapon and independent objective gate, final settlement and ownership reflected at the Table. Verify authored recovery for each policy. |
| Shotgun and rifle owned-location Gathering | Existing replay unlock and resource objective, weapon pickup suppressed, correct carried loot and later Continue. |
| Stonebreaker Hunt | Reserved marked target, defeat checkpoint, opened final gate and one-time awards. The qualified temporary optional mini-boss uses a different source and does not complete Hunt. |
| Borderland Reconnaissance | Table II access, both landmarks in order, early exit without map, and final delivery unlocking the region. |
| Scalable opt-in | Compare 32/33/50 live records and the legacy control. The separate geometry and bank fixture checks may run while end-to-end content qualification is open. |

## Integration needed for release

1. Connect the long content profile to an explicit Development validation choice in `TryPrepareGeneratedExpeditionLaunch`. Bind the exact destination shell and its saved catalog. Fit the profile across the shell's full dynamic Recast bounds and hold input until the live materializer verifies geometry, doors, navigation and both exits. Give 32, 33 and 50 distinct frozen witnesses with the same campaign-facing launch and checkpoint flow.
2. Extend `FGirlSaviorExpeditionLayoutMaterializer` and its live owners to bind both hearths, the side encounters, puzzle state and the trap reward. Match each persisted source, gate, trigger, reward and marker to one actor. Teach `TryPrepareGeneratedCheckpointLaunch` to reopen the admitted long layout and content by its saved profile and dependency identities. The compact compatibility checks stay in the compact reader. Use the existing verified first-write gate before enabling departure and the read-only verified-arrival gate for Continue. [Destination readiness](RuntimeLaunch.md#destination-readiness) · [Checkpoint contract](CheckpointAndContinue.md)
3. Give Gathering, weapon search and Hunt native mission bindings before allowing their runtime profiles. Use their frozen roles and source IDs for target caches, weapon introduction and required clear, and the Hunt target and gate. Resolve weapon ownership and replay mode before selecting the runtime recipe. Keep the existing size selectors and per-card fallback semantics. Check gate progression and both Continue actions with each mission's physical actors before adding its catalog to the runtime allowlist. [Current dispatch and mission validation](../../../GirlSavior/Source/GirlSavior/Expeditions/Rooms/GirlSaviorGeneratedExpeditionLaunch.cpp#L1555)

## Reproduce the isolated capacity check

Run the archived inner `GirlSavior/Binaries/Win64/GirlSavior.exe` from a Development package. Choose a new absolute `-UserDir` whose leaf starts with `GS42Capacity-`. Use `-GS42CapacityProbe=Write -GS42CapacityRooms=32` to create `GS42Capacity/Rooms-32.bank`. Copy that fixture file to the same subpath in a different dedicated user directory, then run `-GS42CapacityProbe=Read -GS42CapacityRooms=32` against the copy. Repeat for 33 and 50. Add `-GS42CapacityInvalidDependency` to the 50-room reader for the incompatible geometry signature and retry case. The expected marker is `GS42_CAPACITY_PASS`. A 51-room case must emit the same marker with `admitted=0 bankAbsent=1`. Keep the old v10 control in the actual game Continue matrix.

The probe builds its comparison data from the shared Step 39 fixture and uses the real campaign codec and detached route restore. `-GirlSaviorLongGeometryWitness` separately spawns the saved room Blueprints, checks floor support near each seam and at its landings, and sweeps a hero capsule through the planned passage. The mount is isolated from campaign travel and does not add gate inserts, wall caps, navigation or expedition payloads.

## Evidence and fault handling

- Start from regular saved Camp data or the actual Main Menu as specified. Use distinct `UserDir` directories for each process, hash source saves before and after, and preserve build fingerprints, version fields, exit codes and runtime markers. Record a case as blocked or not run when its owning launch or playable payload is absent.
- Watchdog and first-write failures reuse existing held state. A read-only resume must keep both banks unchanged before advancement. Terminal, consumed and fallback receipts remain owned by their original policy. Keep base Torch readability and target hardware performance separate from small automation timings.
- Store outputs under `GirlSavior/Saved/RuntimeExpeditionGeneration/42/`. Only after recorded player acceptance remove step-specific builds and intermediates following the [cleanup rule](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance).

## Required skills

- `stage-orchestrator`, `girlsavior-expedition-content-validation` and `girlsavior-expedition-world-assembly` for scope, saved dependencies and held admission.
- `ue-serialization-savegames`, `ue-run-tests` and `ue5-performance-packaging` for actual banks, historical compatibility and Win64 witnesses.
- `ue-pie-python` and `girlsavior-expedition-pacing` for rendered play, early and final traversal and base Torch acceptance.

<a id="playtest-corrections"></a>

## Revision 2 playtest corrections

The player confirmed that expeditions assembled and reported incorrect small-room counts and return-point placement. `Package04` dispatched normal runtime recipes only for post-lesson Liora and Reconnaissance. Gathering, Hunt and weapon locations selected complete catalog shapes. The correction requires new ordinary departures to use runtime recipes for all seven cards. A rejected candidate uses the existing safe launch rejection. Authored campaign lessons and fixed missions retain their authored policies. Continue reads already committed routes by their original format.

- Account for small rooms against the existing rounded path and map budgets. Put the early and final returns in 12 × 12 m rooms within the small-room quota. Use physically quiet full-size rooms where the existing payloads need space, and keep the early exit before the split and the final exit after the goal. Preserve the active card size ranges and the already qualified optional content obligations.
- Fit and resolve the current mission and payload roles at departure using admitted saved module assets. The runtime adapter owns the Gathering cache IDs, the marked Hunt arena, the required weapon fight and pickup, the ordered Recon landmarks, and the Liora lesson and rescue roles. The weapon clear gate and pickup objective are distinct.
- Preserve v10 compatibility and the original v11 compact recipes for Continue. Admit the updated profiles by trusted catalog and saved semantics. Check the current versioned route and both Continue entry points on new runs.
- Verify all ordinary saved cards and both weapon replay modes against physical dimensions, recorded routes and real gameplay. Exercise return, goal-gated access, shell collision and nav, and failure before campaign publication. [Room and return counts](../../GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md#room-budget) · [Return rules](../../GameDesign/Mechanics/Expeditions/ExpeditionReturn.md)

## Current generation design correction

The expedition design index points to the generation-at-departure rules and their 18- and 50-room examples. The earlier 1.5 multiplier defined room insertions for steps 34–36. Applying it as a new-plan footprint quota constrained the generator to the previous design. The current design fixes the selected number of unique physical rooms and the allowed complete path lengths, then fits footprints to room roles, joins and navigation. Both return rooms use 12 × 12 m modules. [Design index](../../GameDesign/Mechanics/Expeditions/README.md) · [Generation rules](../../GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md#room-budget) · [Reference routes](../../GameDesign/Mechanics/Expeditions/Examples/ProceduralRoutes.md)

Baseline `d1d86c3` includes the existing working changes and the tested compact revision 2 package. Keep the approved ordinary-card physical ranges and compact pocket admission. New compact departures choose the footprint of neutral passages as part of placement. A candidate and its reserve use the same path and map counts. Preserve each mission role, required facility space and exact legacy replay. Record a new profile revision for the changed placement policy and verify prior v11 revisions from unchanged banks.

| Pass | Output | Verification |
| --- | --- | --- |
| 1. Correct ordinary admission | Replace the footprint quota with an invariant on the two small returns, and select neutral passage sizes from a bounded set of compatible module variants. Express ordinary path and map counts directly as card constraints. | Verify different small-room counts in routes of the same size, actual return actor footprints, both paths, objective gates and exact cold replay. |
| 2. Fit the reference layouts | Exercise the 18-room map with two 13-room paths and a three-room spur, and the 50-room map with 19- and 23-room paths and spurs of 5, 6, 5 and 6. Keep the hearth sites on shared sections and fit small return modules in both layouts. | Run native fit and cooked collision and report the scope of each check. |
| 3. Complete the live scalable profile | Drive target size from the permanent hero level and type. Materialize the correct number of hearths, qualified side puzzles, traps and one-shot combat rewards inside the same shell and save transaction. Enable the separate Development Table entry after its content and navigation pass admission. | Use the live Table and both Continue entry points at 32, 33 and 50. Traverse exits and a far spur, compare saved gameplay state and verify one-time rewards. |
| 4. Verify and hand off | Rebuild Editor and Win64, replay the compact and historical regression matrix and point the manual launcher at the verified build. | Distinguish the working ordinary cards, reference geometry fit and complete scalable gameplay in the execution record. |
