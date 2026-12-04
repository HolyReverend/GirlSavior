# Step 11 · Elite encounters and Hunt

**Goal** — After rescuing Liora, the player can launch a repeatable Hunt from the Expedition Table, recognize and defeat its marked elite, and take the earned materials back to Camp.

**Architecture** — The existing expedition catalog, session, and route own launch and mission progress. The enemy attack component owns Stonebreaker's two attacks and uses the encounter's shared dangerous-attack slot. The existing run bag, upgrade modal, and campaign settlement own their respective rewards and presentation.

**Engine** — Unreal Engine 5.9 Preview, native gameplay C++, authored maps and Data Assets, and existing UMG. [Current architecture](../Architecture.md) · [Implementation rules](../ImplementationRules.md)

**Design inputs** — [Roadmap step 11](../Roadmap/PlayableBaseline.md#b-decisions-during-an-expedition) · [Elite encounters](../../GameDesign/Mechanics/Encounters/EliteEnemies.md) · [Hunt access and objective](../../GameDesign/Mechanics/Expeditions/Expeditions.md#типы-вылазок) · [Resource awards](../../GameDesign/Mechanics/Progression/UpgradeLoot.md#добыча-с-врагов) · [Upgrade sources](../../GameDesign/Mechanics/Progression/ExpeditionUpgrades.md#где-получить-выбор) · [GS-033](../../OpenItems/GS-033-EliteEnemiesPlaytest.md)

## Scope and dependencies

- Start with Stonebreaker on a weapon-material Hunt. The source design already pairs Stonebreaker with the weapon-material group. Propose `Hunt.Stonebreaker` as a fixed five-room route and the pistol's `WatchmanFiringPin` as its final-cache material. The fixed target is a first-route proposal within the broader design for choosing a reward weapon at the Table. The live arena introduces Stonebreaker alone. A Development fixture adds up to two Pursuers for the mixed pass. [Expedition Table design](../../GameDesign/Mechanics/Camp/ExpeditionBoard.md#выбор-вылазки)
- Use the accepted steps 6–10 as the baseline. Reuse the committed Liora unlock, base Torch, hero damage admission, camp return and temporary card flow. The proposed Hunt has a supply cache and an optional final cache. Its only upgrade source is the marked elite, so the existing five-card catalog can still give three distinct eligible cards after filtering. [Route content](HuntRoute.md#saved-map-and-assets) · [Upgrade rules](RewardsAndSettlement.md#optional-upgrade-choice)
- Room modules and generated routes belong to steps 12–14. Experience, rank purchases and durable active-run checkpoints belong to steps 16–17 and 23 as applicable. Preserve stable source IDs and the credited kill event for those integrations. GS-033 also covers Rift Weaver and remains open after Stonebreaker's acceptance.

## Delivery order

| Pass | Implement | Check before the next pass |
| --- | --- | --- |
| 11A · Stonebreaker | Add the authored definition, attack timing and geometry, room tether and shared attack reservation. Wire a first-pass silhouette and warnings in a combat fixture. [Combat contract](Stonebreaker.md) | Focused Automation covers both skills, one-contact rules, clipping, cancellation and release. A rendered fixture shows legal walking escapes with a spent dash. |
| 11B · Mission and map | Add the Hunt access rule, trusted launch snapshot and marked target binding. Author the saved route, exits, caches and presentation. [Mission and authoring](HuntRoute.md) | An unrescued campaign cannot launch Hunt. A rescued campaign loads the exact authored route. A missing or mismatched target fails setup. The return path to the early exit is physically walkable with the final gate shut. |
| 11C · Rewards and results | Commit the two material entitlements and objective together in the run, resolve one optional card roll, and extend the existing settlement and result view. [Rewards and persistence](RewardsAndSettlement.md) | Test hero and support kills, no-drop and drop, duplicate notification, loss, same-frame defeat and storage failure. Prove real extraction credits one receipt and retry cannot credit it twice. |
| 11D · Integrated acceptance | Run Editor Automation, rendered PIE and Win64 Development from the tested revision. Record the player's manual verdict. [Acceptance](Acceptance.md) | The normal Camp round trip, all three endings, a fresh repeat run and the existing mission regressions pass. Record the Stonebreaker results on GS-033. |

11B and 11C share the same target identity and result contract. Agree on those fields before implementation, then integrate them before exposing the Hunt card in the authored catalog. Run the package matrix only with the full route and both reward paths bound.

## Integrated acceptance

- A clean campaign gains access only after Liora's rescue is committed. A subsequent Hunt always loads the same marked arena, and previous Hunt success or defeat leaves a new launch available. The final gate opens on a credited kill of that specific Stonebreaker. Ordinary kills or destroying the placed actor leave that objective incomplete.
- The player sees two different attacks and can explain how to escape each without a ready dash. Leaving the arena clears threats, resets the elite's movement toward home and preserves its remaining health. A mixed fixture checks the same warnings under ordinary pressure and under support effects.
- A credited kill adds 2 `HardenedCore` for the elite and 2 for the Hunt objective. An independent 35% starter roll may open the existing three-card choice on pause. Final extraction, early extraction and defeat produce the expected objective state and bag settlement. A new run starts with a fresh target and empty upgrade list. [Case matrix](Acceptance.md#integrated-case-matrix)

## Required skills

Use `stage-orchestrator` for whole-step implementation. Use `girlsavior-combat-design`, `girlsavior-combat-feel` and `girlsavior-encounter-design` for the attack and encounter pass. Use `ue-cpp-foundations` and `ue-data-assets-tables` for shared contracts and authored definitions. Use `girlsavior-expedition-content-validation` for the saved package, and `ue-testing-debugging`, `ue-run-tests`, `ue-pie-python` and `ue5-performance-packaging` for integrated evidence. Follow the [Unreal QA routing](../../../AGENTS.md#unreal-gameplay-verification).
