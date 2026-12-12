# Runtime expedition generation

Steps 38–42 take expedition generation from deterministic data-only planning through normal Table launches, exact Continue and packaged rollout. The block follows [Step 37 encounter and workload rebalance](ExpeditionGeneration.md#step-37). Integrate [floors, walls and doors in steps 43–45](AbyssRoomArt.md) before the [interior and environment passes in steps 46–47](FirstSession.md#steps-46-and-47). [Design](../../GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md) · [Implementation plan](../RuntimeExpeditionGeneration/ImplementationPlan.md)

## Step 38

**Deterministic planning and admission.** Build a data-only planner so departures can resolve a legal route from versioned card profiles and compact room modules. Cover linear and split compact graphs, opening compatibility, progression and retreat, bounded attempts, and diagnostic rejection. [Sizing and route design](../../GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md#room-budget) · [Delivery and checks](../RuntimeExpeditionGeneration/ImplementationPlan.md#step-38)

Confirm that equal inputs reproduce the same admitted plan, varied seeds exercise the allowed choices, and an incompatible graph or module set terminates within its attempt budget. Run the existing layout and fallback regressions.

## Step 39

**Versioned resolved checkpoint and legacy compatibility.** Persist the admitted layout and content choices so Continue can reconstruct the same expedition across catalog or tuning changes. Verify that the schema and bank budgets can hold the full 50-room fixture before enabling the new launch path. [Save design](../../GameDesign/Mechanics/Progression/SaveProgress.md#что-сохраняется-в-вылазке) · [Delivery and checks](../RuntimeExpeditionGeneration/ImplementationPlan.md#step-39)

Round-trip the 50-room record, reject damaged or unsupported records safely, and reload earlier authored and generated saves through their existing compatibility paths. Compare the saved route, room choices and checkpoint state before and after reload.

## Step 40

**Normal Table launch and compact pilots.** Exercise generation and Continue through the real player flow on linear Reconnaissance and post-lesson Liora. Prepare the admitted world, content and navigation before releasing player input. [Departure sequence](../../GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md#generation-flow) · [Delivery and checks](../RuntimeExpeditionGeneration/ImplementationPlan.md#step-40)

Start each pilot from the Table, play to a checkpoint, restart and continue. Compare route, objective, gates and consumed rewards. Check failed admission and readiness with each card's verified fallback policy. When no eligible plan or fallback can be readied, verify a safe return to the Table with the selection preserved. Confirm that Liora's scheduled lesson still launches according to its campaign condition.

## Step 41

**Long-route topology, facilities and content.** Admit optional dead ends and quiet and risky paths with the required shared facilities, then resolve eligible encounters, puzzles, rewards and traps within their placement and pacing limits. Validate Betraying Floor as the first repeatable trap recipe and a separate eligible miniboss recipe. Prove the constraints on fixtures first. Enable a recipe only after its actual content passes the required checks. [Long-route design](../../GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md#asymmetric-routes) · [Trap checks](../../OpenItems/GS-041-ExpeditionTrapsPlaytest.md) · [Delivery and checks](../RuntimeExpeditionGeneration/ImplementationPlan.md#step-41)

Check branch and facility reachability from both paths, challenge spacing across the graph, retreat, and reward and checkpoint behavior with sparse and full pools. Compare Betraying Floor under the base Torch in quiet and pursuit cases, including legible warning, walkable bypass, trigger, collapse, recovery, resume and a one-time challenge reward. Validate the miniboss room and its reward without changing the reserved Hunt objective.

## Step 42

**Packaged verification and rollout.** Verify the 50-room reference expedition and exact Continue at 32, 33 and 50 total rooms in Win64, then roll the runtime generator out across eligible cards at their existing size limits. Use the long class through a separate opt-in validation profile. [Reference route and design checks](../../GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md#expedition-map-50) · [Delivery and checks](../RuntimeExpeditionGeneration/ImplementationPlan.md#step-42)

Run both paths, take the early and final exits, and verify exact Continue in the packaged build. Cover all five expedition types, their repeat and teaching policies, authored fallbacks and previously saved runs. Record the technical results and obtain player acceptance before updating the playable baseline. [Build cleanup](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance)
