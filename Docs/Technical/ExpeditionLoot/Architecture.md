# Expedition loot ownership and save contract

**Status** — Step 3 architecture and subsequent campaign integration contracts. See the [current implementation](../Architecture.md) for the verified system and asset map.

## Required skills

Use `ue5-architecture`, `ue-cpp-foundations`, `ue-serialization-savegames`, `save-systems` and `ue-testing-debugging`. Follow the [project routing](../../../Codex/UnrealSkills.md) and add skills for the implementation surface you touch.

## Owners and API

Keep the existing `GirlSavior` module. Put rule evaluation and mutation in `Expeditions/Loot/` under `GirlSavior/Source/GirlSavior/`. Use `GirlSaviorExpeditionLootTypes.h` for value types, `GirlSaviorLootDefinitions.h/.cpp` for catalogs and profiles, and `GirlSaviorExpeditionLootComponent.h/.cpp` for the run owner. Put loot widget presenters in the existing combat HUD layer. The loot component depends on value types and authored data. Encounter, route and HUD call its API. The component has no includes or references back to those callers.

| Owner | Responsibility |
| --- | --- |
| `UGirlSaviorExpeditionLootComponent`, default subobject of `AGirlSaviorCombatEncounter` | One active run's bag, room award counters, resolved cache awards and claimed source IDs. Game-thread writes. Initialize once with the verified launch `RunId` and validated route data. Reset on teardown or verified completion. |
| `AGirlSaviorCombatEncounter` | Admits the launch, owns enemy/wave lifetimes, supplies one confirmed kill result and its reward room ID, and freezes the outcome snapshot. |
| `AGirlSaviorExpeditionRoute` | Resolves the single interaction candidate, conditions and range. Submits awards to the loot component and derives open/collected visuals and pending weapon from that component on loot-enabled maps. |
| `AGirlSaviorCombatHUD` / `AGirlSaviorPlayerController` | The controller owns hold input and the active key display name. The HUD reads the bag on attach and each commit. The bag widget projects the compact counters and held rows from the same view. The feed widget uses the commit's positive deltas, and the HUD owns its one-shot game-time timer. |
| `UGirlSaviorCampaignSaveSubsystem` | Owns the durable campaign, warehouse and result receipts. Consumes typed value data at settlement and checkpoint boundaries. |

```mermaid
flowchart LR
  Combat[Confirmed credited kill] --> Loot[Run loot component]
  Route[Validated interaction] --> Loot
  Catalog[Item table and loot profiles] --> Loot
  Loot -->|Committed batch and read model| HUD[Bag and feed]
  Loot -->|Frozen bag at outcome · step 4| Save[Existing campaign subsystem]
  Loot <-->|Run loot snapshot · step 13| Checkpoint[Coordinated expedition checkpoint]
  Checkpoint --> Save
```

### Value types

Use reflected nested types for snapshot fields. These types are planned names. `FGirlSaviorRunLootSnapshot` holds `RunId` (`FGuid`), `MissionId` (`FName`), `Bag`, `CombatByRoom`, and `Caches`. `FGirlSaviorRunBagState` holds `TMap<FName, int32> MaterialCounts` and `TArray<FGirlSaviorRunFind> IndividualFinds`. One run find has `FindInstanceId` (`FGuid`), `FindKind` (initially `Weapon`), `DefinitionId` (`FName`, from `DT_Weapons` for a weapon) and the route-local interaction `SourceId` (`FName`). Keep finds individually identifiable. A weapon find is unique by both source and weapon ID within the pilot. Derive collected state from the find's source ID while the run is active.

`FGirlSaviorRoomLootState` holds `CreditedOrdinaryKills`, `KillsByRole` keyed by `EGirlSaviorEnemyRole`, and `OrdinaryUnitsAwarded`. `CombatByRoom` is keyed by authored `RoomId`. `FGirlSaviorRunCacheState`, keyed by authored `CacheId` under `Caches`, holds the ordered `ResolvedAwards` (`TArray<FGirlSaviorMaterialAward>` with ID and positive count) and `bOpened`. A rare or unique upgrade material still uses `MaterialCounts`. Individual finds represent things such as weapons, maps or request items, which resolve to permanent effects and may need their own instance identity.

The encounter builds `FGirlSaviorRunLootInit` from the admitted launch and validated route. It contains run and mission IDs, the valid room IDs, the combat profile reference, authored cache bindings and the trusted weapon pickup source-to-row binding. Admission copies the validated award rules and resolves chest rewards into run-local values before activation. Weapon-gated cache IDs require a matching collected weapon when the model applies an opening or accepts an opened snapshot. Keep any retained UObject references in reflected transient fields and serialize the plain snapshot values only.

| API on the loot component | Purpose |
| --- | --- |
| `TryInitializeRun(const FGirlSaviorRunLootInit& Init, FText& OutError)` | Validate run, definitions and source keys. Resolve all chest choices once on a new run. |
| `RecordCreditedOrdinaryKill(FName RoomId, EGirlSaviorEnemyRole EnemyRole)` | Update the existing run's counters and, when due, submit the material increment in the same mutation. Only the authoritative encounter calls this after confirming the death once. |
| `TryOpenCache(FName CacheId, FText& OutError)` / `TryCollectWeapon(FName SourceId, FName WeaponId, FText& OutError)` | Accept a validated route request. Check run is still active, source presence and eligibility in the initialized data, and already collected state. Source range and objective availability stay with the route. Return true only for a newly committed award. |
| `GetBagState() const` / `IsCacheOpened(FName CacheId) const` | Read the current bag and opened state. The bag getter returns a const view for synchronous C++ projection. |
| `CaptureRunLoot() const` / `TryRestoreRunLoot(const FGirlSaviorRunLootInit& Init, const FGirlSaviorRunLootSnapshot& Snapshot, FText& OutError)` | Capture by value at one game-thread boundary. Restore into a fresh owner using the validated definitions and original run identity. Apply the saved resolved cache choices directly. Restore fills the model without raising new award events. |
| `OnRunLootStateReplaced` | Notify attached HUDs after run admission, reset, or successful snapshot restore. Read the new bag immediately and clear transient feed rows and timers. No award deltas accompany this event. |

