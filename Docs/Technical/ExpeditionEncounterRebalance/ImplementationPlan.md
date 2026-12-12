# Step 37 · Expedition encounter and workload rebalance

Give ordinary fights in generated expeditions enough enemies to make a 24 m hall feel occupied. Raise the required workload on comparable complete combat paths, with a readable approach and an open retreat. Assign one ordered roster of three or four in ordinary halls and five or six in reinforced halls. Release as many as currently fit and keep the remainder for that hall.

The [roadmap scope](../Roadmap/ExpeditionGeneration.md#step-37), [workload and room allocation](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomSelection.md#вес-наполнения), [encounter rules](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomTuning.md#обычные-боевые-комнаты) and [spawn rules](../../GameDesign/Mechanics/Encounters/EnemyWaves.md#когда-приходит-группа) were checked on 2026-12-12. Baseline is UE 5.9 Release, project revision `9f0f983`, accepted Step 36 geometry and accepted Step 35 geometry for Liora. The earlier GDD workload update is recorded at `c668b15`. [Step 36 player acceptance and controls](../ExpeditionRoomFormation/Execution.md#player-acceptance)

## Scope and dependencies

- Pilot on a generated Liora departure after the saved teaching milestone. Roll out to both Gathering regions, both weapon searches and their two resource replays, Stonebreaker Hunt and Borderland Reconnaissance. There are seven generated catalogs serving nine Table modes.
- Keep the base and physical lengths, route forks, checkpoint seams, mission objectives, holds, gates, settlements and same-mission authored fallbacks. Preserve the authored teaching route and the special profiles for first encounters, placed mission defenders, the Hunt target and Liora's altar phases. Continue historical authored and generated runs with their saved payloads.
- Reserve the existing verified puzzle encounters in compatible places and score them once. Validate admission and scoring for traps and mixed recipes when supplied. The shipped Step 37 pool has no repeatable trap recipe. Its first verified recipe is Step 41. Steps 38–42 own runtime route topology and scalable layouts. This step uses the current geometry and assets.

## Ownership and delivery order

The Table's existing launch resolver owns fresh catalog admission. The layout planner owns selected content. The materializer owns the physical approaches and live room bindings. The encounter owns reservation, commit and cleanup. The waypoint and combat checkpoint codecs own durable state. The evidence pass compares the existing and new policies using the same fixtures.

| Pass | Deliverable | Gate |
| --- | --- | --- |
| A · Native group lifecycle | Add safe batch reservation, placement matching and commit. Track pending and already spawned members across checkpoint versions. [Group lifecycle and Continue](GroupLifecycle.md) | Editor target compiles. Batch policy, rollback, cold record round-trip and legacy focused regressions pass before asset activation. |
| B · Planner and Liora pilot | Add fresh finite-group variants, deterministic room recipes and expanded approaches to a new Liora catalog. Author/read back the saved dependencies and wire the ordinary generated launch. [Catalogs, selection and approaches](CatalogsAndApproaches.md) | Pinned Liora routes admit with valid banks and a larger assigned combat load. The frozen old record continues. Render a complete reinforced group, a closed mission gate and retreat. Verify the five-member case and both cold wave-save boundaries in the integrated matrix. |
| C · Table rollout | Author the six remaining catalogs against the Step 36 controls. Exercise both weapon modes. Verify eligibility, openings, profile binding, awards and fallbacks with the same validators. [Catalogs and activation](CatalogsAndApproaches.md#editor-authoring-and-activation) | Each fresh generated mode resolves its own catalog with saved references. All control geometries, recipe tier boundaries and legacy replays pass. |
| D · Balance and acceptance | Run full Automation, rendered PIE and cooked Win64 Development using paired early, full and optional controls. Measure workload, timing and rewards and prepare isolated player checks. [Workload and verification](WorkloadAndVerification.md) | All applicable full paths gain required workload. Pending and committed groups survive Continue, a two-place limit delivers a six-member roster in batches, and missions retain their completion and retreat. Record player verdict and clean test builds. |

Freeze baseline evidence during A–B using the retained Step 36 build and recorded banks. Keep implementation and test status in [Execution](Execution.md). Record remaining results in [GS-013](../../OpenItems/GS-013-EnemyWavePressure.md), [GS-036](../../OpenItems/GS-036-ExpeditionRoomSelection.md), [GS-006](../../OpenItems/GS-006-ExpeditionPacing.md), [GS-022](../../OpenItems/GS-022-SaveProgressPlaytest.md) and [GS-037](../../OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md) as relevant.

## Required skills

Use `stage-orchestrator` for delivery and checkpoints, `girlsavior-encounter-design` for recipe pressure, `girlsavior-expedition-pacing` for paired route measurements, `girlsavior-expedition-content-validation` and `girlsavior-expedition-world-assembly` for saved layouts and geometry, `ue-serialization-savegames` for replay, and `ue-run-tests`, `ue-pie-python` and `ue5-performance-packaging` for acceptance.
