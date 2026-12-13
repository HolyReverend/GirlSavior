# Save ownership and data model

The campaign holds one committed snapshot. A snapshot contains permanent Camp progress, optional expedition and story positions, and a destination for Continue. User preferences live in the engine's user settings. Campaign progress is authoritative in memory after load and after each successful commit. [Game design](../../GameDesign/Mechanics/Progression/SaveProgress.md)

## Lifetimes and ownership

| Lifetime | Owner | Responsibility |
| --- | --- | --- |
| Application and local user | `UGirlSaviorGameUserSettings : UGameUserSettings` in step 24 | Confirmed graphics, audio, input and reading preferences, shared across campaigns. |
| One GameInstance, across `OpenLevel` | `UGirlSaviorCampaignSaveSubsystem` | Loaded committed snapshot, read-only views, candidate transaction, generation, load status, storage namespace and the durable result receipts. |
| One GameInstance, across `OpenLevel` | `UGirlSaviorExpeditionSessionSubsystem` | Trusted launch snapshot, pending destination and token, active run ID, travel attempts and recovery phase. Keeps remembered support slots within the current GameInstance for the same campaign. Rebuilds the expedition handoff from the checkpoint after restart. |
| One GameInstance | Existing `UGirlSaviorWeaponProfileSubsystem` | Typed facade for inventory, slot confirmation, loadout validation and extraction. Read the campaign snapshot on demand. |
| One map | Existing `AGirlSaviorGameMode` and its Camp/combat Blueprint children | Orchestrate map readiness, initial safe spawn, capture/restore gates, local phase and gameplay release. Keep the existing pawn/controller defaults. Use the existing encounter and route as map coordinators. |
| One map or pawn | Encounter, Route, room actors, pawn and its components | Own active enemies and waves, doors, pickups, objective state, health, weapon instances, current slot and timers. Supply typed values when the map coordinator captures a checkpoint. |
| One view or scene visit | Camp controller, scene controller and widgets | Own focus, draft selections, input mode and presentation. Read committed state and call typed gameplay operations. |
| Content packages | Data Tables, Data Assets and authored map references | Define IDs, tuning, visuals, assets and defaults. Runtime consumers resolve IDs after load. |

