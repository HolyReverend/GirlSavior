# L1 · Combat materials and catalog

**Status** — Implemented and verified in Unreal Editor 5.9 on 2026-11-29.

**Depends on** [Shared architecture](Architecture.md) and the existing [weapon search and campaign](../SaveSystem/GameplayIntegration.md#camp-and-weapon-search-integration).

## Required skills

Use `ue-cpp-foundations`, `ue-actor-component-architecture`, `ue-data-assets-tables`, `ue-testing-debugging`, and `ue-serialization-savegames` for the reflection fixture. Use `unreal-engine-skills-for-codex:unreal-mcp` for live texture import, Data Table/Asset authoring and map checks. Use other relevant skills as needed. [Project routing](../../../Codex/UnrealSkills.md)

## Material content

- [x] Create `FGirlSaviorMaterialRow : FTableRowBase` in `GirlSaviorLootDefinitions.h`. Give it `DisplayName`, `ShortName`, `Description` (`FText`), `Icon` (`TObjectPtr<UTexture2D>`), `Group` (`Training`, `Weapon`, `Support`, with `Construction` reserved for its first data), `Tier` (`Ordinary`, `Special`, `Unique`), and `DisplayOrder` (`int32`). IDs are Data Table row names. Store authored display text in the table with Unreal localization support. Use each source description verbatim. Leave truncated names to layout. [Source names, descriptions and art](../../GameDesign/Mechanics/Progression/UpgradeMaterialCatalog.md)
- [x] Import the 15 original 256 × 256 PNGs from `Arts/Items/UpgradeMaterials/` into `/Game/Art/Textures/UI/Materials/`, retaining their basenames. Set `sRGB = true`, `Compression Settings = UserInterface2D (RGBA)`, `Texture Group = UI`, `Mip Gen Settings = NoMipmaps`. Inspect transparent edges at 24–32 px on a dark UI surface. Create `/Game/Data/DataTables/DT_UpgradeMaterials` with the following row order. The table owns hard icon references for this small catalog. Make the enabled profile a reachable asset from the mission so the cooker can follow the reference chain.

| DisplayOrder | Row ID and PNG suffix after `T_UI_Upgrade_` | Short name for feed |
| ---: | --- | --- |
| 10 | `PracticeStone` | Тренировочный камень |
| 20 | `EmberCrystal` | Угольный кристалл |
| 30 | `TwilightAlloyShard` | Сумеречный осколок |
| 40 | `HardenedCore` | Закалённый сердечник |
| 50 | `EchoThread` | Нить эха |
| 60 | `ResonancePrism` | Призма резонанса |
| 70 | `WatchmanFiringPin` | Ударник дозорного |
| 80 | `ThunderIronBolt` | Затвор громового железа |
| 90 | `RunicBurstRegulator` | Регулятор очереди |
| 100 | `StormVein` | Грозовая жила |
| 110 | `SparkAmber` | Искровой янтарь |
| 120 | `TargetingRune` | Прицельная руна |
| 130 | `RunicFlywheel` | Рунный маховик |
| 140 | `WardWax` | Обережный воск |
| 150 | `BarrierBronzePlate` | Пластина заслона |

## Award rules and wiring

- [x] Create `UGirlSaviorCombatLootProfile : UDataAsset`. Fields are `MaterialTable`, `OrdinaryMaterialId`, `OrdinaryUnitsPerRoom = 3`, `CountingMode` (`TotalKills` or `PerRole`), `TotalKillsPerAward`, and `KillsPerAwardByRole`. An award is one unit. Give all editable fields, including nested fields used in Data Assets, Russian parameter comments. `ValidateProfile(FText& OutError) const` checks row structure, nonempty names/descriptions/icons, unique positive display order, the ordinary row and its tier, a positive cap, and complete positive cadence values for the chosen mode. Reuse that validation in runtime and `IsDataValid`.
- [x] Create profiles in `/Game/Data/DataAssets/Expeditions/Loot/`. `DA_CombatLoot_Training` uses `PracticeStone` and every second credited ordinary kill across roles. `DA_CombatLoot_Weapon` uses `TwilightAlloyShard` with Pursuer 2, Shooter 1, Charger 2. `DA_CombatLoot_Support` uses `EchoThread` with Pursuer 2, Shooter 2, Charger 1. Keep the cap at 3 for all. Validate all three profiles in content tests and enable only the weapon profile on `DA_Expedition_SupplyVault` for the pilot. Source [cadences and economy](../../GameDesign/Mechanics/Progression/UpgradeResources.md#добыча-с-врагов).
- [x] Add optional `CombatLootProfile` to `UGirlSaviorExpeditionDefinition` and its `FGirlSaviorExpeditionSpec`. Populate in `MakeSpec`, validate in definition/launch admission, preserve the reference through `FGirlSaviorExpeditionLaunch`, and initialize the loot component from the consumed launch in `AGirlSaviorCombatEncounter`. Initialize before enemies or input can act. A null profile leaves existing maps unmodified. An invalid configured profile rejects launch through the existing admission error path. Confirm the Supply Vault room list uses stable, unique, nonempty `AGirlSaviorCombatRoom::RoomId` values in the actual map.
- [x] In `GirlSaviorEnemyCharacter.cpp`, pass `FGirlSaviorDamageResult` through `HandleDeath` → `AGirlSaviorCombatEncounter::NotifyEnemyKilled`. Preserve existing structural required-enemy accounting and unregister behavior. Only a registered enemy with a newly processed `Applied` result and `bKilled` can create credit. Dedupe at the live enemy record before dispatch. `SourceFaction == Hero` is the existing durable attribution for hero and hero-owned support damage. Keep `SourceId` for diagnostics and future XP. Future support damage producers must set Hero faction and the ability ID before `ResolveDamage`, even if the ability actor is later destroyed. Stage tests inject that source through the normal damage receiver. The current support set has no lethal damage producer. [Damage values](../../../GirlSavior/Source/GirlSavior/Combat/GirlSaviorDamageTypes.h)
- [x] Give `FLiveEnemy` an immutable `LootRoomId` at `RegisterEnemy`. For placed enemies use the authored room found at registration. For wave enemies pass the reserved encounter room from `GirlSaviorCombatWaves.cpp`, including when an adjacent entrance was used to spawn. Keep the existing mutable `Room` for movement and retirement. A validated roomless fixture has no award. Missing room ownership on an enabled combat room is an authoring or spawn error. Despawn, rejected damage and enemy/neutral kills do not update the loot ledger. Record confirmed kill credit independently of drops so the future XP consumer still receives post-cap kills. [Registration and waves](../../../GirlSavior/Source/GirlSavior/Encounters/GirlSaviorCombatWaves.cpp)
- [x] In `RecordCreditedOrdinaryKill` compute a candidate with incremented total and role count. Use the new total modulo cadence for training, or the new role count modulo its cadence for weapon/support. If due and below cap, apply `+1` material and increment `OrdinaryUnitsAwarded` together with the counters. If not due or already capped, retain the counted kill with no loot event. Use checked arithmetic, with no partial mutations on invalid values. Retain the ledger through backtracking and reinforcement waves. Keep elite and mission-completion rewards independent of the ordinary room budget when introduced.

## Checks

- [x] `GirlSavior.Expedition.Loot.CombatCadence` in `Tests/ExpeditionLootTests.cpp`. Training with mixed roles awards on kills 2, 4 and 6. Weapon sequence Pursuer, Shooter, Pursuer, Charger, Charger gives three units. Support sequence Charger, Shooter, Pursuer, Shooter, Pursuer gives three units. A later eligible kill increments credit with zero loot. Neutral lethal and despawn grant nothing. Add a real hero hit and a support-attributed result through the damage receiver. Repeat a processed callback and cross a room boundary before a kill. Neither can grant an extra reward. A different room receives its own budget. Use the existing combat suites for damage, wave and door regressions.
- [x] `GirlSavior.Expedition.Loot.Catalog` validates the three profiles and 15 definitions and rejects a missing icon, invalid cadence and unknown award row. Verify cooked textures in L4. `GirlSavior.Expedition.Loot.Snapshot` round-trips a ledger with mixed roles and a bag count through UE SaveGame memory bytes, restores in a fresh owner without emitting an award, then continues correctly from odd kill counts and a spent cap. Invalid count or room leaves valid state untouched.
- [x] In Supply Vault PIE, kill the two pursuers and one shooter in `Supply.Storage`. Expect two shards. Backtrack and check the count is retained. Supply Vault runs with waves disabled and its authored roster stays intact. For the cap and reinforcement check use a transient combat fixture registering four eligible shooters in one room under the weapon profile, at least one through wave registration after leaving and re-entering. Expect four credits and three shards. Compare bag and room counts through the test or Development diagnostics. Use L3 for player-visible bag acceptance. Run the [stage verification](ImplementationPlan.md#acceptance-and-evidence).

## Execution record · 2026-11-29

Started from `1b53ca5` with existing documentation and art changes in the shared worktree. The stage used their approved catalog and plan. The primary owned C++, builds and Editor runs. Bounded workers prepared the catalog authoring script and automation fixtures. A separate review led to copying the validated award tuning at run admission so changes to the Data Asset take effect with the next run. Build and authoring evidence is under `GirlSavior/Saved/ExpeditionLoot/L1/`.

| Check | Result |
| --- | --- |
| Editor build, UE 5.9 Win64 Development | Passed. [Build log](../../../GirlSavior/Saved/ExpeditionLoot/L1/BuildAccepted.log) |
| Author and reload material assets | Imported 15 transparent PNGs and saved the catalog, three profiles and Supply Vault binding. A fresh Editor verified the saved IDs, texture import settings and dimensions, all three `FText` fields per row and the mission link. [Authoring log](../../../GirlSavior/Saved/ExpeditionLoot/L1/Authoring/Author.log) · [PIE log](../../../GirlSavior/Saved/ExpeditionLoot/L1/PIEFinal/PIE.log) |
| `Automation RunTests GirlSavior.` | 49/49 passed, including five with warnings. The four loot tests passed without warnings and cover cadence, real damage and support attribution, stable room identity and cap, asset validation and a reflected SaveGame memory round trip. The pre-import run failed on the expected missing material table. [Final report](../../../GirlSavior/Saved/ExpeditionLoot/L1/RegressionAccepted/index.json) · [Pre-import report](../../../GirlSavior/Saved/ExpeditionLoot/L1/PreContent/index.json) |
| Rendered PIE, `GirlSavior.TestWeaponExpeditions Write` | 46 checks passed with two returns to Camp. Real shots killed the two pursuers and one shooter in `Supply.Storage`. The bag held two shards before and after backtracking. The rifle route had loot disabled. The existing verified save failure and ambiguous-write retry checks passed. The run used a disposable profile and user directory. [PIE log](../../../GirlSavior/Saved/ExpeditionLoot/L1/PIEFinal/PIE.log) |

The small-icon contrast was inspected on the [source contact sheet](../../../Arts/Items/UpgradeMaterials-Preview.png). Cook validation and the player-facing bag remain in L4 and L3 respectively. Campaign schema stays v1. The SaveGame round trip exercises only the loot snapshot. [Campaign handoff](Architecture.md#campaign-handoff)
