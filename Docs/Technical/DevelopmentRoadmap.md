# Technical development roadmap

Updated 2026-12-06. Steps 1–18 form the playable baseline. Expedition checkpoints and repeatable Resource Gathering have passed player acceptance. Camp construction is next at step 19. [Step 17 player acceptance](ExpeditionCheckpoints/Acceptance.md#player-acceptance) · [Step 18 player acceptance](ResourceGathering/Acceptance.md#manual-player-acceptance) · [Mechanics status](../GameDesign/MechanicsChecklist.md)

| Scope | Roadmap section |
| --- | --- |
| Steps 1–18, accepted scope and regressions | [Playable baseline](Roadmap/PlayableBaseline.md) |
| Steps 19–20, Camp construction and regions | [Progress between expeditions](#c-progress-between-expeditions) |
| Steps 21–27, Liora’s story, menus and environments | [Heroine stories and an integrated first session](Roadmap/FirstSession.md) |
| Steps 28–31, traps, altars, audio, graphics and later heroines | [Further mechanics and production](Roadmap/FurtherProduction.md) |

## Blender asset integration

Review the [Blender asset register](../../Assets/Blender/AssetRegister.md) whenever creating or updating this roadmap. Add an asset-specific integration task only for a revision marked **Готов к интеграции** that still needs integration. Link its exact source revision and schedule it under the step that will use it. If that revision is already scheduled, update its existing task. If the planned revision returns to **В процессе**, remove it from scheduled integration until it is ready again. Completed integration remains in the historical record. Steps may still describe asset production and general pipeline work.

## C. Progress between expeditions

Steps 16–18 are in the [playable baseline](Roadmap/PlayableBaseline.md#c-progress-between-expeditions).

| Step | System and increment | Playable check |
| --- | --- | --- |
| 19 | **Camp construction. Next.** Use the accepted rescue, repeatable Resource Gathering and Camp warehouse to introduce the first choice between Expedition Table II and Living Shelter I. Persist the purchase together with its resource cost. Use the existing early and completed Resource Gathering outcomes when checking the first purchase and the path to the second. | After Liora's rescue, fund either first purchase and earn the other through later runs. Check availability against the required materials, verify the warehouse debit and building state after restart, and confirm the Table II upgrade supplies the unlock condition for step 20. [Building rules](../GameDesign/Mechanics/Camp/ShelterDevelopment.md#набор-построек) · [Resource Gathering evidence](ResourceGathering/Acceptance.md#18d-execution-record) · [Camp economy check](../OpenItems/GS-007-ShelterEconomy.md) |
| 20 | **Regions and Reconnaissance.** Unlock one Reconnaissance mission with Table II. Put two different landmarks on the main path. Award the map after the second landmark and open the new region's cards after extraction. | Lose the map on the first attempt and repeat the mission. Extract the map on the next attempt and verify that the region remains available after restart. [Region rules](../GameDesign/Mechanics/Expeditions/Expeditions.md) |

**Playtest milestone.** Play two or three consecutive expeditions on one profile. Verify that the player can earn, spend, resume and see a new destination appear on the Table.
