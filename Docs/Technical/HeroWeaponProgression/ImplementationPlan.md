# Step 16 · Hero and weapon progression implementation plan

> **Execution** — Use `stage-orchestrator` for the whole step. Check off the tasks in each companion after verifying their results.

**Goal** — Earn levels during expeditions, retain the experience on return or defeat, buy the first hero and weapon upgrades in Camp, and use the committed progression when selecting the next generated expedition.

**Architecture** — The encounter owns experience earned in the active run. The campaign save owns banked experience, purchased ranks and the warehouse. Camp and the expedition HUD read projections of those owners. The session freezes a build for combat and passes committed progression to the existing room selector.

**Stack** — Unreal Engine 5.9 Preview, native C++ rules, authored Data Assets, placed Camp interactables and UMG. [Current architecture](../Architecture.md) · [Implementation rules](../ImplementationRules.md)

**Design** — [Roadmap Step 16](../Roadmap/PlayableBaseline.md#c-progress-between-expeditions) · [Hero progression](../../GameDesign/Mechanics/Progression/HeroProgression.md) · [Upgrade prices](../../GameDesign/Mechanics/Progression/UpgradeResources.md) · [Experience HUD](../../GameDesign/Mechanics/Interface/ExpeditionExperience.md) · [Camp interactions](../../GameDesign/Mechanics/Camp/CampInteraction.md) · [Selection formula](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomSelection.md) · [Loot balance](../../GameDesign/Mechanics/Progression/UpgradeLootBalance.md)

## Scope and dependencies

- Start with accepted authored and generated routes from Steps 13–15, the campaign warehouse and receipts, and the confirmed weapon loadout. Keep mission access, rescue ownership, the shared weapon deadline, and cap and loss rules in their existing owners.
- Proposed first purchases are Maximum Health I and Pistol Damage I at hero level 2. Step 16 exposes these two purchases. Levels 5 and 10 show the designed rank milestones. The wider rank catalog, support purchases and Camp construction are follow-up work. [Purchase and sourcing contract](CampPurchases.md#first-purchases)
- Complete an expedition through the ordinary settlement path to bank XP. Step 17 owns durable continuation of an active run with the captured XP totals and frozen launch state. [Save integration](../SaveSystem/GameplayIntegration.md#expedition-checkpoint-capture-in-step-17)
- Start from the documented XP and economy values as playtest inputs. Read saved reward bindings before depending on a training-material source. Check the permanent power limit with live evidence and record the known shotgun discrepancy separately from the functional rank tests. [Balance cases](Acceptance.md#permanent-power-and-reward-rates)

## Delivery order

| Pass | Deliverable | Check before the next dependent pass |
| --- | --- | --- |
| 16A · Run XP and settlement | Credit live kills and real objective completion. Bank XP and store immutable source totals with the terminal receipt. [Run experience](RunExperience.md) · [Campaign state](CampaignTransactions.md#16a--xp-and-the-terminal-receipt) | A new run crosses a level threshold before defeat. The committed profile and stored report agree after restart. Exact and ambiguous retries apply once, including after history compaction. [Verified 2026-12-04](Acceptance.md#16a-execution-record) |
| 16B · Experience presentation | Show XP, level and level-up in combat and the saved breakdown in Camp. [Expedition and result UI](RunExperience.md#16b--hud-and-result-presentation) | Check both sources in the same frame and a level-up during combat. Reopen the result after restart and compare its figures with the receipt. [Verified 2026-12-04](Acceptance.md#16b-execution-record) |
| 16C · Camp purchases | Bind the Campfire and Workshop, make both prices earnable and commit each rank and debit together. [Camp purchases](CampPurchases.md) · [Purchase transaction](CampaignTransactions.md#16c--purchase-transaction) | Earn the costs from a normal Table profile. Reopen Camp after purchase and after injected failures. Verify that only supported owned weapons can be purchased. [Verified 2026-12-04](Acceptance.md#16c-execution-record) |
| 16D · Combat and selector | Apply the purchased benefits to the frozen combat build and use committed inputs at the next generated launch. [Launch integration](LaunchAndCombat.md) | Compare a same-seed launch at equal level and ownership before and after purchase. Verify better live combat stats, higher budget and exact reproduction of the older recorded layout. [Verification 2026-12-04](Acceptance.md#16d-execution-record) |
| 16E · Integrated checks | Run native checks, saved-content readback, rendered PIE, packaged Win64 Development and player acceptance. [Acceptance](Acceptance.md) | Record each verdict with evidence, including XP and materials per minute and the permanent power measurements. [Verification 2026-12-04](Acceptance.md#16e-execution-record) |

## Integrated acceptance

- Player and support kills credit XP once per accepted enemy death. The room material cap stays at three for ordinary drops. The configured objective pays once when complete, including verified evacuation and a completed objective followed by defeat.
- The HUD changes level immediately. Early extraction, final extraction and defeat all retain earned XP exactly once. The result explains enemy and objective XP, and the next expedition starts from the committed level.
- The player earns the costs, buys both ranks at their Camp locations and restarts with each rank and the correct remaining stock. Level alone leaves combat stats at the unpurchased baseline.
- Compare real play and the actual generated record after purchase. Record damage, health and the resolved budget separately. Measure short and full routes and verify the design power ceiling with its single-target and group controls. Record remaining tuning in [GS-016](../../OpenItems/GS-016-HeroProgressionPlaytest.md), [GS-031](../../OpenItems/GS-031-ExpeditionExperiencePlaytest.md) and [GS-036](../../OpenItems/GS-036-ExpeditionRoomSelection.md).

## Required skills

- `stage-orchestrator` for whole-step delivery and technical/player acceptance. Use the project's `unreal-ui-ux` profile for live player-facing Unreal UI work and `unreal-qa` for the final end-to-end runs.
- `ue-cpp-foundations` and `ue-data-assets-tables` for native owners and validated authoring.
- `save-systems` and `ue-serialization-savegames` for migration, receipts and write recovery.
- `game-designer`, `gamedev-hud-engineer` and `gamedev-ux-designer` for balance and player-facing checks. `ue-run-tests`, `ue-pie-python` and `ue5-performance-packaging` for execution evidence.
