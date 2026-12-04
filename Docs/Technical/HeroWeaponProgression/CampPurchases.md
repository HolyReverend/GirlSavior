# Camp purchases and material sources

Native paths are relative to `GirlSavior/Source/GirlSavior/`. The two purchases below are the Step 16 pilot. The progression rules asset owns the price, level gate and cumulative effect. The campaign owns affordability and the verified result. The Camp panels preview the effect that the next expedition applies. [16C results](Acceptance.md#16c-execution-record) · [Launch integration](LaunchAndCombat.md)

## First purchases

| Camp screen | Upgrade | Unlock and effect | Cost in existing material IDs |
| --- | --- | --- | --- |
| Костёр → Герой | Maximum Health I | Hero level 2, rank 0 to I. Maximum health +5% in expedition play. | 3 `PracticeStone` |
| Мастерская | Pistol Damage I | Hero level 2, owned `Pistol`, rank 0 to I. Pistol projectile damage +5%. | 8 `TwilightAlloyShard` and 1 `WatchmanFiringPin` |

[Hero rank effects](../../GameDesign/Mechanics/Progression/HeroProgression.md#пассивки-героя-и-оружие) · [Material prices](../../GameDesign/Mechanics/Progression/UpgradeResources.md#стоимость-одного-ранга) · [Existing material rows](../ExpeditionLoot/Stage01-CombatMaterials.md#award-rules-and-wiring)

## 16C · Fund both purchases

- [x] Reopen the normal Table catalog, Supply Vault and Stonebreaker Hunt in the Editor. Read the actual mission definitions, loot profiles, cache bindings and material rows. The pre-16C catalog had a training profile available for authoring. Its ordinary missions awarded Weapon or Support materials. [Existing profiles](../ExpeditionLoot/Stage01-CombatMaterials.md#award-rules-and-wiring)
- [x] Add optional `SupplyVault.TrainingCache` to `Supply.Cache` in `/Game/Maps/TestMaps/SupplyVault`. The bound `BP_ExpeditionLootCache` uses `bRequiresObjective` and `/Game/Data/DataAssets/Expeditions/Loot/DA_LootCache_SupplyVaultTraining` with three fixed `PracticeStone`. On the initial Weapon Search the weapon pickup gates the cache. On the resource replay the required fight gates access. Its volume is separate from the shared nine-item random cache, pickup and exit. The Win64 Table run carried three stones out on each of the two Supply Vault visits. [GS-016](../../OpenItems/GS-016-HeroProgressionPlaytest.md#что-открыто).
- [x] Verify the normal Table opens Stonebreaker Hunt after Liora's committed rescue. The same Win64 campaign earned eight shards through four weapon expeditions and extracted the guaranteed `WatchmanFiringPin` from the objective-gated Hunt cache. A separate clean Weapon Search run verified the warehouse credit on defeat. [Hunt route](../EliteHunt/HuntRoute.md) · [16C results](Acceptance.md#16c-execution-record)

## 16C · Interaction and feedback

- [x] Add `Camp/GirlSaviorCampUpgradeStation.h/.cpp` deriving from `AGirlSaviorCampInteractable`. The saved `/Game/Blueprints/Camp/BP_CampfireUpgradeStation` and `BP_WorkshopUpgradeStation` instances use `Camp.Campfire.Upgrades` and `Camp.Workshop.Upgrades`, native Russian prompts and the existing interaction selection.
- [x] Open the shared `WBP_CampUpgrade`, referenced by `DA_CampPrototype`, through `OpenProgressionStation` and the standard Camp modal path. The Table still opens its three-slot loadout through the existing flow. The purchase view derives verified rank, hero level, experience, stat projection, itemized cost, stock and refusal reason from the campaign and authored assets.
- [x] Validate the configured purchase references and rules. Read names and icons from `DT_UpgradeMaterials`. In-flight confirmation disables purchase. An unresolved write preserves the original operation for retry, and a verified write refreshes the stock and rank. The pilot caps both offers at rank I.
- [x] In rendered PIE open the saved panels through mapped interaction. Verify the level-1 and seven-shard gates, both purchase input paths, the failed-health-write retry, two rapid Workshop clicks, Esc and movement, and the reopened ranks and stock in a fresh process. Automation covers invalid material and offer requests and an uncertain write. The pilot Pistol is already owned on a valid campaign. [16C results](Acceptance.md#16c-execution-record)

## Required skills

- `gamedev-ui-designer`, `gamedev-ux-designer`, `gamedev-accessibility-specialist` and `ue-ui-umg-slate` for the two panels and input. Route the live UI work to `unreal-ui-ux`.
- `ue-actor-component-architecture`, `ue-blueprint-fundamentals` and `ue-data-assets-tables` for the interactions and saved authoring.
- `girlsavior-expedition-content-validation` and `unreal-engine-skills-for-codex:unreal-mcp` for normal-menu and saved-map readback. `ue-pie-python` for the rendered purchase loop.
