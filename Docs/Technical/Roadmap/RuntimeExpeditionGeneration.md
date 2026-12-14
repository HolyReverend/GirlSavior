# Runtime expedition generation

Original scope and evidence for [accepted steps 38–42](PlayableBaseline.md#step-38). The player accepted the whole block on 2026-12-13. [Player verdict](../RuntimeExpeditionGeneration/Execution.md#player-acceptance-and-cleanup)

Steps 38–42 take expedition generation from deterministic data-only planning through normal Table launches, exact Continue and packaged rollout. The block follows [Step 37 encounter and workload rebalance](ExpeditionGeneration.md#step-37). The [accepted floors, walls and doors](PlayableBaseline.md#step-43) provide the base for [accepted chests](PlayableBaseline.md#step-46) and [puzzle visuals](PlayableBaseline.md#step-47), followed by [the small campfire](ExpeditionInteractiveAssets.md#step-48). [Design](../../GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md) · [Implementation plan](../RuntimeExpeditionGeneration/ImplementationPlan.md)

## Step 38

**Deterministic planning and admission.** Build a data-only planner so departures can resolve a legal route from versioned card profiles and compact room modules. Cover linear and split compact graphs, opening compatibility, progression and retreat, bounded attempts, and diagnostic rejection. [Sizing and route design](../../GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md#room-budget) · [Delivery and checks](../RuntimeExpeditionGeneration/ImplementationPlan.md#step-38)

Confirm that equal inputs reproduce the same admitted plan, varied seeds exercise the allowed choices, and an incompatible graph or module set terminates within its attempt budget. Run the existing layout and fallback regressions.

Native implementation and verification are recorded in the [Step 38 execution](../RuntimeExpeditionGeneration/Execution.md#step-38--2026-12-12). The next dependency is Step 39's persisted record and exact replay.

## Step 39

**Versioned resolved checkpoint and legacy compatibility.** Persist the admitted layout and content choices so Continue can reconstruct the same expedition across catalog or tuning changes. Verify that the schema and bank budgets can hold the full 50-room fixture before enabling the new launch path. [Save design](../../GameDesign/Mechanics/Progression/SaveProgress.md#что-сохраняется-в-вылазке) · [Delivery and checks](../RuntimeExpeditionGeneration/ImplementationPlan.md#step-39)

Round-trip the 50-room record, reject damaged or unsupported records safely, and reload earlier authored and generated saves through their existing compatibility paths. Compare the saved route, room choices and checkpoint state before and after reload.

The native checkpoint format and exact replay are verified. Step 40 binds the same replay contract to normal Table launch and both Continue entry points. [Step 39 evidence](../RuntimeExpeditionGeneration/Execution.md#step-39--2026-12-12)

## Step 40

**Normal Table launch and compact pilots.** Exercise generation and Continue through the real player flow on linear Reconnaissance and post-lesson Liora. Prepare the admitted world, content and navigation before releasing player input. [Departure sequence](../../GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md#generation-flow) · [Technical plan](../RuntimeExpeditionGeneration/Step40.md) · [Execution](../RuntimeExpeditionGeneration/Execution.md#step-40--2026-12-12)

Start each pilot from the Table, play to a checkpoint, restart and continue. Compare route, objective, gates and consumed rewards. Check failed admission and readiness with each card's verified fallback policy. When no eligible plan or fallback can be readied, verify a safe return to the Table with the selection preserved. Confirm that Liora's scheduled lesson still launches according to its campaign condition.

Rendered PIE and Win64 Development verified the ordinary starts, exact checkpoint restore, route gates and controlled recovery. The player's later verdict covers this step. [Verification results](../RuntimeExpeditionGeneration/Execution.md#step-40--2026-12-12) · [Player verdict](../RuntimeExpeditionGeneration/Execution.md#player-acceptance-and-cleanup)

## Step 41

**Long-route topology, facilities and content.** Admit optional dead ends and quiet and risky paths with the required shared facilities, then resolve eligible encounters, puzzles, rewards and traps within their placement and pacing limits. Validate Betraying Floor as the first repeatable trap recipe and a separate eligible miniboss recipe. Prove the constraints on fixtures first. Enable a recipe only after its actual content passes the required checks. [Long-route design](../../GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md#asymmetric-routes) · [Trap checks](../../OpenItems/GS-041-ExpeditionTrapsPlaytest.md) · [Technical plan](../RuntimeExpeditionGeneration/Step41.md) · [Execution](../RuntimeExpeditionGeneration/Execution.md#step-41--2026-12-12)

Check branch and facility reachability from both paths, challenge spacing across the graph, retreat, and reward and checkpoint behavior with sparse and full pools. Compare Betraying Floor under the base Torch in quiet and pursuit cases, including legible warning, walkable bypass, trigger, collapse, recovery, resume and a one-time challenge reward. Validate the miniboss room and its reward without changing the reserved Hunt objective.

## Step 42

**Packaged verification and rollout.** Verify 32, 33 and 50 total rooms across route fixtures, save records and playable Table launches. Revision 4 enables scaled procedural routes on all seven cards and both owned-weapon Gathering modes. Win64 Development recorded an ordinary 50-room Liora departure and an exact restore from both Continue entry points. [Reference layout](../../GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md#expedition-map-50) · [Technical plan](../RuntimeExpeditionGeneration/Step42.md) · [Current execution](../RuntimeExpeditionGeneration/Execution.md#table-generation-revision)

Run both paths, take the early and final exits, and verify exact Continue in the packaged build. Cover all five expedition types, their repeat and teaching policies, a rejected runtime departure and previously saved runs. Use physical map counts and independent path limits. Fit the footprints by room role and require both return modules to be 12 × 12 m. The technical evidence covers launch, both Continue entry points and controlled rejection. Further pacing, readability and reward tuning can continue after acceptance. [Current design correction](../RuntimeExpeditionGeneration/Step42.md#current-generation-design-correction) · [Build cleanup](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance)
