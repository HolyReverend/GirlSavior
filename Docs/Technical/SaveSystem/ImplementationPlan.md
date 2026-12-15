# Save system implementation plan

This plan records the existing storage and recovery design. The [seamless transition plan](../SeamlessExpeditions/ImplementationPlan.md) owns the planned campaign save reset and the new active, suspended and Continue state.

This plan owns [roadmap step 2](../Roadmap/PlayableBaseline.md#campaign-save-design-and-rollout) in GirlSavior's UE 5.9 Runtime module. It implements the shared campaign foundation with the current weapons and an isolated settlement test. Later steps connect additional gameplay to the same storage and commit contract.

| Implementer question | Specification |
| --- | --- |
| Where does each value live and how is new content added? | [Ownership, schemas and content IDs](Architecture.md) |
| How are records loaded, committed, recovered and imported? | [Storage and migration](Storage.md) |
| How do maps, results, checkpoints, scenes and menus use those records? | [Gameplay integration](GameplayIntegration.md) |

## Step 2 implementation order

### S1. Campaign data and storage

1. Add `Save/GirlSaviorCampaignSaveGame.h` and the reflected record types in the `GirlSavior` module. Use the field layout and defaults in [Architecture](Architecture.md#campaign-schema). Reuse `FGirlSaviorWeaponLoadout`.
2. Add `Save/GirlSaviorCampaignSaveSubsystem.h/.cpp` and keep the slot I/O and record codec private to `Save/`. Obtain the subsystem from the current `UGameInstance`. Keep storage selection, validation, loading and candidate publication in one owner. Start with Win64 local storage and the project isolation rules in [Storage](Storage.md).
3. Implement and test presence classification, envelope validation, ordered schema migration, highest-generation selection, commit and recovery before wiring a gameplay caller. Use a storage seam supporting fresh disposable GUID namespaces and in-memory fault injection. Use a real legacy `USaveGame` class in migration fixtures. Create initialized GameInstances for subsystem tests or inject the campaign dependency into existing unit fixtures that create an uninitialized GameInstance. Close the previous owner and release the storage lease before opening the same disk namespace again.
4. Resolve catalog references before loading a campaign for use. The existing Camp definition owns the weapon table and expedition catalog in step 2. Pass it into the load path from Camp, including the table actors and the Development probe that already resolve that asset. The main menu in step 24 needs the same asset assigned once through its bootstrap configuration. Avoid loading from subsystem `Initialize`, which can run before a world or its catalog exists.

### S2. Switch the existing weapon entry points

1. Keep `UGirlSaviorWeaponProfileSubsystem` as the typed weapons facade. Delegate load, getters, changes and test namespace selection to the campaign subsystem. Move its old slot reader to the importer. Preserve the legacy `UGirlSaviorWeaponSaveGame` class and its reflected v1 layout. Remove the old writer after moving current callers and fixtures.
2. Route the existing Camp loadout confirmation through an ordered-slot commit. Stage and validate the proposed set. On successful write close the widget through the existing controller path. On failure retain the draft and the last confirmed set. Cancel discards the draft. No-op confirmation leaves the generation unchanged.
3. Route the existing extracted-weapon grant through the receipt keyed by the camp-origin `RunId`. Keep mission, world and carried-reward checks at the current encounter/session boundary. Preserve the current schedule for launch, defeat and return while adopting the new writer. Set the runtime reward flag and clear the pending pickup only after a committed or verified duplicate receipt. Retry a failed return as travel only. Keep search card completion derived from ownership.
4. Present the recovery offer and its confirmation through the existing Camp modal flow. Keep the slot editor and expedition launch blocked while a damaged or incompatible campaign is awaiting resolution. Preserve direct combat's starter loadout and Development-only cheat behavior. Direct Demo/combat maps and unclaimed travel do not read or write a campaign just because the GameInstance exists. Camp and its trusted runs are the production entry points in step 2.

### S3. Prove extension and release safety

1. In tests, create an isolated campaign and submit one typed settlement with a fixed run ID and an ordinary approved resource ID and amount. If the resource catalog is not yet implemented, inject a one-row test catalog. Exercise the same candidate, receipt and warehouse mutation used by the future settlement path. Exclude this fixture, entry point and namespace from Shipping.
2. Reload through a fresh GameInstance or packaged process. Repeat the same settlement and verify a single credit and the same receipt. Then retry with a different payload under the same ID and verify a conflict. Inject a failure before and after storage may have accepted the candidate.
3. Exercise both weapon search maps via the Expedition Table. Use a clean isolated namespace and a separate one seeded with the legacy v1 files. Reuse the Development command `GirlSavior.TestWeaponExpeditions` in its `Write`, `Read` and `Edges` modes. Extend the fixture for legacy import with an empty leading slot, separately from the clean-route playthrough. Retain the existing Camp and direct-combat checks. Existing maps and Blueprint names under `TestMaps` serve regression purposes. Use gameplay names without `Prototype` for classes, Blueprints and widgets introduced or promoted into player-facing save, load and resume flows. [E3 commands and fixtures](../WeaponExpeditions/ImplementationPlan.md#verification-commands)

## Acceptance before closing step 2

| Check | Expected result |
| --- | --- |
| Start Camp with both campaign and legacy pairs missing | Owns only `Pistol`, with slot 1 filled and slots 2–3 empty. A deliberate first commit establishes the campaign. A direct map start produces no save. |
| Import legacy v1 with two generations, ownership of all three weapons, empty slot 1 and deliberately ordered slots 2–3 | The latest valid legacy generation is imported. After two launches the exact slot layout and ownership survive. Both legacy byte sequences are unchanged and both search cards reflect ownership. |
| Confirm a new set, then cancel a different draft or inject a write failure | Only the successfully confirmed set is used on the next Camp visit and next launch. Active slot switching during combat never edits Camp slots. |
| Extract Shotgun and AssaultRifle across both authored routes | Grants are saved before travel. An empty exit or defeat grants no carried weapon. A failed save can be retried on the same route, and a failed return retries travel. Restart restores both unlocks without auto-equipping. |
| Replay the test settlement after restart | Warehouse credit remains exact and the duplicate returns the same receipt without incrementing generation. A different payload under the same key is rejected. Step 4 adds the dismissal and reopen check with the real result screen. |
| Inject failed writes, truncated records, corrupt checksums, and read-back ambiguity | The last verified generation stays intact. A complete candidate is rediscovered and applied once. A failed write leaving the older valid partner intact can be retried. Recovery can be offered with the prior valid record. Add stale completion checks when introducing async I/O. |
| Open a valid future schema or two unreadable campaign records while a legacy profile exists | Return compatibility or damage status, preserve both stores, and avoid implicit rollback, import or reset. |
| Add a same-schema weapon or resource definition | The real catalog resolves its stable ID through the same read, commit and reload path, with no campaign serializer or schema change. |
| Run existing weapon, travel and Camp regression suites and package Win64 Development | Inspect the real automation report and verify the two-process packaged restart. Isolate every destructive fixture and every PIE instance. |

Run `Automation RunTests GirlSavior.` and inspect the finished report. Record verified commands, fixtures, versions and results in this plan at implementation time. [GS-022](../../OpenItems/GS-022-SaveProgressPlaytest.md) remains the end-to-end acceptance card.

## Delivery evidence and later integration

Use [Step 2 acceptance](Acceptance.md) for the S1–S3 build, migration, weapon routes, persistent PIE banks and deferred reset. [Save integration](GameplayIntegration.md) routes to the current owners for settlement, rescue, Camp purchases, checkpoints and the planned story and menu work. [Current roadmap](../DevelopmentRoadmap.md)
