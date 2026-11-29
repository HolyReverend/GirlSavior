# Expedition Loot Implementation Plan

**Status** — L1–L4 implemented and technically verified. [L1 execution](Stage01-CombatMaterials.md#execution-record--2026-11-29) · [L2 execution](Stage02-Caches.md#execution-record--2026-11-29) · [L3 execution](Stage03-Bag.md#execution-record--2026-11-29) · [L4 execution](Stage04-LootFeed.md#execution-record--2026-11-29) · [Both routes and replay](RepeatRuns.md)

**Goal** — Play both authored weapon searches with combat materials, a cache reward and a weapon find in the shared run bag. Show the bag on demand and incoming items in the HUD. Once the weapon is owned, offer a resource run on the same map.

**Architecture** — The combat encounter owns run loot. Enemy deaths and route interactions submit typed awards. A successful award updates the bag and source state, then publishes a notification for the HUD. Weapon-route settlement reads the bag at the terminal boundary. The active-run checkpoint will capture the same value data. [Ownership and save contract](Architecture.md)

**Tech stack** — UE 5.9, the existing `GirlSavior` C++ module, reflected structs, Data Table, Data Assets, Enhanced Input and UMG. Use Blueprint for presentation, component composition and map instance setup.

**Design** — [Resources and chests](../../GameDesign/Mechanics/Progression/UpgradeResources.md) · [Sourced names, descriptions and icons](../../GameDesign/Mechanics/Progression/UpgradeMaterialCatalog.md) · [Bag and feed](../../GameDesign/Mechanics/Interface/ExpeditionInventory.md) · [Saving](../../GameDesign/Mechanics/Progression/SaveProgress.md)

## Required skills

Use `stage-orchestrator` for a whole stage or this full plan, with `subagent-driven-development` or `executing-plans` according to the execution route. Use `ue5-architecture` for shared boundaries and `ue-testing-debugging`, `ue-run-tests` and `verification-before-completion` for acceptance. Each linked document lists the additional skills required for its work. Use other relevant skills as needed. Read [project rules](../ImplementationRules.md) and [skill routing](../../../Codex/UnrealSkills.md) once.

## Delivery order

| Stage | Build | Gate before starting the next stage |
| --- | --- | --- |
| L1 | [Combat materials and catalog](Stage01-CombatMaterials.md). Import all material art and copy, add the run ledger and wire the ordinary kill award. | Supply Vault grants two units for the authored storage fight. A combat fixture verifies the three-unit cap and backtracking. Catalog and snapshot tests pass. |
| L2 | [Caches and individual finds](Stage02-Caches.md). Author one final chest, add its blockout and move pending weapon ownership into the shared bag. | The chest opens once, the weapon route still extracts, and restoring either chest state preserves its preselected reward. |
| L3 | [Draft bag](Stage03-Bag.md). Add the UMG panel and hold-to-view input. | Empty, filled, live-updating and focus-loss states work in combat. No input or camera regression. |
| L4 | [Loot feed](Stage04-LootFeed.md). Add event-driven rows and review the full loop. | Independent game-time expiry and capacity checks pass. The panel, feed and weapon/exit cues remain readable together in a rendered run. |

The first delivery used `SupplyVault` as the pilot. The [replay follow-up](RepeatRuns.md) added the same loot systems to `AbandonedGuardroom` and kept both routes available after ownership. Keep the Camp training launch and existing direct-map combat route as regressions. Put new tuning in the owning data definitions and use `FText` for player-facing text.

Weapon searches and their resource replays already commit materials on return and defeat. Roadmap step 4 extends settlement to general missions and the itemized results screen. Step 13 wires the full active expedition checkpoint into the campaign. [Save handoff](Architecture.md#campaign-handoff)

## Acceptance and evidence

- [x] Build the UE 5.9 `GirlSaviorEditor` Win64 Development target after each stage and inspect the Unreal Automation reports for `GirlSavior.Expedition.Loot`. Evidence is under `GirlSavior/Saved/ExpeditionLoot/L1` through `L4`.
- [x] At L4 run `Automation RunTests GirlSavior.` and package all six configured maps for Win64 Development. Confirm that the cooked material icons, chest and widget classes resolve in the packaged game. Use isolated profiles for runs that write saves. [L4 evidence](Stage04-LootFeed.md#execution-record--2026-11-29)
- [x] Launch Supply Vault from Camp, earn combat materials, collect the shotgun, open the final chest, inspect the bag and feed, and verify the claimed chest on backtracking. Check the cap and backtracking in the combat fixture. Verify a fresh run resets loot. Exercise both weapon searches, early exit, defeat, a repeated interaction, and the existing save failure/retry cases. [Loot acceptance](../../OpenItems/GS-030-ExpeditionInventoryPlaytest.md) · [HUD acceptance](../../OpenItems/GS-024-ExpeditionHUDPlaytest.md)
- [x] Update the [current implementation map](../Architecture.md) and the affected playtest cards. Keep the checks for roadmap steps 4 and 13 open until those paths run from the game.