Use one private batch-apply path. Validate the active run, known IDs, positive units, source state and checked `int32` sums before publishing. Keep ordered entries by first occurrence in the authored grant and combine repeated material IDs within that batch. Apply counters, bag mutations and any source state as one change. Mark zero-award valid kills in counters without publishing. Leave state and UI unchanged on an invalid batch. `OnLootCommitted` is a native multicast delegate broadcasting an immutable `FGirlSaviorLootCommit` after success. The commit carries `RunId`, batch source kind (`Combat`, `Cache`, `Pickup`, with `Objective` reserved for its first producer), an ordered array of positive material deltas or find entries, and world game time in seconds. Use integer counts and `FName` IDs. The HUD resolves icon and copy via the same authoritative definitions. Clear listeners before removing the model owner and ignore callbacks from other runs.

## Campaign handoff

| Roadmap step | Contract |
| --- | --- |
| **3** | Keep the existing campaign schema v1 and A/B storage. Round-trip a reflected loot snapshot through Unreal SaveGame memory serialization and restore it without award replay. In the [repeat-run follow-up](RepeatRuns.md), weapon routes started using the existing receipt to record warehouse credits and any first-time unlock together. |
| **4** | Extend terminal settlement to general missions and the itemized results. Preserve the current weapon route rules. Extraction credits full counts. Defeat credits `Count / 2` per resource ID and loses individual finds. Clear the bag and allow travel after the verified transaction. |
| **13** | Put `FGirlSaviorRunLootSnapshot` inside the full expedition checkpoint. Capture in the same update as the matching enemy, room, objective and route data. Restore after resolving authored definitions and before enabling actor updates, input or HUD subscriptions. Restore the resolved closed-cache reward without reroll, and restore opened visual states without emitting an award. A full checkpoint and its resume destination commit together. |

At step 13 writes occur at validated run start, first entry into a new room, pre-rescue activation, and goal completion under the [game design checkpoint rules](../../GameDesign/Mechanics/Progression/SaveProgress.md#что-сохраняется-в-вылазке). Ordinary deaths, cache opening and other pickups do not schedule a write. A later resume returns to the saved totals, source flags, preselected contents, enemy/wave state and the original run ID. Clear presentation state on restore. A subsequent new award goes through the regular path.

During an uncertain write keep the exact pending snapshot and receipt for reconciliation while gameplay is paused. When a living hero's extraction write is verified to have failed, keep the bag and source state, release the pause and return to active play. A later exit attempt can capture additional loot for the same run. A defeated hero stays in the retry flow with the original snapshot. If the commit succeeds but travel fails, retry travel using the stored result. [Current retry behavior](../SaveSystem/GameplayIntegration.md#camp-and-weapon-search-integration)

Validate the complete snapshot before swapping it into the owner. Check run and mission match, room and source IDs, an exact cache-key set for the saved route, source-to-definition matches for finds, find instance and source uniqueness, positive counts, nonnegative counters and `sum(KillsByRole) == CreditedOrdinaryKills`. Validate stored caps and resolved awards against the supported route/reward revision identified by the checkpoint or an explicit content migration. A later rebalance must preserve an existing valid selection and awarded counts. The loot owner needs the same pinned rules to continue that run. Restore candidate validation leaves the active snapshot untouched on error.

`GirlSaviorCampaignSaveCodec.cpp` owns the structural version branch, `GirlSaviorCampaignSaveSubsystem.cpp` owns campaign publication, and the expedition owner validates resolved route content before apply. Bump schema only when adding durable fields, migrate old campaigns with no active checkpoint and preserve last good banks and future-version protection. Keep existing historical warehouse IDs such as `SaveTest.Ore` readable. Use the live catalog to validate new credits and to resolve stable IDs in active loot after any content migration. [Storage and migration](../SaveSystem/Storage.md) · [Campaign coordination](../SaveSystem/GameplayIntegration.md)

## Extending the system

- Add a stackable material by creating a stable catalog row and referencing its ID in an award profile. The same count map, warehouse transfer and UI projection handle the new ID. Preserve IDs when renaming display text or moving assets.
- Add a cache by placing the same actor class with a new route-local ID and a reusable reward definition. A room or layout change needs an explicit ID mapping if a shipped checkpoint already references the old ID.
- Add a new individual find by extending the find kind and supplying a definition resolver, presentation projection and settlement effect. Store only stable IDs and its occurrence identity. Treat required missing IDs as restore errors and keep the existing save available for recovery.
- Add an unrelated persistent mechanic by providing its own typed block, defaults, validation and migration to the existing campaign or checkpoint schema. Keep object references, widgets, timers and presentation history outside serialized run loot data. [Campaign extension rules](../SaveSystem/Architecture.md#data-driven-content)
