# Catalogs, launch and persistence

## Content

Follow [AuthorRuntimeExpeditionReturns.py](../../../GirlSavior/Tests/AuthorRuntimeExpeditionReturns.py) from `/Game/Data/DataAssets/Expeditions/DA_ExpeditionCatalog` to each card and its assembly catalog. Inventory saved template, payload and definition references before editing. Extend the authoring workflow using [AuthorRunawayKey.py](../../../GirlSavior/Tests/AuthorRunawayKey.py) and [AuthorRuntimeExpeditionBranches.py](../../../GirlSavior/Tests/AuthorRuntimeExpeditionBranches.py) as references. Preserve existing Hunt IDs for replay. Add missing compatible tier I gate rows to every region using stable identifiers and existing definitions. Check both table and replay settings. No new art or per-map hand-placed gate is planned.

In Unreal Editor validate the medium straight module, approach side, action, safe retreat, chest and actual controlled opening in every admitted rotation. Reuse the existing room Blueprint and interaction actors. Check the end modules for Plates, Chests, Mirrors and Gallery, including tier selection. Save only changed packages, reopen and repeat validation. Run authoring again to prove no duplicate rows. Verify cooked references from each normal mission entrance.

## Multiple active puzzles

Trace TryProjectPuzzle and the final candidate check in GirlSaviorMissionRouteGenerator.cpp into GirlSaviorExpeditionLaunchAssembly.cpp. The current optional Layout.Puzzle requires one projected payload. Short plans with only a standard side challenge may have none. A gate and Plates require two. Preserve all resolved payloads keyed by room and puzzle identity through synchronous and asynchronous builds, materialization, source registration, gate lookup and reward binding. Reuse the existing runtime puzzle collection. Keep the separate side challenge handlers for Chests, Mirrors and Gallery. Each room registers once and only its own gate may change.

Restore saved geometry, source IDs, definition, tier, pose, solve state, gate, chest and loot ledger without redrawing. Keep per-family rules for transient progress. Clear old bindings on unload before rebinding. Compare current and earlier records with and without gates. If serialization changes, version the affected record and adapt legacy single entries at read time. Keep old plans under their recorded rules. Never regenerate a suspended expedition to meet the new threshold. Test a failed write and retry against the [campaign storage guidance](../Lessons/CampaignStorage.md#preserving-the-commit-boundary-during-failures).

## Required skills

Use `ue-data-assets-tables` for catalog rows, `girlsavior-expedition-world-assembly` for binding and reload and `ue-serialization-savegames` for migration and compatibility.
