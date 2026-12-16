# Seamless Camp and expeditions

Planned against the 2026-12-15 [passage design](../../GameDesign/Mechanics/Expeditions/SeamlessTravel.md), [suspended runs](../../GameDesign/Mechanics/Expeditions/SuspendedExpeditions.md), [returns](../../GameDesign/Mechanics/Expeditions/ExpeditionReturn.md), [generation](../../GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md), [preparation](../../GameDesign/Mechanics/Camp/ExpeditionBoard.md) and [save rules](../../GameDesign/Mechanics/Progression/SaveProgress.md). [Roadmap](../Roadmap/SeamlessExpeditions.md) · [Implementation rules](../ImplementationRules.md)

## Boundary and rollout

The [implemented baseline](../Architecture/CampaignAndExpeditions.md) admits a Table request, travels to a separate destination, binds one active checkpoint and settles early extraction. The [generation refactor](../RuntimeExpeditionGeneration/Execution.md#generation-refactor) already provides resolved plans including the first Liora lesson. Preserve seeded planning, identity, fitting, roster and mission checks. Replace the travel boundary with a persistent world, resident threshold and a staged destination. A door selects the mission. The campaign owns durable state, the session owns the transition, and a world coordinator owns spawned content. The same hero walks through both galleries.

Use isolated Development maps and disposable profiles for the first proof. The second pass of step 54 is the destructive compatibility boundary. Freeze distribution of intermediate builds until the new storage, doors and recovery work together. Keep the prior build and its historical verification available for comparison outside the live save namespace. New builds have one departure policy. Do not write old-format saves after the reset or expose an interim legacy menu action. At each step recheck the linked design and log the exact revision, evidence, failures and remaining human checks.

## Delivery order

<a id="step-54"></a>

### Step 54 · Passage proof, test inventory and one-time save reset

**54A · Proof and inventory.** Walk from a Camp blockout through two galleries to a small room in one world. Close the door, exchange the rear connection and walk back. Record baseline costs, save namespaces and tests before removal. [World proof](World.md#step-54) · [Test inventory](ResetAndTests.md#step-54)

**Before reset** — Same world and pawn, no discontinuity, visible pop or floor loss in rendered PIE. Reversal and blocked seam recover. Record test disposition and a rejected fit.

**54B · One-time campaign reset.** After 54A passes, retire all pre-transition gameplay saves, import sources and obsolete playtest seeds. Introduce a clean campaign format, reset barrier and fresh test factories. [Work and checks](ResetAndTests.md#one-time-reset)

**Step 54 gate** — Old banks cannot resurrect a campaign. Interrupt each deletion, retry, create a new campaign and restart twice. Settings survive and Continue finds only new progress.

<a id="step-55"></a>

### Step 55 · Campaign and suspended runs

Represent visits, active checkpoint, multiple suspended runs and receipts. Validate local coordinates, failure recovery and capacity before integrating the world. [Work and checks](Persistence.md#step-55)

**Gate** — Round-trip two different runs, a full door roster and 50-room records. Inject storage faults and cross-door references. No partial transfer or launch.

<a id="step-56"></a>

### Step 56 · One world and physical entrances

Mount the Camp, route hero controls by zone and connect one Gathering door. Demote the Table to preparation. Build reusable A/B galleries and the gate state machine. [Work and checks](World.md#step-56)

**Gate** — Walk from the fire with defaults, then with changed slots. Cancel in both sections and return to the same door. Repeated overlaps create a single request.

<a id="step-57"></a>

### Step 57 · Live procedural departure

Adapt the existing planner and materializer to one world. Build a full resolved map while walking. Bind content, validate navigation and publish the first checkpoint. [Work and checks](World.md#step-57)

**Gate** — Gathering works at minimum and maximum. Fit the 50-room control. Unavailable content and injected navigation failure leave a safe exit, no history update and intact save.

<a id="step-58"></a>

### Step 58 · Early return and same-room re-entry

Use the early 12 m room as an isolated gateway. Transfer cargo and suspend. Restore through the same door with the original rear passage and branch state. [Work and checks](Persistence.md#step-58)

**Gate** — Gather 1/2, deposit, spend, restart, return, walk back to the empty cache and forward to 2/2. Repeat a zero-cargo exit. Verify an interrupted transaction.

<a id="step-59"></a>

### Step 59 · Final return, failure and Continue

Connect the final gateway to Camp. Resolve completed early delivery, death, abandon, New Game, interrupted transit and main-menu Continue. [Work and checks](Persistence.md#step-59)

**Gate** — Prove terminal awards once, a new eligible plan on repeat, death precedence, old-door retirement and recovery before and after each commit.

<a id="step-60"></a>

### Step 60 · Every mission and coexistence

Bind all five halls, seven missions and both owned-weapon replays. Connect lessons, request items, Camp upgrades, stories, support and reward choices. Remove the old player-facing travel path. [Work and checks](Acceptance.md#step-60)

**Gate** — Suspend two missions, play a third and reopen the first two in reverse order after a cold restart. Verify every mission and coverage replacement before retiring old executable tests.

<a id="step-61"></a>

### Step 61 · Presentation and performance

Finish the gates, corridor sightlines, lighting, sound and HUD. Budget async work and unload inactive content. Profile simultaneous staging and the longest route. [Work and checks](Acceptance.md#step-61)

**Gate** — Measure cold and warm runs, fastest legal traversal, turnaround and repeated travel. No exposed seam, accumulating actors or unexplained performance regression.

<a id="step-62"></a>

### Step 62 · Release gate and retirement

Run the integrated build, reconcile tests, close archive routing, verify saved assets and collect separate human acceptance. [Work and checks](Acceptance.md#step-62)

**Gate** — Editor Automation, rendered PIE, clean Win64 Development, recovery and soak evidence, user verdict and post-acceptance cleanup. Recheck the accepted gallery before moving to traps.

## Integrated acceptance

Run the same Liora introduction, Gathering 1/2 retreat and 50-room rescue before and after the change. The earlier capture provides timing, population and content controls. The new capture must also prove physical continuity, suspended visits and durable deposits. [Test inventory and retirement](ResetAndTests.md) · [Cross-system acceptance](Acceptance.md) · [Build cleanup](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance)

## Required skills

Use `girlsavior-expedition-world-assembly` for joins, `ue-world-level-streaming` for residency, `ue-serialization-savegames` for campaign state, `girlsavior-expedition-content-validation` for route sampling, `level-design` for sightlines, `girlsavior-expedition-pacing` for traversal, and `ue-run-tests` for integrated evidence.
