# Seamless Camp and expeditions

> This plan records the delivered seamless travel baseline. Its five halls and seven doors served as the integration layout. The current Camp design groups four paths in two rooms. [Current design](../../GameDesign/Mechanics/Expeditions/SeamlessTravel.md).

[Step 54 execution and handoff](Execution.md) · Epoch 1 was introduced on 16 December. Future work must preserve existing E1 profiles. The reset instructions below describe the completed cutover and first boot of previously unopened stores.

Planned for UE 5.9 Release. Reviewed on 2026-12-16 against the 2026-12-15 [passage design](../../GameDesign/Mechanics/Expeditions/SeamlessTravel.md), [suspended runs](../../GameDesign/Mechanics/Expeditions/SuspendedExpeditions.md), [returns](../../GameDesign/Mechanics/Expeditions/ExpeditionReturn.md), [generation](../../GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md), [preparation](../../GameDesign/Mechanics/Camp/ExpeditionBoard.md) and [save rules](../../GameDesign/Mechanics/Progression/SaveProgress.md). [Roadmap](../Roadmap/SeamlessExpeditions.md) · [Implementation rules](../ImplementationRules.md)

## Boundary and rollout

The [implemented baseline](../Architecture/CampaignAndExpeditions.md) admits a Table request, travels to a separate destination, binds one active checkpoint and settles early extraction. The [generation refactor](../RuntimeExpeditionGeneration/Execution.md#generation-refactor) already provides resolved plans including the first Liora lesson. Preserve seeded planning, identity, fitting, roster and mission checks. Replace the travel boundary with a persistent world, resident threshold and a staged destination. A door selects the mission. The campaign owns durable state, the session owns the transition, and a world coordinator owns spawned content. The same hero walks through both galleries.

Use isolated Development maps and disposable profiles for the first proof. The second pass of step 54 is the destructive compatibility boundary. Freeze distribution of intermediate builds until the new storage, doors and recovery work together. Capture reproducible baseline facts before reset and retain historical evidence under the project cleanup rules. New builds have one departure policy. Do not write old-format saves after the reset or expose an interim legacy menu action. At each step recheck the linked design and log the exact revision, evidence, failures and remaining human checks.

## How to implement one step

Start from its numbered page below. Use this file for cross-step decisions and the four shared contracts for [reset and test retirement](ResetAndTests.md), [physical space](World.md), [durability](Persistence.md) and [acceptance](Acceptance.md). Step files describe work and tests to execute. The [current architecture](../Architecture.md) and dated results describe shipped or observed behavior. All new names, package locations and test IDs here are proposed. Relative native paths start at `GirlSavior/Source/GirlSavior/` and /Game assets live in `GirlSavior/Content/`.

At entry verify the previous gate, current design, open items and actual bindings on the chosen revision. Record the implementation diff, reproducible input, checks run, technical verdict, any manual verdict and next-step artifacts in a dated execution entry. Keep unperformed and blocked cases explicit. If a necessary behavior changes, revise both ends of the handoff and replay its witness. Refresh architecture after implementation. Apply [cleanup after each accepted step](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance).

### Shared state and publication

| Owner | Authority | Failure boundary |
| --- | --- | --- |
| Campaign save subsystem | Format epoch, CampaignId, bank generation, foreground, run index, purchases and receipts | The epoch identifies the 54B storage family. New Game replaces CampaignId inside it. Each successful publication advances generation. Re-read uncertain writes under lease before accepting another intent. |
| Expedition session | One transition at a time, validated mission and loadout, logical RunId and VisitNumber | New admission starts visit 1. Re-entry increments exactly once. Cold Continue retains both. Cancelled staging does not publish a visit. |
| World transition subsystem | Live world, persistent pawn, mounted sets, phases and TransitionId | Every async result belongs to one world lifetime and attempt. Reject stale results, including late completions after reversal into the same door. Never discard an in-flight durable write just because its view disappeared. |
| Route and encounter | Legal edges, room-local actors, collection and combat evidence | A temporary gallery connection exists only in the live gateway. Save the original route topology and ID of the borrowed threshold. End a visit only after outcome arbitration and verified publication. |
| Camp, menus and HUD | Read-only view of confirmed state plus local draft | Saving preparation only edits the selected settings. An interaction cannot grant loot or directly activate a world. |

The expected generation guards a write. After verified success adopt its returned generation before scheduling subsequent work. An exact durable retry is recognized by campaign, run, visit, event and canonical source or intent identity even if a different process now owns the world. The transient TransitionId never authorizes payout. A changed intent using the same key is a conflict.

### Transition checkpoints

| Physical transition | Durable state until confirmation | On confirmation and next legal action |
| --- | --- | --- |
| Camp → A → B → isolated entry | Camp, original door state. A reversal can rebuild the Camp side. | First active checkpoint with history for a new plan, or next visit at the original early room with the suspension consumed. Only then enable gameplay exits. |
| Active → isolated early room, objective incomplete | Previous active checkpoint. Freeze exact live intent while writing. | Camp, one deposit, same RunId suspended, original approach. Release B → A and show the transfer on arrival. |
| Active → completed early delivery or final room | Previous verified active state including any separately confirmed rescue | Camp with terminal receipt, original approach and no active run. Re-evaluate the mode after the commit. |
| Death or confirmed abandon | Active or suspended record respectively | Terminal Camp state under the appropriate loss rules. Death has precedence over same-frame departure. No simulated living walk for a dead hero. |
| Cold launch | Choose one complete verified generation | Restore Camp, saved dialogue or paused active checkpoint. Restore a pending choice before resuming timers. A hallway position never becomes a save destination. |

Keep failures after confirmed return on the Camp side of the transaction. If Camp cannot mount, protect the occupied floor, retry the same return or offer menu recovery to the recorded Camp state. Acknowledging a report only clears that notification. Never reopen the spent expedition to compensate for a loading error.

### Staging and verification sequence

- 54 proves the swap and creates the clean storage epoch. 55 proves durable transactions without gameplay dependencies. 56 provides a reversible Development-only destination.
- 57 runs a real Gathering admission and tests the initial read in a separate process. 58 uses a Development Camp boot to verify the new visit. Neither probe counts as public Continue. 59 replaces those test-only shortcuts in the player loop with the normal menu and both terminal paths.
- 60 qualifies the full roster and retires superseded paths. 61 proves presentation and performance on that roster. 62 reruns the real player flow and confirms coverage and physical continuity. Production entry never falls back to the historical Table dispatcher.

## Delivery order

<a id="step-54"></a>

### Step 54 · Passage proof, test inventory and one-time save reset

[Detailed implementation and verification · 54](Step54.md)

**54A · Proof and inventory.** Walk from a Camp blockout through two galleries to a small room in one world. Close the door, exchange the rear connection and walk back. Record baseline costs, save namespaces and tests before removal. [World proof](World.md#step-54) · [Test inventory](ResetAndTests.md#step-54)

**Before reset** — Same world and pawn, no discontinuity, visible pop or floor loss in rendered PIE. Reversal and blocked seam recover. Record test disposition and a rejected fit.

**54B · One-time campaign reset.** After 54A passes, retire all pre-transition gameplay saves, import sources and obsolete playtest seeds. Introduce a clean campaign format, reset barrier and fresh test factories. [Work and checks](ResetAndTests.md#one-time-reset)

**Step 54 gate** — Old banks cannot resurrect a campaign. Interrupt each deletion, retry, create a new campaign and restart twice. Settings survive and Continue finds only new progress.

<a id="step-55"></a>

### Step 55 · Campaign and suspended runs

[Detailed implementation and verification · 55](Step55.md)

Represent visits, active checkpoint, multiple suspended runs and receipts. Validate local coordinates, failure recovery and capacity before integrating the world. [Work and checks](Persistence.md#step-55)

**Gate** — Round-trip two different runs, a full door roster and 50-room records. Inject storage faults and cross-door references. No partial transfer or launch.

<a id="step-56"></a>

### Step 56 · One world and physical entrances

[Detailed implementation and verification · 56](Step56.md) · [Implementation, evidence and joint review](Execution56.md)

Mount the Camp, route hero controls by zone and connect one Gathering door. Demote the Table to preparation. Build reusable A/B galleries and the gate state machine. [Work and checks](World.md#step-56)

**Gate** — Walk from the fire with defaults, then with changed slots. Cancel in both sections and return to the same door. Repeated overlaps create a single request.

<a id="step-57"></a>

### Step 57 · Live procedural departure

[Detailed implementation and verification · 57](Step57.md) · [Results and build](Execution57.md)

Adapt the existing planner and materializer to one world. Build a full resolved map while walking. Bind content, validate navigation and publish the first checkpoint. [Work and checks](World.md#step-57)

**Gate** — Gathering works at minimum and maximum. Fit the 50-room control. Unavailable content and injected navigation failure leave a safe exit, no history update and intact save.

<a id="step-58"></a>

### Step 58 · Early return and same-room re-entry

[Detailed implementation and verification · 58](Step58.md) · [Results and build](Execution58.md)

Use the early 12 m room as an isolated gateway. Transfer cargo and suspend. Restore through the same door with the original rear passage and branch state. [Work and checks](Persistence.md#step-58)

**Gate** — Gather 1/2, deposit, spend, restart, return, walk back to the empty cache and forward to 2/2. Repeat a zero-cargo exit. Verify an interrupted transaction.

<a id="step-59"></a>

### Step 59 · Final return, failure and Continue

[Detailed implementation and verification · 59](Step59.md) · [Results and build](Execution59.md)

Connect the final gateway to Camp. Resolve completed early delivery, death, abandon, New Game, interrupted transit and main-menu Continue. [Work and checks](Persistence.md#step-59)

**Gate** — Prove terminal awards once, a new eligible plan on repeat, death precedence, old-door retirement and recovery before and after each commit.

<a id="step-60"></a>

### Step 60 · Every mission and coexistence

[Detailed implementation and verification · 60](Step60.md) · [Accepted on 17 December](Execution60.md#player-acceptance)

Bind all five halls, seven missions and both owned-weapon replays. Connect lessons, request items, Camp upgrades, stories, support and reward choices. Remove the old player-facing travel path. [Work and checks](Acceptance.md#step-60)

**Gate** — Suspend two missions, play a third and reopen the first two in reverse order after a cold restart. Verify every mission and coverage replacement before retiring old executable tests.

<a id="step-61"></a>

### Step 61 · Presentation and performance

[Detailed implementation and verification · 61](Step61.md) · [Implementation and timing](Execution61.md)

Finish the gates, corridor sightlines, lighting, sound and HUD. Budget async work and unload inactive content. Profile simultaneous staging and the longest route. [Work and checks](Acceptance.md#step-61)

**Gate** — Measure cold and warm runs, fastest legal traversal, turnaround and repeated travel. No exposed seam, accumulating actors or unexplained performance regression.

<a id="step-62"></a>

### Step 62 · Release gate and retirement

[Detailed implementation and verification · 62](Step62.md) · [Accepted on 17 December](Execution62.md#player-acceptance)

Run the integrated build, reconcile tests, close archive routing, verify saved assets and collect separate human acceptance. [Work and checks](Acceptance.md#step-62)

**Gate** — Editor Automation, rendered PIE, clean Win64 Development, recovery and soak evidence, user verdict and post-acceptance cleanup. Recheck the accepted gallery before moving to traps.

## Design coverage and ownership

Each row names the first delivery and the later check that can expose a cross-system failure. Re-run the listed check if its owner changes after the initial pass.

| GDD requirement | First delivery | Integrated witness |
| --- | --- | --- |
| [Same pawn and protected exchange](../../GameDesign/Mechanics/Expeditions/SeamlessTravel.md) | [54A](Step54.md) → [56](Step56.md) | [58](Step58.md) and [62](Step62.md), same early room, both original neighbors, reverse during preparation |
| [Campaign and player settings](../../GameDesign/Mechanics/Progression/SaveProgress.md) | [54B](Step54.md) → [55](Step55.md) | [59](Step59.md), New Game, report and VN restart, cold activation with two other suspended entries |
| [Camp navigation and preparation](../../GameDesign/Mechanics/Camp/CampInteraction.md) | [56](Step56.md) | [60](Step60.md) and [61](Step61.md), choose any door with saved kit, revisit after construction, no mandatory panel |
| [Generation and challenge limits](../../GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md#критерии-проверки) | [57](Step57.md#route-regression-before-activation) | [60](Step60.md) and [62](Step62.md), nine combinations, changed level cap, valid 50-room restore |
| [Frozen expedition and current hero](../../GameDesign/Mechanics/Expeditions/SuspendedExpeditions.md) | [55](Step55.md) → [58](Step58.md) | [60](Step60.md), spend, change kit or support, other death, original objectives, frozen bonuses |
| [Return and delivery](../../GameDesign/Mechanics/Expeditions/ExpeditionReturn.md) | [58](Step58.md) → [59](Step59.md) | [60](Step60.md) and [62](Step62.md), simultaneous defeat, charged portal, request, marked target, carried item and receipt replay |
| [Doors, HUD and results](../../GameDesign/Mechanics/Interface/ExpeditionResults.md) | [59](Step59.md) → [61](Step61.md) | [62](Step62.md), first-time recognition and report totals with repeated visits |
| [Two galleries and waiting](../../GameDesign/Mechanics/Expeditions/SeamlessTravel.md) | [56](Step56.md) → [61](Step61.md) | [62](Step62.md), test readiness and frame time independently, soak and compare actor ownership |

## Integrated acceptance

Run the same Liora introduction, Gathering 1/2 retreat and 50-room rescue before and after the change. The earlier capture provides timing, population and content controls. The new capture must also prove physical continuity, suspended visits and durable deposits. [Test inventory and retirement](ResetAndTests.md) · [Cross-system acceptance](Acceptance.md) · [Build cleanup](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance)

## Required skills

Use `girlsavior-expedition-world-assembly` for joins, `ue-world-level-streaming` for residency, `ue-serialization-savegames` for campaign state, `girlsavior-expedition-content-validation` for route sampling, `level-design` for sightlines, `girlsavior-expedition-pacing` for traversal, and `ue-run-tests` for integrated evidence.