Use `GetGameInstance()->GetSubsystem<UGirlSaviorCampaignSaveSubsystem>()` at the GameInstance boundary. No custom `UGameInstance` class is needed. Declare an initialization dependency only when one subsystem actually uses another during `Initialize`. Store world links used by travel as weak, check world and run identity before applying callbacks, and release bindings on teardown. Fresh GameModes and actors reconstruct their state after travel. [Epic subsystem lifecycle](https://dev.epicgames.com/documentation/en-us/unreal-engine/programming-subsystems-in-unreal-engine) · [Current project architecture](../Architecture.md)

```mermaid
flowchart LR
  Catalog["Data Tables and Data Assets"] --> Systems["Camp, combat and story systems"]
  Systems -->|Typed command or checkpoint| Campaign["Campaign subsystem in GameInstance"]
  Campaign -->|Committed snapshot| Systems
  Campaign -->|A/B banks and mirrored history| Disk["Campaign storage"]
  Campaign -->|Saved destination and IDs| Travel["Expedition session in GameInstance"]
  Travel -->|Trusted handoff| Map["GameMode and map coordinators"]
  Menu["Settings panel"] --> User["Game User Settings"]
  User --> Config["GameUserSettings.ini"]
```

## Campaign schema

`UGirlSaviorCampaignSaveGame` is the serialization object. Its `UPROPERTY()` data is a reflected `FGirlSaviorCampaignState`. The step column identifies when each block was introduced or is planned. The fixed outer record supplies campaign identity, schema version and generation. [Implementation plan](ImplementationPlan.md) · [Record format](Storage.md#record-format)

Schema v4 stores the rescued heroine IDs and the verified rescue objective receipts. An evacuation commits both the heroine and the receipt for the active run in one bank write. A pending evacuation can be verified by readback during terminal settlement. The saved terminal result uses the exact receipt for its run. [Migration](../HeroineRescue/PersistenceAndLoot.md#campaign-write-contract) preserves existing ownership and terminal reports and creates no historical rescue receipt or award. [Rescue persistence and migration](../HeroineRescue/PersistenceAndLoot.md)

The current reader accepts schemas v1 through v20. Verified history pages are shared since v6. Schema v7 admits the Hunt result and marked-elite objective. Schema v8 adds banked experience and the optional experience breakdown and level projections in new reports. Schema v9 adds durable Camp rank purchase receipts. Schema v10 adds the typed active expedition record. Schema v11 adds Resource Gathering to checkpoints and settlement. Schema v12 adds construction levels and receipts. Older campaigns start with Table I and an unbuilt shelter. Schema v13 adds Reconnaissance and region access. Schema v14 adds conversation checkpoints, read marks and story completion receipts. Schema v15 adds relationships. Schema v16 adds personal requests and support ranks. Schema v17 admits direct Story resume and records the campaign ID replaced by a New Game transaction. Schema v18 adds served expedition lessons. Schema v19 stores the last admitted course per card and region. Schema v20 adds the optional v11 runtime-generated checkpoint and retains the existing legacy checkpoint wire forms. The first verified write after opening an older schema uses the current version. [Story persistence](../VisualNovel/CampaignPersistence.md) · [Retention and retry rules](Storage.md#expedition-history-retention) · [Runtime checkpoint](../RuntimeExpeditionGeneration/CheckpointAndContinue.md)

| Block | Saved values | Stage |
| --- | --- | --- |
| Resume | `ResumeDestination` enum `Camp`, `Expedition`, `Story`. The destination selects a restore path. Camp shows a pending result first. | Steps 2, 17 and 24 |
| Permanent weapons | Owned weapon row IDs and existing `FGirlSaviorWeaponLoadout` with its three ordered slots and valid gaps. Defaults own only `Pistol` and equip it in slot 1. | Step 2 |
| Warehouse | `TMap<FName, int32>` counts for stackable resources, with absent entries meaning zero. Later store unique finds separately, using a stable instance ID and definition ID when individual identity matters. | Step 2 test credit. Live rules in steps 3–4. |
| Receipts | Typed operation kind and stable occurrence ID, with the canonical request fields needed to detect conflicts and an immutable applied outcome. Begin with extracted-weapon and test/settlement data. Retain durable keys after UI dismissal. | Step 2 and extension by domain. |
| Permanent progression | Store banked hero XP, including earnings after the displayed level reaches its cap. Store Camp pilot ranks and their operation receipts in the same commit as the warehouse debit. Store rescued heroine IDs, and add support ranks, construction levels and region and route flags with their owning systems. Derive levels, stats and access from the applicable rules. | Steps 6, 16 and later progression |
| Last expedition result | Optional summary plus pending display state, keyed to the committed run. Store historical totals, awarded/lost entries, cause of death, levels before/after, source XP and unlocks so reopening the report shows what happened at commit. | Step 4, extend with each mechanic. |
| Expedition | Optional `FGirlSaviorExpeditionCheckpoint` with the original `RunId`, mission, route, marker and coordinated snapshot. Use an explicit presence flag with the struct for reflected storage. | Step 17 |
| Story | Optional `FGirlSaviorStoryCheckpoint` with scene, line, typed draft choices and the visit facts needed to reconstruct the branch and its available choices. Persist read line IDs, completed outcomes, heroine relationships and request state under Camp progress. Use scoped line IDs in each scene. | Steps 21–23 |

Store enums, counts, IDs, value structs, transforms where required and bounded remaining durations. Keep live actor and UObject references, widgets, timer handles, delegates, cached stats, camera transitions and draft Camp UI out of the payload. Persistent fields require reflection in every nested struct. Unreal's standard SaveGame serialization includes non-transient reflected fields. [Epic SaveGame API](https://dev.epicgames.com/documentation/en-us/unreal-engine/saving-and-loading-your-game-in-unreal-engine)

## C++ entry points

| Entry point | Contract |
| --- | --- |
| `EnsureCampaignLoaded` | Resolve the requested namespace once, load and validate the selected catalog data, then return the current load status. A repeat on a ready campaign reads its existing state. |
| `ConfirmCampaignRecovery` | Accept a specific recovery offer, re-check its source and generation, and publish the recovered campaign or import the recovered legacy profile. |
| `TryStartNewCampaign` | Verify the expected identity and generation. Publish fresh Camp defaults, then verify the required mirror before acknowledging replacement of a previous campaign. |
| `GetCommittedCampaignState` | Provide a const view or value copy to ready C++ callers. UI receives read-only projections and localized status. |
| `TryCommitWeaponLoadout` | Accept the proposed ordered slots and the expected campaign ID. Validate and commit only the slot block. Called via the existing weapons facade. |
| `TryCommitCampConstructionPurchase` | Commit construction spending, the new building level and the request receipt together. Exact replay returns the committed result without charging again. |
| `TryCommitExpeditionCheckpoint` | Verify a typed snapshot against campaign, generation and run. Publish the entire checkpoint in one bank write. An exact completed rescue uses the receipt-bearing `TryCommitRescueObjective` overload. A verified terminal result clears the matching checkpoint. [Step 17 contract](../ExpeditionCheckpoints/CampaignTransactions.md) |
| `TryCommitLegacyExpeditionCredits` | Accept the campaign ID, a credit-only receipt and the resource IDs approved by the caller's catalog. Match a historical receipt by run ID and compare reward maps by key and quantity. This compatibility path supports existing receipt replay and isolated fixtures. Managed expedition returns use `TryCommitExpeditionResult` and a full verified report. |

Keep candidate mutations and the common commit routine private. Expose presentation and button actions through existing controllers or their Blueprint-facing APIs. A widget cannot set a field in the campaign or trigger a general-purpose save.

## Data-driven content

Use the existing weapon row names in `DT_Weapons`, mission IDs in `DA_ExpeditionCatalog`, and explicit heroine and ability IDs in their definition assets. Use a regular Data Table row key for uniform item or resource data. Use explicit IDs for authored rooms, doors, markers, rewards and lines where existing assets gain saved state. Route-local keys resolve within their saved route or room scope. Placed objects use designer-assigned IDs, and spawned instances that must survive restore use IDs allocated once by the owning system and included in the checkpoint. Validate uniqueness, required references and cooking during content authoring. Do not use actor labels, display text, pointer values or array offsets as identity.

Use a correctly configured existing table or catalog at each validation boundary. Renaming a display name or moving an asset keeps its saved ID. Renaming or removing a shipped ID requires an old-to-new mapping or an explicit retirement rule in that domain's migration. A required unresolved ID, for example the route marker of an active checkpoint, produces a load error. A deliberately retired optional definition is handled by that migration, preserving recoverable ownership where appropriate. Preserve the old record while diagnosing missing content.

To add a weapon with an existing firing class, add a row to `DT_Weapons`, select its class and parameters, and reference the row ID in the authored reward. The extracted ID goes into the existing ownership array and a later confirmation can place it in any legal slot. Restart resolves that same row. The save schema, writer and Camp widget use the same path. A new stackable resource follows the same pattern through its catalog and the quantity map.

For a new persistent mechanic, define a small typed record in its owning domain, its default and validation, the events that commit it, and how the owner captures or restores it. Add that record to the campaign or checkpoint and supply a migration if its schema changes. Keep storage and recovery unchanged. Central save code never has to inspect a weapon subclass, room Blueprint, item actor, or scene widget to serialize another entry of an existing type. [Project data authoring rules](../../../Codex/DataDriven.md)

## User settings

In [Step 21](../VisualNovel/CampPlayback.md#reader-and-portrait-frame) add `UGirlSaviorGameUserSettings`, register `GameUserSettingsClassName=/Script/GirlSavior.GirlSaviorGameUserSettings` under `[/Script/Engine.Engine]` and obtain the engine-owned instance via `UGameUserSettings::GetGameUserSettings()`. Use typed `UPROPERTY(Config)` fields for reading speed including instant text, auto-read delay and reduced motion. In Step 24 extend the same record with master/music/SFX volumes and use the built-in window mode, resolution and framerate limit. Store the confirmed key overrides by stable mapping ID and slot. At startup, apply those overrides through the Enhanced Input local-player path once its mapping contexts are registered. Keep binding persistence in this settings record.

Sound and reading changes save immediately. Binding changes use a draft, validate conflicting bindings and preserve the escape/back action before applying the confirmed values. For video preview call `ApplyResolutionSettings` without calling `ApplySettings`, which saves. Use a 15-second real-time confirmation so pause cannot freeze the timer. On confirmation use `ConfirmVideoMode` and save. On cancel or timeout restore the previous confirmed display state via `RevertVideoMode` and apply it without saving the preview. Skip writes of other preferences while a resolution preview is active or save only after reverting or confirming that preview. Load and validate settings independently. Campaign commits, New Game and recovery leave settings untouched. [Settings behavior](../../GameDesign/Mechanics/Interface/GameMenus.md#настройки)
