# Weapon routes as repeatable resource runs

The Camp table keeps Supply Vault and Abandoned Guardroom available after the campaign unlocks their weapons. Each launch uses a new run ID and starts with fresh combat, an empty bag and a closed chest.

This document records the authored-route baseline. [Step 33](../Roadmap/ExpeditionGeneration.md#step-33) adds varied routes for ordinary Gathering replays at both locations. The replay still uses the required clears, optional final chest, exit conditions and resource settlement described here.

## Required skills

Use `ue-data-assets-tables`, `ue-gameplay-framework`, `ue-actor-component-architecture`, `ue-serialization-savegames` and `save-systems` for the runtime and settlement path. Use `gamedev-ui-designer` and `ue-ui-umg-slate` for the Camp and outcome readouts. Use `unreal-engine-skills-for-codex:unreal-mcp` for map or Data Asset edits and `ue-testing-debugging` and `ue-run-tests` for verification. Add other relevant skills as needed. [Skill routing](../../../Codex/UnrealSkills.md)

## Unreal setup

Both authored weapon-search definitions reference `DA_CombatLoot_Weapon`. Supply Vault keeps `SupplyVault.ShotgunPickup` and `SupplyVault.FinalCache`. Abandoned Guardroom uses `AbandonedGuardroom.AssaultRiflePickup` and one `BP_ExpeditionLootCache` in `Guard.Armory` at `(240, 5160, 0)` cm with yaw 180°. The chest uses `AbandonedGuardroom.FinalCache` and the shared `DA_LootCache_Final`. Its interaction box stays clear of the pickup, exits and blocking walls. Leave the authored enemy roster and doors in place.

## Run and save contract

1. `FGirlSaviorExpeditionSpec::CanReplayForResources` admits a weapon-search definition with a combat loot profile. Camp keeps the acquired reward visible on the card and leaves preparation available. The session uses confirmed ownership to set `bReplayForResources` on the trusted launch. Use the campaign value at launch time so the route has one rule for the lifetime of that run.
2. `AGirlSaviorExpeditionRoute` hides the pickup in a replay and omits that source from the loot component's admission data. First-time runs gate the final chest and exit on collecting the weapon. Replay runs use the same authored combat gates and unlock both points once each required fight is clear. The chest is optional for exit. The early exit retains its existing conditions.
3. The run loot component grants and counts materials. On extraction the encounter submits all collected counts. Defeat submits half of each stack rounded down. The session supplies the admitted material catalog IDs and the existing campaign transaction commits warehouse credits, any first-time weapon unlock and the run receipt together. A replay cannot submit a weapon. An uncertain save retains the exact credit map across retries. The verified gameplay result shows the total units sent to the warehouse.
4. Step 3 kept the existing save schema and its per-material credit map. The Step 17 checkpoint retains the launch’s objective variant with the route state, so resume preserves the original weapon-search or resource-run rules. [Checkpoint route contract](../ExpeditionCheckpoints/RouteAndObjectives.md)

## Verification

Run `GirlSavior.Expedition.Loot`, `GirlSavior.Camp.ExpeditionSession` and the full `GirlSavior.` suite after a Win64 Editor build. Launch `GirlSavior.TestWeaponExpeditions Write` with `-GirlSaviorTestResourceReplay` on a fresh test profile. Exercise both opening runs and then replay both, collecting combat and chest materials and completing the final return. Reopen the same profile in a separate process with `Read` and the same replay flag. Verify four receipts, two weapon unlocks, and warehouse totals matching the four receipts. Use `Edges` with `-GirlSaviorTestLootCache` to verify the defeat calculation. Run the in-memory extraction save retry fixture separately.

## Execution record · 2026-11-29

The manual L4 check reported enemy drops in Supply Vault and their absence along with the chest in Abandoned Guardroom. The map commandlet placed and saved the rifle chest. The running editor held the rifle Data Asset open, so its profile was assigned and saved through live Unreal MCP. A fresh commandlet verified the data, map references, interaction box and ten nonblocking visual components. Asset readback (`GirlSavior/Saved/ExpeditionLoot/RepeatRuns/VerifyRifle.log`)

| Check | Result |
| --- | --- |
| Win64 Editor and Unreal Automation | Build passed. 56/56 tests passed, including five with warnings. Added replay admission, duplicate reward rejection and settlement retry checks to the Camp session fixture. Build (`GirlSavior/Saved/ExpeditionLoot/RepeatRuns/BuildFinal.log`) · Test report (`GirlSavior/Saved/ExpeditionLoot/RepeatRuns/RegressionFinal/index.json`) |
| Packaged Win64 Development | BuildCookRun exited 0 for all six configured maps. The rendered Write probe passed 147 checks with four Camp returns. It collected each weapon once and replayed each map with combat awards, a fresh chest, an absent weapon pickup and full warehouse credits. Package (`GirlSavior/Saved/ExpeditionLoot/RepeatRuns/Win64Development/GirlSavior.exe`) · Write log (`GirlSavior/Saved/ExpeditionLoot/RepeatRuns/PackageWrite/Run.log`) · Rifle chest (`GirlSavior/Saved/ExpeditionLoot/RepeatRuns/PackageWrite/RifleCacheOpened.png`) |
| Campaign reload | A separate Win64 process passed six checks using the same isolated profile. It matched the four receipts against the warehouse and verified both owned weapons and their available cards. Read log (`GirlSavior/Saved/ExpeditionLoot/RepeatRuns/PackageRead/Run.log`) |
| Outcome and save retries | Packaged Edges passed 54 checks with three returns. The defeat credited one of two ordinary shards and rounded the single unique material to zero. A separate PIE run passed 102 checks, including verified save failure, uncertain write and retry. Edges log (`GirlSavior/Saved/ExpeditionLoot/RepeatRuns/PackageEdges/Run.log`) · PIE retry log (`GirlSavior/Saved/ExpeditionLoot/RepeatRuns/PIERetry/Run.log`) |

On 2026-11-29, the user confirmed that the updated weapon routes worked correctly in manual play.

Later steps added [general settlement and results](../ExpeditionSettlement/ImplementationPlan.md) and [active-run resume](../ExpeditionCheckpoints/ImplementationPlan.md).
