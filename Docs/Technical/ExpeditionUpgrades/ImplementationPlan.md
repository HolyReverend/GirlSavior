# Step 10 · Temporary expedition upgrades

**Goal** — The first successful ignition of an expedition hearth pauses play and offers three distinct eligible cards. The hero can preview all three, confirm one, and use its effect until the expedition ends.

**Architecture** — The combat encounter owns one transient upgrade state for the claimed run. The existing route reports committed ignition. The upgrade state resolves offers and effects, the encounter arbitrates battle and pause, and UMG presents snapshots and submits explicit choices.

**Engine** — Unreal Engine 5.9 Preview, native gameplay C++, authored Data Asset and UMG. [Current architecture](../Architecture.md) · [Implementation rules](../ImplementationRules.md)

**Design inputs** — [Roadmap step 10](../Roadmap/PlayableBaseline.md#b-decisions-during-an-expedition) · [Upgrade rules](../../GameDesign/Mechanics/Progression/ExpeditionUpgrades.md) · [Starter cards](../../GameDesign/Mechanics/Progression/ExpeditionUpgradeCards.md) · [Choice screen](../../GameDesign/Mechanics/Interface/ExpeditionUpgradeChoice.md) · [Active upgrades](../../GameDesign/Mechanics/Interface/ExpeditionActiveUpgrades.md) · [GS-032](../../OpenItems/GS-032-ExpeditionUpgradesPlaytest.md)

## Scope and dependencies

- Step 8 already publishes the committed `RunId` and hearth ID after ignition. Reuse its saved hearth on `Rescue.Liora` and its protection, burn and warning rules. Step 9 provides the current combat HUD and Liora's rank-0 Chain Lightning. [Step 8 results](../TorchAndCampfires/Acceptance.md#8d-execution-record--2026-12-01) · [Step 9 results](../MixedCombatSupport/Acceptance.md#9d-execution-record--2026-12-01)
- Proposed delivery pool: Light Step, Fortress, Clear Light, Hard Skin and Strong Discharge. Four broadly useful cards leave variety without support. Strong Discharge adds one eligible silver card when Liora's Chain Lightning is in a confirmed support slot. The five effects and tuning come from the starter catalog.
- Proposed normal route for Liora support: add one optional hearth in Supply Vault, including its resource replay. Camp and the launch subsystem prevent the completed Liora rescue from launching again, so the existing rescue hearth cannot exercise her support card in a normal campaign. Both maps already cook. [Saved routes](PresentationAndRoutes.md#saved-routes)
- The first slice includes a read-only active list on U and a short HUD strip. Place the strip at the future experience row's location. Step 16 owns the actual experience UI. The five remaining draft cards, including the gold abilities, stay in the design catalog for later implementation. Step 11 owns elite grants and step 17 owns durable checkpoint capture and restore. Permanent rank purchases arrive with Camp progression. [Roadmap](../DevelopmentRoadmap.md) · [Save capture](../SaveSystem/GameplayIntegration.md#expedition-checkpoint-capture-in-step-17)

## Delivery order

| Pass | Implement | Check before the next pass |
| --- | --- | --- |
| 10A · Card data and run state | Add authored definitions, source identity, deterministic selection, pending offers and one-time confirmation rules. [Run state and selection](Runtime.md#state-and-offer-selection) | Focused fixtures prove filtering, three distinct results, reproducibility, sequential offers and stale confirmation rejection. |
| 10B · Live effects | Apply the four hero bonuses and Strong Discharge through their existing owners. Wire pure snapshots and validate real damage at two resolved ranks. [Effects and preview](CardEffects.md#effect-owners-and-results) | Focused combat checks prove preview parity, unchanged support targeting, safe rebind and removal on run close. |
| 10C · Playable Camp routes | Bind committed ignition and modal pause, author both route references, expose the choice and active list, and verify saved layout and input. [Lifecycle](Runtime.md#ignition-pause-and-confirmation) · [UMG and routes](PresentationAndRoutes.md) | Saved catalog and rendered PIE show one mandatory choice from both routes, countdown continuity, mouse and keyboard focus, and proper return to gameplay. |
| 10D · Integrated acceptance | Build and retest Editor, rendered PIE and Win64 Development. Obtain the user's manual acceptance on live routes. [Acceptance](Acceptance.md) | Record outcomes and evidence for the matrix, including combat, terminal cleanup and fresh-run behavior. |

## Integrated acceptance

- A player can launch the rescue from Camp, ignore the hearth or ignite it once. Ignition first applies the ward, then opens a paused choice. Previewing all three leaves live values intact. Confirming applies exactly one card and restores play at the held timers. A spent hearth cannot grant a second offer.
- A player with rescued Liora can select her at the Table and ignite the Supply Vault hearth. Strong Discharge is eligible in either support slot and absent when her slot is empty or occupied by another heroine. A deterministic test seed can show the card for verification. A successful Chain Lightning uses the boosted first hit and both half-strength jumps in real combat.
- The HUD and U list show the confirmed effect. Early exit, final exit and defeat clear the upgrades by the next run. A recoverable extraction failure retains them on the live expedition. The runtime respects existing loot, rescue and settlement behavior. [Case matrix](Acceptance.md)

## Required skills

Use `stage-orchestrator` for whole-step implementation and acceptance, `ue-cpp-foundations` and `ue-data-assets-tables` for run state and authored data, `ue-ui-umg-slate` and `ue-input-system` for the modal and mapped input, and `unreal-engine-skills-for-codex:unreal-mcp` and `girlsavior-expedition-content-validation` for the saved route and widget wiring. Use `ue-testing-debugging`, `ue-run-tests`, `ue-pie-python` and `ue5-performance-packaging` for Automation, rendered PIE and Win64 Development, and `girlsavior-visual-review` for the player-visible layout and states. [Unreal QA routing](../../../AGENTS.md#unreal-gameplay-verification)
