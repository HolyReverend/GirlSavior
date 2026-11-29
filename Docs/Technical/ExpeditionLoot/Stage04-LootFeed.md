# L4 · Loot feed

**Depends on** [L3](Stage03-Bag.md) and the `OnLootCommitted` contract in [loot architecture](Architecture.md#value-types). [Feed design](../../GameDesign/Mechanics/Interface/ExpeditionInventory.md#лента-добычи) · [HUD placement](../../GameDesign/Mechanics/Interface/ExpeditionHUD.md#цель-миссии-и-добыча)

## Required skills

Use `gamedev-hud-engineer`, `gamedev-ui-designer`, `gamedev-accessibility-specialist`, `ue-ui-umg-slate`, `ue-async-threading` for timer lifecycle, `ue-testing-debugging`, and `unreal-engine-skills-for-codex:unreal-mcp` for live widget work. Use other relevant skills as needed. [Project routing](../../../Codex/UnrealSkills.md)

## Unreal implementation

- [x] Add `UGirlSaviorLootFeedWidget` in `Encounters/GirlSaviorLootFeedWidget.h/.cpp`, with `WBP_LootFeed` in `/Game/Blueprints/Combat/UI/`. Compose it under the existing combat HUD. Keep at most five live presentation entries containing row values, `ExpiresAtGameSeconds` and insertion order. Resolve names, icons and displayed positive deltas from the same item definitions used by the bag. Use `ShortName` for materials and the weapon table name for the weapon find. Use `За цель` only for `Objective`. Draw a neutral square if the item's optional icon is missing.
- [x] Have the HUD feed on `OnLootCommitted` in the active run. Insert each normalized batch entry at the top in commit order, so the last applied entry is topmost. Keep separate rows for separate receipts of the same ID. A single batch with duplicate IDs produces one row with its combined quantity. Evict the oldest immediately when capacity is exceeded. Use the commit's game-time sample plus `3.0` for each entry. Register one one-shot `FTimerManager` timer for the nearest expiry. Remove every due entry when it fires and reschedule to the next expiry. Cancel the handle on teardown, run reset and restore. Preserve rows during engine pause, including a paused save retry. Clear them on a terminal phase or a save wait that could not pause the world. Reopening the bag leaves all deadlines intact.
- [x] Mount the feed under mission and exit information in the right HUD column. Leave the lower-right space free for support cards. Collapse the feed when empty and make it hit-test invisible otherwise. Give names room to wrap and keep the positive number in a separate column. Keep interaction prompts in the upper panel.
- [x] Initialise with an empty feed on HUD attach or restore. Feed entries are transient UI. After restore the bag reads its restored state and the first new grant follows the same event path. A Development fixture exercises the `Objective` format until a later stage adds a gameplay producer.

## Checks

- [x] `GirlSavior.Expedition.Loot.Feed` drives arrivals at game seconds 0.0, 0.2, 0.4, 0.6, 0.8 and 1.0. At 1.0 display arrivals 6–2 newest first. At 3.2 remove arrival 2, and by 4.0 all rows expire. Test a `+3` in one batch, a two-item batch, two separate receipts for the same item, the objective label and a reset. Validate bag totals independently of the feed's lifetime. In the rendered probe, pause at 2.0 for five real seconds and verify the order and remaining game time stay unchanged.
- [x] Run the unchanged Supply Vault roster from Camp with the bag held. Compare real combat, pickup and cache events with bag totals. Use a rendered Development fixture that submits six deterministic grants through the loot component. Verify controls, mission and exit cues, all five entries and the center view. Check closed and empty states, restore without historical rows, and the next new grant. Capture both L3 resolutions and run the [final checks](ImplementationPlan.md#acceptance-and-evidence).

## Execution record · 2026-11-29

Started from `1b53ca5` with L1–L3 present as local work. The primary owned the gameplay implementation, assets, build and acceptance. Bounded workers wrote the feed automation and rendered route probe. Independent review found that a paused extraction save should retain rows, which is now covered by the phase handling.

The feed consumes normalized deltas, and the bag reads the committed totals. The loot model separately publishes run state replacement after admission, reset or successful restore. The HUD clears the timer and feed on replacement and immediately reprojects the bag. The fixture restores the original loot before extraction so its synthetic grants stay out of the return flow.

The authoring commandlet created the native-derived Blueprint and saved its class on the existing HUD. The L3 mounting-assembly placeholder was changed to a symbol supported by the cooked font. The feed's fallback uses a UI shape independent of the font.

| Check | Result |
| --- | --- |
| UE 5.9 Editor Win64 Development | Passed. [Editor build](../../../GirlSavior/Saved/ExpeditionLoot/L4/BuildAccepted.log) · [Final build and cook](../../../GirlSavior/Saved/ExpeditionLoot/L4/PackagingAccepted.log) |
| Unreal Automation | 56/56 passed, including five with warnings. All 11 loot tests passed without warnings. The asset test first failed as expected with the widget absent. [Final report](../../../GirlSavior/Saved/ExpeditionLoot/L4/RegressionFinal/index.json) · [Pre-import report](../../../GirlSavior/Saved/ExpeditionLoot/L4/PreContent/index.json) |
| Widget assets | The commandlet read back the feed and existing bag bindings. A fresh Editor process loaded and checked both. [Authoring log](../../../GirlSavior/Saved/ExpeditionLoot/L4/Author.log) · [PIE log](../../../GirlSavior/Saved/ExpeditionLoot/L4/PIE/Run.log) |
| Rendered PIE | 92 checks passed with two returns. Real combat, pickup and cache notifications, five timed rows, normal pause, bag input, snapshot restore and extraction write retry passed. [PIE log](../../../GirlSavior/Saved/ExpeditionLoot/L4/PIE/Run.log) · [Combat receipt](../../../GirlSavior/Saved/ExpeditionLoot/L4/PIE/FeedCombat.png) |
| Win64 Development | BuildCookRun exited 0 and packaged all six configured maps. The packaged game loaded the cache, widget classes and catalog art. Both exact-resolution runs passed 92 checks with two Camp returns each. [Executable](../../../GirlSavior/Saved/ExpeditionLoot/L4/Win64DevelopmentAccepted/GirlSavior.exe) · [720p log](../../../GirlSavior/Saved/ExpeditionLoot/L4/Final720/Run.log) · [1080p log](../../../GirlSavior/Saved/ExpeditionLoot/L4/Final1080/Run.log) · [720p layout](../../../GirlSavior/Saved/ExpeditionLoot/L4/Final720/FeedSaturated.png) · [1080p layout](../../../GirlSavior/Saved/ExpeditionLoot/L4/Final1080/FeedSaturated.png) |
| Return, training and direct-start regressions | Packaged Edges passed 48 checks with three returns for empty early exit, defeat after collecting the shotgun and cache, and early rifle extraction. Direct PIE passed four checks including victory and Retry. The final packaged training probe passed 28 checks with one Camp round trip in isolation. Earlier background runs timed out at the Camp table. [Edges](../../../GirlSavior/Saved/ExpeditionLoot/L4/PackageEdges/Run.log) · [Direct](../../../GirlSavior/Saved/ExpeditionLoot/L4/PIEDirect/Run.log) · [Training](../../../GirlSavior/Saved/ExpeditionLoot/L4/FinalTraining/Run.log) |

The filled layout review covers the bag, five receipts, current objective and an unobstructed center view. A direct overlap between an attack telegraph and the filled right column remains in [GS-024](../../OpenItems/GS-024-ExpeditionHUDPlaytest.md). Resource settlement and live checkpoint resume remain roadmap steps 4 and 13.
