# Technical development roadmap

Updated 2026-12-04. Steps 1–17 form the playable baseline. Step 18, Resource Gathering, is next. Use [mechanics status](../GameDesign/MechanicsChecklist.md) to check feature coverage. Use each system’s technical plan for implementation and verification.

| Scope | Roadmap section |
| --- | --- |
| Steps 1–17, accepted scope and regressions | [Playable baseline](Roadmap/PlayableBaseline.md) |
| Steps 18–20, resources, Camp construction and regions | [Progress between expeditions](#c-progress-between-expeditions) |
| Steps 21–27, Liora’s story, menus and environments | [Heroine stories and an integrated first session](Roadmap/FirstSession.md) |
| Steps 28–31, traps, altars, audio, graphics and later heroines | [Further mechanics and production](Roadmap/FurtherProduction.md) |

## Blender asset integration

Review the [Blender asset register](../../Assets/Blender/AssetRegister.md) whenever creating or updating this roadmap. Add an asset-specific integration task only for a revision marked **Готов к интеграции** that still needs integration. Link its exact source revision and schedule it under the step that will use it. If that revision is already scheduled, update its existing task. If the planned revision returns to **В процессе**, remove it from scheduled integration until it is ready again. Completed integration remains in the historical record. Steps may still describe asset production and general pipeline work.

## C. Progress between expeditions

Steps 16 and 17 are in the [playable baseline](Roadmap/PlayableBaseline.md#c-progress-between-expeditions).

| Step | System and increment | Playable check |
| --- | --- | --- |
| 18 | **Resource Gathering mission template.** Use the existing bag, caches and settlement. Place the first target cache near the early exit and the second on the shared route. Use the mission's material profile. Grant the posted objective reward and open the final path after both. | Leave after the first cache, then finish a second run through the final exit. Check that either branch can reach the second cache and the mission can be repeated. [Loot sources](../GameDesign/Mechanics/Progression/UpgradeLoot.md) · [Mission layout](../GameDesign/Mechanics/Expeditions/ExpeditionRouteVision.md#что-меняется-по-типу-вылазки) |
| 19 | **Camp construction.** Add the first choice between Expedition Table II and Living Shelter I. Persist the purchase together with its resource cost. Tune the first path to one purchase using rescue and repeatable resource gathering. | Complete Liora's rescue, choose one building and earn the other on a later run. Verify the construction spends only the listed building resources. [Camp economy check](../OpenItems/GS-007-ShelterEconomy.md) |
| 20 | **Regions and Reconnaissance.** Unlock one Reconnaissance mission with Table II. Put two different landmarks on the main path. Award the map after the second landmark and open the new region's cards after extraction. | Lose the map on the first attempt and repeat the mission. Extract the map on the next attempt and verify that the region remains available after restart. [Region rules](../GameDesign/Mechanics/Expeditions/Expeditions.md) |

**Playtest milestone.** Play two or three consecutive expeditions on one profile. Verify that the player can earn, spend, resume and see a new destination appear on the Table.
