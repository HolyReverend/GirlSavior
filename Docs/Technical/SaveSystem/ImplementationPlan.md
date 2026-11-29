# Save system implementation plan

This plan owns [roadmap step 2](../DevelopmentRoadmap.md#step-2-save-system-design) in GirlSavior's UE 5.9 Runtime module. It implements the shared campaign foundation with the current weapons and an isolated settlement test. Later steps connect additional gameplay to the same storage and commit contract.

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
4. Resolve catalog references before loading a campaign for use. The existing Camp definition owns the weapon table and expedition catalog in step 2. Pass it into the load path from Camp, including the table actors and the Development probe that already resolve that asset. The main menu in step 20 needs the same asset assigned once through its bootstrap configuration. Avoid loading from subsystem `Initialize`, which can run before a world or its catalog exists.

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

## S1 execution record · 2026-11-29

S1 is implemented and technically verified against UE 5.9. The baseline was `beed454` on `main`, with the in-progress save-system documentation, existing roadmap edits and untracked `Archive/`. The requested work covered the campaign foundation and isolated checks. S2 owns Camp, expedition and recovery UI integration. S3 owns the settlement replay and two-process packaged playthrough.

- `Save/GirlSaviorCampaignSaveGame.*` defines the first campaign schema. `Save/GirlSaviorCampaignSaveCodec.*` owns envelope, checksum, validation and legacy decode. The v1 weapon-only import is the implemented forward conversion. Bumping the campaign schema requires adding and verifying the next migration.
- `Save/GirlSaviorCampaignSaveSubsystem.*` owns the verified generation, candidate writes, recovery offers and typed loadout confirmation. It initializes on an explicit load with a weapon table or Camp definition. `Save/GirlSaviorCampaignSlotStorage.*` provides test memory storage and Win64 raw slots with a namespace lease. The existing weapon subsystem continues to serve live gameplay through S1.
- Scoped workers implemented the storage adapter and tests. An independent reviewer identified legacy header parsing, recovery identity, record size limits and retry validation gaps. The integrated build includes those fixes.

| Check | Result and evidence |
| --- | --- |
| Before implementing campaign load | `GirlSavior.Save.Campaign.FreshWithoutWrite` failed at opening the empty campaign, as expected. [RED log](../../../GirlSavior/Saved/SaveSystem/S1/Red/Tests.log) |
| `Build.bat GirlSaviorEditor Win64 Development` and `Automation RunTests GirlSavior.Save.Campaign` | Editor build passed. 9/9 passed, including read-back ambiguity, partial write, explicit rollback, future-schema protection, exact legacy import, malformed legacy header and the live disk namespace lease/reopen with a disposable GUID. One test intentionally removes the equipped catalog row and logs a warning. [Build log](../../../GirlSavior/Saved/SaveSystem/S1/Focused/Build.log) · [Automation report](../../../GirlSavior/Saved/SaveSystem/S1/Focused/index.json) |
| `Automation RunTests GirlSavior.` in headless Editor | 40/40 passed, 6 with warnings, zero failed or pending. The engine emitted the two previously recorded startup `Condition failed` diagnostics before the tests. [Automation report](../../../GirlSavior/Saved/SaveSystem/S1/Regression/index.json) · [Test log](../../../GirlSavior/Saved/SaveSystem/S1/Regression/Tests.log) |
| `Build.bat GirlSavior Win64 Development` | Game target build passed. [Build log](../../../GirlSavior/Saved/SaveSystem/S1/Regression/GameBuild.log) |

## S2 execution record · 2026-11-29

Switched the Camp weapon editor and authored weapon searches to the campaign store. The work started from `beed454` on `main` with the S1 code and save-system documentation already present in the worktree.

- The weapon facade exposes verified campaign data. Its original writer has been removed. The legacy class remains readable for import. Camp can confirm a recovery offer, retry the same loadout, or verify an in-flight write when the controller no longer has the draft.
- Extraction checks the campaign, mission, run and destination world. The same verified record grants ownership and contains the run receipt. Reloading and replaying that receipt does not write. Return travel uses the existing result after commit. If verification is uncertain, the outcome panel holds the same request while gameplay and travel wait.
- Scoped workers owned the campaign transaction, Camp modal and rendered probe. Independent review led to a verification-only path after controller replacement, viewport focus restoration and first-available mission selection after recovery.

| Check | Result and evidence |
| --- | --- |
| `Build.bat GirlSaviorEditor Win64 Development` and `Build.bat GirlSavior Win64 Development` | Both targets built successfully. [Editor build](../../../GirlSavior/Saved/SaveSystem/S2/Final/Build.log) · [Game build](../../../GirlSavior/Saved/SaveSystem/S2/Final/GameBuild.log) |
| `Automation RunTests GirlSavior.` | 42/42 passed, 5 with warnings and zero failed or pending. Coverage includes an unchanged loadout confirmation, legacy recovery through the facade, verified and uncertain writes, replay after reload, mismatched receipt and retry of Camp travel. Two known startup `Condition failed` diagnostics preceded the suite. [Automation report](../../../GirlSavior/Saved/SaveSystem/S2/Final/index.json) |
| Rendered PIE `GirlSavior.TestWeaponExpeditions Edges` | 39 checks and three Camp returns passed. Empty early exit did not unlock the shotgun, defeat lost the carried rifle, and a later early exit granted it. [PIE log](../../../GirlSavior/Saved/SaveSystem/S2/Regression/PIE_Edges.log) |
| Rendered PIE `GirlSavior.TestWeaponExpeditions Write` with `-GirlSaviorTestExtractionSaveRetry` | 42 checks and two Camp returns passed. The first exit survived a verified write failure and then a lost read-back. The outcome panel verified the saved reward, unpaused the map and restored the normal return flow. The second route used the confirmed shotgun slot. This fixture used isolated memory storage. [PIE log](../../../GirlSavior/Saved/SaveSystem/S2/Final/PIE_SaveRetry.log) |

S3 owns test resource settlement and the packaged two-process playthrough. Explicit manual focus and Escape acceptance for the Camp recovery dialog remains open.

## S3 execution record · 2026-11-29

The S3 foundation is implemented and verified. The starting revision was `beed454` on `main`, with S1 and S2 present in the existing worktree. Scoped workers implemented settlement and its regression tests, and extended the legacy import probe. An independent review checked the commit, retry and test isolation rules.

The shared settlement command writes final resource credits, a possible weapon unlock and the run receipt together. The live weapon search calls the same command as the Development-only one-resource fixture. An exact replay matches the saved run and reward values. A conflicting replay keeps the current data. The save envelope and payload remain v1.

| Check | Result and evidence |
| --- | --- |
| UE 5.9 Editor build and `Automation RunTests GirlSavior.` | 44/44 passed, including five with warnings. The new cases covered rejection before a valid write, lost read-back after a full write, retry against the approved resource catalog, replay after a fresh GameInstance, and overflow. [Automation report](../../../GirlSavior/Saved/SaveSystem/S3/Editor/index.json) |
| Win64 Development build, cook, stage, Pak, IoStore, package and archive | `BuildCookRun` exited 0 with all six configured maps. The packaged executable in this archive was used for runtime checks. [Packaging log](../../../GirlSavior/Saved/SaveSystem/S3/Packaging.log) · [Win64 build](../../../GirlSavior/Saved/SaveSystem/S3/Win64Development/GirlSavior.exe) |
| Packaged `GirlSavior.TestCampaignSettlement Write` and `Read` | Two processes on the same isolated namespace. `Write` committed 7 units of `SaveTest.Ore` and one receipt at generation 1. `Read` returned `AlreadyApplied` for the same run and rejected 8 units under that run ID. Warehouse, receipt, generation and bank SHA-256 stayed identical. [Write log](../../../GirlSavior/Saved/SaveSystem/S3/Packaged_20261129_092756/Settlement_Write.log) · [Read log](../../../GirlSavior/Saved/SaveSystem/S3/Packaged_20261129_092756/Settlement_Read.log) |
| Packaged `GirlSavior.TestWeaponExpeditions Write` and `Read` | 37 checks and two Camp returns in `Write`. Both final exits succeeded on the saved SupplyVault and AbandonedGuardroom maps. The second process passed 5 checks and restored both rewards, two matching receipts with distinct run IDs, and `Pistol / Shotgun / empty`. Both bank hashes matched. [Write log](../../../GirlSavior/Saved/SaveSystem/S3/Packaged_20261129_092756/WeaponRoutes_Write.log) · [Read log](../../../GirlSavior/Saved/SaveSystem/S3/Packaged_20261129_092756/WeaponRoutes_Read.log) |
| Packaged `GirlSavior.TestWeaponExpeditions Edges` | 39 checks and three Camp returns passed. Empty early exit and defeat gave no weapon. A subsequent early exit with the rifle granted it. [Edges log](../../../GirlSavior/Saved/SaveSystem/S3/Packaged_20261129_092756/Edges_Edges.log) |
| Packaged `GirlSavior.TestWeaponExpeditions LegacyWrite` and `LegacyRead` | 10 and 8 checks passed in separate processes. The newer legacy v1 bank imported all three weapons and `empty / AssaultRifle / Shotgun`. Both cards reflected ownership after restart. Both legacy files and the generation-1 campaign bank kept their hashes. [Import log](../../../GirlSavior/Saved/SaveSystem/S3/Packaged_20261129_092756/Legacy_LegacyWrite.log) · [Reopen log](../../../GirlSavior/Saved/SaveSystem/S3/Packaged_20261129_092756/Legacy_LegacyRead.log) |
| Direct map entry regression | A separate isolated PIE run entered SupplyVault and AbandonedGuardroom without the Camp handoff. Both maps blocked movement and gameplay input. The fixture created no campaign save files. [Direct map log](../../../GirlSavior/Saved/SaveSystem/S3/Editor/PIE_DirectMaps.log) |

All seven packaged launches used `/Game/Maps/TestMaps/CampPrototype`. Separate fixtures used their own `-UserDir` and `-GirlSaviorWeaponTestProfile` GUID. Each `Read` reused only its matching fixture. The weapon checks rendered a viewport with automated input and UMG actions. The settlement check used `-NullRHI`. [Executable and bank SHA-256 evidence](../../../GirlSavior/Saved/SaveSystem/S3/Packaged_20261129_092756/BankEvidence.json)

## Persistent sessions and deferred reset · 2026-11-29

Ordinary Play In Editor previously selected a memory backend. It now uses its own disk banks so stopping Play or closing Editor leaves the confirmed weapons and expedition receipts available to the next Camp session. The Table loads the verified campaign on opening. This change cannot recover progress from prior PIE sessions that ended while using memory storage.

Trusted weapon searches now commit a receipt for an empty return or defeat as well as for a weapon extraction. The receipt records the mission, run, outcome and awarded weapon. A successful read restores this outcome data and weapon ownership with the campaign. Full result-screen restoration and detailed death summaries remain in the later results work.

`sv_savedelete` queues deletion of the current profile for normal session shutdown. The native test verifies both disk banks and eligible legacy files remain during the session, then disappear on shutdown. A subsequent GameInstance starts with the pistol and an empty receipt list. [Gameplay cheats](../Cheats.md)

| Check | Result and evidence |
| --- | --- |
| UE 5.9 Editor build and `Automation RunTests GirlSavior.` | 45/45 passed, including five with warnings. [Automation report](../../../GirlSavior/Saved/SaveSystem/SessionPersistence/Editor/index.json) |
| Ordinary PIE, two Editor processes | Both weapon routes returned to Camp and the second process restored the two receipts, both unlocks and the confirmed slot order. The `CampaignPIE_A/B` checksums matched and no test GUID was passed. [Write log](../../../GirlSavior/Saved/SaveSystem/SessionPersistence/Fixtures/0dc250bf3c8541c6965f74e46708de81/Evidence/PIE_Write.log) · [Read log](../../../GirlSavior/Saved/SaveSystem/SessionPersistence/Fixtures/0dc250bf3c8541c6965f74e46708de81/Evidence/PIE_Read.log) |
| PIE reset | The console command left both bank files byte-identical until Stop. Both files disappeared at Play shutdown. [PIE reset log](../../../GirlSavior/Saved/SaveSystem/SessionPersistence/Fixtures/0dc250bf3c8541c6965f74e46708de81/Evidence/PIE_Reset.log) |
| Packaged Win64 Development | BuildCookRun exited 0. The rendered Edges run passed 41 checks and three returns with distinct receipts for an empty exit, defeat and rifle extraction. A separate process issued the cheat and quit. Both fixture banks were removed during shutdown. [Win64 build](../../../GirlSavior/Saved/SaveSystem/SessionPersistence/Win64Development/GirlSavior.exe) · [Packaging log](../../../GirlSavior/Saved/SaveSystem/SessionPersistence/Packaging.log) · [Edges log](../../../GirlSavior/Saved/SaveSystem/SessionPersistence/Fixtures/0dc250bf3c8541c6965f74e46708de81/Evidence/Packaged_Edges.log) · [Packaged reset log](../../../GirlSavior/Saved/SaveSystem/SessionPersistence/Fixtures/0dc250bf3c8541c6965f74e46708de81/Evidence/Packaged_Reset.log) |

Every runtime check used its own test `-UserDir`. The packaged run also used a disposable test GUID. [Bank checks](../../../GirlSavior/Saved/SaveSystem/SessionPersistence/Fixtures/0dc250bf3c8541c6965f74e46708de81/Evidence/BankEvidence.json)

## Later integration

| Roadmap step | Added through the shared contract |
| --- | --- |
| 3–4 | Run bag and resource rules in their systems. Terminal commit joins credited resources, experience when available, unlocks, checkpoint clearing and the pending result. |
| 5–6 | Permanent rescued roster and real support selections. Evacuation commits the permanent unlock and stable objective receipt. |
| 8–12 | Local owners expose typed state for hazards, buffs, choices, route layout and experience as each mechanic arrives. |
| 13 | Build and restore the complete expedition checkpoint through the existing launch/claim flow. |
| 15–19 | Confirm purchases with their cost. Add scene position, completed choices, relations and requests through typed mutations. |
| 20 | Connect New Game, Continue, recovery and confirmed settings to the menu. |
